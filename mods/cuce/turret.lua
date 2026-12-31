-- Clockwork Sentry: a deployable gear turret that shoots nearby pets for a while.
local C = require "cuce"

local lifetime = C.option{ id = "sentry_life", name = "Sentry seconds", default = 30, min = 5, max = 180, step = 5 }
local dmg = C.option{ id = "sentry_damage", name = "Sentry damage", default = 8, min = 1, max = 50, step = 1 }
local gap = C.option{ id = "sentry_gap", name = "Sentry seconds between shots", default = 0.75, min = 0.2, max = 3, step = 0.05 }
local most = C.option{ id = "sentry_max", name = "Max sentries", default = 3, min = 1, max = 8 }
local range = 560

local sentries = {}

local function remove_rec(rec)
  for i = #sentries, 1, -1 do
    if sentries[i] == rec then table.remove(sentries, i) end
  end
  rec.dead = true
end

local function deploy(pet)
  if not pet or pet.dead then return false end
  if #sentries >= math.floor(most()) then
    pet:say("too many sentries", 1.5)
    return false
  end
  local s = C.screen()
  local size = pet.size or 1
  local x = pet.x + pet.facing * 90 * size
  x = math.max(s.left + 60, math.min(s.right - 60, x))
  local ground = pet.y
  local rec = {
    by = pet, angle = 0, total = lifetime(), next_shot = 0.6,
    x = x, y = ground - 32,
  }
  sentries[#sentries + 1] = rec
  C.thing{
    x = x, y = ground - 32, life = rec.total, radius = 30, reach = 110, wide = 44, high = 64,
    draw = function(g, t, it)
      local a = rec.angle or 0
      local ca, sa = math.cos(a), math.sin(a)
      for i = 0, 7 do
        local w = t * 1.4 + i * math.pi / 4
        g.line(math.cos(w) * 14, -14 + math.sin(w) * 14, math.cos(w) * 20, -14 + math.sin(w) * 20, "#8a5a1e", 6)
      end
      g.disc(0, -14, 16, "#6b4a1c")
      g.disc(0, -14, 12, "#b87333")
      g.disc(0, -14, 5, "#3d2a10")
      g.line(0, -4, 0, 8, "#5a3a12", 7)
      g.disc(0, 10, 12, "#8a5a1e")
      g.disc(0, 10, 8, "#d9a63a")
      g.dot(0, 10, 4, "#ffe066")
      local bx, by = ca * 8, 10 + sa * 8
      local ex, ey = ca * 36, 10 + sa * 36
      g.line(bx, by, ex, ey, "#6b4a1c", 9)
      g.line(bx, by, ex, ey, "#d9c07a", 4)
      g.disc(ex, ey, 4.5, "#ffcc33")
      if t >= (rec.next_shot or 0) then g.dot(ex, ey, 7, "#fff2a8") end
      g.bar(-20, 28, 40, math.max(0, 1 - t / rec.total), "#ffcc33", 5)
    end,
    step = function(it, t, dt)
      rec.it = it
      if rec.by and not rec.by.out then rec.by = nil end
      local target
      for _, o in ipairs(C.near(it.x, it.y, range, rec.by)) do
        if not o.dead and not o.held then
          target = o
          break
        end
      end
      if target then
        local up = math.atan((it.y + 10) - (target.y - 46 * (target.size or 1)), target.x - it.x)
        local old = rec.angle or 0
        local d = up - old
        while d > math.pi do d = d - math.pi * 2 end
        while d < -math.pi do d = d + math.pi * 2 end
        rec.angle = old + d * math.min(1, dt * 10)
        if t >= rec.next_shot then
          rec.next_shot = t + gap()
          local a = rec.angle
          local mx, my = it.x + math.cos(a) * 36, it.y - math.sin(a) * 36
          C.thing{
            x = mx, y = my, vx = math.cos(a) * 1000, vy = -math.sin(a) * 1000,
            life = 1.2, radius = 9, reach = 34, from = rec.by, spin = 720,
            draw = function(g, tt, bit)
              local ang = math.rad(bit.angle or 0)
              g.disc(0, 0, 5, "#b87333")
              for i = 0, 5 do
                local w = ang + i * math.pi / 3
                g.line(math.cos(w) * 4, math.sin(w) * 4, math.cos(w) * 9, math.sin(w) * 9, "#d9a63a", 3)
              end
              g.dot(0, 0, 3.5, "#fff2a8")
            end,
            hit = function(bit, who)
              if rec.by and who == rec.by then return true end
              C.hurt(who, dmg(), rec.by, bit.x, bit.y, false)
              C.burst(bit.x, bit.y, { count = 7, speed = 260, life = 0.45, gravity = 0.5, colors = { "#ffd34d", "#ff8c1a", "#fff2a8" } })
              return false
            end,
            land = function()
              return false
            end,
          }
          C.sound("pistol")
        end
      end
      return true
    end,
    click = function(it)
      C.burst(it.x, it.y, { count = 16, speed = 380, life = 0.6, gravity = 0.5, colors = { "#ffd34d", "#b87333", "#fff2a8" } })
      remove_rec(rec)
      pcall(function() it:remove() end)
      return false
    end,
    gone = function()
      rec.dead = true
      remove_rec(rec)
    end,
  }
  pet:say("sentry up!", 1.5)
  C.emit("sentry_deploy", pet, x, ground)
  return true
end

local function remove_all(pet)
  local list = {}
  for i = 1, #sentries do list[#list + 1] = sentries[i] end
  sentries = {}
  for _, rec in ipairs(list) do
    rec.dead = true
    if rec.it then pcall(function() rec.it:remove() end) end
  end
  if pet and pet.out and not pet.dead then pet:say("sentries packed away", 1.5) end
end

C.menu("Remove all sentries", function(pet)
  remove_all(pet)
end, { group = "C.U.C.E" })

C.register{
  id = "sentry",
  name = "Clockwork Sentry",
  about = "Deploys a clockwork turret near the pet. It shoots nearby pets for a while. Click a sentry to pack it up.",
  hold = false,
  give = deploy,
  use = deploy,
}

C.tool{
  name = "clockwork_sentry",
  about = "you deploy a clockwork sentry turret that shoots nearby pets",
  run = function(pet)
    return deploy(pet)
  end,
}

C.on("stop", function()
  remove_all()
end)
