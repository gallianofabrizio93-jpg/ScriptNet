# Liest aus dem Mod-Projekt fuer alle Fabrikgebaeude des Spiels die Masse (Clearance) und die Anschluesse aus.
# Ausfuehren im Editor:  py "C:/Users/Balle/SML/Mods/GameFeatures/ScriptNet/Tools/dump_buildings.py"
import unreal, json, os, traceback

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "buildings_dump.json")
LOG = os.path.join(HERE, "dump_buildings_log.txt")
EAL = unreal.EditorAssetLibrary
_log = []
def log(s): _log.append(str(s))

ROOTS = ["/Game/FactoryGame/Buildable/Factory", "/Game/FactoryGame/Buildable/Building/Storage"]


def vec(v):
    return [round(v.x, 1), round(v.y, 1), round(v.z, 1)]


def get(o, n):
    try:
        return o.get_editor_property(n)
    except Exception:
        return None


def comp_info(bp):
    """Komponenten aus dem Blueprint (SCS): Name, Klasse, relative Lage"""
    res = []
    try:
        sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
        handles = sds.k2_gather_subobject_data_for_blueprint(bp)
        for h in handles:
            d = sds.k2_find_subobject_data_from_handle(h)
            obj = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(d)
            if not obj or not isinstance(obj, unreal.SceneComponent):
                continue
            cls = obj.get_class().get_name()
            loc = obj.get_editor_property("relative_location")
            rot = obj.get_editor_property("relative_rotation")
            e = {"name": obj.get_name(), "cls": cls, "loc": vec(loc), "yaw": round(rot.yaw, 1)}
            if isinstance(obj, unreal.StaticMeshComponent):
                m = obj.get_editor_property("static_mesh")
                if m:
                    b = m.get_bounding_box()
                    e["mesh"] = m.get_name()
                    e["bounds"] = [vec(b.min), vec(b.max)]
            res.append(e)
    except Exception as ex:
        log("  SCS-Fehler {}: {}".format(bp.get_name(), ex))
    return res


def main():
    out = {}
    for root in ROOTS:
        for path in EAL.list_assets(root, True, False):
            name = path.split("/")[-1].split(".")[0]
            if not name.startswith("Build_"):
                continue
            try:
                bp = EAL.load_asset(path)
                if not isinstance(bp, unreal.Blueprint):
                    continue
                gc = bp.generated_class()
                cdo = unreal.get_default_object(gc)
                if not isinstance(cdo, unreal.FGBuildable):
                    continue
                e = {"path": gc.get_path_name(), "parent": str(get(bp, "parent_class").get_name()) if get(bp, "parent_class") else ""}
                cl = get(cdo, "mClearanceData")
                boxes = []
                if cl:
                    for c in cl:
                        try:
                            box = c.get_editor_property("clearance_box")
                            rel = c.get_editor_property("relative_transform")
                            boxes.append({"min": vec(box.min), "max": vec(box.max), "off": vec(rel.translation)})
                        except Exception as ex:
                            boxes.append({"err": str(ex)})
                e["clearance"] = boxes
                e["comps"] = comp_info(bp)
                out[gc.get_name()] = e
            except Exception:
                log("Fehler bei {}:\n{}".format(path, traceback.format_exc()))
    with open(OUT, "w", encoding="utf-8") as f:
        json.dump(out, f, indent=1)
    log("Gebaeude: {}".format(len(out)))


try:
    main()
except Exception:
    log("ABBRUCH:\n" + traceback.format_exc())
finally:
    with open(LOG, "w", encoding="utf-8") as f:
        f.write("\n".join(_log))
