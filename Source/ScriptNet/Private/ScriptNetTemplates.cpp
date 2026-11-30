#include "ScriptNetTemplates.h"

// Fertige Lua-Vorlagen fuer das Computer-Fenster ("Vorlage laden").
// Jede Vorlage erklaert oben, was sie tut und was im Netzwerk sein muss.

namespace
{
	// Gemeinsame Hilfsfunktionen (werden jeder Vorlage vorangestellt, die sie braucht)
	const TCHAR* HelperPult = TEXT(R"LUA(
-- Sucht das erste Pult im Netzwerk und liefert seine Bauteile
local function findePult()
  for _, b in ipairs(net.find("Pult")) do
    local ok, m = pcall(function() return b:modules() end)
    if ok and type(m) == "table" and (m[1] == nil or type(m[1]) ~= "string") then
      return b, m
    end
  end
  error("Kein Pult-Segment im Netzwerk")
end

-- Erstes Bauteil eines Typs ("button", "switch", "knob", "screen", "lamp",
-- "display", "gauge", "label", "monitor", "flush")
local function bauteil(liste, typ, nr)
  nr = nr or 1
  for _, m in ipairs(liste) do
    if m:type() == typ then
      nr = nr - 1
      if nr == 0 then return m end
    end
  end
end

-- Erster Bildschirm am Pult (Monitor, Einbau- oder Mini-Bildschirm)
local function pultBildschirm(liste)
  return bauteil(liste, "monitor") or bauteil(liste, "flush") or bauteil(liste, "screen")
end
)LUA");

	FString Join(const TCHAR* Head, const TCHAR* Helper, const TCHAR* Body)
	{
		return FString(Head) + (Helper ? FString(Helper) : FString()) + FString(Body);
	}
}

const TArray<FScriptNetTemplate>& ScriptNetTemplates::Get()
{
	static TArray<FScriptNetTemplate> List;
	if (List.Num() > 0) return List;

	// 1 ------------------------------------------------------------------
	List.Add({ TEXT("Produktionsuebersicht (grosser Bildschirm)"), Join(TEXT(R"LUA(-- VORLAGE: Produktionsuebersicht
-- Zeigt alle Maschinen, Kraftwerke und Lager mit Status auf dem grossen Bildschirm.
-- Braucht: grosser Bildschirm + Netzwerk-Adapter an den Gebaeuden.
)LUA"), nullptr, TEXT(R"LUA(
local screen = net.find("Grosser Bildschirm")[1]
if not screen then error("Kein grosser Bildschirm im Netzwerk") end

while true do
  local breite, hoehe = screen:size()
  local maschinen, kraftwerke, lager = {}, {}, {}
  for _, a in ipairs(net.adapters()) do
    if a.ziel then
      local i = a.ziel:info()
      i.nummer = a.nummer
      if i.kind == "machine" or i.kind == "extractor" then maschinen[#maschinen + 1] = i
      elseif i.kind == "generator" then kraftwerke[#kraftwerke + 1] = i
      elseif i.kind == "storage" or i.kind == "tank" then lager[#lager + 1] = i end
    end
  end
  local laufen = 0
  for _, i in ipairs(maschinen) do if i.producing then laufen = laufen + 1 end end

  screen:hold()            -- unsichtbar zeichnen ...
  screen:clear()
  screen:fillRect(1, 1, breite, 1, "#06203F")
  screen:print(2, 1, "PRODUKTION", "weiss")
  screen:print(breite - 1, 1, laufen .. "/" .. #maschinen .. " LAUFEN   " .. #kraftwerke .. " KRAFTWERKE   " .. #lager .. " LAGER",
    laufen == #maschinen and "gruen" or "gelb", "right")
  screen:print(2, 3, "NR", "gelb")
  screen:print(7, 3, "MASCHINE", "gelb")
  screen:print(30, 3, "STATUS", "gelb")
  screen:print(50, 3, "IST/MIN", "gelb", "right")
  screen:print(60, 3, "SOLL", "gelb", "right")
  screen:print(72, 3, "GESAMT", "gelb", "right")
  local zeile = 4
  local function reihe(i, name, farbe, ist, soll, gesamt)
    if zeile > hoehe then return end
    screen:print(2, zeile, "A" .. i.nummer, "grau")
    screen:print(7, zeile, string.sub(name, 1, 22), "weiss")
    screen:print(30, zeile, i.status, farbe)
    if ist then screen:print(50, zeile, ist, "weiss", "right") end
    if soll then screen:print(60, zeile, soll, "grau", "right") end
    if gesamt then screen:print(72, zeile, gesamt, "blau", "right") end
    zeile = zeile + 1
  end
  for _, i in ipairs(maschinen) do
    reihe(i, i.product ~= "" and i.product or i.name, i.producing and "gruen" or (i.paused and "gelb" or "rot"),
      string.format("%.1f", i.rate), string.format("%.1f", i.target), string.format("%d", math.floor(i.produced)))
  end
  for _, i in ipairs(kraftwerke) do
    reihe(i, i.name, i.producing and "gruen" or "rot", string.format("%.0f MW", i.mw or 0))
  end
  for _, i in ipairs(lager) do
    reihe(i, i.name, "cyan")
  end
  if zeile > hoehe then screen:print(breite - 1, hoehe, "... weitere passen nicht: Schrift kleiner oder mehr Bildschirme", "grau", "right") end
  screen:flush()           -- ... und alles auf einmal zeigen
  sleep(2)
end
)LUA")) });

	// 2 ------------------------------------------------------------------
	List.Add({ TEXT("Lager-Warnung (Lampe)"), Join(TEXT(R"LUA(-- VORLAGE: Lager-Warnung
-- Die erste Warnlampe am Pult zeigt den Zustand aller Lager:
--   gruen = alles ok, gelb = ein Lager unter 25 % oder ueber 90 %,
--   rot = ein Lager unter 10 % oder voll.
-- Braucht: Pult mit Warnlampe + Adapter an Lagern.
)LUA"), HelperPult, TEXT(R"LUA(
local pult, teile = findePult()
local lampe = bauteil(teile, "lamp") or error("Keine Warnlampe am Pult")

while true do
  local stufe = 0
  for _, a in ipairs(net.adapters()) do
    if a.ziel then
      local i = a.ziel:info()
      if i.kind == "storage" or i.kind == "tank" then
        if i.fill < 0.10 or i.fill >= 0.99 then stufe = math.max(stufe, 2)
        elseif i.fill < 0.25 or i.fill > 0.90 then stufe = math.max(stufe, 1) end
      end
    end
  end
  lampe:setColor(stufe == 2 and "rot" or (stufe == 1 and "gelb" or "gruen"))
  sleep(2)
end
)LUA")) });

	// 3 ------------------------------------------------------------------
	List.Add({ TEXT("Fehlende Rohstoffe (Pult-Bildschirm)"), Join(TEXT(R"LUA(-- VORLAGE: Fehlende Rohstoffe
-- Listet alle Maschinen, denen ein Rohstoff fehlt, auf einem Pult-Bildschirm.
-- Braucht: Pult mit Monitor, Einbau- oder Mini-Bildschirm + Adapter an Maschinen.
)LUA"), HelperPult, TEXT(R"LUA(
local pult, teile = findePult()
local bild = pultBildschirm(teile) or error("Kein Bildschirm am Pult")

while true do
  local breite, hoehe = bild:size()
  bild:clear()
  bild:fillRect(1, 1, breite, 1, "#3A0A0A")
  bild:print(2, 1, "FEHLENDE ROHSTOFFE", "weiss")
  local zeile, anzahl = 2, 0
  for _, a in ipairs(net.adapters()) do
    if a.ziel then
      local i = a.ziel:info()
      if i.missing and #i.missing > 0 then
        anzahl = anzahl + 1
        if zeile <= hoehe then
          bild:print(1, zeile, "A" .. a.nummer, "grau")
          bild:print(5, zeile, i.missing[1], "rot")
          zeile = zeile + 1
        end
      end
    end
  end
  if anzahl == 0 then bild:print(2, 3, "Alles versorgt", "gruen") end
  sleep(2)
end
)LUA")) });

	// 4 ------------------------------------------------------------------
	List.Add({ TEXT("Maschinengruppe schalten (Kippschalter)"), Join(TEXT(R"LUA(-- VORLAGE: Maschinengruppe schalten
-- Der erste Kippschalter am Pult schaltet alle Maschinen, deren Name
-- das Suchwort enthaelt, an oder aus (Standby).
-- Braucht: Pult mit Kippschalter + Adapter an den Maschinen.
)LUA"), HelperPult, TEXT(R"LUA(
local SUCHWORT = "Konstruktor"   -- anpassen, z.B. "Schmelzofen" oder ein eigener Nick

local pult, teile = findePult()
local schalter = bauteil(teile, "switch") or error("Kein Kippschalter am Pult")
local maschinen = net.find(SUCHWORT)
print(#maschinen .. " Maschinen gefunden fuer '" .. SUCHWORT .. "'")

local letzter = nil
while true do
  local an = schalter:isOn()
  if an ~= letzter then
    for _, m in ipairs(maschinen) do
      pcall(function() m:setStandby(not an) end)
    end
    print(an and "Gruppe AN" or "Gruppe AUS")
    letzter = an
  end
  sleep(0.2)
end
)LUA")) });

	// 5 ------------------------------------------------------------------
	List.Add({ TEXT("Not-Aus (Knopf)"), Join(TEXT(R"LUA(-- VORLAGE: Not-Aus
-- Der erste Knopf am Pult stoppt alle Maschinen im Netzwerk.
-- Ein zweiter Druck startet sie wieder. Eine Warnlampe (falls vorhanden)
-- leuchtet rot, solange der Not-Aus aktiv ist.
-- Braucht: Pult mit Knopf + Adapter an den Maschinen.
)LUA"), HelperPult, TEXT(R"LUA(
local pult, teile = findePult()
local knopf = bauteil(teile, "button") or error("Kein Knopf am Pult")
local lampe = bauteil(teile, "lamp")
local notaus = false

local function alleMaschinen(standby)
  for _, a in ipairs(net.adapters()) do
    if a.ziel then pcall(function() a.ziel:setStandby(standby) end) end
  end
end

while true do
  if knopf:pressed() > 0 then
    notaus = not notaus
    alleMaschinen(notaus)
    print(notaus and "NOT-AUS aktiv" or "Not-Aus aufgehoben")
  end
  if lampe then lampe:setColor(notaus and "rot" or "gruen") end
  sleep(0.1)
end
)LUA")) });

	// 6 ------------------------------------------------------------------
	List.Add({ TEXT("Produktionszaehler (Zahlenanzeige)"), Join(TEXT(R"LUA(-- VORLAGE: Produktionszaehler
-- Die Zahlenanzeige zeigt, wie viel eine Maschine insgesamt produziert hat.
-- Der erste Knopf am Pult setzt den Zaehler zurueck.
-- Braucht: Pult mit Zahlenanzeige (+ Knopf) + Adapter an der Maschine.
)LUA"), HelperPult, TEXT(R"LUA(
local ADAPTER = 1   -- Nummer des Adapters (A1, A2, ...)

local pult, teile = findePult()
local anzeige = bauteil(teile, "display") or error("Keine Zahlenanzeige am Pult")
local knopf = bauteil(teile, "button")
local maschine = net.adapter(ADAPTER) or error("Adapter A" .. ADAPTER .. " nicht gefunden")

while true do
  if knopf and knopf:pressed() > 0 then maschine:resetProduced() end
  local i = maschine:info()
  anzeige:setText(string.format("%d\n%s", math.floor(i.produced), i.product))
  anzeige:setColor(i.producing and "gruen" or "gelb")
  sleep(0.5)
end
)LUA")) });

	// 7 ------------------------------------------------------------------
	List.Add({ TEXT("Auslastung (Zeigerinstrument)"), Join(TEXT(R"LUA(-- VORLAGE: Auslastungsanzeige
-- Das Zeigerinstrument zeigt die durchschnittliche Produktivitaet aller
-- Maschinen, deren Name das Suchwort enthaelt (leer = alle).
-- Braucht: Pult mit Zeigerinstrument + Adapter an den Maschinen.
)LUA"), HelperPult, TEXT(R"LUA(
local SUCHWORT = ""   -- z.B. "Konstruktor"

local pult, teile = findePult()
local zeiger = bauteil(teile, "gauge") or error("Kein Zeigerinstrument am Pult")

while true do
  local summe, anzahl = 0, 0
  for _, a in ipairs(net.adapters()) do
    if a.ziel then
      local i = a.ziel:info()
      if (i.kind == "machine" or i.kind == "extractor") and (SUCHWORT == "" or string.find(i.name, SUCHWORT, 1, true)) then
        summe = summe + i.productivity
        anzahl = anzahl + 1
      end
    end
  end
  local schnitt = anzahl > 0 and summe / anzahl or 0
  zeiger:setValue(schnitt / 100)
  zeiger:setText(string.format("%.0f%%", schnitt))
  sleep(1)
end
)LUA")) });

	// 8 ------------------------------------------------------------------
	List.Add({ TEXT("Tank-Fuellstand (Pult-Bildschirm)"), Join(TEXT(R"LUA(-- VORLAGE: Tank-Fuellstand
-- Zeigt alle Tanks mit Fuellstand als Balken und Zu-/Abfluss pro Minute.
-- Braucht: Pult mit Monitor, Einbau- oder Mini-Bildschirm + Adapter an Tanks.
)LUA"), HelperPult, TEXT(R"LUA(
local pult, teile = findePult()
local bild = pultBildschirm(teile) or error("Kein Bildschirm am Pult")

while true do
  local breite, hoehe = bild:size()
  bild:clear()
  bild:fillRect(1, 1, breite, 1, "#06203F")
  bild:print(2, 1, "TANKS", "weiss")
  local zeile = 2
  for _, a in ipairs(net.adapters()) do
    if a.ziel and zeile + 1 <= hoehe then
      local i = a.ziel:info()
      if i.kind == "tank" then
        local farbe = i.fill < 0.15 and "rot" or (i.fill < 0.5 and "gelb" or "gruen")
        bild:print(1, zeile, (i.product ~= "" and i.product or i.name), "weiss")
        bild:print(breite, zeile, string.format("%+.0f/min", i.net), i.net >= 0 and "gruen" or "rot", "right")
        local voll = math.floor((breite - 6) * i.fill + 0.5)
        bild:fillRect(1, zeile + 1, breite - 6, 1, "#202020")
        if voll > 0 then bild:fillRect(1, zeile + 1, voll, 1, farbe) end
        bild:print(breite, zeile + 1, string.format("%3d%%", math.floor(i.fill * 100)), farbe, "right")
        zeile = zeile + 2
      end
    end
  end
  if zeile == 2 then bild:print(2, 3, "Keine Tanks gefunden", "grau") end
  sleep(1)
end
)LUA")) });

	// 9 ------------------------------------------------------------------
	List.Add({ TEXT("Lagerbestand (Bildschirm)"), Join(TEXT(R"LUA(-- VORLAGE: Lagerbestand
-- Zeigt alle Lager mit Inhalt, Menge und Fuellstand.
-- Nimmt den grossen Bildschirm, sonst einen Bildschirm am Pult.
-- Braucht: Bildschirm + Adapter an Lagern.
)LUA"), HelperPult, TEXT(R"LUA(
local bild = net.find("Grosser Bildschirm")[1]
if not bild then
  local pult, teile = findePult()
  bild = pultBildschirm(teile) or error("Kein Bildschirm gefunden")
end

while true do
  local breite, hoehe = bild:size()
  bild:clear()
  bild:fillRect(1, 1, breite, 1, "#06203F")
  bild:print(2, 1, "LAGERBESTAND", "weiss")
  local zeile = 2
  for _, a in ipairs(net.adapters()) do
    if a.ziel and zeile <= hoehe then
      local i = a.ziel:info()
      if i.kind == "storage" then
        local inhalt = (i.items[1] and i.items[1].name) or "leer"
        local farbe = i.fill < 0.15 and "rot" or (i.fill > 0.9 and "gelb" or "gruen")
        bild:print(1, zeile, inhalt, "weiss")
        bild:print(breite - 6, zeile, string.format("%d", math.floor(i.stock)), "weiss", "right")
        bild:print(breite, zeile, string.format("%3d%%", math.floor(i.fill * 100)), farbe, "right")
        zeile = zeile + 1
      end
    end
  end
  sleep(2)
end
)LUA")) });


	List.Add({ TEXT("Logistik (Splitter nach Bedarf)"), Join(TEXT(R"LUA(-- VORLAGE: Logistik
-- Steuert ScriptNet Splitter nach Bedarf: Sinkt bei einem Ziel der Bestand einer Ware
-- unter "wenn_unter", wird sie dorthin geleitet, bis "bis" erreicht ist. Alles andere
-- laeuft ueber den Ausgang "sonst" weiter (z.B. ins Lager).
-- Braucht: ScriptNet Splitter am Netzwerk, je Ziel einen Adapter am Lager/Container
-- der Produktion. Grosser Bildschirm ist freiwillig (zeigt die Uebersicht).
)LUA"), TEXT(""), TEXT(R"LUA(
-- ======================= EINSTELLUNGEN =======================
-- 1) Ziele: Name = Nummer des Adapters am Lager/Container dieser Produktion
--    (die Nummer steht auf dem Adapter: A3 -> 3)
local ziele = {
  ["Produktion A"] = 1,
  ["Produktion B"] = 2,
}

-- 2) Splitter: Wohin fuehrt welcher Ausgang? (von der Eingangsseite aus gesehen)
--    nr = Nummer aus der Liste, die beim Start im Terminal steht, oder ein Name
--    "sonst" = dieser Ausgang bekommt alles, was gerade keine Regel braucht
local splitter = {
  { nr = 1, links = "Produktion A", rechts = "Produktion B", mitte = "sonst" },
}

-- 3) Regeln: Was geht wohin, ab wann und bis wann?
local regeln = {
  { ware = "Eisenplatte", nach = "Produktion A", wenn_unter = 200, bis = 400 },
  { ware = "Schraube",    nach = "Produktion B", wenn_unter = 500, bis = 1000 },
}

local takt = 2          -- Sekunden zwischen zwei Pruefungen
-- ==============================================================

local alleSplitter = net.find("ScriptNet Splitter")
print("Splitter im Netzwerk: " .. #alleSplitter)
for i, w in ipairs(alleSplitter) do
  local x, y = w:pos()
  local name = w:nick()
  if not name or name == "" then name = "ohne Namen" end
  print(string.format("  %d: %s  (bei %d / %d m)", i, name, math.floor(x or 0), math.floor(y or 0)))
end

local function holeSplitter(kennung)
  if type(kennung) == "number" then return alleSplitter[kennung] end
  return net.nick(kennung)
end

local function bestand(regel)
  local nr = ziele[regel.nach]
  if not nr then return nil, "Ziel fehlt in der Liste" end
  local ok, obj = pcall(net.adapter, nr)
  if not ok or not obj then return nil, "Adapter A" .. tostring(nr) .. " fehlt" end
  local ok2, n = pcall(function() return obj:count(regel.ware) end)
  if not ok2 then return nil, "kein Lager" end
  return n
end

local function gleich(a, b)
  if #a ~= #b then return false end
  for i = 1, #a do if a[i] ~= b[i] then return false end end
  return true
end

local bild = net.find("Grosser Bildschirm")[1]
local letzte = {}      -- zuletzt gesetzte Einstellung je Splitter und Ausgang

while true do
  -- 1) Bedarf pruefen (mit Abstand zwischen "an" und "aus", damit es nicht flattert)
  for _, r in ipairs(regeln) do
    local n, fehler = bestand(r)
    r.stand, r.fehler = n, fehler
    if n then
      if not r.aktiv and n < r.wenn_unter then
        r.aktiv = true
        print(r.ware .. " wird knapp bei " .. r.nach .. " (" .. n .. ") -> wird geliefert")
        net.send("knapp " .. r.ware .. " " .. r.nach, "logistik")
      elseif r.aktiv and n >= r.bis then
        r.aktiv = false
        print(r.ware .. " bei " .. r.nach .. " aufgefuellt (" .. n .. ")")
        net.send("voll " .. r.ware .. " " .. r.nach, "logistik")
      end
    else
      r.aktiv = false
    end
  end

  -- 2) Splitter einstellen (nur wenn sich etwas geaendert hat)
  for wi, eintrag in ipairs(splitter) do
    local w = holeSplitter(eintrag.nr)
    if w then
      for _, seite in ipairs({ "links", "mitte", "rechts" }) do
        local ziel = eintrag[seite]
        local waren = {}
        if ziel == "sonst" then
          waren = { "rest" }
        elseif ziel then
          for _, r in ipairs(regeln) do
            if r.aktiv and r.nach == ziel then waren[#waren + 1] = r.ware end
          end
        end
        if #waren == 0 then waren = { "nichts" } end
        local key = wi .. seite
        if not letzte[key] or not gleich(letzte[key], waren) then
          local ok, err = pcall(function() w:setOutput(seite, waren) end)
          if ok then letzte[key] = waren else print("Splitter " .. tostring(eintrag.nr) .. ": " .. tostring(err)) end
        end
      end
    end
  end

  -- 3) Uebersicht auf dem grossen Bildschirm
  if bild then
    local breite, hoehe = bild:size()
    bild:clear()
    bild:fillRect(1, 1, breite, 1, "#06203F")
    bild:print(2, 1, "LOGISTIK", "weiss")
    bild:print(breite - 1, 1, "Ware -> Ziel   Bestand / ab / bis", "grau", "right")
    local zeile = 3
    for _, r in ipairs(regeln) do
      if zeile <= hoehe then
        local status, farbe = "genug", "gruen"
        if r.fehler then status, farbe = r.fehler, "rot"
        elseif r.aktiv then status, farbe = "WIRD GELIEFERT", "gelb" end
        bild:print(2, zeile, r.ware .. " -> " .. r.nach, "weiss")
        bild:print(breite - 18, zeile, string.format("%s / %d / %d", r.stand and tostring(r.stand) or "?", r.wenn_unter, r.bis), "weiss", "right")
        bild:print(breite - 1, zeile, status, farbe, "right")
        zeile = zeile + 1
      end
    end
  end
  sleep(takt)
end
)LUA")) });

	List.Add({ TEXT("Ereignisse (Maschinen melden sich selbst)"), Join(TEXT(R"LUA(-- VORLAGE: Ereignisse
-- Statt staendig nachzufragen: Geraete melden Aenderungen, das Programm reagiert darauf.
)LUA"), nullptr, TEXT(R"LUA(
-- Alle Maschinen beobachten: sobald eine ihren Zustand wechselt, kommt ein Ereignis "status"
local geraete = {}
for _, a in ipairs(net.adapters()) do
  if a.ziel then geraete[#geraete + 1] = a.ziel end
end
event.listen(geraete)
print(#geraete .. " Geraete werden beobachtet")

event.on("status", function(name, absender, neu, alt)
  print(absender:name() .. ": " .. tostring(alt) .. " -> " .. tostring(neu))
end)

event.on("knopf", function(name, absender)
  print("Knopf gedrueckt: " .. absender:name())
end)

event.on("klick", function(name, bildschirm, spalte, zeile)
  print("Bildschirm angetippt: Spalte " .. spalte .. ", Zeile " .. zeile)
end)

event.on("nachricht", function(name, absender, wert, kanal)
  print("Nachricht auf Kanal '" .. tostring(kanal) .. "': " .. tostring(wert))
end)

-- alle 10 Sekunden ein Lebenszeichen
event.every(10, function()
  print("laeuft seit " .. math.floor(computer.time()) .. " s")
end)

event.loop()   -- ab hier verteilt das Programm nur noch Ereignisse
)LUA")) });

	List.Add({ TEXT("Zug-Karte live (grosser Bildschirm)"), Join(TEXT(R"LUA(-- VORLAGE: Zug-Karte
-- Zeichnet das Gleisnetz, alle Bahnhoefe und die Zuege mit Tempo auf den grossen Bildschirm.
-- Braucht: grosser Bildschirm; mindestens ein Bahnhof der Strecke mit Adapter im Netzwerk.
)LUA"), nullptr, TEXT(R"LUA(
local b = net.find("Grosser Bildschirm")[1]
if not b then error("Kein grosser Bildschirm im Netzwerk") end
local gleise = net.tracks(60)
if #gleise == 0 then error("Keine Gleise gefunden. Mindestens ein Bahnhof der Strecke braucht einen Adapter im Netzwerk.") end

-- Ausdehnung des Gleisnetzes bestimmen
local minx, maxx, miny, maxy = math.huge, -math.huge, math.huge, -math.huge
for _, g in ipairs(gleise) do
  for i = 1, #g, 2 do
    minx = math.min(minx, g[i]); maxx = math.max(maxx, g[i])
    miny = math.min(miny, g[i + 1]); maxy = math.max(maxy, g[i + 1])
  end
end
local dx, dy = math.max(1, maxx - minx), math.max(1, maxy - miny)
local FELD = 2.0   -- ein Zeichenfeld ist etwa doppelt so hoch wie breit
local farben = { "gelb", "cyan", "orange", "gruen", "rot", "blau", "weiss" }

while true do
  local w, h = b:size()
  local kartenBreite, kartenHoehe = w - 30, h - 3
  local s = math.min(kartenHoehe / dy, kartenBreite / (dx * FELD))   -- Zeilen pro Meter
  local function sx(x) return 2 + (x - minx) * s * FELD end
  local function sy(y) return 3 + (y - miny) * s end

  b:hold()
  b:clear()
  b:clearGraphics()
  b:fillRect(1, 1, w, 1, "#06203F")
  b:print(2, 1, "ZUG-KARTE", "weiss")
  b:print(w - 1, 1, #gleise .. " Gleise", "grau", "right")
  for _, g in ipairs(gleise) do
    for i = 1, #g - 2, 2 do
      b:line(sx(g[i]), sy(g[i + 1]), sx(g[i + 2]), sy(g[i + 3]), "grau", 1)
    end
  end
  for _, st in ipairs(net.stations()) do
    local x, y = st:pos()
    b:box(sx(x) - 0.6, sy(y) - 0.3, 1.2, 0.6, "weiss", true)
    b:print(math.floor(sx(x)) + 2, math.floor(sy(y)), st:name(), "weiss")
  end
  local zeile = 3
  for n, z in ipairs(net.trains()) do
    local farbe = farben[(n - 1) % #farben + 1]
    local x, y = z:pos()
    b:box(sx(x) - 0.8, sy(y) - 0.4, 1.6, 0.8, farbe, true)
    b:print(w - 28, zeile, string.sub(z:name(), 1, 14), farbe)
    b:print(w - 1, zeile, string.format("%3.0f km/h", z:speed()), "weiss", "right")
    b:print(w - 28, zeile + 1, z:status(), "grau")
    zeile = zeile + 3
  end
  b:flush()
  sleep(1)
end
)LUA")) });

	return List;
}
