# ScriptNet: KI-Modelle (Tripo) mit PBR-Texturen importieren und den Gebaeuden zuweisen.
# Vorher lokal: convert_tripo.py erzeugt Tools/models_tripo/<Name>.obj + T_<Name>_*.png
# Im Unreal Editor (Konsole, Modus "Cmd"):
#   py "C:/Users/Balle/SML/Mods/GameFeatures/ScriptNet/Tools/setup_tripo.py"
import os
import traceback
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "models_tripo")
SRC_B = os.path.join(HERE, "models_blender", "stil")
SRC_F = os.path.join(HERE, "models_blender", "sf")
# Fabrik-Lack des Spiels (umfaerbbar). Flaechen mit dem Platznamen SF_Factory liegen auf seiner 3x3-Textur.
FACTORY_MI = "/Game/FactoryGame/-Shared/Material/MI_Factory_Base_01"


def src(name):
    """Ordner eines Modells: SM_SN_B_* (in Blender gebaut) liegt in models_blender/stil"""
    n = name[2:] if name.startswith("T_SM_") else name
    if n.startswith("SM_SN_F_") and os.path.exists(os.path.join(SRC_F, n + ".obj")):
        return SRC_F
    return SRC_B if n.startswith("SM_SN_B_") and os.path.exists(os.path.join(SRC_B, n + ".obj")) else SRC
ROOT = "/ScriptNet"
DIR = ROOT + "/Tripo"
LOG_PATH = os.path.join(HERE, "setup_tripo_log.txt")
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
_log = []

V = lambda x, y, z: unreal.Vector(x, y, z)
M = ROOT + "/Modules/Build_SN_Mod_"
# Modell -> (Gebaeude-Blueprint, Clearance-Box x0,x1,y0,y1,z0,z1 oder None, Eigenschaften)
V2 = lambda x, y: unreal.Vector2D(x, y)
# Alle Teile im schlichten schwarzen Stil, in Blender gebaut (Tools/blender_parts.py, blender_pc.py)
MODELS = {
    "SM_SN_F_Computer": (ROOT + "/Build_ScriptComputer", (-40, 40, -90, 90, 0, 140), {}),
    "SM_SN_F_BigScreen": (ROOT + "/Build_SN_BigScreen", (-34, 34, -150, 150, 0, 238),
                          {"ScreenWidth": 287.0, "ScreenHeight": 161.0, "ScreenBottomZ": 72.0, "GlassX": 4.0,
                           "Rows": 24, "CharWidth": 3.5, "ChainWidth": 300.0, "ConnectorLocation": V(-11.2, 0, 158)}),
    "SM_SN_F_Rack": (ROOT + "/Build_ScriptRack", (-45, 43, -43, 43, 0, 194), {}),
    "SM_SN_F_Console": (ROOT + "/Build_SN_Console", (-47, 47, -90, 90, 0, 110),
                        {"TiltDeg": 24.9, "FaceCenter": V(7.2, 0, 86.3), "FaceWidth": 170.0, "FaceHeight": 80.0,
                         "ConnectorLocation": V(-47.2, 0, 40)}),
    "SM_SN_F_ConsoleWall": (ROOT + "/Build_SN_ConsoleWall", (-6, 6, -57, 57, 0, 187),
                            {"TiltDeg": 90.0, "FaceCenter": V(5.2, 0, 92), "FaceWidth": 104.0, "FaceHeight": 160.0,
                             "ConnectorLocation": V(-6.2, 0, 150)}),
    "SM_SN_F_Adapter": (ROOT + "/Build_SN_Adapter", (-18, 18, -16, 16, 0, 25.4),
                        {"ConnectorLocation": V(0, 0, 25.4), "LabelLocation": V(16.0, 0, 11.0)}),
    "SM_SN_F_Pole": (ROOT + "/Build_SN_Pole", (-15, 15, -15, 15, 0, 200), {"ConnectorLocation": V(0, 0, 200)}),
    "SM_SN_F_Signal": (ROOT + "/Build_SN_Signal", (-18, 18, -18, 18, 0, 206),
                       {"ConnectorLocation": V(-16.6, 0, 13), "LampLocation": V(0, 0, 196)}),
    "SM_SN_F_Scanner": (ROOT + "/Build_SN_Scanner", (-26, 26, -26, 26, 0, 150), {"ConnectorLocation": V(-23.6, 0, 14)}),
    "SM_SN_F_Antenna": (ROOT + "/Build_SN_Antenna", (-28, 28, -28, 28, 0, 400),
                        {"ConnectorLocation": V(-17.6, 0, 60), "LabelLocation": V(16.6, 0, 90)}),
    # Splitter und Merger nutzen die Modelle des Spiels (siehe setup_v2.py), nicht unsere eigenen
    "SM_SN_F_WallMount": (ROOT + "/Build_SN_WallMount", (0, 9, -8, 8, -8, 8), {"ConnectorLocation": V(7.8, 0, 0)}),
    "SM_SN_F_Router": (ROOT + "/Build_SN_Router", (-15, 15, -21, 21, 0, 14),
                       {"ConnectorLocation": V(-14.2, -9.5, 7), "ConnectorLocationB": V(-14.2, 9.5, 7)}),
    "SM_SN_F_Speaker": (ROOT + "/Build_SN_Speaker", (-20, 23, -20, 20, 0, 168), {"ConnectorLocation": V(-15.6, 0, 11)}),
    "SM_SN_F_Micro": (ROOT + "/Build_SN_Micro", (-16, 16, -20, 20, 0, 141),
                      {"bBuiltInHardware": True, "Monitors": [], "ConnectorLocationOverride": V(-13.6, 0, 10.5)}),
    # Handcomputer: Ausruestung, kein Gebaeude. Lage/Drehung des Modells in der Hand wird hier eingestellt.
    "SM_SN_F_Handheld": (ROOT + "/Equip_SN_Handheld", None, {}),
    "SM_SN_F_Mod_EStop": (M + "EStop", None, {"bAnimateMesh": False, "Variant": "notaus"}),
    "SM_SN_F_Mod_Buzzer": (M + "Buzzer", None, {"Variant": "summer"}),
    "SM_SN_F_Mod_Button": (M + "Button", None, {}),
    "SM_SN_F_Mod_Switch": (M + "Switch", None, {"bAnimateMesh": False}),
    "SM_SN_F_Mod_Knob": (M + "Knob", None, {}),
    "SM_SN_F_Mod_Screen": (M + "Screen", None, {"TextOffset": V(0, 0, 2.85), "TextSize": 3.4,
                                                 "ScreenCenter": V(0, 0, 2.8), "ScreenSize": V2(31.0, 19.5)}),
    "SM_SN_F_Mod_ScreenSmall": (M + "ScreenSmall", None, {"ScreenCenter": V(0, 0, 1.8), "ScreenSize": V2(18.6, 11.7),
                                                           "ScreenCols": 20, "ScreenRows": 6}),
    "SM_SN_F_Mod_Lamp": (M + "Lamp", None, {}),
    "SM_SN_F_Mod_Display": (M + "Display", None, {"TextOffset": V(0, 0, 2.05), "TextSize": 4.6,
                                                   "ScreenCenter": V(0, 0, 2.0), "ScreenSize": V2(18.6, 10.6)}),
    "SM_SN_F_Mod_Gauge": (M + "Gauge", None, {"NeedleOffset": V(0, 0, 2.45), "NeedleScale": 0.95}),
    "SM_SN_F_Mod_Label": (M + "Label", None, {"TextOffset": V(0, 0, 1.0)}),
}
# Einschuebe im Hardware-Gehaeuse (Reihenfolge CPU, RAM, GPU, SSD)
# Modelle ohne eigenes Gebaeude (werden vom Code direkt geladen)
EXTRA_MESHES = ["SM_SN_B_Socket", "SM_SN_F_Socket"]
HARDWARE = ["SM_SN_F_HW_CPU", "SM_SN_F_HW_RAM", "SM_SN_F_HW_GPU", "SM_SN_F_HW_SSD"]


def snake(name):
    out = ""
    for i, ch in enumerate(name):
        if ch.isupper() and i > 0 and (not name[i - 1].isupper()):
            out += "_"
        out += ch.lower()
    return out


def set_prop(obj, name, value):
    for n in (name, snake(name), snake(name[1:]) if name.startswith("b") else None, snake(name[1:]) if name.startswith("m") else None):
        if not n:
            continue
        try:
            obj.set_editor_property(n, value)
            return True
        except Exception:
            pass
    log("  Eigenschaft nicht gesetzt: " + name)
    return False


def log(msg):
    _log.append(str(msg))
    unreal.log("[ScriptNet Tripo] " + str(msg))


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
    f = os.path.join(src(name), "T_%s_%s.png" % (name, role))
    if not os.path.exists(f):
        return None
    import_file(f, DIR)
    path = DIR + "/T_%s_%s" % (name, role)
    tex = EAL.load_asset(path) if EAL.does_asset_exist(path) else None
    if not tex:
        log("  FEHLER Textur: " + path)
        return None
    if role == "Normal":
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("srgb", False)
    elif role == "MetalRough":
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property("srgb", False)
    EAL.save_loaded_asset(tex)
    return tex


def make_pbr_master(textures):
    """PBR-Master. Die Textur-Parameter brauchen eine Vorgabe-Textur, sonst kompiliert das Material nicht."""
    path = DIR + "/M_SN_PBR3"
    if EAL.does_asset_exist(path):
        return EAL.load_asset(path)
    mat = AT.create_asset("M_SN_PBR3", DIR, unreal.Material, unreal.MaterialFactoryNew())
    bc = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, -200)
    bc.set_editor_property("parameter_name", "BaseColor")
    bc.set_editor_property("texture", textures["BaseColor"])
    mr = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, 100)
    mr.set_editor_property("parameter_name", "MetalRough")
    mr.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    mr.set_editor_property("texture", textures["MetalRough"])
    nm = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, 400)
    nm.set_editor_property("parameter_name", "Normal")
    nm.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    nm.set_editor_property("texture", textures["Normal"])
    MEL.connect_material_property(bc, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    # glTF: G = Rauheit, B = Metall
    MEL.connect_material_property(mr, "G", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(mr, "B", unreal.MaterialProperty.MP_METALLIC)
    MEL.connect_material_property(nm, "RGB", unreal.MaterialProperty.MP_NORMAL)
    # Leuchten (Warnlampe): Emissive = BaseColor * Color * Emissive
    col = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, 700)
    col.set_editor_property("parameter_name", "Color")
    col.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    em = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 900)
    em.set_editor_property("parameter_name", "Emissive")
    em.set_editor_property("default_value", 0.0)
    m1 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -400, 700)
    m2 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, 750)
    MEL.connect_material_expressions(bc, "RGB", m1, "A")
    MEL.connect_material_expressions(col, "", m1, "B")
    MEL.connect_material_expressions(m1, "", m2, "A")
    MEL.connect_material_expressions(em, "", m2, "B")
    MEL.connect_material_property(m2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    log("angelegt: " + path)
    return mat


def make_instance(master, name, textures):
    path = DIR + "/MI_" + name
    if EAL.does_asset_exist(path):
        mi = EAL.load_asset(path)
    else:
        mi = AT.create_asset("MI_" + name, DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", master)
    for role, tex in textures.items():
        if tex:
            MEL.set_material_instance_texture_parameter_value(mi, role, tex)
    MEL.update_material_instance(mi)
    EAL.save_loaded_asset(mi)
    return mi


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
    import_file(os.path.join(src(name), name + ".obj"), DIR, ui, unreal.FbxFactory())
    path = DIR + "/" + name
    mesh = EAL.load_asset(path) if EAL.does_asset_exist(path) else None
    if not isinstance(mesh, unreal.StaticMesh):
        log("  FEHLER Modell: " + name)
        return None
    return mesh


def _native(lib, data):
    try:
        return bool(lib.is_native_component(data))
    except Exception:
        return False


def find_mesh_component(bp):
    sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    lib = unreal.SubobjectDataBlueprintFunctionLibrary
    for h in sub.k2_gather_subobject_data_for_blueprint(bp):
        data = lib.get_data(h)
        obj = lib.get_object(data)
        if obj and obj.get_class() == unreal.StaticMeshComponent.static_class() and not _native(lib, data):
            return obj
    return None


def clearance(x0, x1, y0, y1, z0, z1):
    box = unreal.Box(unreal.Vector(x0, y0, z0), unreal.Vector(x1, y1, z1))
    try:
        return unreal.FGClearanceData(clearance_box=box)
    except Exception:
        c = unreal.FGClearanceData()
        c.import_text("(ClearanceBox=(Min=(X={},Y={},Z={}),Max=(X={},Y={},Z={}),IsValid=True))".format(x0, y0, z0, x1, y1, z1))
        return c


def make_lamp_material():
    """Leuchten (Signalmast, Warnlampe): unbeleuchtet, zeigt genau die Farbe aus dem Parameter Color"""
    path = DIR + "/M_SN_LampGlow"
    if EAL.does_asset_exist(path):
        return EAL.load_asset(path)
    mat = AT.create_asset("M_SN_LampGlow", DIR, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    col = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -500, 0)
    col.set_editor_property("parameter_name", "Color")
    col.set_editor_property("default_value", unreal.LinearColor(0.10, 0.10, 0.11, 1))
    MEL.connect_material_property(col, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    log("angelegt: " + path)
    return mat


LAMP_MAT = [None]


def prepare(name, master_holder, screen_mi, sme):
    if not os.path.exists(os.path.join(src(name), name + ".obj")):
        log("  uebersprungen (keine Datei): " + name)
        return None
    textured = os.path.exists(os.path.join(src(name), "T_%s_BaseColor.png" % name))
    mi = None
    if textured:
        textures = {r: import_texture(name, r) for r in ("BaseColor", "MetalRough", "Normal")}
        if master_holder[0] is None:
            master_holder[0] = make_pbr_master(textures)
        mi = make_instance(master_holder[0], name, textures)
    mesh = import_mesh(name)
    if not mesh:
        return None
    mats = mesh.get_editor_property("static_materials")
    new = []
    # Tripo-Material zuerst (Platz 0 wird bei der Warnlampe eingefaerbt)
    for sm in mats:
        slot = str(sm.get_editor_property("material_slot_name"))
        if "SN_Screen" in slot:
            m = screen_mi
        elif "SN_Lamp" in slot:
            if LAMP_MAT[0] is None:
                LAMP_MAT[0] = make_lamp_material()
            m = LAMP_MAT[0]
        elif "SF_Factory" in slot:
            m = EAL.load_asset(FACTORY_MI) if EAL.does_asset_exist(FACTORY_MI) else None
            if m is None:
                log("  FEHLER: Fabrik-Lack nicht gefunden: " + FACTORY_MI)
                m = EAL.load_asset(ROOT + "/Materials/MI_SN_Body")
            else:
                log("  {}: Fabrik-Lack des Spiels auf {}".format(name, slot))
        elif mi is not None:
            m = mi
        else:
            # Modell ohne Textur: Farbe nach Platzname (SN_Body, SN_Accent, SN_Lamp ...)
            key = slot[slot.find("SN_"):] if "SN_" in slot else "SN_Body"
            path = ROOT + "/Materials/MI_" + key
            m = EAL.load_asset(path) if EAL.does_asset_exist(path) else EAL.load_asset(ROOT + "/Materials/MI_SN_Body")
        sm.set_editor_property("material_interface", m)
        new.append(sm)
    mesh.set_editor_property("static_materials", new)
    try:
        sme.remove_collisions(mesh)
        sme.add_simple_collisions(mesh, unreal.ScriptingCollisionShapeType.BOX)
    except Exception as e:
        log("  Kollision: " + str(e))
    # Pulte: die Kollision muss der schraegen Bedienflaeche folgen. Ein Kasten um das ganze Pult
    # wuerde die aufgesetzten Bauteile verdecken (E trifft dann immer das Pult statt Knopf/Regler).
    if "Console" in name:
        try:
            bs = mesh.get_editor_property("body_setup")
            bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            log("  Kollision {}: genaue Form (Bauteile direkt bedienbar)".format(name))
        except Exception as e:
            log("  Kollision genau {}: {}".format(name, e))
    EAL.save_loaded_asset(mesh)
    b = mesh.get_bounding_box()
    log("  Modell {}: Slots {} | min {} max {}".format(name, len(new),
        [round(v, 1) for v in (b.min.x, b.min.y, b.min.z)], [round(v, 1) for v in (b.max.x, b.max.y, b.max.z)]))
    return mesh


def make_text_material():
    """Leuchtender Bildschirmtext: unbeleuchtet, Farbe aus der Textfarbe (Vertex-Farbe) mal Glow."""
    path = DIR + "/M_SN_Text3"
    if EAL.does_asset_exist(path):
        return EAL.load_asset(path)
    mat = AT.create_asset("M_SN_Text3", DIR, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    # Distanzfeld-Schrift: Kante liegt bei 0.5 (Standard 0.333 macht die Buchstaben zu dicken Bloecken)
    mat.set_editor_property("opacity_mask_clip_value", 0.5)
    fs = MEL.create_material_expression(mat, unreal.MaterialExpressionFontSampleParameter, -600, 200)
    fs.set_editor_property("parameter_name", "Font")
    font = EAL.load_asset("/Engine/EngineFonts/RobotoDistanceField")
    if font:
        fs.set_editor_property("font", font)
    fs.set_editor_property("font_texture_page", 0)
    vc = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -600, -100)
    glow = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -600, 0)
    glow.set_editor_property("parameter_name", "Glow")
    glow.set_editor_property("default_value", 2.5)
    mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, -50)
    MEL.connect_material_expressions(vc, "", mul, "A")
    MEL.connect_material_expressions(glow, "", mul, "B")
    MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(fs, "R", unreal.MaterialProperty.MP_OPACITY_MASK)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    log("angelegt: " + path)
    return mat


def main():
    log("=== ScriptNet Tripo-Modelle ===")
    text_mat = make_text_material()
    for name in list(MODELS.keys()):
        if name in ("SM_SN_F_BigScreen", "SM_SN_F_Computer", "SM_SN_F_Mod_Screen", "SM_SN_F_Mod_ScreenSmall", "SM_SN_F_Mod_Display"):
            MODELS[name][2]["TextMaterial"] = text_mat
    master = [None]
    screen_mi = EAL.load_asset(ROOT + "/Materials/MI_SN_Screen")
    sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for name in EXTRA_MESHES:
        prepare(name, master, screen_mi, sme)
    for name, (bp_path, clr, props) in MODELS.items():
        if not EAL.does_asset_exist(bp_path):
            log("  FEHLER Blueprint fehlt: " + bp_path)
            continue
        mesh = prepare(name, master, screen_mi, sme)
        if not mesh:
            continue
        bp = EAL.load_asset(bp_path)
        comp = find_mesh_component(bp)
        if comp:
            comp.set_editor_property("static_mesh", mesh)
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        cdo = unreal.get_default_object(bp.generated_class())
        if clr:
            if not set_prop(cdo, "mClearanceData", [clearance(*clr)]):
                set_prop(cdo, "clearance_data", [clearance(*clr)])
        for k, v in props.items():
            set_prop(cdo, k, v)
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        EAL.save_loaded_asset(bp)
        log("  ok  " + bp_path.split("/")[-1] + " nutzt jetzt " + name)

    # Zeiger des Zeigerinstruments (eigenes, bewegliches Teil)
    needle = prepare("SM_SN_F_Mod_GaugeNeedle", master, screen_mi, sme)
    if needle and EAL.does_asset_exist(M + "Gauge"):
        bp = EAL.load_asset(M + "Gauge")
        cdo = unreal.get_default_object(bp.generated_class())
        set_prop(cdo, "NeedleMesh", needle)
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        EAL.save_loaded_asset(bp)
        log("  ok  Zeiger")

    # Einschuebe im Hardware-Gehaeuse
    hw = [prepare(n, master, screen_mi, sme) for n in HARDWARE]
    if all(hw):
        bp = EAL.load_asset(ROOT + "/Build_ScriptRack")
        cdo = unreal.get_default_object(bp.generated_class())
        set_prop(cdo, "ModuleMeshes", hw)
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        EAL.save_loaded_asset(bp)
        log("  ok  Hardware-Einschuebe")
    log("=== FERTIG ===")


try:
    main()
except Exception:
    log("ABBRUCH:\n" + traceback.format_exc())
finally:
    with open(LOG_PATH, "w", encoding="utf-8") as f:
        f.write("\n".join(_log))
