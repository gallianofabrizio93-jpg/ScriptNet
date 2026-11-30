# ScriptNet – Anleitung

ScriptNet bringt programmierbare Lua-Computer nach Satisfactory. Mit ihnen liest du Maschinen, Lager, Tanks
und Bahnhöfe aus, steuerst sie, zeigst alles auf Bildschirmen an und baust Schaltpulte mit Knöpfen, Schaltern und Anzeigen.

Alle Bauteile findest du im Baumenü in der eigenen Kategorie **ScriptNet** (linke Spalte).

---

## 1. Bauteile

| Unterkategorie | Bauteil | Wozu |
|---|---|---|
| Computer & Hardware | **Computer** | Führt Lua-Skripte aus. Drei Monitore: links Netzwerk, Mitte Terminal, rechts System. |
| | **Hardware-Gehäuse** | Nimmt CPU, RAM, GPU und SSD auf. Ohne CPU und RAM startet kein Skript. |
| Netzwerk | **Netzwerkkabel** | Verbindet Netzwerkbuchsen (nie Stromanschlüsse). |
| | **Netzwerk-Adapter** | Direkt an eine Maschine, ein Lager, einen Tank oder Bahnhof setzen. Bekommt eine Nummer (A1, A2, …). |
| | **Netzwerk-Verteiler** | Mast zum Verlegen und Verzweigen von Kabeln. |
| | **WLAN-Antenne** | Verbindet Netzwerke ohne Kabel (siehe unten). |
| Pulte | **Pult-Segment** (schräg) und **Wand-Pult-Segment** | Bedienfläche. Nebeneinander gebaute Segmente bilden ein langes Pult. |
| Pult-Bauteile | Knopf, Kippschalter, Drehregler, Warnlampe, Zahlenanzeige, Zeigerinstrument, Beschriftungsschild | Werden mit der Bauwaffe frei auf die Pultfläche gesetzt. |
| Bildschirme | **Großer Bildschirm** | 3 m breit. Mehrere nebeneinander ergeben eine Bildschirmwand. |
| | **Mini-Bildschirm**, **Pult-Monitor**, **Einbaubildschirm** | Bildschirme fürs Pult. |

### Hardware
| Teil | Wirkung |
|---|---|
| CPU | 4000 Lua-Befehle pro Tick je CPU (max. 8) |
| RAM | 16 MB Lua-Speicher je RAM (max. 8) |
| GPU | 2 Pulte pro GPU, die ein Skript steuern darf |
| SSD | 200 Einträge im Datenspeicher je SSD, Dateien speichern und laden |

### Pult-Bauteile ohne Skript
Im Pult-Fenster (E am Pult) kann jedes Bauteil direkt mit einem Adapter verknüpft werden. Dann zeigt bzw. steuert es diese
Maschine ganz ohne Lua, z. B. Warnlampe = „Eingang fehlt“, Zahlenanzeige = „Gesamt produziert“, Schalter = „Maschine an/aus“.

### Großer Bildschirm
Zeigt nur, was ein Skript darauf zeichnet. Ohne Skript steht dort ein Hinweis.
Die Vorlage „Produktionsuebersicht" (im Computer-Fenster unter „Vorlage laden") zeigt alle Maschinen, Kraftwerke und Lager.
Mit **E** antippen meldet dem Skript Spalte und Zeile (Ereignis `klick`).

### WLAN-Antenne
- Alle Antennen auf **demselben Kanal** im Abstand von höchstens **1 km** bilden ein gemeinsames Netzwerk.
- Mit **E** den Kanal wechseln (1–8). Der Kanal steht vorne auf der Antenne.
- Die Antenne selbst per Kabel mit dem eigenen Netzwerk verbinden.

---

## 2. Computer bedienen

- **E** am Computer öffnet den Editor.
- **Vorlage laden …**: fertige Skripte zum Ausprobieren und Anpassen (siehe Abschnitt 4).
- **Start / Stopp** startet oder stoppt das Skript. Läuft nur mit Strom.
- **Datei / Laden**: Skripte von der SSD laden (`computer.readFile`).
- Nach dem Laden eines Spielstands startet ein laufendes Skript automatisch neu.

---

## 3. Lua-Befehle

### Allgemein
| Befehl | Beschreibung |
|---|---|
| `print(...)` | Text ins Terminal (mittlerer Monitor + Log im Fenster) |
| `sleep(sekunden)` | Pause |
| `computer.time()` | Spielzeit in Sekunden |
| `computer.memory()` | belegter Lua-Speicher |
| `computer.hardware()` | eingebaute Hardware |
| `computer.stop()` | Skript beenden |
| `computer.clearLog()` | Terminal leeren |
| `computer.readFile(name)` | Datei von der SSD lesen |
| `computer.monitor("links"/"mitte"/"rechts")` | Monitor des PCs als Bildschirm (siehe Bildschirme) |
| `storage.set(k, v)`, `storage.get(k)`, `storage.keys()` | dauerhafter Datenspeicher (braucht SSD) |

### Netzwerk
| Befehl | Beschreibung |
|---|---|
| `net.find([muster], [radius_m])` | Liste aller passenden Gebäude im Netzwerk |
| `net.nearest(muster)` | nächstes passendes Gebäude |
| `net.adapters()` | Liste `{nummer, name, ziel}` aller Adapter |
| `net.adapter(nr)` | Gebäude am Adapter A‹nr› |
| `net.nick(name)` | Gebäude über eigenen Namen (Nick), Vanilla-Namen, Bahnhof oder Zug |
| `net.itemName("IronPlate")` | deutscher Name |
| `net.trains()`, `net.stations()` | Züge und Bahnhöfe im Netzwerk |

### Alle Gebäude
`:id()`, `:class()`, `:name()`, `:pos()`, `:distance(obj)`, `:nick()`, `:setNick(name)`

### Maschinen, Lager, Tanks
| Befehl | Beschreibung |
|---|---|
| `:info()` | Tabelle mit allen Daten (siehe unten) |
| `:items([anzeigeNamen])`, `:count(item)`, `:fill()` | Inventar |
| `:isProducing()`, `:productivity()`, `:hasPower()` | Zustand |
| `:isStandby()`, `:setStandby(bool)` | an/aus |
| `:recipe()`, `:recipes()`, `:setRecipe(name)` | Rezept (nur wenn leer) |
| `:potential()`, `:setPotential(x)`, `:potentialRange()` | Übertaktung |
| `:cycleTime()`, `:progress()`, `:powerUse()`, `:heat()`, `:stats()` | Details |
| `:resetProduced()` | Zähler „gesamt produziert“ auf 0 |

**`:info()` liefert:** `name, kind` (machine, extractor, generator, storage, tank, station), `status, producing, paused, power,
productivity, potential, heat, mw, product, target` (Soll/min), `rate` (Ist/min), `produced` (gesamt), `inFill, outFill`
(Puffer 0..1), `stock, stockMax, fill` (Lager), `net` (Tank: Zu-/Abfluss pro Minute), `inputs, outputs, items` (Listen mit `name, count`),
`missing` (fehlende Rohstoffe).

### Strom, Splitter, Züge
- Stromnetz: `:power()`, `:fuseBlown()`, `:resetFuse()`, Stromschalter `:isOn()` / `:setOn(bool)`
- Splitter: `:rules()`, `:setRules({...})`
- ScriptNet Splitter (eigenes Bauteil, Baumenü → Netzwerk): programmierbarer Splitter mit Netzwerkbuchse oben.
  Ausgänge von der Eingangsseite aus gesehen: `"links"`, `"mitte"`, `"rechts"`.
  - `w:setOutput("links", "Eisenplatte")` – eine Ware; `w:setOutput("mitte", {"Schraube", "Kabel"})` – mehrere
  - Sonderwörter: `"alles"`, `"nichts"`, `"rest"` (alles ohne eigene Regel), `"ueberlauf"`
  - `w:outputs()` – aktuelle Einstellung; `w:passed("Eisenplatte")` / `w:passed()` – Zähler; `w:resetPassed()`
  - Beispiel: `local w = net.find("ScriptNet Splitter")[1]  w:setOutput("links","Eisenplatte")  w:setOutput("rechts","rest")  w:setOutput("mitte","nichts")`
- Züge: `:selfDriving()`, `:setSelfDriving(bool)`, `:stops()`, `:setStops({...})`, `:currentStop()`, `:setCurrentStop(nr)`
- Frachtplattform: `:isLoadMode()`, `:setLoadMode(bool)`

**Zug-Logistik selbst bauen:** Liefercontainer per Adapter auslesen (`:info().items`), und sobald genug Ware da ist,
den Zug mit `:setCurrentStop(...)` und `:setSelfDriving(true)` losschicken.

### Pult
| Befehl | Beschreibung |
|---|---|
| `pult:modules()` | alle Bauteile des ganzen Pults (alle Segmente) |
| `teil:type()` | `button, switch, knob, screen, lamp, display, gauge, label, monitor, flush` |
| `teil:pressed()` | Anzahl Drücke seit dem letzten Aufruf |
| `teil:isOn()`, `teil:value()`, `teil:setValue(x)` | Schalter, Regler, Zeiger (0..1) |
| `teil:setText(text)` | Text auf Bildschirm, Anzeige, Zeiger oder Schild |
| `teil:setColor(farbe)` | Text- bzw. Lampenfarbe |

### Bildschirme
Gilt für den großen Bildschirm, Mini-Bildschirm, Pult-Monitor, Einbaubildschirm und die PC-Monitore (`computer.monitor(...)`).
Jedes Zeichen hat eine eigene Schrift- und Hintergrundfarbe. Spalten und Zeilen zählen ab 1.

| Befehl | Beschreibung |
|---|---|
| `b:size()` | Spalten, Zeilen |
| `b:clear()` | löschen (schaltet auf Skript-Anzeige) |
| `b:print(spalte, zeile, text, [farbe], ["left"/"right"/"center"], [hintergrund])` | Text schreiben |
| `b:fillRect(spalte, zeile, breite, hoehe, farbe)` | farbige Fläche, z. B. Balken |
| `b:setBackground(farbe)` | Hintergrundfarbe des ganzen Bildschirms |
| `b:hold()` … `b:flush()` | unsichtbar zeichnen und dann alles auf einmal zeigen (kein Flackern) |
| `b:setAuto(true)` | Bildschirm leeren und Hinweis „kein Skript" zeigen |
| `b:isAuto()` | zeigt er gerade die automatische Anzeige? |

**Farben:** `gruen, gelb, orange, rot, blau, cyan, weiss, grau, aus`, `"#rrggbb"` oder `{r, g, b}` (0..1).

---

## 4. Vorlagen

| Vorlage | Braucht |
|---|---|
| Produktionsübersicht | großer Bildschirm, Adapter an Maschinen |
| Lager-Warnung | Pult mit Warnlampe, Adapter an Lagern |
| Fehlende Rohstoffe | Pult-Bildschirm, Adapter an Maschinen |
| Maschinengruppe schalten | Pult mit Kippschalter (Suchwort im Skript anpassen) |
| Not-Aus | Pult mit Knopf (Warnlampe optional) |
| Produktionszähler | Pult mit Zahlenanzeige (Knopf optional), Adapter-Nummer anpassen |
| Auslastung | Pult mit Zeigerinstrument |
| Tank-Füllstand | Pult-Bildschirm, Adapter an Tanks |
| Lagerbestand | großer Bildschirm oder Pult-Bildschirm, Adapter an Lagern |
| Logistik (Splitter nach Bedarf) | ScriptNet Splitter, je Ziel ein Adapter am Lager der Produktion; großer Bildschirm freiwillig |

---

## 5. Bekannte Grenzen
- Skripte laufen nur auf dem Host. Im Mehrspieler sehen Mitspieler die Bildschirminhalte noch nicht.
- Das Netzwerkkabel nutzt das Kabelsystem des Spiels (gerades Kabel, kein Durchhängen).

## Ereignisse: auf Knopfdruck reagieren (statt staendig nachzufragen)

```lua
while true do
  local name, absender, wert, zusatz = event.pull(5)   -- wartet hoechstens 5 Sekunden
  if name == "knopf" then print("Knopf gedrueckt: " .. absender:name())
  elseif name == "schalter" then print("Schalter jetzt " .. (wert > 0.5 and "AN" or "AUS"))
  elseif name == "regler" then print("Regler steht auf " .. math.floor(wert * 100) .. " %")
  elseif name == "nachricht" then print("Nachricht: " .. tostring(wert) .. " Kanal: " .. zusatz)
  end
end
```

- `event.pull([sekunden])` liefert `name, absender, wert, zusatz` oder `nil`, wenn in der Zeit nichts passiert.
- `event.clear()` verwirft alle wartenden Ereignisse.

## Nachrichten zwischen Computern

`net.send(wert, [kanal])` schickt eine Zahl oder einen Text an alle anderen Computer im selben Netzwerk.
Dort kommt sie als Ereignis `"nachricht"` an (Absender = der sendende Computer).

## Signalmast

Mast mit farbiger Leuchte (Baumenue ScriptNet -> Netzwerk). Per Kabel ans Netzwerk haengen.

```lua
local mast = net.find("Signalmast")[1]
mast:setColor("rot")      -- oder {1, 0.5, 0}
mast:setBlink(true)
```
Mit E am Mast schaltest du von Hand durch: gruen, gelb, rot, rot blinkend, aus.

## Schilder des Spiels als Monitor

Netzwerk-Adapter auf ein Schild richten (er haengt sich darunter), Kabel anschliessen, am Adapter E druecken.
Im Skript wie ein Bildschirm: `schild:print(1, 1, "Hallo")`, `schild:clear()`, `schild:size()`.
`schild:setAuto(true)` schaltet zurueck auf das normale Schild.

## Grafik auf Bildschirmen (Linien, Rahmen, Kurven)

Koordinaten wie beim Text (Spalte, Zeile), Kommazahlen sind erlaubt. Geht auf allen Bildschirmen und Schild-Monitoren.

```lua
local s = net.find("Bildschirm")[1]
s:clear()
s:box(2, 2, 40, 10, "grau")                       -- Rahmen
s:box(3, 3, 12.5, 1, "gruen", true)               -- gefuellter Balken
s:line(2, 12, 42, 12, "rot", 2)                   -- Linie, 2 dick
s:plot(2, 2, 40, 10, {3, 5, 4, 8, 12, 9}, "cyan")  -- Kurve aus Messwerten
s:clearGraphics()                                 -- nur die Grafik loeschen
```

## Internet

```lua
local nr = internet.get("https://example.com/daten.json")
local name, _, text, info = event.pull(20)   -- name == "internet", info == "<nr> <statuscode>"
internet.post("https://example.com/hook", '{"content":"Fabrik steht!"}')   -- z. B. Discord-Webhook
```
Hoechstens 2 Anfragen pro Sekunde, Antworten bis 64 KB. Adressen im eigenen Heimnetz sind gesperrt.

## Fahrzeug-Scanner

Baumenue ScriptNet -> Netzwerk. Meldet Fahrzeuge im Umkreis von 10 m:
`event.pull()` liefert `"fahrzeug", scanner, 1 oder 0, "Lkw"` (1 = angekommen, 0 = weg). `scanner:vehicles()` listet alle im Bereich.

## Echte Uhrzeit und grosse Schrift auf Schildern

```lua
local schild = net.find("Werbetafel")[1]
schild:setScale(4)                 -- Schrift 4-mal groesser (1 bis 12)
while true do
  local z = computer.clock()       -- z.stunde, z.minute, z.sekunde, z.tag, z.monat, z.jahr, z.wochentag, z.text, z.datum
  local breite, hoehe = schild:size()
  schild:clear()
  schild:print(breite // 2 + 1, math.max(1, hoehe // 2), z.text, "gelb", "mitte")
  sleep(1)
end
```


## Merger (Gegenstück zum Splitter)

Baumenü → Netzwerk → **ScriptNet Merger**: Merger mit Netzwerkbuchse oben. Drei Eingänge, ein Ausgang.
Eingänge in Flussrichtung gesehen: `"links"`, `"mitte"`, `"rechts"`.

```lua
local s = net.find("ScriptNet Merger")[1]
s:setPriority("links", 1)    -- 1 = dieser Eingang kommt zuerst dran
s:setPriority("mitte", 2)
s:setPriority("rechts", 3)
print(s:priorities().links)
```
Ein Eingang mit niedrigerem Vorrang kommt nur dran, wenn die vorderen nichts liefern. Ganz sperren lässt sich ein Eingang nicht.

## Router

Zwei Buchsen (A und B). Die Netzwerke auf beiden Seiten bleiben getrennt: Geräte der anderen Seite sind nicht sichtbar,
nur Nachrichten (`net.send`) gehen durch.

```lua
local r = net.find("Router")[1]
r:setChannels({"alarm", "lager"})   -- nur diese Kanäle durchlassen
r:setChannels()                     -- wieder alles durchlassen
```

## Lautsprecher und Summer

```lua
local l = net.find("Lautsprecher")[1]
l:beep(880, 0.3)        -- Tonhöhe in Hz, Dauer in Sekunden, optional Lautstärke 0..1
l:alarm(true)           -- Daueralarm, l:alarm(false) schaltet ab
```
Mit E am Lautsprecher: Testton bzw. Alarm aus.
Der **Pult-Summer** verhält sich wie die Warnlampe, piept aber: bei Gelb langsam, bei Rot schnell, bei Grün/Aus still
(`summer:setColor("rot")` oder ohne Skript mit einem Adapter verknüpfen, z. B. „Eingang fehlt").

## Not-Aus

**Pult-Not-Aus**: rastender Pilzknopf. `teil:isOn()` ist `true`, solange er gedrückt ist. Ereignis: `"notaus"` (Wert 1 = gedrückt).
Mit einem Adapter verknüpft hält er die Maschine an, solange er gedrückt ist.

## Kleinst-Computer

Baumenü → Computer & Hardware → **ScriptNet Kleinst-Computer**. Hardware fest eingebaut (1 CPU, 1 RAM, 1 Grafikkarte, keine SSD),
braucht kein Hardware-Gehäuse. Bedienung wie der große Computer (E öffnet den Editor), hat aber keine Monitore.

## Weitere Spiel-Gebäude (Adapter dransetzen)

| Gebäude | Befehle |
|---|---|
| Pumpe / Ventil | `p:flow()` → Durchfluss, Grenze (m³/min), Förderhöhe (m); `p:setFlowLimit(120)`, `p:setFlowLimit()` = ganz offen |
| Stromspeicher | `b:battery()` → `stored, capacity` (MWh), `fill` (0..1), `input, output` (MW), `status` |
| Zugsignal | `s:aspect()` → `"Clear"`, `"Stop"`, `"Dock"`, `"None"` und `true`, wenn frei |
| Gleisweiche | `w:switchPosition()` → Stellung, Anzahl; `w:setSwitchPosition(1)`; `w:setSwitchPosition()` = weiterschalten |
| AWESOME Sink | `net.sink()` → `points, coupons, toNext, progress` (gilt für die ganze Welt, kein Adapter nötig) |
| Dimensionsdepot | `net.depot("Eisenplatte")` → Stück; `net.depot()` → Liste aller Waren |


## Logistik-Programm (Vorlage „Logistik")

Im Computer-Fenster **Vorlage laden → Logistik (Splitter nach Bedarf)**. Oben im Skript stehen drei Listen, die du anpasst:

1. **ziele** – Name jeder Produktion und die Nummer des Adapters an ihrem Lager/Container (A3 → 3).
2. **splitter** – für jeden Splitter, wohin `links`, `mitte`, `rechts` führen. `"sonst"` = dieser Ausgang bekommt alles Übrige (z. B. Richtung Hauptlager).
3. **regeln** – `{ ware = "Eisenplatte", nach = "Produktion A", wenn_unter = 200, bis = 400 }`: Fällt der Bestand unter 200, wird geliefert, bis 400 erreicht sind.

Beim Start listet das Terminal alle Splitter mit Nummer und Position. Auf dem großen Bildschirm erscheint die Übersicht.
Wird eine Ware knapp oder ist wieder voll, schickt das Programm zusätzlich eine Nachricht auf Kanal `logistik`
(`"knapp Eisenplatte Produktion A"`), auf die ein anderer Computer, z. B. im Hauptlager, reagieren kann.


## Neu: Mehrere Programme, Ereignisse, Gruppen, Zug-Daten

### Computer-Fenster
- Oben liegen bis zu 6 **Reiter**. Jeder Reiter ist ein eigenes Programm mit eigenem Namen; alle können gleichzeitig laufen.
  `+` legt ein neues an, „Programm löschen" entfernt das gewählte. Start und Stopp gelten für den gewählten Reiter.
- Links steht die **Geräteliste**. Ein Klick fügt `net.adapter(12)` oder (bei benannten Geräten) `net.nick("name")` an der Schreibmarke ein.
- Die grüne Lampe leuchtet, wenn das gewählte Programm läuft, die rote bei einem Fehler. Ein Klick auf die Fehlermeldung springt in die Zeile.
- „Hilfe / Befehle" zeigt die Befehlsliste an Stelle des Editors.
- Jedes Programm hat seine eigene Ereignis-Warteschlange.

### Bildschirme
- Die automatische Produktionsübersicht gibt es nicht mehr. Ein Bildschirm zeigt nur, was ein Skript zeichnet
  (Vorlage „Produktionsuebersicht").
- Antippen mit E meldet das Ereignis `klick`: `wert` = Spalte, `zusatz` = Zeile.

### Ereignisse
```lua
event.listen(net.adapter(12))            -- oder eine ganze Liste von Geräten
event.on("status", function(name, geraet, neu, alt) print(geraet:name(), alt, "->", neu) end)
event.on("klick", function(name, bildschirm, spalte, zeile) ... end)
event.every(5, function() ... end)       -- alle 5 Sekunden
event.loop()                             -- verteilt alles
```
- `event.listen(...)` beobachtet Maschinen, Lager, Züge (`FAEHRT`, `ANGEDOCKT`, `GEPARKT`, `ENTGLEIST`) und Zugsignale.
- `event.ignore(geraet)` beendet das Beobachten, `event.ignore()` für alle.

### Gruppen
Mehrere Geräte dürfen denselben Namen oder gemeinsame Stichwörter haben, z. B. `kraftwerk nord 1` und `kraftwerk nord 2`.
`net.group("kraftwerk nord")` liefert alle Geräte, deren Name alle diese Wörter enthält.

### Lager
`g:slots()` liefert jedes belegte Fach einzeln: `{ {item="IronPlate", count=100}, ... }`.

### Züge
| Befehl | Beschreibung |
|---|---|
| `z:status()` | `FAEHRT`, `ANGEDOCKT`, `GEPARKT`, `ENTGLEIST` |
| `z:speed()` | Tempo in km/h |
| `z:pos()` | Ort der Lok in Metern (x, y, z) |
| `z:docked()` | steht am Bahnhof? |
| `z:cargo()` | Ladung aller Waggons `{Ware = Anzahl}` |
| `z:wagons()` | je Fahrzeug `{lok, x, y, z, speed, masse, ladung, fracht}` |
| `signal:occupied()` | steht ein Zug im Abschnitt hinter dem Signal? |
| `net.tracks([abstand])` | alle Gleise als Punktlisten `{x1, y1, x2, y2, ...}` für eine Karte |

Die Vorlage „Zug-Karte live" zeichnet daraus Gleise, Bahnhöfe und Züge.
