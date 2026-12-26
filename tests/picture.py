"""Makes a picture of what test.exe wrote down: python tests/picture.py out/page.txt out/page.png"""
import sys
from PIL import Image, ImageDraw, ImageFont

FONT = ("segoeui.ttf", "seguisb.ttf", "segoeuib.ttf")
picture = Image.new("RGBA", (1920, 1080))


def rgba(values):
    return tuple(round(max(0, min(1, float(v))) * 255) for v in values)


def put(layer, x=0, y=0):
    picture.alpha_composite(layer, (max(0, round(x)), max(0, round(y))))


for line in open(sys.argv[1], encoding="utf-8"):
    kind, *v = line.rstrip("\n").split("\t")
    if kind == "T":
        x, y, size, weight = float(v[0]), float(v[1]), round(float(v[2])), int(v[3])
        layer = Image.new("RGBA", picture.size)
        # ImGui's text size is the height of a line, Pillow's that of the letter's box
        font = ImageFont.truetype(FONT[weight], round(size * 0.75))
        ImageDraw.Draw(layer).text((x, y), v[9], rgba(v[4:8]), font, "lmr"[int(v[8])] + "a")
        put(layer)
        continue
    x, y, w, h = map(float, v[:4])
    w, h = max(1, round(w)), max(1, round(h))
    if kind == "R":
        layer = Image.new("RGBA", (w, h))
        ImageDraw.Draw(layer).rounded_rectangle((0, 0, w - 1, h - 1), float(v[8]), rgba(v[4:8]))
    else:
        a, b, down = rgba(v[4:8]), rgba(v[8:12]), v[12] == "1"
        n = h if down else w
        strip = Image.new("RGBA", (1, n) if down else (n, 1))
        strip.putdata([tuple(round(p + (q - p) * i / max(1, n - 1)) for p, q in zip(a, b)) for i in range(n)])
        layer = strip.resize((w, h))
    put(layer, x, y)
picture.convert("RGB").save(sys.argv[2])
