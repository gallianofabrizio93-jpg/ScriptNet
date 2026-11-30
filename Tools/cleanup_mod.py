# ScriptNet: alles aus der Mod entfernen, was kein Bauteil mehr braucht (Musterteile, alte Tripo-Modelle,
# ausgeblendete Module). Die Quelldateien in Tools/ (models_tripo, models_blender, glb_eingang ...) bleiben
# unangetastet - damit laesst sich alles wieder importieren.
#   py "C:/Users/Balle/SML/Mods/GameFeatures/ScriptNet/Tools/cleanup_mod.py"
import os
import traceback
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = "/ScriptNet"
EAL = unreal.EditorAssetLibrary
_log = []


def log(m):
    _log.append(str(m))
    unreal.log("[ScriptNet Aufraeumen] " + str(m))


def name_of(a):
    return str(a).split("/")[-1].split(".")[0]


def path_of(a):
    return str(a).split(".")[0]


def gp(obj, *names):
    for n in names:
        try:
            return obj.get_editor_property(n)
        except Exception:
            pass
    return None


def sp(obj, value, *names):
    for n in names:
        try:
            obj.set_editor_property(n, value)
            return True
        except Exception:
            pass
    return False


def main():
    log("=== ScriptNet aufraeumen ===")
    dead_words = ("Recipe_SN_Show_", "Recipe_SN_Mod_Monitor", "Recipe_SN_Mod_Flush")
    # 1) Freischaltung: Muster- und Monitor/Flush-Rezepte herausnehmen
    sch_bp = EAL.load_asset(ROOT + "/Schematic_ScriptNet")
    if sch_bp:
        sch = unreal.get_default_object(sch_bp.generated_class())
        for u in (gp(sch, "mUnlocks", "m_unlocks", "unlocks") or []):
            cur = gp(u, "mRecipes", "m_recipes", "recipes")
            if cur is None:
                continue
            cur = list(cur)
            keep = [c for c in cur if c and not any(w in c.get_name() for w in dead_words)]
            ok = sp(u, keep, "mRecipes", "m_recipes", "recipes")
            log("Schematic: {} -> {} Rezepte ({})".format(len(cur), len(keep), ok))
        unreal.BlueprintEditorLibrary.compile_blueprint(sch_bp)
        EAL.save_loaded_asset(sch_bp)

    # 2) Musterteile
    n = len(EAL.list_assets(ROOT + "/Show", recursive=True)) if EAL.does_directory_exist(ROOT + "/Show") else 0
    if n:
        ok = EAL.delete_directory(ROOT + "/Show")
        log("Musterteile: {} Dateien, geloescht: {}".format(n, ok))
    for p in (ROOT + "/BuildMenu/SC_SN_Show",):
        if EAL.does_asset_exist(p):
            log("  {} geloescht: {}".format(p, EAL.delete_asset(p)))

    # 3) ausgeblendete Module
    for key in ("Monitor", "Flush"):
        for p in (ROOT + "/Recipe_SN_Mod_" + key, ROOT + "/Desc_SN_Mod_" + key, ROOT + "/Modules/Build_SN_Mod_" + key):
            if EAL.does_asset_exist(p):
                log("  {} geloescht: {}".format(p, EAL.delete_asset(p)))

    # 4) alte Tripo-Modelle, Material-Instanzen und Texturen (alles ausser SM_SN_B_* und den Grundmaterialien M_SN_*)
    assets = [path_of(a) for a in EAL.list_assets(ROOT + "/Tripo", recursive=True)]
    dead = [p for p in assets if not name_of(p).startswith(("SM_SN_B_", "M_SN_"))]
    order = lambda p: 0 if name_of(p).startswith("SM_") else (1 if name_of(p).startswith("MI_") else 2)
    done = fail = 0
    for p in sorted(set(dead), key=order):
        try:
            if EAL.delete_asset(p):
                done += 1
            else:
                fail += 1
                log("  nicht geloescht: " + p)
        except Exception as e:
            fail += 1
            log("  Fehler {}: {}".format(p, e))
    log("Tripo-Ordner: {} entfernt, {} uebrig, {} Fehler".format(done, len(assets) - done, fail))
    left = [name_of(a) for a in EAL.list_assets(ROOT + "/Tripo", recursive=True)]
    log("  bleibt: " + ", ".join(sorted(left)))
    log("=== FERTIG ===")


try:
    main()
except Exception:
    log("ABBRUCH:\n" + traceback.format_exc())
finally:
    with open(os.path.join(HERE, "cleanup_mod_log.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(_log))
