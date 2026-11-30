# Text fuer die Mod-Seite auf ficsit.app

Mod-Referenz (muss genau so heissen): ScriptNet
Kurzbeschreibung (ein Satz, englisch):
Programmable Lua computers for your factory: screens, control desks, trains and more - with ready-made script templates.

---- Ab hier in das grosse Beschreibungsfeld kopieren ----

# ScriptNet

Build a computer, connect your factory with network cables and control everything with small Lua scripts.
You do not need to be a programmer: the computer comes with ready-made templates and a built-in command reference in **English and German**.

> **Beta.** Single player is tested. Multiplayer is not tested yet - scripts run on the host only.

## What you can build
- **Computer** with a hardware case (CPU, RAM, GPU, SSD) - more hardware means faster scripts and more memory
- **Network**: cables, poles, adapters for any machine, wireless antennas, routers
- **Screens**: large screen walls, mini screens and desk monitors
- **Control desks** with buttons, switches, knobs, lamps, gauges, number displays and labels
- **Programmable splitter and merger**, signal lamp, buzzer, emergency stop, vehicle scanner
- **Micro computer** for small jobs and a **hand-held computer** that shows live data of the machine you look at and lets you name it

## What scripts can do
- Read machines, storage, tanks and power: status, items per minute, fill level, power use
- Pause machines, change recipes, set overclocking, reset fuses, switch power switches
- Sort items with splitters by simple rules
- Draw text, bars, lines and charts on screens - and react when a player taps a screen
- React to events: button pressed, machine stopped, train arrived, message from another computer
- Trains: timetable, self-driving, speed, position, cargo, signals and a live track map
- Run up to 6 programs at the same time on one computer

## First steps
1. Unlock ScriptNet in the HUB and build a **Computer** and a **Hardware Case** (put in at least one CPU and one RAM).
2. Put a **Network Adapter** on a machine and connect everything with **Network Cable**.
3. Open the computer, choose a template from "Vorlage laden ..." and press **Start**.
4. Press "Hilfe / Help" and switch to English for the full command list.

Script commands and item names in the interface are German; the English help explains every German word you need.

## Credits
- Uses Lua 5.4 (MIT licence, lua.org)
- Inspired by the idea of FicsIt-Networks; ScriptNet is an independent mod with its own code

---

# Deutsch

Bau einen Computer, verbinde deine Fabrik mit Netzwerkkabeln und steuere alles mit kleinen Lua-Skripten.
Programmieren muss man dafuer nicht koennen: Der Computer bringt fertige Vorlagen und eine eingebaute Befehlsliste auf Deutsch und Englisch mit.

> **Beta.** Einzelspieler ist getestet. Mehrspieler ist noch nicht getestet - Skripte laufen nur beim Host.

- Computer mit Hardware-Gehaeuse (CPU, RAM, GPU, SSD)
- Netzwerk: Kabel, Masten, Adapter fuer jede Maschine, WLAN-Antennen, Router
- Bildschirme und Bildschirmwaende, Schaltpulte mit Knoepfen, Schaltern, Reglern, Lampen und Anzeigen
- Programmierbarer Splitter und Merger, Signalmast, Summer, Not-Aus, Fahrzeug-Scanner
- Kleinst-Computer und Handcomputer mit Live-Daten und Namensvergabe
- Skripte lesen und steuern Maschinen, Lager, Tanks, Strom und Zuege, reagieren auf Ereignisse und zeichnen auf Bildschirme
- Bis zu 6 Programme gleichzeitig pro Computer
