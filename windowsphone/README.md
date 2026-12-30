# Clockwise & family - Windows Phone (Windows 10 Mobile)

This folder ports Clockwise to Windows Phone as a Universal Windows Platform (UWP) app for
**Windows 10 Mobile** (and it also runs in a phone-sized window on Windows 10 PCs, which is
handy for trying it in Visual Studio).  It uses the same engine and all the same art as the
web release: the C engine (`src/core.h` and the rest) is already in `Clockwise-web-wasm.zip`
v3.3, and the app hosts it in a UWP `WebView` inside a phone Start screen made of tiles that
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
| `www/index.html` | The Windows Phone Start screen host page.  Its tiles, the bar buttons and the hint are page elements, so the engine treats them as windows and ledges to stand on, jump to, hang from and climb. |
| `www/engine/` | `clockwise.js` + `clockwise.wasm` from the upstream v3.3 release, plus the optional `clockwise.asm.js` fallback for phones without WebAssembly.  Not in git; the fetch and build scripts put them here. |
| `Clockwise.WP/` | The UWP app: `App.xaml`, `MainPage.xaml` with the `WebView`, `Package.appxmanifest` (Windows.Mobile and Windows.Desktop) and tile logos. |
| `native/ClockwiseWP.cpp` | The same host written in C++/WinRT with no XAML files. It compiles with the MSVC and Windows 10 SDK alone, without the Visual Studio UWP workload. |
| `fetch-engine.sh`, `fetch-engine.ps1` | Download and unpack the prebuilt 3.3 WebAssembly engine from the `gigachadtrey/clockwise-modded` v3.3 release. |
| `build-asmjs.sh` | Builds `www/engine/clockwise.asm.js` from the shared C source with Emscripten for Windows 10 Mobile 1709's EdgeHTML 15, which has no WebAssembly. |
| `build-wp.ps1` | Restores and builds the C# UWP project with MSBuild (and makes an unsigned `.appx` with `-Package`). |
| `build-wp-native.ps1` | Builds `native/ClockwiseWP.cpp`, makes `resources.pri` and packs `ClockwiseWP_3.3.0.0_x64.appx` with the Windows 10 SDK tools. This works without the UWP workload and makes an x64 PC package (it also runs in a phone-sized window on Windows 10). |

## Build and run

1. Install Visual Studio with the **Universal Windows Platform development** workload
   (the C# and XAML tools).  The manifest targets Windows 10 Mobile 10.0.14393 or newer
   and Windows 10 Desktop.
2. In a shell in this folder, fetch the engine: `sh fetch-engine.sh` (Git Bash / WSL) or
   `powershell -ExecutionPolicy Bypass -File fetch-engine.ps1`.
   For Windows 10 Mobile 1709 (EdgeHTML 15, no WebAssembly), also build the asm.js
   fallback once with `sh windowsphone/build-asmjs.sh` (needs Emscripten and Node.js).
   The page uses `clockwise.js` when WebAssembly exists, and `clockwise.asm.js`
   otherwise.  Windows Phone 8.1 cannot run either engine.
3. Open `Clockwise.WP\Clockwise.WP.csproj` in Visual Studio, pick `Release` and `ARM`,
   and choose **Build > Deploy Solution** with your phone or emulator selected.
   Or build from a shell: `powershell -ExecutionPolicy Bypass -File build-wp.ps1 -Platform ARM`.
4. To make an installable package, build with `-Package` and sign the `.appx` with your own
   certificate (`signtool sign /fd SHA256 /a /f your.pfx Clockwise.WP_3.3.0.0_ARM.appx`), or
   use **Project > Store > Create App Packages** in Visual Studio for sideloading.

### Build an x64 .appx without the UWP workload

If the PC has MSVC and the Windows 10 SDK but not the Visual Studio UWP workload, use:

    powershell -ExecutionPolicy Bypass -File windowsphone\build-wp-native.ps1

This compiles `native\ClockwiseWP.cpp` with the SDK's C++/WinRT headers, makes
`resources.pri` and packs `windowsphone\ClockwiseWP_3.3.0.0_x64.appx`. The package is x64
(Windows 10 PC); installing it needs sideloading or Developer Mode. To build an ARM package
for a Windows 10 Mobile phone, use `Clockwise.WP.csproj` in Visual Studio with the UWP
workload and ARM tools.

The phone hardware Back button closes Settings if it is open (in `MainPage.xaml.cs`).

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
Windows Phone port).  Art and engine come from the v3.3 release of
`gigachadtrey/clockwise-modded`.
