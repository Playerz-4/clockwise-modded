# Clockwise & family - Windows Phone (Windows 10 Mobile)

This folder ports Clockwise to Windows Phone as a Universal Windows Platform (UWP) app for
**Windows 10 Mobile** (and it also runs in a phone-sized window on Windows 10 PCs, which is
handy for trying it in Visual Studio).  It uses the same engine and all the same art as the
web release: the C engine (`src/core.h` and the rest) is already in `Clockwise-web-wasm.zip`
release, and the app hosts it in a UWP `WebView` inside a phone Start screen made of tiles that
the friends can stand on.

Windows Phone **8.1 cannot run it**: it has no WebAssembly, and its app sandbox has no way
to draw pets over other apps.  That sandbox is still true on Windows 10 Mobile, so the
friends live inside the Clockwise app window (the phone Start screen with tiles, plus
Settings and characters).  There is no overlay over other apps and no tray icon.  The web
engine's touch controls are used: drag and throw with a finger, hold still on a friend for
his menu, tap a tile or the bar to open Settings.

## What is here

| Path | What it is |
|---|---|
| `www/index.html` | The Windows Phone Start screen host page.  Its tiles, the bar buttons and the hint are page elements, so the engine treats them as windows and ledges to stand on, jump to, hang from and climb. It also has small fallbacks for EdgeHTML 15 on Windows 10 Mobile 1709 (no Shadow DOM `attachShadow`, `iframe.srcdoc`, `Node.isConnected`, `ImageData(data,w,h)`, `createImageBitmap` or `AbortController`), so the engine starts and its buttons work. |
| `www/engine/` | `clockwise.js` + `clockwise.wasm` from the newest upstream release, plus the optional `clockwise.asm.js` fallback for phones without WebAssembly.  Not in git; the fetch and build scripts put them here. |
| `Clockwise.WP/` | The UWP app: `App.xaml`, `MainPage.xaml` with the `WebView`, `Package.appxmanifest` (Windows.Mobile and Windows.Desktop) and tile logos. |
| `native/ClockwiseWP.cpp` | The same host written in C++/WinRT with no XAML files. It compiles for ARM with the MSVC v141 ARM toolset and Windows 10 SDK 10.0.16299.91 (the last SDK with Windows 10 Mobile tools), using C++/WinRT headers from SDK 10.0.22621.0, and for x64 with the latest MSVC and SDK. |
| `fetch-engine.sh`, `fetch-engine.ps1` | Download and unpack the newest prebuilt WebAssembly engine from the `gigachadtrey/clockwise-modded` releases. |
| `build-asmjs.sh` | Builds `www/engine/clockwise.asm.js` from the shared C source with Emscripten for Windows 10 Mobile 1709's EdgeHTML 15, which has no WebAssembly. |
| `build-wp.ps1` | Restores and builds the C# UWP project with MSBuild (and makes an unsigned `.appx` with `-Package`). |
| `build-wp-native.ps1` | Builds `native/ClockwiseWP.cpp`, makes `resources.pri` and packs an `.appx` with the Windows SDK tools. By default it makes the ARM phone package `ClockwiseWP_3.8.0.0_arm.appx`; use `-Platform x64` for the x64 PC package `ClockwiseWP_3.8.0.0_x64.appx`. |

## Build and run

The manifest targets Windows 10 Mobile 10.0.14393 or newer and Windows 10 Desktop.
First fetch the engine in this folder: `sh fetch-engine.sh` (Git Bash / WSL) or
`powershell -ExecutionPolicy Bypass -File fetch-engine.ps1`.
For Windows 10 Mobile 1709 (EdgeHTML 15, no WebAssembly), also build the asm.js fallback
once with `sh windowsphone/build-asmjs.sh` (needs Emscripten and Node.js). The page uses
`clockwise.js` when WebAssembly exists, and `clockwise.asm.js` otherwise. Windows Phone 8.1
cannot run either engine.

### Build the ARM .appx for a Windows 10 Mobile phone

In Visual Studio Installer, add these components to Visual Studio 2026:

* **Universal Windows Platform development** workload (C# and XAML tools), or at least the
  UWP support components.
* **MSVC v141 - VS 2017 C++ ARM build tools**
  (`Microsoft.VisualStudio.Component.VC.v141.ARM`).
* **Windows 10 SDK (10.0.16299.91)** (`Microsoft.VisualStudio.Component.Windows10SDK.16299`),
  the last SDK with the Windows 10 Mobile extension SDK, ARM libraries, and `makeappx` /
  `makepri` tools. If Visual Studio Installer does not offer it, install it from
  <https://go.microsoft.com/fwlink/p/?linkid=864422>.
* **Windows 11 SDK (10.0.22621.0)** (`Microsoft.VisualStudio.Component.Windows11SDK.22621`)
  or newer, used only for the C++/WinRT headers.

Then run:

    powershell -ExecutionPolicy Bypass -File windowsphone\build-wp-native.ps1

This compiles `native\ClockwiseWP.cpp` for ARM with MSVC 14.16 (v141), uses the SDK 16299
ARM headers and libraries, links `WindowsApp.lib` and `OleAut32.lib`, makes `resources.pri`
and packs `windowsphone\ClockwiseWP_3.8.0.0_arm.appx` with the SDK 16299 `makepri` and
`makeappx` (so the block map is the older format that Windows 10 Mobile accepts). The
package is unsigned and has no framework package dependencies. To install it on a phone,
enable Developer Mode and use Device Portal's App deployment or WinAppDeployCmd; if the
phone rejects an unsigned package, sign the `.appx` with your own certificate
(`signtool sign /fd SHA256 /f your.pfx ClockwiseWP_3.8.0.0_arm.appx`) and install that
certificate on the phone first.

### Build the x64 .appx for a Windows 10 PC

    powershell -ExecutionPolicy Bypass -File windowsphone\build-wp-native.ps1 -Platform x64

This uses the latest MSVC and Windows SDK on the PC and packs
`windowsphone\ClockwiseWP_3.8.0.0_x64.appx`. Installing it on the PC needs sideloading or
Developer Mode.

### C# project in Visual Studio

The `Clockwise.WP\Clockwise.WP.csproj` project is the C#/XAML host. Install the
**Universal Windows Platform development** workload and Windows 10 SDK 10.0.16299.91,
open the project, pick `Release` and `ARM`, and deploy to your phone or emulator. From a
shell, `powershell -ExecutionPolicy Bypass -File build-wp.ps1 -Platform ARM` builds the
same C# project (Release compiles with .NET Native and needs the Microsoft.NET.Native and
VCLibs framework packages on the phone; use the native ARM build above for a
self-contained ARM executable). Add `-Package` to also create an unsigned `.appx` in
`Clockwise.WP\AppPackages`.  The script repacks it with a UTF-8 (no BOM) manifest and copies it
to `windowsphone\ClockwiseWP_3.8.0.0_arm.appx`; it also puts the ARM `Microsoft.NET.Native.Framework.1.7`
and `Microsoft.NET.Native.Runtime.1.7` packages in `Clockwise.WP\AppPackages\Clockwise.WP_3.8.0.0_ARM_Test\Dependencies\ARM`
(add them with the phone installer's `+ Dependency` button if the phone asks for them).

In the C# host, the phone hardware Back button closes Settings if it is open
(`MainPage.xaml.cs`).

## Differences from the desktop versions

* Pets stay inside the app window; the phone Start screen tiles in `www/index.html` are
  their "windows".  You can edit the HTML to add or remove tiles and cards.
* Settings and character creator opens inside the page (the web engine's own studio), and
  settings are kept in the WebView's local storage.
* Pet AI uses the web engine's proxy (`proxi.on.websim.com`), so bring your own API key in
  Settings if you use it.  The app declares `internetClient` for that.
* The Windows Phone 8.1 SDK cannot build this project; use Windows 10 Mobile or the PC
  build of the app.

## Credits

Clockwise is by Cici.  The mod is by Trey6383, with more by PrinceSingus (including this
Windows Phone port).  Art and engine come from the newest release of
`gigachadtrey/clockwise-modded`.
