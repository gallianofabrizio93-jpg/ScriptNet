# ScriptNet: gestaffelte Freischaltungen (Stufe 3 bis 6) und neue Baukosten.
# Laeuft automatisch am Ende von setup_v2.py. Wiederholbar.
import os
import traceback
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = "/ScriptNet"
LOG_PATH = os.path.join(HERE, "setup_tiers_log.txt")
_log = []
AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary


def log(msg):
    _log.append(str(msg))
    unreal.log("[ScriptNet tiers] " + str(msg))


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


def set_prop(obj, name, value):
    last = None
    for c in names_for(name):
        try:
            obj.set_editor_property(c, value)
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


def load_cls(path):
    return EAL.load_blueprint_class(path) if EAL.does_asset_exist(path) else None


def cdo(cls):
    return unreal.get_default_object(cls)


def compile_save(bp):
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    EAL.save_loaded_asset(bp)


def item_amount(cls, n):
    ia = unreal.ItemAmount()
    ia.set_editor_property("item_class", cls)
    ia.set_editor_property("amount", n)
    return ia


def part(name):
    return load_cls("/Game/FactoryGame/Resource/Parts/{0}/Desc_{0}".format(name))


def amounts(cost):
    """Liste von (Teil, Anzahl) -> ItemAmounts; None, wenn ein Teil fehlt (dann bleibt alles beim Alten)."""
    out = []
    for pname, n in cost:
        c = part(pname)
        if not c:
            log("  FEHLER Zutat fehlt: " + pname)
            return None
        out.append(item_amount(c, n))
    return out


# Rezept -> neue Kosten
COSTS = {
    "Recipe_ScriptComputer":   [("IronPlateReinforced", 10), ("Rotor", 5), ("Cable", 50), ("SteelPipe", 20)],
    "Recipe_ScriptRack":       [("ModularFrame", 4), ("SteelPlate", 20), ("Cable", 30)],
    "Items/Recipe_SN_CPU":     [("CopperSheet", 10), ("Cable", 25), ("Rotor", 5)],
    "Items/Recipe_SN_RAM":     [("CopperSheet", 6), ("Cable", 15)],
    "Recipe_SN_Adapter":       [("IronPlate", 4), ("Cable", 10), ("CopperSheet", 2)],
    "Recipe_SN_Cable":         [("Cable", 1)],
    "Recipe_SN_Pole":          [("SteelPipe", 2), ("Cable", 6)],
    "Recipe_SN_WallMount":     [("IronPlate", 2), ("Cable", 4)],
    "Items/Recipe_SN_Handheld": [("IronPlateReinforced", 4), ("Cable", 20), ("CopperSheet", 6)],

    "Recipe_SN_Console":       [("IronPlateReinforced", 6), ("SteelPlate", 10), ("Cable", 30)],
    "Recipe_SN_ConsoleWall":   [("IronPlateReinforced", 6), ("SteelPlate", 10), ("Cable", 30)],
    "Recipe_SN_Mod_Button":    [("IronPlate", 4), ("Cable", 4)],
    "Recipe_SN_Mod_Switch":    [("IronRod", 4), ("Cable", 4)],
    "Recipe_SN_Mod_Knob":      [("IronPlate", 4), ("IronScrew", 12)],
    "Recipe_SN_Mod_Lamp":      [("CopperSheet", 2), ("Cable", 4)],
    "Recipe_SN_Mod_Display":   [("CopperSheet", 4), ("Cable", 10)],
    "Recipe_SN_Mod_Gauge":     [("IronPlate", 4), ("CopperSheet", 2), ("Cable", 6)],
    "Recipe_SN_Mod_Label":     [("IronPlate", 2)],
    "Recipe_SN_Mod_Screen":    [("CopperSheet", 6), ("Cable", 12)],
    "Recipe_SN_Mod_ScreenSmall": [("CopperSheet", 4), ("Cable", 8)],
    "Recipe_SN_Mod_EStop":     [("IronPlate", 4), ("Cable", 8)],
    "Recipe_SN_Mod_Buzzer":    [("IronPlate", 2), ("Cable", 8)],
    "Recipe_SN_Signal":        [("SteelPipe", 6), ("Cable", 15), ("CopperSheet", 4)],
    "Recipe_SN_Speaker":       [("SteelPipe", 6), ("Cable", 15), ("CopperSheet", 4)],

    "Recipe_SN_Splitter":      [("IronPlateReinforced", 4), ("Motor", 2), ("CircuitBoard", 4)],
    "Recipe_SN_Merger":        [("IronPlateReinforced", 4), ("Motor", 2), ("CircuitBoard", 4)],
    "Recipe_SN_BigScreen":     [("CircuitBoard", 10), ("QuartzCrystal", 20), ("SteelPlate", 6), ("Cable", 25)],
    "Items/Recipe_SN_GPU":     [("CircuitBoard", 8), ("HighSpeedWire", 20), ("Plastic", 10)],
    "Items/Recipe_SN_SSD":     [("CircuitBoard", 4), ("Plastic", 10), ("CopperSheet", 10)],
    "Recipe_SN_Micro":         [("CircuitBoard", 10), ("SteelPipe", 4), ("Cable", 20), ("Plastic", 5)],
    "Recipe_SN_Router":        [("CircuitBoard", 6), ("SteelPipe", 6), ("Cable", 20)],

    "Recipe_SN_Antenna":       [("Computer", 2), ("QuartzCrystal", 15), ("SteelPipe", 20), ("HighSpeedWire", 30)],
    "Recipe_SN_Scanner":       [("CircuitBoard", 6), ("SteelPipe", 10), ("QuartzCrystal", 2), ("Cable", 20)],
}

# Freischaltung: (Asset, Anzeigename, Beschreibung, Stufe, Symbol, HUB-Kosten, Rezepte)
STAGES = [
    ("Schematic_ScriptNet", "ScriptNet Grundlagen",
     "Schaltet Computer, Hardware-Gehaeuse, CPU, RAM, Netzwerkkabel, Adapter, Verteiler, Wandhalter und den Handcomputer frei.",
     3, "Computer", [("IronPlateReinforced", 50), ("Cable", 100), ("SteelPipe", 50)],
     ["Recipe_ScriptComputer", "Recipe_ScriptRack", "Items/Recipe_SN_CPU", "Items/Recipe_SN_RAM", "Recipe_SN_Adapter",
      "Recipe_SN_Cable", "Recipe_SN_Pole", "Recipe_SN_WallMount", "Items/Recipe_SN_Handheld"]),
    ("Schematic_SN_Control", "ScriptNet Kontrollraum",
     "Schaltet Schaltpulte mit allen Pult-Bauteilen, Signalmast und Lautsprecher frei.",
     4, "Console", [("SteelPlate", 100), ("Cable", 200), ("CopperSheet", 50)],
     ["Recipe_SN_Console", "Recipe_SN_ConsoleWall", "Recipe_SN_Mod_Button", "Recipe_SN_Mod_Switch", "Recipe_SN_Mod_Knob",
      "Recipe_SN_Mod_Lamp", "Recipe_SN_Mod_Display", "Recipe_SN_Mod_Gauge", "Recipe_SN_Mod_Label", "Recipe_SN_Mod_Screen",
      "Recipe_SN_Mod_ScreenSmall", "Recipe_SN_Mod_EStop", "Recipe_SN_Mod_Buzzer", "Recipe_SN_Signal", "Recipe_SN_Speaker"]),
    ("Schematic_SN_Logistics", "ScriptNet Logistik und Anzeige",
     "Schaltet Splitter, Merger, grossen Bildschirm, Grafikkarte, SSD, Kleinst-Computer und Router frei.",
     5, "Splitter", [("CircuitBoard", 50), ("Motor", 50), ("Plastic", 100)],
     ["Recipe_SN_Splitter", "Recipe_SN_Merger", "Recipe_SN_BigScreen", "Items/Recipe_SN_GPU", "Items/Recipe_SN_SSD",
      "Recipe_SN_Micro", "Recipe_SN_Router"]),
    ("Schematic_SN_Remote", "ScriptNet Fernverbindung",
     "Schaltet WLAN-Antenne und Fahrzeug-Scanner frei.",
     6, "Antenna", [("Computer", 10), ("CircuitBoard", 50), ("SteelPipe", 200)],
     ["Recipe_SN_Antenna", "Recipe_SN_Scanner"]),
]


def main():
    log("=== ScriptNet Stufen und Kosten ===")
    # ---------- Kosten
    for rel, cost in COSTS.items():
        path = ROOT + "/" + rel
        cls = load_cls(path)
        if not cls:
            log("  Rezept fehlt (uebersprungen): " + rel)
            continue
        am = amounts(cost)
        if am is None:
            continue
        set_prop(cdo(cls), "mIngredients", am)
        EAL.save_loaded_asset(EAL.load_asset(path))
        log("  Kosten gesetzt: " + rel)

    # ---------- Freischaltungen
    unlock_cls = load_cls("/Game/FactoryGame/Unlocks/BP_UnlockRecipe")
    if not unlock_cls:
        log("ABBRUCH: BP_UnlockRecipe nicht gefunden")
        return
    stype = None
    for n in ["MILESTONE", "EST_MILESTONE", "EST_Milestone"]:
        stype = getattr(unreal.SchematicType, n, None)
        if stype is not None:
            break
    sch_classes = []
    for name, disp, desc, tier, icon_name, hub_cost, recipes in STAGES:
        path = ROOT + "/" + name
        if EAL.does_asset_exist(path):
            bp = EAL.load_asset(path)
        else:
            f = unreal.BlueprintFactory()
            f.set_editor_property("parent_class", unreal.FGSchematic)
            bp = AT.create_asset(name, ROOT, None, f)
            log("angelegt: " + path)
        compile_save(bp)
        sch = cdo(bp.generated_class())
        set_prop(sch, "mDisplayName", unreal.Text(disp))
        set_prop(sch, "mDescription", unreal.Text(desc))
        if stype is not None:
            set_prop(sch, "mType", stype)
        set_prop(sch, "mTechTier", tier)
        set_prop(sch, "mTimeToComplete", 120.0)
        am = amounts(hub_cost)
        if am is not None:
            set_prop(sch, "mCost", am)
        tex_path = ROOT + "/Icons/Icon_SN_" + icon_name
        tex = EAL.load_asset(tex_path) if EAL.does_asset_exist(tex_path) else None
        if tex:
            b = unreal.SlateBrush()
            b.set_editor_property("resource_object", tex)
            try:
                b.set_editor_property("image_size", unreal.DeprecateSlateVector2D(256.0, 256.0))
            except Exception:
                pass
            set_prop(sch, "mSchematicIcon", b)
            set_prop(sch, "mSmallSchematicIcon", tex)
        recs = []
        for r in recipes:
            c = load_cls(ROOT + "/" + r)
            if c:
                recs.append(c)
            else:
                log("  Rezept fehlt: " + r)
        u = unreal.new_object(unlock_cls, outer=sch)
        set_prop(u, "mRecipes", recs)
        set_prop(sch, "mUnlocks", [u])
        compile_save(bp)
        sch_classes.append(bp.generated_class())
        log("  Freischaltung: {} (Stufe {}, {} Rezepte)".format(disp, tier, len(recs)))

    # ---------- Root-Modul kennt alle Freischaltungen
    root_path = ROOT + "/RootGameWorld_ScriptNet"
    if EAL.does_asset_exist(root_path):
        mod_bp = EAL.load_asset(root_path)
        set_prop(cdo(mod_bp.generated_class()), "mSchematics", sch_classes)
        compile_save(mod_bp)
        log("  Root-Modul: {} Freischaltungen".format(len(sch_classes)))
    else:
        log("  FEHLER: RootGameWorld_ScriptNet fehlt")
    log("=== FERTIG ===")


try:
    main()
except Exception:
    log("ABBRUCH:\n" + traceback.format_exc())
finally:
    with open(LOG_PATH, "w", encoding="utf-8") as f:
        f.write("\n".join(_log))
