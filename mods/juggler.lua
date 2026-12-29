-- Teaches everybody to juggle. Shows: a performance with drawn props, a menu line, and a skill for the Pet AI.
cw.mod{ name = "Juggler", about = "Everybody can juggle. Ask one with Pet AI, or right-click.", author = "Clockwise", version = "1" }

local balls = cw.option{ id = "balls", name = "How many balls", default = 4, min = 2, max = 9 }

local function juggle(pet, seconds)
  local ok = pet:act{
    seconds = seconds or 7,
    pose = "hold",
    draw = function(g, t)
      local n = balls()
      for i = 1, n do
        local a = t * 4 + i * 2 * math.pi / n
        g.disc(math.cos(a) * 26, 105 + math.sin(a) * 34, 5, ({ "red", "yellow", "blue", "green", "pink" })[i % 5 + 1])
      end
    end,
    done = function(p, finished) p:say(finished and "ta-daaa" or "my balls!!") end,
  }
  if not ok then pet:say("not right now") end
end

cw.menu("Juggle", juggle)
cw.tool{ name = "juggle", about = "you juggle some balls", run = function(pet) juggle(pet, 9) end }
