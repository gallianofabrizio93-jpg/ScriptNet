import os, unreal
out = []
for cls in [unreal.MultiLineEditableTextBox, unreal.MultiLineEditableText, unreal.EditableTextBox, unreal.TextBlock, unreal.Slider, unreal.ComboBoxString, unreal.CheckBox, unreal.Button, unreal.UniformGridPanel, unreal.TextRenderComponent]:
    names = [n for n in dir(cls) if not n.startswith("_")]
    out.append("== " + cls.__name__)
    out.append(", ".join(names))
try:
    s = unreal.EditableTextBoxStyle()
    out.append("== EditableTextBoxStyle: " + ", ".join(n for n in dir(s) if not n.startswith("_")))
except Exception as e:
    out.append("style err " + str(e))
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "umg_log.txt"), "w") as f:
    f.write("\n".join(out))
