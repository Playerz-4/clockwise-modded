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
local EVENTS = {}; for _, n in ipairs { "tick", "second", "minute", "spawn", "leave", "state", "grab", "drop", "thrown", "land", "window", "die", "revive", "click", "rub", "say", "talk", "option", "stop" } do EVENTS[n] = {} end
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
  if now >= sec then sec = now + 1; fire("second") end
  if now >= min then if min > 0 then fire("minute") end min = now + 60 end
end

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
