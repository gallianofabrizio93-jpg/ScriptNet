-- Abfahrts-Bahnhof: Liefert ein Zug Items aus dem Zentrallager aus?
-- Schickt den Zug nur los, wenn im Lager genug von dem Item vorhanden ist.

local ZUG     = "Lieferzug 1"     -- Zugname im Spiel
local LAGER   = "Zentrallager"    -- Bahnhofsname des Lagers
local ZIEL    = "Werk Nord"       -- Bahnhofsname des Ziels
local ITEM    = "IronPlate"       -- oder "Eisenplatte"
local MINDEST = 2000

local zug = net.nick(ZUG)
assert(zug, "Zug nicht gefunden: " .. ZUG)
local container = net.find("Storage", 300)

while true do
  local vorrat = 0
  for _, c in ipairs(container) do vorrat = vorrat + c:count(ITEM) end

  if vorrat >= MINDEST then
    zug:setStops({ LAGER, ZIEL })
    zug:setSelfDriving(true)
  else
    zug:setSelfDriving(false)
    print(string.format("%s: nur %d im Lager – Zug wartet", ITEM, vorrat))
  end

  sleep(20)
end
