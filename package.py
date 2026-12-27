"""Makes the two release zips: python package.py <output folder of build.cmd>"""
import re
import sys
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parent
plugin = (Path(sys.argv[1]) / "plugins" / "mod-settings.asi").read_bytes()
version = re.search(r'"mod-settings", "([\d.]+)"', (root / "src/mod_settings.cpp").read_text()).group(1)
if version.encode() not in plugin:
    sys.exit(f"the plugin is not version {version}: build it again")
for name in ("scripts/lib/mod_settings.luau", "sdk/cpp/mod_settings.hpp", "sdk/cpp/mod_settings_json.hpp"):
    if f"Mod Settings {version}." not in (root / name).read_text(encoding="utf-8"):
        sys.exit(f"{name} does not say version {version}")

library = "scripts/lib/mod_settings.luau"
samples = sorted(p.relative_to(root).as_posix() for p in (root / "plugins/mod_settings").glob("*.json"))
papers = {"README.md": "README.txt", "LICENSE": "LICENSE.txt", "THIRD-PARTY.txt": "THIRD-PARTY.txt"}


def pack(name, files):
    (root / "dist").mkdir(exist_ok=True)
    target = root / "dist" / f"{name}-{version}.zip"
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as out:
        for path, data in files.items():
            out.writestr(path, data)
    print(target)


def read(names):
    return {n: (root / n).read_bytes() for n in names}


pack("Mod-Settings", {
    "plugins/mod-settings.asi": plugin,
    **read([*samples, library]),
    **{f"Mod Settings - {new}": (root / old).read_bytes() for old, new in papers.items()},
})
pack("Mod-Settings-SDK", read([library, "sdk/cpp/mod_settings.hpp", "sdk/cpp/mod_settings_json.hpp", "examples/cpp_mod.cpp",
                               "examples/luau_mod.luau", "examples/own_page.cpp", "examples/settings_file/my_mod.json",
                               "examples/settings_file/my_mod.ini", *samples, "docs/START.md", "docs/FORMAT.md", "docs/LOOK.md",
                               "docs/images/page.png", "docs/images/own-look.png", *papers]))
