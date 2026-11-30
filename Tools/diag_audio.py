# Listet die Ton-Ereignisse (Wwise) des Spiels auf, die fuer einen Lautsprecher in Frage kommen.
import unreal, os, json
HERE = os.path.dirname(os.path.abspath(__file__))
ar = unreal.AssetRegistryHelpers.get_asset_registry()
out = {"classes": {}, "events": []}
try:
    for a in ar.get_assets_by_path("/Game", recursive=True):
        cls = str(a.asset_class_path.asset_name)
        if "Ak" in cls or "Sound" in cls or "Audio" in cls:
            out["classes"][cls] = out["classes"].get(cls, 0) + 1
            n = str(a.asset_name)
            low = n.lower()
            if cls == "AkAudioEvent" and any(k in low for k in ("alarm", "alert", "beep", "warn", "siren", "horn", "notif", "radio", "signal", "fuse", "ping")):
                out["events"].append(str(a.package_name))
except Exception as e:
    out["err"] = str(e)
out["events"] = sorted(out["events"])[:400]
json.dump(out, open(os.path.join(HERE, "diag_audio.json"), "w"), indent=1)
