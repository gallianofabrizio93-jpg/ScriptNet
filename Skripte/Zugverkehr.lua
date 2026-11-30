-- ZUGVERKEHR
-- Zeigt alle Zuege, ihr naechstes Ziel und alle Signale auf dem grossen Bildschirm,
-- meldet haengende Zuege und schickt Zuege erst los, wenn genug Ware da ist.
--
-- Braucht:
--   * je Bahnhof, den du steuern willst, einen Netzwerk-Adapter am Bahnhof
--     (ein Zug ist sichtbar, sobald einer seiner Fahrplan-Halte so einen Adapter hat)
--   * Signale: Adapter an die Signale, die du sehen willst (freiwillig)
--   * Grosser Bildschirm (freiwillig, sonst nur Terminal)

-- ======================= EINSTELLUNGEN =======================
local takt = 3              -- Sekunden zwischen zwei Pruefungen
local haengt_nach = 600     -- Sekunden ohne Halt-Wechsel, bis ein Zug als "haengt" gilt

-- Fahrplaene setzen (freiwillig). Leer lassen = Fahrplaene aus dem Spiel bleiben.
-- Die Namen muessen genau so heissen wie Zug und Bahnhoefe im Spiel.
local fahrplaene = {
  -- { zug = "Erzzug 1", halte = { "Mine Nord", "Schmelze" } },
}

-- Abfahrt nach Bedarf (freiwillig): Der Zug wartet (Autopilot aus), bis am Adapter
-- genug Ware liegt, und faehrt dann los. Unter "stopp_unter" bleibt er nach der
-- naechsten Runde wieder stehen.
local abfahrten = {
  -- { zug = "Erzzug 1", adapter = 1, ware = "Eisenerz", los_ab = 1500, stopp_unter = 200 },
}
-- ==============================================================

local bild = net.find("Grosser Bildschirm")[1]

local function versuch(f, ...)
  local ok, a, b = pcall(f, ...)
  if ok then return a, b end
  return nil
end

-- Signale einmal suchen: alles im Netzwerk, das :aspect() kann
local signale = {}
for _, o in ipairs(net.find()) do
  local a = versuch(function() return o:aspect() end)
  if a then signale[#signale + 1] = o end
end
print("Signale im Netzwerk: " .. #signale)

-- Fahrplaene setzen
for _, f in ipairs(fahrplaene) do
  local z = net.nick(f.zug)
  if z then
    local ok, fehler = pcall(function() z:setStops(f.halte) end)
    print(ok and ("Fahrplan gesetzt: " .. f.zug) or ("Fahrplan " .. f.zug .. ": " .. tostring(fehler)))
  else
    print("Zug nicht gefunden: " .. f.zug)
  end
end

local merk = {}     -- je Zug: letzter Halt, seit wann, schon gemeldet

local function zustand(z, jetzt)
  local name = z:name()
  local halte = versuch(function() return z:stops() end) or {}
  local nr = versuch(function() return z:currentStop() end) or 0
  local auto = versuch(function() return z:selfDriving() end)
  local m = merk[name]
  if not m then m = { nr = nr, seit = jetzt } merk[name] = m end
  if m.nr ~= nr then
    if #halte > 0 and halte[nr] then print(name .. " -> " .. halte[nr]) end
    m.nr, m.seit, m.gemeldet = nr, jetzt, false
  end
  local haengt = auto and #halte > 1 and (jetzt - m.seit) > haengt_nach
  if haengt and not m.gemeldet then
    m.gemeldet = true
    print("ACHTUNG: " .. name .. " haengt seit " .. math.floor(jetzt - m.seit) .. " s")
    net.send("haengt " .. name, "zug")
  end
  return { name = name, ziel = halte[nr] or "-", auto = auto, halte = #halte,
           haengt = haengt, seit = jetzt - m.seit }
end

local function bedarf()
  for _, a in ipairs(abfahrten) do
    local z = net.nick(a.zug)
    local lager = versuch(net.adapter, a.adapter)
    local n = lager and versuch(function() return lager:count(a.ware) end)
    if z and n then
      local faehrt = versuch(function() return z:selfDriving() end)
      if not faehrt and n >= a.los_ab then
        z:setSelfDriving(true)
        print(a.zug .. " faehrt los (" .. n .. " " .. a.ware .. ")")
        net.send("abfahrt " .. a.zug, "zug")
      elseif faehrt and n < a.stopp_unter then
        z:setSelfDriving(false)
        print(a.zug .. " wartet (" .. n .. " " .. a.ware .. ")")
      end
      a.stand = n
    else
      a.stand = nil
    end
  end
end

local function zeichne(liste)
  if not bild then return end
  local breite, hoehe = bild:size()
  bild:clear()
  bild:print(1, 1, "ZUGVERKEHR", "cyan")
  bild:print(breite, 1, #liste .. " Zuege", "grau", "right")
  local zeile = 3
  bild:print(1, zeile, "Zug", "grau")
  bild:print(math.floor(breite * 0.40), zeile, "naechster Halt", "grau")
  bild:print(breite, zeile, "Zustand", "grau", "right")
  zeile = zeile + 1
  for _, z in ipairs(liste) do
    if zeile > hoehe - 3 then break end
    local text, farbe = "faehrt", "gruen"
    if z.haengt then text, farbe = "HAENGT " .. math.floor(z.seit / 60) .. " min", "rot"
    elseif z.halte == 0 then text, farbe = "kein Fahrplan", "grau"
    elseif not z.auto then text, farbe = "wartet", "gelb" end
    bild:print(1, zeile, z.name, "weiss")
    bild:print(math.floor(breite * 0.40), zeile, z.ziel, "weiss")
    bild:print(breite, zeile, text, farbe, "right")
    zeile = zeile + 1
  end
  -- Signale als Reihe farbiger Felder
  if #signale > 0 then
    bild:print(1, hoehe - 1, "Signale:", "grau")
    local x = 10
    for _, s in ipairs(signale) do
      if x > breite then break end
      local a, frei = versuch(function() return s:aspect() end)
      bild:fillRect(x, hoehe - 1, 1, 1, frei and "gruen" or (a == "Stop" and "rot" or "gelb"))
      x = x + 2
    end
  end
  for _, a in ipairs(abfahrten) do
    if a.stand then
      bild:print(1, hoehe, a.zug .. ": " .. a.stand .. " " .. a.ware, "grau")
      break
    end
  end
end

while true do
  local jetzt = computer.time()
  bedarf()
  local liste = {}
  for _, z in ipairs(net.trains()) do
    local ok, e = pcall(zustand, z, jetzt)
    if ok then liste[#liste + 1] = e end
  end
  table.sort(liste, function(a, b) return a.name < b.name end)
  zeichne(liste)
  sleep(takt)
end
