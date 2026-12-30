-- Shows how a mod with its own textures works: a folder (or a zip of it) with manifest.json, main.lua and pictures.
local ufo = cw.image("textures/ufo.png", { columns = 4 })          -- four pictures next to each other: the lights go round
local antennas = cw.image("textures/antennas.png")
local often = cw.option{ id = "often", name = "They come on their own", about = "Every few minutes, for somebody who has nothing to do.", default = true }

local worn = {}                                                    -- who has antennas on
local function antennas_on(pet)
  if worn[pet.name] then return end
  worn[pet.name] = pet:carry(antennas, { at = "head", y = 24, height = 26 })
  cw.after(40, function() if worn[pet.name] then worn[pet.name]:remove(); worn[pet.name] = nil end end)
end

local function abduct(pet)
  local ok = pet:act{
    seconds = 7,
    say = "uhh what is that light",
    step = function(p, t)
      local up = t < 1.5 and 0 or t < 3.5 and (t - 1.5) / 2 or t < 5 and 1 or t < 6.5 and (6.5 - t) / 1.5 or 0
      p.lift = up * 90
      p.angle = math.sin(t * 5) * 12 * up
      return up > 0 and "fall" or "stand"
    end,
    draw = function(g, t, p)
      local come = t < 1 and 1 - t or t > 6 and t - 6 or 0         -- in from the side, and away again
      local x, y = come * -160 * p.facing, 215 - p.lift + come * 60 + math.sin(t * 4) * 3
      if t > 1.2 and t < 6 then for i = 0, 5 do g.fill(x - 14 - i * 5, 8, 1.5, y - 20, "#a8ffb0"); g.fill(x + 12 + i * 5, 8, 1.5, y - 20, "#a8ffb0") end end
      g.image(ufo, x, y, { width = 110, frame = math.floor(t * 8), angle = math.sin(t * 3) * 5 })
    end,
    done = function(p, finished) antennas_on(p); p:say(finished and "they asked me about mangoes" or "PUT ME DOWN") end,
  }
  if not ok then pet:say("not right now, aliens") end
end

cw.menu("Send a UFO", abduct)
cw.tool{ name = "ufo", about = "a flying saucer picks you up for a moment", run = abduct }
cw.every(200, function() local p = cw.random_pet(); if often() and p and not p.busy then abduct(p) end end)
