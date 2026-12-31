-- C.U.C.E 1.0: Circuit's Usage of Clockwork Engineering.
-- A base mod for Clockwise: three built-in devices, an addon API and a small script language.
local C = require "cuce"

C.mod{
  name = "Circuit's Usage of Clockwork Engineering (C.U.C.E) 1.0",
  about = "A base mod for Clockwise: Yamato Cannon, Clockwork Sentry, Clockwork Grapnel, an addon API and a script language.",
  author = "GooberSoyona",
  version = "1.0",
}

require "yamato"
require "turret"
require "grapple"

C.addon("sparkcoil", function() require "sparkcoil" end)
C.addon("giant_speakers", function() require "giantspeakers" end)

C.on("click", function(pet) C.click(pet) end)
C.on("rub", function(pet) C.rub(pet) end)
C.on("message", function(topic, text) C.message(topic, text) end)

C.menu("C.U.C.E: status", function(pet)
  local names = {}
  for _, id in ipairs(C.order) do
    local d = C.devices[id]
    names[#names + 1] = (d and d.name) or id
  end
  if pet and pet.out and not pet.dead then
    pet:say("C.U.C.E 1.0: " .. #names .. " devices ready", 2)
  end
  C.log("C.U.C.E devices: " .. table.concat(names, ", "))
  C.log("Scripts: C.script(\"give yamato Trey; repeat 3; fire Trey; wait 1; end\")")
  C.log("Try the script word: help")
end, { group = "C.U.C.E" })

C.on("leave", function(pet)
  C.holds[pet.name] = nil
end)

C.on("stop", function()
  C.emit("stop")
  C.clear_things()
  C.holds = {}
end)
