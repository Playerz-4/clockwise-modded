-- What every mod starts with: the `cw` table. Runs before the mod itself, once per mod. `C` is what the program offers (mods.h);
-- a mod never gets hold of it. Everything needed later is kept in locals, so that a mod changing string or table only hurts itself.
local C = ...
local type, tostring, tonumber, pairs, ipairs, pcall, error, select, setmetatable, rawget, rawset, load =
      type, tostring, tonumber, pairs, ipairs, pcall, error, select, setmetatable, rawget, rawset, load
local fmt, sub, gsub, lower, concat, sort, pack, unpack, floor, huge, mtype =
      string.format, string.sub, string.gsub, string.lower, table.concat, table.sort, table.pack, table.unpack, math.floor, math.huge, math.type
local co_new, co_resume, co_yield, co_status, co_running = coroutine.create, coroutine.resume, coroutine.yield, coroutine.status, coroutine.running
local H, cw = {}, {}

local function need(v, t, what, level) if type(v) ~= t then error(what .. " has to be a " .. t .. ", not " .. type(v), (level or 2) + 1) end return v end

-- things that change the pets wait for the next tick when the program is in the middle of something (saying a line, drawing)
local later = {}
local function M(f)
  return function(...)
    if not C.busy() then return f(...) end
    if #later > 200 then return false end
    local a = pack(...)
    later[#later + 1] = function() f(unpack(a, 1, a.n)) end
    return true
  end
end

---------------------------------------------------------------- pets
local Pet, objects = {}, {}
local function wrap(id) if not id or id < 0 then return nil end return objects[id] end
local function idof(p, what)
  local id = type(p) == "table" and rawget(p, "id")
  if not id then error((what or "this") .. " has to be a pet (did you write . instead of : ?)", 3) end
  return id
end
local meta = {
  __index = function(p, k) local m = Pet[k]; if m ~= nil then return m end return C.get(rawget(p, "id"), k) end,
  __newindex = function(p, k, v)
    if C.settable(k) then C.set(rawget(p, "id"), k, v)
    elseif type(k) == "string" and C.known(k) then error("pet." .. k .. " can only be read", 2)
    else rawset(p, k, v) end                              -- a mod's own notes about a pet
  end,
  __tostring = function(p) return C.name(rawget(p, "id")) end, __metatable = false,
}
for i = 0, C.count() - 1 do objects[i] = setmetatable({ id = i }, meta) end

local function simple(name) return M(function(p) return C.act(idof(p), name) end) end
for _, n in ipairs { "wave", "follow", "jump", "sit", "hang", "edge", "climb_up", "climb_down", "boost", "ceiling", "underside", "shake", "pull", "stretch",
                     "group", "trick", "unique", "dance", "ragdoll", "shoot", "revive", "patch", "undress", "sleep", "wake", "stand", "bye", "chatter", "evil", "poke" } do Pet[n] = simple(n) end
function Pet.say(p, text, seconds) idof(p); if C.busy() then local t = tostring(text); later[#later + 1] = function() C.say(p.id, t, seconds or 3) end return true end return C.say(p.id, tostring(text), seconds or 3) end
Pet.walk_to = M(function(p, to, run) if type(to) == "table" then return C.act(idof(p), "visit", idof(to)) end return C.act(idof(p), run and "run_to" or "walk_to", need(to, "number", "where to walk")) end)
Pet.walk = M(function(p, steps, run) return C.act(idof(p), run and "run_to" or "walk_to", C.get(idof(p), "x") + need(steps, "number", "how far")) end)
Pet.throw = M(function(p, right, up) return C.act(idof(p), "throw", right or 0, up or 0) end)
Pet.leap = M(function(p, x, y) return C.act(idof(p), "leap", need(x, "number", "x"), need(y, "number", "y")) end)
Pet.teleport = M(function(p, x, y) return C.act(idof(p), "teleport", need(x, "number", "x"), y or -1e9) end)
for _, n in ipairs { "talk", "hug", "tag", "greet", "laser" } do Pet[n] = M(function(p, o) return C.act(idof(p), n, idof(o, "the other one")) end) end
Pet.look_at = M(function(p, to) C.set(idof(p), "facing", (type(to) == "table" and to.x or to) < p.x and -1 or 1) end)
Pet.wear = M(function(p, what) return C.wear(idof(p), need(what, "string", "what to wear"), true) end)
Pet.take_off = M(function(p, what) return C.wear(idof(p), need(what, "string", "what to take off"), false) end)
function Pet.wearing(p, what) return C.wear(idof(p), what) end
function Pet.distance(p, o) local x, y = o.x - p.x, o.y - p.y return (x * x + y * y) ^ 0.5 end
function Pet.is(p, name) return C.who(name) == idof(p) end
Pet.chat = M(function(p, o, lines)
  need(lines, "table", "the conversation"); local t = {}
  for i = 1, 8 do if lines[i] == nil then break end t[i] = tostring(lines[i]) end
  return C.chat(idof(p), idof(o, "the other one"), t)
end)

-- a performance of its own: poses, moving, props
local acts = {}
Pet.act = M(function(p, a)
  if type(a) == "function" then a = { step = a } end
  need(a, "table", "the performance"); local id = idof(p)
  if not C.act(id, "perform") then return false end
  acts[id] = { a = a, t = 0 }
  if a.wrap then C.set(id, "wrap", true) end if a.steady then C.set(id, "steady", true) end
  if a.say then C.say(id, tostring(a.say), a.say_seconds or 3) end
  if a.start then a.start(p) end
  return true
end)
function Pet.stop(p) local id = idof(p); if acts[id] then acts[id].over = true return true end return false end
function H.step(id, dt)
  local r = acts[id]; if not r or r.over then return false end
  local a, p = r.a, objects[id]; r.t = r.t + dt
  if r.t >= (tonumber(a.seconds) or 5) then return false end
  local pose, n = a.pose, a.speed and floor(r.t * a.speed) or floor(r.t * 3)
  if a.step then local q, k = a.step(p, r.t); if q == false then return false end if q then pose, n = q, k or n end end
  return true, pose or "stand", n
end
function H.over(id) local r = acts[id]; acts[id] = nil; if r and r.a.done then r.a.done(objects[id], (r.t or 0) >= (tonumber(r.a.seconds) or 5)) end end

-- drawing props: only inside draw = function(g, t, pet)
local g = {}
local function color(c)
  if type(c) == "number" then return floor(c) end
  local names = { black = 0x17141c, white = 0xffffff, red = 0xe0344a, orange = 0xf08a24, yellow = 0xffd23c, green = 0x4cb050, blue = 0x3c82e6, purple = 0x9650d2, pink = 0xff78b4, brown = 0x8a5a30, grey = 0x9098a4, gray = 0x9098a4, gold = 0xe8b830, cyan = 0x58c8ff }
  if type(c) == "string" then return names[c] or tonumber((gsub(c, "^#", "")), 16) or 0xffffff end
  return 0xffffff
end
function g.line(x1, y1, x2, y2, c, w) C.draw(1, x1, y1, x2, y2, (w or 2) / 2, color(c)) end
function g.ink(x1, y1, x2, y2, c, w) C.draw(2, x1, y1, x2, y2, (w or 2) / 2, color(c)) end      -- without the dark outline
function g.disc(x, y, r, c) C.draw(1, x, y, x, y, r, color(c)) end
function g.dot(x, y, r, c) C.draw(2, x, y, x, y, r, color(c)) end
function g.box(x, y, w, h, c) C.draw(3, x, y, w, h, 0, color(c)) end
function g.fill(x, y, w, h, c) C.draw(4, x, y, w, h, 0, color(c)) end
function g.text(x, y, s, size, c) C.text(x, y, tostring(s), size or 2, color(c or "white")) end
function g.sprite(s, x, y, size)
  if type(s) ~= "table" or type(rawget(s, 1)) ~= "string" then error("g.sprite wants a sprite made with cw.sprite", 2) end
  size = size or 2
  for i = 1, #s do C.pixels(x, y + (#s - i) * size, s[i], s.pal, size) end
end
function g.bar(x, y, w, part, c, h)                               -- a health bar: part is 0 (empty) to 1 (full)
  h = h or 7; part = part < 0 and 0 or part > 1 and 1 or part
  C.draw(3, x - w / 2, y, w, h, 0, 0x30303a)
  if part > 0 then C.draw(4, x - w / 2, y, w * part, h, 0, color(c or (part > 0.5 and "#54d06a" or part > 0.25 and "yellow" or "red"))) end
end
-- pictures: PNG files of the mod
local images = setmetatable({}, { __mode = "k" })                -- what cw.image gave out: a mod cannot make one up
function cw.image(file, o)
  need(file, "string", "the name of the picture"); o = o or {}; need(o, "table", "the second part")
  local cols, rows = floor(tonumber(o.columns) or 1), floor(tonumber(o.rows) or 1)
  if cols < 1 or cols > 64 or rows < 1 or rows > 64 then error("columns and rows have to be from 1 to 64", 2) end
  local n, w, h = C.image(file); if w < cols or h < rows then error("the picture is too small for that many columns and rows", 2) end
  local im = { width = w / cols, height = h / rows, frames = cols * rows }; images[im] = { n, cols, rows, w / cols, h / rows }; return im
end
local function sized(im, o, what)
  local i = type(im) == "table" and images[im]; if not i then error(what .. " wants a picture made with cw.image", 3) end
  if type(o) ~= "table" then o = { height = o } end
  local w, h = tonumber(o.width), tonumber(o.height); if not w and not h then h = 40 end
  return i, o, w or h * i[4] / i[5], h or w * i[5] / i[4]
end
function g.image(im, x, y, o)
  local i, s, w, h = sized(im, o, "g.image")
  C.picture(i[1], i[2], i[3], floor(tonumber(s.frame) or 0), x, y, w, h, s.angle or 0, s.flip, s.alpha or 1)
end
function Pet.carry(p, im, o)
  local id, place, now_ = idof(p), nil, {}
  local function show()
    local i, s, w, h = sized(im, now_, "pet:carry")
    return C.attach(id, place or 0, i[1], i[2], i[3], floor(tonumber(s.frame) or 0), s.x or 0, s.y or 0, w, h, s.angle or 0, s.flip, s.alpha or 1, s.at or "body")
  end
  for k, v in pairs(o or {}) do now_[k] = v end
  place = show(); if not place then return nil end
  local it = {}
  function it:change(t) if not place then return false end for k, v in pairs(need(t, "table", "the changes")) do now_[k] = v end show() return true end
  function it:remove() if place then C.attach(id, place) place = nil end end
  return it
end
function H.draw(id) local r = acts[id]; if r and r.a.draw then local p = objects[id]; g.hand_x, g.hand_y, g.head_x, g.head_y, g.head_r = C.body(id); r.a.draw(g, r.t, p) end end

function cw.sprite(text, colors)
  need(text, "string", "the picture"); need(colors, "table", "the colours")
  local s, pal = { pal = {} }, nil; pal = s.pal
  for k, v in pairs(colors) do pal[sub(tostring(k), 1, 1)] = color(v) end
  local at = 1; text = text .. "\n"
  for i = 1, #text do if sub(text, i, i) == "\n" then local l = gsub(sub(text, at, i - 1), "[%s]+$", ""); if l ~= "" or #s > 0 then s[#s + 1] = l end at = i + 1 end end
  while #s > 0 and s[#s] == "" do s[#s] = nil end
  local cut = huge                                       -- lines may be indented in the file: the common part goes
  for i = 1, #s do if s[i] ~= "" then local n = 0; while sub(s[i], n + 1, n + 1) == " " do n = n + 1 end if n < cut then cut = n end end end
  for i = 1, #s do s[i] = sub(s[i], cut + 1) end
  if #s == 0 then error("the picture is empty", 2) end
  return s
end

---------------------------------------------------------------- what happens
local EVENTS = {}; for _, n in ipairs { "tick", "second", "minute", "spawn", "leave", "state", "grab", "drop", "thrown", "land", "window", "die", "revive", "click", "rub", "say", "talk", "option", "stop", "hurt", "knocked_out" } do EVENTS[n] = {} end
function cw.on(name, f)
  if not EVENTS[name] then error('there is no event "' .. tostring(name) .. '"', 2) end
  need(f, "function", "what to do")
  local l = EVENTS[name]; l[#l + 1] = f; if name == "say" or name == "talk" then C.want(name) end
  return function() for i = 1, #l do if l[i] == f then table.remove(l, i) break end end end
end
local function fire(name, ...) local l, n = EVENTS[name], 0; for i = 1, #l do local f = l[i]; if f then local r = f(...); if r ~= nil then return r end end end end
function H.event(name, a, b, c) fire(name, wrap(a), b, c) end
function H.say(id, text) return fire("say", objects[id], text) end
function H.talk(id, text) local r = fire("talk", objects[id], text); if type(r) == "string" or type(r) == "number" then C.say(id, tostring(r), 5) return true end return r and true or false end

---------------------------------------------------------------- time
local jobs, now = {}, 0
local function job(s, f, again) local j = { at = now + s, f = f, again = again }; jobs[#jobs + 1] = j; return function() j.off = true end end
function cw.after(s, f) return job(need(s, "number", "the seconds"), need(f, "function", "what to do")) end
function cw.every(s, f) s = need(s, "number", "the seconds"); if s < 0.03 then s = 0.03 end return job(s, need(f, "function", "what to do"), s) end
local function go(co, ...)
  local ok, s = co_resume(co, ...)
  if not ok then C.failed(co) error(s, 0) end
  if co_status(co) ~= "dead" then job(tonumber(s) or 0, function() go(co) end) end
end
function cw.run(f, ...) go(co_new(need(f, "function", "what to do")), ...) end          -- a little film: inside it cw.wait(seconds) waits
function cw.wait(s) local _, main = co_running(); if main then error("cw.wait only works inside cw.run(function() ... end)", 2) end co_yield(s or 1) end
function cw.time() return now end
function cw.clock() local y, mo, d, h, mi, s, w = C.clock(); return { year = y, month = mo, day = d, hour = h, minute = mi, second = s, weekday = w } end

local sec, min, last = 0, 0, ""
local things_tick
function H.tick(dt)
  now = now + dt
  if #later > 0 then local l = later; later = {}; for i = 1, #l do l[i]() end end
  for i = #jobs, 1, -1 do
    local j = jobs[i]
    if j and (j.off or now >= j.at) then
      if j.off then table.remove(jobs, i)
      elseif j.again then j.at = now + j.again; j.f()
      else table.remove(jobs, i); j.f() end
    end
  end
  fire("tick", dt)
  things_tick(dt)
  if now >= sec then sec = now + 1; fire("second") end
  if now >= min then if min > 0 then fire("minute") end min = now + 60 end
end

---------------------------------------------------------------- things of their own: bullets, balls, clouds, whatever
local things = {}
local Thing = {}
Thing.__index = Thing
function Thing:remove() if self.id then C.thing(self.id) self.id = nil if self.gone then self:gone() end end end
function Thing:push(vx, vy) self.vx, self.vy = self.vx + (vx or 0), self.vy + (vy or 0) end
function Thing:draw_again() self.fresh = true end
-- o: x, y (on the screen), vx, vy (a second), gravity, bounce, spin, life, reach, image or draw, step, hit, land, gone, wall
cw.thing = function(o)
  need(o, "table", "the thing")
  if C.busy() and not rawget(o, "_ready") then local t = setmetatable(o, Thing); o._ready = true; later[#later + 1] = function() cw.thing(o) end return t end
  local s = tonumber(o.size) or C.size()
  o.vx, o.vy, o.angle, o.t, o.size = o.vx or 0, o.vy or 0, o.angle or 0, 0, s
  need(o.x, "number", "x of the thing") need(o.y, "number", "y of the thing")
  o.id = C.thing(o.reach or 40, s); if not o.id then return nil end
  o.fresh = true; things[#things + 1] = setmetatable(o, Thing); return o
end
local function near(o, p) return C.get(p, "x"), C.get(p, "y") - 55 * o.size end          -- the middle of a pet
function things_tick(dt)
  if #things == 0 then return end
  local l, t, r, b = C.screen()
  for i = #things, 1, -1 do
    local o = things[i]
    if o.id then
      o.t = o.t + dt
      if o.gravity then o.vy = o.vy + 2600 * o.size * (o.gravity == true and 1 or o.gravity) * dt end
      local ox, oy = o.x, o.y
      o.x, o.y, o.angle = o.x + o.vx * dt, o.y + o.vy * dt, o.angle + (o.spin or 0) * dt
      if o.step and o:step(o.t, dt) == false then o:remove() end
      local rad = (o.radius or 8) * o.size
      if o.id and o.y + rad > b and o.vy > 0 and (o.bounce or o.land) then
        o.y = b - rad
        if o.land and o:land() == false then o:remove() elseif o.bounce then o.vy, o.vx = -o.vy * o.bounce, o.vx * 0.86 if o.vy > -90 * o.size then o.vy = 0 end end
      end
      if o.id and o.bounce and (o.x < l + rad or o.x > r - rad) then o.vx = -o.vx * o.bounce o.x = o.x < l + rad and l + rad or r - rad end
      if o.id and o.hit then
        for _, id in ipairs(C.list(true)) do
          local p = objects[id]
          if p ~= o.from then
            local px, py = near(o, id); local dx, dy = o.x - ox, o.y - oy; local k = dx * dx + dy * dy     -- the way it came, so nothing fast flies through
            k = k > 0 and ((px - ox) * dx + (py - oy) * dy) / k or 0; k = k < 0 and 0 or k > 1 and 1 or k
            local ax, ay = (ox + dx * k - px) / (30 * o.size + rad), (oy + dy * k - py) / (55 * o.size + rad)
            if ax * ax + ay * ay < 1 then if o:hit(p) ~= true then o:remove() end break end
          end
        end
      end
      if o.id and (o.t >= (o.life or 10) or not o.stays and (o.x < l - 600 or o.x > r + 600 or o.y > b + 600 or o.y < t - 3000)) then o:remove() end
    end
    if not o.id then table.remove(things, i)
    else
      local painter
      if o.draw then painter = function() o.draw(g, o.t, o) end
      elseif o.image and (o.fresh or o.spin or o.frames_a_second or o.angle ~= o.shown) then
        painter = function() g.image(o.image, 0, 0, { width = o.width, height = o.height or not o.width and 40 or nil, angle = o.angle, flip = o.flip, frame = o.frames_a_second and floor(o.t * o.frames_a_second) or o.frame }) end
      end
      o.fresh, o.shown = false, o.angle
      C.thing(o.id, o.x, o.y, 1, o.alpha or 1, painter)
    end
  end
end
-- sparks, smoke, confetti: many little dots in one window
function cw.burst(x, y, o)
  o = o or {}; local n, dots, life = o.count or 14, {}, o.life or 0.8
  if n > 60 then n = 60 end
  local cs = type(o.colors) == "table" and o.colors or { o.color or "yellow" }
  for i = 1, n do local w, v = (o.angle and (math.random() - 0.5) * (o.spread or 60) + o.angle or math.random() * 360) * 0.0174533, (0.35 + 0.65 * math.random()) * (o.speed or 160)
    dots[i] = { math.cos(w) * v, math.sin(w) * v, (o.dot or 4) * (0.6 + math.random() * 0.8), color(cs[i % #cs + 1]), 0.6 + math.random() * 0.4 } end
  local fall = (o.gravity or 0) * 600
  return cw.thing{ x = x, y = y, vx = o.vx, vy = o.vy, life = life, reach = math.min(320, (o.speed or 160) * life + 20), stays = true, draw = function(_, t)
    for i = 1, n do local d = dots[i]; local k = t / (life * d[5]); if k < 1 then local e = life * d[5] * (1 - (1 - k) * (1 - k)) * 0.6; C.draw(2, d[1] * e, d[2] * e - fall * t * t / 2, d[1] * e, d[2] * e - fall * t * t / 2, d[3] * (1 - k * k), d[4]) end end
  end }
end
-- boom: fire, smoke, a flash, and everybody close by is thrown
function cw.explode(x, y, o)
  o = o or {}; local size, power, puffs = o.size or 100, o.power or 1, {}
  for i = 1, 16 do local w, v = math.random() * 6.283, math.random(); puffs[i] = { math.cos(w) * v, math.sin(w) * v, 0.5 + math.random() * 0.5, math.random() * 0.25 } end
  cw.thing{ x = x, y = y, life = 1.1, reach = math.min(320, size * 1.7), stays = true, draw = function(_, t)
    for i = 1, 16 do local p = puffs[i]; local k = (t - p[4]) / 0.85
      if k > 0 and k < 1 then local far = size * (0.35 + 0.75 * k); local c = k < 0.16 and 0xfff6c0 or k < 0.34 and 0xffc040 or k < 0.55 and 0xf07020 or 0x4a4650
        C.draw(2, p[1] * far, p[2] * far + size * 0.4 * k * k, p[1] * far, p[2] * far + size * 0.4 * k * k, size * 0.42 * p[3] * (k < 0.3 and 0.4 + 2 * k or 1.43 * (1 - k)), c) end end
    if t < 0.1 then C.draw(2, 0, 0, 0, 0, size * 0.8, 0xffffff) end
  end }
  if o.sound ~= false then C.sound(type(o.sound) == "string" and o.sound or "shotgun") end
  if power > 0 then
    local s = C.size(); local far = size * 2.2 * s
    for _, id in ipairs(C.list(true)) do local p = objects[id]
      if p ~= o.except and not (acts[id] and acts[id].a.steady) then local px, py = C.get(id, "x"), C.get(id, "y") - 55 * s; local dx, dy = px - x, py - y; local d = (dx * dx + dy * dy) ^ 0.5
        if d < far then local k = (1 - d / far) * 0.7 + 0.3; local side = dx == 0 and (math.random(2) == 1 and 1 or -1) or dx > 0 and 1 or -1
          if o.damage then p:hurt(o.damage * k) end
          C.act(id, "throw", side * 1500 * power * k, 1700 * power * k) end end
    end
  end
end
cw.explode = M(cw.explode)
function cw.sound(name) return C.sound(need(name, "string", "the sound")) end

-- health: only there once a mod hurts somebody. Everybody has 100
local health, bars = {}, {}
local function show_bar(p)
  local id = p.id; if bars[id] and bars[id].id then bars[id].t = 0 return end
  bars[id] = cw.thing{ x = p.x, y = p.y, life = 2.5, reach = 34, stays = true, step = function(o) if not p.out then return false end o.x, o.y = p.head_x, p.head_y - 48 * o.size end,
    draw = function(q) q.bar(0, -3, 54, (health[id] or 100) / 100) end }
end
Pet.hurt = M(function(p, n)
  local id = idof(p); if not p.out or p.dead then return 0 end
  local h = (health[id] or 100) - need(n, "number", "how much"); h = h < 0 and 0 or h > 100 and 100 or h; health[id] = h; show_bar(p)
  if n > 0 then fire("hurt", p, n) end
  if h == 0 then health[id] = nil; C.act(id, "ragdoll"); fire("knocked_out", p) end
  return h
end)
Pet.heal = function(p, n) return p:hurt(-(n or 100)) end
Pet.health = function(p) return health[idof(p)] or 100 end

---------------------------------------------------------------- the world
function cw.pet(name) if type(name) == "table" then return name end local id = C.who(need(name, "string", "the name")); return id and objects[id] or nil end
function cw.pets() local r = {}; for i, id in ipairs(C.list(true)) do r[i] = objects[id] end return r end
function cw.everyone() local r = {}; for i, id in ipairs(C.list(false)) do r[i] = objects[id] end return r end
function cw.random_pet() local l = C.list(true); return #l > 0 and objects[l[math.random(#l)]] or nil end
cw.spawn = M(function(name) local p = cw.pet(name); return p and C.act(p.id, "spawn") and p or nil end)
function Pet.spawn(p) return cw.spawn(p) end
function cw.screen() local l, t, r, b = C.screen(); return { left = l, top = t, right = r, bottom = b, width = r - l, height = b - t } end
function cw.mouse() return C.mouse() end
function cw.windows() local l = C.windows(); return l end
function cw.gravity(x) if x == nil then return C.world("gravity") end C.world("gravity", x) end
function cw.bounce(x) if x == nil then return C.world("bounce") end C.world("bounce", x) end
function cw.speed(x) if x == nil then return C.world("speed") end C.world("speed", x) end
function cw.notify(title, text) return C.notify(tostring(title), tostring(text or "")) end
function cw.log(...) local t = pack(...); for i = 1, t.n do t[i] = tostring(t[i]) end C.log(concat(t, " ")) end
print = cw.log
cw.version, cw.api = C.version(), 3

---------------------------------------------------------------- menu lines and AI tools
local menus, tools = {}, {}
function cw.menu(label, f)
  need(f, "function", "what to do"); local n = C.menu(nil, tostring(label), false); if not n then error("too many menu lines", 2) end
  menus[n] = f; local it, on = { }, false; label = tostring(label)
  function it:label(t) label = tostring(t); C.menu(n, label, on) end
  function it:check(v) on = v and true or false; C.menu(n, label, on) end
  function it:remove() menus[n] = nil; C.menu(n) end
  return it
end
function H.menu(n, who) if menus[n] then menus[n](wrap(who)) end end
function cw.tool(t)
  need(t, "table", "the tool"); need(t.name, "string", "its name"); need(t.about, "string", "about"); need(t.run, "function", "run")
  if not C.tool(t.name, t.about) then error("too many tools, or a name that is not only letters, digits and _", 2) end
  tools[t.name] = t.run
end
function H.tool(name, who, text) if tools[name] then tools[name](wrap(who), text) end end

---------------------------------------------------------------- about the mod, its settings, what it remembers
local info, opts, values = {}, {}, {}
function cw.mod(t) need(t, "table", "about the mod"); for _, k in ipairs { "name", "about", "author", "version" } do if t[k] ~= nil then info[k] = tostring(t[k]) end end if t.name ~= nil then C.named(info.name) end end
cw.opt = setmetatable({}, { __index = function(_, k) return values[k] end, __newindex = function() error("settings are changed by the user", 2) end, __metatable = false })
local function fit(o, v)
  if o.kind == "switch" then return v == true or v == 1 end
  if o.kind == "number" then v = tonumber(v) or o.default; if v ~= v then v = o.default end if v < o.min then v = o.min elseif v > o.max then v = o.max end return v end
  if o.kind == "choice" then for _, c in ipairs(o.choices) do if c == v then return v end end return o.default end
  return sub(tostring(v), 1, 300)
end
local kept, store = {}, {}
function cw.option(o)
  need(o, "table", "the setting"); local id = need(o.id, "string", "its id"); local d = o.default
  if #opts >= 20 then error("too many settings", 2) end
  local n = { id = id, name = tostring(o.name or id), about = tostring(o.about or ""), default = d }
  if o.choices then n.kind = "choice"; n.choices = {}; for i, c in ipairs(o.choices) do if i > 30 then break end n.choices[i] = tostring(c) end n.default = tostring(d or n.choices[1])
  elseif type(d) == "boolean" then n.kind = "switch"
  elseif type(d) == "number" then n.kind = "number"; n.min = tonumber(o.min) or 0; n.max = tonumber(o.max) or 100; n.step = tonumber(o.step) or 1
  else n.kind = "text"; n.default = tostring(d or "") end
  opts[#opts + 1] = n
  if kept[id] ~= nil then values[id] = fit(n, kept[id]) else values[id] = n.default end
  return function() return values[id] end
end
function H.set(id, v)
  for _, o in ipairs(opts) do if o.id == id then
    if o.kind == "switch" then v = v == "1" end
    v = fit(o, v); values[id] = v; kept[id] = v; fire("option", id, v); return
  end end
end
local function J(s) return C.json(tostring(s)) end
local function N(v) if v ~= v or v == huge or v == -huge then return "0" end return fmt("%.10g", v) end
function H.json()
  local t = { '"name":', J(info.name or C.id()), ',"about":', J(info.about or ""), ',"author":', J(info.author or ""), ',"version":', J(info.version or ""), ',"opts":[' }
  for i, o in ipairs(opts) do
    local v = values[o.id]
    t[#t + 1] = (i > 1 and "," or "") .. '{"id":' .. J(o.id) .. ',"name":' .. J(o.name) .. ',"about":' .. J(o.about) .. ',"kind":"' .. o.kind .. '"'
    if o.kind == "number" then t[#t + 1] = ',"min":' .. N(o.min) .. ',"max":' .. N(o.max) .. ',"step":' .. N(o.step) .. ',"value":' .. N(v)
    elseif o.kind == "switch" then t[#t + 1] = ',"value":' .. (v and "true" or "false")
    else t[#t + 1] = ',"value":' .. J(v) end
    if o.choices then local c = {}; for k, x in ipairs(o.choices) do c[k] = J(x) end t[#t + 1] = ',"choices":[' .. concat(c, ",") .. "]" end
    t[#t + 1] = "}"
  end
  t[#t + 1] = "]"; return concat(t)
end
local function dump(v, depth)
  local t = type(v)
  if t == "string" then return fmt("%q", v) elseif t == "number" then return v ~= v and "0" or v == huge and "1e999" or v == -huge and "-1e999" or fmt("%q", v) elseif t == "boolean" then return tostring(v)
  elseif t ~= "table" then return nil end
  if depth > 12 then error("cw.store goes too deep (does it contain itself?)", 0) end
  local keys, r = {}, {}
  for k in pairs(v) do if type(k) == "string" or type(k) == "number" then keys[#keys + 1] = k end end
  sort(keys, function(a, b) if type(a) == type(b) then return a < b end return type(a) == "number" end)
  for _, k in ipairs(keys) do local x = dump(v[k], depth + 1); if x then r[#r + 1] = "[" .. dump(k, 0) .. "]=" .. x end end
  return "{" .. concat(r, ",") .. "}"
end
function H.save() local s = "return " .. dump({ store = store, opts = kept }, 0); if s ~= last then if C.save(s) then last = s end end end
function cw.save() H.save() end
do
  local text = C.saved()
  local f = text and load(text, "=saved", "t", {})
  local ok, t = pcall(f or function() end)
  if ok and type(t) == "table" then store = type(t.store) == "table" and t.store or {}; kept = type(t.opts) == "table" and t.opts or {}; last = text end
end
local real = setmetatable({}, { __index = function(_, k) if k == "store" then return store end return cw[k] end,
  __newindex = function(_, k, v) if k == "store" then error("fill cw.store instead of replacing it: cw.store.name = value", 2) end cw[k] = v end, __metatable = false })

function H.info(name, about, author, version) info.name, info.about, info.author, info.version = name, about, author, version end     -- from manifest.json
function H.stop() fire("stop") end

-- require "name": another file of the same mod folder
local loaded = {}
function require(name)
  need(name, "string", "the name"); if loaded[name] ~= nil then return loaded[name] end
  local text = C.file(name .. ".lua"); if not text then error('there is no "' .. name .. '.lua" next to main.lua', 2) end
  local f, e = load(text, "@" .. name .. ".lua", "t"); if not f then error(e, 0) end
  loaded[name] = true; local r = f(name); if r ~= nil then loaded[name] = r end
  return loaded[name]
end
_G.cw = real
return H
