# Stellt Alpakit so ein, dass ScriptNet nur fuer Windows gebaut und direkt ins Spiel kopiert wird.
import os
import unreal

GAME = "C:/Program Files (x86)/Steam/steamapps/common/Satisfactory"
LOG = os.path.join(os.path.dirname(os.path.abspath(__file__)), "alpakit_log.txt")
out = []

try:
    s = unreal.get_default_object(unreal.AlpakitSettings)

    def setp(obj, names, value):
        for n in names:
            try:
                obj.set_editor_property(n, value)
                return
            except Exception:
                pass
        raise RuntimeError("Eigenschaft nicht gefunden: " + str(names))

    def target(name, enabled, copy):
        t = s.get_editor_property(name)
        setp(t, ["enabled", "b_enabled"], enabled)
        setp(t, ["copy_mods_to_game", "b_copy_mods_to_game"], copy)
        if copy:
            p = unreal.DirectoryPath()
            p.set_editor_property("path", GAME)
            t.set_editor_property("satisfactory_game_path", p)
        setp(t, ["launch_game", "b_launch_game"], False)
        s.set_editor_property(name, t)
        out.append("{}: enabled={} copy={}".format(name, enabled, copy))

    target("windows_game_target_settings", True, True)
    target("windows_server_target_settings", False, False)
    target("linux_server_target_settings", False, False)

    sel = s.get_editor_property("mod_selection")
    sel["ScriptNet"] = True
    s.set_editor_property("mod_selection", sel)

    try:
        s.save_config()
        out.append("gespeichert (save_config)")
    except Exception as e:
        out.append("save_config nicht verfuegbar: {}".format(e))
    out.append("OK")
except Exception as e:
    import traceback
    out.append("FEHLER:\n" + traceback.format_exc())

with open(LOG, "w", encoding="utf-8") as f:
    f.write("\n".join(out))
