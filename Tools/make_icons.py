"""
Rendert Icons (256x256 PNG, transparent) aus den ScriptNet-Modellen von make_models.py.
Einfacher Software-Renderer: Orthografische Ansicht schraeg von vorne oben,
Flaechen nach Tiefe sortiert, Licht von oben-vorne. Ergebnis in Tools/icons/.
"""
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

import make_models as mm

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "icons")
SIZE = 256
SS = 4  # Supersampling

# Farben wie im Spiel (Basisfarbe, leuchtend?)
COLORS = {
    "SN_Body": ((0.16, 0.18, 0.20), False),
    "SN_Accent": ((0.98, 0.45, 0.08), False),
    "SN_Metal": ((0.62, 0.64, 0.68), False),
    "SN_Black": ((0.07, 0.075, 0.08), False),
    "SN_Screen": ((0.03, 0.22, 0.12), True),
    "SN_Key": ((0.20, 0.21, 0.23), False),
    "SN_LedBlue": ((0.25, 0.55, 1.0), True),
    "SN_LedGreen": ((0.3, 1.0, 0.45), True),
    "SN_Glass": ((0.25, 0.35, 0.40), False),
    "SN_Bay": ((0.05, 0.05, 0.06), False),
    "SN_PCB": ((0.05, 0.40, 0.18), False),
    "SN_Red": ((0.95, 0.12, 0.08), False),
    "SN_Lamp": ((1.0, 0.75, 0.10), True),
}


def view_matrix(yaw_deg, pitch_deg):
    """Kamera blickt aus Richtung (yaw, pitch) auf das Modell. Liefert Rechts-, Oben-, Blickvektor."""
    y = math.radians(yaw_deg)
    p = math.radians(pitch_deg)
    to_cam = np.array([math.cos(p) * math.cos(y), math.cos(p) * math.sin(y), math.sin(p)])
    fwd = -to_cam
    up_world = np.array([0.0, 0.0, 1.0])
    right = np.cross(up_world, fwd)   # Unreal: linkshaendig -> fuer den Betrachter korrekt gespiegelt
    right /= np.linalg.norm(right)
    up = np.cross(fwd, right)
    up /= np.linalg.norm(up)
    return right, up, fwd


def render(mesh, path, yaw=30.0, pitch=24.0, extra_draw=None):
    right, up, fwd = view_matrix(yaw, pitch)
    light = np.array([0.45, -0.35, 0.82])
    light /= np.linalg.norm(light)

    faces = []
    for mat, polys in mesh.groups.items():
        base, glow = COLORS.get(mat, ((0.5, 0.5, 0.5), False))
        for verts, normal in polys:
            v = np.array(verts, dtype=float)
            n = np.array(normal, dtype=float)
            if np.dot(n, -fwd) <= 0.0:     # Rueckseite
                continue
            shade = 1.0 if glow else 0.35 + 0.65 * max(0.0, float(np.dot(n, light)))
            col = tuple(int(255 * min(1.0, c * shade)) for c in base)
            depth = float(np.mean(v @ fwd))
            faces.append((depth, v, col))

    if not faces:
        return
    allv = np.concatenate([f[1] for f in faces])
    px = allv @ right
    py = allv @ up
    minx, maxx, miny, maxy = px.min(), px.max(), py.min(), py.max()
    span = max(maxx - minx, maxy - miny)
    scale = (SIZE * SS * 0.86) / span
    cx = (minx + maxx) / 2
    cy = (miny + maxy) / 2
    W = SIZE * SS

    def proj(v):
        return [(W / 2 + (float(p @ right) - cx) * scale, W / 2 - (float(p @ up) - cy) * scale) for p in v]

    img = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    for depth, v, col in sorted(faces, key=lambda f: -f[0]):
        pts = proj(v)
        d.polygon(pts, fill=col + (255,))
        d.line(pts + [pts[0]], fill=tuple(max(0, c - 25) for c in col) + (255,), width=max(1, SS // 2))

    if extra_draw:
        extra_draw(d, W)

    # weicher Schatten/Kontur fuer bessere Lesbarkeit auf dunklem und hellem Grund
    alpha = img.split()[3]
    shadow = Image.new("RGBA", img.size, (0, 0, 0, 0))
    shadow.putalpha(alpha.filter(ImageFilter.GaussianBlur(SS * 3)).point(lambda a: int(a * 0.55)))
    out = Image.alpha_composite(shadow, img)
    out = out.resize((SIZE, SIZE), Image.LANCZOS)
    out.save(path)


def cable_icon(path):
    """Kabelrolle (kein Modell vorhanden)"""
    W = SIZE * SS
    img = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    c = W // 2
    for i, r in enumerate(range(int(W * 0.40), int(W * 0.16), -int(W * 0.035))):
        col = (30, 32, 36, 255) if i % 2 == 0 else (55, 58, 64, 255)
        d.ellipse([c - r, c - r * 0.78, c + r, c + r * 0.78], outline=col, width=int(W * 0.03))
    d.ellipse([c - W * 0.13, c - W * 0.10, c + W * 0.13, c + W * 0.10], fill=(250, 115, 20, 255))
    # Stecker mit blauer LED
    d.rectangle([W * 0.70, W * 0.62, W * 0.88, W * 0.74], fill=(160, 165, 172, 255))
    d.rectangle([W * 0.86, W * 0.65, W * 0.90, W * 0.71], fill=(60, 140, 255, 255))
    d.line([(W * 0.62, W * 0.55), (W * 0.72, W * 0.68)], fill=(30, 32, 36, 255), width=int(W * 0.03))
    img = img.resize((SIZE, SIZE), Image.LANCZOS)
    img.save(path)


def main():
    os.makedirs(OUT, exist_ok=True)
    jobs = {
        "Icon_SN_Computer": (mm.computer(), 28, 22),
        "Icon_SN_Rack": (mm.rack(), 30, 18),
        "Icon_SN_Panel": (mm.panel(), 28, 30),
        "Icon_SN_WallPanel": (mm.wall_panel(), 28, 14),
        "Icon_SN_Adapter": (mm.adapter(), 32, 26),
        "Icon_SN_Pole": (mm.pole(), 30, 16),
        "Icon_SN_Console": (mm.console(), 30, 30),
        "Icon_SN_ConsoleWall": (mm.console_wall(), 30, 14),
    }
    rack_mods = mm.rack_modules()      # CPU, RAM, GPU, SSD: Front zeigt +X
    for name, m in zip(["CPU", "RAM", "GPU", "SSD"], rack_mods):
        jobs["Icon_SN_" + name] = (m, 40, 20)
    panel_mods = mm.panel_modules()    # Knopf, Schalter, Regler, Bildschirm, Lampe: Oberseite +Z
    for name, m in zip(["Button", "Switch", "Knob", "Screen", "Lamp"], panel_mods):
        jobs["Icon_SN_" + name] = (m, 30, 52)
    for name, (mesh, yaw, pitch) in jobs.items():
        render(mesh, os.path.join(OUT, name + ".png"), yaw, pitch)
        print(name)
    cable_icon(os.path.join(OUT, "Icon_SN_Cable.png"))
    print("Icon_SN_Cable")


if __name__ == "__main__":
    main()
