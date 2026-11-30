# ScriptNet: eigene Icons importieren und allen Gebaeuden/Bauteilen zuweisen.
# Ausfuehren im Unreal Editor (Konsole, Modus "Cmd"):
#   py "C:/Users/Balle/SML/Mods/GameFeatures/ScriptNet/Tools/setup_icons.py"
import os
import traceback
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = "/ScriptNet"
ICON_DIR = ROOT + "/Icons"
LOG_PATH = os.path.join(HERE, "setup_icons_log.txt")
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
_log = []


def log(msg):
    _log.append(str(msg))
    unreal.log("[ScriptNet Icons] " + str(msg))


# Descriptor (Pfad ohne Endung) -> Icon-Name
MAPPING = {
    ROOT + "/Desc_ScriptComputer": "Computer",
    ROOT + "/Desc_ScriptRack": "Rack",
    ROOT + "/Desc_ScriptPanel": "Panel",
    ROOT + "/Desc_ScriptWallPanel": "WallPanel",
    ROOT + "/Desc_SN_Adapter": "Adapter",
    ROOT + "/Desc_SN_Router": "Router",
    ROOT + "/Desc_SN_Speaker": "Speaker",
    ROOT + "/Desc_SN_Micro": "Micro",
    ROOT + "/Desc_SN_Mod_EStop": "EStop",
    ROOT + "/Desc_SN_Mod_Buzzer": "Buzzer",
    ROOT + "/Desc_SN_Pole": "Pole",
    ROOT + "/Desc_SN_Cable": "Cable",
    ROOT + "/Desc_SN_Console": "Console",
    ROOT + "/Desc_SN_ConsoleWall": "ConsoleWall",
    ROOT + "/Desc_SN_Mod_Button": "Button",
    ROOT + "/Desc_SN_Mod_Switch": "Switch",
    ROOT + "/Desc_SN_Mod_Knob": "Knob",
    ROOT + "/Desc_SN_Mod_Screen": "Screen",
    ROOT + "/Desc_SN_Mod_ScreenSmall": "Screen",
    ROOT + "/Desc_SN_Mod_Lamp": "Lamp",
    ROOT + "/Desc_SN_Mod_Display": "Display",
    ROOT + "/Desc_SN_Mod_Gauge": "Gauge",
    ROOT + "/Desc_SN_Mod_Label": "Label",
    ROOT + "/Desc_SN_Mod_Monitor": "Monitor",
    ROOT + "/Desc_SN_Antenna": "Antenna",
    ROOT + "/Desc_SN_Signal": "Signal",
    ROOT + "/Desc_SN_Scanner": "Scanner",
    ROOT + "/Desc_SN_WallMount": "WallMount",
    ROOT + "/Desc_SN_Mod_Flush": "Flush",
    ROOT + "/Desc_SN_BigScreen": "BigScreen",
    ROOT + "/Items/Desc_SN_Handheld": "Handheld",
    ROOT + "/Items/Desc_SN_CPU": "CPU",
    ROOT + "/Items/Desc_SN_RAM": "RAM",
    ROOT + "/Items/Desc_SN_GPU": "GPU",
    ROOT + "/Items/Desc_SN_SSD": "SSD",
    ROOT + "/Items/Desc_SN_Button": "Button",
    ROOT + "/Items/Desc_SN_Switch": "Switch",
    ROOT + "/Items/Desc_SN_Knob": "Knob",
    ROOT + "/Items/Desc_SN_Screen": "Screen",
    ROOT + "/Items/Desc_SN_Lamp": "Lamp",
}


def import_icons():
    tasks = []
    names = sorted(f for f in os.listdir(os.path.join(HERE, "icons")) if f.endswith(".png"))
    for f in names:
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", os.path.join(HERE, "icons", f))
        t.set_editor_property("destination_path", ICON_DIR)
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", False)
        tasks.append(t)
    AT.import_asset_tasks(tasks)
    textures = {}
    for f in names:
        name = f[:-4]
        path = ICON_DIR + "/" + name
        tex = EAL.load_asset(path) if EAL.does_asset_exist(path) else None
        if not isinstance(tex, unreal.Texture2D):
            log("  FEHLER Icon nicht importiert: " + name)
            continue
        for prop, val in (("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON),
                          ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS),
                          ("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI),
                          ("srgb", True)):
            try:
                tex.set_editor_property(prop, val)
            except Exception as e:
                log("  Hinweis {}.{}: {}".format(name, prop, e))
        EAL.save_loaded_asset(tex)
        textures[name.replace("Icon_SN_", "")] = tex
    log("Icons importiert: {}".format(", ".join(sorted(textures.keys()))))
    return textures


def set_icon(desc_path, tex):
    if not EAL.does_asset_exist(desc_path):
        log("  fehlt: " + desc_path)
        return
    bp = EAL.load_asset(desc_path)
    cdo = unreal.get_default_object(bp.generated_class())
    ok = True
    for prop in ("small_icon", "persistent_big_icon", "big_icon"):
        try:
            cdo.set_editor_property(prop, tex)
        except Exception:
            try:
                cdo.set_editor_property("m" + "".join(p.capitalize() for p in prop.split("_")), tex)
            except Exception as e:
                if prop != "big_icon":
                    ok = False
                    log("  FEHLER {} {}: {}".format(desc_path, prop, e))
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    EAL.save_loaded_asset(bp)
    if ok:
        log("  ok  " + desc_path.split("/")[-1])


def set_schematic_icon(tex):
    path = ROOT + "/Schematic_ScriptNet"
    if not EAL.does_asset_exist(path):
        return
    bp = EAL.load_asset(path)
    cdo = unreal.get_default_object(bp.generated_class())
    try:
        brush = cdo.get_editor_property("schematic_icon")
        brush.set_editor_property("resource_object", tex)
        cdo.set_editor_property("schematic_icon", brush)
        log("  ok  Schematic-Icon")
    except Exception as e:
        log("  Schematic-Icon: " + str(e))
    for prop in ("small_schematic_icon",):
        try:
            cdo.set_editor_property(prop, tex)
        except Exception:
            pass
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    EAL.save_loaded_asset(bp)


def main():
    log("=== ScriptNet Icons ===")
    textures = import_icons()
    for desc, icon in MAPPING.items():
        tex = textures.get(icon)
        if tex:
            set_icon(desc, tex)
    if "Computer" in textures:
        set_schematic_icon(textures["Computer"])
    log("=== FERTIG ===")


try:
    main()
except Exception:
    log("ABBRUCH:\n" + traceback.format_exc())
finally:
    with open(LOG_PATH, "w", encoding="utf-8") as f:
        f.write("\n".join(_log))
