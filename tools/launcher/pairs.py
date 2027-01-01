"""Cuts the before/after pictures of RivellonRenewed.exe out of our own screenshots.

    python -X utf8 tools/launcher/pairs.py <screenshots folder> [contact sheet.png]

Writes assets/launcher/<name>-0.jpg (original) and <name>-1.jpg (with the mod). The screenshots stay
outside the repo; the pictures show Divine Divinity, (c) Larian Studios.
"""
import glob
import pathlib
import sys

from PIL import Image

SIZE = (660, 294)  # 440 x 196 in the program's layout, sharp up to one and a half times that
# name: before, after, left, top, width of the crop (the height follows from SIZE)
PAIRS = {
    "sight": ("readme/si-off_*_t0.png", "readme/si-on_*_t0.png", 4, 150, 1100),
    "light": ("readme/l25-off_*_b.png", "readme/l25-on_*_b.png", 560, 330, 1420),
    "shadows": ("readme/sr-off_*_a.png", "readme/sr-on_*_a.png", 480, 290, 1000),
    "shroud": ("readme/w2-off_*_w.png", "readme/w2-on_*_w.png", 60, 80, 2440),
    "letter": ("readme/le3-off_*_let.png", "readme/le3-on_*_let.png", 402, 215, 312),
    "dialog": ("readme/dl3-off_*_d1.png", "readme/dl3-on_*_d1.png", 985, 1208, 590),
    "quests": ("before-after/v0.04/holy-weapons-en-before.png", "before-after/v0.04/holy-weapons-en-after.png", 0, 262, 930),
    "fog": ("before-after/v0.05/launcher-fog-before.png", "before-after/v0.05/launcher-fog-after.png", 1900, 480, 660),
    "windows": ("before-after/v0.05/launcher-windows-before.png", "before-after/v0.05/launcher-windows-after.png", 1140, 150, 500),
    "map": ("before-after/v0.05/launcher-map-before.png", "before-after/v0.05/launcher-map-after.png", 3, 42, 194),
    "alix": ("before-after/v0.05/launcher-alix-before.png", "before-after/v0.05/launcher-alix-after.png", 950, 1146, 660),
    "menu": ("before-after/v0.05/launcher-menu-before.png", "before-after/v0.05/launcher-menu-after.png", 786, 704, 790),
    "floor": ("before-after/v0.05/launcher-floor-before.png", "before-after/v0.05/launcher-floor-after.png", 900, 480, 660),
    "frost": ("before-after/v0.05/launcher-frost-before.png", "before-after/v0.05/launcher-frost-after.png", 1060, 582, 440),
    "combat": ("before-after/v0.05/launcher-combat-before.png", "before-after/v0.05/launcher-combat-after.png", 720, 500, 660),
}


def main():
    source = pathlib.Path(sys.argv[1])
    target = pathlib.Path(__file__).resolve().parents[2] / "assets" / "launcher"
    sheet = Image.new("RGB", (SIZE[0] * 2 + 10, (SIZE[1] + 10) * len(PAIRS)))
    for row, (name, (before, after, x, y, w)) in enumerate(PAIRS.items()):
        for i, pattern in enumerate((before, after)):
            file = glob.glob(str(source / pattern))[-1]
            h = round(w * SIZE[1] / SIZE[0])
            picture = Image.open(file).convert("RGB").crop((x, y, x + w, y + h)).resize(SIZE, Image.LANCZOS)
            picture.save(target / f"{name}-{i}.jpg", quality=86, optimize=True)
            sheet.paste(picture, (i * (SIZE[0] + 10), row * (SIZE[1] + 10)))
    if len(sys.argv) > 2:
        sheet.save(sys.argv[2])


if __name__ == "__main__":
    main()
