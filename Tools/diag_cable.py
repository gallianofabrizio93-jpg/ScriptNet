# Nur lesen: Material des Spiel-Kabels untersuchen -> diag_cable_log.txt
import os, unreal
HERE = os.path.dirname(os.path.abspath(__file__))
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
out = []
mesh = EAL.load_asset("/Game/FactoryGame/Buildable/Factory/PowerLine/Mesh/PowerLine_static")
for i, sm in enumerate(mesh.get_editor_property("static_materials")):
    m = sm.get_editor_property("material_interface")
    out.append("Slot {} {} -> {}".format(i, sm.get_editor_property("material_slot_name"), m.get_path_name() if m else None))
    cur = m
    depth = 0
    while cur and depth < 5:
        out.append("  " * depth + "  {} [{}]".format(cur.get_path_name(), cur.get_class().get_name()))
        try:
            for n in MEL.get_vector_parameter_names(cur): out.append("  " * depth + "    vec " + str(n))
            for n in MEL.get_scalar_parameter_names(cur): out.append("  " * depth + "    scal " + str(n))
            for n in MEL.get_texture_parameter_names(cur): out.append("  " * depth + "    tex " + str(n))
        except Exception as e:
            out.append("  ? " + str(e))
        if isinstance(cur, unreal.MaterialInstance):
            cur = cur.get_editor_property("parent")
        else:
            cur = None
        depth += 1
bp = EAL.load_asset("/Game/FactoryGame/Buildable/Factory/PowerLine/Build_PowerLine")
c = unreal.get_default_object(bp.generated_class())
for p in ["mWireMesh", "mWireMaterial", "mMaterial", "mWireMaterialInstance"]:
    try: out.append("{} = {}".format(p, c.get_editor_property(p)))
    except Exception as e: out.append("{} ? {}".format(p, e))
open(os.path.join(HERE, "diag_cable_log.txt"), "w", encoding="utf-8").write("\n".join(out))
