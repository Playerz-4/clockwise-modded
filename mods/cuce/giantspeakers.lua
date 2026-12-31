-- Giant Speakers addon for C.U.C.E, using ONLY C.U.C.E calls.
-- An alternative to the Boombox: two giant speakers fall from the sky, one
-- on the left and one on the right. They land in the middle. The lights
-- change colour to the beat, and every friend dances to the song.
-- Click a speaker to toggle the show on or off. Use the menu again to
-- remove the speakers.
-- Import ANY song (mp4, wav, ogg, mp3, m4a...) with:
--   python CUCE/import_audio.py <file>
local C = require "cuce"

local SONG_PATH, SONG_TIME, SONG_READY = nil, 0, false
local SONG_CHUNKS = {}

-- Read the song file again, so a new import works without a restart.
local function read_track()
  if type(package) == "table" and type(package.loaded) == "table" then
    package.loaded["giant_speakers_track"] = nil
  end
  local ok_track, track = pcall(require, "giant_speakers_track")
  SONG_PATH, SONG_TIME = nil, 0
  SONG_CHUNKS = {}
  if ok_track and type(track) == "table" then
    if type(track.chunks) == "table" then
      local total = 0
      for _, ch in ipairs(track.chunks) do
        if type(ch) == "table" and type(ch.path) == "string" then
          local secs = tonumber(ch.seconds) or 0
          if secs > 0 then
            SONG_CHUNKS[#SONG_CHUNKS + 1] = { path = ch.path, seconds = secs }
            total = total + secs
          end
        end
      end
      if #SONG_CHUNKS > 0 then
        SONG_PATH = SONG_CHUNKS[1].path
        SONG_TIME = tonumber(track.seconds) or total
      end
    elseif type(track.path) == "string" then
      SONG_PATH = track.path
      SONG_TIME = tonumber(track.seconds) or 0
      if SONG_TIME > 0 then
        SONG_CHUNKS[1] = { path = SONG_PATH, seconds = SONG_TIME }
      end
    end
  end
  SONG_READY = SONG_PATH ~= nil and SONG_TIME > 0
end
read_track()

local FALL = 0.85        -- seconds to fall from the sky
local BEAT = 0.30        -- seconds for one light pulse

local COLORS = {
  { hex = "#27e8ff", light = "textures/light_cyan.png" },
  { hex = "#ff3df2", light = "textures/light_magenta.png" },
  { hex = "#ffe23d", light = "textures/light_yellow.png" },
  { hex = "#62ff4a", light = "textures/light_lime.png" },
  { hex = "#ff9b2a", light = "textures/light_orange.png" },
  { hex = "#a06bff", light = "textures/light_purple.png" },
  { hex = "#3d7bff", light = "textures/light_blue.png" },
  { hex = "#ff4545", light = "textures/light_red.png" },
}
local LIGHTS = {}
for i = 1, #COLORS do LIGHTS[i] = C.image(COLORS[i].light) end

-- Keep the drawing light: simple fills and dots, one soft light picture.
-- Note: g.box and g.fill take the BOTTOM-LEFT corner of the shape.
-- g.dot and g.text take the middle.
local function draw_speaker(g, t, side, on)
  local landed = t >= FALL
  local playing = landed and on
  local idx, beat = 1, 0
  if playing then
    local k = t - FALL
    idx = math.floor(k / BEAT) % #COLORS + 1
    beat = 0.5 + 0.5 * math.sin(k * math.pi / BEAT)
  end
  local hex = playing and COLORS[idx].hex or "#6b7398"
  if playing and LIGHTS[idx] then
    C.pic(g, LIGHTS[idx], -side * 55, 0, 240 + beat * 55,
      { alpha = 0.28 + 0.32 * beat })
  end
  -- Base with two feet.
  g.fill(-62, -116, 30, 12, "#141622")
  g.fill(32, -116, 30, 12, "#141622")
  g.fill(-78, -104, 156, 16, "#202338")
  g.fill(-68, -90, 136, 4, "#7a83ad")
  -- Cabinet. The colours are light enough to see on dark screens.
  g.box(-67, -86, 134, 176, "#4a5070")
  g.fill(-61, -82, 122, 166, "#282c44")
  -- Brand plate with CUCE text.
  g.fill(-52, 68, 104, 18, "#141622")
  g.text(0, 77, "CUCE", 3, "#f2f2ff")
  -- Big woofer, middle cone and tweeter.
  g.dot(0, -24, 41, "#0c0d14")
  g.dot(0, -24, 31, "#5a6188")
  g.dot(0, -24, 15 + beat * 7, hex)
  g.dot(0, 38, 17, "#0c0d14")
  g.dot(0, 38, 8 + beat * 3, hex)
  g.dot(0, 62, 5, "#ffffff")
  -- Coloured light strips on the sides.
  g.fill(-58, -12, 5, 64, hex)
  g.fill(53, -12, 5, 64, hex)
end

local active = nil

local function remove_thing(t)
  if t then pcall(function() t:remove() end) end
end

local function effects_off(show)
  if not show.on then return end
  show.on = false
  show.seq = (show.seq or 0) + 1
  if show.stop_dance then pcall(show.stop_dance) end
  show.stop_dance = nil
  -- Cut the sound now, and stop what every pet is doing.
  C.sound_stop()
  for _, p in ipairs(C.pets()) do
    if C.alive(p) then C.stop(p) end
  end
end

local function effects_on(show)
  if not show.alive or show.on or not show.landed then return false end
  read_track()
  if not SONG_READY then
    if show.owner and C.alive(show.owner) then
      C.say(show.owner, "import a song first", 2)
    end
    C.log("Giant Speakers: run python CUCE/import_audio.py <song file>")
    return false
  end
  show.on = true
  show.seq = (show.seq or 0) + 1
  local my = show.seq
  -- Play from timers, not from a thing step callback. Long songs are split
  -- into short pieces, one after another. When the show turns off, the next
  -- piece is never started.
  local function play_chunk(index)
    if not show.on or show.seq ~= my then return end
    local ch = SONG_CHUNKS[index]
    if not ch then return end
    C.sound(ch.path)
    C.after(math.max(0.05, ch.seconds - 0.015), function()
      if show.on and show.seq == my then play_chunk(index + 1) end
    end)
  end
  if #SONG_CHUNKS > 0 then
    C.after(0, function()
      if show.on and show.seq == my then play_chunk(1) end
    end)
  elseif SONG_PATH then
    C.after(0, function()
      if show.on and show.seq == my then C.sound(SONG_PATH) end
    end)
  end
  local function dance_all()
    if not show.on or show.seq ~= my then return end
    for _, p in ipairs(C.pets()) do
      -- Skip pets that are already busy, so the dance is not restarted
      -- again and again.
      if C.alive(p) and not p.busy then C.dance(p) end
    end
  end
  dance_all()
  show.stop_dance = C.every(0.6, dance_all)
  C.after(SONG_TIME + 0.4, function()
    if show.seq == my then effects_off(show) end
  end)
  C.emit("giant_speakers", show.owner)
  return true
end

local function end_show(show)
  if not show or not show.alive then return end
  effects_off(show)
  show.alive = false
  remove_thing(show.left)
  remove_thing(show.right)
  show.left, show.right = nil, nil
  if active == show then active = nil end
end

local function toggle_show(show)
  if not show or not show.alive or not show.landed then return true end
  if show.on then
    effects_off(show)
    if show.owner and C.alive(show.owner) then
      C.say(show.owner, "speakers off", 1.5)
    end
  else
    effects_on(show)
  end
  return true
end

local function spawn_speaker(show, side, x, land_y, start_y)
  return C.thing{
    x = x, y = start_y, vx = 0, vy = 0, gravity = 0,
    life = 1e9, reach = 320,
    draw = function(g, t) draw_speaker(g, t, side, show.on) end,
    step = function(it, t, dt)
      if t < FALL then
        local u = t / FALL
        it.x = x
        it.y = start_y + (land_y - start_y) * (u * u)
      else
        if not show.landed then
          if show.land then show.land() end
        end
        local k = t - FALL
        if k < 0.6 then
          it.x = x + math.sin(k * 42) * 5 * math.exp(-k * 9)
        else
          it.x = x
        end
        it.y = land_y
      end
      return true
    end,
    click = function(it, cx, cy, button)
      if button == "right" then
        if show.owner and C.alive(show.owner) then
          C.say(show.owner, "open CUCE folder, run import_audio.cmd", 3.5)
        end
        C.log("Giant Speakers: Clockwise mods cannot open Explorer. Open the CUCE folder and run import_audio.cmd to pick a song, or drag a song onto it.")
        return true
      end
      toggle_show(show)
      return true
    end,
  }
end

local function activate(pet)
  -- Using the menu again removes the speakers.
  if active then
    end_show(active)
    if C.alive(pet) then C.say(pet, "GIANT SPEAKERS OFF", 1.5) end
    return true
  end
  if not C.alive(pet) then return false end
  local s = C.screen()
  local left = s.left or 0
  local right = s.right or (left + (s.width or 1280))
  local top = s.top or 0
  local bottom = s.bottom or (top + (s.height or 720))
  local w = math.max(200, right - left)
  local x1 = left + w * 0.27
  local x2 = right - w * 0.27
  -- The speaker bottom is 116 units under its middle. Put the feet on the floor.
  local land_y = bottom - 128
  local start_y = top - 160
  local show = { alive = true, on = false, landed = false, owner = pet }
  show.land = function()
    if not show.alive or show.landed then return end
    show.landed = true
    read_track()
    if SONG_READY then
      effects_on(show)
    else
      if show.owner and C.alive(show.owner) then
        C.say(show.owner, "click me after importing a song", 2.5)
      end
      C.log("Giant Speakers: no song yet. Run python CUCE/import_audio.py <file>, then click a speaker.")
    end
  end
  show.left = spawn_speaker(show, -1, x1, land_y, start_y)
  show.right = spawn_speaker(show, 1, x2, land_y, start_y)
  active = show
  C.say(pet, "GIANT SPEAKERS!", 1.5)
  C.after(FALL, function()
    if show.alive and not show.landed then show.land() end
  end)
  return true
end

C.register{
  id = "giant_speakers",
  name = "Giant Speakers",
  about = "A Boombox alternative. Two giant speakers fall from the sky and land on the left and right. Click a speaker to toggle the music, lights and dancing on or off. Use the menu again to remove them. Import any song with CUCE/import_audio.py.",
  give = activate,
}

-- Script word: speakers <pet>
C.command("speakers", function(w)
  local pet = C.find(w[2])
  if pet then activate(pet) end
  return true
end)

C.on("stop", function()
  if active then end_show(active) end
end)

C.on("giant_speakers", function(pet)
  C.log("Giant Speakers started by", pet and pet.name or "?")
end)
