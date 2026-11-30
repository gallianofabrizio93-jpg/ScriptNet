-- Kraftwerk-Waechter: schaltet ein Reserve-Kraftwerk bei hoher Last zu
-- und setzt eine ausgeloeste Sicherung automatisch zurueck.
--
-- Vorbereitung im Spiel:
--   * Stromschalter zwischen Hauptnetz und Reserve-Kraftwerk, im Schalter-Menue "Reserve" nennen
--   * Den Computer selbst ans Hauptnetz haengen (er misst dann dieses Netz)

local schalter = net.nick("Reserve")
assert(schalter, "Stromschalter 'Reserve' nicht gefunden")
local netz = computer.self()

while true do
  local p = netz:power()
  local last = p.consumed / math.max(p.capacity, 1)

  if last > 0.90 and not schalter:isOn() then
    schalter:setOn(true)
    print(string.format("Reserve AN  (Last %.0f%%)", last * 100))
  elseif last < 0.60 and schalter:isOn() then
    schalter:setOn(false)
    print(string.format("Reserve AUS (Last %.0f%%)", last * 100))
  end

  if netz:fuseBlown() then
    print("Sicherung ausgeloest – setze zurueck")
    netz:resetFuse()
  end

  sleep(5)
end
