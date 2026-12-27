"""Makes a picture of what test.exe wrote down: python tests/picture.py out/page.txt out/page.png [4k]"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

FONT = ("segoeui.ttf", "seguisb.ttf", "segoeuib.ttf")
picture = Image.new("RGBA", (3840, 2160) if len(sys.argv) > 3 else (1920, 1080))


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
    if kind == "K":  # the place on the page that the next canvas may show in
        clip = [round(float(n)) for n in v]
        continue
    if kind == "C":
        sheet = Image.frombytes("RGBA", (1024, 1024), (Path(sys.argv[1]).parent / v[0]).read_bytes())
        x, y, w, h = (round(float(n)) for n in v[1:5])
        sheet = sheet.resize((w, h)).crop((clip[0] - x, clip[1] - y, clip[0] - x + clip[2], clip[1] - y + clip[3]))
        ink = rgba(v[5:9])
        layer = Image.new("RGBA", sheet.size, ink[:3])
        layer.putalpha(sheet.getchannel("A").point(lambda n: n * ink[3] // 255))
        put(layer, clip[0], clip[1])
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
