-- Clockwork Grapnel: a handheld gear winch that hooks the nearest pet and reels them over.
local C = require "cuce"

local reach = C.option{ id = "grapnel_reach", name = "Grapnel reach", default = 900, min = 200, max = 2000, step = 50 }
local busy = {}
local last = {}

local function draw_launcher(g, t)
  g.box(2, -5, 24, 10, "#8a5a1e")
  g.box(4, -2, 18, 4, "#d9a63a")
  g.disc(28, 0, 7, "#b87333")
  for i = 0, 5 do
    local a = t * 2 + i * math.pi / 3
    g.line(28 + math.cos(a) * 5, math.sin(a) * 5, 28 + math.cos(a) * 10, math.sin(a) * 10, "#6b4a1c", 2.5)
  end
  g.dot(28, 0, 3, "#ffe066")
end

local function equip(pet)
  if not pet or pet.dead then return false end
  local h = pet:holding()
  if h and h.cuce == "grapnel" then pet:say("grapnel ready", 1.5) return true end
  local held = C.hold(pet, "grapnel", draw_launcher, { reach_out = 38, up = 6 })
  if not held then pet:say("my hands are full", 1.5) return false end
  pet:say("grapnel ready", 2)
  return true
end

local function fire(pet, target)
  if not pet or pet.dead then return false end
  if busy[pet.name] then return false end
  local h = pet:holding()
  if not h or h.cuce ~= "grapnel" then
    pet:say("give me the grapnel first", 1.5)
    return false
  end
  if last[pet.name] and C.time() < last[pet.name] then return false end
  local o = target
  if o and (o == pet or o.dead) then o = nil end
  if not o then o = C.nearest(pet, reach()) end
  if not o then pet:say("nothing in reach", 1.5) return false end
  local dist = pet:distance(o)
  if dist and dist > reach() then pet:say("too far away", 1.5) return false end
  busy[pet.name] = true
  pet.facing = o.x < pet.x and -1 or 1
  local pulled = false
  local start_x, start_y = o.x, o.y
  local s = C.screen()
  local dest_x = pet.x + pet.facing * 78 * (pet.size or 1)
  dest_x = math.max(s.left + 30, math.min(s.right - 30, dest_x))
  local dest_y = pet.y
  local ok = pet:act{
    seconds = 1.4,
    steady = true,
    step = function(p, t)
      if not pulled and t >= 0.32 then
        pulled = true
        if o.out and not o.dead and not o.held then
          local moved = false
          pcall(function() moved = o:leap(dest_x, dest_y) end)
          if not moved then
            pcall(function() o:push((p.x - o.x) * 3, -160) end)
          end
        end
      end
      return pulled and "pull" or "hold", 0
    end,
    draw = function(g, t)
      local hx, hy = g.hand_x + 26, g.hand_y + 2
      local tx, ty
      if o and o.out and not o.dead then
        tx = (o.x - pet.x) * pet.facing
        ty = (pet.y - o.y) + 46 * (o.size or 1)
      else
        tx = (start_x - pet.x) * pet.facing
        ty = (pet.y - start_y) + 46
      end
      local k = math.min(1, t / 0.32)
      local ex = hx + (tx - hx) * k
      local ey = hy + (ty - hy) * k
      g.line(hx, hy, ex, ey, "#5a3a12", 5)
      g.ink(hx, hy, ex, ey, "#d9a63a", 2)
      local dx, dy = ex - hx, ey - hy
      local len = math.sqrt(dx * dx + dy * dy)
      if len > 1 then
        local nx, ny = dx / len, dy / len
        local steps = math.floor(len / 14)
        for i = 1, steps do
          g.dot(hx + nx * (i * 14), hy + ny * (i * 14), 2, "#fff2a8")
        end
      end
      g.disc(ex, ey, 7, "#b87333")
      for i = 0, 5 do
        local a = i * math.pi / 3 + t * 3
        g.line(ex + math.cos(a) * 5, ey + math.sin(a) * 5, ex + math.cos(a) * 12, ey + math.sin(a) * 12, "#8a5a1e", 3)
      end
      g.dot(ex, ey, 3, "#ffe066")
      g.bar(g.head_x - 16, g.head_y + 28, 32, math.min(1, t / 1.4), "#ffcc33", 4)
    end,
    done = function(p, finished)
      busy[p.name] = nil
      last[p.name] = C.time() + 0.6
      if finished and pulled and o and o.out and not o.dead then
        if math.abs(o.x - p.x) < 130 * (p.size or 1) then
          pcall(function() o:ragdoll() end)
          p:say("gotcha", 1.5)
        else
          p:say("almost", 1.5)
        end
        C.emit("grapnel", p, o)
      end
    end,
  }
  if not ok then
    busy[pet.name] = nil
    return false
  end
  return true
end

C.register{
  id = "grapnel",
  name = "Clockwork Grapnel",
  about = "A gear-driven grapnel: click a pet to hook the nearest pet, reel them over and trip them.",
  give = equip,
  use = fire,
  click = fire,
}

C.menu("Grapnel: fire", function(pet)
  if pet:holding() and pet:holding().cuce == "grapnel" then
    fire(pet)
  else
    pet:say("give me the grapnel first", 1.5)
  end
end, { group = "C.U.C.E" })

C.tool{
  name = "clockwork_grapnel",
  about = "you use the Clockwork Grapnel to pull the nearest pet over to you",
  run = function(pet)
    local h = pet:holding()
    if not h or h.cuce ~= "grapnel" then equip(pet) end
    return fire(pet)
  end,
}

C.on("leave", function(pet)
  busy[pet.name] = nil
  last[pet.name] = nil
end)

C.on("stop", function()
  busy, last = {}, {}
  for _, p in ipairs(C.pets()) do
    local h = p:holding()
    if h and h.cuce == "grapnel" then pcall(function() h:remove() end) end
  end
end)
