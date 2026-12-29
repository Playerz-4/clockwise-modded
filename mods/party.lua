-- Everybody dances, one after another, and a random hat for each. Right-click a pet: "Start a party".
cw.mod{ name = "Party", about = "Right-click a pet and start a party: hats, dancing, confetti.", author = "Clockwise", version = "1" }

local length = cw.option{ id = "seconds", name = "How long it lasts", default = 8, min = 3, max = 30 }
local hats = { "Party hat", "Crown", "Santa hat", "Top hat", "Beanie" }
local colors = { "red", "yellow", "green", "blue", "pink", "purple" }

local function dance(pet)
  local bits = {}
  for i = 1, 24 do bits[i] = { x = math.random(-60, 60), y = math.random(60, 170), c = colors[i % #colors + 1] } end
  pet:wear(hats[math.random(#hats)])
  pet:act{
    seconds = length(),
    step = function(p, t)
      p.lift = math.abs(math.sin(t * 6)) * 14
      return t % 2 < 1 and "cheer" or "disco", math.floor(t * 4)
    end,
    draw = function(g, t)
      for _, b in ipairs(bits) do g.fill(b.x, (b.y - t * 40) % 170, 4, 4, b.c) end
    end,
    done = function(p) p:say("again again again") end,
  }
end

cw.menu("Start a party", function(pet)
  pet:say("PARTY!!")
  cw.run(function()
    for _, p in ipairs(cw.pets()) do
      if not p.dead then dance(p) end
      cw.wait(0.4)
    end
  end)
end)
