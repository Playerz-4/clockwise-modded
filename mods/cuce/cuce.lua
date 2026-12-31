-- C.U.C.E core: the small glue library that C.U.C.E and its addons use.
-- Addons can call these functions directly, or send C.U.C.E scripts with
-- cw.send("cuce", "give yamato Trey; use yamato Trey").
local C = {}
C.version = "1.0"
C.devices = {}
C.order = {}
C.holds = {}
C.things = {}
C.hooks = {}
C.options = {}
C.commands = {}
_G.CUCE = C

local sound_on = cw.option{ id = "cuce_sound", name = "Sounds", default = true }

function C.option(o)
  local get = cw.option(o)
  C.options[o.id] = get
  return get
end

function C.sound(path)
  if not sound_on() then return false end
  local ok, err = pcall(cw.sound, path)
  if not ok then cw.log("CUCE sound failed: " .. tostring(path) .. ": " .. tostring(err)) end
  return ok
end

-- Stop the current sound. A silent WAV replaces it. Short song pieces also
-- stop on their own, so the music stops quickly on every sound system.
function C.sound_stop()
  if cw.sound_stop then pcall(cw.sound_stop) else pcall(cw.sound, "sounds/silence.wav") end
end

function C.on(event, fn)
  C.hooks[event] = C.hooks[event] or {}
  local tab = C.hooks[event]
  tab[#tab + 1] = fn
  return function()
    for i = #tab, 1, -1 do
      if tab[i] == fn then table.remove(tab, i) end
    end
  end
end

function C.emit(event, ...)
  for _, fn in ipairs(C.hooks[event] or {}) do pcall(fn, ...) end
end

-- Run one addon safely. A broken addon is logged and does not stop C.U.C.E.
function C.addon(name, setup)
  local ok, err = pcall(setup, C)
  if not ok then
    cw.log("CUCE addon failed (" .. tostring(name) .. "): " .. tostring(err))
  end
  return ok
end

local sheets = 0
local sheet_max = 20

-- Play a list of pictures once at x, y. step_secs is the time for one picture.
-- opts: grow, fade, alpha, life, dx, dy, flip, vx, vy, gravity. Keeps effects light.
-- At most C.sheet_max (20) picture sheets are alive at once; extra calls return nil.
function C.sheet(frames, x, y, height, step_secs, opts)
  opts = opts or {}
  local n = frames and #frames or 0
  if n == 0 then return nil end
  if sheets >= (C.sheet_max or sheet_max) then return nil end
  local dur = opts.life or (step_secs * n)
  local per = dur / n
  sheets = sheets + 1
  cw.after(dur + 0.05, function() sheets = math.max(0, sheets - 1) end)
  return C.thing{
    x = x, y = y, vx = opts.vx or 0, vy = opts.vy or 0, gravity = opts.gravity,
    life = dur, reach = opts.reach or math.max(120, height * 1.4),
    draw = function(g, t)
      local k = math.floor(t / per) + 1
      if k > n then k = n elseif k < 1 then k = 1 end
      local u = math.min(1, t / dur)
      local h = height
      if opts.grow then h = height * (0.55 + 0.75 * u) end
      local a = opts.alpha or 1
      if opts.fade and u > 0.55 then a = a * math.max(0, (1 - u) / 0.45) end
      C.pic(g, frames[k], opts.dx or 0, opts.dy or 0, h, { alpha = a, flip = opts.flip })
    end,
  }
end

-- Keep track of every thing the mod makes, so "stop" can pack them away.
function C.thing(t)
  local rec = {}
  local old_step, old_gone = t.step, t.gone
  t.step = function(it, time, dt)
    rec.it = it
    if old_step then return old_step(it, time, dt) end
    return true
  end
  t.gone = function(it)
    C.things[rec] = nil
    if old_gone then old_gone(it) end
  end
  C.things[rec] = true
  local ok, res = pcall(cw.thing, t)
  if not ok then
    C.things[rec] = nil
    cw.log("CUCE thing failed: " .. tostring(res))
    return nil
  end
  if res ~= nil then rec.it = res end
  return res
end

function C.clear_things()
  local list = {}
  for rec in pairs(C.things) do list[#list + 1] = rec end
  C.things = {}
  for _, rec in ipairs(list) do
    if rec.it then pcall(function() rec.it:remove() end) end
  end
end

-- Draw a picture at a given height and keep its shape. Extra options are copied.
function C.pic(g, img, x, y, h, opts)
  if not img then return end
  local o = {}
  if opts then
    for k, v in pairs(opts) do o[k] = v end
  end
  local ih = img.height or 1
  local iw = img.width or ih
  if not o.width then o.width = h * iw / ih end
  g.image(img, x, y, o)
end

function C.find(name)
  if not name or name == "" then return nil end
  for _, p in ipairs(cw.everyone()) do
    if p.name == name then return p end
  end
  local ok, p = pcall(cw.pet, name)
  if ok then return p end
  return nil
end

function C.nearest(pet, maxdist, allow_dead)
  if not pet then return nil end
  for _, o in ipairs(cw.near(pet.x, pet.y, maxdist or 5000, pet)) do
    if not o.held and (allow_dead or not o.dead) then return o end
  end
  return nil
end

local image_cache = {}

-- Load a picture once and share it between addons.
function C.image(path)
  local img = image_cache[path]
  if not img then
    img = cw.image(path)
    image_cache[path] = img
  end
  return img
end

function C.alive(pet)
  return pet ~= nil and not pet.dead
end

function C.say(pet, text, secs)
  if pet and pet.say then pcall(pet.say, pet, text, secs) end
end

-- Everybody on the screen right now.
function C.pets()
  local ok, list = pcall(cw.pets)
  if ok and type(list) == "table" then return list end
  return {}
end

-- The screen edges: .left .top .right .bottom .width .height.
function C.screen()
  local ok, s = pcall(cw.screen)
  if ok and type(s) == "table" then return s end
  return { left = 0, top = 0, right = 1280, bottom = 720, width = 1280, height = 720 }
end

-- Make a pet dance. False if they are busy or gone.
function C.dance(pet)
  if not C.alive(pet) or not pet.dance then return false end
  local ok, res = pcall(pet.dance, pet)
  return ok and res ~= false and res ~= nil
end

-- Stop what a pet is doing right now: dancing, a move, a game or a stunt.
function C.stop(pet)
  if not pet then return false end
  local did = false
  if pet.stop then
    local ok, res = pcall(pet.stop, pet)
    if ok and res ~= false then did = true end
  end
  if pet.free then
    local ok, res = pcall(pet.free, pet)
    if ok and res ~= false then did = true end
  end
  return did
end

-- Seconds since the mod started.
function C.time()
  local ok, t = pcall(cw.time)
  return ok and tonumber(t) or 0
end

-- Pets near a point, nearest first.
function C.near(x, y, dist, except)
  local ok, list = pcall(cw.near, x, y, dist, except)
  if ok and type(list) == "table" then return list end
  return {}
end

-- Tell Clockwise about this mod.
function C.mod(def)
  local ok, res = pcall(cw.mod, def)
  return ok and res or nil
end

-- A small burst of sparks or smoke.
function C.burst(x, y, opts)
  return pcall(cw.burst, x, y, opts)
end

function C.log(...)
  cw.log(...)
end

function C.face(pet, target)
  if pet and target and pet.look_at then
    pcall(function() pet:look_at(target) end)
  end
end

function C.beam(pet, target, opts)
  if not pet or not target then return false end
  return (pcall(function() pet:beam(target, opts) end))
end

-- Short names for the time tools, so addons can stay inside C.U.C.E.
function C.after(secs, fn) return cw.after(secs, fn) end
function C.every(secs, fn) return cw.every(secs, fn) end
function C.run(fn) return cw.run(fn) end
function C.menu(name, fn, opts) return cw.menu(name, fn, opts) end
function C.tool(def) return cw.tool(def) end
function C.get(id) return C.devices[id] end

-- Make a pet act, pose or draw for a while. False if they are busy.
function C.act(pet, def)
  if not pet or not pet.act or not def then return false end
  local ok, res = pcall(pet.act, pet, def)
  return ok and res ~= false and res ~= nil
end

-- Make a pet bigger or smaller (0.4 to 2). False if it can't right now.
function C.resize(pet, scale)
  if not pet or not pet.resize then return false end
  local ok, res = pcall(pet.resize, pet, scale)
  return ok and res ~= false
end

-- C.U.C.E giant head: a separate copy of the pet, made only to put the
-- pet's own giant head on top of something at height "top". The real pet
-- stays the same size. The copy is hidden until "start + rise", then only
-- its head shows above the cover.
--   local head = C.giant_head(pet, { x = pet.x, y = pet.y, start = 1.2,
--     top = 190, scale = 1.6, rise = 0.25, seconds = 6,
--     cover = function(g, t, lift) ... end })
--   head:say("text", 4)     head:stop()     head.pet is the copy
function C.giant_head(pet, opts)
  opts = opts or {}
  if not pet or pet.dead or not pet.duplicate then return nil end
  local ok, copy = pcall(pet.duplicate, pet)
  if not ok or not copy then return nil end
  local x = opts.x or pet.x
  local y = opts.y or pet.y
  local top = tonumber(opts.top) or 190
  local start = tonumber(opts.start or opts.delay) or 0
  local rise = math.max(0, tonumber(opts.rise) or 0.25)
  local want = tonumber(opts.scale) or 1.6
  want = math.min(2, math.max(0.4, want))
  local seconds = tonumber(opts.seconds) or (start + rise + 4.5)
  local cover = opts.cover
  local old_scale = copy.scale or 1
  local base_h = copy.height or 120
  local estimate = 0.56 * base_h * want / old_scale
  local measure = nil
  local resized = false
  local cleaned = false
  local lift = 0
  local reveal = start + rise
  if copy.teleport then pcall(copy.teleport, copy, x, y) end
  local head = { pet = copy, lift = 0 }

  local function cleanup(p)
    if cleaned then return end
    cleaned = true
    if resized and p and C.alive(p) then C.resize(p, old_scale) end
    if p then
      C.after(0, function()
        if p.bye then pcall(p.bye, p) end
      end)
    end
  end

  head.started = C.act(copy, {
    seconds = seconds,
    steady = true,
    step = function(p, t)
      p.x = x
      if t < start then
        p.hidden = true
        p.lift = 0
        return {}
      end
      if not resized then
        resized = true
        p.hidden = true
        C.resize(p, want)
      end
      if t < reveal then
        p.hidden = true
        p.lift = 0
        lift = 0
        return {}
      end
      p.hidden = false
      local head_bottom = measure or estimate
      local target = top - head_bottom
      if target < 0 then target = 0 end
      lift = target
      p.lift = lift
      head.lift = lift
      return {}
    end,
    draw = function(g, t, p)
      if t < reveal then return end
      local hb = g.head_y - g.head_r
      if hb and hb > 0 then measure = hb end
      if cover then pcall(cover, g, t, lift) end
    end,
    done = function(p) cleanup(p) end,
  })
  if not head.started then
    cleanup(copy)
    return nil
  end
  function head:say(text, secs) C.say(copy, text, secs) end
  function head:stop()
    if copy and copy.stop then pcall(copy.stop, copy) end
    cleanup(copy)
  end
  return head
end

-- Where the held thing points: the tip of the gun, or the hand.
function C.tip(pet)
  if not pet then return nil end
  local h = pet:holding()
  if h then
    local ok, x, y = pcall(function() return h:tip() end)
    if ok and x then return x, y end
  end
  return pet.hand_x, pet.hand_y
end

-- Keep a position on the screen.
function C.clamp(x, y)
  local s = cw.screen()
  if s.right and s.right > s.left then
    x = math.max(s.left + 20, math.min(s.right - 20, x))
    y = math.max(s.top + 50, math.min(s.bottom - 10, y))
  end
  return x, y
end

-- Put something in the pet's hand and remember it as a C.U.C.E device.
function C.hold(pet, id, drawable, opts)
  if not pet or pet.dead then return nil end
  local old = pet:holding()
  if old then pcall(function() old:remove() end) end
  local o = {}
  if opts then
    for k, v in pairs(opts) do o[k] = v end
  end
  o.cuce = id
  local h = pet:hold(drawable, o)
  if h then
    C.holds[pet.name] = { id = id, handle = h }
  else
    C.holds[pet.name] = nil
  end
  return h
end

function C.active_id(pet)
  if not pet then return nil end
  local a = C.holds[pet.name]
  if not a then return nil end
  local h = pet:holding()
  if not h then
    C.holds[pet.name] = nil
    return nil
  end
  if h.cuce and h.cuce ~= a.id then
    C.holds[pet.name] = nil
    return nil
  end
  return a.id
end

-- Addons call this to add a new device. It creates a menu line by itself.
function C.register(def)
  if type(def) ~= "table" or type(def.id) ~= "string" then
    cw.log("CUCE: register needs a table with an id")
    return nil
  end
  if C.devices[def.id] then
    cw.log("CUCE: device already registered: " .. def.id)
    return C.devices[def.id]
  end
  C.devices[def.id] = def
  C.order[#C.order + 1] = def.id
  if def.name and def.automenu ~= false then
    local id = def.id
    local group = def.group or "C.U.C.E: Addons"
    def._line = cw.menu(def.name, function(pet) C.equip(id, pet) end, { group = group })
  end
  C.emit("device_registered", def)
  return def
end

function C.equip(id, pet, target)
  local def = C.devices[id]
  if not def or not pet or pet.dead then return false end
  local ok, res
  if def.give then ok, res = pcall(def.give, pet, target)
  elseif def.use then ok, res = pcall(def.use, pet, target)
  else return false end
  if not ok then
    cw.log("CUCE device " .. tostring(id) .. " give failed: " .. tostring(res))
    return false
  end
  if res then C.emit("equip", id, pet) end
  return res
end

function C.trigger(id, pet, target, mode)
  local def = C.devices[id]
  if not def or not pet then return false end
  if type(pet) == "string" then pet = C.find(pet) end
  if type(target) == "string" then target = C.find(target) end
  if not pet then return false end
  local fn
  if mode == "alt" then
    fn = def.alt or def.rub
  elseif mode == "click" then
    fn = def.click or def.use
  else
    fn = def.use
  end
  if not fn then return false end
  local ok, res = pcall(fn, pet, target)
  if not ok then
    cw.log("CUCE device " .. tostring(id) .. " " .. tostring(mode or "use") .. " failed: " .. tostring(res))
    return false
  end
  if res then C.emit("trigger", id, pet, mode or "use") end
  return res
end

function C.click(pet)
  local id = C.active_id(pet)
  if not id then return false end
  return C.trigger(id, pet, nil, "click")
end

function C.rub(pet)
  local id = C.active_id(pet)
  if not id then return false end
  return C.trigger(id, pet, nil, "alt")
end

-- Real damage for a pet, with the wound, fall and death the program already has.
function C.hurt(o, dmg, by, x, y, kill)
  if not o or o.dead then return false end
  if o.hp ~= nil and o.hp <= 0 then return false end
  dmg = dmg or 20
  local hp = o.hp or 100
  local lethal = kill or hp <= dmg
  local use_dmg = lethal and math.max(1, hp) or dmg
  pcall(function()
    o:shot{ weapon = "shotgun", damage = use_dmg, x = x or o.x, y = y or (o.y - 60 * (o.size or 1)), from = by, stand = true }
  end)
  if lethal and not o.dead then
    local dir = math.random(2) == 1 and 1 or -1
    if by then dir = o.x >= by.x and 1 or -1 end
    pcall(function() o:throw(dir * 220 * (o.size or 1), 90) end)
    pcall(function() o:kill(by) end)
  end
  return true
end

-- A shared blast helper: real damage to everybody inside. Generated effects
-- (cw.burst, cw.explode) are opt-in with visual = true and explode = true,
-- so mods can use their own sprites without extra particles.
function C.blast(x, y, o)
  o = o or {}
  local radius = tonumber(o.radius) or 200
  local damage = tonumber(o.damage) or 60
  local kill = o.kill
  local except = o.except
  local by = o.by
  if o.visual then
    pcall(cw.burst, x, y, {
      count = o.count or 50, speed = o.speed or 900, life = o.life or 1.4, gravity = 0.5,
      colors = o.colors or { "#fff4b0", "#ffb020", "#ff5a1e", "#8a2a12" },
    })
  end
  if o.explode then
    pcall(cw.explode, x, y, {
      size = radius, power = o.power or 1.2, damage = 0, except = except,
      sound = o.sound or false,
    })
  end
  local list = cw.near(x, y, radius, nil)
  for _, p in ipairs(list) do
    if p ~= except and not p.dead then
      C.hurt(p, damage, by, x, y, kill)
    end
  end
  C.emit("blast", x, y, radius, by)
  return true
end

---------------------------------------------------------------- C.U.C.E script language
local function split_words(line)
  local words, i = {}, 1
  local len = #line
  while i <= len do
    local c = line:sub(i, i)
    if c == '"' or c == "'" then
      local q, j, buf = c, i + 1, {}
      while j <= len and line:sub(j, j) ~= q do
        if line:sub(j, j) == "\\" and j < len then j = j + 1 end
        buf[#buf + 1] = line:sub(j, j)
        j = j + 1
      end
      words[#words + 1] = table.concat(buf)
      i = j + 1
    elseif c:match("%s") then
      i = i + 1
    else
      local j = i
      while j <= len and not line:sub(j, j):match("%s") do j = j + 1 end
      words[#words + 1] = line:sub(i, j - 1)
      i = j
    end
  end
  return words
end

local function expand(word, vars)
  if not word:find("%$") then return word end
  word = word:gsub("%${([^}]+)}", function(k) return vars[k] or "" end)
  word = word:gsub("%$([%w_]+)", function(k) return vars[k] or "" end)
  return word
end

-- Build a tree: repeat <n> ... end and if <check> ... else ... end.
local function parse_script(text)
  local root = {}
  local stack = { { body = root } }
  for part in (text .. "\n"):gmatch("([^;\r\n]+)") do
    part = part:gsub("^%s+", ""):gsub("%s+$", "")
    if part ~= "" then
      local line = part:gsub("|", " ")
      local w = split_words(line)
      local cmd = w[1] and w[1]:lower() or ""
      local top = stack[#stack]
      if cmd == "end" or cmd == "done" then
        if #stack > 1 then table.remove(stack) end
      elseif cmd == "else" then
        if top.node and top.node.kind == "if" then
          top.node.elsebody = {}
          stack[#stack] = { body = top.node.elsebody, node = top.node }
        end
      elseif cmd == "repeat" or cmd == "loop" then
        local node = { kind = "repeat", n = tonumber(w[2]) or 2, body = {} }
        top.body[#top.body + 1] = node
        stack[#stack + 1] = { body = node.body }
      elseif cmd == "if" then
        local node = { kind = "if", cond = w, body = {}, elsebody = nil }
        top.body[#top.body + 1] = node
        stack[#stack + 1] = { body = node.body, node = node }
      else
        top.body[#top.body + 1] = { kind = "cmd", cmd = cmd, words = w }
      end
    end
  end
  return root
end

-- Checks for if: holding <device> <pet>, alive <pet>, dead <pet>, flag <name>.
local function check_cond(cond, vars)
  local c = {}
  for i = 1, #cond do c[i] = expand(cond[i], vars) end
  local what = (c[1] or ""):lower()
  if what == "holding" then
    local pet = C.find(c[3])
    return pet ~= nil and C.active_id(pet) == ((c[2] or ""):lower())
  elseif what == "alive" or what == "exists" then
    local pet = C.find(c[2])
    return pet ~= nil and not pet.dead
  elseif what == "dead" then
    local pet = C.find(c[2])
    return pet ~= nil and pet.dead
  elseif what == "flag" or what == "has" then
    local v = vars[c[2] or ""]
    return v ~= nil and v ~= "" and v ~= "false" and v ~= "0"
  end
  return false
end

local builtin_help = "give, use, alt, fire, blast, burst, say, spawn, heal, kill, face, move, push, teleport, wait, set, repeat ... end, if ... else ... end, log, devices, device, giveall, hooks, help"

local function text_from(w, first)
  local out = {}
  for i = first, #w do out[#out + 1] = w[i] end
  return table.concat(out, " ")
end

local function run_command(cmd, words, vars)
  local w = {}
  for i = 1, #words do w[i] = expand(words[i], vars) end
  -- An addon command may take over; return false to fall through to a built-in.
  local custom = C.commands[cmd]
  if custom then
    local ok, res = pcall(custom, w, vars)
    if not ok then cw.log("CUCE command '" .. cmd .. "' failed: " .. tostring(res)) end
    if res ~= false then return end
  end

  -- give/equip <device> <pet>
  if cmd == "give" or cmd == "equip" then
    local pet = C.find(w[3])
    if w[2] and pet then C.equip(w[2]:lower(), pet) end
  -- use/click <device> <pet> [target]
  elseif cmd == "use" or cmd == "click" then
    local pet, target = C.find(w[3]), C.find(w[4])
    if w[2] and pet then C.trigger(w[2]:lower(), pet, target, "use") end
  -- alt/rub <device> <pet> [target]
  elseif cmd == "alt" or cmd == "rub" then
    local pet, target = C.find(w[3]), C.find(w[4])
    if w[2] and pet then C.trigger(w[2]:lower(), pet, target, "alt") end
  -- fire <pet> [alt] : use whatever they hold
  elseif cmd == "fire" then
    local pet = C.find(w[2])
    if pet then
      if w[3] and (w[3]:lower() == "alt" or w[3]:lower() == "rub") then
        C.rub(pet)
      else
        C.click(pet)
      end
    end
  elseif cmd == "wait" then
    cw.wait(math.max(0, tonumber(w[2]) or 0))
  elseif cmd == "set" or cmd == "let" then
    if w[2] then vars[w[2]] = text_from(w, 3) end
  elseif cmd == "blast" then
    local d = tonumber(w[5]) or 100
    C.blast(tonumber(w[2]) or 0, tonumber(w[3]) or 0, {
      radius = tonumber(w[4]) or 220, damage = d, kill = d >= 100,
    })
  elseif cmd == "burst" then
    local colors = { "#fff4b0", "#ffb020", "#ff5a1e" }
    if w[5] then colors = { w[5], "#ffffff" } end
    pcall(cw.burst, tonumber(w[2]) or 0, tonumber(w[3]) or 0, {
      count = tonumber(w[4]) or 30, speed = 420, life = 1.2, gravity = 0.6,
      colors = colors,
    })
  elseif cmd == "say" then
    local pet = C.find(w[2])
    if pet then
      local s = text_from(w, 3)
      pet:say(s ~= "" and s or "...")
    end
  elseif cmd == "spawn" then
    if w[2] then cw.spawn(w[2]) end
  elseif cmd == "heal" then
    local pet = C.find(w[2])
    if pet then
      if pet.dead then pet:revive() end
      pcall(function() pet:patch() end)
    end
  elseif cmd == "kill" then
    local pet = C.find(w[2])
    if pet and not pet.dead then
      local by = C.find(w[3])
      if by then pet:kill(by) else pet:kill() end
    end
  elseif cmd == "face" then
    local pet, target = C.find(w[2]), C.find(w[3])
    if pet and target then
      pcall(function() pet:look_at(target) end)
    end
  elseif cmd == "move" then
    local pet = C.find(w[2])
    if pet and tonumber(w[3]) and tonumber(w[4]) then
      pcall(function() pet:leap(tonumber(w[3]), tonumber(w[4])) end)
    end
  elseif cmd == "push" then
    local pet = C.find(w[2])
    if pet then
      pcall(function() pet:push(tonumber(w[3]) or 0, tonumber(w[4]) or 0) end)
    end
  elseif cmd == "teleport" then
    local pet = C.find(w[2])
    if pet and tonumber(w[3]) then
      local y = tonumber(w[4])
      if y then pcall(function() pet:teleport(tonumber(w[3]), y) end)
      else pcall(function() pet:teleport(tonumber(w[3])) end) end
    end
  elseif cmd == "log" then
    cw.log(text_from(w, 2))
  elseif cmd == "devices" then
    cw.log("CUCE devices: " .. table.concat(C.order, ", "))
  elseif cmd == "device" then
    local def = C.devices[(w[2] or ""):lower()]
    if def then
      cw.log("CUCE device " .. def.id .. ": " .. tostring(def.name or "") .. " - " .. tostring(def.about or ""))
    else
      cw.log("CUCE: no device named " .. tostring(w[2]))
    end
  elseif cmd == "giveall" then
    local id = (w[2] or ""):lower()
    for _, p in ipairs(cw.pets()) do C.equip(id, p) end
  elseif cmd == "hooks" then
    local list = {}
    for name, tab in pairs(C.hooks) do list[#list + 1] = name .. "(" .. #tab .. ")" end
    table.sort(list)
    cw.log("CUCE hooks: " .. table.concat(list, ", "))
  elseif cmd == "help" then
    local names = {}
    for id in pairs(C.commands) do names[#names + 1] = id end
    table.sort(names)
    cw.log("CUCE commands: " .. builtin_help .. (#names > 0 and ("; addon: " .. table.concat(names, ", ")) or ""))
  else
    cw.log("CUCE script: unknown command '" .. cmd .. "' (try help)")
  end
end

local function exec_nodes(nodes, vars)
  for _, node in ipairs(nodes) do
    if node.kind == "repeat" then
      local n = math.max(0, math.min(1000, math.floor(node.n)))
      for _ = 1, n do exec_nodes(node.body, vars) end
    elseif node.kind == "if" then
      if check_cond(node.cond, vars) then
        exec_nodes(node.body, vars)
      elseif node.elsebody then
        exec_nodes(node.elsebody, vars)
      end
    else
      run_command(node.cmd, node.words, vars)
    end
  end
end

-- Add a command to the script language from an addon.
function C.command(name, fn)
  if type(name) ~= "string" or type(fn) ~= "function" then
    cw.log("CUCE: command needs a name and a function")
    return false
  end
  C.commands[name:lower()] = fn
  return true
end

-- C.U.C.E script:
--   give <device> <pet>            use <device> <pet> [target]
--   alt <device> <pet> [target]    fire <pet> [alt]
--   giveall <device>               blast <x> <y> [radius] [damage]
--   burst <x> <y> [count] [color]  say <pet> <text...>
--   spawn <pet>   heal <pet>       kill <pet> [by]
--   face <pet> <target>            move <pet> <x> <y>
--   push <pet> <right> <up>        teleport <pet> <x> [y]
--   wait <seconds>                 set <name> <value...>
--   $name or ${name} inserts a value
--   repeat <n> ... end             if <check> ... else ... end
--     checks: holding <device> <pet>, alive <pet>, dead <pet>, flag <name>
--   log <text...>                  devices   device <id>
--   hooks                          help
function C.run_script(text)
  if type(text) ~= "string" then return false end
  local tree = parse_script(text)
  local vars = {}
  cw.run(function() exec_nodes(tree, vars) end)
  return true
end

C.script = C.run_script

-- Other mods talk to C.U.C.E with cw.send("cuce", "give yamato Trey; use yamato Trey")
function C.message(topic, text)
  if type(text) ~= "string" then return false end
  local t = type(topic) == "string" and topic:lower() or ""
  if t == "cuce" or t == "c.u.c.e" or t == "cuce.script" or t == "cuce_script" then
    C.run_script(text)
    return true
  end
  return false
end

return C
