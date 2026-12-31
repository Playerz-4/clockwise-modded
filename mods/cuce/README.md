# Circuit's Usage of Clockwork Engineering (C.U.C.E) 1.0

A base mod for Clockwise. It adds a small library (like Glue Library), built-in
devices, an addon API and a small script language.

Author: GooberSoyona
Version: 1.0

## Install

1. Copy the `CUCE` folder (or `CUCE-1.0.zip`) into the Clockwise mods folder.
   On Windows: Settings -> Mods -> Open folder.
2. Reload the mod. Look for **C.U.C.E** and **C.U.C.E: Addons** in the
   right-click menu of a pet.

The mod folder must stay under 32 MB. Keep the folder name as `CUCE` when you
unpack the zip.

## Built-in devices

Open the right-click menu of a pet, then **C.U.C.E**.

- **Yamato Cannon** - click a pet to give it the cannon. Click the pet again
  to start and stop the held missile barrage. Rub the pet for the alt-fire
  bomb (it kills everyone inside the blast radius). Hold sprites and sounds
  follow the original Yamato.
- **Clockwork Sentry** - deploys a small gear turret near the pet. It shoots
  nearby pets for a while. Click a sentry to pack it up. **Remove all
  sentries** removes every sentry.
- **Clockwork Grapnel** - click a pet to equip the grapnel. Click again to
  hook the nearest pet, pull them over and trip them.
- **C.U.C.E: status** - says how many devices are ready and logs the list.

## Addons (C.U.C.E: Addons)

- **Spark Coil** - give it to a pet, then click the pet to zap the nearest
  pet with a beam. The demo damage can be set on the Mods page.
- **Giant Speakers** - a Boombox alternative.
  - Pick **Giant Speakers**. Two giant speakers fall from the sky, one on
    the left and one on the right, and land on the ground.
  - The lights and speaker cones change colour on the beat, and every pet
    on screen dances while the song plays.
  - Click a speaker to toggle the show on or off. Turn it off to cut the
    sound and stop everyone's actions right away.
  - Pick **Giant Speakers** in the menu again to remove the speakers.
  - There is no built-in song. Import any song first (see below).

The built-in copy has no song. To use your own, copy this mod into a folder and add `sounds/gs_001.wav` (and so on) with `giant_speakers_track.lua`, using the importer from GooberSoyona's download.

## C.U.C.E script language

Run scripts from another mod or the log:

```lua
C.script("give yamato Trey; repeat 3; fire Trey; wait 1; end")
```

Other mods can send a message through Clockwise:

```lua
cw.send("cuce", "give yamato Trey; use yamato Trey")
```

Words:

- `give <device> <pet>` / `equip <device> <pet>`
- `use <device> <pet> [target]` / `click <device> <pet> [target]`
- `alt <device> <pet> [target]` / `rub <device> <pet> [target]`
- `fire <pet> [alt]`
- `giveall <device>`
- `say <pet> <text...>` / `log <text...>`
- `spawn <pet>` / `heal <pet>` / `kill <pet> [by]`
- `face <pet> <target>` / `move <pet> <x> <y>`
- `push <pet> <right> <up>` / `teleport <pet> <x> [y]`
- `blast <x> <y> [radius] [damage]`
- `burst <x> <y> [count] [color]`
- `wait <seconds>`
- `set <name> <value...>`
- `repeat <n> ... end`
- `if <check> ... else ... end`
  Checks: `holding <device> <pet>`, `alive <pet>`, `dead <pet>`, `flag <name>`
- `devices` / `device <id>` / `hooks` / `help`
- Addon words: `spark <pet> [target]`, `speakers <pet>`

`$name` or `${name}` puts a `set` value into a later word.

## Addon API

Addons call only C.U.C.E functions. `CUCE/cuce.lua` wraps Clockwise calls.

```lua
local C = require "cuce"

C.register{
  id = "my_device",
  name = "My Device",
  about = "What it does.",
  give = function(pet) C.say(pet, "ready") return true end,
  use = function(pet, target) end,
}
```

Common functions:

- `C.register{ id, name, about, give, use, alt, click, rub, group }` - new
  device and menu line in **C.U.C.E: Addons**
- `C.option{ id, name, default, min, max, step, choices, about }` - Mods page
  setting
- `C.hold(pet, id, drawable, opts)` / `C.tip(pet)`
- `C.alive(pet)` / `C.say(pet, text, secs)` / `C.face(pet, target)`
- `C.beam(pet, target, opts)` / `C.nearest(pet, distance)` / `C.find(name)`
- `C.blast(x, y, opts)` / `C.hurt(pet, dmg, by)` / `C.burst(x, y, opts)`
- `C.image(path)` / `C.sound(path)` / `C.sound_stop()` / `C.sheet(...)`
- `C.after(secs, fn)` / `C.every(secs, fn)` / `C.run(fn)` / `C.time()`
- `C.menu(name, fn, opts)` / `C.tool{ name, about, run }`
- `C.on(event, fn)` / `C.emit(event, ...)` / `C.command(name, fn)`
- `C.screen()` / `C.pets()` / `C.near(x, y, dist, except)` / `C.mod(def)`
- `C.act(pet, def)` / `C.dance(pet)` / `C.stop(pet)` / `C.resize(pet, scale)`
- `C.giant_head(pet, opts)` / `C.script(text)` / `C.addon(name, setup)`
- `C.get(id)` / `C.log(...)`

Events: `equip`, `trigger`, `blast`, `device_registered`, `spark`,
`giant_speakers`, plus your own. Script words from addons:
`C.command("word", function(words) ... end)`.

See `sparkcoil.lua` for a small example addon and `giantspeakers.lua` for a
bigger one.

