# Builds the native C++/WinRT host (native\ClockwiseWP.cpp), makes resources.pri and
# packs a Windows Phone / Windows 10 UWP .appx with the Windows SDK tools.
#
# Default: ARM package for Windows 10 Mobile (ClockwiseWP_<Version>_arm.appx).
# Needs Visual Studio with the v141 ARM compiler (MSVC 14.16), Windows 10 SDK
# 10.0.16299.91 (the last SDK with Windows 10 Mobile tools, ARM libraries and
# extension SDK), and C++/WinRT headers from Windows 11 SDK 10.0.22621.0 (or a
# newer SDK).  In Visual Studio Installer add
#   Microsoft.VisualStudio.Component.VC.v141.ARM
#   Microsoft.VisualStudio.Component.Windows10SDK.16299
#   Microsoft.VisualStudio.Component.Windows11SDK.22621
# Use -Platform x64 for the Windows 10 PC package (uses the latest MSVC/SDK).
#
# Usage: powershell -ExecutionPolicy Bypass -File windowsphone\build-wp-native.ps1 [-Platform ARM|x64]
param(
    [string]$Version = "3.8.0.0",
    [string]$OutDir = "",
    [ValidateSet("ARM", "x64")]
    [string]$Platform = "ARM"
)
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

if (-not (Test-Path "www\engine\clockwise.js") -or -not (Test-Path "www\engine\clockwise.wasm")) {
    & "$PSScriptRoot\fetch-engine.ps1"
}

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$kits = "${env:ProgramFiles(x86)}\Windows Kits\10"

function Get-VsInstallPaths {
    $paths = @()
    if (Test-Path $vswhere) {
        $paths = @(& $vswhere -all -products * -property installationPath 2>$null)
    }
    foreach ($base in @("${env:ProgramFiles}\Microsoft Visual Studio", "${env:ProgramFiles(x86)}\Microsoft Visual Studio")) {
        if (-not (Test-Path $base)) { continue }
        Get-ChildItem $base -Recurse -Depth 3 -Filter "VsDevCmd.bat" -ErrorAction SilentlyContinue |
            ForEach-Object { $paths += (Split-Path (Split-Path $_.DirectoryName -Parent) -Parent) }
    }
    return ($paths | Where-Object { $_ -and (Test-Path $_) } | Select-Object -Unique)
}

function Find-VsInstall {
    $paths = @(Get-VsInstallPaths)
    foreach ($p in $paths) {
        if (Test-Path (Join-Path $p "Common7\Tools\VsDevCmd.bat")) { return $p }
    }
    return $null
}

function Find-ArmToolset {
    foreach ($vs in @(Get-VsInstallPaths)) {
        $msvc = Join-Path $vs "VC\Tools\MSVC"
        if (-not (Test-Path $msvc)) { continue }
        $dirs = Get-ChildItem $msvc -Directory -ErrorAction SilentlyContinue |
            Where-Object { Test-Path (Join-Path $_.FullName "bin\HostX64\arm\cl.exe") } |
            Sort-Object @{ Expression = { $_.Name -like '14.16*' }; Descending = $true }, @{ Expression = 'Name'; Descending = $true }   # v141 first: the headers of the newer ones want more of the runtime than the phone's SDK has
        foreach ($d in $dirs) {
            $hasPdb = Test-Path (Join-Path $d.FullName "bin\HostX64\x64\mspdbcore.dll")
            $hasLib = (Test-Path (Join-Path $d.FullName "lib\arm\store\libcmt.lib")) -or (Test-Path (Join-Path $d.FullName "lib\arm\libcmt.lib"))
            if ($hasPdb -and $hasLib) { return $d.FullName }
        }
    }
    return $null
}

function Find-MobileSdk {
    $ver = "10.0.16299.0"
    if ((Test-Path (Join-Path $kits "Include\$ver\um\windows.h")) -and
        (Test-Path (Join-Path $kits "Lib\$ver\um\arm\WindowsApp.lib")) -and
        (Test-Path (Join-Path $kits "Lib\$ver\ucrt\arm\ucrt.lib")) -and
        (Test-Path (Join-Path $kits "Extension SDKs\WindowsMobile\$ver\SDKManifest.xml"))) {
        return $ver
    }
    return $null
}

function Find-CppWinRtSdk {
    $preferred = "10.0.22621.0"
    if (Test-Path (Join-Path $kits "Include\$preferred\cppwinrt\winrt\base.h")) { return $preferred }
    $base = Join-Path $kits "Include"
    if (-not (Test-Path $base)) { return $null }
    $dirs = Get-ChildItem $base -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -match '^10\.0\.\d+\.0$' } |
        Sort-Object { [version]$_.Name } -Descending
    foreach ($d in $dirs) {
        if (Test-Path (Join-Path $d.FullName "cppwinrt\winrt\base.h")) { return $d.Name }
    }
    return $null
}

$native = Join-Path $PSScriptRoot "native"
$stage = Join-Path $native "stage"
$exe = Join-Path $native "ClockwiseWP.exe"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force -Path $stage | Out-Null

$obj = Join-Path $native "ClockwiseWP.obj"
$bat = Join-Path $native "build-native.cmd"

if ($Platform -eq "ARM") {
    $vc = Find-ArmToolset
    if (-not $vc) {
        throw "The MSVC v141 ARM compiler (14.16) was not found. In Visual Studio Installer, add 'MSVC v141 - VS 2017 C++ ARM build tools' (Microsoft.VisualStudio.Component.VC.v141.ARM)."
    }
    $sdkArmVer = Find-MobileSdk
    if (-not $sdkArmVer) {
        throw "Windows 10 SDK 10.0.16299.91 was not found. Install it from https://go.microsoft.com/fwlink/p/?linkid=864422 (the last SDK with Windows 10 Mobile tools and ARM libraries)."
    }
    $cppWinRtVer = Find-CppWinRtSdk
    if (-not $cppWinRtVer) {
        throw "C++/WinRT headers were not found (need Windows 11 SDK 10.0.22621.0 or newer). In Visual Studio Installer, add 'Windows 11 SDK (10.0.22621.0)' (Microsoft.VisualStudio.Component.Windows11SDK.22621)."
    }
    $sdkInc = Join-Path $kits "Include\$sdkArmVer"
    $sdkLib = Join-Path $kits "Lib\$sdkArmVer"
    $cppWinRt = Join-Path $kits "Include\$cppWinRtVer\cppwinrt"
    $sdkBin = Join-Path $kits "bin\$sdkArmVer\x64"
    $cpp = Join-Path $native "ClockwiseWP.cpp"
    @"
@echo off
set "V=$vc"
set "SDK=$sdkInc"
set "CPP=$cppWinRt"
set "SDKLIB=$sdkLib"
set "INCLUDE=%V%\include;%CPP%;%SDK%\shared;%SDK%\ucrt;%SDK%\um;%SDK%\winrt"
set "LIB=%V%\lib\arm\store;%V%\lib\arm;%SDKLIB%\um\arm;%SDKLIB%\ucrt\arm"
set "PATH=%V%\bin\HostX64\arm;%V%\bin\HostX64\x64;$sdkBin;%PATH%"
cl /nologo /EHsc /std:c++17 /D_SILENCE_EXPERIMENTAL_COROUTINE_DEPRECATION_WARNINGS /MT /DUNICODE /D_UNICODE /DWINAPI_FAMILY=WINAPI_FAMILY_APP "$cpp" /Fe:"$exe" /Fo:"$obj" /link /SUBSYSTEM:WINDOWS /APPCONTAINER WindowsApp.lib OleAut32.lib
"@ | Set-Content $bat -Encoding ASCII
} else {
    $vs = Find-VsInstall
    if (-not $vs) { throw "Visual Studio (or Build Tools) with the C++ compiler was not found." }
    $vsdevcmd = Join-Path $vs "Common7\Tools\VsDevCmd.bat"
    $sdk = Get-ChildItem (Join-Path $kits "Include") -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -match '^10\.0\.\d+\.0$' } | Sort-Object { [version]$_.Name } -Descending |
        Select-Object -First 1
    if (-not $sdk) { throw "A Windows 10 SDK was not found." }
    $cppwinrt = Join-Path $sdk.FullName "cppwinrt"
    $cpp = Join-Path $native "ClockwiseWP.cpp"
    @"
@echo off
call "$vsdevcmd" -arch=x64 >nul
cl /nologo /EHsc /std:c++20 /D_SILENCE_EXPERIMENTAL_COROUTINE_DEPRECATION_WARNINGS /MT /DUNICODE /D_UNICODE /DWINAPI_FAMILY=WINAPI_FAMILY_APP /I "$cppwinrt" "$cpp" /Fe:"$exe" /Fo:"$obj" /link /SUBSYSTEM:WINDOWS /APPCONTAINER WindowsApp.lib
"@ | Set-Content $bat -Encoding ASCII
}

& cmd.exe /c "`"$bat`""
$clExit = $LASTEXITCODE
Remove-Item -Force $bat -ErrorAction SilentlyContinue
if ($clExit -ne 0 -or -not (Test-Path $exe)) { throw "The native host did not compile (see the compiler output above)." }

$sdkLatest = Get-ChildItem (Join-Path $kits "Include") -Directory -ErrorAction SilentlyContinue |
    Where-Object { $_.Name -match '^10\.0\.\d+\.0$' } | Sort-Object { [version]$_.Name } -Descending |
    Select-Object -First 1
if (-not $sdkLatest) { throw "A Windows 10 SDK was not found." }
# ARM uses the SDK 16299 pack tools so the package has the block map format that
# Windows 10 Mobile accepts (newer makeappx writes the 2021 block map).
$packSdk = $sdkLatest.Name
if ($Platform -eq "ARM" -and (Test-Path (Join-Path $kits "bin\10.0.16299.0\x64\makeappx.exe"))) {
    $packSdk = "10.0.16299.0"
}
$sdkBin = Join-Path $kits "bin\$packSdk\x64"
$makeappx = Join-Path $sdkBin "makeappx.exe"
$makepri = Join-Path $sdkBin "makepri.exe"
if (-not (Test-Path $makeappx) -or -not (Test-Path $makepri)) { throw "makeappx.exe / makepri.exe were not found in $sdkBin." }

Copy-Item $exe (Join-Path $stage "ClockwiseWP.exe")
Copy-Item -Recurse "Clockwise.WP\Assets" (Join-Path $stage "Assets")
Copy-Item -Recurse "www" (Join-Path $stage "www")

$arch = $Platform.ToLower()
$manifest = Get-Content "Clockwise.WP\Package.appxmanifest" -Raw
$manifest = $manifest.Replace('$targetnametoken$.exe', 'ClockwiseWP.exe')
$manifest = $manifest.Replace('Version="3.6.0.0" />', "Version=`"$Version`" ProcessorArchitecture=`"$arch`" />")
# Write UTF-8 without a BOM: Windows 10 Mobile installers that parse the manifest
# with Android's XML parser reject a BOM as an unexpected text token at 1:2.
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
[System.IO.File]::WriteAllText((Join-Path $stage "AppxManifest.xml"), $manifest, $utf8NoBom)

$pris = Join-Path $native "priconfig.xml"
& $makepri createconfig /cf $pris /dq en-US /o | Out-Null
# /mn takes the manifest and names the resource map from the package Identity.
# Without it the resource map gets the full manifest path, so Windows cannot
# find the tile icons (blank icon) and app resources at launch.
& $makepri new /pr $stage /cf $pris /of (Join-Path $stage "resources.pri") /mn (Join-Path $stage "AppxManifest.xml") /o | Out-Null
if ($LASTEXITCODE -ne 0) { throw "makepri failed." }

if (-not $OutDir) { $OutDir = $PSScriptRoot }
$out = Join-Path $OutDir "ClockwiseWP_${Version}_${arch}.appx"
& $makeappx pack /d $stage /p $out /o | Out-Null
if ($LASTEXITCODE -ne 0) { throw "makeappx failed." }
Write-Host "Built $out"
if ($Platform -eq "ARM") {
    Write-Host "Note: this ARM package is for Windows 10 Mobile (and ARM Windows 10 devices). Installing it on a phone needs Device Portal or sideloading."
} else {
    Write-Host "Note: this x64 package runs on Windows 10 PCs. Installing it needs sideloading or Developer Mode."
}
