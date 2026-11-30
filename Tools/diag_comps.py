# Nur lesen: listet alle Komponenten von Splitter/Merger (unsere und die des Spiels).
import os, traceback
import unreal
HERE = os.path.dirname(os.path.abspath(__file__))
out = []
EAL = unreal.EditorAssetLibrary
def flag(lib, fn, d):
    try:
        return bool(getattr(lib, fn)(d))
    except Exception:
        return "?"
def dump(path):
    out.append("=== " + path)
    try:
        bp = EAL.load_asset(path)
        sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
        lib = unreal.SubobjectDataBlueprintFunctionLibrary
        for h in sub.k2_gather_subobject_data_for_blueprint(bp):
            d = lib.get_data(h)
            o = lib.get_object(d)
            if not o:
                continue
            line = "  {} | {} | nativ={} geerbt={}".format(o.get_class().get_name(), o.get_name(),
                    flag(lib, "is_native_component", d), flag(lib, "is_inherited_component", d))
            if isinstance(o, unreal.SceneComponent):
                try:
                    line += " | loc={} scale={} vis={} hidden={}".format(o.get_editor_property("relative_location"),
                        o.get_editor_property("relative_scale3d"), o.get_editor_property("visible"),
                        o.get_editor_property("hidden_in_game"))
                except Exception as e:
                    line += " | (" + str(e) + ")"
                try:
                    p = o.get_attach_parent()
                    line += " | parent=" + (p.get_name() if p else "-")
                except Exception:
                    pass
            if isinstance(o, unreal.StaticMeshComponent):
                m = o.get_editor_property("static_mesh")
                line += " | mesh=" + (m.get_path_name() if m else "None")
                if m:
                    b = m.get_bounding_box()
                    line += " | min={} max={}".format(b.min, b.max)
                try:
                    line += " | mats=" + ",".join([(x.get_name() if x else "None") for x in o.get_editor_property("override_materials")])
                except Exception:
                    pass
            if isinstance(o, unreal.BoxComponent):
                try:
                    line += " | box=" + str(o.get_editor_property("box_extent"))
                except Exception:
                    pass
            out.append(line)
    except Exception:
        out.append(traceback.format_exc())
for p in ["/ScriptNet/Build_SN_Splitter", "/ScriptNet/Build_SN_Merger",
          "/Game/FactoryGame/Buildable/Factory/CA_SplitterProgrammable/Build_ConveyorAttachmentSplitterProgrammable"]:
    dump(p)
for mp in ["/Game/FactoryGame/Buildable/Factory/CA_SplitterProgrammable/Mesh/SM_ProgSplitter_01",
           "/Game/FactoryGame/Buildable/Factory/CA_MergerPriority/Mesh/SM_PriorityMerger_01"]:
    try:
        m = EAL.load_asset(mp)
        b = m.get_bounding_box()
        out.append("MESH {} min={} max={} mats={}".format(mp, b.min, b.max,
            ",".join([(s.material_interface.get_path_name() if s.material_interface else "None") + ":" + str(s.material_slot_name) for s in m.static_materials])))
    except Exception:
        out.append(traceback.format_exc())
# Instanz-Daten des Originals
try:
    c = unreal.load_class(None, "/Game/FactoryGame/Buildable/Factory/CA_SplitterProgrammable/Build_ConveyorAttachmentSplitterProgrammable.Build_ConveyorAttachmentSplitterProgrammable_C")
    d = unreal.get_default_object(c)
    for n in ["instance_data_cdo", "m_instance_data_cdo"]:
        try:
            idc = d.get_editor_property(n)
            out.append("InstanceDataCDO: " + str(idc))
            if idc:
                for inst in idc.get_editor_property("instances"):
                    out.append("   " + inst.export_text()[:600])
            break
        except Exception as e:
            out.append("  (" + n + ": " + str(e) + ")")
    for p in ["/ScriptNet/Build_SN_Splitter.Build_SN_Splitter_C", "/ScriptNet/Build_SN_Merger.Build_SN_Merger_C"]:
        d2 = unreal.get_default_object(unreal.load_class(None, p))
        for n in ["instance_data_cdo", "m_instance_data_cdo"]:
            try:
                idc = d2.get_editor_property(n)
                out.append(p + " InstanceDataCDO: " + str(idc))
                if idc:
                    for inst in idc.get_editor_property("instances"):
                        out.append("   " + inst.export_text()[:600])
                break
            except Exception as e:
                out.append("  (" + n + ": " + str(e) + ")")
except Exception:
    out.append(traceback.format_exc())
open(os.path.join(HERE, "diag_comps_log.txt"), "w", encoding="utf-8").write("\n".join(out))
