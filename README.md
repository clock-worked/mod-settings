# Mod Settings

Adds a **Mod Settings** row to GTA VI's pause menu. It opens the game's own Settings screen with one tab for
each mod, so the game stays paused. Any mod can add a tab.

For game build 1.0.2.1 with VISE 0.9.7 or newer.

## Install

Extract the zip into the folder with your launcher's `.exe` (the one with `vise_core.dll`). You should then have
`plugins\mod-settings.asi`, the folder `plugins\mod_settings\` and `scripts\lib\mod_settings.luau`.

Take `extras_menu.asi` out of `plugins\`: both change the same screen, and VISE lets only one do so.
The settings of its three mods, all by Vausito, are in Mod Settings too:

- Vehicle Trunk: [Extended Trunk Outfits](https://gta6-mods.fr/en/extended-trunk-outfits/)
- Hair Control: [Hair Control](https://gta6-mods.fr/en/hair-control/)
- Saved Outfits: [More Saved Outfits and Rename](https://gta6-mods.fr/en/more-saved-outfits-and-rename/)

They are not included. Report bugs in the menu here, not to Vausito.

## Use it

1. Pause the game and pick **Mod Settings**.
2. Choose a mod's tab, the same way as in the game's own Settings.
3. Change what you like. The text under the list explains the highlighted row.
4. Go back. It is already saved. If the text says "Restart the game to apply", the mod uses it from the next start.

A mod has a tab only if its author added one, or a settings file for it is in `plugins\mod_settings\`.

## For developers: add your mod

Pick the way that fits your mod. All three give you the same tab. The files are in this repository and in
`Mod-Settings-SDK-<version>.zip`.

| Your mod | What to do |
| --- | --- |
| A Luau script | Use `scripts\lib\mod_settings.luau` |
| A C++ plugin for VISE | Use `sdk\cpp\mod_settings.hpp` |
| Anything that reads a `.txt`, `.ini` or `.cfg` | Ship a settings file. No code |

There are three kinds of row: a **switch**, a **list** and a **number**.

### Luau

Put a copy of `mod_settings.luau` in your package's `scripts\lib\`. Your mod then also works for players who do
not have Mod Settings: `get` gives the defaults, or the last values it heard.

```lua
local ModSettings = require("@/mod_settings") -- in a loose script: "mod_settings"

local settings = ModSettings.register({
    id = "my_mod",       -- unique among mods: letters, digits, _ or -
    name = "My Mod",     -- the tab's title, keep it short
    rows = {
        { kind = "switch", key = "enabled", label = "Enabled", default = true },
        { kind = "list", key = "show", label = "Show as", options = { "Fraction", "Percentage" }, default = 1 },
        { kind = "number", key = "range", label = "Range", low = 1, high = 10, default = 5,
          help = "Shown under the list when the row is highlighted." },
    },
    on_change = function(key, value)
        vise.log(key .. " is now " .. tostring(value))
    end,
})

if settings.get("enabled") then ... end
settings.set("enabled", false) -- when your mod changes it itself, say by a hotkey
```

`get` returns true or false for a switch, a number, or the option's place (from 1) for a list. Call `register` while
the script loads. A mistake stops the script, and `vise.log` names the row and what is wrong.

### C++

Copy the two files of `sdk\cpp\` into your project. A whole plugin is in `examples\cpp_mod.cpp`.

```cpp
static mod_settings::Mod settings("my_mod", "My Mod");

// in vise_plugin_init
settings.toggle("enabled", "Enabled", true)
    .list("show", "Show as", {"Fraction", "Percentage"}, 1)
    .number("range", "Range", 5, 1, 10)
    .on_change([](std::string_view key, int value) { /* ... */ })
    .start(vise::Host(host));

if (settings.get("enabled")) { /* ... */ } // from any thread
```

### A settings file

If your mod reads lines like `range = 5` from a text file, describe them in
`plugins\mod_settings\<your mod>.json` and ship that with your mod:

```json
{
  "version": 1,
  "id": "my_mod",
  "name": "My Mod",
  "file": "plugins/my_mod.ini",
  "needs": "plugins/my_mod.asi",
  "rows": [
    { "kind": "switch", "key": "enabled", "label": "Enabled", "default": true },
    { "kind": "number", "key": "range", "section": "Advanced", "label": "Range", "low": 1, "high": 10, "default": 5,
      "help": "Restart the game to apply." }
  ]
}
```

Mod Settings changes only the value on that line. The rest of the file stays as it is, and the player's first
version is kept as `my_mod.ini.before-mod-settings`. The three files in `plugins\mod_settings\` are examples.
All fields are in [docs/FORMAT.md](docs/FORMAT.md).

## Good to know

- A value is saved the moment the player changes it. Your mod hears of it when the game is unpaused, because
  VISE scripts do not run while it is paused. If the player quits first, it hears of it at the next start.
- Add new options at the end of a list: what is saved is the option's place.
- 30 mods, 128 rows in one mod and 512 in all, 96 options in a list.
- VISE has room for 1024 different texts, all mods together. Rows beyond that stay hidden, and `vise.log` says so.
- Whole numbers only. No text entry, buttons or key binding. No translations.

## Build and test

```powershell
.\build.cmd ..\vise-src out
```

```powershell
python tests\run.py
```

`build.cmd` also runs the C++ tests and builds the example. `tests\cases.json` holds declarations that both
libraries must judge alike.

| File | What it holds |
| --- | --- |
| `src\settings.hpp` | The kinds of setting and their rules |
| `src\store.hpp` | All mods' settings, their values, saving. No game in it |
| `src\screen.hpp`, `src\pause_row.hpp` | The game's menu. All that a game update can break is here and in `src\sites.hpp` |
| `src\mod_settings.cpp` | Joins them and talks to mods |

## License

MIT. Copy the libraries into your mod, whatever its license. Screen handling is adapted from Extras Menu by Vausito (MIT): see `THIRD-PARTY.txt`.
