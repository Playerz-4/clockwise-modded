-- Answers without any AI: shows how to catch what the user writes ("Talk to ...") and what pets say.
cw.mod{ name = "Tiny chatbot", about = "Talk to pets without an AI key: they know a few words, the time, and remember your name.", author = "Clockwise", version = "1" }

cw.on("talk", function(pet, text)
  local t = text:lower()
  local name = text:match("[Mm]y name is (%w+)")
  if name then
    cw.store.name = name                       -- still there tomorrow
    return "hi " .. name .. "!"
  end
  if t:find("who am i") then return cw.store.name and "you are " .. cw.store.name or "no idea. tell me: my name is ..." end
  if t:find("what time") then local c = cw.clock() return ("it's %d:%02d"):format(c.hour, c.minute) end
  if t:find("jump") then pet:jump() return "wheee" end
  if t:find("come here") then pet:follow() return "coming!" end
  -- anything else: return nothing, and the Pet AI answers (if it is set up)
end)

-- everyone shouts while they are being thrown around
cw.on("say", function(pet, text)
  if pet.state == "ragdoll" then return text:upper() end
end)
