# Netzwerkkabel wieder auf das Original-Kabelmodell des Spiels setzen
import os, unreal
HERE = os.path.dirname(os.path.abspath(__file__))
EAL = unreal.EditorAssetLibrary
bp = EAL.load_asset("/ScriptNet/Build_SN_Cable")
c = unreal.get_default_object(bp.generated_class())
c.set_editor_property("mWireMesh", EAL.load_asset("/Game/FactoryGame/Buildable/Factory/PowerLine/Mesh/PowerLine_static"))
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
EAL.save_loaded_asset(bp)
open(os.path.join(HERE, "revert_cable_log.txt"), "w").write("ok " + str(c.get_editor_property("mWireMesh")))
