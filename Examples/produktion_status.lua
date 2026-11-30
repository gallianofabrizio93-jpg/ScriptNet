-- ScriptNet Beispiel: Produktionsstatus auf dem grossen Bildschirm
-- (aehnlich der Alumina-Uebersicht). Bildschirm und Adapter muessen im Netzwerk sein.

local screen = net.find("Bildschirm")[1]
if not screen then error("Kein grosser Bildschirm im Netzwerk") end

local function pct(v) return string.format("%3d%%", math.floor(v * 100 + 0.5)) end

while true do
  screen:clear()
  screen:print(2, 1, "PRODUKTION STATUS", "weiss")

  -- Linke Spalte: Lager / Bahnhoefe
  screen:print(2, 3, "LAGER", "gruen")
  screen:print(2, 4, "----------------------", "gruen")
  screen:print(2, 5, "ITEM", "gelb")
  screen:print(20, 5, "FUELL", "gelb", "right")
  screen:print(28, 5, "MENGE", "gelb", "right")

  -- Rechte Spalte: Maschinen
  screen:print(34, 3, "MASCHINEN", "gruen")
  screen:print(34, 4, "--------------------------------", "gruen")
  screen:print(34, 5, "PRODUKT", "gelb")
  screen:print(54, 5, "PROD", "gelb", "right")
  screen:print(62, 5, "IST/MIN", "gelb", "right")
  screen:print(72, 5, "GESAMT", "gelb", "right")

  local rowL, rowR = 6, 6
  for _, a in ipairs(net.adapters()) do
    if a.ziel then
      local i = a.ziel:info()
      if i.kind == "machine" or i.kind == "extractor" then
        local farbe = i.producing and "gruen" or (i.paused and "gelb" or "rot")
        screen:print(34, rowR, i.product ~= "" and i.product or i.name, "weiss")
        screen:print(54, rowR, string.format("%.0f%%", i.productivity), farbe, "right")
        screen:print(62, rowR, string.format("%.1f", i.rate), "weiss", "right")
        screen:print(72, rowR, string.format("%d", math.floor(i.produced)), "blau", "right")
        rowR = rowR + 1
      else
        local name = (i.items[1] and i.items[1].name) or i.name
        screen:print(2, rowL, name, "weiss")
        screen:print(20, rowL, pct(i.fill), i.fill < 0.15 and "rot" or "gruen", "right")
        screen:print(28, rowL, string.format("%d", math.floor(i.stock)), "weiss", "right")
        rowL = rowL + 1
      end
    end
  end
  sleep(1)
end
