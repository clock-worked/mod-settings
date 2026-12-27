"""Draws a gallery picture of any mod's settings page, in the style of the other pictures:

    python mod_page.py <declaration.json> <picture.jpg> "HEADLINE" ["The line below it"]

Needs out/test.exe (build.cmd). One at a time: test.exe uses one folder for its files. The page is drawn by the plugin's own code, not photographed in the game.
"""
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image

import page_images as style

declaration, target, big = Path(sys.argv[1]).resolve(), Path(sys.argv[2]), sys.argv[3]
small = sys.argv[4] if len(sys.argv) > 4 else "Optional settings in the pause menu, with the Mod Settings mod."
with tempfile.TemporaryDirectory() as folder:
    drawn, whole = Path(folder) / "page.txt", Path(folder) / "page.png"
    subprocess.run([style.ROOT / "out/test.exe", "draw", declaration, drawn], check=True)
    subprocess.run([sys.executable, style.ROOT / "tests/picture.py", drawn, whole, "4k"], check=True)
    page = Image.open(whole).convert("RGB")

# The column with the settings, down to its last line. The empty stretch between a label and its value is made
# narrower, so that the words are larger.
rows = declaration.read_text(encoding="utf-8").count('"key"') + 1  # and Reset to defaults
foot = 272 + rows * 112 + 60
parts = [page.crop((30, 20, 760, foot)), page.crop((760, 20, 1600, foot)).resize((300, foot - 20), style.LANCZOS),
         page.crop((1600, 20, 2106, foot))]
column = Image.new("RGB", (sum(p.width for p in parts), foot - 20))
x = 0
for p in parts:
    column.paste(p, (x, 0))
    x += p.width
image = style.backdrop(0.8)
wide = min(1600, round(700 * column.width / column.height))
high = round(wide * column.height / column.width)
style.card(image, column, (style.W - wide) // 2, (820 - high) // 2, wide)
style.caption(image, big, small).save(target, quality=92)
print(target, target.stat().st_size // 1024, "KB")
