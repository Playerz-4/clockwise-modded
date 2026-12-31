# Clockwise & family (mod)

Desktop pets for Windows, macOS, Linux, Android and the web. Download the latest version:

- **Windows**: [Clockwise-windows-x64.zip](https://github.com/gigachadtrey/clockwise-modded/releases/latest/download/Clockwise-windows-x64.zip). Unzip it and run `Clockwise.exe`
- **Android and DeX**: [Clockwise-android.apk](https://github.com/gigachadtrey/clockwise-modded/releases/latest/download/Clockwise-android.apk)
- **Mac**: [Clockwise-macos-universal-intel-arm.dmg](https://github.com/gigachadtrey/clockwise-modded/releases/latest/download/Clockwise-macos-universal-intel-arm.dmg)
- **Linux**: [Clockwise-linux-x64-debian-arch.AppImage](https://github.com/gigachadtrey/clockwise-modded/releases/latest/download/Clockwise-linux-x64-debian-arch.AppImage)
- **PS4** (homebrew, jailbroken consoles): [Clockwise-ps4.pkg](https://github.com/gigachadtrey/clockwise-modded/releases/latest/download/Clockwise-ps4.pkg), from 4.3 on. Port by `@mcfurrying` on Discord, see [ps4/README.md](ps4/README.md)
- [Everything else](https://github.com/gigachadtrey/clockwise-modded/releases/latest)

**Clockwise is by Cici. This mod is by Trey6383, with more by [PrinceSingus](https://github.com/PrinceSingus/clockwise-modded).**

Emoticon is a character from LapFox Trax by Em Essex (Halley Labs), drawn here as a fan version. The Basic Cat is from The Battle Cats by PONOS, and the Basic Bee is drawn after Bee Swarm Simulator by Onett.

**What is Clockwise Studio?** The settings window that comes with the app, nothing extra to download. You pick your friends there, make your own characters, add mods, set up Pet AI and get updates.

## Pet AI

Settings > Pet AI takes any OpenAI-style API address, a key and a model. "Need a free API?" shows how to get a key. Then right-click a friend (press and hold on Android) and pick "Talk to": a text box opens above their head, Enter sends it, and they answer in their speech bubble. Everyone has their own personality (`src/persona.h`).

Switches decide what they may see and do. Window names, window contents and doing things are off at first. When you switch on doing things, they press buttons and type by climbing, stacking up, jumping or flying there, and can plan several timed clicks in one answer. They show you the list of clicks first, unless you switch on No approval mode. They skip password boxes. What they are allowed to see is sent to the API you chose. "Pets can search the web" (off at first, `src/websearch.h`) lets them look things up for you: the words of the search go to exa.ai, Wikipedia or wttr.in. Pets are told to keep names, messages and other private things out of them. The web version has no Pet AI; on Linux, seeing and pressing needs X11 (on Wayland they only talk) and `curl` must be installed; on a Mac, allow Accessibility.

`src/ai.h` holds the shared part, `src/ai_win.h`, `src/ai_mac.h`, `linux/ai_linux.h` and `android/` the rest. `src/update.h` is the updater. After changing the tutorial in `ui/tutorial/`, run `python3 tools/embed_tutorial.py`.

---

## Mods

Clockwise reads small Lua files from a `mods` folder (Settings, Mods opens it). They can add moves, props, menu entries, options, lines and skills for Pet AI, in a sandbox without files or network. [mods/README.md](mods/README.md) explains all of it and `mods/` has examples. The engine side is `src/mods.h`, `src/mods.lua` and Lua itself in `src/lua/`; run `python3 tools/embed_mods.py` after changing the examples, the README or `mods.lua`.

## Source notes (from the original Windows version)

Windows desktop pets (shimeji-style) in plain C, with the characters drawn as vector art in Python.
Nine characters: Clockwise (with his teen head), Counterclockwise, Mina, Yottsu, Brandon, Gabrielle, Cici, Elia, No Name.

## Folders

| Path | What it is |
|---|---|
| `src/core.h` | **Everything the pets do**, with no Windows code in it: behaviour, rigid-body ragdoll physics glue, window hanging, ledge sitting, pet-to-pet collisions, talking to each other, accessories, gun mode. Most of the behaviour and physics come from Trey's Linux port. |
| `src/main.c` | The Windows side only: layered windows, speech bubbles, menus, tray icon, mouse input, 60 Hz timing, the blood layer, gunshot sounds, custom pictures (GDI+), settings.ini |
| `src/physics.h` | Trey's 2D rigid-body engine: pixel-accurate outlines, joints with limits, friction, bounce, the mouse "pin" |
| `src/lines.h` | Everything they say: line lists per character and situation, conversations, who shouts what when someone is thrown or goes down |
| `src/gore.h` | Blood: droplets, stains on the taskbar and window tops, pools, wounds, the weapons table |
| `src/wear.h`, `src/sprites.h` | Where accessories sit on the head/face/neck; rotated sprite drawing |
| `src/pixels.h`, `src/puff.*` | Image helpers (RLE, resizing, bubble shape) and Mark Adler's inflate |
| `src/frames.h`, `src/frames_data.c` | **Generated** by `art/export.py`: every frame, the six ragdoll layers per pose, joints, accessories. The pixels live in `res/Clockwise.dat` and `res/art/*.bin`; `src/art_blobs.c` builds them in (Windows uses resources). To draw a character again, on Linux or a Mac: `sh tools/render.sh brandon` (or `all`; Linux needs `libcairo2-dev`). `tools/draw/` is the stand-in for Apple's drawing library that makes that work |
| `res/Clockwise.dat` | **Generated** by `art/export.py` too: the same compressed art, which `res/app.rc` embeds into the exe as resource 100 (an old `Clockwise.dat` next to the exe is still accepted as a fallback) |
| `art/render.py`, `art/poses.py` | The vector rig and the pose library |
| `art/newchars.py` | Brandon, Gabrielle, Cici, Elia, No Name: clothes, bodies, heads |
| `art/accessories.py` | The built-in accessories and how each head fits them |
| `art/newlines.py` | Writes the new characters' lines and the 9x9 reaction tables (already merged into `src/lines.h`) |
| `tests/test_core.c` | Headless test: runs `core.h` on a fake desktop with scripted mouse/windows and writes a video |
| `tests/physics_test.c` | Trey's unit tests for `physics.h` |
| `linux/` | Trey's Linux/X11 version as it was (not updated: it still expects the old art export) |

## Build the exe

You get one file, **Clockwise.exe**. The art is built into it (as a resource), so nothing else has to sit next to it.

- Windows: double-click `build.bat`. It uses MinGW-w64 `gcc` if it's on your PATH (e.g. [w64devkit](https://github.com/skeeto/w64devkit) or MSYS2), otherwise Zig (`winget install zig.zig`).
- Linux/macOS: `./build.sh` cross-compiles the same files (`sudo apt install gcc-mingw-w64-x86-64`, or `brew install mingw-w64`).

Note on a single exe: an earlier single-file build was flagged by Windows Defender's guessing scanner (a small program carrying a big packed blob looks like malware hiding a payload) when built with Zig. The art now goes in as a normal Windows resource and the build uses MinGW, which helps, but if Defender complains, tell it the file is yours. Original note, kept for history: Windows Defender's guessing scanner flagged an earlier single 11 MB exe (a small program carrying a big packed blob looks like malware hiding a payload) built with Zig. Keeping the art in `Clockwise.dat`, linking every Windows library normally, and building with MinGW keeps the exe looking like the ordinary program it is.

## Change the art

```
cd art
pip install cairocffi pillow numpy
python preview.py out.png brandon,cici stand,walk1,sit      # look at a few frames
python export.py                                            # regenerate frames.h, frames_data.c (copy into src/) and Clockwise.dat (copy into res/)
```

## Test without Windows

```
cc -O2 -Isrc tests/test_core.c src/frames_data.c src/art_blobs.c src/puff.c -lm -o /tmp/tc
/tmp/tc out.mp4 all      # throw, window jump, gun mode, death + revive   (also: hang, new)
```
Speech is printed as it happens; the video shows the fake desktop.

## Where things are in core.h

- **Behaviour:** `choose_next()` (what they do when idle) and `step()` (the 30 ms state machine).
- **Physics:** `phys_frame()` runs every 1/60 s: `fall_frame`, `ragdoll_frame`, `getup_frame`, `drag_frame`, `whang_frame` (hanging from a window), `edge_frame` (sitting on a ledge). `limbs_begin()` splits him into torso/head/arms/legs.
- **Throws:** `end_drag()`; `window_dice()` decides which window tops catch a thrown pet.
- **Hanging out:** `go_hang_out()`, `start_talk/hug/tag/comfort()`; the `ST_TALK`/`ST_HUG`/`ST_CHASE`/`ST_FLEE` cases in `step()`.
- **Gun mode:** `shoot_pet()`, `go_down()`, `revive()`, `bleed_tick()`.
- **Accessories:** `acc_rebuild()`, `dressed()` (on frames), `limbs_extras()` (on the ragdoll).
- **Physics toys:** `SET_NAME` / `SET_OPT` / `settings_apply()`.

---

## 2026 update (all three systems)

New friends **Trey**, **Circuit**, **Pierre**, **Rock**, **Kai**, **Playerz**, **Dew**, **Maxi**, **Aaden** and **Singus**, friends that may grab your mouse pointer, *Bring all friends*, longer speech bubbles, Big by default,
and a new Linux front-end on the shared engine. See **UPDATE-INSTRUCTIONS.md** for how to update macOS, Windows and Linux.

## Actions

Every character has one of their own (`src/uniques.h`); there are two-, three- and four-pet games and the aimed ones
(`src/gangs.h`); Kai's flight, Yottsu's helicopter, Trey's head hops and jumping at pets who hang off windows
(`src/tricks.h`); Aaden telling Trey to work on jumpline, which gets him lasered across the screen (`src/gangs.h`); and towers that hang from the top bar or join it to the floor (`src/towers.h`). They happen on their own.

## Android

`android/` is the Android version: the same engine (`core.h`) with every pet in its own overlay window over your other apps, including on Samsung DeX (open the app on the monitor). Install `Clockwise-android.apk`, open it, press Allow in the red Permissions tab, and they come out. Drag and throw with a finger, tap to poke, double tap, press and hold or right-click for the menu; the app itself has friends, settings and each pet's menu; tap the notification to send everyone home. Pets are slightly see-through unless you turn on the optional "Clockwise" accessibility service. That service also lets them read and press buttons, but only when the matching switches in Pet AI are on. Android's own Settings app hides everyone while it is open. There are no windows to stand on, pets cannot carry your pointer off, and custom images are not supported. GitHub Actions builds it with `android/build-apk.sh` (plain SDK + NDK, no Gradle).

## Windows Phone (Windows 10 Mobile)

`windowsphone/` is a Universal Windows Platform app for Windows 10 Mobile (it also runs in a phone-sized window on Windows 10 PCs). It uses the same engine and art as the web version inside a UWP `WebView`, with a phone Start screen of tiles that the friends stand on, jump to and climb. Touch controls work: drag and throw, hold still on a friend for his menu, tap Settings for characters and options. Pets stay inside the app window: Windows Phone and Windows 10 Mobile do not let an app draw over other apps. Windows Phone 8.1 cannot run it (no WebAssembly and no asm.js support in its browser). See [windowsphone/README.md](windowsphone/README.md) to build and deploy it. The engine files are fetched from the v3.3 release, plus an optional asm.js build of the shared C source for Windows 10 Mobile 1709's EdgeHTML 15.

## Mac: permission that survives updates

`build-macos.sh` signs the app with a requirement that names it by its ID (`com.clockwise.desktop-pets`) instead of by one build's hash, so macOS keeps the Accessibility permission when the app is replaced by a newer build. Versions up to v1.7 did not do this: when moving from one of those, remove the old Clockwise entry in System Settings, Privacy & Security, Accessibility once and allow the new one.

## Haiku, installer, Discord and updates

From [PrinceSingus's fork](https://github.com/PrinceSingus/clockwise-modded): `haiku/` is a Haiku version (build with `sh haiku/build-haiku.sh`; no sound yet), releases carry a Windows MSI installer, Windows asks GitHub at start whether a newer release exists, and Windows, Mac and Linux show a Discord status while Discord is running (untick **Discord status** in a pet's menu to turn it off).

## Character creator and settings window

The desktop apps open a window at start (turn that off under General): friends, size and behaviour, gun and rope, physics, and a **Character creator**. Make a character from one picture (loop around each limb) or one picture per part, give every kind of line at least one entry (commas or new lines), and borrow one of the others' actions. Up to 8. Export turns one into a `.clockchar` file (the file Clockwise keeps, unchanged) that anybody can import. It is one page, `ui/studio.html` (run `python3 tools/embed_ui.py` after editing it), shown by a web view on Mac and Android, an Edge or Chromium app window on Windows and Linux (served to this computer only, behind a random token), and by `cwOpenMenu()` on the web. Haiku has no settings window yet.
