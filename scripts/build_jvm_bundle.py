import pathlib
import struct

ROOT = pathlib.Path(__file__).resolve().parents[1]
CLASSES = ROOT / "build/bridge/cc/leonware/internal"


def main():
    paths = sorted(
        CLASSES.glob("*.class"),
        key=lambda path: (path.stem != "GameModule", path.stem.count("$"), path.name),
    )
    output = bytearray(struct.pack("<I", len(paths)))
    for path in paths:
        name = ("cc/leonware/internal/" + path.stem).encode("ascii")
        data = path.read_bytes()
        output += struct.pack("<II", len(name), len(data)) + name + data
    target = ROOT / "build/bridge/classes.bin"
    if not target.exists() or target.read_bytes() != output:
        target.write_bytes(output)
    print(f"Embedded JVM bundle: {len(paths)} classes, {len(output)} bytes")


if __name__ == "__main__":
    main()
