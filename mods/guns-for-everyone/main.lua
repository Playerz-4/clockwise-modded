-- Guns for Everyone 4.1: one gun or a gun for everybody. A gunfight on their feet, with the program's own wounds, blood and deaths. Who is shot dead stays down.
cw.mod{ name = "Guns for Everyone", about = "One pet or everybody gets a gun in their hand. They stand and shoot it out, and whoever dies stays down.", author = "Freebuff", version = "4.1" }
if (cw.api or 0) < 4 then error("this mod needs Clockwise 3.8 or newer") end

---------------------------------------------------------------- settings
local weapon  = cw.option{ id = "weapon", name = "Weapon", choices = { "Mixed", "Pistol", "Shotgun", "Machine gun", "Knife" }, default = "Mixed" }
local skin    = cw.option{ id = "gun_skin", name = "Pistol skin", choices = { "Real", "Steel", "Gold", "Neon", "Pink", "Emerald" }, default = "Real" }
local size    = cw.option{ id = "gun_size", name = "Gun size", default = 100, min = 60, max = 250, step = 10, about = "In percent." }
local damage  = cw.option{ id = "damage", name = "Damage", default = 18, min = 5, max = 100, step = 1, about = "Of 100. At 0 health they really die." }
local rate    = cw.option{ id = "fire_rate", name = "Seconds between shots", default = 0.5, min = 0.1, max = 2.5, step = 0.05 }
local auto    = cw.option{ id = "auto_fight", name = "Pets fight on their own", default = true, about = "Off: they only shoot when you choose Everybody shoot." }
local back    = cw.option{ id = "back_up", name = "Get up again after", default = 0, min = 0, max = 120, step = 5, about = "Seconds. 0: whoever dies stays down until you revive them." }
local talk    = cw.option{ id = "react", name = "They talk about it", default = true }
local sound   = cw.option{ id = "sound", name = "Gun sounds", default = true }
local start   = cw.option{ id = "start_armed", name = "Guns at startup", default = false }

-- the pictures: the hand is at x, y from their middle; tip and up: where the end of the barrel is from the hand
local SKINS = { "Real", "Steel", "Gold", "Neon", "Pink", "Emerald" }
local GUNS = {
  pistol          = { image = cw.image("textures/pistol.png", { columns = 6 }), height = 26, x = 10, y = 0, tip = 24, up = 6.5, mag = 6, every = 1, back = 13, hits = 1 },
  shotgun         = { image = cw.image("textures/shotgun.png"), height = 26, x = 9, y = 0, tip = 46, up = 5.5, mag = 2, every = 2, back = 22, hits = 2 },
  ["machine gun"] = { image = cw.image("textures/machinegun.png"), height = 33, x = 8, y = -2.5, tip = 40, up = 4.7, mag = 12, every = 0.2, back = 4, hits = 1 / 3 },
  knife           = { image = cw.image("textures/knife.png"), height = 14, x = 8.5, y = 0, tip = 28, up = 0, mag = 1, every = 1.6, back = 0, hits = 2 },
}
local KINDS = { "pistol", "pistol", "shotgun", "machine gun", "knife" }
local function pick(t) return t[math.random(#t)] end
local TAUNTS = { "say hello to my little friend", "draw!", "hands up", "pew pew", "i have a gun now", "i found this" }
local WINS   = { "gotcha", "bullseye", "too slow", "i love this thing", "next!", "bingo" }
local SORRY  = { "medic!", "i'm hit!", "not cool!" }

---------------------------------------------------------------- guns
local on, ammo, wait, flinch = false, {}, {}, {}
local function arm(p)
  if p:holding() then return p:holding() end
  local kind = weapon() == "Mixed" and pick(KINDS) or weapon():lower(); local g, skin_n = GUNS[kind], 1
  for i, n in ipairs(SKINS) do if n == skin() then skin_n = i end end
  ammo[p.id] = g.mag
  return p:hold(g.image, { weapon = kind, height = g.height, x = g.x, y = g.y, reach_out = g.tip, up = g.up, size = size() / 100, frame = kind == "pistol" and skin_n - 1 or 0 })
end
-- whoever has a gun comes first. When only some have one ("Spawn gun"), the others are targets too
local function target(p)
  local other
  for _, o in ipairs(cw.near(p.x, p.y, 5000, p)) do
    if not o.dead and not o.held and not o.hidden and o.on_ground then
      if o:holding() then return o end
      other = other or o
    end
  end
  return not on and other or nil
end
local function armed() if on then return true end for _, p in ipairs(cw.pets()) do if p:holding() then return true end end return false end
local function streak(k) k.line(-30, 0, 6, 0, "#ffe9a0", 1.6) k.line(-10, 0, 6, 0, "white", 1.2) end

-- what comes out of the gun apart from the bullet: a flash, and the empty shell
local function bang(p, gun, kind)
  local x, y, a = gun:tip(); local f, s = p.facing, p.size * size() / 100; local r = kind == "machine gun" and 0.75 or kind == "shotgun" and 1.4 or 1
  local c, n = math.cos(math.rad(a)), math.sin(math.rad(a)); local spin = math.random() * 0.6
  cw.thing{ x = x + f * c * 9 * r * s, y = y - n * 9 * r * s, size = s * r, life = 0.06, reach = 40, stays = true, solid = false, draw = function(k)
    for i = 0, 6 do local w = spin + i * 0.8976; local l = i % 2 == 0 and 17 or 10; k.line(0, 0, math.cos(w) * l, math.sin(w) * l, "#ff9a28", 3) end
    k.dot(0, 0, 8, "#ffc840") k.dot(0, 0, 4.5, "#fffbe0") end }
  if kind ~= "shotgun" then
    cw.thing{ x = p.hand_x + f * 8 * s, y = p.hand_y - 9 * s, vx = -f * (70 + math.random() * 80), vy = -230 - math.random() * 90, size = s, life = 1.6, radius = 2, reach = 8, gravity = 1, bounce = 0.4, solid = false,
      draw = function(k) k.box(-2.4, -1.1, 4.8, 2.2, "#e0b040") end }
  end
end

-- a hit: a wound, and they stay on their feet. The last one: they drop where they stand
local function hit(o, by, kind, dmg, x, y)
  local last = o.hp <= dmg
  o:shot{ weapon = kind, damage = last and math.max(0, o.hp - 1) or dmg, x = x, y = y, from = by, stand = true }
  if last then o:throw((by.x < o.x and 1 or -1) * 130 * o.size, 30) o:kill(by) o:bleed(20) end -- (a nudge, or they would die standing up)
end

---------------------------------------------------------------- the fight: they stand there, raise the gun, aim, fire, reload, and flinch when they are hit
local LOW = -55
local function fight(p, once)
  local gun = p:holding(); if not gun or p.busy or p.dead or p.held or not p.on_ground then return false end
  local kind = gun.weapon; local g, a, o, look, kick, reload, cheer = GUNS[kind], LOW, nil, 0, 0, 0, 0
  local next_shot, left = 0.5 + math.random() * 0.9, once and math.min(g.mag, 3) or math.huge
  local home, last = p.x, 0
  wait[p.id] = nil
  return p:act{ seconds = once and 12 or 600, steady = true, done = function() wait[p.id] = cw.time() + 0.4 end, step = function(q, t)
    if not q:holding() or left <= 0 and kick < 0.5 and a < LOW + 8 then return false end
    local dt = math.min(0.1, t - last); last = t
    if t > look or not o or not o.out or o.dead or not o.on_ground then look = t + 0.5 o = target(q) end
    local others = 0; if not o then for _, e in ipairs(cw.pets()) do if e ~= q and not e.dead then others = others + 1 end end end
    if not o and not once and others == 0 then -- the last one standing
      cheer = cheer + dt
      if cheer < 0.6 then return "aim", LOW end
      if cheer > 3.4 then return false end
      if cheer - dt < 0.6 and talk() then q:say(pick(WINS), 2) end
      return "cheer", math.floor(t * 5) % 2
    end
    cheer = 0
    if o then q.facing = o.x < q.x and -1 or 1 end
    -- hit: a jerk back, and it takes a moment to aim again
    local h = flinch[q.id]
    if h then h.t = h.t + dt; local u = h.t / 0.4; if u >= 1 then flinch[q.id] = nil q.angle = 0 else q.x = math.max(q.left + 25 * q.size, math.min(q.right - 25 * q.size, q.x + h.way * 60 * q.size * dt * (1 - u))) q.angle = -h.way * 9 * math.sin(u * math.pi) if next_shot < t + 0.25 then next_shot = t + 0.25 end end end
    -- the arm
    local aim, d = LOW, 0
    if o then
      d = math.abs(o.x - q.x)
      aim = math.max(-60, math.min(75, math.deg(math.atan((q.y - 66 * q.size) - (o.y - 52 * o.size), math.max(40 * q.size, d)))))
    end
    kick = kick * 0.02 ^ dt
    -- not on top of each other: a few steps apart first, with the gun down
    if o and kind ~= "knife" and t < 5 and reload <= 0 and not flinch[q.id] then
      local n; for _, e in ipairs(cw.near(q.x, q.y, 150 * q.size, q)) do if not e.dead and e.on_ground and (e.id < q.id or e.x ~= q.x) then n = e break end end
      if n then
        local way = (n.x < q.x or n.x == q.x and n.id < q.id) and 1 or -1; local was = q.x
        q.x = math.max(q.left + 25 * q.size, math.min(q.right - 25 * q.size, was + way * 80 * q.size * dt))
        if q.x ~= was then q.facing = way; a = LOW; if next_shot < t + 0.6 then next_shot = t + 0.6 end return "walk", math.floor(t * 9) end
      end
    end
    if reload > 0 then
      reload = reload - dt; aim = 35; if reload <= 0 then ammo[q.id] = g.mag end
    elseif left <= 0 or t < next_shot - 0.55 and (ammo[q.id] or 0) == g.mag then aim = LOW end
    a = a + (aim - a) * (1 - 0.0008 ^ dt)
    if kind == "knife" then
      if o and d > 70 * q.size and left > 0 then -- up to them first
        local was = q.x; q.x = math.max(q.left + 25 * q.size, math.min(q.right - 25 * q.size, was + q.facing * 190 * q.size * dt))
        if q.x ~= was then return "walk", math.floor(t * 9) end
      elseif o and t >= next_shot and left > 0 then next_shot = t + g.every; kick = 100; left = left - 1; if sound() then cw.sound("knife") end hit(o, q, kind, damage() * g.hits, o.x - q.facing * 8 * o.size, o.y - 58 * o.size) end
      return "aim", kick > 25 and -10 or 60
    end
    if o and left > 0 and reload <= 0 and t >= next_shot and math.abs(a - aim) < 7 and not flinch[q.id] then
      next_shot = t + (kind == "machine gun" and 0.11 or rate() * g.every); kick = g.back; left = left - 1; ammo[q.id] = (ammo[q.id] or g.mag) - 1
      local aimed_at = o -- the bullet flies on past everybody else, and past whoever is in the air: nobody is juggled
      local x_way = (q.x < o.x and -8 or 8) * o.size
      if d < (g.tip * size() / 100 + 60) * q.size then -- so close that the barrel is past them
        if sound() then cw.sound(kind) end hit(o, q, kind, damage() * g.hits, o.x + x_way, o.y - (45 + math.random() * 25) * o.size)
      else q:fire(o, { weapon = kind, damage = damage() * g.hits, stand = true, sound = sound(), flash = false, spread = kind == "shotgun" and 10 or 4, draw = streak, speed = 3400,
        hit = function(it, who) 
          if who ~= aimed_at or who.dead or not who.on_ground then return true end
          hit(who, q, kind, damage() * g.hits / (kind == "shotgun" and 5 or 1), who.x + (q.x < who.x and -8 or 8) * who.size, math.max(who.y - 105 * who.size, math.min(who.y - 8 * who.size, it.y))) return false
        end }) end
      bang(q, gun, kind)
      if talk() and not q.saying and math.random(12) == 1 then q:say(pick(TAUNTS), 1.6) end
      if ammo[q.id] <= 0 then reload = 1.3 + math.random() * 0.6; next_shot = t + reload + 0.5 + math.random() * 0.8 end
    end
    local up = math.floor(math.max(-60, math.min(85, a + kick)) / 5 + 0.5) * 5
    if kind == "pistol" then return "aim", up end
    return { arm = 90 + up, reach = 1.1, back_arm = 62 + up, back_forearm = 22, leg = 14, back_leg = -14 } -- both hands
  end }
end
cw.every(0.2, function()
  if on then for _, p in ipairs(cw.pets()) do if not p.dead and not p:holding() and not p.held then arm(p) end end end
  if not auto() then return end
  for _, p in ipairs(cw.pets()) do if not p.dead and not p.busy and p:holding() and cw.time() > (wait[p.id] or 0) and target(p) then fight(p) end end
end)

---------------------------------------------------------------- hits and deaths: the program does the wounds, the blood and the falling
cw.on("shot", function(p)
  if p.dead or not armed() then return end
  local o = target(p); local way = o and o.x > p.x and -1 or 1
  if p:holding() then flinch[p.id] = { t = 0, way = way }
  elseif not p.busy then p:walk_to(math.max(p.left + 40, math.min(p.right - 40, p.x + way * 500)), true) end -- (no gun: run)
  if talk() and not p.saying and math.random(4) == 1 then p:say(pick(SORRY), 1.3) end
end)
cw.on("die", function(p, by)
  flinch[p.id], ammo[p.id] = nil, nil
  if not armed() then return end
  if by and talk() and math.random(2) == 1 then cw.after(0.6, function() if by.out and not by.dead then by:say(pick(WINS), 1.6) end end) end
  if back() > 0 then cw.after(back(), function() if armed() and p.out and p.dead then p:revive() end end) end
end)
cw.on("spawn", function(p) ammo[p.id], wait[p.id], flinch[p.id] = nil, nil, nil end)

---------------------------------------------------------------- menu and Pet AI
local function guns(p)
  on = true; for _, o in ipairs(cw.pets()) do if not o.dead then pcall(function() o:free() end) arm(o) end end -- (free: whatever they are up to is over)
  if p and not p.dead then p:say("everybody gets a gun!", 1.8) end
end
-- one gun, for this one only
local function gun(p)
  if not p or p.dead then return false end
  if p:holding() then p:say("i already have one", 1.5) return true end
  pcall(function() p:free() end)
  if not arm(p) then return false end
  p:say(pick(TAUNTS), 1.6) return true
end
cw.menu("Spawn gun", gun)
cw.menu("Spawn guns for everyone", guns)
cw.menu("Everybody shoot", function() if not armed() then guns() end for _, p in ipairs(cw.pets()) do if not p.dead and not p.busy and p:holding() then fight(p, true) end end end)
cw.menu("Put the guns away", function(p)
  on = false; for _, o in ipairs(cw.pets()) do local h = o:holding(); if h then o:stop() h:remove() end end
  flinch, wait = {}, {}; if p and not p.dead then p:say("guns away", 1.5) end
end)
cw.menu("Clean up the blood", function() cw.clean() end)
cw.tool{ name = "spawn_gun", about = "you alone get a gun in your hand and shoot at the others", run = function(p) gun(p) end }
cw.tool{ name = "spawn_guns", about = "you give every pet on the screen a gun and everybody shoots each other", run = function(p) guns(p) end }
if start() then cw.after(2, function() if not on then guns() end end) end
