-- Everybody gets a gun, keeps it in their hand and now and then uses it. Real wounds, real blood, and who dies stays down until revived.
cw.mod{ name = "Guns for everyone", about = "Pets hold a gun and shoot at each other. Right-click somebody to start.", author = "Clockwise", version = "1.0" }

local kind   = cw.option{ id = "kind", name = "Weapon", choices = { "surprise", "pistol", "shotgun", "machine gun", "knife" }, default = "surprise" }
local damage = cw.option{ id = "damage", name = "Damage", default = 25, min = 5, max = 100, step = 5, about = "Of 100. Once it is used up they are dead" }
local auto   = cw.option{ id = "auto", name = "They fight by themselves", default = true }
local doctor = cw.option{ id = "doctor", name = "Get up again after", default = 15, min = 0, max = 60, step = 5, about = "Seconds. 0: they stay dead until you revive them" }
local on = false
local LINES = { "say hello to my little friend", "draw!", "pew pew", "nothing personal" }

local function arm(p)
  local k = kind(); if k == "surprise" then k = ({ "pistol", "pistol", "shotgun", "machine gun", "knife" })[math.random(5)] end
  return p:hold(k)
end
local function attack(p)
  if p.busy or p.dead or not p.on_ground then return end
  local gun = p:holding() or arm(p); if not gun then return end
  for _, o in ipairs(cw.near(p.x, p.y, 1200, p)) do
    if not o.dead and not o.held then
      p:shoot_at(o, { shots = gun.weapon == "machine gun" and 10 or gun.weapon == "pistol" and 3 or 1, damage = gun.weapon == "machine gun" and damage() / 4 or damage(),
        say = math.random(4) == 1 and LINES[math.random(#LINES)] or nil })
      return
    end
  end
end

local line
line = cw.menu("Guns for everyone", function()
  on = not on; line:check(on)
  for _, p in ipairs(cw.pets()) do if on then arm(p) elseif p:holding() then p:holding():drop() end end
end)
cw.menu("Shoot somebody", function(p) if p then attack(p) end end)
cw.every(1.2, function() if on and auto() then for _, p in ipairs(cw.pets()) do if math.random(3) == 1 then attack(p) end end end end)
cw.on("spawn", function(p) if on then arm(p) end end)
cw.on("revive", function(p) if on then arm(p) end end)
cw.on("die", function(p, by) -- by: whoever did it, if this mod knows
  if by then cw.after(1, function() by:say("sorry " .. p.name) end) end
  if doctor() > 0 then cw.after(doctor(), function() if p.dead then p:revive() end end) end
end)
cw.tool{ name = "shoot_somebody", about = "you pull a gun and shoot at whoever is closest", run = function(p) attack(p) end }
