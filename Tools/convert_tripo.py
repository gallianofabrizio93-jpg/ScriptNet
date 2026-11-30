"""
Wandelt ein Tripo-GLB in ein OBJ (mit UVs) + Texturen fuer den Unreal-Import um.
Achsen: glTF (Y oben, Front +Z, Meter) -> Unreal (X vorne, Y rechts, Z oben, cm).
Schreibweise fuer den FBX-OBJ-Import wie in make_models.py: v = (X, -Y, Z).

Aufruf: python convert_tripo.py <datei.glb> <Name> <Breite_cm> [extra]
"""
import json
import os
import struct
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "models_tripo")


def load_glb(path):
    f = open(path, "rb").read()
    jl, _ = struct.unpack("<II", f[12:20])
    j = json.loads(f[20:20 + jl])
    off = 20 + jl
    bl, _ = struct.unpack("<II", f[off:off + 8])
    B = f[off + 8:off + 8 + bl]

    def acc(i):
        a = j["accessors"][i]
        bv = j["bufferViews"][a["bufferView"]]
        o = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
        comp = {5126: np.float32, 5125: np.uint32, 5123: np.uint16}[a["componentType"]]
        n = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[a["type"]]
        arr = np.frombuffer(B, dtype=comp, count=a["count"] * n, offset=o)
        return arr.reshape(a["count"], n) if n > 1 else arr

    prims = []
    for m in j["meshes"]:
        for p in m["primitives"]:
            prims.append((acc(p["attributes"]["POSITION"]), acc(p["attributes"]["NORMAL"]),
                          acc(p["attributes"]["TEXCOORD_0"]), acc(p["indices"]).astype(np.int64)))
    images = []
    for im in j.get("images", []):
        bv = j["bufferViews"][im["bufferView"]]
        o = bv.get("byteOffset", 0)
        images.append(B[o:o + bv["byteLength"]])
    mat = j["materials"][0]
    pbr = mat.get("pbrMetallicRoughness", {})
    tex_of = lambda t: j["textures"][t["index"]]["source"] if t else None
    roles = {
        "BaseColor": tex_of(pbr.get("baseColorTexture")),
        "MetalRough": tex_of(pbr.get("metallicRoughnessTexture")),
        "Normal": tex_of(mat.get("normalTexture")),
    }
    return prims, images, roles


def convert(glb, name, width_cm, extra_boxes=(), post=None, texmax=2048):
    """post(U, N) -> (U, N): optionale Nachbearbeitung in Unreal-Koordinaten (cm), z. B. drehen/verschieben/skalieren."""
    os.makedirs(OUT, exist_ok=True)
    prims, images, roles = load_glb(glb)
    P = np.concatenate([p[0] for p in prims])
    span_x = P[:, 0].max() - P[:, 0].min()
    s = width_cm / span_x                       # Meter -> cm inkl. Skalierung auf Zielbreite
    ymin = P[:, 1].min()

    lines = ["# ScriptNet Tripo " + name, "mtllib %s.mtl" % name, "o " + name, "usemtl T_" + name, "g T_" + name]
    vbase = 1
    allU = []
    for (Pp, Nn, UV, I) in prims:
        U = np.stack([Pp[:, 2] * s, -Pp[:, 0] * s, (Pp[:, 1] - ymin) * s], 1).astype(np.float64)
        Nu = np.stack([Nn[:, 2], -Nn[:, 0], Nn[:, 1]], 1).astype(np.float64)
        if post:
            U, Nu = post(U, Nu)
        allU.append(U)
        for u in U:
            lines.append("v %.4f %.4f %.4f" % (u[0], -u[1], u[2]))
        for t in UV:
            lines.append("vt %.6f %.6f" % (t[0], 1.0 - t[1]))
        for n in Nu:
            lines.append("vn %.5f %.5f %.5f" % (n[0], -n[1], n[2]))
        for t in I.reshape(-1, 3):
            a, b, c = (int(i) + vbase for i in t)
            lines.append("f %d/%d/%d %d/%d/%d %d/%d/%d" % (a, a, a, b, b, b, c, c, c))
        vbase += len(Pp)

    # Zusaetzliche Kaesten (z. B. Bildflaeche fuer den Live-Text), Koordinaten in Unreal-cm
    nidx = vbase
    for mat, (x0, x1, y0, y1, z0, z1) in extra_boxes:
        lines += ["usemtl " + mat, "g " + mat]
        corners = [(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
        Pi = lambda i, k, l: corners[i * 4 + k * 2 + l]
        faces = [((1, 0, 0), [Pi(1, 0, 0), Pi(1, 1, 0), Pi(1, 1, 1), Pi(1, 0, 1)]),
                 ((-1, 0, 0), [Pi(0, 1, 0), Pi(0, 0, 0), Pi(0, 0, 1), Pi(0, 1, 1)]),
                 ((0, 1, 0), [Pi(0, 1, 0), Pi(1, 1, 0), Pi(1, 1, 1), Pi(0, 1, 1)]),
                 ((0, -1, 0), [Pi(1, 0, 0), Pi(0, 0, 0), Pi(0, 0, 1), Pi(1, 0, 1)]),
                 ((0, 0, 1), [Pi(0, 0, 1), Pi(1, 0, 1), Pi(1, 1, 1), Pi(0, 1, 1)]),
                 ((0, 0, -1), [Pi(0, 1, 0), Pi(1, 1, 0), Pi(1, 0, 0), Pi(0, 0, 0)])]
        lines.append("vt 0.5 0.5")
        for nrm, vs in faces:
            for (x, y, z) in vs:
                lines.append("v %.4f %.4f %.4f" % (x, -y, z))
            lines.append("vn %.3f %.3f %.3f" % (nrm[0], -nrm[1], nrm[2]))
        # Index-Zaehler: Vertices/Normalen/UVs laufen getrennt
    # Flaechen der Kaesten (getrennte Zaehlung fuer v, vt, vn)
    out_lines = []
    v_count = sum(len(p[0]) for p in prims)
    vt_count = sum(len(p[2]) for p in prims)
    vn_count = sum(len(p[1]) for p in prims)
    box_lines = []
    k = 0
    for mat, box in extra_boxes:
        vt_count += 1
        for fi in range(6):
            vi = v_count + fi * 4 + 1
            vn = vn_count + fi + 1
            box_lines.append("f %d/%d/%d %d/%d/%d %d/%d/%d %d/%d/%d" % (
                vi, vt_count, vn, vi + 1, vt_count, vn, vi + 2, vt_count, vn, vi + 3, vt_count, vn))
        v_count += 24
        vn_count += 6
        k += 1
    lines += box_lines

    with open(os.path.join(OUT, name + ".obj"), "w") as f:
        f.write("\n".join(lines) + "\n")
    with open(os.path.join(OUT, name + ".mtl"), "w") as f:
        f.write("newmtl T_%s\nKd 0.8 0.8 0.8\n\n" % name)
        for mat, _ in extra_boxes:
            f.write("newmtl %s\nKd 0.1 0.1 0.1\n\n" % mat)

    # Texturen (max. 2048, PNG)
    for role, idx in roles.items():
        if idx is None:
            continue
        from io import BytesIO
        im = Image.open(BytesIO(images[idx]))
        im = im.convert("RGB")
        if max(im.size) > texmax:
            im = im.resize((texmax, texmax), Image.LANCZOS)
        im.save(os.path.join(OUT, "T_%s_%s.png" % (name, role)))
    A = np.concatenate(allU)
    bounds = (A[:, 0].min(), A[:, 0].max(), A[:, 1].min(), A[:, 1].max(), A[:, 2].min(), A[:, 2].max())
    print(name, "Grenzen X/Y/Z", [round(b, 1) for b in bounds])
    return bounds


if __name__ == "__main__":
    convert(sys.argv[1], sys.argv[2], float(sys.argv[3]))
