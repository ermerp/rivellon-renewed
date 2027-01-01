"""python icon.py: draws assets/launcher/icon.ico, the icon of RivellonRenewed.exe (needs Pillow).

Two R in the program's title face, gold in front of bone, filling the square; the smallest sizes show one R,
because two blur there. The same numbers every time (fixed seed)."""
import pathlib, random
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = pathlib.Path(__file__).resolve().parents[2]
N = 1024
DARK = (8, 9, 14)
BONE = [(0, (250, 244, 215)), (.45, (222, 211, 168)), (.75, (168, 155, 112)), (1, (120, 108, 75))]
GOLD = [(0, (255, 236, 140)), (.4, (246, 200, 60)), (.7, (196, 138, 28)), (1, (120, 76, 14))]
SIZES = (16, 20, 24, 32, 40, 48, 64, 128, 256)


def letter(size, x, y):
    font = ImageFont.truetype(str(ROOT / 'assets/fonts/UncialAntiqua-Regular.ttf'), size)
    mask = Image.new('L', (N, N))
    draw = ImageDraw.Draw(mask)
    l, t, r, b = draw.textbbox((0, 0), 'R', font=font)
    draw.text((x - (l + r) / 2, y - (t + b) / 2), 'R', font=font, fill=255)
    return mask


def grow(mask, by):
    while by > 0:
        step = min(by, 3)
        mask = mask.filter(ImageFilter.MaxFilter(2 * step + 1))
        by -= step
    return mask


def metal(mask, stops):
    """Light from above, worn surface, bright upper left and dark lower right edges."""
    _, top, _, bottom = mask.getbbox()
    column = Image.new('RGB', (1, bottom - top))
    for y in range(column.height):
        t = y / (column.height - 1)
        for (a, one), (b, two) in zip(stops, stops[1:]):
            if a <= t <= b:
                column.putpixel((0, y), tuple(int(p + (q - p) * (t - a) / (b - a)) for p, q in zip(one, two)))
                break
    face = Image.new('RGB', (N, N))
    face.paste(column.resize((N, column.height)), (0, top))
    grain = Image.new('L', (N // 14, N // 14))
    grain.putdata([random.randint(205, 255) for _ in range(grain.width * grain.height)])
    face = ImageChops.multiply(face, Image.merge('RGB', [grain.resize((N, N), Image.BICUBIC)] * 3))
    soft = mask.filter(ImageFilter.GaussianBlur(7))
    for offset, color in ((7, (255, 252, 235)), (-7, (45, 32, 12))):
        edge = ImageChops.subtract(mask, ImageChops.offset(soft, offset, offset)).point(lambda v: v * 6 // 10)
        face = Image.composite(Image.new('RGB', (N, N), color), face, edge)
    return face


def icon(letters, outline):
    picture = Image.new('RGB', (N, N), DARK)
    together = Image.new('L', (N, N))
    for mask, stops in letters:
        picture.paste(DARK, (0, 0), grow(mask, outline).filter(ImageFilter.GaussianBlur(3)))
        picture.paste(metal(mask, stops), (0, 0), mask)
        together = ImageChops.lighter(together, mask)
    picture = picture.convert('RGBA')
    picture.putalpha(grow(together, outline).filter(ImageFilter.GaussianBlur(1.5)))
    picture = picture.crop(picture.getchannel('A').getbbox())
    scale = N / max(picture.size)
    picture = picture.resize((round(picture.width * scale), round(picture.height * scale)), Image.LANCZOS)
    square = Image.new('RGBA', (N, N))
    square.paste(picture, ((N - picture.width) // 2, (N - picture.height) // 2))
    return square


random.seed(7)
both = icon([(letter(740, 512 + 72, 512 - 72), BONE), (letter(740, 512 - 72, 512 + 72), GOLD)], 20)
one = icon([(letter(820, 512, 512), GOLD)], 36)
pictures = [(one if size <= 20 else both).resize((size, size), Image.LANCZOS) for size in SIZES]
pictures[-1].save(ROOT / 'assets/launcher/icon.ico', sizes=[(s, s) for s in SIZES], append_images=pictures[:-1])
