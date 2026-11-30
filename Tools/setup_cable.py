# ScriptNet: Netzwerkkabel rot-schwarz einfaerben.
#   py "C:/Users/Balle/SML/Mods/GameFeatures/ScriptNet/Tools/setup_cable.py"
# Legt ein eigenes Material an, kopiert das Kabel-Modell des Spiels nach /ScriptNet/Meshes
# und haengt beides an Build_SN_Cable. Das Stromkabel des Spiels bleibt unveraendert.
import os
import traceback
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
LOG_PATH = os.path.join(HERE, "setup_cable_log.txt")
ROOT = "/ScriptNet"
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
_log = []


def log(m):
    _log.append(str(m))
    unreal.log("[ScriptNet Kabel] " + str(m))


def make_material():
    # Instanz des Spiel-Kabelmaterials (es formt das Kabel), nur die Farben werden geaendert
    path = ROOT + "/Materials/MI_SN_CableRB"
    parent = EAL.load_asset("/Game/FactoryGame/Buildable/Factory/PowerLine/Material/Powerline_Inst")
    if EAL.does_asset_exist(path):
        mi = EAL.load_asset(path)
    else:
        mi = AT.create_asset("MI_SN_CableRB", ROOT + "/Materials", unreal.MaterialInstanceConstant,
                             unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, parent)
    MEL.set_material_instance_vector_parameter_value(mi, "Color1", unreal.LinearColor(0.012, 0.012, 0.014, 1))
    MEL.set_material_instance_vector_parameter_value(mi, "Color2", unreal.LinearColor(0.6, 0.02, 0.015, 1))
    MEL.set_material_instance_vector_parameter_value(mi, "DetailLine_Color", unreal.LinearColor(0.7, 0.02, 0.015, 1))
    MEL.update_material_instance(mi)
    EAL.save_loaded_asset(mi)
    log("Material-Instanz: " + path + " (Eltern: Powerline_Inst)")
    return mi


def main():
    # Nur die Material-Instanz anlegen. Das Kabelmodell NICHT tauschen (sonst wird das Kabel zum Klotz);
    # der C++-Teil (UScriptNetCableColor) setzt das Material zur Laufzeit direkt am Kabel.
    log("=== Netzwerkkabel rot-schwarz ===")
    make_material()
    log("=== FERTIG ===")


try:
    main()
except Exception:
    log("ABBRUCH:\n" + traceback.format_exc())
finally:
    with open(LOG_PATH, "w", encoding="utf-8") as f:
        f.write("\n".join(_log))
