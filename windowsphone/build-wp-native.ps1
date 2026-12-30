# Builds a Windows Phone / Windows 10 UWP .appx without the Visual Studio UWP workload.
# It compiles native\ClockwiseWP.cpp with the MSVC + Windows 10 SDK already on the PC
# (C++/WinRT headers are in the SDK), makes resources.pri with makepri and packs the .appx
# with makeappx.  Builds x64 (runs on Windows 10 PCs); for an ARM phone package use
# Clockwise.WP.csproj in Visual Studio with the UWP workload and ARM tools.
# Usage: powershell -ExecutionPolicy Bypass -File windowsphone\build-wp-native.ps1
param(
    [string]$Version = "3.3.0.0",
    [string]$OutDir = ""
)
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

if (-not (Test-Path "www\engine\clockwise.js") -or -not (Test-Path "www\engine\clockwise.wasm")) {
    & "$PSScriptRoot\fetch-engine.ps1"
}

function Find-VsInstall {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $p = & $vswhere -latest -products * -property installationPath 2>$null | Select-Object -First 1
        if ($p -and (Test-Path (Join-Path $p "Common7\Tools\VsDevCmd.bat"))) { return $p }
    }
    foreach ($base in @("${env:ProgramFiles}\Microsoft Visual Studio", "${env:ProgramFiles(x86)}\Microsoft Visual Studio")) {
        if (-not (Test-Path $base)) { continue }
        $found = Get-ChildItem $base -Recurse -Depth 3 -Filter "VsDevCmd.bat" -ErrorAction SilentlyContinue |
            Sort-Object FullName -Descending | Select-Object -First 1
        if ($found) { return (Split-Path (Split-Path $found.DirectoryName -Parent) -Parent) }
    }
    return $null
}

$vs = Find-VsInstall
if (-not $vs) { throw "Visual Studio (or Build Tools) with the C++ compiler was not found." }
$vsdevcmd = Join-Path $vs "Common7\Tools\VsDevCmd.bat"

$kits = "${env:ProgramFiles(x86)}\Windows Kits\10"
$sdk = Get-ChildItem (Join-Path $kits "Include") -Directory -ErrorAction SilentlyContinue |
    Where-Object { $_.Name -match '^10\.0\.\d+\.0$' } | Sort-Object { [version]$_.Name } -Descending |
    Select-Object -First 1
if (-not $sdk) { throw "A Windows 10 SDK was not found." }
$sdkVer = $sdk.Name
$sdkBin = Join-Path $kits "bin\$sdkVer\x64"
$makeappx = Join-Path $sdkBin "makeappx.exe"
$makepri = Join-Path $sdkBin "makepri.exe"
if (-not (Test-Path $makeappx) -or -not (Test-Path $makepri)) { throw "makeappx.exe / makepri.exe were not found in $sdkBin." }

$native = Join-Path $PSScriptRoot "native"
$stage = Join-Path $native "stage"
$exe = Join-Path $native "ClockwiseWP.exe"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force -Path $stage | Out-Null

$cppwinrt = Join-Path $sdk.FullName "cppwinrt"
$obj = Join-Path $native "ClockwiseWP.obj"
$bat = Join-Path $native "build-native.cmd"
@"
@echo off
call "$vsdevcmd" -arch=x64 >nul
cl /nologo /EHsc /std:c++20 /D_SILENCE_EXPERIMENTAL_COROUTINE_DEPRECATION_WARNINGS /MT /DUNICODE /D_UNICODE /DWINAPI_FAMILY=WINAPI_FAMILY_APP /I "$cppwinrt" "$native\ClockwiseWP.cpp" /Fe:"$exe" /Fo:"$obj" /link /SUBSYSTEM:WINDOWS /APPCONTAINER WindowsApp.lib
"@ | Set-Content $bat -Encoding ASCII
& cmd.exe /c "`"$bat`""
$clExit = $LASTEXITCODE
Remove-Item -Force $bat -ErrorAction SilentlyContinue
if ($clExit -ne 0 -or -not (Test-Path $exe)) { throw "The native host did not compile (see the compiler output above)." }

Copy-Item $exe (Join-Path $stage "ClockwiseWP.exe")
Copy-Item -Recurse "Clockwise.WP\Assets" (Join-Path $stage "Assets")
Copy-Item -Recurse "www" (Join-Path $stage "www")

$manifest = Get-Content "Clockwise.WP\Package.appxmanifest" -Raw
$manifest = $manifest.Replace('$targetnametoken$.exe', 'ClockwiseWP.exe')
$manifest = $manifest.Replace('Version="3.3.0.0"', "Version=`"$Version`"")
Set-Content (Join-Path $stage "AppxManifest.xml") $manifest -Encoding UTF8

$pris = Join-Path $native "priconfig.xml"
& $makepri createconfig /cf $pris /dq en-US /o | Out-Null
& $makepri new /pr $stage /cf $pris /of (Join-Path $stage "resources.pri") /in (Join-Path $stage "AppxManifest.xml") /o | Out-Null
if ($LASTEXITCODE -ne 0) { throw "makepri failed." }

if (-not $OutDir) { $OutDir = $PSScriptRoot }
$out = Join-Path $OutDir "ClockwiseWP_${Version}_x64.appx"
& $makeappx pack /d $stage /p $out /o | Out-Null
if ($LASTEXITCODE -ne 0) { throw "makeappx failed." }
Write-Host "Built $out"
Write-Host "Note: this x64 package runs on Windows 10 PCs. For a Windows 10 Mobile phone package use Clockwise.WP.csproj with the UWP workload."
