# ScriptNet: legt alle Editor-Assets automatisch an.
# Ausfuehren im Unreal Editor (Konsole unten, Modus "Cmd"):
#   py "C:/Users/Balle/SML/Mods/GameFeatures/ScriptNet/Tools/setup_assets.py"
# Das Skript ist wiederholbar: vorhandene Assets werden aktualisiert statt doppelt angelegt.

import os
import traceback
import unreal

ROOT = "/ScriptNet"
LOG_PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), "setup_log.txt")
_log_lines = []


def log(msg):
    _log_lines.append(str(msg))
    unreal.log("[ScriptNet setup] " + str(msg))


def flush_log():
    with open(LOG_PATH, "w", encoding="utf-8") as f:
        f.write("\n".join(_log_lines))


def snake(name):
    out = ""
    for i, ch in enumerate(name):
        if ch.isupper() and i > 0 and not name[i - 1].isupper():
            out += "_"
        out += ch.lower()
    return out


def set_prop(obj, name, value):
    """Setzt eine Eigenschaft und probiert die moeglichen Python-Namen durch."""
    candidates = [name, snake(name)]
    if name.startswith("m") and len(name) > 1 and name[1].isupper():
        candidates.append(snake(name[1:]))
    if name.startswith("b") and len(name) > 1 and name[1].isupper():
        candidates.append(snake(name[1:]))
    last = None
    for c in candidates:
        try:
            obj.set_editor_property(c, value)
            log("  ok  {}.{} ({})".format(obj.get_name(), name, c))
            return True
        except Exception as e:  # noqa
            last = e
    log("  FEHLER {}.{}: {}".format(obj.get_name(), name, last))
    return False


def get_prop(obj, name):
    candidates = [name, snake(name)]
    if name.startswith("m") and len(name) > 1 and name[1].isupper():
        candidates.append(snake(name[1:]))
    for c in candidates:
        try:
            return obj.get_editor_property(c)
        except Exception:
            pass
    log("  (nicht lesbar) {}.{}".format(obj.get_name(), name))
    return None


def load_bp_class(path):
    cls = unreal.EditorAssetLibrary.load_blueprint_class(path)
    if not cls:
        log("  FEHLER: Klasse nicht gefunden: " + path)
    return cls


def cdo_of(cls):
    return unreal.get_default_object(cls)


def get_or_create_bp(name, parent_class):
    path = ROOT + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        log("vorhanden: " + path)
        return unreal.EditorAssetLibrary.load_asset(path)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent_class)
    bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, ROOT, None, factory)
    log("angelegt: " + path)
    return bp


def compile_and_save(bp):
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    unreal.EditorAssetLibrary.save_loaded_asset(bp)


def add_component(bp, comp_class, comp_name):
    sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    handles = sub.k2_gather_subobject_data_for_blueprint(bp)
    lib = unreal.SubobjectDataBlueprintFunctionLibrary
    # schon vorhanden?
    for h in handles:
        obj = lib.get_object(lib.get_data(h))
        if obj and obj.get_class() == comp_class.static_class():
            log("  Komponente schon vorhanden: " + comp_name)
            return obj
    parent = handles[1] if len(handles) > 1 else handles[0]
    params = unreal.AddNewSubobjectParams(parent_handle=parent, new_class=comp_class, blueprint_context=bp)
    handle, fail = sub.add_new_subobject(params)
    if not fail.is_empty():
        log("  FEHLER Komponente {}: {}".format(comp_name, fail))
        return None
    try:
        sub.rename_subobject(handle, unreal.Text(comp_name))
    except Exception:
        pass
    obj = lib.get_object(lib.get_data(handle))
    log("  Komponente angelegt: " + comp_name)
    return obj


def item_amount(cls, amount):
    ia = unreal.ItemAmount()
    try:
        ia.set_editor_property("item_class", cls)
    except Exception:
        ia.set_editor_property("ItemClass", cls)
    try:
        ia.set_editor_property("amount", amount)
    except Exception:
        ia.set_editor_property("Amount", amount)
    return ia


def main():
    log("=== ScriptNet Asset-Setup ===")

    # Vanilla-Vorlagen (Lichtsteuerungs-Panel sieht aus wie ein Computer)
    van_build = load_bp_class("/Game/FactoryGame/Buildable/Factory/LightsControlPanel/Build_LightsControlPanel")
    van_desc = load_bp_class("/Game/FactoryGame/Buildable/Factory/LightsControlPanel/Desc_LightsControlPanel")
    iron_plate = load_bp_class("/Game/FactoryGame/Resource/Parts/IronPlate/Desc_IronPlate")
    wire = load_bp_class("/Game/FactoryGame/Resource/Parts/Wire/Desc_Wire")
    build_gun = load_bp_class("/Game/FactoryGame/Equipment/BuildGun/BP_BuildGun")
    unlock_recipe_cls = load_bp_class("/Game/FactoryGame/Unlocks/BP_UnlockRecipe")
    mesh = unreal.EditorAssetLibrary.load_asset("/Game/FactoryGame/Buildable/Factory/LightsControlPanel/Mesh/SM_LightControlPanel_01")
    if not mesh:
        mesh = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube")
        log("Ersatz-Mesh: Cube")

    # ---------- 1. Gebaeude ----------
    log("--- Build_ScriptComputer")
    build_bp = get_or_create_bp("Build_ScriptComputer", unreal.ScriptNetComputer)
    mesh_comp = add_component(build_bp, unreal.StaticMeshComponent, "Mesh")
    if mesh_comp:
        set_prop(mesh_comp, "StaticMesh", mesh)
    add_component(build_bp, unreal.FGPowerConnectionComponent, "PowerConnection")
    compile_and_save(build_bp)

    build_cls = build_bp.generated_class()
    bcdo = cdo_of(build_cls)
    set_prop(bcdo, "mDisplayName", unreal.Text("ScriptNet Computer"))
    set_prop(bcdo, "mDescription", unreal.Text("Programmierbarer Lua-Computer. Steuert Lager, Maschinen, Strom und Zuege per Skript."))
    set_prop(bcdo, "mPowerConsumption", 4.0)
    set_prop(bcdo, "mIsUseable", True)
    set_prop(bcdo, "mInteractWidgetSoftClass", unreal.ScriptNetComputerWidget.static_class())
    if van_build:
        vcdo = cdo_of(van_build)
        for p in ["mHologramClass", "mClearanceData"]:
            v = get_prop(vcdo, p)
            if v is not None:
                set_prop(bcdo, p, v)
    compile_and_save(build_bp)

    # ---------- 2. Deskriptor ----------
    log("--- Desc_ScriptComputer")
    desc_bp = get_or_create_bp("Desc_ScriptComputer", unreal.FGBuildingDescriptor)
    compile_and_save(desc_bp)
    desc_cls = desc_bp.generated_class()
    dcdo = cdo_of(desc_cls)
    set_prop(dcdo, "mBuildableClass", build_cls)
    set_prop(dcdo, "mUseDisplayNameAndDescription", True)
    set_prop(dcdo, "mDisplayName", unreal.Text("ScriptNet Computer"))
    set_prop(dcdo, "mDescription", unreal.Text("Programmierbarer Lua-Computer. Steuert Lager, Maschinen, Strom und Zuege per Skript."))
    if van_desc:
        vd = cdo_of(van_desc)
        for p in ["mSmallIcon", "mPersistentBigIcon", "mCategory", "mSubCategories", "mMenuPriority"]:
            v = get_prop(vd, p)
            if v is not None:
                set_prop(dcdo, p, v)
    compile_and_save(desc_bp)

    # ---------- 3. Rezept ----------
    log("--- Recipe_ScriptComputer")
    rec_bp = get_or_create_bp("Recipe_ScriptComputer", unreal.FGRecipe)
    compile_and_save(rec_bp)
    rec_cls = rec_bp.generated_class()
    rcdo = cdo_of(rec_cls)
    set_prop(rcdo, "mDisplayName", unreal.Text("ScriptNet Computer"))
    set_prop(rcdo, "mDisplayNameOverride", True)
    ingredients = []
    if iron_plate:
        ingredients.append(item_amount(iron_plate, 10))
    if wire:
        ingredients.append(item_amount(wire, 20))
    set_prop(rcdo, "mIngredients", ingredients)
    set_prop(rcdo, "mProduct", [item_amount(desc_cls, 1)])
    if build_gun:
        set_prop(rcdo, "mProducedIn", [build_gun])
    compile_and_save(rec_bp)

    # ---------- 4. Freischaltung (Meilenstein) ----------
    log("--- Schematic_ScriptNet")
    sch_bp = get_or_create_bp("Schematic_ScriptNet", unreal.FGSchematic)
    compile_and_save(sch_bp)
    sch_cls = sch_bp.generated_class()
    scdo = cdo_of(sch_cls)
    set_prop(scdo, "mDisplayName", unreal.Text("ScriptNet"))
    set_prop(scdo, "mDescription", unreal.Text("Schaltet den programmierbaren ScriptNet Computer frei."))
    stype = None
    for n in ["MILESTONE", "EST_MILESTONE", "EST_Milestone"]:
        stype = getattr(unreal.SchematicType, n, None)
        if stype is not None:
            break
    if stype is not None:
        set_prop(scdo, "mType", stype)
    else:
        log("  FEHLER: SchematicType Milestone nicht gefunden: " + str(dir(unreal.SchematicType)))
    set_prop(scdo, "mTechTier", 1)
    # Symbol fuer den HUB (ohne Symbol zeigt der HUB Kosten/Freischaltungen nicht an)
    icon = None
    if van_desc:
        icon = get_prop(cdo_of(van_desc), "mPersistentBigIcon") or get_prop(cdo_of(van_desc), "mSmallIcon")
    if icon:
        brush = unreal.SlateBrush()
        brush.set_editor_property("resource_object", icon)
        set_prop(scdo, "mSchematicIcon", brush)
        set_prop(scdo, "mSmallSchematicIcon", icon)
    else:
        log("  FEHLER: kein Symbol fuer die Freischaltung gefunden")
    set_prop(scdo, "mTimeToComplete", 1.0)
    cost = []
    if iron_plate:
        cost.append(item_amount(iron_plate, 20))
    set_prop(scdo, "mCost", cost)
    if unlock_recipe_cls:
        unlock = unreal.new_object(unlock_recipe_cls, outer=scdo)
        set_prop(unlock, "mRecipes", [rec_cls])
        set_prop(scdo, "mUnlocks", [unlock])
    compile_and_save(sch_bp)

    # ---------- 5. Root-Modul (registriert die Freischaltung bei SML) ----------
    log("--- RootGameWorld_ScriptNet")
    mod_bp = get_or_create_bp("RootGameWorld_ScriptNet", unreal.GameWorldModule)
    compile_and_save(mod_bp)
    mcdo = cdo_of(mod_bp.generated_class())
    set_prop(mcdo, "bRootModule", True)
    set_prop(mcdo, "mSchematics", [sch_cls])
    compile_and_save(mod_bp)

    # ---------- 6. Game-Feature-Daten ----------
    log("--- ScriptNet (FGGameFeatureData)")
    gfd_path = ROOT + "/ScriptNet"
    if not unreal.EditorAssetLibrary.does_asset_exist(gfd_path):
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.FGGameFeatureData)
        gfd = unreal.AssetToolsHelpers.get_asset_tools().create_asset("ScriptNet", ROOT, None, factory)
        unreal.EditorAssetLibrary.save_loaded_asset(gfd)
        log("angelegt: " + gfd_path)
    else:
        log("vorhanden: " + gfd_path)

    log("=== FERTIG ===")


try:
    main()
except Exception:
    log("ABBRUCH:\n" + traceback.format_exc())
finally:
    flush_log()
