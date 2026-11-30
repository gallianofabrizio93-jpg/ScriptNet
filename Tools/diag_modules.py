# Nur lesen: listet Komponenten und Meshes aller Pult-Bauteile -> diag_modules_log.txt
import os, unreal
HERE = os.path.dirname(os.path.abspath(__file__))
EAL = unreal.EditorAssetLibrary
sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
lib = unreal.SubobjectDataBlueprintFunctionLibrary
out = []
for k in ["Button", "Switch", "Knob", "Screen", "Lamp", "Display", "Gauge", "Label"]:
    p = "/ScriptNet/Modules/Build_SN_Mod_" + k
    bp = EAL.load_asset(p)
    if not bp:
        out.append(k + ": FEHLT"); continue
    out.append("== " + k)
    for h in sub.k2_gather_subobject_data_for_blueprint(bp):
        d = lib.get_data(h); o = lib.get_object(d)
        if not o: continue
        line = "  {} [{}] native={}".format(o.get_name(), o.get_class().get_name(), lib.is_native_component(d))
        if isinstance(o, unreal.StaticMeshComponent):
            m = o.get_editor_property("static_mesh")
            line += " mesh=" + (m.get_path_name() if m else "None") + " vis=" + str(o.get_editor_property("visible")) \
                    + " hidden=" + str(o.get_editor_property("hidden_in_game")) + " loc=" + str(o.get_editor_property("relative_location"))
        out.append(line)
    c = unreal.get_default_object(bp.generated_class())
    for prop in ["mHologramClass", "ModuleType", "NeedleMesh"]:
        try: out.append("  " + prop + " = " + str(c.get_editor_property(prop)))
        except Exception as e: out.append("  " + prop + " ? " + str(e))
for s in ["Display", "Gauge", "Label", "Button"]:
    d = EAL.load_blueprint_class("/ScriptNet/Desc_SN_Mod_" + s)
    if d:
        out.append("Desc " + s + " -> " + str(unreal.get_default_object(d).get_editor_property("mBuildableClass")))
open(os.path.join(HERE, "diag_modules_log.txt"), "w", encoding="utf-8").write("\n".join(out))
