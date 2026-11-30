-- Zentrallager: zeigt alle Items unter dem Zielbestand an.
-- Computer ins Lager stellen; RADIUS so waehlen, dass alle Container drin sind.

local ZIEL   = 10000   -- Mindestbestand pro Item
local RADIUS = 300     -- Meter um den Computer

local container = net.find("Storage", RADIUS)
print(#container .. " Container gefunden")

while true do
  local bestand = net.sum(container, true)   -- true = deutsche Anzeigenamen

  local fehlt = {}
  for item, anzahl in pairs(bestand) do
    if anzahl < ZIEL then
      fehlt[#fehlt + 1] = string.format("%-28s %6d / %d", item, anzahl, ZIEL)
    end
  end
  table.sort(fehlt)

  computer.clearLog()
  print(string.format("== Zentrallager: %d Items unter Ziel ==", #fehlt))
  for _, zeile in ipairs(fehlt) do print(zeile) end

  sleep(30)
end
