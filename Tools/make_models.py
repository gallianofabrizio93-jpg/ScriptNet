"""
Erzeugt die ScriptNet-Modelle als OBJ-Dateien (prozedural, keine externen Programme).
Koordinaten im Code = Unreal-Achsen in cm (X = vorne, Y = rechts, Z = oben).
Beim Schreiben werden sie in die OBJ-Konvention (Y oben) umgerechnet.
Masse muessen zu Source/ScriptNet/Public/ScriptNetLayout.h passen.
"""
import math
import os

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "models")


class Mesh:
    def __init__(self, name):
        self.name = name
        self.groups = {}   # material -> list of (verts[], normal)
        self.order = []

    def poly(self, mat, verts, normal=None):
        if normal is None:
            a, b, c = verts[0], verts[1], verts[2]
            u = (b[0] - a[0], b[1] - a[1], b[2] - a[2])
            v = (c[0] - a[0], c[1] - a[1], c[2] - a[2])
            n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
            l = math.sqrt(sum(x * x for x in n)) or 1.0
            normal = tuple(x / l for x in n)
        if mat not in self.groups:
            self.groups[mat] = []
            self.order.append(mat)
        self.groups[mat].append((verts, normal))

    def box(self, mat, x0, x1, y0, y1, z0, z1):
        p = [(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
        # p index: x*4 + y*2 + z
        P = lambda i, j, k: p[i * 4 + j * 2 + k]
        self.poly(mat, [P(1, 0, 0), P(1, 1, 0), P(1, 1, 1), P(1, 0, 1)], (1, 0, 0))
        self.poly(mat, [P(0, 1, 0), P(0, 0, 0), P(0, 0, 1), P(0, 1, 1)], (-1, 0, 0))
        self.poly(mat, [P(0, 1, 0), P(1, 1, 0), P(1, 1, 1), P(0, 1, 1)], (0, 1, 0))
        self.poly(mat, [P(1, 0, 0), P(0, 0, 0), P(0, 0, 1), P(1, 0, 1)], (0, -1, 0))
        self.poly(mat, [P(0, 0, 1), P(1, 0, 1), P(1, 1, 1), P(0, 1, 1)], (0, 0, 1))
        self.poly(mat, [P(0, 1, 0), P(1, 1, 0), P(1, 0, 0), P(0, 0, 0)], (0, 0, -1))

    def cylinder(self, mat, cx, cy, z0, z1, r, sides=16, axis="z"):
        """Zylinder entlang Z (oder X); cx/cy = Mittelpunkt in der Querebene"""
        def pt(a, z):
            u, w = cx + r * math.cos(a), cy + r * math.sin(a)
            return (u, w, z) if axis == "z" else (z, u, w)
        top, bot = [], []
        for i in range(sides):
            a0 = 2 * math.pi * i / sides
            a1 = 2 * math.pi * (i + 1) / sides
            am = (a0 + a1) / 2
            n = (math.cos(am), math.sin(am), 0) if axis == "z" else (0, math.cos(am), math.sin(am))
            self.poly(mat, [pt(a0, z0), pt(a1, z0), pt(a1, z1), pt(a0, z1)], n)
            top.append(pt(a0, z1))
            bot.append(pt(a0, z0))
        self.poly(mat, top, (0, 0, 1) if axis == "z" else (1, 0, 0))
        self.poly(mat, list(reversed(bot)), (0, 0, -1) if axis == "z" else (-1, 0, 0))

    def prism_y(self, mat, xz, y0, y1):
        """Konvexes Polygon in der XZ-Ebene, entlang Y extrudiert"""
        a = [(x, y0, z) for x, z in xz]
        b = [(x, y1, z) for x, z in xz]
        self.poly(mat, a, (0, -1, 0))
        self.poly(mat, list(reversed(b)), (0, 1, 0))
        n = len(xz)
        for i in range(n):
            j = (i + 1) % n
            self.poly(mat, [a[i], a[j], b[j], b[i]])

    def slab(self, mat, center, right, up, normal, w, h, t):
        """Duenne Platte: Mittelpunkt, Achsen (Einheitsvektoren), Breite/Hoehe/Dicke (nach hinten)"""
        def add(*vs):
            return tuple(sum(v[i] for v in vs) for i in range(3))
        def mul(v, s):
            return (v[0] * s, v[1] * s, v[2] * s)
        hw, hh = w / 2, h / 2
        f = [add(center, mul(right, sx * hw), mul(up, sy * hh)) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        b = [add(p, mul(normal, -t)) for p in f]
        self.poly(mat, f, normal)
        self.poly(mat, list(reversed(b)), mul(normal, -1))
        for i in range(4):
            j = (i + 1) % 4
            self.poly(mat, [f[i], b[i], b[j], f[j]])

    def write(self):
        os.makedirs(OUT, exist_ok=True)
        path = os.path.join(OUT, self.name + ".obj")
        lines = ["# ScriptNet " + self.name, "mtllib " + self.name + ".mtl", "o " + self.name]
        vi = 1
        ni = 1
        for mat in self.order:
            lines.append("usemtl " + mat)
            lines.append("g " + mat)
            for verts, n in self.groups[mat]:
                for (x, y, z) in verts:
                    lines.append("v %.4f %.4f %.4f" % (x, -y, z))          # FBX-OBJ-Import macht (X,-Y,Z)
                lines.append("vn %.4f %.4f %.4f" % (n[0], -n[1], n[2]))
                idx = " ".join("%d//%d" % (vi + k, ni) for k in range(len(verts)))
                lines.append("f " + idx)
                vi += len(verts)
                ni += 1
        with open(path, "w") as f:
            f.write("\n".join(lines) + "\n")
        with open(os.path.join(OUT, self.name + ".mtl"), "w") as f:
            for mat in self.order:
                f.write("newmtl %s\nKd 0.5 0.5 0.5\n\n" % mat)
        return path


# =====================================================================================
# Computer: Schreibtisch mit Monitor, Tastatur, Maus und Tower
# =====================================================================================
def computer():
    m = Mesh("SM_SN_Computer")
    # Tischplatte + Kante
    m.box("SN_Body", -40, 40, -90, 90, 72, 76)
    m.box("SN_Accent", 40, 41.5, -90, 90, 71, 76)
    # Beine
    for x in (-35, 33):
        for y in (-85, 83):
            m.box("SN_Metal", x - 2.5, x + 2.5, y - 2.5, y + 2.5, 0, 72)
    # Schubladenblock rechts
    m.box("SN_Body", -38, 38, 46, 88, 4, 72)
    for z in (10, 31, 52):
        m.box("SN_Black", 38, 38.6, 49, 85, z, z + 17)
        m.box("SN_Metal", 38.6, 40, 62, 72, z + 13, z + 14.5)
    # Monitor: Fuss, Hals, Gehaeuse, Bildflaeche (zeigt nach +X)
    m.box("SN_Black", -28, -6, -16, 16, 76, 77.5)
    m.box("SN_Metal", -22, -18, -4, 4, 77.5, 100)
    m.box("SN_Black", -19, -12.2, -53, 53, 95, 157)
    m.box("SN_Accent", -19, -12.2, -53, 53, 94, 95)
    m.box("SN_Screen", -12.2, -12, -48.5, 48.5, 99.5, 152.5)
    # Tastatur mit Tasten
    m.box("SN_Black", 4, 22, -32, 32, 76, 77.6)
    for row in range(4):
        x = 6 + row * 4
        for col in range(13):
            y = -29.5 + col * 4.6
            m.box("SN_Key", x, x + 3.2, y, y + 3.8, 77.6, 78.6)
    m.box("SN_Key", 6 + 4 * 4 - 0.5, 6 + 4 * 4 + 1.5, -18, 18, 77.6, 78.4)  # Leertaste
    # Maus + Pad
    m.box("SN_Black", 4, 24, 38, 56, 76, 76.3)
    m.box("SN_Black", 9, 17, 44, 50, 76.3, 79)
    m.box("SN_LedBlue", 15.5, 16.5, 46, 48, 78, 79.2)
    # Lautsprecher
    for y in (-72, 60):
        m.box("SN_Black", -20, -8, y, y + 10, 76, 96)
        m.cylinder("SN_Metal", y + 5, 88, -8, -7.4, 3.5, 12, axis="x") if False else None
        m.box("SN_Metal", -8, -7.5, y + 2, y + 8, 82, 92)
    # Tower unter dem Tisch links
    m.box("SN_Black", -30, 30, -88, -64, 2, 64)
    m.box("SN_Accent", 30, 30.6, -88, -64, 58, 64)
    m.box("SN_LedBlue", 30, 30.8, -86, -84.5, 8, 56)          # LED-Leiste
    m.box("SN_LedGreen", 30, 31, -70, -67, 50, 53)            # Power-LED
    for z in range(10, 46, 4):                                  # Lueftungsschlitze
        m.box("SN_Metal", 30, 30.5, -80, -70, z, z + 1.5)
    m.box("SN_Glass", -26, 26, -64.2, -64, 8, 58)              # Seitenfenster
    m.box("SN_LedGreen", -20, 10, -66, -65, 30, 31)            # Innenbeleuchtung
    m.box("SN_Metal", -30, 30, -88, -64, 0, 2)                 # Sockel
    net_port(m, -30, -76, 50, -1)                              # Netzwerkanschluss hinten am Tower
    return m


# =====================================================================================
# Hardware-Gehaeuse (Server-Rack) mit 8 Einschueben, Front nach +X
# =====================================================================================
RACK_FRONT = 30.0
RACK_TOP = 165.0
RACK_STEP = 19.0


def rack():
    m = Mesh("SM_SN_Rack")
    m.box("SN_Black", -30, 26, -30, 30, 4, 190)                 # Korpus
    m.box("SN_Metal", -32, 32, -32, 32, 190, 194)               # Deckel
    m.box("SN_Accent", 28, 32.5, -32, 32, 186, 190)             # Orange Stirnleiste
    m.box("SN_Metal", -32, 32, -32, 32, 0, 4)                   # Boden
    for y in (-30, 26):                                          # Frontholme
        m.box("SN_Metal", 26, 30, y, y + 4, 4, 186)
    for i in range(8):
        z = RACK_TOP - RACK_STEP * i
        m.box("SN_Bay", 20, 26, -26, 26, z - 8, z + 8)           # Schacht (dunkel)
        m.box("SN_Metal", 26, RACK_FRONT, -26, 26, z - 9.5, z - 8)  # Trennblech
        m.box("SN_LedGreen", 29, 30.6, -29, -27.5, z + 3, z + 6)  # Status-LED
    # Lueftung oben/Seiten
    for z in range(20, 180, 8):
        m.box("SN_Metal", -20, 20, 30, 30.6, z, z + 2)
        m.box("SN_Metal", -20, 20, -30.6, -30, z, z + 2)
    net_port(m, -30, 0, 175, -1)                               # Netzwerkanschluss hinten
    return m


def rack_modules():
    mods = []
    # CPU: Platine mit Kuehlkoerper
    m = Mesh("SM_SN_Mod_CPU")
    m.box("SN_PCB", 0, 1, -24, 14, -7, 7)
    m.box("SN_Metal", 1, 2, -16, 4, -5.5, 5.5)
    for y in range(-15, 4, 2):
        m.box("SN_Metal", 2, 6, y, y + 0.8, -5, 5)
    m.box("SN_LedGreen", 1, 1.8, 8, 11, 3, 5)
    mods.append(m)
    # RAM: zwei Riegel mit Chips
    m = Mesh("SM_SN_Mod_RAM")
    for z in (-3, 2.5):
        m.box("SN_PCB", 0, 4, -24, 14, z, z + 1)
        for y in range(-22, 12, 5):
            m.box("SN_Black", 0.5, 3.5, y, y + 3.5, z + 1, z + 2)
        m.box("SN_Accent", 3.5, 4.5, -24, 14, z, z + 1)
    mods.append(m)
    # GPU: Gehaeuse mit zwei Luefterraedern
    m = Mesh("SM_SN_Mod_GPU")
    m.box("SN_Black", 0, 4, -24, 14, -7, 7)
    m.box("SN_Accent", 4, 4.4, -24, 14, -7.5, -6.5)
    for y in (-15, 4):
        m.cylinder("SN_Metal", y, 0, 4, 4.6, 5.5, 16, axis="x")
        m.cylinder("SN_Black", y, 0, 4.6, 5.0, 1.8, 10, axis="x")
    m.box("SN_LedBlue", 4, 4.6, 9, 13, 4.5, 6)
    mods.append(m)
    # SSD: flaches Modul mit Etikett
    m = Mesh("SM_SN_Mod_SSD")
    m.box("SN_Metal", 0, 2, -16, 8, -5, 5)
    m.box("SN_Accent", 2, 2.3, -14, 0, -3, 3)
    m.box("SN_LedGreen", 2, 2.6, 4, 6, 2, 3.5)
    mods.append(m)
    return mods


# =====================================================================================
# Schaltpult: schraege Bedienflaeche (35 Grad), 12 Plaetze
# =====================================================================================
TILT = math.radians(35.0)
N = (math.sin(TILT), 0.0, math.cos(TILT))
UP = (-math.cos(TILT), 0.0, math.sin(TILT))
C = (10.0, 0.0, 102.0)
FACE_W, FACE_H = 164.0, 76.0


def panel():
    m = Mesh("SM_SN_Panel")
    def at(s_up, y=0.0, s_n=0.0):
        return (C[0] + UP[0] * s_up + N[0] * s_n, y, C[2] + UP[2] * s_up + N[2] * s_n)
    front = at(-FACE_H / 2)        # unterer Rand der Flaeche
    back = at(FACE_H / 2)          # oberer Rand
    # Unterbau (Seitenprofil als Prisma)
    profile = [(-25, 0), (36, 0), (36, 6), (front[0] - 1, front[2] - 3), (back[0] + 1, back[2] - 3), (-25, back[2] - 3)]
    m.prism_y("SN_Body", profile, -82, 82)
    m.box("SN_Black", -22, 34, -80, 80, 0, 5)                   # Sockelleiste
    for y in (-84, 82):                                          # Seitenwangen orange
        m.prism_y("SN_Accent", [(-26, 0), (37, 0), (37, 6), (front[0] + 1, front[2] - 1), (back[0] - 1, back[2] + 1), (-26, back[2] + 1)], y, y + 2)
    # Bedienflaeche
    m.slab("SN_Metal", C, (0, -1, 0), UP, N, FACE_W, FACE_H, 3)
    # Platzmarkierungen (4 x 3)
    for row in range(3):
        for col in range(4):
            y = 1.5 * 37.5 - col * 37.5
            s = (1 - row) * 22.0
            ctr = (C[0] + UP[0] * s + N[0] * 0.15, y, C[2] + UP[2] * s + N[2] * 0.15)
            m.slab("SN_Bay", ctr, (0, -1, 0), UP, N, 35, 20, 0.1)
    # Rueckwand mit Statusleiste
    m.box("SN_Body", -25, -18, -82, 82, back[2] - 3, back[2] + 22)
    m.box("SN_Accent", -18, -17.4, -82, 82, back[2] + 16, back[2] + 22)
    for y in range(-76, 80, 12):
        m.box("SN_LedGreen", -17.4, -16.8, y, y + 4, back[2] + 6, back[2] + 9)
    net_port(m, -25, 0, 135, -1)                               # Netzwerkanschluss hinten
    return m


def panel_modules():
    mods = []
    # Knopf (rot)
    m = Mesh("SM_SN_Mod_Button")
    m.cylinder("SN_Metal", 0, 0, 0, 1.2, 6.5, 20)
    m.cylinder("SN_Red", 0, 0, 1.2, 4.5, 4.6, 20)
    mods.append(m)
    # Kippschalter
    m = Mesh("SM_SN_Mod_Switch")
    m.box("SN_Metal", -5, 5, -5, 5, 0, 1.5)
    m.cylinder("SN_Black", 0, 0, 1.5, 2.5, 2.5, 12)
    m.box("SN_Metal", -0.8, 0.8, -0.8, 0.8, 2.5, 10)
    m.cylinder("SN_Accent", 0, 0, 10, 11.5, 1.3, 10)
    mods.append(m)
    # Drehregler mit Zeiger
    m = Mesh("SM_SN_Mod_Knob")
    m.cylinder("SN_Metal", 0, 0, 0, 0.6, 7, 24)
    for k in range(9):                                            # Skala
        a = math.radians(-135 + 270 * k / 8) + math.pi
        x, y = 6 * math.cos(a), 6 * math.sin(a)
        m.box("SN_Black", x - 0.3, x + 0.3, y - 0.3, y + 0.3, 0.6, 0.9)
    m.cylinder("SN_Black", 0, 0, 0.6, 4.6, 4.2, 20)
    m.box("SN_Accent", -4.2, -1, -0.5, 0.5, 4.6, 5.1)           # Zeiger (lokal -X = oben)
    mods.append(m)
    # Mini-Bildschirm
    m = Mesh("SM_SN_Mod_Screen")
    m.box("SN_Black", -10, 10, -17.5, 17.5, 0, 1.5)
    m.box("SN_Screen", -9, 9, -16.5, 16.5, 1.5, 2.0)
    m.box("SN_Accent", 9.5, 10, -17.5, 17.5, 0, 1.5)
    mods.append(m)
    # Warnlampe: Glas ZUERST (Materialplatz 0 wird im Spiel eingefaerbt)
    m = Mesh("SM_SN_Mod_Lamp")
    m.cylinder("SN_Lamp", 0, 0, 1.2, 5.0, 3.6, 16)
    m.cylinder("SN_Lamp", 0, 0, 5.0, 6.0, 2.4, 16)
    m.cylinder("SN_Metal", 0, 0, 0, 1.2, 5.5, 16)
    mods.append(m)
    return mods

def net_port(m, x, y, z, dirx):
    """Netzwerkbuchse: Rahmen + blaue LED, zeigt nach dirx (+1 vorne / -1 hinten)"""
    d = dirx
    m.box("SN_Metal", min(x, x + 2.5 * d), max(x, x + 2.5 * d), y - 4, y + 4, z - 4, z + 4)
    m.box("SN_Black", min(x + 2.5 * d, x + 3 * d), max(x + 2.5 * d, x + 3 * d), y - 2.5, y + 2.5, z - 2.5, z + 2.5)
    m.box("SN_LedBlue", min(x + 2.5 * d, x + 3.2 * d), max(x + 2.5 * d, x + 3.2 * d), y + 2.8, y + 3.8, z + 2.8, z + 3.8)


# =====================================================================================
# Wand-Schaltpult (hochkant): senkrechte Bedienflaeche, 16 Plaetze (4 x 4)
# =====================================================================================
WALL_FACE_X = 20.0
WALL_C = (WALL_FACE_X, 0.0, 112.0)
WALL_ROW_STEP = 36.0


def wall_panel():
    m = Mesh("SM_SN_WallPanel")
    m.box("SN_Body", -20, 18, -80, 80, 6, 198)                 # Schrank
    m.box("SN_Black", -18, 16, -78, 78, 0, 6)                  # Sockel
    m.box("SN_Metal", -21, 19, -81, 81, 198, 202)              # Deckel
    for y in (-82, 80):                                          # Seitenwangen orange
        m.box("SN_Accent", -21, 20, y, y + 2, 0, 202)
    m.box("SN_Metal", 18, WALL_FACE_X, -78, 78, 35, 190)        # Bedienflaeche
    for row in range(4):
        for col in range(4):
            y = 1.5 * 37.5 - col * 37.5
            z = WALL_C[2] + (1.5 - row) * WALL_ROW_STEP
            m.box("SN_Bay", WALL_FACE_X, WALL_FACE_X + 0.1, y - 17.5, y + 17.5, z - 10, z + 10)
    m.box("SN_Accent", 18, 20.5, -80, 80, 191, 196)            # Kopfleiste
    for y in range(-72, 76, 12):
        m.box("SN_LedGreen", 20.5, 21.1, y, y + 4, 192, 195)
    m.box("SN_Black", 18, 21, -80, 80, 8, 30)                  # Fussblende
    for z in range(12, 28, 4):
        m.box("SN_Metal", 21, 21.4, -60, 60, z, z + 1.5)
    net_port(m, -20, 0, 180, -1)
    return m


# =====================================================================================
# Netzwerk-Adapter: kleines Geraet neben eine Maschine stellen
# =====================================================================================
def adapter():
    m = Mesh("SM_SN_Adapter")
    m.box("SN_Metal", -12, 12, -12, 12, 0, 3)                   # Fussplatte
    m.box("SN_Black", -8, 8, -8, 8, 3, 30)                      # Gehaeuse
    m.box("SN_Accent", -8.5, 8.5, -8.5, 8.5, 24, 27)            # Orange Band
    m.box("SN_Screen", 8, 8.3, -5.5, 5.5, 8, 20)                # Anzeige vorne
    m.box("SN_LedGreen", 8, 8.6, 3, 5, 21.5, 23)                # Status-LED
    m.box("SN_Metal", -3, 3, -3, 3, 30, 33)                     # Buchse oben
    m.box("SN_LedBlue", -1.5, 1.5, -1.5, 1.5, 33, 33.6)
    return m


# =====================================================================================
# Netzwerk-Verteiler: Mast zum Verlegen und Verzweigen von Kabeln
# =====================================================================================
def pole():
    m = Mesh("SM_SN_Pole")
    m.box("SN_Metal", -15, 15, -15, 15, 0, 4)
    m.box("SN_Black", -4, 4, -4, 4, 4, 180)
    m.box("SN_Accent", -4.4, 4.4, -4.4, 4.4, 30, 36)
    m.box("SN_Black", -9, 9, -9, 9, 180, 196)                   # Kopf
    m.box("SN_Accent", -9.4, 9.4, -9.4, 9.4, 182, 185)
    for (x, y) in ((9.2, 0), (-9.2, 0), (0, 9.2), (0, -9.2)):
        m.box("SN_LedBlue", x - 0.6, x + 0.6, y - 0.6, y + 0.6, 189, 193)
    m.box("SN_Metal", -3, 3, -3, 3, 196, 199)
    return m



# =====================================================================================
# Pult-Segmente (1 m breit), Bauteile werden frei auf die Flaeche gesetzt
# =====================================================================================
SEG_W = 100.0


def console():
    m = Mesh("SM_SN_Console")
    hw = SEG_W / 2
    def at(s_up, s_n=0.0):
        return (C[0] + UP[0] * s_up + N[0] * s_n, C[2] + UP[2] * s_up + N[2] * s_n)
    fx, fz = at(-FACE_H / 2)
    bx, bz = at(FACE_H / 2)
    profile = [(-25, 0), (36, 0), (36, 6), (fx - 1, fz - 3), (bx + 1, bz - 3), (-25, bz - 3)]
    m.prism_y("SN_Body", profile, -hw, hw)
    m.box("SN_Black", -22, 34, -hw + 1, hw - 1, 0, 5)
    m.slab("SN_Metal", C, (0, -1, 0), UP, N, SEG_W - 0.4, FACE_H, 3)
    # Rahmen der Flaeche (schmale Kanten oben/unten)
    m.slab("SN_Black", (C[0] + UP[0] * (FACE_H / 2 + 1.5), 0, C[2] + UP[2] * (FACE_H / 2 + 1.5)), (0, -1, 0), UP, N, SEG_W - 0.4, 3, 3.2)
    m.slab("SN_Accent", (C[0] - UP[0] * (FACE_H / 2 + 1.5), 0, C[2] - UP[2] * (FACE_H / 2 + 1.5)), (0, -1, 0), UP, N, SEG_W - 0.4, 3, 3.2)
    # Rueckwand mit Statusleiste
    m.box("SN_Body", -25, -18, -hw, hw, bz - 3, bz + 22)
    m.box("SN_Accent", -18, -17.4, -hw, hw, bz + 16, bz + 22)
    for y in range(-int(hw) + 6, int(hw) - 4, 12):
        m.box("SN_LedGreen", -17.4, -16.8, y, y + 4, bz + 6, bz + 9)
    net_port(m, -25, 0, 135, -1)
    return m


def console_wall():
    m = Mesh("SM_SN_ConsoleWall")
    hw = SEG_W / 2
    m.box("SN_Body", -20, 18, -hw, hw, 6, 198)
    m.box("SN_Black", -18, 16, -hw + 1, hw - 1, 0, 6)
    m.box("SN_Metal", -21, 19, -hw, hw, 198, 202)
    m.box("SN_Metal", 18, WALL_FACE_X, -hw + 0.2, hw - 0.2, 34, 190)
    m.box("SN_Accent", 18, 20.5, -hw, hw, 191, 196)
    for y in range(-int(hw) + 6, int(hw) - 4, 12):
        m.box("SN_LedGreen", 20.5, 21.1, y, y + 4, 192, 195)
    m.box("SN_Black", 18, 21, -hw, hw, 8, 30)
    net_port(m, -20, 0, 180, -1)
    return m


# =====================================================================================
# Grosser Bildschirm (3 m breit, auf Standfuessen); Bildflaeche zeigt nach +X
# Masse passen zu AScriptNetScreen (ScreenWidth 300, ScreenHeight 169, ScreenBottomZ 80, GlassX 6)
# =====================================================================================
SCR_W, SCR_H, SCR_Z0, SCR_GLASS = 300.0, 169.0, 80.0, 6.0


def big_screen():
    m = Mesh("SM_SN_BigScreen")
    hw = SCR_W / 2
    z0, z1 = SCR_Z0, SCR_Z0 + SCR_H
    m.box("SN_Screen", SCR_GLASS - 1, SCR_GLASS, -hw + 0.5, hw - 0.5, z0, z1)          # Bildflaeche
    m.box("SN_Body", -6, SCR_GLASS - 1, -hw, hw, z0 - 3, z1 + 3)                     # Gehaeuse
    m.box("SN_Black", SCR_GLASS - 1, SCR_GLASS + 0.4, -hw, hw, z1, z1 + 3)            # Rahmen oben
    m.box("SN_Accent", SCR_GLASS - 1, SCR_GLASS + 0.4, -hw, hw, z0 - 3, z0)           # Rahmen unten (orange)
    m.box("SN_Black", SCR_GLASS - 1, SCR_GLASS + 0.4, -hw, -hw + 0.5, z0, z1)
    m.box("SN_Black", SCR_GLASS - 1, SCR_GLASS + 0.4, hw - 0.5, hw, z0, z1)
    m.box("SN_Body", -14, -6, -70, 70, 120, 210)                                     # Elektronik hinten
    for y in range(-60, 61, 12):
        m.box("SN_LedGreen", -14.6, -14, y, y + 4, 196, 199)
    for y in (-100, 100):                                                            # Standfuesse
        m.box("SN_Metal", -12, -2, y - 6, y + 6, 4, z0 - 3)
        m.box("SN_Black", -40, 30, y - 10, y + 10, 0, 4)
    m.box("SN_Metal", -14, -6, -6, 6, 4, z0 - 3)                                    # Kabelsaeule
    m.box("SN_Black", -40, 30, -10, 10, 0, 4)
    net_port(m, -14, 0, 40, -1)
    return m


def extra_modules():
    mods = []
    # Zahlenanzeige (gruene Leuchtziffern)
    m = Mesh("SM_SN_Mod_Display")
    m.box("SN_Black", -5.5, 5.5, -11, 11, 0, 1.5)
    m.box("SN_Screen", -4.5, 4.5, -10, 10, 1.5, 1.8)
    mods.append(m)
    # Zeigerinstrument (Zeiger ist ein eigenes Modell)
    m = Mesh("SM_SN_Mod_Gauge")
    m.cylinder("SN_White", 0, 0, 1.6, 1.8, 7.5, 32)
    m.cylinder("SN_Black", 0, 0, 0, 1.6, 8.5, 32)
    for k in range(11):
        a = math.radians(-135 + 270 * k / 10) + math.pi
        x, y = 6.4 * math.cos(a), 6.4 * math.sin(a)
        mat = "SN_Red" if k >= 9 else "SN_Black"
        m.box(mat, x - 0.35, x + 0.35, y - 0.35, y + 0.35, 1.8, 1.95)
    m.box("SN_Accent", 3.2, 3.8, -1.6, 1.6, 1.8, 1.95)                               # Marke unten
    mods.append(m)
    m = Mesh("SM_SN_Mod_GaugeNeedle")
    m.box("SN_Red", -6.2, 0.8, -0.25, 0.25, 0, 0.25)                                  # zeigt nach -X (oben)
    m.cylinder("SN_Black", 0, 0, 0, 0.5, 0.8, 12)
    mods.append(m)
    # Beschriftungsschild
    m = Mesh("SM_SN_Mod_Label")
    m.box("SN_White", -3.2, 3.2, -10.6, 10.6, 0.6, 1.0)
    m.box("SN_Metal", -3.6, 3.6, -11, 11, 0, 0.6)
    mods.append(m)
    return mods


def wall_mount():
    """Netzwerk-Wandhalter: Grundplatte an der Flaeche (lokal X=0), Gehaeuse, Buchse vorne (+X)"""
    m = Mesh("SM_SN_WallMount")
    m.box("SN_Metal", 0, 1.5, -11, 11, -11, 11)        # Grundplatte
    for y in (-8, 8):                                   # Schrauben
        for z in (-8, 8):
            m.box("SN_Black", 1.5, 2.2, y - 1, y + 1, z - 1, z + 1)
    m.box("SN_Black", 1.5, 11, -7.5, 7.5, -7.5, 7.5)  # Gehaeuse
    m.box("SN_Accent", 1.5, 11, -7.8, 7.8, 5.5, 7.6)   # oranges Band
    m.box("SN_Metal", 11, 14, -4, 4, -4, 4)            # Buchse
    m.box("SN_LedBlue", 11, 11.6, -6.5, -5, -6.5, -5)  # Status-LED
    return m


def socket():
    """Netzwerkbuchse: sitzt am Anschlusspunkt, zeigt nach +X (vom Geraet weg)"""
    m = Mesh("SM_SN_Socket")
    m.cylinder("SN_Metal", 0, 0, -1.5, 0.8, 5.2, 20, axis="x")     # Flansch
    m.cylinder("SN_Black", 0, 0, 0.8, 3.6, 3.8, 20, axis="x")      # Buchsenkoerper
    m.cylinder("SN_Red", 0, 0, 3.0, 4.4, 4.3, 20, axis="x")        # roter Ring
    m.cylinder("SN_Black", 0, 0, 4.4, 4.9, 2.2, 16, axis="x")      # Steckeroeffnung
    m.box("SN_LedBlue", 0.8, 1.6, 4.6, 5.6, -0.5, 0.5)            # Status-LED
    return m


def cable_straight():
    """Gerades Netzwerkkabel: 1 m entlang +X ab dem Ursprung, schwarz mit zwei roten Streifen"""
    m = Mesh("SM_SN_CableStraight")
    r, sides = 2.0, 12
    for i in range(sides):
        a0 = 2 * math.pi * i / sides
        a1 = 2 * math.pi * (i + 1) / sides
        am = (a0 + a1) / 2
        mat = "SN_Red" if i % 6 in (1, 2) else "SN_Black"
        p = lambda a, x: (x, r * math.cos(a), r * math.sin(a))
        m.poly(mat, [p(a0, 0), p(a1, 0), p(a1, 100), p(a0, 100)], (0, math.cos(am), math.sin(am)))
    ring = lambda x: [(x, r * math.cos(2 * math.pi * i / sides), r * math.sin(2 * math.pi * i / sides)) for i in range(sides)]
    m.poly("SN_Black", ring(100), (1, 0, 0))
    m.poly("SN_Black", list(reversed(ring(0))), (-1, 0, 0))
    return m


def signal_pole():
    """Signalmast: Sockelkasten mit Buchse hinten, Mast, Leuchte oben"""
    m = Mesh("SM_SN_Signal")
    m.box("SN_Metal", -18, 18, -18, 18, 0, 3)                   # Fussplatte
    m.box("SN_Black", -15, 15, -15, 15, 3, 22)                  # Sockelkasten
    m.box("SN_Accent", -15.3, 15.3, -15.3, 15.3, 17, 20)
    m.cylinder("SN_Metal", 0, 0, 22, 180, 3.2, 12)              # Mast
    m.cylinder("SN_Black", 0, 0, 180, 186, 9, 16)               # Fassung
    m.cylinder("SN_Lamp", 0, 0, 186, 206, 7.5, 16)              # Leuchte
    m.cylinder("SN_Black", 0, 0, 206, 209, 9, 16)               # Kappe
    return m


def scanner():
    """Fahrzeug-Scanner: Sockel mit Buchse hinten, kurzer Mast, Sensorkopf"""
    m = Mesh("SM_SN_Scanner")
    m.box("SN_Metal", -28, 28, -28, 28, 0, 3)
    m.box("SN_Black", -25, 25, -25, 25, 3, 20)
    m.box("SN_Accent", -25.3, 25.3, -25.3, 25.3, 15, 18)
    m.cylinder("SN_Metal", 0, 0, 20, 110, 4, 12)
    m.box("SN_Black", -10, 14, -22, 22, 110, 130)              # Sensorkopf
    m.box("SN_Screen", 14, 14.6, -18, 18, 113, 127)             # Sensorfenster vorne
    m.box("SN_LedBlue", 14, 14.8, -20, -18.6, 126, 128)
    return m


def signal_lamp():
    """Farbige Leuchte fuer den Tripo-Signalmast (sitzt ueber der Glaskuppel)"""
    m = Mesh("SM_SN_SignalLamp")
    m.cylinder("SN_Lamp", 0, 0, 0, 18, 11.9, 20)
    return m


def antenna():
    """WLAN-Antenne: Sockel mit Netzwerkbuchse, Mast, Antennenkopf mit Staeben"""
    m = Mesh("SM_SN_Antenna")
    m.box("SN_Metal", -30, 30, -30, 30, 0, 8)                    # Fussplatte
    m.box("SN_Black", -16, 16, -16, 16, 8, 100)                  # Sockelkasten
    m.box("SN_Accent", -16.4, 16.4, -16.4, 16.4, 88, 92)
    m.box("SN_Screen", 16, 16.4, -10, 10, 104, 136)             # Kanalanzeige vorne
    m.box("SN_Metal", -16.4, -12, -6, 6, 50, 70)                 # Buchse hinten
    m.cylinder("SN_Metal", 0, 0, 100, 360, 4.5, 16)              # Mast
    m.cylinder("SN_Accent", 0, 0, 200, 206, 5.2, 16)
    m.cylinder("SN_Black", 0, 0, 340, 372, 9, 16)                # Kopf
    for k in range(3):                                           # Rundstrahler
        a = 2 * math.pi * k / 3
        x, y = 7 * math.cos(a), 7 * math.sin(a)
        m.cylinder("SN_Metal", x, y, 372, 440, 1.2, 8)
        m.cylinder("SN_LedBlue", x, y, 440, 444, 1.8, 8)
    m.box("SN_LedBlue", -9.4, 9.4, -9.4, 9.4, 360, 363)
    return m


if __name__ == "__main__":
    meshes = [computer(), rack(), panel(), wall_panel(), adapter(), pole(), console(), console_wall(), big_screen(), antenna(), wall_mount(), socket(), cable_straight(), signal_pole(), scanner(), signal_lamp()] \
        + rack_modules() + panel_modules() + extra_modules()
    for mesh in meshes:
        print(mesh.write())
