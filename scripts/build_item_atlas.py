import io
import json
import math
import pathlib
import zipfile
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[1]
GAME = pathlib.Path.home() / "AppData/Roaming/.tlauncher/legacy/Minecraft/game"
JAR = GAME / "versions/Fabric 26.2/Fabric 26.2.jar"


def main():
    output = ROOT / "assets/items"
    output.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(JAR) as archive:
        names = set(archive.namelist())
        models = {}

        def texture(model, seen=None):
            if not isinstance(model, str):
                return None
            seen = set() if seen is None else seen
            if model in seen:
                return None
            seen.add(model)
            path = (
                "assets/minecraft/models/" + model.removeprefix("minecraft:") + ".json"
            )
            if path not in names:
                return None
            data = models.setdefault(path, json.loads(archive.read(path)))
            textures = data.get("textures", {})
            for key in ("layer0", "all", "front", "side", "top", "particle"):
                value = textures.get(key, "")
                if isinstance(value, dict):
                    value = value.get("id", "")
                if value and not value.startswith("#"):
                    return value.removeprefix("minecraft:")
            return texture(data["parent"], seen) if "parent" in data else None

        entries = []
        for path in sorted(names):
            if not path.startswith("assets/minecraft/items/") or not path.endswith(
                ".json"
            ):
                continue
            identifier = pathlib.PurePosixPath(path).stem
            image_path = "assets/minecraft/textures/item/" + identifier + ".png"
            if image_path not in names:
                data = json.loads(archive.read(path)).get("model", {})
                model = data.get("model", "item/" + identifier)
                candidate = texture(model)
                image_path = "assets/minecraft/textures/" + str(candidate) + ".png"
            if image_path not in names:
                continue
            image = Image.open(io.BytesIO(archive.read(image_path))).convert("RGBA")
            image = image.crop((0, 0, image.width, min(image.width, image.height)))
            image = image.resize((16, 16), Image.Resampling.NEAREST)
            entries.append(("minecraft:" + identifier, image))
    columns = 64
    rows = math.ceil(len(entries) / columns)
    atlas = Image.new("RGBA", (columns * 18, rows * 18))
    index = [f"{atlas.width} {atlas.height}"]
    for position, (identifier, image) in enumerate(entries):
        x, y = position % columns * 18 + 1, position // columns * 18 + 1
        atlas.paste(image, (x, y))
        index.append(f"{identifier} {x} {y}")
    atlas.save(output / "atlas.png", optimize=True)
    (output / "index.txt").write_text("\n".join(index) + "\n", encoding="utf-8")
    print(
        f"Packed {len(entries)} vanilla item textures into {atlas.width}x{atlas.height}"
    )


if __name__ == "__main__":
    main()
