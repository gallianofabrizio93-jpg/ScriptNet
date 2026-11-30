# ScriptNet: neue Bauteile (Router, Lautsprecher, Kleinst-Computer, Not-Aus, Summer) im schwarzen Stil.
# Nutzt die Werkzeuge aus blender_parts.py (Model, export, render). Schreibt nach models_blender/stil und Tools/icons.
import bpy, os, math, traceback

HERE = r"C:\Users\Balle\SML\Mods\GameFeatures\ScriptNet\Tools"
_src = open(os.path.join(HERE, "blender_parts.py"), encoding="utf-8").read()
exec(_src.split("\nPARTS = [")[0])
LOG = []


def router():
    m = Model("SM_SN_B_Router")
    m.box("SN_Metal", -15, 15, -21, 21, 0, 1.4, 0.5)
    m.box("SN_Black", -13, 13, -19, 19, 1.4, 12.5, 1.0)
    m.box("SN_Body", -13.4, 13.4, -19.4, 19.4, 12.0, 13.6, 0.5)
    m.box("SN_Accent", 13.0, 13.3, -17, 17, 10.2, 10.8, 0.0)
    for i in range(6):                                   # Anschlussfelder vorne
        y = -13.5 + i * 4.6
        m.box("SN_Bay", 12.9, 13.25, y, y + 3.6, 3.2, 6.4, 0.0)
        m.box("SN_LedGreen" if i % 2 == 0 else "SN_LedBlue", 12.9, 13.3, y + 1.2, y + 2.4, 7.4, 8.0, 0.0)
    for y in range(-15, 16, 5):                          # Lueftungsschlitze oben
        m.box("SN_Bay", -8, 8, y - 0.9, y + 0.9, 13.5, 13.75, 0.0)
    for y in (-9.5, 9.5):                                # Sockel fuer die zwei Buchsen hinten
        m.box("SN_Body", -14.2, -12.6, y - 5.5, y + 5.5, 2.2, 11.6, 0.4)
    return m


def speaker():
    m = Model("SM_SN_B_Speaker")
    m.box("SN_Metal", -18, 18, -18, 18, 0, 3, 0.6)
    m.box("SN_Black", -14, 14, -14, 14, 3, 20, 1.2)
    m.box("SN_Accent", 14, 14.35, -11, 11, 15.6, 16.3, 0.0)
    m.box("SN_Body", -15.6, -13.6, -7, 7, 5, 17, 0.4)
    m.cyl("SN_Body", 0, 0, 20, 124, 3.6, 0.3)
    m.cyl("SN_Black", 0, 0, 120, 128, 6.5, 0.8)
    m.box("SN_Black", -9, 9, -3.2, 3.2, 126, 146, 1.0)   # Buegel
    m.cyl("SN_Black", 0, 146, -20, -6, 9.5, 0.8, 32, "x")           # Treiber hinten
    m.cyl("SN_Body", 0, 146, -6, 20, 9.5, 0.4, 36, "x", 0.0, 19.0)  # Trichter
    m.cyl("SN_Metal", 0, 146, 19.4, 21.2, 19.8, 0.4, 36, "x")       # Rand
    m.cyl("SN_Bay", 0, 146, 20.6, 21.45, 17.4, 0.0, 36, "x")        # Oeffnung
    m.cyl("SN_Black", 0, 146, 20.6, 22.4, 5.0, 0.5, 24, "x")        # Mitte
    m.box("SN_Accent", -19, -7, 9.4, 9.75, 145.6, 146.4, 0.0)
    m.box("SN_Accent", -19, -7, -9.75, -9.4, 145.6, 146.4, 0.0)
    return m


def micro():
    m = Model("SM_SN_B_Micro")
    m.box("SN_Metal", -16, 16, -16, 16, 0, 3, 0.6)
    m.box("SN_Black", -12, 12, -12, 12, 3, 18, 1.2)
    m.box("SN_Body", -13.6, -11.6, -7, 7, 5, 16, 0.4)
    m.cyl("SN_Body", 0, 0, 18, 92, 3.4, 0.3)
    m.box("SN_Black", -9, 9, -19, 19, 90, 138, 1.4)      # Steuerkasten
    m.box("SN_Body", 8.6, 10.2, -19.6, 19.6, 89.4, 138.6, 0.6)   # Frontrahmen
    m.box("SN_Screen", 10.1, 10.35, -15, 15, 112, 133, 0.0)       # kleines Display
    m.box("SN_Accent", 10.1, 10.4, -15, 15, 108.6, 109.2, 0.0)
    for i in range(4):                                   # Tasten
        y = -14 + i * 7.6
        m.box("SN_Key", 10.0, 10.9, y, y + 5.2, 99.5, 104.5, 0.3)
    m.box("SN_LedGreen", 10.1, 10.45, 12.6, 14.2, 94.0, 95.6, 0.0)
    m.box("SN_LedBlue", 10.1, 10.45, 9.6, 11.2, 94.0, 95.6, 0.0)
    for z in range(96, 134, 6):                          # Kuehlrippen an den Seiten
        m.box("SN_Bay", -6, 6, 19, 19.3, z, z + 2, 0.0)
        m.box("SN_Bay", -6, 6, -19.3, -19, z, z + 2, 0.0)
    m.box("SN_Body", -5, 5, -5, 5, 138, 140.5, 0.5)      # Sockel fuer den Stromanschluss oben
    return m


def mod_estop():
    m = Model("SM_SN_B_Mod_EStop")
    m.box("SN_Black", -7.5, 7.5, -7.5, 7.5, 0, 1.0, 0.5)
    m.cyl("SN_Accent", 0, 0, 1.0, 1.7, 6.6, 0.2, 40)
    m.cyl("SN_Metal", 0, 0, 1.7, 2.8, 4.6, 0.3, 36)
    m.cyl("SN_Black", 0, 0, 2.8, 5.2, 3.4, 0.2, 32)
    m.cyl("SN_Red", 0, 0, 5.2, 8.8, 6.4, 0.5, 40, "z", 2.6)
    return m


def mod_buzzer():
    m = Model("SM_SN_B_Mod_Buzzer")
    m.cyl("SN_Metal", 0, 0, 0, 1.2, 6.0, 0.35, 36)
    m.cyl("SN_Black", 0, 0, 1.2, 4.6, 5.0, 0.5, 36)
    m.cyl("SN_Bay", 0, 0, 4.55, 4.75, 1.3, 0.0, 20)
    for a in range(0, 360, 45):
        x, y = 3.1 * math.cos(math.radians(a)), 3.1 * math.sin(math.radians(a))
        m.cyl("SN_Bay", x, y, 4.55, 4.75, 0.7, 0.0, 12)
    m.box("SN_Accent", -5.2, -4.2, -0.3, 0.3, 2.4, 3.4, 0.0)
    return m


def icon(ob, path, view):
    sc = bpy.context.scene
    render(ob, path[:-4] + ".jpg", view, 256)
    try:
        sc.render.image_settings.file_format = 'PNG'
        img = bpy.data.images.load(path[:-4] + ".jpg")
        img.filepath_raw = path; img.file_format = 'PNG'; img.save()
        bpy.data.images.remove(img)
        os.remove(path[:-4] + ".jpg")
    except Exception:
        LOG.append("FEHLER Icon %s" % traceback.format_exc())


PARTS = [(router, "Router", (1.0, -0.8, 0.7)), (speaker, "Speaker", (1.0, -0.75, 0.4)), (micro, "Micro", (1.0, -0.75, 0.4)),
         (mod_estop, "EStop", (0.8, -0.7, 0.9)), (mod_buzzer, "Buzzer", (0.8, -0.7, 0.9))]
os.makedirs(os.path.join(HERE, "icons"), exist_ok=True)
done = []
for fn, short, view in PARTS:
    try:
        for o in list(bpy.data.objects):
            bpy.data.objects.remove(o, do_unlink=True)
        m = fn()
        ob = m.finish()
        export(ob, m.mats)
        render(ob, os.path.join(OUT, ob.name + ".jpg"), view)
        done.append(ob.name)
    except Exception:
        LOG.append("FEHLER %s" % traceback.format_exc())

try:
    import numpy as np
    T = 520
    sheet = np.zeros((2 * T, 3 * T, 4), dtype=np.float32); sheet[:, :, 3] = 1; sheet[:, :, :3] = 0.42
    for i, n in enumerate(done):
        img = bpy.data.images.load(os.path.join(OUT, n + ".jpg"))
        w, h = img.size
        buf = np.empty(w * h * 4, dtype=np.float32); img.pixels.foreach_get(buf)
        a = buf.reshape(h, w, 4)
        r, c = i // 3, i % 3
        sheet[(1 - r) * T:(1 - r) * T + T, c * T:c * T + T] = a[:T, :T]
        bpy.data.images.remove(img)
    out = bpy.data.images.new("sheet", 3 * T, 2 * T)
    out.pixels.foreach_set(sheet.ravel())
    out.filepath_raw = os.path.join(OUT, "Neu_0.jpg"); out.file_format = 'JPEG'; out.save()
    bpy.data.images.remove(out)
    LOG.append("BLATT " + ",".join(done))
except Exception:
    LOG.append("FEHLER Blatt %s" % traceback.format_exc())
open(os.path.join(HERE, "blender_parts2_log.txt"), "w").write("\n".join(LOG))
