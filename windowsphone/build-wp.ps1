# Builds Clockwise.WP (Windows 10 Mobile / Windows 10 PCs).
# Needs Visual Studio with the "Universal Windows Platform development" workload (C# and XAML).
# Usage:  powershell -ExecutionPolicy Bypass -File windowsphone\build-wp.ps1 [-Platform ARM] [-Configuration Release] [-Package]
param(
    [string]$Configuration = "Release",
    [string]$Platform = "ARM",
    [switch]$Package
)
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

if (-not (Test-Path "www\engine\clockwise.js") -or -not (Test-Path "www\engine\clockwise.wasm")) {
    & "$PSScriptRoot\fetch-engine.ps1"
}

if (-not (Test-Path "www\engine\clockwise.asm.js")) {
    Write-Warning "www\engine\clockwise.asm.js is missing: the app needs it on Windows 10 Mobile 1709 (no WebAssembly). Build it with sh windowsphone/build-asmjs.sh."
}

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$install = $null
$msbuild = $null
if (Test-Path $vswhere) {
    $install = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Workload.Universal -property installationPath | Select-Object -First 1
    if ($install) {
        $msbuild = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Workload.Universal -find "MSBuild\**\Bin\MSBuild.exe" | Select-Object -First 1
    }
    if (-not $install) {
        $install = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -property installationPath | Select-Object -First 1
        $msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find "MSBuild\**\Bin\MSBuild.exe" | Select-Object -First 1
    }
}
if (-not $msbuild) {
    $cmd = Get-Command msbuild.exe -ErrorAction SilentlyContinue
    if ($cmd) { $msbuild = $cmd.Source }
}
if (-not $msbuild) { throw "MSBuild was not found. Install Visual Studio with the Universal Windows Platform workload." }

$xamlTargets = $null
if ($install) {
    $xamlTargets = Get-ChildItem -Path (Join-Path $install "MSBuild") -Filter "Microsoft.Windows.UI.Xaml.CSharp.targets" -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1
}
if (-not $xamlTargets) {
    throw "The Universal Windows Platform development workload (C# and XAML) is not installed in Visual Studio. Add it in the Visual Studio Installer."
}

& $msbuild "Clockwise.WP\Clockwise.WP.csproj" "/t:Restore;Build" "/p:Configuration=$Configuration" "/p:Platform=$Platform" `
    "/p:AppxBundle=Never" "/p:AppxPackageSigningEnabled=false" `
    "/p:GenerateAppxPackageOnBuild=$($Package.IsPresent.ToString().ToLower())"
if ($LASTEXITCODE -ne 0) { throw "The build failed (see the MSBuild output above)." }

if ($Package) {
    # MSBuild writes AppxManifest.xml with a UTF-8 BOM. Windows 10 Mobile installers that
    # parse the manifest with Android's XML parser reject a BOM, so repack the appx with a
    # no-BOM manifest and the older SDK 16299 block map format.
    $appx = Get-ChildItem (Join-Path $PSScriptRoot "Clockwise.WP\AppPackages") -Recurse -Filter "*.appx" -ErrorAction SilentlyContinue |
        Where-Object { $_.DirectoryName -notmatch '\\Dependencies\\' } | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if (-not $appx) { throw "The packaged .appx was not found under Clockwise.WP\AppPackages." }

    $kits = "${env:ProgramFiles(x86)}\Windows Kits\10"
    $toolCandidates = @((Join-Path $kits "bin\10.0.16299.0\x64"), (Join-Path $kits "bin\10.0.26100.0\x64"))
    $toolDir = $toolCandidates | Where-Object { Test-Path (Join-Path $_ "makeappx.exe") } | Select-Object -First 1
    if (-not $toolDir) { throw "makeappx.exe was not found (need Windows 10 SDK 10.0.16299.0)." }
    $makeappx = Join-Path $toolDir "makeappx.exe"

    $tmp = Join-Path $env:TEMP "clockwise-appx-repack"
    if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
    & $makeappx unpack /p $appx.FullName /d $tmp /o | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "makeappx unpack failed." }
    foreach ($generated in @("AppxBlockMap.xml", "[Content_Types].xml", "AppxSignature.p7x")) {
        $f = Join-Path $tmp $generated
        if (Test-Path $f) { Remove-Item -Force $f }
    }
    $manifestPath = Join-Path $tmp "AppxManifest.xml"
    $manifest = Get-Content $manifestPath -Raw
    if ($manifest -match '<Identity[^>]*Version="([0-9.]+)"[^>]*ProcessorArchitecture="([^"]+)"') {
        $version = $Matches[1]; $arch = $Matches[2].ToLowerInvariant()
    } else { $version = "3.3.0.0"; $arch = $Platform.ToLowerInvariant() }
    [System.IO.File]::WriteAllText($manifestPath, $manifest, (New-Object System.Text.UTF8Encoding($false)))
    & $makeappx pack /d $tmp /p $appx.FullName /o | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "makeappx pack failed." }
    Remove-Item -Recurse -Force $tmp

    # Put ARM framework packages next to the appx for the phone installer's + Dependency button.
    if ($arch -eq "arm") {
        $depDir = Join-Path $appx.DirectoryName "Dependencies\ARM"
        New-Item -ItemType Directory -Force -Path $depDir | Out-Null
        $deps = @(
            @{ Src = "$env:USERPROFILE\.nuget\packages\microsoft.net.native.compiler\1.7.6\tools\Runtime\arm\Microsoft.NET.Native.Runtime.1.7.appx"; Name = "Microsoft.NET.Native.Runtime.1.7.appx" },
            @{ Src = "$env:USERPROFILE\.nuget\packages\microsoft.net.native.sharedlibrary-arm\1.7.3\tools\SharedLibrary\ret\Native\Microsoft.NET.Native.Framework.1.7.appx"; Name = "Microsoft.NET.Native.Framework.1.7.appx" }
        )
        foreach ($dep in $deps) {
            if (Test-Path $dep.Src) { Copy-Item $dep.Src (Join-Path $depDir $dep.Name) -Force }
        }
    }

    $deliverable = Join-Path $PSScriptRoot "ClockwiseWP_${version}_${arch}.appx"
    Copy-Item $appx.FullName $deliverable -Force
    Write-Host "Built unsigned appx: $deliverable"
} else {
    Write-Host "Built Clockwise.WP ($Configuration, $Platform)."
}
