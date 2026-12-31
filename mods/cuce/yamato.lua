-- The Yamato Cannon, 1:1 with the original Decorate actors, kept light:
--   main fire: charge, then a held barrage of homing YAS1 seeker missiles.
--              Each hit bursts into small YAE2 clusters.
--   alt fire:  charge, then one fast YAS3 bomb with a huge YAE2 fireball chain.
-- It uses only C.U.C.E picture sheets and C.U.C.E damage. It makes no
-- cw.burst and no cw.explode, and it draws trails inside the shell itself.
local C = require "cuce"

local blast_radius = C.option{
  id = "yamato_blast_radius", name = "Yamato bomb blast radius", default = 1000,
  min = 200, max = 2600, step = 50, about = "Everyone inside this distance dies from the alt-fire bomb.",
}
local charge_time = C.option{
  id = "yamato_charge", name = "Yamato charge seconds", default = 0.5,
  min = 0.1, max = 2, step = 0.05,
}
local barrage_damage = C.option{
  id = "yamato_barrage_damage", name = "Yamato barrage blast damage", default = 300,
  min = 10, max = 999, step = 10, about = "Damage of one main-fire missile blast.",
}
local barrage_blast = C.option{
  id = "yamato_barrage_blast", name = "Yamato barrage blast radius", default = 200,
  min = 60, max = 600, step = 10,
}
local self_harm = C.option{
  id = "yamato_self_harm", name = "Yamato hurts its owner", default = false,
}

local BARRAGE_RATE = 0.22   -- seconds between missiles while the trigger is held
local MISSILE_SPEED = 1000
local BOMB_SPEED = 1400
local MINI_DAMAGE = 100     -- YamatoBarrageExplode A_Explode(100, 128)
local MINI_RADIUS = 140

local IMG = {
  held = C.image("textures/yamato_held.png"),
  shell = {
    C.image("textures/yamato_shell_a.png"),
    C.image("textures/yamato_shell_b.png"),
  },
  bomb = {
    C.image("textures/yamato_alt_a.png"),
    C.image("textures/yamato_alt_b.png"),
    C.image("textures/yamato_alt_c.png"),
    C.image("textures/yamato_alt_d.png"),
  },
  boom = {},
  flash = {
    C.image("textures/yamato_boom_s_a.png"),
    C.image("textures/yamato_boom_s_b.png"),
    C.image("textures/yamato_boom_s_c.png"),
  },
  alt_boom = C.image("textures/yamato_alt_boom.png"),
}
for i = 1, 21 do
  local ch = string.char(64 + i)
  IMG.boom[ch] = C.image("textures/yamato_boom_" .. string.lower(ch) .. ".png")
end

local function pick(map, s)
  local t = {}
  for i = 1, #s do t[#t + 1] = map[s:sub(i, i)] end
  return t
end

local function boom_frames(s)
  return pick(IMG.boom, s)
end

-- YamatoBarrageExplode: small YAE2 blast, A..O then Q S U. Picture only.
local function boom_mini(x, y, height)
  C.sheet(boom_frames("ABCDEFGHIJKLMNOQSU"), x, y, height or 130, 0.04,
    { alpha = 0.95, fade = true })
end

-- YamatoBarrageMissile death: YAE1 flash, YAE2 blast, 4 to 6 small bursts,
-- then one main blast and one small combined blast.
local function missile_boom(x, y, by)
  x, y = C.clamp(x, y)
  local exc = (not self_harm()) and by or nil
  C.blast(x, y, {
    radius = barrage_blast(), damage = barrage_damage(), by = by, except = exc,
  })
  C.blast(x, y, {
    radius = MINI_RADIUS, damage = MINI_DAMAGE, by = by, except = exc,
  })
  C.sheet(IMG.flash, x, y, 190, 0.05, { grow = true, fade = true })
  C.sheet(boom_frames("ACEGIKMOQSU"), x, y, 210, 0.05, { fade = true })
  local n = math.random(4, 6)
  for _ = 1, n do
    local a = math.random() * math.pi * 2
    local d = math.random() * 60
    local ex, ey = C.clamp(x + math.cos(a) * d, y - math.sin(a) * d * 0.7)
    boom_mini(ex, ey, 100 + math.random() * 70)
  end
end

-- YamatoHit: main YAE2 fireball, fades, four cord arms, embers, and the
-- inner lethal blast plus the far outer blast (512 and 3072 in the original).
local function big_boom(x, y, by)
  x, y = C.clamp(x, y)
  local r = math.max(100, blast_radius())
  local exc = (not self_harm()) and by or nil

  C.sheet(boom_frames("ACEGIKMOQSU"), x, y, 360, 0.06, { fade = true })
  C.sheet(IMG.flash, x, y, 280, 0.05, { grow = true, fade = true })
  C.sheet({ IMG.alt_boom }, x, y, 150, 0.1, { fade = true, life = 0.4 })

  for i = 1, 4 do
    C.after(i * 0.08, function()
      local a = math.random() * math.pi * 2
      local d = 40 + math.random() * 150
      local fx, fy = C.clamp(x + math.cos(a) * d, y - math.sin(a) * d * 0.65)
      C.sheet(boom_frames("ABCDEFGHIJKLMNOPQRSTU"), fx, fy,
        130 + math.random() * 100, 0.04, { alpha = 0.8, fade = true })
    end)
  end

  C.blast(x, y, {
    radius = r, damage = 99999, kill = true, by = by, except = exc,
  })
  C.blast(x, y, {
    radius = r * 3, damage = 100, kill = false, by = by, except = exc,
  })

  local dirs = { 0, math.pi * 0.5, math.pi, math.pi * 1.5 }
  for wave = 1, 2 do
    C.after(0.05 + wave * 0.14, function()
      for _, ang in ipairs(dirs) do
        local d = wave * 100
        local ex, ey = C.clamp(x + math.cos(ang) * d, y - math.sin(ang) * d * 0.8)
        C.sheet(boom_frames("ABCDEFGHIJKLMNOQSU"), ex, ey, 130 - wave * 14, 0.045,
          { alpha = 0.85, fade = true })
      end
    end)
  end

  for _ = 1, 3 do
    C.after(0.3 + math.random() * 1.2, function()
      local ex, ey = C.clamp(x + (math.random() - 0.5) * r, y - math.random() * 180)
      C.sheet({ IMG.boom.A }, ex, ey, 70 + math.random() * 40, 0.5,
        { life = 1.0, alpha = 0.5, fade = true, vy = -60, gravity = -0.1 })
    end)
  end

  C.emit("yamato_boom", x, y, by)
end

local function push_hist(hist, x, y, maxn)
  table.insert(hist, 1, { x = x, y = y })
  if #hist > maxn then table.remove(hist) end
end

local function seek_target(it, owner)
  local best, best_d = nil, 660
  for _, o in ipairs(C.near(it.x, it.y, 660, owner)) do
    if not o.dead and not o.held then
      local ty = o.y - 50 * (o.size or 1)
      local d = math.sqrt((o.x - it.x) ^ 2 + (ty - it.y) ^ 2)
      if d < best_d then best, best_d = o, d end
    end
  end
  return best
end

local function launch_missile(pet, x, y, ang)
  local vx, vy = math.cos(ang) * MISSILE_SPEED, -math.sin(ang) * MISSILE_SPEED
  local exploded = false
  local hist = {}
  local lastx, lasty = x, y
  local function boom(it)
    if exploded then return end
    exploded = true
    local bx, by = it.x, it.y
    pcall(function() it:remove() end)
    missile_boom(bx, by, pet)
  end
  C.thing{
    x = x, y = y, vx = vx, vy = vy, life = 3.2, radius = 18, reach = 70, from = pet,
    draw = function(g, t)
      local k = math.floor(t / 0.06) % 2 + 1
      for i = #hist, 1, -1 do
        local h = hist[i]
        local a = (1 - i / (#hist + 1)) * 0.4
        C.pic(g, IMG.flash[(i % 3) + 1], h.x - lastx, lasty - h.y, 38, { alpha = a })
        C.pic(g, IMG.shell[(i % 2) + 1], h.x - lastx, lasty - h.y, 36, { alpha = a * 0.8 })
      end
      C.pic(g, IMG.shell[k], 0, 0, 40)
    end,
    step = function(it, t, dt)
      lastx, lasty = it.x, it.y
      it.pt = (it.pt or 0) + dt
      if it.pt >= 0.05 then
        it.pt = 0
        push_hist(hist, it.x, it.y, 4)
      end
      -- A_SeekerMissile: turn toward the nearest pet, with a limit.
      local o = seek_target(it, pet)
      if o then
        local ty = o.y - 50 * (o.size or 1)
        local want = math.atan(it.y - ty, o.x - it.x)
        local cur = math.atan(-it.vy, it.vx)
        local diff = want - cur
        while diff > math.pi do diff = diff - math.pi * 2 end
        while diff < -math.pi do diff = diff + math.pi * 2 end
        local turn = 4.2 * dt
        if diff > turn then diff = turn elseif diff < -turn then diff = -turn end
        cur = cur + diff
        it.vx, it.vy = math.cos(cur) * MISSILE_SPEED, -math.sin(cur) * MISSILE_SPEED
      end
      if t > 3.0 then boom(it) return false end
      return true
    end,
    hit = function(it) boom(it) return false end,
    land = function(it) boom(it) return false end,
    gone = function(it)
      if not exploded then
        exploded = true
        missile_boom(it.x, it.y, pet)
      end
    end,
  }
  return true
end

-- Alt-fire is 1:1: one YAS3 bomb, one big explosion.
local function launch_bomb(pet, target)
  local x, y = C.tip(pet)
  if not x then return false end
  local tx, ty
  if target and not target.dead then
    tx, ty = target.x, target.y - 50 * (target.size or 1)
  else
    local s = C.screen()
    tx = pet.facing >= 0 and (s.right + 100) or (s.left - 100)
    ty = y - 30
  end
  local ang = math.atan(y - ty, tx - x)
  if target and not target.dead then
    ang = math.max(-0.8, math.min(1.1, ang))
  end
  local vx, vy = math.cos(ang) * BOMB_SPEED, -math.sin(ang) * BOMB_SPEED
  local exploded = false
  local hist = {}
  local lastx, lasty = x, y
  local function boom(it)
    if exploded then return end
    exploded = true
    local bx, by = it.x, it.y
    pcall(function() it:remove() end)
    big_boom(bx, by, pet)
  end
  C.thing{
    x = x, y = y, vx = vx, vy = vy, life = 3.2, radius = 34, reach = 110, from = pet,
    draw = function(g, t)
      local k = math.floor(t / 0.06) % 4 + 1
      for i = #hist, 1, -1 do
        local h = hist[i]
        local a = (1 - i / (#hist + 1)) * 0.55
        C.pic(g, IMG.flash[(i % 3) + 1], h.x - lastx, lasty - h.y, 48, { alpha = a })
        C.pic(g, IMG.shell[(i % 2) + 1], h.x - lastx, lasty - h.y, 32, { alpha = a * 0.5 })
      end
      C.pic(g, IMG.bomb[k], 0, 0, 110, { alpha = 0.95 })
    end,
    step = function(it, t, dt)
      lastx, lasty = it.x, it.y
      it.pt = (it.pt or 0) + dt
      if it.pt >= 0.06 then
        it.pt = 0
        push_hist(hist, it.x, it.y, 5)
      end
      if t > 2.8 then boom(it) return false end
      return true
    end,
    hit = function(it) boom(it) return false end,
    land = function(it) boom(it) return false end,
    gone = function(it)
      if not exploded then
        exploded = true
        big_boom(it.x, it.y, pet)
      end
    end,
  }
  C.emit("yamato_alt", x, y, pet)
  return true
end

local firing, barraging, cooldown, next_shot = {}, {}, {}, {}

local function stop_barrage(name)
  if barraging[name] then
    barraging[name] = nil
    next_shot[name] = nil
    -- Yamato/BarrageEnd, played once when the trigger is let go.
    C.sound("sounds/yamato_charge.wav")
  end
end

local function volley(pet, target)
  local x, y = C.tip(pet)
  if not x then return false end
  local o = target
  if o and (o == pet or o.dead) then o = nil end
  if not o then o = C.nearest(pet) end
  if o then pet.facing = o.x < pet.x and -1 or 1 end
  local base
  if o then
    base = math.atan(y - (o.y - 50 * (o.size or 1)), o.x - x)
    base = math.max(-1.1, math.min(1.1, base))
  else
    base = pet.facing >= 0 and 0.12 or (math.pi - 0.12)
  end
  -- frandom(-10.0, 10.0) spread in the original.
  local spread = math.rad((math.random() - 0.5) * 20)
  launch_missile(pet, x, y, base + spread)
  return true
end

local function begin_charge(pet, target, alt)
  if not pet or pet.dead then return false end
  local h = pet:holding()
  if not h or h.cuce ~= "yamato" then return false end
  if firing[pet.name] then return true end
  if cooldown[pet.name] and C.time() < cooldown[pet.name] then return false end
  stop_barrage(pet.name)
  local o = target
  if o and (o == pet or o.dead) then o = nil end
  if not o then o = C.nearest(pet) end
  if o then pet.facing = o.x < pet.x and -1 or 1 end
  local secs = math.max(0.1, charge_time())
  firing[pet.name] = true
  local ok = pet:act{
    seconds = secs,
    steady = true,
    step = function(p)
      local up = 0
      if o and o.out and not o.dead then
        p.facing = o.x < p.x and -1 or 1
        local dx = math.abs(o.x - p.x)
        local dy = (p.y - 56 * (p.size or 1)) - (o.y - 52 * (o.size or 1))
        up = math.deg(math.atan(dy, math.max(60, dx)))
        up = math.max(-55, math.min(75, up))
        up = math.floor(up / 5 + 0.5) * 5
      end
      return "aim", up
    end,
    draw = function(g, t)
      local part = math.min(1, t / secs)
      g.bar(g.head_x - 20, g.head_y + 30, 40, part, "#ffcc33", 5)
      local mx, my = g.hand_x + 26, g.hand_y + 8
      for i = 0, 5 do
        local k = (t * 2.5 + i / 6) % 1
        local a = k * math.pi * 2
        local rad = (1 - k) * (12 + 22 * part)
        g.dot(mx + math.cos(a) * rad, my + math.sin(a) * rad, 2 + 2.5 * part,
          (i % 2 == 0) and "#ffd34d" or "#ff6a00")
      end
      g.dot(mx, my, 5 + 9 * part, "#fff2a8")
    end,
    done = function(p, finished)
      firing[p.name] = nil
      if not finished then return end
      local live = o
      if live and (live.dead or not live.out) then live = C.nearest(p) end
      if alt then
        launch_bomb(p, live)
        cooldown[p.name] = C.time() + 0.4
      else
        barraging[p.name] = true
        -- Yamato/BarrageLoop, played once when the hold starts.
        C.sound("sounds/yamato_fire.wav")
        volley(p, live)
        next_shot[p.name] = C.time() + BARRAGE_RATE
      end
      C.emit("yamato_fire", p, alt and "alt" or "main")
    end,
  }
  if not ok then
    firing[pet.name] = nil
    return false
  end
  return true
end

local stop_loop = C.every(0.12, function()
  local now = C.time()
  for _, p in ipairs(C.pets()) do
    local h = p:holding()
    if h and h.cuce == "yamato" and not p.dead then
      -- The trigger stays held while the cannon is in hand.
      if barraging[p.name] and not firing[p.name] and not p.busy
          and now >= (next_shot[p.name] or 0) then
        volley(p, nil)
        next_shot[p.name] = now + BARRAGE_RATE
      end
    elseif barraging[p.name] then
      barraging[p.name] = nil
      next_shot[p.name] = nil
    else
      firing[p.name] = nil
      cooldown[p.name] = nil
      next_shot[p.name] = nil
    end
  end
end)

local function on_click(pet, target)
  if not pet or pet.dead then return false end
  local h = pet:holding()
  if not h or h.cuce ~= "yamato" then return false end
  -- One click starts the hold; the next click lets go.
  if barraging[pet.name] then
    stop_barrage(pet.name)
    return true
  end
  if firing[pet.name] then return true end
  return begin_charge(pet, target, false)
end

local function on_rub(pet, target)
  if not pet or pet.dead then return false end
  local h = pet:holding()
  if not h or h.cuce ~= "yamato" then return false end
  if firing[pet.name] then return true end
  return begin_charge(pet, target, true)
end

local function give_yamato(pet)
  if not pet or pet.dead then return false end
  local h = pet:holding()
  if h and h.cuce == "yamato" then C.say(pet, "yamato ready", 1.5) return true end
  local held = C.hold(pet, "yamato", IMG.held, { height = 48, x = 20, y = 2, reach_out = 70, up = 16 })
  if not held then C.say(pet, "my hands are full", 1.5) return false end
  C.say(pet, "yamato cannon online", 2)
  return true
end

C.register{
  id = "yamato",
  name = "Yamato Cannon",
  about = "Click a pet to charge and hold the YAS1 barrage; click again to let go. Rub for the single YAS3 bomb.",
  give = give_yamato,
  use = on_click,
  alt = on_rub,
  click = on_click,
  rub = on_rub,
}

C.menu("Yamato: alt-fire (bomb)", function(pet)
  if pet:holding() and pet:holding().cuce == "yamato" then
    on_rub(pet)
  else
    C.say(pet, "give me the yamato first", 1.5)
  end
end, { group = "C.U.C.E" })

C.menu("Yamato: stop barrages (everyone)", function(pet)
  for _, p in ipairs(C.pets()) do stop_barrage(p.name) end
  if pet and pet.out and not pet.dead then C.say(pet, "trigger released", 1.5) end
end, { group = "C.U.C.E" })

C.tool{
  name = "yamato_cannon",
  about = "you equip the Yamato Cannon and fire a barrage at the nearest pet",
  run = function(pet)
    local h = pet:holding()
    if not h or h.cuce ~= "yamato" then give_yamato(pet) end
    return on_click(pet, nil)
  end,
}

C.on("leave", function(pet)
  firing[pet.name] = nil
  barraging[pet.name] = nil
  cooldown[pet.name] = nil
  next_shot[pet.name] = nil
end)

C.on("die", function(pet)
  firing[pet.name] = nil
  barraging[pet.name] = nil
  next_shot[pet.name] = nil
end)

C.on("stop", function()
  if stop_loop then pcall(stop_loop) end
  firing, barraging, cooldown, next_shot = {}, {}, {}, {}
  for _, p in ipairs(C.pets()) do
    local h = p:holding()
    if h and h.cuce == "yamato" then pcall(function() h:remove() end) end
  end
end)
