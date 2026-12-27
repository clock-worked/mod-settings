"""Draws the mod page's pictures from art/ into docs/images/: python page_images.py [thumbnail]"""
import re
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent
ART, OUT = ROOT / "art", ROOT / "docs/images"
W, H = 1920, 1080
LANCZOS = Image.LANCZOS


def backdrop(light=0.62):
    """The palms of the game's own alert screen, darker towards the edges and the foot."""
    palms = Image.open(ART / "palms.webp").convert("RGB")
    palms = palms.crop((1120, 0, 2000, 495)).resize((W, H), LANCZOS).filter(ImageFilter.GaussianBlur(5))
    a = np.asarray(palms, dtype=np.float32)
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    glow = np.exp(-(((x - 960) / 1000) ** 2 + ((y - 380) / 560) ** 2))[..., None]
    a *= light * (0.30 + 0.70 * glow) * np.array([0.92, 0.84, 1.10], dtype=np.float32)
    a *= 1 - 0.75 * np.clip((y - 700) / 300, 0, 1)[..., None]
    return Image.fromarray(np.clip(a, 0, 255).astype("uint8"))


def shadow(image, mask, down, blur, strength):
    dark = ImageChops.offset(mask, 0, down).filter(ImageFilter.GaussianBlur(blur))
    image.paste((0, 0, 0), (0, 0), dark.point(lambda v: int(v * strength)))


def card(image, picture, x, y, wide):
    """A piece of a screenshot with round corners."""
    picture = picture.convert("RGB").resize((wide, round(picture.height * wide / picture.width)), LANCZOS)
    k = 4
    mask = Image.new("L", (picture.width * k, picture.height * k))
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, mask.width - 1, mask.height - 1), 20 * k, fill=255)
    mask = mask.resize(picture.size, LANCZOS)
    whole = Image.new("L", image.size)
    whole.paste(mask, (x, y))
    shadow(image, whole, 16, 26, 0.8)
    image.paste(picture, (x, y), mask)
    return picture.height


def shot(name, box):
    return Image.open(ART / name).convert("RGB").crop(box)


def title(image, width=1800, middle=930):
    logo = Image.open(ART / "logo.webp").convert("RGBA")
    logo = logo.crop(logo.getchannel("A").point(lambda v: 255 if v > 8 else 0).getbbox())
    logo = logo.resize((width, round(logo.height * width / logo.width)), LANCZOS)
    x, y = (W - width) // 2, middle - logo.height // 2
    whole = Image.new("L", image.size)
    whole.paste(logo.getchannel("A"), (x, y))
    shadow(image, whole, 10, 18, 0.9)
    image.paste(logo, (x, y), logo)


def caption(image, big, small, y=925):
    """White words on a dark foot, the same on every picture."""
    foot = np.asarray(image, dtype=np.float32)
    rows = np.arange(H, dtype=np.float32)[:, None, None]
    foot = foot * (1 - 0.88 * np.clip((rows - (y - 190)) / 190, 0, 1))
    image = Image.fromarray(foot.astype("uint8"))
    d = ImageDraw.Draw(image)
    for text, size, at, colour in ((big, 82, y, "white"), (small, 40, y + 78, (244, 160, 214))):
        font = ImageFont.truetype("bahnschrift.ttf", size)
        font.set_variation_by_axes([700 if size > 50 else 500, 82])
        d.text((W // 2, at), text, font=font, fill=colour, anchor="mm")
    return image


def menu(top=920, foot=1470):
    return shot("menu.webp", (30, top, 980, foot))


def page(foot):
    """The settings of the page, without the empty stretch between a label and its slider: larger words."""
    left, right = shot("page.webp", (14, 8, 225, foot)), shot("page.webp", (445, 8, 1106, foot))
    whole = Image.new("RGB", (left.width + right.width, left.height))
    whole.paste(left, (0, 0))
    whole.paste(right, (left.width, 0))
    return whole


def thumbnail():
    image = backdrop(0.95)
    card(image, menu(), 90, 130, 720)
    card(image, page(270), 690, 385, 1150)
    title(image)
    return image


def one_list():
    image = backdrop(0.8)
    card(image, shot("menu.webp", (20, 380, 1000, 1480)), 250, 70, 640)
    card(image, shot("list.webp", (20, 50, 990, 1138)), 1030, 70, 640)
    return caption(image, "ONE LIST FOR YOUR MODS' SETTINGS", "Pause the game and pick VISE Plugins.")


def paused():
    image = backdrop(0.8)
    card(image, page(330), 160, 130, 1600)
    return caption(image, "CHANGE THEM FROM THE PAUSE MENU", "Switches, lists and sliders.  Saved as you go.")


CODE = """{
  "version": 1, "id": "saved_outfits",
  "name": "Saved Outfits",
  "file": "plugins/saved_outfits.txt",
  "rows": [
    { "kind": "switch", "key": "rename",
      "label": "Rename with any name",
      "default": true },
    { "kind": "number", "key": "saved_outfits",
      "label": "Saved outfits per character",
      "low": 10, "high": 31, "default": 20 }
  ]
}"""


def developers():
    image = backdrop(0.8)
    k = 2
    code = Image.new("RGB", (850 * k, 640 * k), (30, 27, 40))
    d = ImageDraw.Draw(code)
    font = ImageFont.truetype("consola.ttf", 30 * k)
    for n, line in enumerate(CODE.split("\n")):
        x = 36 * k
        for words in re.findall(r'"[^"]*"(?=:)|"[^"]*"|[^"]+', line):
            name = words[0] == '"' and f"{words}:" in line
            colour = (250, 150, 200) if name else (255, 205, 140) if words[0] == '"' else (225, 220, 235)
            d.text((x, (30 + n * 45) * k), words, font=font, fill=colour)
            x += d.textlength(words, font=font)
    card(image, code, 70, 90, 850)
    card(image, page(270), 970, 258, 880)
    return caption(image, "ANY MOD CAN JOIN", "With a settings file, Luau or C++.")


PICTURES = {"thumbnail": thumbnail, "one-list": one_list, "paused": paused, "developers": developers}

if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    for name in sys.argv[1:] or PICTURES:
        PICTURES[name]().save(OUT / f"{name}.jpg", quality=92)
        print(name, (OUT / f"{name}.jpg").stat().st_size // 1024, "KB")
