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
    "/p:AppxBundle=Never" "/p:AppxPackageSigningEnabled=$($Package.IsPresent.ToString().ToLower())" `
    "/p:GenerateAppxPackageOnBuild=$($Package.IsPresent.ToString().ToLower())"
if ($LASTEXITCODE -ne 0) { throw "The build failed (see the MSBuild output above)." }
Write-Host "Built Clockwise.WP ($Configuration, $Platform)."
