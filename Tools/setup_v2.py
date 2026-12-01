# ScriptNet Stufe 2: Modelle, Materialien, Hardware-Gehaeuse, Schaltpult, Bauteile.
# Ausfuehren im Unreal Editor (Konsole, Modus "Cmd"):
#   py "C:/Users/Balle/SML/Mods/GameFeatures/ScriptNet/Tools/setup_v2.py"
# Wiederholbar: vorhandene Assets werden aktualisiert.

import os
import traceback
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = "/ScriptNet"
LOG_PATH = os.path.join(HERE, "setup_v2_log.txt")
_log = []

AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary


def log(msg):
    _log.append(str(msg))
    unreal.log("[ScriptNet v2] " + str(msg))


def snake(name):
    out = ""
    for i, ch in enumerate(name):
        if ch.isupper() and i > 0 and not name[i - 1].isupper():
            out += "_"
        out += ch.lower()
    return out


def names_for(name):
    c = [name, snake(name)]
    if len(name) > 1 and name[0] in "mb" and name[1].isupper():
        c.append(snake(name[1:]))
    return c


def set_prop(obj, name, value, quiet=False):
    last = None
    for c in names_for(name):
        try:
            obj.set_editor_property(c, value)
            if not quiet:
                log("  ok  {}.{}".format(obj.get_name(), name))
            return True
        except Exception as e:
            last = e
    log("  FEHLER {}.{}: {}".format(obj.get_name(), name, last))
    return False


def get_prop(obj, name):
    for c in names_for(name):
        try:
            return obj.get_editor_property(c)
        except Exception:
            pass
    return None


def load_cls(path, required=True):
    cls = EAL.load_blueprint_class(path) if EAL.does_asset_exist(path) else None
    if not cls and required:
        log("  FEHLER Klasse fehlt: " + path)
    return cls


def cdo(cls):
    return unreal.get_default_object(cls)


def get_or_create_bp(path_dir, name, parent):
    path = path_dir + "/" + name
    if EAL.does_asset_exist(path):
        return EAL.load_asset(path)
    f = unreal.BlueprintFactory()
    f.set_editor_property("parent_class", parent)
    bp = AT.create_asset(name, path_dir, None, f)
    log("angelegt: " + path)
    return bp


def compile_save(bp):
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    EAL.save_loaded_asset(bp)


def item_amount(cls, n):
    ia = unreal.ItemAmount()
    ia.set_editor_property("item_class", cls)
    ia.set_editor_property("amount", n)
    return ia


def part(name):
    return load_cls("/Game/FactoryGame/Resource/Parts/{0}/Desc_{0}".format(name), required=False)


# ------------------------------------------------------------------ Materialien

MAT_DIR = ROOT + "/Materials"
COLORS = {
    #              Farbe                  Emissive Metallic Roughness
    "SN_Body":   ((0.030, 0.032, 0.036),   0.0,   0.2,  0.55),
    "SN_Accent": ((0.95, 0.32, 0.02),      0.0,   0.2,  0.40),
    "SN_Metal":  ((0.35, 0.36, 0.38),      0.0,   0.9,  0.35),
    "SN_Black":  ((0.010, 0.010, 0.012),   0.0,   0.1,  0.60),
    "SN_Screen": ((0.0, 0.012, 0.008),     0.12,   0.0,  0.20),
    "SN_Key":    ((0.055, 0.057, 0.062),   0.0,   0.0,  0.50),
    "SN_LedBlue":  ((0.10, 0.35, 1.0),     4.0,   0.0,  0.30),
    "SN_LedGreen": ((0.15, 1.0, 0.30),     4.0,   0.0,  0.30),
    "SN_Glass":  ((0.20, 0.35, 0.45),      0.3,   0.0,  0.10),
    "SN_Bay":    ((0.005, 0.005, 0.006),   0.0,   0.2,  0.70),
    "SN_PCB":    ((0.03, 0.25, 0.08),      0.0,   0.1,  0.50),
    "SN_Red":    ((0.75, 0.03, 0.02),      0.15,  0.0,  0.35),
    "SN_Lamp":   ((1.0, 0.8, 0.1),         0.0,   0.0,  0.20),
    "SN_White":  ((0.85, 0.86, 0.84),      0.0,   0.0,  0.55),
}


def make_master():
    path = MAT_DIR + "/M_SN_Master"
    if EAL.does_asset_exist(path):
        return EAL.load_asset(path)
    mat = AT.create_asset("M_SN_Master", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("two_sided", True)
    col = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -600, -100)
    col.set_editor_property("parameter_name", "Color")
    col.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1))
    emi = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -600, 150)
    emi.set_editor_property("parameter_name", "Emissive")
    emi.set_editor_property("default_value", 0.0)
    mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, 100)
    met = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -600, 300)
    met.set_editor_property("parameter_name", "Metallic")
    met.set_editor_property("default_value", 0.5)
    rou = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -600, 400)
    rou.set_editor_property("parameter_name", "Roughness")
    rou.set_editor_property("default_value", 0.5)
    MEL.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_expressions(col, "", mul, "A")
    MEL.connect_material_expressions(emi, "", mul, "B")
    MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(met, "", unreal.MaterialProperty.MP_METALLIC)
    MEL.connect_material_property(rou, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    log("angelegt: " + path)
    return mat


def make_instances(master):
    mis = {}
    for name, (c, e, m, r) in COLORS.items():
        path = MAT_DIR + "/MI_" + name
        if EAL.does_asset_exist(path):
            mi = EAL.load_asset(path)
        else:
            f = unreal.MaterialInstanceConstantFactoryNew()
            mi = AT.create_asset("MI_" + name, MAT_DIR, unreal.MaterialInstanceConstant, f)
        mi.set_editor_property("parent", master)
        MEL.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(c[0], c[1], c[2], 1))
        MEL.set_material_instance_scalar_parameter_value(mi, "Emissive", e)
        MEL.set_material_instance_scalar_parameter_value(mi, "Metallic", m)
        MEL.set_material_instance_scalar_parameter_value(mi, "Roughness", r)
        MEL.update_material_instance(mi)
        EAL.save_loaded_asset(mi)
        mis[name] = mi
    log("Materialien: {}".format(len(mis)))
    return mis


# ------------------------------------------------------------------ Modelle

MESH_DIR = ROOT + "/Meshes"
MESHES = ["SM_SN_Computer", "SM_SN_Rack", "SM_SN_Panel", "SM_SN_WallPanel", "SM_SN_Adapter", "SM_SN_Pole",
          "SM_SN_Console", "SM_SN_ConsoleWall",
          "SM_SN_Mod_CPU", "SM_SN_Mod_RAM", "SM_SN_Mod_GPU", "SM_SN_Mod_SSD",
          "SM_SN_Mod_Button", "SM_SN_Mod_Switch", "SM_SN_Mod_Knob", "SM_SN_Mod_Screen", "SM_SN_Mod_Lamp",
          "SM_SN_BigScreen", "SM_SN_Mod_Display", "SM_SN_Mod_Gauge", "SM_SN_Mod_GaugeNeedle", "SM_SN_Mod_Label",
          "SM_SN_Antenna", "SM_SN_WallMount", "SM_SN_Socket", "SM_SN_CableStraight", "SM_SN_Signal", "SM_SN_Scanner", "SM_SN_SignalLamp"]
MAIN = {"SM_SN_Computer", "SM_SN_Rack", "SM_SN_Panel", "SM_SN_WallPanel", "SM_SN_Adapter", "SM_SN_Pole",
        "SM_SN_Console", "SM_SN_ConsoleWall",
        "SM_SN_Mod_Button", "SM_SN_Mod_Switch", "SM_SN_Mod_Knob", "SM_SN_Mod_Screen", "SM_SN_Mod_Lamp",
        "SM_SN_BigScreen", "SM_SN_Mod_Display", "SM_SN_Mod_Gauge", "SM_SN_Mod_Label", "SM_SN_Antenna", "SM_SN_WallMount", "SM_SN_Socket", "SM_SN_CableStraight", "SM_SN_Signal", "SM_SN_Scanner"}


def import_meshes(mis):
    # Reste eines fehlgeschlagenen Interchange-Imports entfernen
    try:
        for a in EAL.list_assets(MESH_DIR, True, False):
            n = str(a).split(".")[-1]
            if n.startswith("SN_"):
                EAL.delete_asset(str(a).split(".")[0])
    except Exception as e:
        log("  Aufraeumen: " + str(e))
    tasks = []
    for name in MESHES:
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", os.path.join(HERE, "models", name + ".obj"))
        t.set_editor_property("destination_path", MESH_DIR)
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", True)
        try:
            ui = unreal.FbxImportUI()
            ui.set_editor_property("import_mesh", True)
            ui.set_editor_property("import_as_skeletal", False)
            ui.set_editor_property("import_materials", False)
            ui.set_editor_property("import_textures", False)
            ui.set_editor_property("import_animations", False)
            ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
            smd = ui.get_editor_property("static_mesh_import_data")
            smd.set_editor_property("combine_meshes", True)
            smd.set_editor_property("generate_lightmap_u_vs", True)
            smd.set_editor_property("auto_generate_collision", False)
            t.set_editor_property("options", ui)
            t.set_editor_property("factory", unreal.FbxFactory())
        except Exception as e:
            log("  FBX-Importer nicht verfuegbar: " + str(e))
        tasks.append(t)
    if tasks:
        for cv in ("Interchange.FeatureFlags.Import.OBJ 0", "Interchange.FeatureFlags.Import.FBX 0"):
            try:
                unreal.SystemLibrary.execute_console_command(None, cv)
            except Exception as e:
                log("  CVar: " + str(e))
        AT.import_asset_tasks(tasks)
    try:
        log("Inhalt Meshes: " + ", ".join(sorted(str(a).split(".")[-1] for a in EAL.list_assets(MESH_DIR, True, False))))
    except Exception as e:
        log("Meshes-Liste: " + str(e))

    meshes = {}
    sme = None
    try:
        sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    except Exception:
        pass
    for name in MESHES:
        path = MESH_DIR + "/" + name
        mesh = EAL.load_asset(path) if EAL.does_asset_exist(path) else None
        if not isinstance(mesh, unreal.StaticMesh):
            log("  FEHLER Modell nicht importiert: " + name + " -> " + str(mesh))
            continue
        # Materialien nach Slot-Namen zuweisen
        mats = mesh.get_editor_property("static_materials")
        new = []
        for sm in mats:
            slot = str(sm.get_editor_property("material_slot_name"))
            key = next((k for k in COLORS if slot == k or slot.endswith(k) or k in slot), None)
            if key:
                sm.set_editor_property("material_interface", mis[key])
            else:
                log("  Slot ohne Material: {} / {}".format(name, slot))
            new.append(sm)
        mesh.set_editor_property("static_materials", new)
        # Kollision fuer die grossen Modelle
        if name in MAIN:
            try:
                if sme:
                    sme.remove_collisions(mesh)
                    sme.add_simple_collisions(mesh, unreal.ScriptingCollisionShapeType.BOX)
                else:
                    unreal.EditorStaticMeshLibrary.add_simple_collisions(mesh, unreal.ScriptingCollisionShapeType.BOX)
            except Exception as e:
                log("  Kollision {}: {}".format(name, e))
        EAL.save_loaded_asset(mesh)
        bb = mesh.get_bounding_box()
        log("  Modell {}: Slots {} | Groesse min {} max {}".format(
            name, len(new), [round(v, 1) for v in (bb.min.x, bb.min.y, bb.min.z)], [round(v, 1) for v in (bb.max.x, bb.max.y, bb.max.z)]))
        meshes[name] = mesh
    return meshes


# ------------------------------------------------------------------ Bauteile (Items)

ITEM_DIR = ROOT + "/Items"
ITEMS = [
    # key,      Name,               Beschreibung,                                   Icon-Vorlage,      Rezept
    ("CPU",    "ScriptNet CPU",     "Prozessor fuer das Hardware-Gehaeuse. Jede CPU laesst Skripte schneller laufen.", "AIlimiter",
        [("CircuitBoard", 2), ("HighSpeedWire", 8)]),
    ("RAM",    "ScriptNet RAM-Riegel", "Arbeitsspeicher: jeder Riegel gibt Skripten 16 MB mehr Speicher.", "HighSpeedConnector",
        [("CircuitBoard", 1), ("Wire", 10)]),
    ("GPU",    "ScriptNet Grafikkarte", "Steuert Bildschirme: jede Grafikkarte versorgt 2 Schaltpulte.", "ComputerSuper",
        [("CircuitBoard", 3), ("HighSpeedWire", 12), ("Plastic", 4)]),
    ("SSD",    "ScriptNet SSD",     "Speicher fuer Skriptdateien und dauerhafte Daten (200 Eintraege je SSD).", "CircuitBoard",
        [("CircuitBoard", 1), ("Plastic", 2)]),
    ("Button", "Pult-Knopf",        "Druckknopf fuer das Schaltpult.", "Rubber",
        [("IronPlate", 2), ("Wire", 2)]),
    ("Switch", "Pult-Kippschalter", "An/Aus-Schalter fuer das Schaltpult.", "Stator",
        [("IronRod", 2), ("Wire", 2)]),
    ("Knob",   "Pult-Drehregler",   "Stufenloser Regler fuer das Schaltpult.", "Rotor",
        [("IronPlate", 2), ("IronScrew", 6)]),
    ("Screen", "Pult-Mini-Bildschirm", "Kleiner Bildschirm fuer Werte und Temperaturen.", "Computer",
        [("CircuitBoard", 1), ("HighSpeedWire", 4)]),
    ("Lamp",   "Pult-Warnlampe",    "Farbige Signallampe fuer das Schaltpult.", "CrystalOscillator",
        [("QuartzCrystal", 2), ("Wire", 2)]),
]


def make_items(producers):
    items = {}
    recipes = []
    for key, disp, desc, icon_src, cost in ITEMS:
        bp = get_or_create_bp(ITEM_DIR, "Desc_SN_" + key, unreal.FGItemDescriptor)
        compile_save(bp)
        cls = bp.generated_class()
        d = cdo(cls)
        set_prop(d, "mDisplayName", unreal.Text(disp), quiet=True)
        set_prop(d, "mDescription", unreal.Text(desc), quiet=True)
        src = part(icon_src)
        if src:
            for p in ["mSmallIcon", "mPersistentBigIcon", "mConveyorMesh", "mCategory"]:
                v = get_prop(cdo(src), p)
                if v is not None:
                    set_prop(d, p, v, quiet=True)
        compile_save(bp)
        items[key] = cls

        rbp = get_or_create_bp(ITEM_DIR, "Recipe_SN_" + key, unreal.FGRecipe)
        compile_save(rbp)
        rc = cdo(rbp.generated_class())
        ing = []
        for pname, n in cost:
            pc = part(pname)
            if pc:
                ing.append(item_amount(pc, n))
            else:
                log("  Zutat fehlt: " + pname)
        set_prop(rc, "mIngredients", ing, quiet=True)
        set_prop(rc, "mProduct", [item_amount(cls, 1)], quiet=True)
        set_prop(rc, "mManufactoringDuration", 8.0, quiet=True)
        set_prop(rc, "mProducedIn", producers, quiet=True)
        compile_save(rbp)
        recipes.append(rbp.generated_class())
    log("Bauteile: {}".format(", ".join(items.keys())))
    return items, recipes


# ------------------------------------------------------------------ Gebaeude

def _lib_flag(lib, fn, data):
    try:
        return bool(getattr(lib, fn)(data))
    except Exception:
        return False


def find_component(bp, comp_class):
    sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    lib = unreal.SubobjectDataBlueprintFunctionLibrary
    for h in sub.k2_gather_subobject_data_for_blueprint(bp):
        data = lib.get_data(h)
        obj = lib.get_object(data)
        # nur eigene Blueprint-Komponenten (nicht die aus C++ geerbten)
        if obj and obj.get_class() == comp_class.static_class() and not _lib_flag(lib, "is_native_component", data) \
                and not _lib_flag(lib, "is_inherited_component", data):
            return obj
    return None


def root_handle(bp):
    sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    lib = unreal.SubobjectDataBlueprintFunctionLibrary
    handles = sub.k2_gather_subobject_data_for_blueprint(bp)
    for h in handles:
        data = lib.get_data(h)
        if _lib_flag(lib, "is_root_component", data):
            return h
    return handles[1] if len(handles) > 1 else handles[0]


def ensure_component(bp, comp_class, name):
    obj = find_component(bp, comp_class)
    if obj:
        return obj
    sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    lib = unreal.SubobjectDataBlueprintFunctionLibrary
    parent = root_handle(bp)
    params = unreal.AddNewSubobjectParams(parent_handle=parent, new_class=comp_class, blueprint_context=bp)
    h, fail = sub.add_new_subobject(params)
    try:
        sub.rename_subobject(h, unreal.Text(name))
    except Exception:
        pass
    return lib.get_object(lib.get_data(h))

def apply_vanilla_instance_transform(comp, van_bp_path):
    """Setzt Lage/Drehung des Modells so, wie das Originalgebaeude sein Modell zeigt (Instanz-Daten)."""
    t = None
    try:
        name = van_bp_path.split("/")[-1]
        c = unreal.load_class(None, van_bp_path + "." + name + "_C")
        idc = unreal.get_default_object(c).get_editor_property("m_instance_data_cdo")
        insts = idc.get_editor_property("instances") if idc else []
        if insts:
            t = insts[0].get_editor_property("relative_transform")
    except Exception as e:
        log("  Hinweis Instanz-Daten: " + str(e))
    if t is not None:
        loc = t.translation
        rot = t.rotation.rotator()
        scl = t.scale3d
    else:
        loc, rot, scl = unreal.Vector(0.0, 0.0, -55.0), unreal.Rotator(0.0, 0.0, 180.0), unreal.Vector(1.0, 1.0, 1.0)
        log("  Instanz-Daten nicht lesbar - Standardlage (0,0,-55), 180 Grad")
    comp.set_editor_property("relative_location", loc)
    comp.set_editor_property("relative_rotation", rot)
    comp.set_editor_property("relative_scale3d", scl)
    log("  Modell-Lage wie im Spiel: {} | {} | {}".format(loc, rot, scl))
    return loc


def clearance(x0, x1, y0, y1, z0, z1):
    try:
        box = unreal.Box(unreal.Vector(x0, y0, z0), unreal.Vector(x1, y1, z1))
        try:
            return unreal.FGClearanceData(clearance_box=box)
        except Exception:
            c = unreal.FGClearanceData()
            c.import_text("(ClearanceBox=(Min=(X={},Y={},Z={}),Max=(X={},Y={},Z={}),IsValid=True))".format(x0, y0, z0, x1, y1, z1))
            return c
    except Exception as e:
        log("  Clearance uebersprungen: " + str(e))
        return None


def setup_building(bp, mesh, name, desc, clr, extra=None):
    comp = ensure_component(bp, unreal.StaticMeshComponent, "Mesh")
    if comp and mesh:
        set_prop(comp, "StaticMesh", mesh, quiet=True)
    compile_save(bp)
    b = cdo(bp.generated_class())
    set_prop(b, "mDisplayName", unreal.Text(name), quiet=True)
    set_prop(b, "mDescription", unreal.Text(desc), quiet=True)
    if clr is not None:
        set_prop(b, "mClearanceData", [clr])
    for k, v in (extra or {}).items():
        set_prop(b, k, v)
    compile_save(bp)
    return bp.generated_class()


def make_desc_and_recipe(build_cls, short, name, desc, cost, van_desc, build_gun, hidden=False):
    dbp = get_or_create_bp(ROOT, "Desc_" + short, unreal.FGBuildingDescriptor)
    compile_save(dbp)
    d = cdo(dbp.generated_class())
    set_prop(d, "mBuildableClass", build_cls, quiet=True)
    set_prop(d, "mDisplayName", unreal.Text(name), quiet=True)
    set_prop(d, "mDescription", unreal.Text(desc), quiet=True)
    if van_desc:
        for p in ["mSmallIcon", "mPersistentBigIcon", "mCategory", "mSubCategories", "mMenuPriority"]:
            v = get_prop(cdo(van_desc), p)
            if v is not None:
                set_prop(d, p, v, quiet=True)
    compile_save(dbp)

    rbp = get_or_create_bp(ROOT, "Recipe_" + short, unreal.FGRecipe)
    compile_save(rbp)
    r = cdo(rbp.generated_class())
    set_prop(r, "mIngredients", [item_amount(part(p), n) for p, n in cost if part(p)], quiet=True)
    set_prop(r, "mProduct", [item_amount(dbp.generated_class(), 1)], quiet=True)
    if hidden:
        # nicht mehr im Baumenue; schon gebaute bleiben im Spielstand erhalten
        set_prop(r, "mProducedIn", [], quiet=True)
    elif build_gun:
        set_prop(r, "mProducedIn", [build_gun], quiet=True)
    compile_save(rbp)
    return rbp.generated_class()


def main():
    log("=== ScriptNet Setup (Stufe 3: Netzwerk) ===")
    master = make_master()
    mis = make_instances(master)
    meshes = import_meshes(mis)

    build_gun = load_cls("/Game/FactoryGame/Equipment/BuildGun/BP_BuildGun")
    van_build = load_cls("/Game/FactoryGame/Buildable/Factory/LightsControlPanel/Build_LightsControlPanel")
    van_desc = load_cls("/Game/FactoryGame/Buildable/Factory/LightsControlPanel/Desc_LightsControlPanel")
    producers = []
    for p in ["/Game/FactoryGame/Buildable/Factory/AssemblerMk1/Build_AssemblerMk1",
              "/Game/FactoryGame/Buildable/-Shared/WorkBench/BP_WorkBenchComponent",
              "/Game/FactoryGame/Buildable/-Shared/WorkBench/BP_WorkshopComponent"]:
        c = load_cls(p, required=False)
        if c:
            producers.append(c)
    log("Herstellung in: {}".format([c.get_name() for c in producers]))

    items, item_recipes = make_items(producers)

    holo = get_prop(cdo(van_build), "mHologramClass") if van_build else None
    widget_slot = unreal.ScriptNetSlotWidget.static_class()

    # --- Computer: neues Modell
    log("--- Computer")
    comp_bp = EAL.load_asset(ROOT + "/Build_ScriptComputer")
    comp_cls = setup_building(comp_bp, meshes.get("SM_SN_Computer"), "ScriptNet Computer",
                              "Programmierbarer Lua-Computer mit Monitor. Per Netzwerkkabel mit Hardware-Gehaeuse (CPU + RAM), Schaltpulten und Adaptern verbinden.",
                              clearance(-42, 42, -92, 92, 0, 158))

    # --- Hardware-Gehaeuse
    log("--- Rack")
    rack_bp = get_or_create_bp(ROOT, "Build_ScriptRack", unreal.ScriptNetRack)
    rack_cls = setup_building(rack_bp, meshes.get("SM_SN_Rack"), "ScriptNet Hardware-Gehaeuse",
                              "Server-Rack mit 8 Einschueben fuer CPU, RAM, Grafikkarte und SSD.",
                              clearance(-33, 37, -33, 33, 0, 195),
                              {"mIsUseable": True, "mInteractWidgetSoftClass": widget_slot,
                               "ModuleMeshes": [meshes.get(n) for n in ["SM_SN_Mod_CPU", "SM_SN_Mod_RAM", "SM_SN_Mod_GPU", "SM_SN_Mod_SSD"]],
                               "AcceptedItems": [items[k] for k in ["CPU", "RAM", "GPU", "SSD"]],
                               "mHologramClass": holo})

    # --- Schaltpult
    log("--- Panel")
    panel_bp = get_or_create_bp(ROOT, "Build_ScriptPanel", unreal.ScriptNetPanel)
    panel_cls = setup_building(panel_bp, meshes.get("SM_SN_Panel"), "ScriptNet Schaltpult",
                               "Modulares Bedienpult mit 12 Plaetzen fuer Knoepfe, Schalter, Regler, Bildschirme und Lampen.",
                               clearance(-27, 44, -85, 85, 0, 127),
                               {"mIsUseable": True, "mInteractWidgetSoftClass": widget_slot,
                                "ModuleMeshes": [meshes.get(n) for n in ["SM_SN_Mod_Button", "SM_SN_Mod_Switch", "SM_SN_Mod_Knob", "SM_SN_Mod_Screen", "SM_SN_Mod_Lamp"]],
                                "AcceptedItems": [items[k] for k in ["Button", "Switch", "Knob", "Screen", "Lamp"]],
                                "mHologramClass": holo})

    rack_recipe = make_desc_and_recipe(rack_cls, "ScriptRack", "ScriptNet Hardware-Gehaeuse",
                                       "Server-Rack fuer CPU, RAM, Grafikkarte und SSD.",
                                       [("SteelPlate", 10), ("Wire", 20)], van_desc, build_gun)
    panel_recipe = make_desc_and_recipe(panel_cls, "ScriptPanel", "ScriptNet Schaltpult",
                                        "Modulares Bedienpult fuer deine Skripte.",
                                        [("IronPlate", 15), ("Wire", 25)], van_desc, build_gun)

    # --- Wand-Schaltpult (hochkant)
    log("--- WallPanel")
    wall_bp = get_or_create_bp(ROOT, "Build_ScriptWallPanel", unreal.ScriptNetWallPanel)
    wall_cls = setup_building(wall_bp, meshes.get("SM_SN_WallPanel"), "ScriptNet Wand-Schaltpult",
                              "Hochkant stehendes Bedienpult mit 16 Plaetzen fuer Knoepfe, Schalter, Regler, Bildschirme und Lampen.",
                              clearance(-21, 22, -83, 83, 0, 203),
                              {"mIsUseable": True, "mInteractWidgetSoftClass": widget_slot,
                               "ModuleMeshes": [meshes.get(n) for n in ["SM_SN_Mod_Button", "SM_SN_Mod_Switch", "SM_SN_Mod_Knob", "SM_SN_Mod_Screen", "SM_SN_Mod_Lamp"]],
                               "AcceptedItems": [items[k] for k in ["Button", "Switch", "Knob", "Screen", "Lamp"]],
                               "mHologramClass": holo})
    wall_recipe = make_desc_and_recipe(wall_cls, "ScriptWallPanel", "ScriptNet Wand-Schaltpult",
                                       "Hochkant stehendes Bedienpult mit 16 Plaetzen.",
                                       [("IronPlate", 20), ("Wire", 30)], van_desc, build_gun)

    # --- Netzwerk-Adapter
    log("--- Adapter")
    adapter_bp = get_or_create_bp(ROOT, "Build_SN_Adapter", unreal.ScriptNetAdapter)
    adapter_cls = setup_building(adapter_bp, meshes.get("SM_SN_Adapter"), "ScriptNet Netzwerk-Adapter",
                                 "Direkt neben eine Maschine stellen (max. 3 m). Koppelt sich automatisch und schickt ihre Daten ins Netzwerk.",
                                 clearance(-12, 12, -12, 12, 0, 34),
                                 {"mHologramClass": unreal.ScriptNetAdapterHologram.static_class(), "mIsUseable": True})
    adapter_recipe = make_desc_and_recipe(adapter_cls, "SN_Adapter", "ScriptNet Netzwerk-Adapter",
                                          "Koppelt eine Maschine an das ScriptNet-Netzwerk.",
                                          [("IronPlate", 2), ("Wire", 6)], van_desc, build_gun)

    # --- Netzwerk-Verteiler
    log("--- Pole")
    pole_bp = get_or_create_bp(ROOT, "Build_SN_Pole", unreal.ScriptNetPole)
    pole_cls = setup_building(pole_bp, meshes.get("SM_SN_Pole"), "ScriptNet Netzwerk-Verteiler",
                              "Mast zum Verlegen und Verzweigen von Netzwerkkabeln (bis zu 10 Kabel).",
                              clearance(-15, 15, -15, 15, 0, 199),
                              {"mHologramClass": holo, "ConnectorLocation": unreal.Vector(0.0, 0.0, 197.0)})
    pole_recipe = make_desc_and_recipe(pole_cls, "SN_Pole", "ScriptNet Netzwerk-Verteiler",
                                       "Mast fuer Netzwerkkabel.",
                                       [("IronRod", 3), ("Wire", 4)], van_desc, build_gun)

    # --- WLAN-Antenne
    log("--- Antenne")
    ant_bp = get_or_create_bp(ROOT, "Build_SN_Antenna", unreal.ScriptNetAntenna)
    ant_cls = setup_building(ant_bp, meshes.get("SM_SN_Antenna"), "ScriptNet WLAN-Antenne",
                             "Verbindet Netzwerke ohne Kabel: alle Antennen auf demselben Kanal bis 1 km Abstand bilden ein Netzwerk. "
                             "Mit E Kanal wechseln (1-8). Per Kabel mit dem eigenen Netzwerk verbinden.",
                             clearance(-30, 30, -30, 30, 0, 444),
                             {"mHologramClass": holo, "mIsUseable": True})
    ant_recipe = make_desc_and_recipe(ant_cls, "SN_Antenna", "ScriptNet WLAN-Antenne",
                                      "Kabellose Verbindung zwischen ScriptNet-Netzwerken.",
                                      [("CircuitBoard", 2), ("QuartzCrystal", 6), ("SteelPipe", 8), ("HighSpeedWire", 10)], van_desc, build_gun)

    # --- Netzwerk-Wandhalter (Wand/Decke)
    log("--- Wandhalter")
    wm_bp = get_or_create_bp(ROOT, "Build_SN_WallMount", unreal.ScriptNetPole)
    # Modell: der normale Wand-Stromanschluss aus Satisfactory (vorerst), Kabel endet an dessen Steckpunkt
    van_wm = "/Game/FactoryGame/Buildable/Factory/PowerPoleWall/Mesh/SM_PowerPoleWall_MK1"
    wm_mesh = EAL.load_asset(van_wm) if EAL.does_asset_exist(van_wm) else None
    if not wm_mesh:
        log("  Vanilla-Wandanschluss nicht gefunden, nehme eigenes Modell")
    wm_cls = setup_building(wm_bp, wm_mesh or meshes.get("SM_SN_WallMount"), "ScriptNet Netzwerk-Wandhalter",
                            "Kabelhalter fuer Waende, Decken, Fundamente und Traeger. Rastet im 25-cm-Raster ein, "
                            "damit Netzwerkkabel sauber an Waenden und Decken entlanglaufen.",
                            clearance(0, 90, -20, 20, -20, 20) if wm_mesh else clearance(0, 14, -11, 11, -11, 11),
                            {"mHologramClass": unreal.ScriptNetWallMountHologram.static_class(),
                             "ConnectorLocation": unreal.Vector(80.0, 0.0, 0.0) if wm_mesh else unreal.Vector(14.0, 0.0, 0.0)})
    wm_recipe = make_desc_and_recipe(wm_cls, "SN_WallMount", "ScriptNet Netzwerk-Wandhalter",
                                     "Halter zum Verlegen von Netzwerkkabeln an Waenden und Decken.",
                                     [("IronPlate", 1), ("Wire", 2)], van_desc, build_gun)

    # --- Weiche: Kopie des programmierbaren Splitters, aber mit unserer Klasse (Netzwerkbuchse + Zaehler)
    log("--- Splitter")
    spl_recipe = None
    van_spl = "/Game/FactoryGame/Buildable/Factory/CA_SplitterProgrammable/Build_ConveyorAttachmentSplitterProgrammable"
    van_spl_desc = load_cls("/Game/FactoryGame/Buildable/Factory/CA_SplitterProgrammable/Desc_ConveyorAttachmentSplitterProgrammable", required=False)
    try:
        spl_path = ROOT + "/Build_SN_Splitter"
        if not EAL.does_asset_exist(spl_path):
            if EAL.does_asset_exist(van_spl):
                EAL.duplicate_asset(van_spl, spl_path)
                log("angelegt (Kopie des Spiel-Splitters): " + spl_path)
            else:
                log("  FEHLER: Spiel-Splitter nicht gefunden: " + van_spl)
        if EAL.does_asset_exist(spl_path):
            spl_bp = EAL.load_asset(spl_path)
            spl_comp = ensure_component(spl_bp, unreal.StaticMeshComponent, "Mesh")
            # Modell des Spiels (programmierbarer Splitter). Das Original zeigt es ueber Instanz-Daten, die beim
            # Kopieren verloren gehen - deshalb hier als normale Modell-Komponente eintragen.
            van_spl_mesh = "/Game/FactoryGame/Buildable/Factory/CA_SplitterProgrammable/Mesh/SM_ProgSplitter_01"
            if spl_comp and EAL.does_asset_exist(van_spl_mesh):
                set_prop(spl_comp, "StaticMesh", EAL.load_asset(van_spl_mesh))
                log("  Modell des Spiels: SM_ProgSplitter_01")
                apply_vanilla_instance_transform(spl_comp, van_spl)
            else:
                log("  FEHLER: Spiel-Modell nicht gefunden: " + van_spl_mesh)
            try:
                unreal.BlueprintEditorLibrary.reparent_blueprint(spl_bp, unreal.ScriptNetSplitter)
            except Exception as e:
                log("  Hinweis Elternklasse: " + str(e))
            compile_save(spl_bp)
            sb = cdo(spl_bp.generated_class())
            set_prop(sb, "mDisplayName", unreal.Text("ScriptNet Splitter"), quiet=True)
            set_prop(sb, "mDescription", unreal.Text(
                "Programmierbarer Splitter mit Netzwerkbuchse. Per Skript: splitter:setOutput(\"links\", \"Eisenplatte\"). "
                "Ausgaenge von der Eingangsseite gesehen: links, mitte, rechts."), quiet=True)
            set_prop(sb, "ConnectorLocation", unreal.Vector(0.0, 0.0, 72.0))
            compile_save(spl_bp)
            log("  Elternklasse: " + str(spl_bp.generated_class().get_super_class().get_name() if hasattr(spl_bp.generated_class(), "get_super_class") else "?"))
            spl_recipe = make_desc_and_recipe(spl_bp.generated_class(), "SN_Splitter", "ScriptNet Splitter",
                                              "Programmierbarer Splitter, den das Netzwerk steuert.",
                                              [("IronPlate", 4), ("Wire", 8), ("Cable", 4)], van_spl_desc or van_desc, build_gun)
    except Exception:
        log("  FEHLER Weiche: " + traceback.format_exc())

    # --- Sammler: Kopie des Prioritaets-Mergers mit unserer Klasse (Netzwerkbuchse)
    log("--- Sammler")
    mrg_recipe = None
    van_mrg = "/Game/FactoryGame/Buildable/Factory/CA_MergerPriority/Build_ConveyorAttachmentMergerPriority"
    van_mrg_desc = load_cls("/Game/FactoryGame/Buildable/Factory/CA_MergerPriority/Desc_ConveyorAttachmentMergerPriority", required=False)
    try:
        mrg_path = ROOT + "/Build_SN_Merger"
        if not EAL.does_asset_exist(mrg_path):
            if EAL.does_asset_exist(van_mrg):
                EAL.duplicate_asset(van_mrg, mrg_path)
                log("angelegt (Kopie des Spiel-Mergers): " + mrg_path)
            else:
                log("  FEHLER: Spiel-Merger nicht gefunden: " + van_mrg)
        if EAL.does_asset_exist(mrg_path):
            mrg_bp = EAL.load_asset(mrg_path)
            mrg_comp = ensure_component(mrg_bp, unreal.StaticMeshComponent, "Mesh")
            van_mrg_mesh = "/Game/FactoryGame/Buildable/Factory/CA_MergerPriority/Mesh/SM_PriorityMerger_01"
            if mrg_comp and EAL.does_asset_exist(van_mrg_mesh):
                set_prop(mrg_comp, "StaticMesh", EAL.load_asset(van_mrg_mesh))
                log("  Modell des Spiels: SM_PriorityMerger_01")
                apply_vanilla_instance_transform(mrg_comp, van_mrg)
            else:
                log("  FEHLER: Spiel-Modell nicht gefunden: " + van_mrg_mesh)
            try:
                unreal.BlueprintEditorLibrary.reparent_blueprint(mrg_bp, unreal.ScriptNetMerger)
            except Exception as e:
                log("  Hinweis Elternklasse: " + str(e))
            compile_save(mrg_bp)
            mb = cdo(mrg_bp.generated_class())
            set_prop(mb, "mDisplayName", unreal.Text("ScriptNet Merger"), quiet=True)
            set_prop(mb, "mDescription", unreal.Text(
                "Merger mit Netzwerkbuchse. Per Skript: merger:setPriority(\"links\", 1) - 1 = dieser Eingang zuerst. "
                "Eingaenge in Flussrichtung gesehen: links, mitte, rechts."), quiet=True)
            set_prop(mb, "ConnectorLocation", unreal.Vector(0.0, 0.0, 72.0))
            compile_save(mrg_bp)
            mrg_recipe = make_desc_and_recipe(mrg_bp.generated_class(), "SN_Merger", "ScriptNet Merger",
                                              "Merger, dessen Eingaenge das Netzwerk nach Vorrang steuert.",
                                              [("IronPlate", 4), ("Wire", 8), ("Cable", 4)], van_mrg_desc or van_desc, build_gun)
    except Exception:
        log("  FEHLER Sammler: " + traceback.format_exc())

    # --- Router
    log("--- Router")
    rt_bp = get_or_create_bp(ROOT, "Build_SN_Router", unreal.ScriptNetRouter)
    rt_cls = setup_building(rt_bp, None, "ScriptNet Router",
                            "Zwei Buchsen. Trennt zwei Netzwerke: Geraete bleiben getrennt, nur Nachrichten (net.send) gehen durch. "
                            "Per Skript: router:setChannels({\"alarm\"}) laesst nur diese Kanaele durch.",
                            clearance(-15, 15, -21, 21, 0, 14),
                            {"mHologramClass": holo, "mIsUseable": True})
    rt_recipe = make_desc_and_recipe(rt_cls, "SN_Router", "ScriptNet Router",
                                     "Verbindet zwei getrennte ScriptNet-Netzwerke fuer Nachrichten.",
                                     [("CircuitBoard", 2), ("IronPlate", 4), ("Cable", 6)], van_desc, build_gun)

    # --- Lautsprecher
    log("--- Lautsprecher")
    spk_bp = get_or_create_bp(ROOT, "Build_SN_Speaker", unreal.ScriptNetSpeaker)
    spk_cls = setup_building(spk_bp, None, "ScriptNet Lautsprecher",
                             "Gibt Toene aus. Per Skript: lautsprecher:beep(880, 0.3) oder lautsprecher:alarm(true). Mit E: Testton.",
                             clearance(-20, 23, -20, 20, 0, 168),
                             {"mHologramClass": holo, "mIsUseable": True})
    spk_recipe = make_desc_and_recipe(spk_cls, "SN_Speaker", "ScriptNet Lautsprecher",
                                      "Lautsprecher fuer Signaltoene und Alarm.",
                                      [("SteelPipe", 2), ("IronPlate", 4), ("Wire", 8)], van_desc, build_gun)

    # --- Kleinst-Computer: Kopie des Computers (Strom, Fenster), Hardware fest eingebaut
    log("--- Kleinst-Computer")
    micro_recipe = None
    try:
        micro_path = ROOT + "/Build_SN_Micro"
        if not EAL.does_asset_exist(micro_path):
            EAL.duplicate_asset(ROOT + "/Build_ScriptComputer", micro_path)
            log("angelegt (Kopie des Computers): " + micro_path)
        micro_bp = EAL.load_asset(micro_path)
        pc = find_component(micro_bp, unreal.FGPowerConnectionComponent)
        if pc:
            set_prop(pc, "RelativeLocation", unreal.Vector(0.0, 0.0, 141.0))
        else:
            log("  Hinweis: Stromanschluss im Kleinst-Computer nicht gefunden")
        micro_cls = setup_building(micro_bp, None, "ScriptNet Kleinst-Computer",
                                   "Kleiner Lua-Computer mit fest eingebauter Hardware (1 CPU, 1 RAM, 1 Grafikkarte, keine SSD). "
                                   "Braucht kein Hardware-Gehaeuse. Fuer kleine Aufgaben direkt an der Maschine.",
                                   clearance(-16, 16, -20, 20, 0, 141),
                                   {"bBuiltInHardware": True, "Monitors": []})
        micro_recipe = make_desc_and_recipe(micro_cls, "SN_Micro", "ScriptNet Kleinst-Computer",
                                            "Kleiner Computer mit fest eingebauter Hardware.",
                                            [("CircuitBoard", 4), ("SteelPipe", 2), ("Cable", 8)], van_desc, build_gun)
    except Exception:
        log("  FEHLER Kleinst-Computer: " + traceback.format_exc())

    # --- Signalmast
    log("--- Signalmast")
    sig_bp = get_or_create_bp(ROOT, "Build_SN_Signal", unreal.ScriptNetSignal)
    sig_cls = setup_building(sig_bp, meshes.get("SM_SN_Signal"), "ScriptNet Signalmast",
                             "Mast mit farbiger Leuchte. Per Skript: signal:setColor(\"rot\"), signal:setBlink(true). "
                             "Mit E von Hand durchschalten (gruen, gelb, rot, rot blinkend, aus).",
                             clearance(-18, 18, -18, 18, 0, 209),
                             {"mHologramClass": holo, "mIsUseable": True})
    sig_recipe = make_desc_and_recipe(sig_cls, "SN_Signal", "ScriptNet Signalmast",
                                      "Farbige Signalleuchte fuer das ScriptNet-Netzwerk.",
                                      [("SteelPipe", 2), ("QuartzCrystal", 2), ("Wire", 4)], van_desc, build_gun)

    # --- Fahrzeug-Scanner
    log("--- Fahrzeug-Scanner")
    scan_bp = get_or_create_bp(ROOT, "Build_SN_Scanner", unreal.ScriptNetScanner)
    scan_cls = setup_building(scan_bp, meshes.get("SM_SN_Scanner"), "ScriptNet Fahrzeug-Scanner",
                              "Meldet dem Netzwerk, wenn ein Fahrzeug (Lkw, Traktor, Zug, Drohne) auf 10 m herankommt oder wegfaehrt. "
                              "Im Skript: event.pull() liefert \"fahrzeug\", scanner:vehicles() die Liste.",
                              clearance(-28, 28, -28, 28, 0, 130),
                              {"mHologramClass": holo, "mIsUseable": True})
    scan_recipe = make_desc_and_recipe(scan_cls, "SN_Scanner", "ScriptNet Fahrzeug-Scanner",
                                       "Erkennt Fahrzeuge in der Naehe.",
                                       [("CircuitBoard", 2), ("SteelPipe", 2), ("Wire", 8)], van_desc, build_gun)

    # --- Netzwerkkabel (abgeleitet von der Stromleitung, passt aber nur an Netzwerkbuchsen)
    log("--- Kabel")
    cable_recipe = None
    van_wire = load_cls("/Game/FactoryGame/Buildable/Factory/PowerLine/Build_PowerLine", required=False)
    van_wire_desc = load_cls("/Game/FactoryGame/Buildable/Factory/PowerLine/Desc_PowerLine", required=False)
    if van_wire:
        wire_holo_parent = get_prop(cdo(van_wire), "mHologramClass")
        log("  Kabel-Hologramm (Vorlage): {}".format(wire_holo_parent.get_name() if wire_holo_parent else None))
        holo_cls = None
        if wire_holo_parent:
            hbp = get_or_create_bp(ROOT, "Holo_SN_Cable", wire_holo_parent)
            compile_save(hbp)
            h = cdo(hbp.generated_class())
            # keine automatischen Strommasten setzen
            set_prop(h, "mDefaultPowerPoleRecipe", None)
            set_prop(h, "mDefaultPowerPoleWallRecipe", None)
            compile_save(hbp)
            holo_cls = hbp.generated_class()
        cbp = get_or_create_bp(ROOT, "Build_SN_Cable", van_wire)
        compile_save(cbp)
        c = cdo(cbp.generated_class())
        set_prop(c, "mDisplayName", unreal.Text("ScriptNet Netzwerkkabel"), quiet=True)
        set_prop(c, "mDescription", unreal.Text("Verbindet Computer, Gehaeuse, Schaltpulte, Adapter und Verteiler. Passt nur an Netzwerkbuchsen."), quiet=True)
        # eigene Platzierung: rastet nur an Netzwerkbuchsen ein
        set_prop(c, "mHologramClass", unreal.ScriptNetCableHologram.static_class())
        compile_save(cbp)
        cable_recipe = make_desc_and_recipe(cbp.generated_class(), "SN_Cable", "ScriptNet Netzwerkkabel",
                                            "Datenkabel fuer das ScriptNet-Netzwerk.",
                                            [("Wire", 1)], van_wire_desc, build_gun)
    else:
        log("  FEHLER: Vanilla-Stromleitung nicht gefunden")

    # --- Pult-Segmente (frei bestueckbar)
    log("--- Pult-Segmente")
    widget_console = unreal.ScriptNetConsoleWidget.static_class()
    cons_bp = get_or_create_bp(ROOT, "Build_SN_Console", unreal.ScriptNetConsole)
    cons_cls = setup_building(cons_bp, meshes.get("SM_SN_Console"), "ScriptNet Pult-Segment",
                              "1 m Pult mit schraeger Bedienflaeche. Segmente nebeneinander verbinden sich zu einem langen Pult. Bauteile frei aufsetzen.",
                              clearance(-27, 44, -50, 50, 0, 147),
                              {"mIsUseable": True, "mInteractWidgetSoftClass": widget_console, "mHologramClass": holo})
    cons_recipe = make_desc_and_recipe(cons_cls, "SN_Console", "ScriptNet Pult-Segment",
                                       "Schraeges Pult-Segment (1 m) fuer frei platzierbare Bauteile.",
                                       [("IronPlate", 8), ("Wire", 10)], van_desc, build_gun)
    consw_bp = get_or_create_bp(ROOT, "Build_SN_ConsoleWall", unreal.ScriptNetConsole)
    consw_cls = setup_building(consw_bp, meshes.get("SM_SN_ConsoleWall"), "ScriptNet Wand-Pult-Segment",
                               "1 m Pult-Segment mit senkrechter Bedienflaeche (hochkant). Segmente nebeneinander verbinden sich automatisch.",
                               clearance(-21, 22, -50, 50, 0, 203),
                               {"mIsUseable": True, "mInteractWidgetSoftClass": widget_console, "mHologramClass": holo,
                                "TiltDeg": 90.0, "FaceCenter": unreal.Vector(20.0, 0.0, 112.0), "FaceWidth": 100.0,
                                "FaceHeight": 150.0, "ConnectorLocation": unreal.Vector(-23.0, 0.0, 180.0)})
    consw_recipe = make_desc_and_recipe(consw_cls, "SN_ConsoleWall", "ScriptNet Wand-Pult-Segment",
                                        "Senkrechtes Pult-Segment (1 m) fuer frei platzierbare Bauteile.",
                                        [("IronPlate", 10), ("Wire", 12)], van_desc, build_gun)

    # --- Frei platzierbare Bauteile (werden mit der Bauwaffe aufs Pult gesetzt)
    log("--- Pult-Bauteile")
    mod_holo = unreal.ScriptNetModuleHologram.static_class()
    mod_recipes = []
    MODS = [  # key, Typ, Mesh, Name, Kosten
        ("Button", 0, "SM_SN_Mod_Button", "Pult-Knopf", [("IronPlate", 2), ("Wire", 2)]),
        ("Switch", 1, "SM_SN_Mod_Switch", "Pult-Kippschalter", [("IronRod", 2), ("Wire", 2)]),
        ("Knob", 2, "SM_SN_Mod_Knob", "Pult-Drehregler", [("IronPlate", 2), ("IronScrew", 6)]),
        ("Screen", 3, "SM_SN_Mod_Screen", "Pult-Mini-Bildschirm", [("CircuitBoard", 1), ("HighSpeedWire", 4)]),
        ("Lamp", 4, "SM_SN_Mod_Lamp", "Pult-Warnlampe", [("QuartzCrystal", 2), ("Wire", 2)]),
        ("Display", 5, "SM_SN_Mod_Display", "Pult-Zahlenanzeige", [("CircuitBoard", 1), ("HighSpeedWire", 6)]),
        ("Gauge", 6, "SM_SN_Mod_Gauge", "Pult-Zeigerinstrument", [("IronPlate", 2), ("HighSpeedWire", 4)]),
        ("Label", 7, "SM_SN_Mod_Label", "Pult-Beschriftungsschild", [("IronPlate", 1)]),
        ("ScreenSmall", 3, "SM_SN_Mod_Screen", "Pult-Mini-Bildschirm klein", [("CircuitBoard", 1), ("HighSpeedWire", 2)]),
        ("EStop", 1, "SM_SN_Mod_Button", "Pult-Not-Aus", [("IronPlate", 2), ("Wire", 4)]),
        ("Buzzer", 4, "SM_SN_Mod_Lamp", "Pult-Summer", [("IronPlate", 1), ("Wire", 4)]),
    ]
    HIDDEN_MODS = ()
    for key, typ, mesh_name, name, cost in MODS:
        mbp = get_or_create_bp(ROOT + "/Modules", "Build_SN_Mod_" + key, unreal.ScriptNetModule)
        extra = {"ModuleType": typ, "mHologramClass": mod_holo}
        if key == "Knob":
            # E am Drehregler oeffnet das Einstellfenster
            extra["mIsUseable"] = True
            extra["mInteractWidgetSoftClass"] = unreal.ScriptNetKnobWidget.static_class()
            extra["bKnobWindow"] = True
        if key == "EStop":
            extra["Variant"] = "notaus"
            extra["bAnimateMesh"] = False
        if key == "Buzzer":
            extra["Variant"] = "summer"
        if key == "Gauge" and meshes.get("SM_SN_Mod_GaugeNeedle"):
            extra["NeedleMesh"] = meshes.get("SM_SN_Mod_GaugeNeedle")
        mcls = setup_building(mbp, meshes.get(mesh_name), name,
                              "Mit der Bauwaffe frei auf ein Pult-Segment setzen. Mit E bedienen, im Pult-Fenster verknuepfen.",
                              None, extra)
        rec = make_desc_and_recipe(mcls, "SN_Mod_" + key, name,
                                   "Bauteil fuer das ScriptNet-Pult.", cost, van_desc, build_gun, hidden=key in HIDDEN_MODS)
        if key not in HIDDEN_MODS:
            mod_recipes.append(rec)

    # --- Grosser Bildschirm
    log("--- Grosser Bildschirm")
    scr_bp = get_or_create_bp(ROOT, "Build_SN_BigScreen", unreal.ScriptNetScreen)
    scr_cls = setup_building(scr_bp, meshes.get("SM_SN_BigScreen"), "ScriptNet Grosser Bildschirm",
                             "3 m Bildschirm. Zeigt automatisch alle Maschinen und Lager im Netzwerk oder farbigen Text aus Lua (screen:print). "
                             "Mehrere nebeneinander bilden eine Bildschirmwand. Mit E Anzeige umschalten.",
                             clearance(-40, 30, -150, 150, 0, 252),
                             {"ConnectorLocation": unreal.Vector(-15.0, 0.0, 40.0), "mHologramClass": holo, "mIsUseable": True})
    scr_recipe = make_desc_and_recipe(scr_cls, "SN_BigScreen", "ScriptNet Grosser Bildschirm",
                                      "Grosser Bildschirm fuer Produktionsuebersichten.",
                                      [("Computer", 1), ("HighSpeedWire", 20), ("SteelPlate", 10), ("QuartzCrystal", 6)], van_desc, build_gun)

    # --- Handcomputer (Tablet fuer den Handplatz): Ausruestung + Gegenstand + Rezept
    log("--- Handcomputer")
    hand_recipe = None
    try:
        hand_cls = getattr(unreal, "ScriptNetHandheld", None)
        if hand_cls is None:
            try:
                hand_cls = unreal.load_class(None, "/Script/ScriptNet.ScriptNetHandheld")   # nach Live Coding
            except Exception:
                hand_cls = None
        if hand_cls is None:
            log("  Hinweis: Klasse ScriptNetHandheld ist dem Editor noch nicht bekannt (erst bauen).")
        else:
            log("  Klasse gefunden: " + str(hand_cls))
            eq_bp = get_or_create_bp(ROOT, "Equip_SN_Handheld", hand_cls)
            eq_mesh = ensure_component(eq_bp, unreal.StaticMeshComponent, "Mesh")
            if eq_mesh:
                try:
                    eq_mesh.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
                except Exception:
                    set_prop(eq_mesh, "collision_enabled", unreal.CollisionEnabled.NO_COLLISION, quiet=True)
                set_prop(eq_mesh, "cast_shadow", False, quiet=True)
            compile_save(eq_bp)
            eq = cdo(eq_bp.generated_class())
            set_prop(eq, "mEquipmentSlot", unreal.EquipmentSlot.ES_ARMS, quiet=True)
            # Handhaltung und Befestigung vom Objekt-Scanner des Spiels uebernehmen
            van_eq = None
            for cand in ["/Game/FactoryGame/Equipment/ObjectScanner/Equip_ObjectScanner",
                         "/Game/FactoryGame/Equipment/ObjectScanner/BP_ObjectScanner",
                         "/Game/FactoryGame/Equipment/Scanner/Equip_ObjectScanner"]:
                van_eq = load_cls(cand, required=False)
                if van_eq:
                    log("  Vorlage Ausruestung: " + cand)
                    break
            if not van_eq:
                try:
                    ar = unreal.AssetRegistryHelpers.get_asset_registry()
                    for ad in ar.get_assets_by_path("/Game/FactoryGame/Equipment", recursive=True):
                        n = str(ad.asset_name)
                        if "ObjectScanner" in n and n.startswith("Equip"):
                            van_eq = load_cls(str(ad.package_name), required=False)
                            if van_eq:
                                log("  Vorlage Ausruestung (gesucht): " + str(ad.package_name))
                                break
                except Exception as e:
                    log("  Suche nach Scanner fehlgeschlagen: " + str(e))
            if van_eq:
                for pn in ["mArmAnimation", "mAttachSocket", "m1PAnimClass", "mIdlePoseAnimation", "mIdlePoseAnimation3p",
                           "mCrouchPoseAnimation3p", "mSlidePoseAnimation3p", "mAttachmentIdleAO", "mEquipMontage",
                           "mUnEquipMontage", "mSprintHeadBobCameraAnim", "mNeedsDefaultEquipmentMappingContext"]:
                    val = get_prop(cdo(van_eq), pn)
                    if val is not None:
                        set_prop(eq, pn, val, quiet=True)
                        log("  uebernommen: {} = {}".format(pn, str(val)[:80]))
                    else:
                        log("  nicht lesbar: " + pn)
            else:
                log("  FEHLER: Objekt-Scanner des Spiels nicht gefunden - Handhaltung fehlt")
            compile_save(eq_bp)

            hd_bp = get_or_create_bp(ITEM_DIR, "Desc_SN_Handheld", unreal.FGEquipmentDescriptor)
            compile_save(hd_bp)
            hd = cdo(hd_bp.generated_class())
            set_prop(hd, "mDisplayName", unreal.Text("ScriptNet Handcomputer"), quiet=True)
            set_prop(hd, "mDescription", unreal.Text(
                "Tablet fuer den Handplatz. Zeigt, worauf du zielst: Name, Adapter-Nummer, Netzwerk und Zustand der Maschine."), quiet=True)
            set_prop(hd, "mEquipmentClass", eq_bp.generated_class())
            van_hd = None
            for cand in ["/Game/FactoryGame/Resource/Equipment/ObjectScanner/Desc_ObjectScanner",
                         "/Game/FactoryGame/Resource/Equipment/Scanner/Desc_ObjectScanner"]:
                van_hd = load_cls(cand, required=False)
                if van_hd:
                    log("  Vorlage Gegenstand: " + cand)
                    break
            if not van_hd:
                try:
                    ar = unreal.AssetRegistryHelpers.get_asset_registry()
                    for ad in ar.get_assets_by_path("/Game/FactoryGame/Resource/Equipment", recursive=True):
                        if str(ad.asset_name) == "Desc_ObjectScanner":
                            van_hd = load_cls(str(ad.package_name), required=False)
                            log("  Vorlage Gegenstand (gesucht): " + str(ad.package_name))
                            break
                except Exception as e:
                    log("  Suche nach Scanner-Gegenstand fehlgeschlagen: " + str(e))
            if van_hd:
                for pn in ["mStackSize", "mForm", "mCategory", "mSubCategories", "mSmallIcon", "mPersistentBigIcon",
                           "mCanBeDiscarded", "mRememberPickUp", "mMenuPriority", "mConveyorMesh"]:
                    val = get_prop(cdo(van_hd), pn)
                    if val is not None:
                        set_prop(hd, pn, val, quiet=True)
            else:
                log("  Hinweis: Scanner-Gegenstand nicht gefunden - Stapelgroesse und Form werden direkt gesetzt")
                for pn, en, val in [("mStackSize", "StackSize", "SS_ONE"), ("mForm", "ResourceForm", "RF_SOLID")]:
                    try:
                        set_prop(hd, pn, getattr(getattr(unreal, en), val))
                    except Exception as e:
                        log("  {} nicht gesetzt: {}".format(pn, e))
                for src_name in ["CircuitBoard", "Computer"]:
                    src_desc = part(src_name)
                    if src_desc:
                        v = get_prop(cdo(src_desc), "mCategory")
                        if v is not None:
                            set_prop(hd, "mCategory", v, quiet=True)
                        break
            compile_save(hd_bp)

            hr_bp = get_or_create_bp(ITEM_DIR, "Recipe_SN_Handheld", unreal.FGRecipe)
            compile_save(hr_bp)
            hr = cdo(hr_bp.generated_class())
            set_prop(hr, "mDisplayName", unreal.Text("ScriptNet Handcomputer"), quiet=True)
            set_prop(hr, "mIngredients", [item_amount(part(pn), n) for pn, n in [("IronPlate", 6), ("Wire", 12), ("Cable", 6)] if part(pn)], quiet=True)
            set_prop(hr, "mProduct", [item_amount(hd_bp.generated_class(), 1)], quiet=True)
            set_prop(hr, "mManufactoringDuration", 8.0, quiet=True)
            set_prop(hr, "mProducedIn", producers, quiet=True)
            compile_save(hr_bp)
            hand_recipe = hr_bp.generated_class()
            log("  ok  Equip_SN_Handheld, Desc_SN_Handheld, Recipe_SN_Handheld")
    except Exception:
        log("  FEHLER Handcomputer: " + traceback.format_exc())

    # --- Freischaltung erweitern
    log("--- Schematic")
    sch_bp = EAL.load_asset(ROOT + "/Schematic_ScriptNet")
    sch = cdo(sch_bp.generated_class())
    comp_recipe = EAL.load_blueprint_class(ROOT + "/Recipe_ScriptComputer")
    unlock_cls = load_cls("/Game/FactoryGame/Unlocks/BP_UnlockRecipe")
    if unlock_cls:
        u = unreal.new_object(unlock_cls, outer=sch)
        net_recipes = [r for r in [adapter_recipe, pole_recipe, cable_recipe, cons_recipe, consw_recipe, scr_recipe, ant_recipe, wm_recipe, sig_recipe, scan_recipe, spl_recipe, mrg_recipe, rt_recipe, spk_recipe, micro_recipe] if r]
        # Hardware-Items (CPU, RAM, GPU, SSD) bleiben; die alten Pult-Items werden durch die freien Bauteile ersetzt
        hw_recipes = item_recipes[:4]
        # Musterteile (setup_show.py) bleiben freigeschaltet
        show_recipes = []
        try:
            for a in EAL.list_assets(ROOT + "/Show", recursive=False):
                if "/Recipe_SN_Show_" in a:
                    c = EAL.load_blueprint_class(a.split(".")[0])
                    if c:
                        show_recipes.append(c)
        except Exception:
            pass
        set_prop(u, "mRecipes", [comp_recipe, rack_recipe] + net_recipes + mod_recipes + hw_recipes + show_recipes + ([hand_recipe] if hand_recipe else []))
        set_prop(sch, "mUnlocks", [u])
    set_prop(sch, "mDescription", unreal.Text("Schaltet Computer, Hardware-Gehaeuse, Schaltpulte, Netzwerkkabel, Adapter, Verteiler und alle Bauteile frei."))
    compile_save(sch_bp)

    log("=== FERTIG ===")


try:
    main()
except Exception:
    log("ABBRUCH:\n" + traceback.format_exc())
finally:
    with open(LOG_PATH, "w", encoding="utf-8") as f:
        f.write("\n".join(_log))

# Eigene Icons erneut zuweisen (setup_v2 kopiert sonst Vanilla-Icons)
try:
    exec(open(os.path.join(HERE, "setup_icons.py"), encoding="utf-8").read(), {"__file__": os.path.join(HERE, "setup_icons.py")})
except Exception:
    pass

# KI-Modelle (Tripo) wieder zuweisen, falls vorhanden
try:
    exec(open(os.path.join(HERE, "setup_tripo.py"), encoding="utf-8").read(), {"__file__": os.path.join(HERE, "setup_tripo.py")})
except Exception:
    pass

# Eigene Baumenue-Kategorie "ScriptNet"
try:
    exec(open(os.path.join(HERE, "setup_category.py"), encoding="utf-8").read(), {"__file__": os.path.join(HERE, "setup_category.py")})
except Exception:
    pass

# Gestaffelte Freischaltungen und neue Baukosten (ueberschreibt die Kosten von oben)
try:
    exec(open(os.path.join(HERE, "setup_tiers.py"), encoding="utf-8").read(), {"__file__": os.path.join(HERE, "setup_tiers.py")})
except Exception:
    pass
