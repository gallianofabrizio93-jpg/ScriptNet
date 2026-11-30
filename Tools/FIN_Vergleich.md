# Vergleich ScriptNet <-> FicsIt-Networks (Stand 30.11.2026)

Quelle: komplette Online-Doku docs.ficsit.app/ficsit-networks/latest (alle Seiten: Grundlagen, Items,
Gebaeude, Lua-Guide 1-8, Lua-APIs, Beispiele, alle Reflection-Klassen und -Structs). Nur Ideen, kein Code (GPL-3.0).

## Was FIN hat und uns fehlt
1. Mehrere Dinge gleichzeitig: Futures/Tasks (async, future.join/any/sleep, future.loop), event.registerListener(filter, fn),
   event.filter (Name/Sender/Werte, und/oder/nicht), event.waitFor, event.queue (max 250), event.loop.
2. Computer-Fenster: Reiter Code / EEPROM / Reflection-Viewer, Geraeteliste links, Power-Knopf + Status-/Warn-LED, Log
   mit Stufen (Debug..Fatal), Klassen-Namen im Editor gruen/rot unterstrichen, Doppelklick oeffnet Nachschlagewerk.
3. Namen als Stichwortgruppen ("test nord 1"), Suche nach mehreren Stichwoertern, Suche nach Geraeteklasse.
4. Bildschirm: Puffer + flush, Maus/Tasten/Zeichen-Ereignisse (auch Fadenkreuz-"Touch" im Spiel), Textgitter bis 150x50,
   Puffer kopieren/mischen. GPU T2: Pixelgrafik (drawText, drawRect, drawBox mit runden Ecken/Rahmen/Bild, drawLines,
   drawSpline, drawBezier, Clip, Transform, measureText), Mausrad, Enter/Leave. Ein GPU <-> genau ein Bildschirm.
5. Splitter/Merger pro Gegenstand: getInput, transferItem(ausgang), canOutput, Signale ItemRequest/ItemOutputted.
6. Netzwerkkarte: Ports 0-10000, send(adresse, port, bis 7 Werte), broadcast, open/close; Router mit Port- UND
   Adressfilter (White-/Blacklist).
7. Zuege: Fahrzeuge (getVehicles/First/Last), Bewegung (speed, maxSpeed, mass, payloadMass, tareMass, isMoving),
   Gleisposition (getTrackPos, getWorldLocAndRotAtPos), Gleisplan ablaufen (TrackConnection getNext/getOpposite/
   getConnections, Weichen force/setSwitchPosition), TrackGraph.getTrains/getStations, Signalblock (isBlockOccupied,
   getOccupation, Reservierungen), Signale AspectChanged, Bahnhof Start/Finish/CancelDocking, Gleis VehicleEnter/Exit,
   Fahrplan-Regeln (TrainDockingRuleSet: Dauer, voll laden/entladen, Filter), Plattform (fullLoad, isLoading, Flow),
   train:dock(), setName, selfDrivingError, dockState.
8. Maschinen-Ereignisse: ProductionChanged, ItemTransfer an Foerderanschluessen, PowerFuseChanged, NetworkUpdate.
9. Inventar je Fach: getStack(slot), size, sort, flush, swapStacks, split. Anschluss sperren: blocked, allowedItem,
   unblockedTransfers.
10. Sonstiges Spiel: Lampen (isLightEnabled, intensity, colorSlot), Lichtpult, Tuer-Modus, Hypertube-Eingang
    (PlayerEntered/Exited), LKW-Wegpunkte (TargetList, speed, wait), Pumpe (Headlift, userFlowLimit), Tank flush.
11. Computer: computer.beep, reset, panic, millis, getMemory, promote (schneller Rechenmodus), textNotification an
    Spieler, attentionPing auf der Karte, setEEPROM. Dateisystem mit Ordnern, mount, Streams (r/w/a), tmpfs,
    Laufwerke als Item mitnehmbar und als Ordner auf der Festplatte.
12. Pult: Zeiger gross/klein mit rotem Bereich, Encoder, Poti mit Anzeige (min/max), 3-Stufen-Schalter, Taster-Modi
    (einfach/doppelt/rastend), enabled je Teil, Mikro-Anzeigen, Textanzeige (Schriftgroesse, Monospace), Subplatten.
    Summer mit Frequenz/Attack/Decay/Lautstaerke. Lautsprecher spielt eigene OGG-Dateien, Lautstaerke/Reichweite.
    Signalmast stapelbar, modularer Mast (Lampe/Summer-Module).
13. Handgeraet (Network Manager): Liste aller Geraete des Netzwerks, Klick kopiert Kennung, Strg+Klick kopiert sofort.
14. Adapter entsteht automatisch beim Kabel-Anschliessen. Funk ueber Radarturm mit Kartenansicht/Reichweite.
15. Internet: GET/POST/PUT mit Headern, Ergebnis als Future. Schilder: Prefab-Daten komplett setzbar, Spiel-Icons.

## Was wir haben und FIN (laut Doku) nicht
- Automatische Produktionsuebersicht auf Bildschirmen ohne Skript, Seiten ueber mehrere Bildschirmreihen.
- obj:info() als fertige Zusammenfassung (kind, product, rate, status, mw), deutsche Befehle, Vorlagen.
- Regel-Splitter ohne Dauerschleife (setOutput mit rest/ueberlauf, Zaehler passed).
- Handcomputer zeigt Live-Daten (Status, Rate, Produktivitaet, Bestand) und vergibt Namen.
- Adapter als Bauteil -> funktioniert in Blueprints (Generator verkabelt fertig).
- storage.get/set (Schluessel/Wert), echte Uhrzeit, Kabelfarben, Not-Aus, Fahrzeug-Scanner, Depot, Sink.

## Gleichstand (beide)
Computer mit CPU/RAM-Stufen, Netzwerk/Kabel/Mast, Router (wir: nur Kanalfilter), Funk, Kleinst-Computer,
Rezept setzen, Uebertakten/Boost, Strom (Sicherung, Batterie, Prioritaet), Tanks/Durchfluss, Internet, Schilder,
Grafik-Linien/Rahmen/Kurven (wir einfacher), event.listen/pull, Zug-Fahrplan + Selbstfahren, Weichenstellung.

## Reihenfolge-Vorschlag
1. Computer-Fenster: Skript-Reiter (mehrere Programme parallel), Geraeteliste, Lampen, Fehlerzeile, Hilfe-Reiter.
2. Ereignisse von Maschinen/Zuegen/Bahnhoefen + Listener (event.on) + Hintergrundaufgaben.
3. Bildschirm: Puffer/flush, Klick-Ereignisse, ein Thema pro Bildschirm.
4. Zug-Daten: Position, Tempo, Ladung, Gleisplan, Blockbelegung -> Live-Karte.
5. Stichwort-Namen/Gruppen. 6. Splitter pro Gegenstand, Inventar je Fach. 7. Kleinteile (Pult, Lampen, Meldung an Spieler).
