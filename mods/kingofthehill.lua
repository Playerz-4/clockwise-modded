-- A game that runs by itself: whoever stands on the highest window is king and gets the crown.
cw.mod{ name = "King of the hill", about = "Whoever stands on the highest window gets the crown and the points.", author = "Clockwise", version = "1" }
cw.option{ id = "loud", name = "Say who is king", default = true }

cw.store.points = cw.store.points or {}
local king

cw.every(2, function()
  local best
  for _, p in ipairs(cw.pets()) do
    if p.on_window and not p.dead and (not best or p.y < best.y) then best = p end
  end
  if best == king then
    if king then cw.store.points[king.name] = (cw.store.points[king.name] or 0) + 1 end
    return
  end
  if king and king.out then king:take_off("Crown") end
  king = best
  if king then
    king:wear("Crown")
    if cw.opt.loud then king:say("i am the king now") end
  end
end)

cw.menu("Who is winning?", function(pet)
  local name, most
  for n, v in pairs(cw.store.points) do if not most or v > most then name, most = n, v end end
  pet:say(name and (name .. " with " .. most .. " points") or "nobody yet. put us on a window!")
end)
cw.on("stop", function() if king and king.out then king:take_off("Crown") end end)
