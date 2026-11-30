# ScriptNet: Bauteile im Stil der Spiel-Gebaeude. Flaechen mit SF_* liegen auf der Fabrik-Textur des Spiels
# (MI_Factory_Base_01, 3x3 Felder) und lassen sich im Spiel umfaerben. Schreibt nach models_blender/sf.
import bpy, bmesh, os, math, traceback
from mathutils import Vector

HERE = r"C:\Users\Balle\SML\Mods\GameFeatures\ScriptNet\Tools"
_src = open(os.path.join(HERE, "blender_parts.py"), encoding="utf-8").read()
exec(_src.split("\nPARTS = [")[0])
OUT = os.path.join(HERE, "models_blender", "sf")
os.makedirs(OUT, exist_ok=True)
LOG = []

# Feld der Fabrik-Textur: (u0, v0) unten links, jedes Feld 1/3 gross. Vorschau-Farbe, Metall, Rauheit
T = 1.0 / 3.0
ZONES = {
    "SF_Primary": ((0, 2 * T), (0.98, 0.36, 0.02), 0.5, 0.45), "SF_Composite": ((T, 2 * T), (0.55, 0.57, 0.62), 0.2, 0.5),
    "SF_DarkPlastic": ((2 * T, 2 * T), (0.02, 0.02, 0.022), 0.0, 0.6), "SF_Secondary": ((0, T), (0.12, 0.14, 0.30), 0.5, 0.45),
    "SF_GreyMetal": ((T, T), (0.30, 0.31, 0.31), 0.9, 0.55), "SF_Plastic": ((2 * T, T), (0.85, 0.12, 0.10), 0.0, 0.5),
    "SF_Chrome": ((0, 0), (0.78, 0.78, 0.80), 1.0, 0.15), "SF_DarkSteel": ((T, 0), (0.035, 0.035, 0.04), 0.9, 0.45),
}
for k, (o, col, me, ro) in ZONES.items():
    COLORS[k] = (col, me, ro)
DENS = 0.0003      # UV je cm, wie in den Vorlagen (SF_CommonParts)
MARGIN = 0.012


def export_sf(ob, mats):
    me = ob.data
    try:
        normals = [n.vector.copy() for n in me.corner_normals]
    except Exception:
        normals = None
    vs = me.vertices
    lo = Vector((min(v.co.x for v in vs), min(v.co.y for v in vs), min(v.co.z for v in vs)))
    L = ["# ScriptNet (Blender, Fabrik-Textur) " + ob.name, "mtllib %s.mtl" % ob.name, "o " + ob.name]
    for v in vs:
        L.append("v %.4f %.4f %.4f" % (v.co.x, -v.co.y, v.co.z))
    for p in me.polygons:
        zone = ZONES.get(mats[p.material_index])
        n = p.normal
        ax = 0 if abs(n.x) >= abs(n.y) and abs(n.x) >= abs(n.z) else (1 if abs(n.y) >= abs(n.z) else 2)
        for li in p.loop_indices:
            c = vs[me.loops[li].vertex_index].co - lo
            a, b = (c.y, c.z) if ax == 0 else ((c.x, c.z) if ax == 1 else (c.x, c.y))
            if zone:
                u = zone[0][0] + MARGIN + min(a * DENS, T - 2 * MARGIN)
                w = zone[0][1] + MARGIN + min(b * DENS, T - 2 * MARGIN)
            else:
                u, w = 0.5, 0.5
            L.append("vt %.5f %.5f" % (u, w))
            nn = normals[li] if normals else n
            L.append("vn %.4f %.4f %.4f" % (nn.x, -nn.y, nn.z))
    names = []
    groups, sf_done = [], False
    for i, mt in enumerate(mats):
        if mt.startswith("PV_"):
            continue
        if mt in ZONES:
            if not sf_done:
                groups.append(("SF_Factory", [j for j, x in enumerate(mats) if x in ZONES]))
                sf_done = True
        else:
            groups.append((mt, [i]))
    for name, idx in groups:
        if not idx:
            continue
        names.append(name)
        L += ["usemtl " + name, "g " + name]
        for p in me.polygons:
            if p.material_index in idx:
                L.append("f " + " ".join("%d/%d/%d" % (me.loops[li].vertex_index + 1, li + 1, li + 1) for li in reversed(list(p.loop_indices))))
    open(os.path.join(OUT, ob.name + ".obj"), "w").write("\n".join(L) + "\n")
    open(os.path.join(OUT, ob.name + ".mtl"), "w").write("".join("newmtl %s\nKd 0.5 0.5 0.5\n\n" % m for m in names))



P, S, G, D, C, K = "SF_Primary", "SF_Secondary", "SF_GreyMetal", "SF_DarkSteel", "SF_Chrome", "SF_DarkPlastic"


def feet(m, x0, x1, y0, y1, w=9.0, h=2.6):
    """vier Fussbloecke unter einem Sockel"""
    for xa, xb in ((x0, x0 + w), (x1 - w, x1)):
        for ya, yb in ((y0, y0 + w), (y1 - w, y1)):
            m.box(G, xa, xb, ya, yb, 0, h, 0.4)


def zpoly(m, mat, pts, z0, z1, r=0.12):
    """Vieleck in der x-y-Ebene (Punkte (x, y)), von z0 bis z1 ausgezogen"""
    part = bmesh.new()
    a = [part.verts.new((x, y, z0)) for (x, y) in pts]
    b = [part.verts.new((x, y, z1)) for (x, y) in pts]
    n = len(pts)
    part.faces.new(a)
    part.faces.new(list(reversed(b)))
    for i in range(n):
        part.faces.new((a[i], b[i], b[(i + 1) % n], a[(i + 1) % n]))
    bmesh.ops.recalc_face_normals(part, faces=list(part.faces))
    if r > 0.02:
        bmesh.ops.bevel(part, geom=list(part.edges), offset=min(r, (z1 - z0) * 0.45), segments=2, profile=0.5, affect='EDGES')
    m._add(part, mat)


def zocta(x0, x1, y0, y1, c):
    return [(x0 + c, y0), (x1 - c, y0), (x1, y0 + c), (x1, y1 - c), (x1 - c, y1), (x0 + c, y1), (x0, y1 - c), (x0, y0 + c)]


def corner_clips(m, mat, x0, x1, y0, y1, z0, z1, s=2.6):
    """dreieckige Eck-Klammern um ein Feld in der x-y-Ebene"""
    for (cx, cy, dx, dy) in ((x0, y0, 1, 1), (x1, y0, -1, 1), (x1, y1, -1, -1), (x0, y1, 1, -1)):
        pts = [(cx, cy), (cx + dx * s, cy), (cx, cy + dy * s)]
        if dx * dy < 0:
            pts = pts[::-1]
        zpoly(m, mat, pts, z0, z1, 0.06)


def screw(m, x, y, z, rad=0.55, h=0.3):
    m.cyl(C, x, y, z, z + h, rad, 0.0, 6)


def socket_f(m, x, y, z, k=1.0):
    m.cyl(G, x, y, z, z + 1.6 * k, 5.2 * k, 0.3 * k)
    m.cyl(D, x, y, z + 1.6 * k, z + 3.8 * k, 3.9 * k, 0.3 * k)
    m.cyl("SN_Red", x, y, z + 3.2 * k, z + 4.0 * k, 4.4 * k, 0.2 * k)
    m.cyl("SN_Bay", x, y, z + 3.8 * k, z + 4.4 * k, 2.4 * k, 0.0)


def monitor_f(m, cx, cy, yaw, w, h, z0):
    a = math.radians(yaw)
    fx, fy = math.cos(a), math.sin(a)
    def slab(mat, d0, d1, ww, za, zb, r, side=0.0):
        # side: Versatz quer zur Blickrichtung (entlang der Bildschirmbreite)
        mx = cx + fx * (d0 + d1) / 2 - fy * side
        my = cy + fy * (d0 + d1) / 2 + fx * side
        m.box(mat, mx - (d1 - d0) / 2, mx + (d1 - d0) / 2, my - ww / 2, my + ww / 2, za, zb, r, yaw)
    slab(K, -1.6, 1.4, w, z0, z0 + h, 0.45)
    slab("SN_Screen", 1.4, 1.55, w - 2.6, z0 + 1.5, z0 + h - 1.5, 0.0)
    for sd in (-(w / 2 - 2.2), w / 2 - 2.2):                         # Eck-Klammern wie bei den Tripo-Vorbildern
        slab(P, -1.9, 1.7, 4.8, z0 - 0.3, z0 + 3.2, 0.3, sd)
        slab(P, -1.9, 1.7, 4.8, z0 + h - 3.2, z0 + h + 0.3, 0.3, sd)
    slab(S, -3.6, -1.6, w * 0.45, z0 + h * 0.25, z0 + h * 0.75, 0.5)
    for i in range(5):
        slab("SN_Bay", -3.85, -3.6, w * 0.32, z0 + h * 0.34 + i * 3.2, z0 + h * 0.34 + i * 3.2 + 1.4, 0.0)
    slab(G, -4.8, -3.4, 5.0, 77.0, z0 + h * 0.5, 0.4)
    slab(D, -11.0, 7.0, 24.0, 76.0, 77.3, 0.45)
    slab("SN_LedGreen", 1.4, 1.62, 1.2, z0 + 0.55, z0 + 0.95, 0.0)


def rack():
    """Hardware-Gehaeuse. Masse wie bisher: Front x=36, 8 Einschuebe ab z=173 alle 22.3, Buchse hinten (-45.4, 0, 175)"""
    m = Model("SM_SN_F_Rack")
    m.box(D, -45, 43, -41, 41, 2.5, 7, 0.6)
    for x0, x1 in ((-45, -33), (31, 43)):
        for y0, y1 in ((-41, -29), (29, 41)):
            m.box(G, x0, x1, y0, y1, 0, 3.2, 0.5)
    m.box(D, -43, 35.6, -39, 39, 7, 189, 0.4)
    for x0, x1 in ((-45, -40.6), (37.2, 41.6)):
        for y0, y1 in ((-41, -36.8), (36.8, 41)):
            m.box(G, x0, x1, y0, y1, 6.5, 190, 0.5)                  # Eckpfosten
    for s in (1, -1):
        y0, y1 = (39, 40.5) if s > 0 else (-40.5, -39)
        m.box(P, -39.6, 36.4, y0, y1, 12, 184, 0.5)                  # Seitenwand (umfaerbbar)
        yo0, yo1 = (40.5, 40.8) if s > 0 else (-40.8, -40.5)
        for z in range(32, 168, 9):
            m.box("SN_Bay", -30, 6, yo0, yo1, z, z + 3.2, 0.0)       # Lueftungsschlitze
        m.box(S, 12, 32, yo0, yo1, 140, 176, 0.0)                    # Typenschild-Feld
        yh0, yh1 = (40.5, 42.4) if s > 0 else (-42.4, -40.5)
        for z in (82, 118):
            m.box(G, 19, 23, yh0, yh1, z, z + 3, 0.3)                # Griffhalter
        ys0, ys1 = (41.4, 42.6) if s > 0 else (-42.6, -41.4)
        m.box(C, 19.8, 22.2, ys0, ys1, 80, 123, 0.5)                 # Griff
    m.box(S, -45, 43, -41, 41, 189, 194, 0.9)                        # Deckel
    for y in range(-30, 31, 6):
        m.box("SN_Bay", -34, 8, y - 1.3, y + 1.3, 193.9, 194.15, 0.0)
    m.box(P, 14, 40, -38, 38, 193.9, 194.2, 0.0)
    for y0, y1 in ((-40, -28.5), (28.5, 40)):
        m.box(S, 35.5, 41.5, y0, y1, 7, 189, 0.5)                    # Frontrahmen
    m.box(S, 35.5, 41.5, -28.5, 28.5, 184.6, 189, 0.3)
    m.box(S, 35.5, 41.5, -28.5, 28.5, 7, 10.2, 0.3)
    m.box(P, 41.4, 41.8, -27, 27, 185.6, 187.8, 0.0)
    for y0, y1 in ((-29.4, -28.5), (28.5, 29.4)):
        m.box(C, 41.5, 42.0, y0, y1, 11, 184, 0.0)                   # Fuehrungsschienen
    for i in range(8):
        z = 173.0 - 22.3 * i
        m.box("SN_Bay", 35.8, 36.4, -27.5, 27.5, z - 9.6, z + 9.6, 0.0)
        m.box(G, 35.5, 41.5, -28.5, 28.5, z - 11.6, z - 10.2, 0.3)
        m.box("SN_LedGreen", 41.4, 41.8, -37.2, -36.0, z + 5.0, z + 6.2, 0.0)
        for yy in (-38.6, -31.4, 31.4, 38.6):
            m.cyl(C, yy, z - 4, 41.4, 41.9, 0.7, 0.0, 10, "x")       # Schrauben am Rahmen
    m.box(K, -45.2, -42.8, -9, 9, 14, 164, 0.6)                      # Kabelschacht
    m.box(G, -45.4, -43.2, -8, 8, 167, 183, 0.4)                     # Buchsenplatte
    for y in (-24, 24):
        for z in (62, 122):                                          # Luefter
            m.cyl(G, y, z, -44.4, -42.8, 12.5, 0.4, 28, "x")
            m.cyl("SN_Bay", y, z, -44.8, -44.3, 10.6, 0.0, 28, "x")
            m.cyl(D, y, z, -45.2, -44.6, 3.2, 0.3, 16, "x")
            m.box(D, -45.1, -44.7, y - 0.5, y + 0.5, z - 10.4, z + 10.4, 0.0)
            m.box(D, -45.1, -44.7, y - 10.4, y + 10.4, z - 0.5, z + 0.5, 0.0)
    return m


def computer():
    m = Model("SM_SN_F_Computer")
    m.box(D, -40, 40, -90, 90, 72.5, 76, 0.7)                       # Tischplatte
    m.box(P, 39.75, 40.25, -80, 80, 73.6, 74.3, 0.0)
    for x0, x1 in ((-40.5, -33), (33, 40.5)):                        # Eck-Klammern an der Platte
        for y0, y1 in ((-90.5, -83), (83, 90.5)):
            m.box(P, x0, x1, y0, y1, 72.0, 76.5, 0.5)
            m.cyl(C, (x0 + x1) / 2, (y0 + y1) / 2, 76.5, 76.9, 1.1, 0.0, 10)
    for y0, y1 in ((-90, -86.5), (86.5, 90)):
        m.box(S, -38, 37, y0, y1, 2.5, 72.5, 0.5)                   # Wangen
        m.box(G, -40, 39, y0 - 0.5, y1 + 0.5, 0, 3.2, 0.5)          # Fussleiste
    for y0, y1 in ((-90.4, -90), (90, 90.4)):
        m.box(P, -30, 29, y0, y1, 12, 62, 0.0)                      # Farbfeld aussen (umfaerbbar)
        yb0, yb1 = (y0 - 0.3, y0) if y0 < 0 else (y1, y1 + 0.3)
        for z in range(18, 58, 6):
            m.box("SN_Bay", -22, 2, yb0, yb1, z, z + 2.2, 0.0)       # Lueftungsschlitze im Farbfeld
        for (x, z) in ((-33.5, 8), (32.5, 8), (-33.5, 66), (32.5, 66)):
            m.box(C, x - 0.8, x + 0.8, yb0, yb1, z - 0.8, z + 0.8, 0.2)   # Schrauben
    m.box(S, -38, -36, -86.5, 86.5, 22, 72.5, 0.3)                  # Rueckwand
    m.box(G, -36, 36, -86.5, 86.5, 66, 72.5, 0.3)                   # Traverse unter der Platte
    m.box(D, -35.5, -29, -44, 44, 58, 65, 0.6)                      # Kabelkanal
    m.box(P, -29.2, -28.8, -40, 40, 60.5, 62.5, 0.0)
    m.box(S, -34, 36, 46, 86.5, 3, 72.5, 0.6)                       # Schubladenblock
    for z in (8, 29.5, 51):
        m.box(D, 35.6, 36.6, 49, 83.5, z, z + 19, 0.35)
        m.box(G, 36.4, 38.2, 58, 60, z + 13.6, z + 16.4, 0.3)
        m.box(G, 36.4, 38.2, 72.5, 74.5, z + 13.6, z + 16.4, 0.3)
        m.box(C, 37.6, 38.6, 57, 75.5, z + 14.3, z + 15.7, 0.4)     # Griff
        m.box(P, 36.5, 36.8, 50.5, 55, z + 1.5, z + 3.2, 0.0)       # Markierung
    m.box(S, -30, 30, -84.5, -62, 3, 62, 1.0)                       # Tower
    m.box(G, -29, 29, -83.5, -63, 0.5, 3, 0.3)
    m.box(D, 29.8, 30.6, -82.5, -64, 6, 59, 0.3)
    for z in range(10, 42, 3):
        m.box("SN_Bay", 30.5, 30.9, -80, -66.5, z, z + 1.4, 0.0)
    m.box("SN_LedGreen", 30.6, 31.0, -74.2, -72.3, 51.5, 53.4, 0.0)
    m.box(C, 30.6, 31.1, -79.5, -76.5, 50.8, 54.2, 0.4)
    m.box("SN_LedBlue", 30.6, 30.9, -82.0, -81.5, 8, 57, 0.0)
    m.box(P, 30.6, 30.95, -70.5, -65, 44.5, 57, 0.0)                # Farbfeld Front
    m.box(P, -20, 20, -62, -61.6, 12, 54, 0.0)                      # Farbfeld Tower innen
    for z in range(18, 50, 6):
        m.box("SN_Bay", -14, 10, -61.6, -61.3, z, z + 2.2, 0.0)
    for x in (-18, 18):                                              # Tragegriff oben
        m.box(G, x - 1.5, x + 1.5, -75.5, -71, 62, 65.5, 0.4)
    m.box(C, -19.5, 19.5, -74.6, -71.9, 64.6, 66.6, 0.6)
    m.box(G, -31.2, -29.6, -78, -68, 44, 54, 0.4)                   # Anschlussfeld
    monitor_f(m, -19, 0, 0, 66, 44, 96)
    monitor_f(m, -4.5, 61.5, -30, 60, 44, 96)
    monitor_f(m, -4.5, -61.5, 30, 60, 44, 96)
    m.box(K, 9, 27, -23, 23, 76, 77.3, 0.35)                        # Tastatur
    m.box(P, 8.6, 9.2, -23.3, 23.3, 76, 77.5, 0.1)
    for row in range(5):
        x = 10.4 + row * 3.1
        for col in range(14):
            y = -21.4 + col * 3.1
            if row == 4 and 4 <= col <= 9:
                continue
            m.box("SN_Key", x, x + 2.6, y, y + 2.6, 77.3, 78.2, 0.25)
    m.box("SN_Key", 22.8, 25.4, -9.0, 9.2, 77.3, 78.2, 0.25)
    m.box(K, 9, 29, 29, 51, 76, 76.25, 0.1)
    m.box(D, 14.5, 24.5, 37, 43, 76.25, 79.2, 1.3)
    m.box("SN_LedBlue", 22.5, 23.5, 39.6, 40.4, 79.0, 79.3, 0.0)
    return m


def console():
    m = Model("SM_SN_F_Console")
    t = 24.9
    m.prism(S, [(-46, 4), (46, 4), (46, 66.7), (-33, 103.3), (-46, 103.3)], -90, 90, 1.0)
    m.box(G, -44.5, 44.5, -88.5, 88.5, 1.5, 4.5, 0.5)
    feet(m, -44.5, 44.5, -88.5, 88.5, 12.0)
    cx, cz = 7.2 - 0.421 * 0.7, 86.3 - 0.907 * 0.7
    m.box(D, cx - 40.5, cx + 40.5, -86, 86, cz - 0.7, cz + 0.7, 0.3, 0.0, t)       # Bedienflaeche
    fx, fz = 7.2 + 0.907 * 41.6, 86.3 - 0.421 * 41.6
    m.box(P, fx - 0.5, fx + 0.5, -86, 86, fz - 0.6, fz + 0.5, 0.0, 0.0, t)
    for y0, y1 in ((-88.6, -86), (86, 88.6)):                                     # Seitenleisten der Bedienflaeche
        m.box(G, cx - 41.5, cx + 41.5, y0, y1, cz - 0.9, cz + 1.3, 0.3, 0.0, t)
    m.box(S, -46, -40, -90, 90, 103, 110, 0.8)                                    # Aufsatz hinten
    m.box(D, -40.2, -39.8, -84, 84, 104, 109, 0.0)
    for y in range(-78, 80, 13):
        m.box("SN_LedGreen", -39.9, -39.5, y, y + 3, 105.6, 106.8, 0.0)
    for y in (-87, 87):
        m.box(P, -46.4, -39.6, y - 3.4, y + 3.4, 102.6, 110.4, 0.5)               # Eck-Kappen am Aufsatz
    # Front: dunkles Feld, Farbfeld mit Lueftung, zwei Griffe, Sockelblende
    m.box(D, 45.7, 46.4, -72, 72, 14, 56, 0.3)
    m.box(P, 46.3, 46.7, -44, 44, 18, 44, 0.0)
    for y in range(-38, 36, 6):
        m.box("SN_Bay", 46.65, 46.9, y, y + 3.4, 22, 40, 0.0)
    for y in (-58, 58):
        for z in (24, 40):
            m.box(G, 46.4, 48.2, y - 1.2, y + 1.2, z - 1.4, z + 1.4, 0.3)
        m.box(C, 47.6, 48.8, y - 0.9, y + 0.9, 22, 42, 0.5)                       # Griff
    for y in (-66, 62):
        m.box("SN_LedGreen", 46.3, 46.7, y, y + 4, 49, 50.2, 0.0)
    m.box(D, 45.6, 46.3, -86, 86, 5, 10.5, 0.3)                                   # Sockelblende
    for y in range(-80, 81, 20):
        m.cyl(C, y, 7.7, 46.3, 46.6, 0.8, 0.0, 6, "x")
    # Seitenwangen: Farbfeld, das der Pultform folgt, mit Schlitzen und Schrauben
    for (y0, y1, yo0, yo1) in ((90, 90.5, 90.5, 90.8), (-90.5, -90, -90.8, -90.5)):
        m.prism(P, [(-38, 10), (40, 10), (40, 60), (-28, 91), (-38, 91)], y0, y1, 0.0)
        for z in range(18, 54, 7):
            m.box("SN_Bay", -26, 6, yo0, yo1, z, z + 2.6, 0.0)
        for (x, z) in ((-42, 8), (43, 8), (43, 63), (-42, 98)):
            m.box(C, x - 0.8, x + 0.8, yo0 - 0.0, yo1, z - 0.8, z + 0.8, 0.2)
    m.box(G, -47.2, -45.6, -8, 8, 32, 48, 0.4)                                    # Buchsenplatte
    m.box(K, -46.6, -45.8, -30, 30, 60, 96, 0.4)                                  # Wartungsklappe hinten
    for y in (-26, 26):
        m.box(C, -47.0, -46.5, y - 1.2, y + 1.2, 76, 80, 0.2)
    return m


def console_wall():
    m = Model("SM_SN_F_ConsoleWall")
    m.box(G, -6.0, 6.0, -57.0, 57.0, 0.0, 6.0, 0.6)
    m.box(S, -5.0, 4.0, -56.0, 56.0, 5.0, 187.0, 1.0)
    m.box(D, 3.5, 5.0, -52.0, 52.0, 11.0, 173.0, 0.3)                             # Bedienflaeche
    for y0, y1 in ((-55.5, -53.0), (53.0, 55.5)):
        m.box(G, 3.5, 5.6, y0, y1, 9.0, 175.0, 0.3)
        for z in range(20, 170, 30):
            m.cyl(C, (y0 + y1) / 2, z, 5.5, 5.9, 0.7, 0.0, 6, "x")
        for z in (9, 172):                                                        # Eck-Kappen
            m.box(P, 3.4, 6.0, y0 - 0.4, y1 + 0.4, z - 1.5, z + 4.5, 0.4)
    m.box(P, 4.9, 5.4, -52, 52, 174.2, 174.9, 0.0)
    m.box(D, 3.9, 4.5, -52, 52, 176.5, 185, 0.3)                                  # Kopfleiste
    m.box(P, 4.4, 4.75, -26, 50, 178, 183.5, 0.0)
    for y in range(-20, 46, 6):
        m.box("SN_Bay", 4.7, 4.9, y, y + 3.2, 179, 182.5, 0.0)
    for y in (-46, -40, -34):
        m.box("SN_LedGreen", 4.4, 4.85, y, y + 3.5, 179.5, 181.0, 0.0)
    for y in (-30, 0, 30):                                                        # Kabelverschraubungen unten vorn
        m.cyl(G, y, 3.0, 6.0, 7.4, 1.9, 0.2, 12, "x")
        m.cyl(K, y, 3.0, 7.4, 8.2, 1.2, 0.1, 10, "x")
    m.box(G, -6.2, -4.5, -8.0, 8.0, 142.0, 158.0, 0.5)
    return m


def base_f(m, h, top=3.0, hy=None):
    """achteckige Bodenplatte mit vier Sechskantschrauben"""
    hy = h if hy is None else hy
    zpoly(m, G, zocta(-h, h, -hy, hy, min(h, hy) * 0.3), 0, top, 0.4)
    for (x, y) in ((-h + 3.2, -hy + 3.2), (h - 3.2, -hy + 3.2), (h - 3.2, hy - 3.2), (-h + 3.2, hy - 3.2)):
        screw(m, x, y, top, 1.2, 0.6)


def mast_f(m, z0, z1, r, band=None):
    """Mast mit Flanschen unten und oben und einem Farbring"""
    m.cyl(G, 0, 0, z0, z1, r, 0.3)
    m.cyl(G, 0, 0, z0, z0 + 2.2, r + 1.3, 0.4, 20)
    m.cyl(G, 0, 0, z1 - 2.2, z1, r + 1.3, 0.4, 20)
    if band is not None:
        m.cyl(P, 0, 0, band, band + 10, r + 0.4, 0.2)
        m.cyl(D, 0, 0, band - 1.2, band, r + 0.7, 0.2)
        m.cyl(D, 0, 0, band + 10, band + 11.2, r + 0.7, 0.2)


def box_f(m, h, z0, z1, mat=None):
    """Geraetekasten mit abgeschraegten Ecken"""
    zpoly(m, mat or S, zocta(-h, h, -h, h, h * 0.2), z0, z1, 0.8)


def big_screen():
    m = Model("SM_SN_F_BigScreen")
    gpoly(m, K, octa(-148, 148, 67, 238, 5), -4, 3.6, 0.5)                        # Rahmen mit schraegen Ecken
    m.box("SN_Screen", 3.6, 3.8, -143.5, 143.5, 72, 233, 0.0)
    for (y, z, dy, dz) in ((-148.4, 66.6, 1, 1), (148.4, 66.6, -1, 1), (148.4, 238.4, -1, -1), (-148.4, 238.4, 1, -1)):
        pts = [(y, z), (y + dy * 12, z), (y, z + dz * 12)]
        gpoly(m, P, pts if dy * dz > 0 else pts[::-1], 3.5, 4.3, 0.08)             # Eck-Klammern
    m.box(P, 3.6, 3.95, -120, 120, 69.2, 69.9, 0.0)
    m.box("SN_LedGreen", 3.6, 3.95, 126, 128, 68.6, 69.6, 0.0)
    for i in range(3):
        m.box("SN_Key", 3.6, 4.0, 108 + i * 5, 111.5 + i * 5, 68.6, 70.4, 0.1)    # Tasten
    # Rueckseite: Technikkasten, Rippen, Farbfelder, zwei Griffe
    gpoly(m, S, octa(-62, 62, 108, 204, 6), -10, -4, 0.6)
    for z in range(120, 196, 7):
        m.box("SN_Bay", -10.3, -10, -50, 50, z, z + 2.2, 0.0)
    for y in (-118, 118):
        gpoly(m, P, octa(y - 26, y + 26, 92, 222, 5), -4.5, -4.0, 0.0)
        for i in range(8):
            m.box(G, -5.6, -4.5, y - 22 + i * 6, y - 20.5 + i * 6, 100, 214, 0.0)  # Kuehlrippen
    for y in (-80, 80):
        for z in (214, 228):
            m.box(G, -6.2, -4.0, y - 1.5, y + 1.5, z - 1.5, z + 1.5, 0.3)
        m.box(C, -7.2, -5.8, y - 1.0, y + 1.0, 212, 230, 0.5)                     # Griff
    # Standbeine mit Farbring, Fuesse mit Schrauben
    for y in (-100, 100):
        m.box(G, -4.5, 1.5, y - 4, y + 4, 3, 67.5, 0.5)
        m.box(P, -5.0, 2.0, y - 4.6, y + 4.6, 24, 32, 0.3)
        m.box(D, -5.2, 2.2, y - 4.8, y + 4.8, 22.6, 24, 0.2)
        m.box(D, -5.2, 2.2, y - 4.8, y + 4.8, 32, 33.4, 0.2)
        zpoly(m, S, zocta(-34, 34, y - 11, y + 11, 4), 1.2, 3.6, 0.5)
        for x in (-29, 29):
            m.box(G, x - 5, x + 5, y - 11, y + 11, 0, 2.2, 0.4)
            screw(m, x, y, 3.6, 1.2, 0.5)
        m.box(G, -9, -4, y - 2.2, y + 2.2, 3.6, 30, 0.4, 0.0, -14)                # Strebe nach hinten
    m.box(G, -11.2, -9.6, -8, 8, 150, 166, 0.4)
    return m


def adapter():
    m = Model("SM_SN_F_Adapter")
    zpoly(m, G, zocta(-18, 18, -16, 16, 4), 0, 2.5, 0.4)
    for (x, y) in ((-15.4, -13.4), (-15.4, 13.4), (15.4, -13.4), (15.4, 13.4)):
        screw(m, x, y, 2.5, 0.9, 0.45)
    zpoly(m, P, zocta(-15.5, 15.5, -13.5, 13.5, 3), 2.5, 22.2, 0.8)               # Gehaeuse in Hauptfarbe
    zpoly(m, D, zocta(-12.5, 12.5, -10.5, 10.5, 2), 22.0, 22.6, 0.15)             # Deckelplatte
    for y0, y1 in ((-13.9, -13.5), (13.5, 13.9)):
        for i in range(7):
            m.box(G, -9.6 + i * 3.0, -8.4 + i * 3.0, y0, y1, 5, 19.5, 0.0)        # Kuehlrippen
    m.box(D, 15.3, 15.6, -10.3, 10.3, 4.2, 17.8, 0.0)
    m.box("SN_Screen", 15.5, 15.75, -9.5, 9.5, 5.5, 16.5, 0.0)
    m.box(S, 15.5, 15.85, -10, 10, 18.6, 19.2, 0.0)
    m.box("SN_LedGreen", 15.5, 15.9, 8.2, 9.5, 20.0, 20.9, 0.0)
    socket_f(m, 0, 0, 22.2, 0.72)
    return m


def pole():
    m = Model("SM_SN_F_Pole")
    base_f(m, 15)
    zpoly(m, S, zocta(-10, 10, -10, 10, 2.5), 3, 8, 0.6)
    mast_f(m, 8, 180, 3.6, 36)
    for z in (95, 150):
        m.cyl(G, 0, 0, z, z + 1.8, 4.5, 0.3, 20)                     # Zwischenflansche
    zpoly(m, P, zocta(-9, 9, -9, 9, 2.2), 180, 195.6, 0.8)           # Kopf in Hauptfarbe
    zpoly(m, S, zocta(-9.3, 9.3, -9.3, 9.3, 2.3), 183.2, 184.2, 0.0)
    zpoly(m, D, zocta(-7.5, 7.5, -7.5, 7.5, 1.8), 195.4, 196.0, 0.1)
    for (x, y) in ((9.1, 0), (-9.1, 0), (0, 9.1), (0, -9.1)):
        m.box("SN_LedBlue", x - 0.5, x + 0.5, y - 0.5, y + 0.5, 189, 191.6, 0.0)
        m.box(D, x - 0.9 if y else x - 0.4, x + 0.9 if y else x + 0.4, y - 0.4 if y else y - 0.9, y + 0.4 if y else y + 0.9, 186.2, 187.6, 0.1)
    socket_f(m, 0, 0, 195.6)
    return m


def antenna():
    m = Model("SM_SN_F_Antenna")
    base_f(m, 28, 5.0)
    box_f(m, 16, 5, 100)
    zpoly(m, D, zocta(-16.6, 16.6, -16.6, 16.6, 3.4), 99, 102.5, 0.5)               # Deckel
    for y0, y1 in ((-16.4, -16), (16, 16.4)):
        m.box(P, -11, 11, y0, y1, 12, 94, 0.0)                                      # Farbfelder seitlich
        yo0, yo1 = (y0 - 0.25, y0) if y0 < 0 else (y1, y1 + 0.25)
        for z in range(20, 60, 6):
            m.box("SN_Bay", -8, 8, yo0, yo1, z, z + 2.4, 0.0)
    m.box(D, 15.8, 16.1, -12.5, 12.5, 70, 98, 0.0)
    m.box("SN_Screen", 16, 16.25, -11, 11, 72, 96, 0.0)
    m.box(P, 16, 16.35, -12.5, 12.5, 64.6, 65.3, 0.0)
    m.box("SN_LedGreen", 16, 16.4, 9.6, 11, 66.6, 67.6, 0.0)
    for z in range(14, 54, 5):
        m.box("SN_Bay", 16, 16.3, -11, 11, z, z + 1.8, 0.0)
    for y in (-10.5, 10.5):
        m.box(C, 16.3, 17.4, y - 0.7, y + 0.7, 16, 50, 0.4)                         # Griffe
    m.box(G, -17.6, -15.6, -8, 8, 52, 68, 0.4)
    mast_f(m, 102, 350, 4.5, 196)
    for z in (150, 280):
        m.cyl(G, 0, 0, z, z + 2, 5.6, 0.3, 20)
    # Querausleger mit zwei kurzen Staeben
    m.box(G, -1.6, 1.6, -22, 22, 300, 303.2, 0.5)
    for y in (-20, 20):
        m.cyl(D, 0, y, 303, 306, 2.2, 0.3, 14)
        m.cyl(C, 0, y, 306, 330, 0.9, 0.2, 10)
        m.cyl("SN_LedBlue", 0, y, 330, 332.5, 1.3, 0.3, 10)
    m.cyl(D, 0, 0, 340, 372, 9, 1.2)
    m.cyl(P, 0, 0, 344, 347, 9.25, 0.0)
    m.cyl("SN_LedBlue", 0, 0, 352, 353, 9.15, 0.0)
    for k in range(8):                                                             # Kuehlrippen am Kopf
        a = 2 * math.pi * k / 8
        x, y = 9.0 * math.cos(a), 9.0 * math.sin(a)
        m.box(G, x - 0.7, x + 0.7, y - 0.35, y + 0.35, 356, 369, 0.1, math.degrees(a))
    for k in range(3):
        a = 2 * math.pi * k / 3
        x, y = 6 * math.cos(a), 6 * math.sin(a)
        m.cyl(C, x, y, 372, 397, 1.1, 0.2, 12)
        m.cyl("SN_LedBlue", x, y, 397, 400, 1.6, 0.4, 12)
    return m


def signal():
    m = Model("SM_SN_F_Signal")
    m.cyl("SN_Lamp", 0, 0, 186, 206, 7.5, 0.3, 28, "z", 5.5)        # Leuchte zuerst (Platz 0 wird eingefaerbt)
    base_f(m, 18)
    box_f(m, 15, 3, 22)
    m.box(P, 15, 15.35, -10, 10, 8, 18.1, 0.0)
    for y in range(-8, 8, 4):
        m.box("SN_Bay", 15.3, 15.55, y, y + 2.2, 10, 16, 0.0)
    m.box(G, -16.6, -14.6, -8, 8, 6, 20, 0.4)
    mast_f(m, 22, 178, 3.2, 60)
    m.cyl(G, 0, 0, 120, 121.8, 4.2, 0.3, 20)
    m.cyl(D, 0, 0, 178, 186, 9, 1.0)
    m.cyl(P, 0, 0, 180, 182, 9.2, 0.0)
    m.cyl(C, 0, 0, 185.4, 186.6, 8.2, 0.2)
    for k in range(6):                                               # Schutzkorb um die Leuchte
        a = 2 * math.pi * k / 6
        x, y = 8.4 * math.cos(a), 8.4 * math.sin(a)
        m.box(C, x - 0.35, x + 0.35, y - 0.35, y + 0.35, 186, 201, 0.15, math.degrees(a))
    for k in range(24):
        a = 2 * math.pi * k / 24
        x, y = 8.4 * math.cos(a), 8.4 * math.sin(a)
        m.box(C, x - 0.3, x + 0.3, y - 1.15, y + 1.15, 200.4, 201.2, 0.0, math.degrees(a))
    return m


def scanner():
    m = Model("SM_SN_F_Scanner")
    base_f(m, 26)
    box_f(m, 22, 3, 24)
    m.box(P, 22, 22.35, -14, 14, 9, 20.1, 0.0)
    for y in range(-11, 10, 5):
        m.box("SN_Bay", 22.3, 22.55, y, y + 2.6, 11, 18, 0.0)
    m.box(G, -23.6, -21.6, -8, 8, 7, 21, 0.4)
    mast_f(m, 24, 118, 4, 50)
    m.cyl(D, 0, 0, 114, 122, 7, 0.8)
    m.box(G, -8, 8, -6, 6, 119, 124, 0.6)                           # Gelenkblock
    gpoly(m, P, octa(-15, 15, 122, 148, 3.2), -22, 28, 0.8)          # Kamerakopf in Hauptfarbe
    gpoly(m, D, octa(-13.5, 13.5, 123.5, 146.5, 2.8), -25, -22, 0.4)  # Rueckdeckel
    for i in range(5):
        m.box(G, -18 + i * 5, -16.4 + i * 5, -12, 12, 148, 150.4, 0.1)   # Kuehlrippen oben
    m.box(D, 20, 40, -16.5, 16.5, 146.5, 149.5, 0.8)                 # Blende
    for y0, y1 in ((-16.6, -15.0), (15.0, 16.6)):
        m.box(D, 28, 39, y0, y1, 136, 147, 0.4)                      # Blendenwangen
    m.cyl(D, 0, 135, 27.6, 28.8, 12.2, 0.3, 32, "x")
    m.cyl(C, 0, 135, 28.2, 30.2, 10.5, 0.5, 32, "x")
    m.cyl("SN_Screen", 0, 135, 30.0, 30.6, 8.6, 0.2, 32, "x")
    m.cyl(D, 0, 135, 30.5, 30.8, 2.6, 0.0, 16, "x")
    m.box("SN_LedBlue", 28, 28.5, -13, -11.6, 143.5, 144.6, 0.0)
    for y0, y1 in ((15, 15.3), (-15.3, -15)):
        m.box(S, -18, 22, y0, y1, 126.5, 131, 0.0)
        for x in (-19.5, 24):
            m.box(C, x - 0.7, x + 0.7, y0, y1 + (0.15 if y0 > 0 else 0) - (0.15 if y0 < 0 else 0), 139, 140.4, 0.0)
    return m


def router():
    m = Model("SM_SN_F_Router")
    zpoly(m, G, zocta(-15, 15, -21, 21, 3), 0, 1.4, 0.3)
    m.box(S, -13, 13, -19, 19, 1.4, 12.5, 1.0)
    zpoly(m, P, zocta(-13.4, 13.4, -19.4, 19.4, 2.4), 12.0, 13.6, 0.4)           # Deckel in Hauptfarbe
    for y in range(-15, 16, 5):
        m.box("SN_Bay", -8, 8, y - 0.9, y + 0.9, 13.5, 13.75, 0.0)
    for (x, y) in ((-11, -17), (11, -17), (11, 17), (-11, 17)):
        screw(m, x, y, 13.6, 0.7, 0.3)
    m.box(D, 12.9, 13.15, -15, 15, 2.6, 9.0, 0.0)
    for i in range(6):
        y = -13.5 + i * 4.6
        m.box("SN_Bay", 13.1, 13.35, y, y + 3.6, 3.2, 6.4, 0.0)
        m.box(C, 13.1, 13.3, y + 0.5, y + 3.1, 3.2, 3.6, 0.0)
        m.box("SN_LedGreen" if i % 2 == 0 else "SN_LedBlue", 13.1, 13.4, y + 1.2, y + 2.4, 7.4, 8.0, 0.0)
    for y0, y1 in ((-21, -19), (19, 21)):                                        # Haltewinkel mit Langloch
        m.box(G, 9, 13.3, y0, y1, 1.4, 11.5, 0.3)
        m.box("SN_Bay", 13.25, 13.45, y0 + 0.6, y1 - 0.6, 4, 9, 0.0)
    for y0, y1 in ((-19.3, -19), (19, 19.3)):
        for i in range(6):
            m.box(G, -10 + i * 3, -8.8 + i * 3, y0, y1, 3, 10.5, 0.0)            # Rippen seitlich
    for y in (-9.5, 9.5):
        m.box(G, -14.2, -12.6, y - 5.5, y + 5.5, 2.2, 11.6, 0.4)
    return m


def speaker():
    m = Model("SM_SN_F_Speaker")
    base_f(m, 18)
    box_f(m, 14, 3, 20)
    m.box(P, 14, 14.35, -9, 9, 8, 16.3, 0.0)
    for y in range(-7, 7, 4):
        m.box("SN_Bay", 14.3, 14.55, y, y + 2.2, 9.5, 15, 0.0)
    m.box(G, -15.6, -13.6, -7, 7, 5, 17, 0.4)
    mast_f(m, 20, 124, 3.6, 52)
    m.cyl(D, 0, 0, 120, 128, 6.5, 0.8)
    # Buegel: zwei Arme links und rechts vom Trichter
    m.box(G, -5, 5, -12.6, 12.6, 126, 130, 0.8)
    for y0, y1 in ((-12.8, -10.6), (10.6, 12.8)):
        m.box(G, -3.5, 3.5, y0, y1, 128, 149, 0.6)
    m.cyl(D, 0, 146, -20, -6, 9.5, 0.8, 32, "x")                     # Treiber
    m.cyl(P, 0, 146, -22, -19.5, 7.2, 0.5, 24, "x")
    for i in range(4):
        m.cyl(G, 0, 146, -17.5 + i * 3, -16.3 + i * 3, 10.1, 0.1, 28, "x")   # Kuehlringe
    m.cyl(P, 0, 146, -6, 20, 9.5, 0.4, 36, "x", 0.0, 19.0)           # Trichter in Hauptfarbe
    m.cyl(C, 0, 146, 19.4, 21.2, 19.8, 0.4, 36, "x")
    m.cyl("SN_Bay", 0, 146, 20.6, 21.5, 17.4, 0.0, 36, "x")
    m.cyl(D, 0, 146, 21.0, 24.5, 5.0, 0.5, 24, "x", 0.0, 2.2)        # Kegel in der Mitte
    for k in range(3):                                               # Stege zum Kegel
        a = math.pi / 2 + 2 * math.pi * k / 3
        gbox(m, C, 0.5, 15.5, 0.9, Matrix.Translation(Vector((21.7, 0, 146))) @ Matrix.Rotation(a, 4, 'X')
             @ Matrix.Translation(Vector((0, 9.6, 0))))
    return m


def micro():
    m = Model("SM_SN_F_Micro")
    base_f(m, 16)
    box_f(m, 12, 3, 18)
    m.box(G, -13.6, -11.6, -7, 7, 5, 16, 0.4)
    mast_f(m, 18, 92, 3.4, 44)
    m.box(G, -6, 6, -8, 8, 88.5, 91, 0.6)                            # Traeger unter dem Kasten
    gpoly(m, P, octa(-19, 19, 90, 138, 2.6), -9, 9, 0.8)             # Steuerkasten in Hauptfarbe
    gpoly(m, D, octa(-19.6, 19.6, 89.4, 138.6, 3.0), 8.6, 10.2, 0.4)  # Frontrahmen
    m.box("SN_Screen", 10.1, 10.35, -15, 15, 112, 133, 0.0)
    m.box(S, 10.1, 10.4, -15, 15, 108.6, 109.2, 0.0)
    for i in range(4):
        y = -14 + i * 7.6
        m.box("SN_Key", 10.0, 10.9, y, y + 5.2, 99.5, 104.5, 0.3)
    m.box("SN_LedGreen", 10.1, 10.45, 12.6, 14.2, 94.0, 95.6, 0.0)
    m.box("SN_LedBlue", 10.1, 10.45, 9.6, 11.2, 94.0, 95.6, 0.0)
    for (y, z) in ((-17.6, 92), (17.6, 92), (-17.6, 136), (17.6, 136)):
        m.cyl(C, y, z, 10.2, 10.6, 0.8, 0.0, 6, "x")                 # Schrauben am Rahmen
    for z in range(96, 134, 6):
        m.box("SN_Bay", -6, 6, 19, 19.3, z, z + 2, 0.0)
        m.box("SN_Bay", -6, 6, -19.3, -19, z, z + 2, 0.0)
    for y in (-12, 12):
        m.box(G, -10.4, -9, y - 2.5, y + 2.5, 96, 132, 0.3)          # Halteschienen hinten
    m.box(G, -5, 5, -5, 5, 138, 140.5, 0.5)
    return m


def handheld():
    """Handcomputer als robustes Tablet. Liegt flach: x = Breite, y = Hoehe, Bildschirm zeigt nach +z."""
    m = Model("SM_SN_F_Handheld")
    zpoly(m, P, zocta(-12.8, 12.8, -8.4, 8.4, 1.4), -0.55, 0.3, 0.25)          # Rueckschale in Hauptfarbe
    zpoly(m, D, zocta(-13.6, 13.6, -9.2, 9.2, 1.6), 0.0, 1.45, 0.3)            # Rahmen
    zpoly(m, G, zocta(-12.3, 12.3, -8.0, 8.0, 0.9), 1.3, 1.6, 0.08)            # Blende um den Bildschirm
    m.box("SN_Screen", -11.5, 11.5, -7.2, 7.2, 1.55, 1.68, 0.0)
    # Stossecken aus dunklem Kunststoff
    for cx in (-13.0, 13.0):
        for cy in (-8.6, 8.6):
            zpoly(m, K, zocta(cx - 2.3, cx + 2.3, cy - 2.3, cy + 2.3, 0.9), -0.75, 1.95, 0.3)
    # Griffleisten links und rechts in Hauptfarbe mit Rillen
    for sx in (-1, 1):
        x0, x1 = (13.2, 15.4) if sx > 0 else (-15.4, -13.2)
        m.box(P, x0, x1, -5.6, 5.6, -0.45, 1.85, 0.5)
        for y in (-4.4, -3.2, -2.0, -0.8):
            m.box(D, x0 + 0.35, x1 - 0.35, y, y + 0.55, 1.8, 2.0, 0.08)
        m.box(S, x0 + 0.2, x1 - 0.2, -5.4, -4.9, -0.5, 1.9, 0.1)                # Streifen in Zweitfarbe
        m.box(S, x0 + 0.2, x1 - 0.2, 4.9, 5.4, -0.5, 1.9, 0.1)
    # Tasten rechts: zwei runde, eine rote; links ein Steuerkreuz
    m.cyl(C, 14.3, 3.6, 1.8, 2.1, 0.62, 0.1, 16)
    m.cyl(C, 14.3, 2.0, 1.8, 2.1, 0.62, 0.1, 16)
    m.cyl("SN_Red", 14.3, 0.4, 1.8, 2.15, 0.66, 0.12, 16)
    m.box(K, -15.0, -13.6, 2.2, 2.9, 1.8, 2.1, 0.08)
    m.box(K, -14.65, -13.95, 1.5, 3.6, 1.8, 2.1, 0.08)
    # Status-LEDs und Sensor in der oberen Blende
    m.box("SN_LedGreen", -1.6, -0.9, 7.45, 7.75, 1.58, 1.7, 0.0)
    m.box("SN_LedBlue", -0.3, 0.4, 7.45, 7.75, 1.58, 1.7, 0.0)
    m.cyl(C, 2.0, 7.6, 1.58, 1.7, 0.28, 0.0, 12)
    # Antenne oben rechts, Anschlussbuchse unten
    ycyl(m, G, 10.4, 0.7, 9.0, 10.4, 0.85, 12)
    ycyl(m, C, 10.4, 0.7, 10.4, 13.6, 0.4, 10)
    ycyl(m, "SN_Red", 10.4, 0.7, 13.6, 14.4, 0.62, 10)
    m.box("SN_Bay", -1.8, 1.8, -9.3, -9.1, 0.35, 1.05, 0.0)
    m.box(G, -2.4, 2.4, -9.25, -8.9, 0.15, 1.25, 0.1)
    # Rueckseite: Halteschlaufe, Kuehlrippen, Typenschild
    m.box(K, -3.6, 3.6, -8.0, 8.0, -1.2, -0.6, 0.25)
    for y in (-8.0, 8.0):
        m.box(C, -4.2, 4.2, y - 0.6, y + 0.6, -1.0, -0.45, 0.15)
    for x in (-10.5, -9.3, -8.1, -6.9, 6.9, 8.1, 9.3, 10.5):
        m.box(D, x - 0.3, x + 0.3, -5.5, 5.5, -0.8, -0.5, 0.08)
    return m


def handheld_scanner():
    """Alter Entwurf (nicht mehr in der Mod): Handgeraet nach Art des Objekt-Scanners. +x = nach vorn, Ursprung = Oberkante Griff."""
    m = Model("SM_SN_F_HandheldAlt")
    # Griff (nach hinten geneigt) mit Bodenkappe und Abzug
    m.box(K, -2.6, 2.0, -1.9, 1.9, -11.5, 0.6, 0.7, 0.0, 12.0)
    m.box(G, -4.2, 1.1, -2.1, 2.1, -12.4, -11.0, 0.3, 0.0, 12.0)
    for z in (-9.0, -7.2, -5.4, -3.6):
        cx = -0.3 + (z + 5.45) * 0.2126                                # Griffrillen folgen der Neigung
        m.box(D, cx - 2.45, cx + 2.45, -2.02, 2.02, z, z + 0.5, 0.1, 0.0, 12.0)
    m.box("SN_Red", 2.0, 3.0, -0.6, 0.6, -4.2, -1.2, 0.25)
    m.prism(G, [(1.8, -5.2), (5.2, -5.2), (5.2, 0.2), (4.4, 0.2), (4.4, -4.4), (1.8, -4.4)], -0.5, 0.5, 0.12)   # Abzugsbuegel
    # Gehaeuse in Hauptfarbe mit schraeger Front
    m.prism(P, [(-9.5, 0.0), (11.0, 0.0), (13.0, 1.8), (13.0, 5.4), (9.0, 7.2), (-9.5, 7.2)], -4.6, 4.6, 0.5)
    m.box(D, -9.9, -9.3, -3.8, 3.8, 1.0, 6.2, 0.2)                    # Rueckplatte
    for y in (-2.4, 0.0, 2.4):
        m.box("SN_Bay", -10.05, -9.85, y - 0.8, y + 0.8, 2.0, 5.2, 0.0)   # Lueftungsschlitze hinten
    for y0, y1 in ((-5.0, -4.5), (4.5, 5.0)):
        m.box(S, -7.0, 8.0, y0, y1, 2.2, 5.0, 0.15)                   # Seitenstreifen in Zweitfarbe
        for x in (-6.2, 7.2):
            ycyl(m, C, x, 3.6, min(y0, y1) - 0.1 if y0 < 0 else y0, max(y0, y1) if y0 < 0 else y1 + 0.1, 0.4, 6)
    ycyl(m, C, 3.0, 3.6, 5.0, 6.2, 1.5, 16)                           # Drehknopf rechts
    ycyl(m, D, 3.0, 3.6, 6.2, 6.5, 1.1, 16)
    # Bildschirm-Keil: Flaeche zeigt nach hinten oben zum Spieler
    m.prism(D, [(-10.5, 7.0), (2.4, 7.0), (2.4, 15.6), (0.4, 15.6), (-10.5, 8.2)], -6.2, 6.2, 0.4)
    m.box("SN_Screen", -10.35, 0.35, -5.3, 5.3, 12.15, 12.4, 0.0, 0.0, -34.2)
    m.box(C, -10.6, 0.6, -5.75, -5.45, 12.0, 12.45, 0.0, 0.0, -34.2)   # Rahmenleisten
    m.box(C, -10.6, 0.6, 5.45, 5.75, 12.0, 12.45, 0.0, 0.0, -34.2)
    m.box("SN_LedGreen", 2.4, 2.6, -4.6, -3.6, 13.6, 14.4, 0.0)
    m.box("SN_LedBlue", 2.4, 2.6, -3.0, -2.0, 13.6, 14.4, 0.0)
    m.box(G, 2.4, 3.4, -5.0, 5.0, 7.0, 12.4, 0.3)                      # Keil-Stuetze vorn
    # Sender vorn: Chromring, Trichter, blaue Linse
    m.cyl(D, 0, 3.6, 12.6, 14.2, 3.9, 0.3, 24, "x")
    m.cyl(C, 0, 3.6, 14.0, 15.2, 3.3, 0.25, 24, "x")
    m.cyl(G, 0, 3.6, 15.0, 18.6, 2.4, 0.0, 24, "x", 0.0, 5.4)
    m.cyl("SN_LedBlue", 0, 3.6, 16.2, 16.6, 2.2, 0.0, 20, "x")
    m.cyl(C, 0, 3.6, 16.4, 19.4, 0.45, 0.1, 10, "x")
    # zwei Antennen oben vorn
    for y in (-3.2, 3.2):
        m.cyl(G, 9.6, y, 6.6, 8.0, 1.0, 0.2, 12)
        m.cyl(C, 9.6, y, 8.0, 14.5, 0.38, 0.0, 8)
        m.cyl("SN_Red", 9.6, y, 14.5, 15.5, 0.6, 0.2, 10)
    return m


def socket():
    """Netzwerkbuchse, sitzt an jedem Geraet (Achse entlang x, Kabel steckt bei x = 4.6)"""
    m = Model("SM_SN_F_Socket")
    m.cyl(G, 0, 0, 0.0, 1.0, 5.6, 0.3, 8, "x")                       # achteckiger Flansch
    for k in range(4):
        a = math.pi / 4 + math.pi / 2 * k
        m.cyl(C, 4.6 * math.cos(a), 4.6 * math.sin(a), 1.0, 1.3, 0.55, 0.0, 6, "x")
    m.cyl(D, 0, 0, 1.0, 3.7, 4.2, 0.3, 28, "x")
    m.cyl("SN_Red", 0, 0, 3.0, 3.9, 4.65, 0.2, 28, "x")              # roter Ring = Netzwerk
    m.cyl("SN_Bay", 0, 0, 3.7, 4.6, 2.6, 0.0, 20, "x")
    m.cyl(C, 0, 0, 3.7, 4.7, 0.5, 0.0, 8, "x")
    m.box("SN_LedBlue", 0.9, 1.3, -0.4, 0.4, 4.6, 5.3, 0.0)
    return m


def junction(name, split):
    """Splitter (1 rein, 3 raus) bzw. Merger (3 rein, 1 raus). Ursprung = Bandmitte, Eingang/Ausgang bei +-100."""
    m = Model(name)
    zpoly(m, G, zocta(-92, 92, -92, 92, 20), -46, -40, 0.6)                  # Bodenplatte
    zpoly(m, S, zocta(-98, 98, -98, 98, 22), -40, 46, 1.4)                   # Gehaeuse
    zpoly(m, D if split else P, zocta(-84, 84, -84, 84, 18), 46, 50, 0.6)    # Deckel
    # vier Band-Oeffnungen mit Rahmen
    for (ax, sg) in (("x", 1), ("x", -1), ("y", 1), ("y", -1)):
        if ax == "x":
            m.box(G, sg * 96 - 2.5, sg * 96 + 4, -64, 64, -24, 32, 0.8)
            m.box("SN_Bay", sg * 100 - 0.6 if sg > 0 else -100.4, sg * 100 + 0.4 if sg > 0 else -99.4, -56, 56, -16, 25, 0.0)
            m.box(P, sg * 98 - 2.6, sg * 98 + 2.6, -64, 64, 32, 36, 0.5)
        else:
            m.box(G, -64, 64, sg * 96 - 2.5, sg * 96 + 4, -24, 32, 0.8)
            m.box("SN_Bay", -56, 56, sg * 100 - 0.6 if sg > 0 else -100.4, sg * 100 + 0.4 if sg > 0 else -99.4, -16, 25, 0.0)
            m.box(P, -64, 64, sg * 98 - 2.6, sg * 98 + 2.6, 32, 36, 0.5)
    # abgeschraegte Ecken: Rippen und Schrauben
    for (sx, sy) in ((1, 1), (1, -1), (-1, 1), (-1, -1)):
        yaw = 45 if sx * sy < 0 else -45
        for d in (-7, 0, 7):
            cx, cy = sx * 87 + (d * 0.707 if sx * sy < 0 else d * 0.707), sy * 87 + (d * 0.707 if sx * sy < 0 else -d * 0.707)
            m.box(G, cx - 1.2, cx + 1.2, cy - 1.6, cy + 1.6, -30, 36, 0.3, yaw)
        screw(m, sx * 70, sy * 70, 50, 2.2, 0.9)
    # Pfeile auf dem Deckel: Richtung der Baender (+x = geradeaus, +y = rechts, -y = links, -x = Eingangsseite)
    def arrow(side, outward, mat):
        tip, base = (74, 50) if outward else (50, 74)
        tri = [(base, -15), (tip, 0), (base, 15)]
        shaft = [(34, -5), (base, -5), (base, 5), (34, 5)] if outward else [(base, -5), (82, -5), (82, 5), (base, 5)]
        def tf(pt):
            x, y = pt
            return {"+x": (x, y), "-x": (-x, -y), "+y": (-y, x), "-y": (y, -x)}[side]
        for poly in (tri, shaft):
            pts = [tf(q) for q in poly]
            zpoly(m, mat, pts, 50, 51.2, 0.1)
    if split:
        arrow("-x", False, C)
        for sd in ("+x", "+y", "-y"):
            arrow(sd, True, P)
    else:
        arrow("+x", True, C)
        for sd in ("-x", "+y", "-y"):
            arrow(sd, False, D)
    m.cyl(G, 0, 0, 50, 53, 20, 0.6, 8)                                       # Sockel fuer die Netzwerkbuchse
    m.cyl(D, 0, 0, 53, 53.4, 14, 0.0, 24)
    for k in range(3):
        y = -6 + k * 6
        m.box("SN_LedGreen" if split else "SN_LedBlue", 23, 26, y - 1.6, y + 1.6, 50, 51.0, 0.0)
    return m


def wallmount():
    """Wand-/Deckenverteiler, klein: Platte an der Flaeche (x = 0), Buchse nach vorn (+x)"""
    m = Model("SM_SN_F_WallMount")
    gpoly(m, G, octa(-7.2, 7.2, -7.2, 7.2, 2.2), 0, 1.1, 0.2)
    for (y, z) in ((-5.4, -5.4), (5.4, -5.4), (5.4, 5.4), (-5.4, 5.4)):
        m.cyl(C, y, z, 1.1, 1.45, 0.6, 0.0, 6, "x")
    gpoly(m, P, octa(-5.6, 5.6, -5.6, 5.6, 1.7), 1.1, 4.6, 0.4)               # Gehaeuse in Hauptfarbe
    m.cyl(D, 0, 0, 4.6, 7.0, 4.2, 0.3, 28, "x")                               # Buchse
    m.cyl("SN_Red", 0, 0, 6.2, 7.1, 4.65, 0.2, 28, "x")
    m.cyl("SN_Bay", 0, 0, 7.0, 7.8, 2.6, 0.0, 20, "x")
    m.box("SN_LedBlue", 4.6, 5.0, -0.4, 0.4, 4.7, 5.4, 0.0)
    return m


def gauge_needle():
    """Zeiger des Zeigerinstruments: Drehpunkt im Ursprung, zeigt nach -x"""
    m = Model("SM_SN_F_Mod_GaugeNeedle")
    zpoly(m, "SN_Red", [(-6.3, 0.0), (-1.0, -0.42), (1.4, -0.3), (1.4, 0.3), (-1.0, 0.42)], 0, 0.22, 0.0)
    zpoly(m, "SN_Black", [(1.4, -0.55), (2.3, -0.55), (2.3, 0.55), (1.4, 0.55)], 0, 0.3, 0.05)   # Gegengewicht
    m.cyl(C, 0, 0, 0, 0.55, 0.95, 0.12, 16)
    m.cyl("SN_Black", 0, 0, 0.55, 0.68, 0.4, 0.0, 10)
    return m


# ---- Pult-Bauteile (stehen auf der Pultflaeche: z = Hoehe)
def mod_button():
    m = Model("SM_SN_F_Mod_Button")
    zpoly(m, G, zocta(-6.5, 6.5, -6.5, 6.5, 2.2), 0, 0.9, 0.2)
    for (x, y) in ((-4.9, -4.9), (4.9, -4.9), (4.9, 4.9), (-4.9, 4.9)):
        screw(m, x, y, 0.9, 0.5, 0.25)
    m.cyl(D, 0, 0, 0.9, 2.4, 5.5, 0.3, 36)
    m.cyl(P, 0, 0, 2.2, 2.7, 5.15, 0.1, 36)
    m.cyl(C, 0, 0, 2.6, 3.0, 4.8, 0.1, 36)
    m.cyl("SN_Red", 0, 0, 2.9, 5.2, 4.4, 0.3, 36, "z", 1.4)
    return m


def mod_switch():
    m = Model("SM_SN_F_Mod_Switch")
    zpoly(m, D, zocta(-5.5, 5.5, -5.5, 5.5, 1.3), 0, 1.1, 0.2)
    for x in (-4.2, 4.2):
        for y in (-4.2, 4.2):
            screw(m, x, y, 1.1, 0.6, 0.3)
    m.box(P, 2.6, 4.8, -2.6, 2.6, 1.1, 1.35, 0.1)                    # Feld "AN"
    m.box(G, -4.8, -2.6, -2.6, 2.6, 1.1, 1.35, 0.1)                  # Feld "AUS"
    for y in (-2.9, 2.9):                                            # Schutzbuegel
        m.box(G, -2.4, 2.4, y - 0.35, y + 0.35, 1.1, 4.6, 0.25)
    m.cyl(C, 0, 0, 1.1, 2.0, 2.3, 0.2, 6)                            # Sechskantmutter
    m.cyl(G, 0, 0, 2.0, 3.0, 1.7, 0.3, 20)
    m.cyl(C, 0, 0, 3.0, 9.2, 0.75, 0.2, 14)
    m.cyl(P, 0, 0, 8.6, 11.5, 1.1, 0.3, 18, "z", 0.9, 1.6)           # Griff, nach oben dicker
    m.k = 12.0 / 11.0
    return m


def mod_knob():
    m = Model("SM_SN_F_Mod_Knob")
    m.cyl(G, 0, 0, 0, 0.7, 7, 0.25, 40)
    for k in range(17):                                              # Skala, die letzten Striche orange
        a = math.radians(-135 + 270 * k / 16) + math.pi
        x, y = 6.1 * math.cos(a), 6.1 * math.sin(a)
        big = k % 2 == 0
        ln = 0.55 if big else 0.3
        m.box(P if k >= 13 else "SN_Black", x - ln, x + ln, y - 0.16, y + 0.16, 0.7, 0.88, 0.0, math.degrees(a))
    m.cyl(D, 0, 0, 0.7, 1.5, 4.9, 0.2, 40)
    m.cyl(K, 0, 0, 1.5, 4.6, 4.2, 0.4, 40)
    for k in range(20):                                              # Griffrillen
        a = 2 * math.pi * k / 20
        x, y = 4.25 * math.cos(a), 4.25 * math.sin(a)
        m.box(K, x - 0.32, x + 0.32, y - 0.38, y + 0.38, 1.7, 4.4, 0.12, math.degrees(a))
    m.cyl(G, 0, 0, 4.6, 4.95, 3.3, 0.1, 32)
    m.box(P, -4.4, -0.8, -0.38, 0.38, 4.95, 5.2, 0.1)                # Zeiger
    m.k = 15.0 / 14.0
    return m


def mod_lamp():
    m = Model("SM_SN_F_Mod_Lamp")
    m.cyl("SN_Lamp", 0, 0, 1.6, 6.2, 3.7, 0.2, 32, "z", 3.1)         # Leuchte zuerst (Platz 0 wird eingefaerbt)
    zpoly(m, G, zocta(-5.5, 5.5, -5.5, 5.5, 1.9), 0, 0.9, 0.2)
    for (x, y) in ((-4.1, -4.1), (4.1, -4.1), (4.1, 4.1), (-4.1, 4.1)):
        screw(m, x, y, 0.9, 0.45, 0.25)
    m.cyl(D, 0, 0, 0.9, 1.9, 4.6, 0.2, 32)
    m.cyl(P, 0, 0, 1.7, 2.1, 4.25, 0.0, 32)
    m.cyl(C, 0, 0, 2.0, 2.4, 4.0, 0.1, 32)
    return m


def mod_display():
    m = Model("SM_SN_F_Mod_Display")
    zpoly(m, K, zocta(-7, 7, -11, 11, 1.2), 0, 1.8, 0.3)
    m.box("SN_Screen", -5.6, 5.6, -9.6, 9.6, 1.8, 1.95, 0.0)
    corner_clips(m, P, -7.1, 7.1, -11.1, 11.1, 1.2, 2.1, 2.4)
    for y in (-8.5, 8.5):                                            # Befestigungslaschen oben und unten
        m.box(G, -8.0, -6.6, y - 1.3, y + 1.3, 0, 0.9, 0.2)
        m.box(G, 6.6, 8.0, y - 1.3, y + 1.3, 0, 0.9, 0.2)
    return m


def mod_gauge():
    m = Model("SM_SN_F_Mod_Gauge")
    m.cyl(D, 0, 0, 0, 2.2, 8.6, 0.5, 48)
    m.cyl("SN_White", 0, 0, 2.2, 2.32, 7.2, 0.0, 48)
    for k in range(40):
        a = 2 * math.pi * k / 40
        x, y = 7.9 * math.cos(a), 7.9 * math.sin(a)
        m.box(P if k % 10 in (4, 5) else G, x - 0.75, x + 0.75, y - 0.68, y + 0.68, 2.0, 3.1, 0.25, math.degrees(a))
    for k in range(4):                                               # Schrauben auf dem Ring
        a = math.pi / 4 + math.pi / 2 * k
        screw(m, 7.9 * math.cos(a), 7.9 * math.sin(a), 3.1, 0.45, 0.2)
    for k in range(21):
        a = math.radians(-135 + 270 * k / 20) + math.pi
        big = k % 2 == 0
        r = 6.0 if big else 6.3
        x, y = r * math.cos(a), r * math.sin(a)
        ln = 0.75 if big else 0.4
        m.box("SN_Red" if k >= 17 else "SN_Black", x - ln, x + ln, y - (0.16 if big else 0.1), y + (0.16 if big else 0.1),
              2.32, 2.4, 0.0, math.degrees(a))
    m.cyl("SN_Black", 0, 0, 2.32, 2.42, 1.0, 0.0, 20)
    a = math.radians(-135 + 270 * 0.72) + math.pi
    m.box("PV_Red", 2.6 * math.cos(a) - 3.2, 2.6 * math.cos(a) + 3.2, 2.6 * math.sin(a) - 0.22, 2.6 * math.sin(a) + 0.22,
          2.45, 2.65, 0.0, math.degrees(a))
    return m


def mod_label():
    m = Model("SM_SN_F_Mod_Label")
    zpoly(m, G, zocta(-3.8, 3.8, -11.2, 11.2, 0.9), 0, 0.7, 0.15)
    m.box("SN_White", -2.6, 2.6, -8.6, 8.6, 0.7, 0.95, 0.0)
    for y in (-9.9, 9.9):
        m.box(P, -3.0, 3.0, y - 0.7, y + 0.7, 0.7, 1.0, 0.1)
        screw(m, 0, y, 1.0, 0.4, 0.15)
    return m


def mod_screen(name="SM_SN_F_Mod_Screen", k=1.0):
    m = Model(name)
    zpoly(m, K, zocta(-11.8 * k, 11.8 * k, -17.5 * k, 17.5 * k, 1.4 * k), 0, 2.6 * k, 0.3 * k)
    m.box("SN_Screen", -10.4 * k, 10.4 * k, -16.1 * k, 16.1 * k, 2.6 * k, 2.6 * k + 0.15, 0.0)
    corner_clips(m, P, -11.9 * k, 11.9 * k, -17.6 * k, 17.6 * k, 1.8 * k, 2.6 * k + 0.3, 2.6 * k)
    m.box("SN_LedGreen", 10.6 * k, 11.3 * k, 12.6 * k, 13.7 * k, 2.6 * k, 2.6 * k + 0.2, 0.0)
    for i in range(3):                                               # Tasten am unteren Rand
        m.box("SN_Key", 10.6 * k, 11.4 * k, (-3.0 + i * 2.4) * k, (-1.2 + i * 2.4) * k, 2.6 * k, 2.6 * k + 0.25, 0.08)
    return m


def mod_estop():
    m = Model("SM_SN_F_Mod_EStop")
    zpoly(m, D, zocta(-7.5, 7.5, -7.5, 7.5, 2.2), 0, 1.0, 0.25)
    for (x, y) in ((-5.6, -5.6), (5.6, -5.6), (5.6, 5.6), (-5.6, 5.6)):
        screw(m, x, y, 1.0, 0.55, 0.3)
    for k in range(16):                                              # Warnring: abwechselnd Hauptfarbe und dunkel
        a = 2 * math.pi * k / 16
        x, y = 5.6 * math.cos(a), 5.6 * math.sin(a)
        m.box(P if k % 2 == 0 else K, x - 0.95, x + 0.95, y - 1.12, y + 1.12, 1.0, 1.75, 0.1, math.degrees(a))
    m.cyl(D, 0, 0, 1.0, 2.6, 4.7, 0.2, 36)
    m.cyl(C, 0, 0, 2.6, 3.2, 4.3, 0.15, 36)
    m.cyl(D, 0, 0, 3.2, 5.4, 3.2, 0.2, 32)
    m.cyl("SN_Red", 0, 0, 5.4, 8.8, 6.3, 0.5, 40, "z", 2.5)
    return m


def mod_buzzer():
    m = Model("SM_SN_F_Mod_Buzzer")
    zpoly(m, G, zocta(-6, 6, -6, 6, 2.1), 0, 0.9, 0.2)
    for (x, y) in ((-4.5, -4.5), (4.5, 4.5)):
        screw(m, x, y, 0.9, 0.5, 0.25)
    m.cyl(K, 0, 0, 0.9, 4.6, 4.9, 0.5, 36)
    m.cyl(P, 0, 0, 1.3, 2.0, 5.1, 0.0, 36)
    for i in range(5):                                               # Schallschlitze
        y = -3.0 + i * 1.5
        w = math.sqrt(max(0.1, 3.9 ** 2 - y ** 2))
        m.box("SN_Bay", -w, w, y - 0.38, y + 0.38, 4.55, 4.8, 0.0)
    return m


# ---------------------------------------------------------------- freie Formen (Vieleck, gedrehte Teile)
from mathutils import Matrix


def gpoly(m, mat, pts, x0, x1, r=0.15):
    """Vieleck in der y-z-Ebene (Punkte (y, z)), von x0 bis x1 ausgezogen"""
    part = bmesh.new()
    a = [part.verts.new((x0, y, z)) for (y, z) in pts]
    b = [part.verts.new((x1, y, z)) for (y, z) in pts]
    n = len(pts)
    part.faces.new(a)
    part.faces.new(list(reversed(b)))
    for i in range(n):
        part.faces.new((a[i], b[i], b[(i + 1) % n], a[(i + 1) % n]))
    bmesh.ops.recalc_face_normals(part, faces=list(part.faces))
    if r > 0.02:
        bmesh.ops.bevel(part, geom=list(part.edges), offset=min(r, (x1 - x0) * 0.45), segments=2, profile=0.5, affect='EDGES')
    m._add(part, mat)


def octa(y0, y1, z0, z1, c):
    """Rechteck mit abgeschraegten Ecken"""
    return [(y0 + c, z0), (y1 - c, z0), (y1, z0 + c), (y1, z1 - c), (y1 - c, z1), (y0 + c, z1), (y0, z1 - c), (y0, z0 + c)]


def gbox(m, mat, sx, sy, sz, M, r=0.0):
    part = bmesh.new()
    bmesh.ops.create_cube(part, size=1.0)
    for v in part.verts:
        v.co = Vector((v.co.x * sx, v.co.y * sy, v.co.z * sz))
    if r > 0.02:
        bmesh.ops.bevel(part, geom=list(part.edges), offset=min(r, 0.45 * min(sx, sy, sz)), segments=2, profile=0.5, affect='EDGES')
    bmesh.ops.transform(part, matrix=M, verts=list(part.verts))
    m._add(part, mat)


def ycyl(m, mat, x, z, y0, y1, rad, seg=14):
    """Zylinder entlang y (Wärmerohr, Stift)"""
    part = bmesh.new()
    bmesh.ops.create_cone(part, cap_ends=True, cap_tris=False, segments=seg, radius1=rad, radius2=rad, depth=y1 - y0)
    M = Matrix.Translation(Vector((x, (y0 + y1) / 2, z))) @ Matrix.Rotation(math.radians(90), 4, 'X')
    bmesh.ops.transform(part, matrix=M, verts=list(part.verts))
    m._add(part, mat)


def fan(m, y, z, x0, rad, blades=9):
    """Luefter mit schraegen Fluegeln, Achse entlang x. x0 = Boden der Mulde"""
    m.cyl("SN_Bay", y, z, x0, x0 + 0.25, rad, 0.0, 32, "x")                     # Mulde
    for k in range(blades):
        ang = 2 * math.pi * k / blades
        M = Matrix.Translation(Vector((x0 + 0.75, y, z))) @ Matrix.Rotation(ang, 4, 'X') \
            @ Matrix.Translation(Vector((0, rad * 0.58, 0))) @ Matrix.Rotation(math.radians(32), 4, 'Y') \
            @ Matrix.Rotation(math.radians(-14), 4, 'X')
        gbox(m, G, 0.16, rad * 0.74, rad * 0.46, M, 0.05)
    m.cyl(D, y, z, x0 + 0.2, x0 + 1.25, rad * 0.30, 0.15, 20, "x")              # Nabe
    m.cyl(P, y, z, x0 + 1.2, x0 + 1.4, rad * 0.17, 0.0, 14, "x")
    for k in range(3):                                                          # Stege
        ang = 2 * math.pi * k / 3 + 0.5
        M = Matrix.Translation(Vector((x0 + 0.12, y, z))) @ Matrix.Rotation(ang, 4, 'X') @ Matrix.Translation(Vector((0, rad * 0.6, 0)))
        gbox(m, D, 0.2, rad * 0.8, 0.35, M)


def fingers(m, y0, y1, z0, z1, n, x0=1.0):
    """Goldkontakte (Chrom-Feld) am Platinenrand"""
    w = (y1 - y0) / n
    for i in range(n):
        m.box(C, x0, x0 + 0.1, y0 + i * w + w * 0.18, y0 + (i + 1) * w - w * 0.18, z0, z1, 0.0)


def hw_cpu():
    m = Model("SM_SN_F_HW_CPU")
    gpoly(m, "SN_PCB", octa(-24, 14, -7, 7, 0.8), 0, 0.9, 0.1)
    fingers(m, -22.5, 12.5, -6.95, -5.95, 22, 0.9)
    # Kuehlkoerper: Bodenplatte, 17 duenne Rippen, zwei Waermerohre, Deckplatte
    gpoly(m, D, octa(-19.5, 4.5, -5.2, 6.4, 1.3), 0.9, 2.0, 0.15)
    m.box(G, 2.0, 2.5, -18, 3, -4.0, 5.2, 0.1)
    for i in range(17):
        y = -17.7 + i * 1.22
        m.box(G, 2.5, 5.9, y, y + 0.5, -3.8, 5.0, 0.05)
    for z in (-1.6, 2.8):
        ycyl(m, C, 4.3, z, -18.4, 3.4, 0.55)
        m.box(C, 3.9, 4.7, -18.9, -18.3, z - 0.55, z + 0.55, 0.15)
        m.box(C, 3.9, 4.7, 3.3, 3.9, z - 0.55, z + 0.55, 0.15)
    gpoly(m, D, octa(-12.5, -2.5, -1.4, 2.6, 0.7), 5.6, 6.0, 0.1)
    m.box(P, 6.0, 6.1, -10.5, -4.5, 0.3, 0.9, 0.0)
    # orange Halteklammern mit Schraube an den vier Ecken
    for (ya, yb) in ((-20.2, -16.4), (1.4, 5.2)):
        for (za, zb) in ((-5.9, -3.3), (4.5, 7.1)):
            gpoly(m, P, octa(ya, yb, za, zb, 0.6), 1.9, 2.9, 0.15)
            m.cyl(C, (ya + yb) / 2, (za + zb) / 2, 2.9, 3.2, 0.7, 0.0, 8, "x")
    # Bausteine und Kondensatoren rechts
    for i in range(3):
        m.box(K, 0.9, 1.9, 7.2, 12.4, 3.6 - i * 3.3, 5.8 - i * 3.3, 0.2)
        for j in range(5):
            m.box(C, 0.9, 1.1, 7.4 + j * 1.0, 7.9 + j * 1.0, 3.3 - i * 3.3, 3.55 - i * 3.3, 0.0)
    for i in range(4):
        m.cyl(G, 7.0 + i * 1.7, -4.6, 0.9, 2.6, 0.62, 0.1, 10, "x")
        m.cyl(P, 7.0 + i * 1.7, -4.6, 2.6, 2.7, 0.5, 0.0, 10, "x")
    for i in range(9):                                               # kleine Bauteile links
        m.box(K if i % 2 else G, 0.9, 1.25, -23.2, -21.8, -4.6 + i * 1.25, -3.9 + i * 1.25, 0.0)
    m.box("SN_LedGreen", 0.9, 1.4, 12.2, 13.2, -5.6, -4.8, 0.0)
    m.off = Vector((0.0, 5.0, 0.0))
    return m


def hw_ram():
    m = Model("SM_SN_F_HW_RAM")
    for z0 in (-7.4, 0.5):                                           # zwei Riegel, flach zum Betrachter
        z1 = z0 + 6.9
        m.box("SN_PCB", 0, 0.8, -24, 14, z0, z0 + 5.4, 0.08)
        fingers(m, -23.4, -6.2, z0 + 0.05, z0 + 0.95, 16, 0.8)
        fingers(m, -4.8, 13.4, z0 + 0.05, z0 + 0.95, 17, 0.8)
        # Kuehlblech mit schraegen Enden und Zackenkamm
        gpoly(m, D, [(-22.6, z0 + 1.3), (12.6, z0 + 1.3), (13.6, z0 + 2.3), (13.6, z1 - 1.6), (12.4, z1 - 0.6),
                     (-22.4, z1 - 0.6), (-23.6, z1 - 1.6), (-23.6, z0 + 2.3)], 0.8, 2.3, 0.15)
        for i in range(9):
            y = -21.2 + i * 3.75
            gpoly(m, D, [(y, z1 - 0.7), (y + 2.6, z1 - 0.7), (y + 1.9, z1 + 0.35), (y + 0.7, z1 + 0.35)], 0.8, 2.3, 0.08)
        m.box("SN_LedBlue", 1.1, 2.0, -21.5, 11.5, z1 - 0.72, z1 - 0.45, 0.0)   # Lichtleiste
        # orange Klammern an beiden Enden, schraeg geschnitten
        gpoly(m, P, [(-23.9, z0 + 2.0), (-19.2, z0 + 1.1), (-17.8, z0 + 1.1), (-19.6, z1 - 0.9), (-23.9, z1 - 1.5)], 2.1, 2.9, 0.12)
        gpoly(m, P, [(13.9, z0 + 2.0), (9.2, z0 + 1.1), (7.8, z0 + 1.1), (9.6, z1 - 0.9), (13.9, z1 - 1.5)][::-1], 2.1, 2.9, 0.12)
        for i in range(3):                                           # schraege Schlitze
            y = -14.5 + i * 2.2
            gpoly(m, "SN_Bay", [(y, z0 + 2.2), (y + 0.9, z0 + 2.2), (y + 2.2, z0 + 4.9), (y + 1.3, z0 + 4.9)], 2.3, 2.42, 0.0)
        m.box("SN_White", 2.3, 2.42, -6.5, 3.5, z0 + 2.5, z0 + 4.6, 0.0)        # Etikett
        m.box(P, 2.3, 2.46, -6.0, -2.0, z0 + 2.9, z0 + 3.3, 0.0)
    m.off = Vector((0.0, 5.0, 0.0))
    return m


def hw_gpu():
    m = Model("SM_SN_F_HW_GPU")
    m.box("SN_PCB", 0, 0.7, -23.2, 13.6, -7.4, 6.6, 0.08)
    fingers(m, -17, 3, -7.35, -6.5, 20, 0.7)
    m.box(C, 0, 5.4, -24.5, -23.8, -7.8, 7.6, 0.12)                  # Slotblech
    for z in (-4.5, -1.2, 2.1):
        m.box("SN_Bay", 2.0, 4.6, -24.6, -24.45, z, z + 2.2, 0.0)    # Anschluesse im Slotblech
    # Kuehlrippen schauen oben und unten unter der Haube hervor
    for i in range(26):
        y = -21.6 + i * 1.3
        m.box(G, 0.7, 3.2, y, y + 0.45, -6.4, 6.3, 0.0)
    # Haube mit schraegen Ecken, zwei Luefter-Mulden
    gpoly(m, D, [(-22.6, -4.6), (-21.0, -6.2), (11.8, -6.2), (13.4, -4.6), (13.4, 4.4), (11.6, 6.2), (-20.8, 6.2), (-22.6, 4.4)],
          3.0, 4.3, 0.2)
    for y in (-13.6, 4.2):
        m.cyl(G, y, 0, 4.2, 4.75, 6.0, 0.15, 32, "x")                # Luefterring
        fan(m, y, 0, 4.3, 5.45, 9)
    # orange Zierteile wie bei der Tripo-Karte: schraege Stege zwischen und neben den Lueftern
    gpoly(m, P, [(-6.4, -6.0), (-4.6, -6.0), (-2.6, 6.0), (-4.4, 6.0)], 4.3, 4.6, 0.08)
    gpoly(m, P, [(-22.4, 2.6), (-20.6, 6.0), (-18.2, 6.0), (-22.4, 0.4)], 4.3, 4.6, 0.08)
    gpoly(m, P, [(13.2, -2.6), (11.4, -6.0), (9.0, -6.0), (13.2, -0.4)], 4.3, 4.6, 0.08)
    gpoly(m, S, [(-22.4, -4.4), (-21.0, -6.0), (-18.8, -6.0), (-22.4, -2.2)], 4.3, 4.55, 0.08)
    gpoly(m, S, [(13.2, 4.2), (11.6, 6.0), (9.4, 6.0), (13.2, 2.0)], 4.3, 4.55, 0.08)
    for (y, z) in ((-21.2, 0), (12.0, 0), (-4.6, -5.2), (-4.4, 5.2)):
        m.cyl(C, y, z, 4.3, 4.75, 0.55, 0.0, 8, "x")                 # Schrauben
    m.box(K, 1.0, 3.6, 7.0, 12.6, 6.3, 7.5, 0.2)                     # Stromstecker oben
    for i in range(4):
        m.box("SN_Bay", 3.6, 3.7, 7.5 + i * 1.25, 8.4 + i * 1.25, 6.6, 7.2, 0.0)
    m.box("SN_LedBlue", 4.3, 4.6, -3.2, 2.4, 5.2, 5.6, 0.0)
    m.off = Vector((0.0, 5.0, 0.0))
    return m


def hw_ssd():
    m = Model("SM_SN_F_HW_SSD")
    gpoly(m, D, octa(-16, 8, -5.6, 5.6, 1.4), 0, 2.2, 0.25)
    for i in range(9):                                               # Kuehlrillen am Rand
        m.box(G, 0.5, 2.35, -15.2 + i * 0.75, -14.85 + i * 0.75, -5.0, 5.0, 0.0)
    gpoly(m, P, octa(-7.4, 5.6, -4.2, 4.2, 1.0), 2.2, 2.75, 0.18)    # Deckel in Hauptfarbe
    gpoly(m, D, octa(-6.4, 4.6, -3.3, 1.2, 0.5), 2.75, 2.85, 0.0)
    m.box("SN_White", 2.85, 2.95, -5.6, 0.2, -2.6, 0.5, 0.0)         # Etikett
    for i in range(3):
        m.box("SN_Black", 2.95, 3.0, -5.1, -5.1 + 4.4 - i * 1.2, -2.1 + i * 0.9, -1.8 + i * 0.9, 0.0)
    m.box(D, 2.75, 2.9, -6.4, 4.6, 2.0, 3.4, 0.0)
    for i in range(6):
        m.box("SN_LedGreen" if i < 4 else "SN_Bay", 2.9, 3.0, 0.4 + i * 0.7, 0.85 + i * 0.7, 2.4, 3.0, 0.0)   # Fuellstand
    for (y, z) in ((-13.6, -3.8), (-13.6, 3.8), (6.6, -4.4), (6.6, 4.4)):
        m.cyl(G, y, z, 2.2, 2.45, 0.85, 0.0, 12, "x")
        m.cyl(C, y, z, 2.45, 2.6, 0.5, 0.0, 6, "x")                  # Schrauben
    m.box(K, 0.3, 1.9, 8.0, 8.9, -3.9, 3.9, 0.1)                     # Stecker
    for i in range(11):
        m.box(C, 0.6, 1.6, 8.9, 9.15, -3.6 + i * 0.66, -3.25 + i * 0.66, 0.0)
    m.off = Vector((0.0, 4.0, 0.0))
    return m


PARTS = [socket, gauge_needle, lambda: junction('SM_SN_F_Splitter', True), lambda: junction('SM_SN_F_Merger', False), wallmount, computer, rack, hw_cpu, hw_ram, hw_gpu, hw_ssd, console, console_wall, big_screen, adapter, pole, antenna,
         signal, scanner, router, speaker, micro, handheld, mod_button, mod_switch, mod_knob, mod_lamp, mod_display, mod_gauge,
         mod_label, mod_screen, lambda: mod_screen("SM_SN_F_Mod_ScreenSmall", 0.6), mod_estop, mod_buzzer]
VIEWS = {"SM_SN_F_Socket": (1.0, -0.7, 0.45), "SM_SN_F_WallMount": (1.0, -0.7, 0.45), "SM_SN_F_Splitter": (1.0, -0.8, 0.8),
         "SM_SN_F_Merger": (1.0, -0.8, 0.8), "SM_SN_F_Mod": (0.8, -0.7, 0.9), "SM_SN_F_HW": (1.0, -0.8, 0.5), "SM_SN_F_Router": (1.0, -0.8, 0.7), "SM_SN_F_Handheld": (0.45, -0.85, 1.0)}
ICONS = {"Computer": "Computer", "Rack": "Rack", "HW_CPU": "CPU", "HW_RAM": "RAM", "HW_GPU": "GPU", "HW_SSD": "SSD",
         "Console": "Console", "ConsoleWall": "ConsoleWall", "BigScreen": "BigScreen", "Adapter": "Adapter", "Pole": "Pole",
         "Antenna": "Antenna", "Signal": "Signal", "Scanner": "Scanner", "Router": "Router", "Speaker": "Speaker",
         "Micro": "Micro", "Mod_Button": "Button", "Mod_Switch": "Switch", "Mod_Knob": "Knob", "Mod_Lamp": "Lamp",
         "Mod_Display": "Display", "Mod_Gauge": "Gauge", "Mod_Label": "Label", "Mod_Screen": "Screen",
         "Mod_EStop": "EStop", "Mod_Buzzer": "Buzzer", "Splitter": "Splitter", "Merger": "Merger",
         "WallMount": "WallMount", "Handheld": "Handheld"}
ICON_DIR = os.path.join(HERE, "icons")
ICON_OLD = os.path.join(HERE, "icons_alt")


def render_icon(ob, path, view):
    sc = bpy.context.scene
    vs = ob.data.vertices
    lo = Vector((min(v.co.x for v in vs), min(v.co.y for v in vs), min(v.co.z for v in vs)))
    hi = Vector((max(v.co.x for v in vs), max(v.co.y for v in vs), max(v.co.z for v in vs)))
    mid, size = (lo + hi) / 2, (hi - lo).length
    cd = bpy.data.cameras.new("IconCam"); cd.clip_start = size * 0.01; cd.clip_end = size * 100; cd.lens = 60
    cam = bpy.data.objects.new("IconCam", cd); sc.collection.objects.link(cam)
    cam.location = mid + Vector(view).normalized() * size * 1.55
    cam.rotation_euler = (mid - cam.location).to_track_quat('-Z', 'Y').to_euler()
    sc.camera = cam
    extra = [cam]
    for i, (d, e) in enumerate((((0.9, -0.6, 1.2), 4.5), ((0.6, 1.0, 0.5), 2.0), ((-1.0, -0.2, 0.6), 1.0))):
        ld = bpy.data.lights.new("IconSun%d" % i, 'SUN'); ld.energy = e
        so = bpy.data.objects.new("IconSun%d" % i, ld); sc.collection.objects.link(so)
        so.rotation_euler = (-Vector(d)).to_track_quat('-Z', 'Y').to_euler()
        extra.append(so)
    old = (sc.render.film_transparent, sc.render.image_settings.file_format, sc.render.image_settings.color_mode)
    sc.render.film_transparent = True
    sc.render.resolution_x = sc.render.resolution_y = 256
    sc.render.resolution_percentage = 100
    sc.render.image_settings.file_format = 'PNG'
    sc.render.image_settings.color_mode = 'RGBA'
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
    sc.render.film_transparent = old[0]
    sc.render.image_settings.file_format = old[1]
    sc.render.image_settings.color_mode = 'RGB'
    for o in extra:
        bpy.data.objects.remove(o, do_unlink=True)


def make_icon(ob, view):
    key = ob.name.replace("SM_SN_F_", "")
    name = ICONS.get(key)
    if not name:
        return
    import shutil
    os.makedirs(ICON_OLD, exist_ok=True)
    dst = os.path.join(ICON_DIR, "Icon_SN_%s.png" % name)
    keep = os.path.join(ICON_OLD, "Icon_SN_%s.png" % name)
    if os.path.exists(dst) and not os.path.exists(keep):
        shutil.copy2(dst, keep)                                      # altes Symbol aufheben
    render_icon(ob, dst, view)


ONLY = globals().get('SN_ONLY')
done = []
for fn in PARTS:
    try:
        for o in list(bpy.data.objects):
            bpy.data.objects.remove(o, do_unlink=True)
        m = fn()
        if ONLY and not any(k in m.name for k in ONLY):
            m.bm.free()
            continue
        ob = m.finish()
        export_sf(ob, m.mats)
        view = (1.0, -0.75, 0.5)
        for k, v in VIEWS.items():
            if ob.name.startswith(k):
                view = v
        render(ob, os.path.join(OUT, ob.name + ".jpg"), view)
        try:
            make_icon(ob, view)
        except Exception:
            LOG.append("FEHLER Symbol %s" % traceback.format_exc())
        done.append(ob.name)
    except Exception:
        LOG.append("FEHLER %s" % traceback.format_exc())
try:
    import numpy as np
    TT, COLS = 520, 4
    for s in range(0, len(done), 12):
        part = done[s:s + 12]
        rows = (len(part) + COLS - 1) // COLS
        sheet = np.zeros((rows * TT, COLS * TT, 4), dtype=np.float32); sheet[:, :, 3] = 1; sheet[:, :, :3] = 0.42
        for i, n in enumerate(part):
            img = bpy.data.images.load(os.path.join(OUT, n + ".jpg"))
            w, h = img.size
            buf = np.empty(w * h * 4, dtype=np.float32); img.pixels.foreach_get(buf)
            a = buf.reshape(h, w, 4)
            r, c = i // COLS, i % COLS
            y0 = (rows - 1 - r) * TT
            sheet[y0:y0 + TT, c * TT:c * TT + TT] = a[:TT, :TT]
            bpy.data.images.remove(img)
        out = bpy.data.images.new("sheet", COLS * TT, rows * TT)
        out.pixels.foreach_set(sheet.ravel())
        out.filepath_raw = os.path.join(OUT, ("Teil_%d.jpg" if ONLY else "Fabrik_%d.jpg") % (s // 12)); out.file_format = 'JPEG'; out.save()
        bpy.data.images.remove(out)
    LOG.append("BLATT " + ",".join(done))
except Exception:
    LOG.append("FEHLER Blatt %s" % traceback.format_exc())
open(os.path.join(HERE, "blender_sf_log.txt"), "w").write("\n".join(LOG))
