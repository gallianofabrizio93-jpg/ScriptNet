# Erzeugt aus buildings_dump.json (dump_buildings.py) die C++-Tabelle ScriptNetBuildingData.inl:
# je Gebaeude Hauptkasten (Clearance) + Sperrpunkte (Band-/Rohr-/Stromanschluesse, Leitern, Statuslampen).
import json, os
HERE = os.path.dirname(os.path.abspath(__file__))
d = json.load(open(os.path.join(HERE, "data", "buildings_dump.json")))
KEEP = ("FactoryConnection", "PipeConnection", "PowerConnection", "Ladder", "ProductionIndicator", "PipeConnectionFactory")
rows = []
for cls, e in sorted(d.items()):
    cl = [c for c in e.get("clearance", []) if "min" in c]
    if not cl:
        continue
    b = cl[0]
    mn = [b["min"][i] + b["off"][i] for i in range(3)]
    mx = [b["max"][i] + b["off"][i] for i in range(3)]
    if mx[2] - mn[2] < 80 or (mx[0] - mn[0]) < 80:
        continue
    kp = []
    for c in e.get("comps", []):
        if any(k in c["cls"] for k in KEEP):
            p = tuple(c["loc"])
            if p not in kp:
                kp.append(p)
    rows.append((cls, mn, mx, kp))
f = lambda v: "FVector(%.1ff, %.1ff, %.1ff)" % tuple(v)
out = ["// Automatisch erzeugt von Tools/make_building_table.py - nicht von Hand aendern.",
       "// Gebaeude-Masse (Clearance) und Sperrpunkte aus dem Spiel."]
for cls, mn, mx, kp in rows:
    out.append('{ TEXT("%s"), FBox(%s, %s), { %s } },' % (cls, f(mn), f(mx), ", ".join(f(p) for p in kp)))
open(os.path.join(HERE, "..", "Source", "ScriptNet", "Private", "ScriptNetBuildingData.inl"), "w").write("\n".join(out) + "\n")
print(len(rows))
