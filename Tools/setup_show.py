# ScriptNet: Musterteile. Alle Katalog-Modelle (Tools/models_blender/katalog) als einfache, baubare
# Schaustuecke ins Baumenue legen (Kategorie ScriptNet -> "Muster"), damit man sie im Spiel ansehen
# und aussuchen kann. Sie haben keine Funktion.
#   py "C:/Users/Balle/SML/Mods/GameFeatures/ScriptNet/Tools/setup_show.py"
import os
import traceback
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "models_blender", "katalog")
PREV = os.path.join(HERE, "models_blender", "vorschau")
ROOT = "/ScriptNet"
DIR = ROOT + "/Show"
LOG_PATH = os.path.join(HERE, "setup_show_log.txt")
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
PREFIXES = ("A_", "B_", "D_")
_log = []


def log(msg):
    _log.append(str(msg))
    unreal.log("[ScriptNet Muster] " + str(msg))


def snake(name):
    out = ""
    for i, ch in enumerate(name):
        if ch.isupper() and i > 0 and not name[i - 1].isupper():
            out += "_"
        out += ch.lower()
    return out


def set_prop(obj, name, value, quiet=False):
    for n in (name, snake(name), snake(name[1:]) if name[:1] in ("m", "b") else None):
        if not n:
            continue
        try:
            obj.set_editor_property(n, value)
            return True
        except Exception:
            pass
    if not quiet:
        log("  Eigenschaft nicht gesetzt: " + name)
    return False


def get_prop(obj, name):
    for n in (name, snake(name), snake(name[1:]) if name[:1] in ("m", "b") else None):
        if not n:
            continue
        try:
            return obj.get_editor_property(n)
        except Exception:
            pass
    return None


def load_cls(path):
    return EAL.load_blueprint_class(path) if EAL.does_asset_exist(path) else None


def cdo(cls):
    return unreal.get_default_object(cls)


def get_or_create_bp(path_dir, name, parent):
    path = path_dir + "/" + name
    if EAL.does_asset_exist(path):
        return EAL.load_asset(path)
    f = unreal.BlueprintFactory()
    f.set_editor_property("parent_class", parent)
    return AT.create_asset(name, path_dir, None, f)


def compile_save(bp):
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    EAL.save_loaded_asset(bp)


def import_file(path, dest, options=None, factory=None):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", path)
    t.set_editor_property("destination_path", dest)
    t.set_editor_property("automated", True)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("save", False)
    if options:
        t.set_editor_property("options", options)
    if factory:
        t.set_editor_property("factory", factory)
    AT.import_asset_tasks([t])


def import_texture(name, role):
    f = os.path.join(SRC, "T_%s_%s.png" % (name, role))
    if not os.path.exists(f):
        return None
    import_file(f, DIR)
    path = DIR + "/T_%s_%s" % (name, role)
    tex = EAL.load_asset(path) if EAL.does_asset_exist(path) else None
    if not tex:
        return None
    if role == "Normal":
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("srgb", False)
    elif role == "MetalRough":
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property("srgb", False)
    try:
        tex.set_editor_property("max_texture_size", 1024)   # Muster: kleinere Texturen, sonst wird die Mod riesig
    except Exception:
        pass
    EAL.save_loaded_asset(tex)
    return tex


def import_mesh(name):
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
    try:
        smd.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    except Exception:
        pass
    for cv in ("Interchange.FeatureFlags.Import.OBJ 0", "Interchange.FeatureFlags.Import.FBX 0"):
        unreal.SystemLibrary.execute_console_command(None, cv)
    import_file(os.path.join(SRC, name + ".obj"), DIR, ui, unreal.FbxFactory())
    path = DIR + "/" + name
    mesh = EAL.load_asset(path) if EAL.does_asset_exist(path) else None
    return mesh if isinstance(mesh, unreal.StaticMesh) else None


def import_icon(name):
    f = os.path.join(PREV, "K_%s.jpg" % name)
    if not os.path.exists(f):
        return None
    import_file(f, DIR + "/Icons")
    path = DIR + "/Icons/K_" + name
    tex = EAL.load_asset(path) if EAL.does_asset_exist(path) else None
    if not isinstance(tex, unreal.Texture2D):
        return None
    for prop, val in (("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON),
                      ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS),
                      ("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI), ("srgb", True)):
        try:
            tex.set_editor_property(prop, val)
        except Exception:
            pass
    EAL.save_loaded_asset(tex)
    return tex


def ensure_mesh_component(bp):
    sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    lib = unreal.SubobjectDataBlueprintFunctionLibrary
    handles = sub.k2_gather_subobject_data_for_blueprint(bp)
    root = None
    for h in handles:
        data = lib.get_data(h)
        obj = lib.get_object(data)
        try:
            native = bool(lib.is_native_component(data))
        except Exception:
            native = False
        if obj and obj.get_class() == unreal.StaticMeshComponent.static_class() and not native:
            return obj
        try:
            if root is None and lib.is_root_component(data):
                root = h
        except Exception:
            pass
    if root is None:
        root = handles[1] if len(handles) > 1 else handles[0]
    params = unreal.AddNewSubobjectParams(parent_handle=root, new_class=unreal.StaticMeshComponent, blueprint_context=bp)
    h, fail = sub.add_new_subobject(params)
    try:
        sub.rename_subobject(h, unreal.Text("Mesh"))
    except Exception:
        pass
    return lib.get_object(lib.get_data(h))


def clearance(b):
    box = unreal.Box(unreal.Vector(b.min.x, b.min.y, max(b.min.z, 0.0)), unreal.Vector(b.max.x, b.max.y, b.max.z))
    try:
        return unreal.FGClearanceData(clearance_box=box)
    except Exception:
        c = unreal.FGClearanceData()
        c.import_text("(ClearanceBox=(Min=(X={},Y={},Z={}),Max=(X={},Y={},Z={}),IsValid=True))".format(
            b.min.x, b.min.y, max(b.min.z, 0.0), b.max.x, b.max.y, b.max.z))
        return c


def item_amount(cls, n):
    a = unreal.ItemAmount()
    a.set_editor_property("item_class", cls)
    a.set_editor_property("amount", n)
    return a


def brush(tex):
    b = unreal.SlateBrush()
    try:
        b.set_editor_property("resource_object", tex)
        b.set_editor_property("image_size", unreal.Vector2D(64.0, 64.0))
    except Exception:
        pass
    return b


def main():
    log("=== ScriptNet Musterteile ===")
    master = EAL.load_asset(ROOT + "/Tripo/M_SN_PBR3")
    build_gun = load_cls("/Game/FactoryGame/Equipment/BuildGun/BP_BuildGun")
    van_build = load_cls("/Game/FactoryGame/Buildable/Factory/LightsControlPanel/Build_LightsControlPanel")
    holo = get_prop(cdo(van_build), "mHologramClass") if van_build else None
    plate = load_cls("/Game/FactoryGame/Resource/Parts/IronPlate/Desc_IronPlate")
    sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    names = sorted(f[:-4] for f in os.listdir(SRC) if f.endswith(".obj") and f.startswith(PREFIXES))
    log("{} Modelle".format(len(names)))
    recipes, descs = [], []
    for name in names:
        try:
            tex = {r: import_texture(name, r) for r in ("BaseColor", "MetalRough", "Normal")}
            mi_path = DIR + "/MI_" + name
            mi = EAL.load_asset(mi_path) if EAL.does_asset_exist(mi_path) else AT.create_asset(
                "MI_" + name, DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            mi.set_editor_property("parent", master)
            for role, t in tex.items():
                if t:
                    MEL.set_material_instance_texture_parameter_value(mi, role, t)
            MEL.update_material_instance(mi)
            EAL.save_loaded_asset(mi)
            mesh = import_mesh(name)
            if not mesh:
                log("  FEHLER Modell: " + name)
                continue
            mats = mesh.get_editor_property("static_materials")
            for sm in mats:
                sm.set_editor_property("material_interface", mi)
            mesh.set_editor_property("static_materials", mats)
            try:
                sme.remove_collisions(mesh)
                sme.add_simple_collisions(mesh, unreal.ScriptingCollisionShapeType.BOX)
            except Exception:
                pass
            EAL.save_loaded_asset(mesh)
            title = "Muster " + name

            bp = get_or_create_bp(DIR, "Build_SN_Show_" + name, unreal.FGBuildable)
            comp = ensure_mesh_component(bp)
            if comp:
                set_prop(comp, "StaticMesh", mesh, quiet=True)
            compile_save(bp)
            b = cdo(bp.generated_class())
            set_prop(b, "mDisplayName", unreal.Text(title), quiet=True)
            set_prop(b, "mDescription", unreal.Text("Schaustueck ohne Funktion, nur zum Aussuchen."), quiet=True)
            set_prop(b, "mClearanceData", [clearance(mesh.get_bounding_box())], quiet=True)
            if holo:
                set_prop(b, "mHologramClass", holo, quiet=True)
            compile_save(bp)

            dbp = get_or_create_bp(DIR, "Desc_SN_Show_" + name, unreal.FGBuildingDescriptor)
            compile_save(dbp)
            d = cdo(dbp.generated_class())
            set_prop(d, "mBuildableClass", bp.generated_class(), quiet=True)
            set_prop(d, "mDisplayName", unreal.Text(title), quiet=True)
            set_prop(d, "mDescription", unreal.Text("Schaustueck ohne Funktion, nur zum Aussuchen."), quiet=True)
            icon = import_icon(name)
            if icon:
                for p in ("mSmallIcon", "mPersistentBigIcon"):
                    set_prop(d, p, icon, quiet=True)
            compile_save(dbp)
            descs.append(dbp)

            rbp = get_or_create_bp(DIR, "Recipe_SN_Show_" + name, unreal.FGRecipe)
            compile_save(rbp)
            r = cdo(rbp.generated_class())
            if plate:
                set_prop(r, "mIngredients", [item_amount(plate, 1)], quiet=True)
            set_prop(r, "mProduct", [item_amount(dbp.generated_class(), 1)], quiet=True)
            if build_gun:
                set_prop(r, "mProducedIn", [build_gun], quiet=True)
            compile_save(rbp)
            recipes.append(rbp.generated_class())
            log("  ok  " + name)
        except Exception:
            log("  FEHLER {}: {}".format(name, traceback.format_exc()))

    # eigene Unterkategorie
    cat = load_cls(ROOT + "/BuildMenu/Cat_ScriptNet")
    sc_bp = get_or_create_bp(ROOT + "/BuildMenu", "SC_SN_Show", unreal.FGBuildSubCategory)
    sc = cdo(sc_bp.generated_class())
    set_prop(sc, "mDisplayName", unreal.Text("Muster (zum Aussuchen)"))
    set_prop(sc, "mMenuPriority", 9.0)
    compile_save(sc_bp)
    for i, dbp in enumerate(descs):
        d = cdo(dbp.generated_class())
        if cat:
            set_prop(d, "mCategory", cat, quiet=True)
        set_prop(d, "mSubCategories", [sc_bp.generated_class()], quiet=True)
        set_prop(d, "mMenuPriority", float(i + 1), quiet=True)
        compile_save(dbp)

    # im Schematic freischalten (zusaetzlich zu den vorhandenen Rezepten)
    sch_bp = EAL.load_asset(ROOT + "/Schematic_ScriptNet")
    if sch_bp:
        sch = cdo(sch_bp.generated_class())
        unlocks = get_prop(sch, "mUnlocks") or []
        done = False
        for u in unlocks:
            cur = get_prop(u, "mRecipes")
            if cur is None:
                continue
            keep = [c for c in cur if c and "Recipe_SN_Show_" not in c.get_name()]
            set_prop(u, "mRecipes", keep + recipes)
            done = True
            log("Schematic: {} + {} Muster-Rezepte".format(len(keep), len(recipes)))
            break
        if not done:
            log("FEHLER: Schematic ohne Rezept-Freischaltung")
        compile_save(sch_bp)
    log("=== FERTIG ===")


try:
    main()
except Exception:
    log("ABBRUCH:\n" + traceback.format_exc())
finally:
    with open(LOG_PATH, "w", encoding="utf-8") as f:
        f.write("\n".join(_log))
