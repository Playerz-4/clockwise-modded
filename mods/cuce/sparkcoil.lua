-- Example addon for C.U.C.E, using ONLY C.U.C.E calls (no cw.* calls).
-- Copy this file into CUCE/, change it, then load it in main.lua with:
--   C.addon("yourname", function() require "yourfile" end)
--
-- C.U.C.E API for addons:
--   C.register{ id, name, about, give, use, alt, click, rub }  new device + menu line
--   C.option{ id, name, default, min, max, step, choices, about }  Mods page setting
--   C.hold(pet, id, drawable, opts)   put a device in the hand
--   C.tip(pet)                        where the held thing points
--   C.alive(pet)  C.say(pet, text, seconds)  C.face(pet, target)
--   C.beam(pet, target, opts)         ray with colour, damage and sound
--   C.nearest(pet, distance)  C.find(name)  C.blast(x, y, opts)  C.hurt(pet, dmg, by)
--   C.image(path)  C.sound(path)  C.sheet(frames, x, y, height, secs, opts)
--   C.after(secs, fn)  C.every(secs, fn)  C.run(fn)
--   C.menu(name, fn, opts)  C.tool{ name, about, run }
--   C.on(event, fn)  C.emit(event, ...)  C.command(name, fn)
--   C.run_script(text) or C.script(text)   C.addon(name, setup)  C.get(id)
-- Events: equip, trigger, blast, device_registered, plus your own.
-- Script words addons can use: give, use, alt, fire, repeat, if, set, say,
--   giveall, devices, device, hooks, help, and any word from C.command.
local C = require "cuce"

local energy = C.option{ id = "spark_energy", name = "Demo coil damage", default = 10, min = 1, max = 40 }

local function draw_coil(g, t)
  g.box(2, -5, 22, 10, "#8a5a1e")
  g.box(4, -2, 18, 4, "#d9a63a")
  g.disc(25, 0, 7, "#b87333")
  g.disc(25, 0, 3 + math.abs(math.sin(t * 12)) * 2, "#7df9ff")
end

local function give(pet)
  if not C.alive(pet) then return false end
  if C.active_id(pet) == "spark" then
    C.say(pet, "spark coil ready", 1.5)
    return true
  end
  local held = C.hold(pet, "spark", draw_coil, { reach_out = 34, up = 5 })
  if not held then
    C.say(pet, "my hands are full", 1.5)
    return false
  end
  C.say(pet, "spark coil ready", 2)
  return true
end

local function zap(pet, target)
  if not C.alive(pet) or C.active_id(pet) ~= "spark" then return false end
  local o = target
  if o and (o == pet or o.dead) then o = nil end
  if not o then o = C.nearest(pet, 420) end
  if not o then
    C.say(pet, "nothing to zap", 1.5)
    return false
  end
  C.face(pet, o)
  C.beam(pet, o, {
    color = "#7df9ff", core = "white", width = 5, life = 0.25,
    damage = energy(), from = "hand", sound = "laser",
  })
  C.emit("spark", pet, o)
  return true
end

C.register{
  id = "spark",
  name = "Spark Coil",
  about = "A sample addon device. Click a pet holding it to zap the nearest pet.",
  give = give,
  use = zap,
  click = zap,
}

-- Add a word to the script language: spark <pet> [target]
C.command("spark", function(w)
  local pet = C.find(w[2])
  if pet then zap(pet, C.find(w[3])) end
  return true
end)

-- A sample hook. Other addons can listen with C.on("spark", ...).
C.on("spark", function(pet, target)
  C.log("spark", pet and pet.name or "?", "->", target and target.name or "?")
end)
