-- Two things in the right-click menu: a P-80 Shooting Star that any pet can fly and fight with, and laser duels between the worthy.
-- The pictures: 0 to 8 tilted (4 is level), 9 to 16 turning towards you, 17 to 19 the wheels coming out
local plane = cw.image("textures/p80.png", { columns = 4, rows = 5 })
local red = cw.image("textures/red.png", { columns = 4, rows = 5 })

local rounds   = cw.option{ id = "rounds", name = "How long they fly", about = "How often they turn round before they land", default = 6, min = 2, max = 20 }
local fights   = cw.option{ id = "fights", name = "Dogfights", about = "Somebody else takes off in a red one and they fight", default = true }
local tough    = cw.option{ id = "tough", name = "How much a plane can take", about = "Hits until it goes down", default = 14, min = 4, max = 40 }
local through  = cw.option{ id = "through", name = "Out one side, in the other", about = "How often they fly through the side of the screen, in percent", default = 20, min = 0, max = 100 }
local everyone = cw.option{ id = "everyone", name = "Everybody is worthy", about = "Off: only the ones with the right eyes for it, and whoever is evil", default = false }

-- ---------------------------------------------------------------- the plane
local NEW = (cw.api or 0) >= 3                                     -- from Clockwise 3.6 on: both halves at the sides, bullets and explosions as things of their own
local WIDE, RIM = 300, NEW and 19 or 24                            -- how wide the picture is, and how high its middle is over the pilot's feet
local SEATS = { [0] = 27.4, 27.4, 27.4, 27.4, 27.4, 27.4, 27.4, 27.4, 27.4, 26.5, 24.1, 20.4, 15.6, 10.1, 4.3, -1.5, -6.9, 27.4, 27.4, 27.4 }      -- where the cockpit is in each picture
local hello = { "chocks away!", "ready for takeoff", "i read half the manual", "this is your captain speaking", "where are the brakes" }
local after = { "smooth landing", "again!", "i need fuel", "did you see that??", "10 out of 10 pilot" }
local challenge = { "oh it's ON", "get out of MY sky", "bogey at 12 o'clock", "i'm coming for you" }
local flying, shots = {}, {}
local deg, sin, cos, abs, min, max, floor, random, pi = math.deg, math.sin, math.cos, math.abs, math.min, math.max, math.floor, math.random, math.pi
local function pick(t) return t[random(#t)] end
local function clamp(v, a, b) return v < a and a or v > b and b or v end
local function ease(u) u = clamp(u, 0, 1) return u * u * (3 - 2 * u) end
local function toward(v, goal, k) return v + (goal - v) * min(1, k) end

local function count() local n = 0 for _ in pairs(flying) do n = n + 1 end return n end
local function alive(f) return f and flying[f.pet.name] == f and f.phase == "fly" and f.hp > 0 end
local function foe_of(f)                                           -- the nearest other plane that is still in one piece
  local best, bd
  for _, o in pairs(flying) do
    if o ~= f and alive(o) then local d = abs(o.x - f.x) / f.size + abs(o.h - f.h) if not bd or d < bd then best, bd = o, d end end
  end
  return best
end

-- a place on the plane (forward and up from the middle of it) on the screen: x, and the height over the floor
local function spot(f, fwd, up)
  local a = f.angle
  return f.x + (fwd * cos(a) - up * sin(a)) * f.flip * f.size, f.h + f.rim + fwd * sin(a) + up * cos(a)
end
local function puff(f, x, h, o) if NEW then cw.burst(x, cw.screen().bottom - h * f.size, o) end end

local function got_hit(o, by, x, h)
  o.hp = o.hp - 1; o.flash = 0.12; o.hx, o.hh = (x - o.x) / o.size, h - o.h
  puff(o, x, h, { count = 7, speed = 150, life = 0.4, dot = 3, colors = { "#fff6c0", "gold", "orange" } })
  if o.hp <= 0 then
    o.phase, o.t0 = "down", o.now; by.kills = by.kills + 1; by.won = by.now
    by.pet:say(pick{ "GOT HIM", "splash one!", "sit down", "too easy" }, 2) o.pet:say(pick{ "I'M HIT I'M HIT", "MAYDAY MAYDAY", "not the engine", "AAAAAA" }, 2)
    puff(o, x, h, { count = 24, speed = 260, life = 0.8, dot = 6, colors = { "orange", "gold", "#50505a", "red" } })
  elseif random(5) == 1 then o.pet:say(pick{ "hey!!", "that was my wing", "is that smoke", "ok that one hurt", "you scratched the paint" }, 1.5) end
end
-- one bullet, one step: does it touch a plane?
local function bullet(b, dt)
  local x0, h0 = b.x, b.h
  b.x, b.h, b.t = b.x + b.vx * b.size * dt, b.h + b.vh * dt, b.t + dt
  if b.t > 1.3 or b.h < 0 then return false end
  for _, o in pairs(flying) do
    if o ~= b.by and (alive(o) or o.phase == "down") then
      for i = 0, 3 do                                              -- it is fast: look at the way, too
        local dx, dh = (x0 + (b.x - x0) * i / 3 - o.x) / o.size, h0 + (b.h - h0) * i / 3 - o.h - o.rim
        local a = o.angle; local fwd, up = dx * o.flip * cos(a) + dh * sin(a), -dx * o.flip * sin(a) + dh * cos(a)
        if (fwd / 122) ^ 2 + (up / 27) ^ 2 < 1 then if alive(o) then got_hit(o, b.by, o.x + dx * o.size, dh + o.h + o.rim) end return false end
      end
    end
  end
end
local function shoot(f)
  local x, h = spot(f, 122, -14)
  local a = f.angle + (random() - 0.5) * 0.05
  local b = { by = f, size = f.size, x = x, h = h, vx = cos(a) * f.flip * 1500 + f.vx * 0.5, vh = sin(a) * 1500 + f.vh * 0.5, t = 0 }
  f.muzzle = f.now
  if not NEW then shots[#shots + 1] = b return end
  local floor_y = cw.screen().bottom
  b.a = math.atan(b.vh, b.vx)
  cw.thing{ x = x, y = floor_y - h * f.size, life = 1.4, reach = 22, size = f.size, angle = 0,
    step = function(it, _, dt)
      if bullet(b, dt) == false then return false end
      it.x, it.y = b.x, floor_y - b.h * b.size
    end,
    draw = function(g)                                             -- a glowing round with its trail
      local c, s = cos(b.a), sin(b.a)
      g.ink(-18 * c, -18 * s, 0, 0, "#ff9a20", 3); g.ink(-9 * c, -9 * s, 8 * c, 8 * s, "#ffe060", 5); g.ink(2 * c, 2 * s, 8 * c, 8 * s, "white", 2.6)
    end }
end
if not NEW then                                                    -- before 3.6 the planes paint the bullets
  local last = cw.time()
  cw.on("tick", function() local t = cw.time() local dt = min(0.1, t - last) last = t
    for i = #shots, 1, -1 do if bullet(shots[i], dt) == false then table.remove(shots, i) end end end)
end

local fly
local function rival_plane(f)                                      -- somebody on the floor will not have this
  local who
  for _, p in ipairs(cw.pets()) do
    if p ~= f.pet and not flying[p.name] and not p.dead and not p.held and not p.busy and p.on_ground and not p.on_window and (not who or random(2) == 1) then who = p end
  end
  if who then fly(who, true) end
end

-- x: the pilot on the screen. h: how high over the floor, vx and vh: how fast, all in pet sizes. angle: the nose, up is more
function fly(pet, angry, again)
  if flying[pet.name] then return pet:say("i'm already flying") end
  local size = pet.size
  local function edges() if NEW then local s = cw.screen() return s.left, s.right, s.width end return pet.left, pet.right, pet.right - pet.left end
  local L, R, W = edges()
  local scr = cw.screen()
  local top = min(NEW and 1500 or 640, scr.height / size - 170)
  local f = again or { hp = tough(), full = tough(), red = angry or false, turns = 0, kills = 0 }
  f.pet, f.size, f.phase, f.t0, f.last, f.now, f.x, f.h, f.vx, f.vh, f.angle = pet, size, "roll", 0, 0, 0, pet.x, 0, 0, 0, 0
  -- somebody who is hardly more than a head (Verity, Burrito) sits on a cushion: otherwise the plane is in front of the face
  f.short = clamp(97 - pet.height / pet.size, 0, 16)
  f.rim = RIM - f.short; f.gear = 47 - f.rim                       -- how high the pilot sits when it stands on its wheels
  f.flip, f.wheels, f.roll, f.smoke, f.bank, f.sway = pet.facing, 1, 1, {}, 0, random() * 6
  f.turn, f.loop, f.goal, f.cool, f.burst, f.cross, f.seen, f.flash, f.muzzle = nil, nil, nil, 0, 0, nil, 0, nil, -1
  f.flip = (pet.x < (L + R) / 2) and 1 or -1                       -- to the side with more room
  if again then f.phase = "board" end
  local function go(name, t) f.phase, f.t0 = name, t end
  local function turn_round() if not f.turn and not f.loop then f.turn = 0 f.turns = f.turns + 1 f.cross = nil end end

  local function pilot(t, dt)                                      -- where to, and what with the nose
    local low, high = 130, max(200, top - 40)
    local foe = foe_of(f)
    local speed, aim, goal = 480, nil, f.goal
    local left, right = (f.x - L) / size, (R - f.x) / size         -- how far to the sides
    local ahead = f.flip > 0 and right or left
    if f.phase == "land" then goal = f.h < 100 and -40 or 0
    elseif foe then
      local dx, dh = (foe.x - f.x) / size, foe.h - f.h
      if f.cross then dx = dx + (dx * f.flip < 0 and f.flip * W / size or 0) end          -- through the side, to surprise them
      local dist, facing = abs(dx), dx * f.flip > 0
      if not facing and not f.turn and not f.cross then            -- they are behind: round, unless the side of the screen is close and it is worth a try
        if f.last_foe ~= false and ahead < 420 and random(100) <= through() then f.cross = true else f.behind = (f.behind or 0) + dt if dist > 330 or ahead < 200 or f.behind > 1 then turn_round() f.behind = 0 end end
      end
      if facing then f.behind = 0 end
      f.last_foe = facing
      speed = (f.cross or not facing) and 720 or dist > 850 and 640 or dist > 420 and 400 or 470
      goal = foe.h + sin(t * 1.5 + f.sway) * 85 + sin(t * 0.63 + f.sway * 2) * 60           -- never quite where they expect it
      if dist < 330 and facing then goal = f.h + (f.h >= foe.h and 130 or -130) if goal < low then goal = f.h + 170 end end          -- and not into each other
      if facing and not f.turn then
        local lead = dist / 1700
        aim = clamp(math.atan(dh + (foe.vh - f.vh * 0.5) * lead, max(60, dist)), -0.62, 0.62)
        if f.burst > 0 then if t > f.next_shot then f.burst = f.burst - 1 f.next_shot = t + 0.075 shoot(f) end
        elseif dist > 170 and dist < 1050 and t > f.cool and abs(aim - f.angle) < 0.1 and f.x > L and f.x < R then
          f.burst, f.next_shot, f.cool = random(4, 7), t, t + 0.75 + random() * 0.6
          if NEW and random(2) == 1 then pcall(cw.sound, "machine gun") end
        end
      else f.burst = 0 end
    else
      if not goal or abs(f.h - goal) < 30 or t > (f.goal_t or 0) then goal = low + random() * (high - low) f.goal, f.goal_t = goal, t + 2.5 + random() * 2.5 end
      if ahead < 330 and not f.turn and not f.cross then if random(100) <= through() then f.cross = true else turn_round() end end
      if not f.loop and not f.turn and ahead > 700 and f.h > 210 and f.h < high - 330 and random() < 0.006 then f.loop = 0 end
    end
    if (f.phase == "land") and not f.turn and not f.cross and ahead < (f.h > 60 and 420 or 0) then turn_round() end

    if f.loop then                                                 -- a loop: the nose just keeps coming up
      local u = f.loop + dt / 1.9; f.loop = u
      local a = u * 2 * pi; f.angle = a; f.vx, f.vh = cos(a) * 560 * f.flip, sin(a) * 520; f.bank = 0
      if u >= 1 then f.loop, f.angle = nil, 0 end
    elseif f.turn then                                             -- round towards you: it brakes, drifts and shows its nose
      f.turn = f.turn + dt / (foe and 0.62 or 0.85)
      f.vx = toward(f.vx, 0, dt * 2.6); f.vh = toward(f.vh, clamp(((goal or f.h) - f.h) * 1.2, -160, 160), dt * 3); f.angle = toward(f.angle, 0, dt * 6)
      if f.turn >= 0.5 and not f.turned then f.turned = true f.flip = -f.flip f.angle = -f.angle end
      if f.turn >= 1 then f.turn, f.turned = nil, nil f.vx = f.vx + f.flip * 90 end
    else
      local up = clamp(((goal or f.h) - f.h) * 1.7, -330, 330)
      if f.phase == "land" then up = clamp(up, -230, 0) if f.h < 90 then speed = 300 up = max(up, -30 - f.h) end end
      f.vx = toward(f.vx, speed * f.flip, dt * 1.7); f.vh = toward(f.vh, up, dt * 3.2)
      f.angle = toward(f.angle, aim or math.atan(f.vh, max(320, abs(f.vx))) * (f.phase == "land" and 0.35 or 0.9), dt * (aim and 9 or 5))
      f.bank = toward(f.bank, clamp(f.vh / 95, -3, 4), dt * 5)
    end
  end

  local function move(dt)
    f.x, f.h = f.x + f.vx * size * dt, clamp(f.h + f.vh * dt, 0, top)
    if f.x > R then f.x = f.x - W f.cross = nil if f.phase == "fly" then f.turns = f.turns + 1 end elseif f.x < L then f.x = f.x + W f.cross = nil if f.phase == "fly" then f.turns = f.turns + 1 end end       -- the middle is over the edge: the other half is in already
  end

  local ok = pet:act{
    seconds = 170, steady = true, wrap = true,
    step = function(p, t)
      local dt = min(0.1, t - f.last); f.last, f.now = t, t
      if f.flash then f.flash = f.flash - dt if f.flash <= 0 then f.flash = nil end end
      local u = t - f.t0
      if f.phase == "roll" then                                    -- it rolls up from behind
        f.roll = 1 - ease(u / 1.3); p.facing = f.flip
        if u > 1.4 then go("board", t) end
        return "wave", floor(t * 4)
      elseif f.phase == "board" then                               -- and in they jump
        local k = min(1, u / 0.45)
        p.facing = f.flip; p.lift = f.gear * k + sin(k * pi) * 70
        if k == 1 then f.h, f.x = f.gear, p.x go("start", t) end
        return "leap"
      elseif f.phase == "start" then                               -- faster and faster, and up
        f.vx = f.flip * min(560, abs(f.vx) + 480 * dt)
        local up = clamp((u - 0.8) * 0.75, 0, 0.42)
        f.angle = up; f.vh = u > 0.95 and (u - 0.95) * 330 or 0
        move(dt)
        if f.h > min(200, top * 0.4) then go("fly", t) f.t1 = t end
      elseif f.phase == "fly" or f.phase == "land" then
        local foe = foe_of(f)
        if f.phase == "fly" then
          if fights() and not f.asked and t - f.t1 > 2.5 then f.asked = true if count() < 2 then rival_plane(f) end end
          if foe and not f.met then f.met = true p:say(pick(challenge), 2) end
          if not foe and not f.loop and not f.turn and (f.won and t - f.won > 4 or f.turns >= rounds() and count() < 2 or t > 140) then go("land", t) end
        elseif foe then go("fly", t) end
        pilot(t, dt) move(dt)
        if f.phase == "land" and f.h <= f.gear + 2 and not f.turn then f.h, f.vh, f.angle = f.gear, 0, 0 go("stop", t) end
      elseif f.phase == "stop" then
        local ahead = (f.flip > 0 and R - f.x or f.x - L) / size
        f.vx = toward(f.vx, 0, dt * (ahead < 250 and 4 or 1.4)); f.x = clamp(f.x + f.vx * size * dt, L + 40 * size, R - 40 * size); f.bank = toward(f.bank, 0, dt * 6)
        if abs(f.vx) < 14 then go("out", t) end
      elseif f.phase == "down" then                                -- shot down: burning, down it goes, faster and faster
        f.turn, f.loop = nil, nil
        f.vx = toward(f.vx, f.flip * 520, dt * 1.2); f.vh = max(-620, f.vh - (u < 0.35 and 120 or 640) * dt)
        f.angle = toward(f.angle, clamp(math.atan(f.vh, 420), -0.75, 0.3) + sin(t * 13) * 0.07, dt * 5); f.bank = sin(t * 6) * 4
        move(dt)
        if f.h <= 4 then f.h = 0 go("crash", t) f.vh = 0 puff(f, f.x, 14, { count = 26, speed = 330, life = 0.8, dot = 5, angle = f.flip > 0 and 150 or 30, spread = 80, colors = { "#6a5a48", "gold", "#50505a" }, gravity = 1 }) end
      elseif f.phase == "crash" then                               -- on its belly over the floor, sparks everywhere
        f.vx = toward(f.vx, 0, dt * 1.5); f.x = clamp(f.x + f.vx * size * dt, L + 30 * size, R - 30 * size)
        f.angle = toward(f.angle, -0.05 + sin(t * 40) * 0.03, dt * 14); f.h = abs(sin(u * 11)) * 26 * max(0, 1 - u * 1.4); f.bank = 0
        if NEW and floor(u * 14) ~= f.spark then f.spark = floor(u * 14) puff(f, f.x + f.flip * 40 * size, 4, { count = 5, speed = 300, life = 0.4, dot = 3, angle = f.flip > 0 and 155 or 25, spread = 40, colors = { "#fff6c0", "gold", "orange" }, gravity = 1 }) end
        if u > 0.75 or (u > 0.2 and (f.x < L + 60 * size or f.x > R - 60 * size)) then
          f.out = clamp(f.flip * (f.x > (L + R) / 2 and f.flip > 0 and -1 or f.x < (L + R) / 2 and f.flip < 0 and -1 or 1), -1, 1)      -- to where there is room
          f.bx, f.bh = f.x, f.h
          if NEW then
            f.boom = true
            local y = cw.screen().bottom - 45 * size
            cw.explode(f.x, y, { size = 150, power = 0.9, except = p })
            cw.burst(f.x, y, { count = 40, speed = 520, life = 1.1, dot = 5, gravity = 1.4, colors = { f.red and "red" or "#c8ccd4", "#40404a", "orange", "gold" } })
            for i = 1, 5 do                                        -- what is left of the plane
              local w, c = 14 + random() * 26, i % 2 == 0 and "#40404a" or f.red and "red" or "#c8ccd4"
              cw.thing{ x = f.x, y = y, vx = (random() - 0.5) * 1500 * size, vy = -(700 + random() * 900) * size, gravity = true, bounce = 0.4, spin = (random() - 0.5) * 900, life = 3 + random(), radius = 10, reach = 50,
                step = function(it, tt) it.alpha = min(1, (3 - tt) * 2) it:draw_again() end,
                draw = function(g, _, it) local a = it.angle / 57.3 local cx, cy = cos(a) * w / 2, sin(a) * w / 2 g.line(-cx, -cy, cx, cy, c, 9) end }
            end
            return false
          end
          go("flung", t) p:say(pick{ "AAAAAAAA", "i can see my house", "worth it" }, 1.6)
        end
      elseif f.phase == "flung" then                               -- before 3.6: the same as a picture
        u = u - 0.42                                               -- first the fire, then out of it
        if u < 0 then p.x, p.lift, p.angle, f.h = f.x, 0, 0, 0 return "fall", 0 end
        f.x = clamp(f.x + f.out * 620 * size * dt, L + 30 * size, R - 30 * size)
        f.h = min(top, max(0, 860 * u - 620 * u * u))
        p.x, p.lift, p.angle, p.facing = f.x, f.h, f.out * u * 620, f.out
        if u > 0.2 and f.h <= 0 then p.angle = 0 return false end
        return "fall", 0
      elseif f.phase == "out" then                                 -- out again, and the plane rolls away
        local k = min(1, u / 0.45)
        p.lift = f.gear * (1 - k) + sin(k * pi) * 55; p.angle = 0; p.x = f.x
        f.roll = -ease((u - 0.3) / 1.3)
        if u > 1.7 then return false end
        return k < 1 and "leap" or "wave", floor(t * 4)
      end
      f.wheels = toward(f.wheels, f.h < f.gear + 110 and f.phase ~= "down" and f.phase ~= "crash" and 1 or 0, dt * 5)
      p.x = f.x; p.facing = f.flip; p.lift = max(0, f.h)
      local lean = f.turn and 26 * (f.turn < 0.5 and f.turn * 2 or 2 - f.turn * 2) or 0         -- wings level at the moment it points at you
      p.angle = (deg(f.angle) - lean) * f.flip; f.shown = f.angle - lean / 57.3
      return "sit"
    end,
    draw = function(g, t)
      local pic = f.red and red or plane
      local function put(frame, dx, y, o) o = o or {} o.width = o.width or WIDE o.frame = frame g.image(pic, dx - SEATS[frame], y, o) end
      if f.phase == "roll" then put(19, -f.roll * 330, f.rim + f.gear) return end
      if f.phase == "out" then put(19, -f.roll * 400, f.rim + f.gear - pet.lift, { alpha = 1 + min(0, f.roll + 0.6) * 2.5 }) return end
      if f.phase == "board" then put(19, 0, f.rim + f.gear - pet.lift) return end
      -- from the screen to the drawing, which turns with the pilot
      local ca, sa = cos(f.shown or 0), sin(f.shown or 0)
      local function here(x, h) local dx, dh = (x - f.x) / size * f.flip, h - f.h return dx * ca + dh * sa, -dx * sa + dh * ca end
      if f.phase == "flung" then
        local u = t - f.t0
        if u < 0.42 then
          for i = 1, 16 do local a, v, k = i * 2.4, (i * 0.37) % 1, u / 0.42 local far = (30 + 120 * k) * v
            g.dot(cos(a) * far * 1.2, 62 + sin(a) * far * 0.6, (62 - 30 * v) * (k < 0.7 and 0.5 + k or 1.2 - (k - 0.7) * 3.2), k + v * 0.4 < 0.35 and "#fff6c0" or k + v * 0.4 < 0.7 and "gold" or k + v * 0.4 < 1 and "orange" or "#4a4650") end
          if u < 0.08 then g.dot(0, 62, 110, "white") end
        end
        return
      end
      local frame, back = 4 + clamp(floor(f.bank + 0.5), NEW and -4 or -1, NEW and (f.short < 8 and 4 or 0) or 1), -143
      if f.wheels > 0.15 and not f.turn then frame = f.wheels > 0.85 and 19 or f.wheels > 0.5 and 18 or 17 end
      if f.turn then local k = f.turn < 0.5 and f.turn * 2 or 2 - f.turn * 2 frame = clamp(8 + floor(k * 8 + 0.5), 8, 16) if frame == 8 then frame = 5 end back = -143 * cos(k * pi / 2) end
      local hurt = 1 - f.hp / f.full
      if f.hp > 0 and f.phase ~= "stop" and (not f.turn or f.turn < 0.25 or f.turn > 0.75) then                            -- the jet
        local n = 20 + 14 * abs(sin(t * 31)) + abs(f.vx) * 0.05
        g.ink(back, f.rim + 2, back - n, f.rim + 2, "#ff8a20", 12); g.ink(back, f.rim + 2, back - n * 0.62, f.rim + 2, "#ffd040", 8); g.ink(back, f.rim + 2, back - n * 0.3, f.rim + 2, "#fffbe0", 4)
      end
      -- smoke stays in the air where it came out
      if hurt > 0.45 and floor(t * 16) ~= f.puffed then f.puffed = floor(t * 16) local x, h = spot(f, back * 0.55, 8) table.insert(f.smoke, 1, { x, h, t }) f.smoke[hurt > 0.75 and 14 or 8] = nil end
      for i = #f.smoke, 1, -1 do local s = f.smoke[i] local k = (t - s[3]) / 1
        if k < 1 then local x, y = here(s[1], s[2] + k * 26) if abs(x) < 430 and abs(y) < 400 then g.dot(x, y, 7 + 13 * k * (0.6 + hurt), f.hp <= 0 and (k < 0.18 and "#ffd040" or k < 0.4 and "orange" or "#2c2c34") or hurt > 0.75 and "#4a4a54" or "#9a9aa4") end end end
      put(frame, 0, f.rim)
      if hurt > 0.75 and f.phase ~= "stop" then for i = 1, 4 do local k = (t * 3 + i / 4) % 1 g.dot(-55 - k * 46, f.rim + 12 + 12 * k + sin(t * 20 + i * 2) * 3, 11 * (1 - k) + 2, k < 0.35 and "#fff0a0" or k < 0.7 and "orange" or "#d03818") end end       -- it burns
      if f.flash and f.hx then local x, y = here(f.x + f.hx * size, f.h + f.hh) for i = 1, 6 do local w = i * 1.05 + t * 9 g.ink(x, y, x + cos(w) * 24, y + sin(w) * 24, i % 2 == 0 and "orange" or "#fff6c0", 3) end g.dot(x, y, 7, "white") end
      if t - f.muzzle < 0.05 then local x, y = 108, f.rim - 12 g.dot(x, y, 10, "#ffb428") g.ink(x, y, x + 34, y + 2, "#ffd860", 8) g.dot(x, y, 5, "white") end
      if not NEW then
        for _, b in ipairs(shots) do
          if b.by == f then local x, y = here(b.x, b.h) local x2, y2 = here(b.x - b.vx * size * 0.016, b.h - b.vh * 0.016) if abs(x) < 470 and abs(y) < 420 then g.ink(x2, y2, x, y, "#ff9a20", 5) g.dot(x, y, 3.5, "#fff6c0") end end
        end
      end
      if f.hp > 0 and (hurt > 0 or f.met) and f.phase == "fly" then     -- how much it can still take
        local k, y = f.hp / f.full, 142
        g.box(-42, y, 84, 11, "#26262e") g.fill(-40, y + 2, 80 * k, 7, k > 0.55 and "#4cd05a" or k > 0.28 and "gold" or "red")
      end
    end,
    done = function(p)
      if flying[p.name] == f then flying[p.name] = nil end
      if f.boom then                                               -- the plane blew up, and the pilot flies on alone
        cw.after(0, function() p:throw(f.out * 1500 * size, 1900 * size) p:say(pick{ "AAAAAAAA", "i can see my house", "worth it", "EJECT EJECT" }, 1.6) end)
        cw.after(6, function() if p.out and not p.dead then p:say(pick{ "i want a new plane", "that was a rental", "rematch", "my insurance won't cover that" }) end end)
      elseif f.phase == "flung" then cw.after(0, function() p:ragdoll() end) cw.after(5, function() if p.out and not p.dead then p:say(pick{ "i want a new plane", "that was a rental", "rematch", "my insurance won't cover that" }) end end)
      elseif f.phase == "out" then p:say(f.kills > 0 and pick{ "ace pilot", "who's next", f.kills .. " down, 0 to go" } or pick(after))
      elseif p.out and not p.held and not p.dead and f.hp > 0 and (f.tries or 0) < 3 then       -- something came in between, which was not the pilot's fault: go on
        f.tries = (f.tries or 0) + 1
        cw.run(function()
          for _ = 1, 60 do cw.wait(0.25) if not p.out or p.dead or p.held then return end if p.on_ground and not p.floating and not flying[p.name] then break end end
          p:say(pick{ "turbulence. back in the air", "that was not on the radar" }, 2)
          fly(p, f.red, f)
        end)
      end
    end,
  }
  if ok then flying[pet.name] = f if not again then pet:say(angry and pick(challenge) or pick(hello), 2.5) end
  elseif not angry then pet:say("can't fly right now") end
  return ok
end

cw.menu("Fly a P-80 Shooting Star", function(p) fly(p) end)
cw.menu("Dogfight!", function(p)
  if not flying[p.name] and not fly(p) then return end
  local f = flying[p.name] if f then f.asked = true end
  cw.after(1.2, function() if count() < 2 and f then rival_plane(f) end end)
end)
cw.tool{ name = "p80", about = "you get into your P-80 Shooting Star jet and fly around the screen. A friend may come after you in a red one", run = function(p) fly(p) end }

-- ---------------------------------------------------------------- laser duels
local eyes = { Trey = "red", Verity = "purple", ["Websim Bot"] = "#38d0ff", ["Skull Dude"] = "#7dff6a", ["Elite Octagon"] = "#c060ff", Rock = "orange" }
local dueling = false

local function worthy(p) return everyone() or p.evil or eyes[p.name] ~= nil end
local function color(p) return p.evil and "red" or eyes[p.name] or "#ff50a0" end
local function fit(p) return p.out and not p.dead and not p.held and not p.floating end

local function rival(pet)
  local best
  for _, p in ipairs(cw.pets()) do
    if p ~= pet and fit(p) and worthy(p) and (not best or pet:distance(p) < pet:distance(best)) then best = p end
  end
  return best
end

local function duel(pet)
  if dueling then return pet:say("one duel at a time") end
  if not worthy(pet) then return pet:say("my eyes are not worthy") end
  dueling = true
  cw.run(function()
    local other = rival(pet)
    if not other then                                              -- nobody here: call one
      local name = pet:is("Trey") and "Verity" or "Trey"
      pet:say(name .. "! come out here") cw.wait(1.5)
      cw.spawn(name) cw.wait(3.5)
      other = cw.pet(name)
      if not other or not other.out then dueling = false return pet:say("they are scared") end
    end
    pet:say("you. me. laser duel.") cw.wait(1.8)
    if other.out then other:say("bring it on") end cw.wait(1.2)
    -- to their places, on both sides of the middle between them
    local size = pet.size
    local lo, hi = math.max(pet.left, other.left) + 60 * size, math.min(pet.right, other.right) - 60 * size
    local mid = math.max(lo, math.min(hi, (pet.x + other.x) / 2))
    local a, b = pet, other
    if a.x > b.x then a, b = b, a end                              -- a stands on the left
    local ax, bx = mid - 185 * size, mid + 185 * size
    local function there(p, x) return math.abs(p.x - x) < 14 * size end
    for i = 0, 70 do                                               -- they get distracted, so remind them
      if there(a, ax) and there(b, bx) then break end
      if i % 10 == 0 then
        if not there(a, ax) then a:walk_to(ax, true) end
        if not there(b, bx) then b:walk_to(bx, true) end
      end
      cw.wait(0.2)
    end
    if not fit(a) or not fit(b) or math.abs(a.y - b.y) > 40 * size or b.x - a.x < 60 * size or b.x - a.x > 470 * size then
      dueling = false
      return pet:say("this is no place for a duel")
    end
    local winner = math.random(2) == 1 and a or b
    local loser = winner == a and b or a
    local ca, cb = color(a), color(b)
    if ca == cb then cb = "#38d0ff" end
    local hurt, over, start = false, false, cw.time()
    local LOOK, PUSH, STOP = 2.4, 6.2, 6.8
    local function say_count(p, n) if p.out then p:say(n, 0.7) end end
    -- where the beams meet, from 0 (at a) to 1 (at b)
    local function meet(t)
      local u = math.min(1, math.max(0, (t - LOOK) / (PUSH - LOOK)))
      local win = winner == a and 1 or -1
      local sway = math.sin(t * 2.7) * 0.2 * (1 - u) + math.sin(t * 17) * 0.012
      return math.max(0.08, math.min(0.92, 0.5 + sway + win * 0.42 * u * u * u))
    end
    local function beam(g, x1, y1, x2, y2, c, t)
      g.ink(x1, y1, x2, y2, c, 9 + 2 * math.sin(t * 40)); g.ink(x1, y1, x2, y2, "white", 3.5)
    end
    local function part(me, c, cc, first)
      return me:act{
        seconds = STOP,
        step = function(p, t)
          p.facing = first and 1 or -1
          if t > LOOK then p.lift = math.abs(math.sin(t * 38)) * 2 end
          return t > LOOK and "march" or "stand", 0
        end,
        draw = function(g, t)
          local ex, ey = g.head_x + g.head_r * 0.35, g.head_y + 2
          local glow = math.min(1, t / LOOK)
          if t < LOOK then                                         -- the eyes light up
            for i = 1, 6 do local k = (t * 1.6 + i / 6) % 1; local w = i * 1.05 + t
              g.dot(ex + math.cos(w) * (1 - k) * 42, ey + math.sin(w) * (1 - k) * 42, 1 + 2 * k, c) end
            g.dot(ex, ey, 3 + 6 * glow, c); g.dot(ex, ey, 1.5 + 3 * glow, "white")
            return
          end
          if t < PUSH then                                         -- each paints their own beam as far as it gets
            local m = meet(t)                                      -- the same place on the screen for both, between their heads
            local fx, fy = a.head_x + (b.head_x - a.head_x) * m, a.head_y + (b.head_y - a.head_y) * m
            fx, fy = (fx - me.x) * me.facing / me.size, g.head_y + (me.head_y - fy) / me.size
            local grow = math.min(1, (t - LOOK) / 0.18)
            local x2, y2 = ex + (fx - ex) * grow, ey + (fy - ey) * grow
            beam(g, ex, ey - 4, x2, y2, c, t); beam(g, ex, ey + 5, x2, y2, c, t + 1)
            g.dot(ex, ey, 8, c); g.dot(ex, ey, 4, "white")
            if first and grow == 1 then                            -- and where they meet it sparks
              local r = 13 + 5 * math.sin(t * 33)
              for i = 0, 8 do local w, l = i * 0.7 + t * 9, r + 12 + 12 * math.abs(math.sin(t * 21 + i * 2)); g.ink(x2, y2, x2 + math.cos(w) * l, y2 + math.sin(w) * l, i % 2 == 0 and c or cc, 2.5) end
              g.dot(x2, y2, r, "#fff6c0"); g.dot(x2, y2, r * 0.6, "white")
            end
          end
        end,
        done = function(_, finished) if not finished then hurt = true end over = true end,
      }
    end
    if not part(a, ca, cb, true) then dueling = false return pet:say("not right now") end
    if not part(b, cb, ca, false) then a:stop() dueling = false return pet:say("they are busy") end
    say_count(a, "3") cw.wait(0.8) say_count(b, "2") cw.wait(0.8) say_count(a, "1") cw.wait(0.8)
    say_count(loser, "AAAAAA")
    while not over and not hurt and cw.time() - start < PUSH do cw.wait(0.05) end
    if hurt then a:stop() b:stop() dueling = false return end      -- somebody was picked up or knocked over
    a:stop() b:stop() cw.wait(0.1)
    winner:laser(loser)
    cw.wait(1) winner:say(({ "too easy", "my eyes are better", "worthy", "sit down" })[math.random(4)])
    for _, p in ipairs(cw.pets()) do if p ~= winner and p ~= loser and not p.busy and math.random(2) == 1 then p:say("ooooh") end end
    cw.wait(4) if loser.out and not loser.dead then loser:say(({ "ow. rematch", "i had something in my eye", "respect", "that burned" })[math.random(4)]) end
    dueling = false
  end)
end

cw.menu("Laser duel", duel)
cw.tool{ name = "laser_duel", about = "you fight a laser eye duel against another pet who is worthy of laser eyes", run = duel }
