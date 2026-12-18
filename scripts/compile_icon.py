import pathlib, re, xml.etree.ElementTree as xml

root = pathlib.Path(__file__).resolve().parents[1]
document = xml.parse(root / "assets/leon-outline.svg")
commands = []
sizes = {"M": 2, "L": 2, "C": 6, "Z": 0}
names = {"M": "Move", "L": "Line", "C": "Curve", "Z": "Close"}
for path in document.getroot():
    tokens = re.findall(r"[MLCZ]|-?\d+(?:\.\d+)?", path.attrib["d"])
    cursor = 0
    while cursor < len(tokens):
        command = tokens[cursor]
        cursor += 1
        count = sizes[command]
        values = tokens[cursor : cursor + count]
        cursor += count
        values += ["0"] * (6 - count)
        commands.append(
            "    {IconOperation::"
            + names[command]
            + ", {"
            + ", ".join(x + ".f" if "." not in x else x + "f" for x in values)
            + "}},"
        )
    commands.append("    {IconOperation::Stroke, {}},")
source = (
    "#pragma once\n\nnamespace leon {\nenum class IconOperation { Move, Line, Curve, Close, Stroke };\nstruct IconCommand { IconOperation operation; float values[6]; };\ninline constexpr IconCommand kLeonOutline[] = {\n"
    + "\n".join(commands)
    + "\n};\n}\n"
)
(root / "src/ui/leon_outline.hpp").write_text(source, encoding="utf-8")
