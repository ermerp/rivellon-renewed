"""Makes assets/launcher/forest.jpg, the background of RivellonRenewed.exe: "The Dark Wood" by
Ivan Shishkin (1876, public domain), cut to 16:10 and recolored to a night with a warm path.

    python tools/launcher/forest.py <painting.jpg>

The painting: Wikimedia Commons, "File:Иван И. Шишкин - Темное дерево.jpg", 2000x1270. Needs numpy
and Pillow."""
import hashlib
import pathlib
import sys

import numpy as np
from PIL import Image

SHA1 = "84859b2f23e8eb95c6b7b6856fc90fc71a0198db"
OUT = pathlib.Path(__file__).resolve().parents[2] / "assets" / "launcher" / "forest.jpg"

data = pathlib.Path(sys.argv[1]).read_bytes()
if hashlib.sha1(data).hexdigest() != SHA1:
    sys.exit("not the expected file")
painting = Image.open(sys.argv[1]).convert("RGB")
w, h = painting.size
painting = painting.crop((0, 0, w, w * 10 // 16)).resize((1920, 1200), Image.LANCZOS)

rgb = np.asarray(painting, float) / 255
light = (rgb @ [0.3, 0.59, 0.11])[..., None]
y = np.linspace(0, 1, 1200)[:, None]
x = np.linspace(0, 1, 1920)[None]
night = light * [0.62, 0.78, 1.12]
warm = rgb * [1.0, 0.86, 0.62]
path = (np.clip((y - 0.55) / 0.35, 0, 1) * np.exp(-(((x - 0.62) / 0.32) ** 2)))[..., None] * 0.75
out = ((night * 0.8 + rgb * 0.2) * (1 - path) + warm * path) ** 1.18 * 0.92
out *= (1 - 0.55 * np.clip((x - 0.5) ** 2 * 2.2 + (y - 0.45) ** 2 * 1.4, 0, 1))[..., None]
haze = np.exp(-(((x - 0.5) / 0.22) ** 2) - ((y - 0.3) / 0.28) ** 2)[..., None] * 0.22
out = out * (1 - haze) + np.array([0.42, 0.47, 0.60]) * haze
OUT.parent.mkdir(parents=True, exist_ok=True)
Image.fromarray((out.clip(0, 1) * 255).astype("uint8")).save(OUT, quality=90, optimize=True)
print(OUT, OUT.stat().st_size)
