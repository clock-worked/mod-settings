"""Runs the library's tests without the game: python tests/run.py

Uses luau.exe from tools/ (not in git), or the one in ../atm-mod/tools.
"""
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LUAU = next((p for p in (ROOT / "tools/luau.exe", ROOT.parent / "atm-mod/tools/luau.exe") if p.exists()), None)

STAND_IN = """
local game = { saved = {}, sent = {}, handlers = {}, unload = nil }
local vise = {
    storage = { get = function(k) return game.saved[k] end, set = function(k, v) game.saved[k] = v end },
    events = {
        emit = function(name, data) table.insert(game.sent, { name = name, data = data }) end,
        on = function(name, fn) game.handlers[name] = fn end,
    },
    on_unload = function(fn) game.unload = fn end,
}
function game.fire(name, data) game.handlers[name](data) end
function game.fire_unload(reason) game.unload(reason) end
"""

if LUAU is None:
    sys.exit("luau.exe not found")
library = (ROOT / "scripts/lib/mod_settings.luau").read_text(encoding="utf-8").replace("--!strict", "")
test = (ROOT / "tests/library_test.luau").read_text(encoding="utf-8")
with tempfile.TemporaryDirectory() as folder:
    bundle = Path(folder) / "bundle.luau"
    bundle.write_text(f"{STAND_IN}\nlocal ModSettings = (function()\n{library}\nend)()\n{test}", encoding="utf-8")
    done = subprocess.run([str(LUAU), str(bundle)], capture_output=True, text=True, timeout=60)
print((done.stdout + done.stderr).strip())
sys.exit(0 if done.returncode == 0 and done.stdout.strip().endswith(" 0 failed") else 1)
