# ScriptNet: eigene Kategorie "ScriptNet" im Baumenue (linke Spalte) mit Unterkategorien.
# Wird von setup_v2.py am Ende ausgefuehrt, kann aber auch allein laufen:
#   py "C:/Users/Balle/SML/Mods/GameFeatures/ScriptNet/Tools/setup_category.py"
import os
import traceback
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = "/ScriptNet"
DIR = ROOT + "/BuildMenu"
LOG_PATH = os.path.join(HERE, "setup_category_log.txt")
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
_log = []


def log(msg):
    _log.append(str(msg))
    unreal.log("[ScriptNet Menue] " + str(msg))


# Unterkategorie -> (Anzeigename, Reihenfolge, Icon, [Descriptoren])
SUBS = [
    ("SC_SN_Computer", "Computer & Hardware", 1, "Computer",
     ["Desc_ScriptComputer", "Desc_ScriptRack", "Desc_SN_Micro"]),
    ("SC_SN_Network", "Netzwerk", 2, "Cable",
     ["Desc_SN_Cable", "Desc_SN_Adapter", "Desc_SN_Pole", "Desc_SN_WallMount", "Desc_SN_Antenna", "Desc_SN_Signal", "Desc_SN_Scanner", "Desc_SN_Splitter", "Desc_SN_Merger", "Desc_SN_Router", "Desc_SN_Speaker"]),
    ("SC_SN_Consoles", "Pulte", 3, "Console",
     ["Desc_SN_Console", "Desc_SN_ConsoleWall"]),
    ("SC_SN_Controls", "Pult-Bauteile", 4, "Button",
     ["Desc_SN_Mod_Button", "Desc_SN_Mod_Switch", "Desc_SN_Mod_Knob", "Desc_SN_Mod_Lamp",
      "Desc_SN_Mod_Display", "Desc_SN_Mod_Gauge", "Desc_SN_Mod_Label", "Desc_SN_Mod_EStop", "Desc_SN_Mod_Buzzer"]),
    ("SC_SN_Screens", "Bildschirme", 5, "BigScreen",
     ["Desc_SN_BigScreen", "Desc_SN_Mod_Screen", "Desc_SN_Mod_ScreenSmall"]),
]


def snake(name):
    out = ""
    for i, ch in enumerate(name):
        if ch.isupper() and i > 0 and not name[i - 1].isupper():
            out += "_"
        out += ch.lower()
    return out


def set_prop(obj, name, value):
    for n in (name, snake(name), snake(name[1:]) if name.startswith("m") else None):
        if not n:
            continue
        try:
            obj.set_editor_property(n, value)
            return True
        except Exception:
            pass
    log("  Eigenschaft nicht gesetzt: " + name)
    return False


def get_or_create_bp(path_dir, name, parent):
    path = path_dir + "/" + name
    if EAL.does_asset_exist(path):
        return EAL.load_asset(path)
    f = unreal.BlueprintFactory()
    f.set_editor_property("parent_class", parent)
    bp = AT.create_asset(name, path_dir, unreal.Blueprint, f)
    log("  angelegt: " + path)
    return bp


def cdo(bp):
    return unreal.get_default_object(bp.generated_class())


def compile_save(bp):
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    EAL.save_loaded_asset(bp)


def brush(tex):
    b = unreal.SlateBrush()
    try:
        b.set_editor_property("resource_object", tex)
        b.set_editor_property("image_size", unreal.Vector2D(64.0, 64.0))
    except Exception as e:
        log("  Brush: " + str(e))
    return b


def icon(name):
    p = ROOT + "/Icons/Icon_SN_" + name
    return EAL.load_asset(p) if EAL.does_asset_exist(p) else None


def main():
    log("=== ScriptNet Baumenue ===")
    cat_bp = get_or_create_bp(DIR, "Cat_ScriptNet", unreal.FGBuildCategory)
    c = cdo(cat_bp)
    set_prop(c, "mDisplayName", unreal.Text("ScriptNet"))
    set_prop(c, "mMenuPriority", 20.0)
    tex = icon("Computer")
    if tex:
        set_prop(c, "mCategoryIcon", brush(tex))
    compile_save(cat_bp)
    cat_cls = cat_bp.generated_class()

    for sc_name, disp, prio, icon_name, descs in SUBS:
        sc_bp = get_or_create_bp(DIR, sc_name, unreal.FGBuildSubCategory)
        sc = cdo(sc_bp)
        set_prop(sc, "mDisplayName", unreal.Text(disp))
        set_prop(sc, "mMenuPriority", float(prio))
        t = icon(icon_name)
        if t:
            set_prop(sc, "mCategoryIcon", brush(t))
        compile_save(sc_bp)
        sc_cls = sc_bp.generated_class()
        for i, d in enumerate(descs):
            path = ROOT + "/" + d
            if not EAL.does_asset_exist(path):
                log("  fehlt: " + path)
                continue
            dbp = EAL.load_asset(path)
            dc = cdo(dbp)
            set_prop(dc, "mCategory", cat_cls)
            set_prop(dc, "mSubCategories", [sc_cls])
            set_prop(dc, "mMenuPriority", float(i + 1))
            compile_save(dbp)
            log("  ok  {} -> {}".format(d, disp))
    log("=== FERTIG ===")


try:
    main()
except Exception:
    log("ABBRUCH:\n" + traceback.format_exc())
finally:
    with open(LOG_PATH, "w", encoding="utf-8") as f:
        f.write("\n".join(_log))
