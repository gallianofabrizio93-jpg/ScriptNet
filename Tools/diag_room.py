# Diagnose: Wand-/Fundament-Masse und Parameter des Kabelmaterials.
import unreal, json, os, traceback
HERE = os.path.dirname(os.path.abspath(__file__))
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
out = {"structs": {}, "mat": {}, "err": []}
def vec(v): return [round(v.x, 2), round(v.y, 2), round(v.z, 2)]
NAMES = ["Build_Wall_Concrete_8x4", "Build_Wall_8x4_02", "Build_Wall_Window_Thin_8x4_01", "Build_Wall_Door_8x4_03_Steel",
         "Build_Foundation_ConcretePolished_8x1", "Build_Foundation_8x1_01", "Build_Wall_Window_8x4_05", "Build_Wall_Door_8x4_01_Steel"]
try:
    for path in EAL.list_assets("/Game/FactoryGame/Buildable/Building", True, False):
        name = path.split("/")[-1].split(".")[0]
        if name not in NAMES: continue
        try:
            bp = EAL.load_asset(path)
            cdo = unreal.get_default_object(bp.generated_class())
            e = {"clearance": [], "meshes": []}
            for c in cdo.get_editor_property("mClearanceData") or []:
                box = c.get_editor_property("clearance_box"); rel = c.get_editor_property("relative_transform")
                e["clearance"].append({"min": vec(box.min), "max": vec(box.max), "off": vec(rel.translation)})
            sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
            for h in sds.k2_gather_subobject_data_for_blueprint(bp):
                obj = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(sds.k2_find_subobject_data_from_handle(h))
                if isinstance(obj, unreal.StaticMeshComponent):
                    m = obj.get_editor_property("static_mesh")
                    if m:
                        b = m.get_bounding_box()
                        e["meshes"].append({"mesh": m.get_name(), "min": vec(b.min), "max": vec(b.max),
                                            "loc": vec(obj.get_editor_property("relative_location")),
                                            "yaw": obj.get_editor_property("relative_rotation").yaw})
            out["structs"][name] = e
        except Exception:
            out["err"].append(name + ": " + traceback.format_exc())
    for mp in ["/Game/FactoryGame/Buildable/Factory/PowerLine/Material/Powerline_Inst", "/ScriptNet/Materials/MI_SN_CableRB"]:
        mi = EAL.load_asset(mp)
        d = {}
        if mi:
            for n in MEL.get_vector_parameter_names(mi):
                c = MEL.get_material_instance_vector_parameter_value(mi, n); d[str(n)] = [round(c.r, 4), round(c.g, 4), round(c.b, 4), round(c.a, 4)]
            for n in MEL.get_scalar_parameter_names(mi):
                d[str(n)] = round(MEL.get_material_instance_scalar_parameter_value(mi, n), 4)
        out["mat"][mp] = d
    wm = EAL.load_asset("/Game/FactoryGame/Buildable/Factory/PowerLine/Mesh/PowerLine_static")
    if wm:
        b = wm.get_bounding_box(); out["wire_mesh"] = [vec(b.min), vec(b.max)]
    par = EAL.load_asset("/Game/FactoryGame/Buildable/Factory/PowerLine/Material/Powerline_Master")
    if par:
        try: out["master_wpo"] = str(par.get_editor_property("use_material_attributes"))
        except Exception: pass
except Exception:
    out["err"].append(traceback.format_exc())
json.dump(out, open(os.path.join(HERE, "diag_room.json"), "w"), indent=1)
