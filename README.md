# Mod Settings

![Mod Settings](docs/images/thumbnail.jpg)

One place for your mods' settings: each mod gets a line in the pause menu's **VISE Plugins** list, next to the
plugins that bring a page of their own. Picking it opens a page with that mod's switches, lists and sliders, while
the game stays paused. Any mod can join.

For VISE 0.9.8 or newer; tested in game with 1.0.0. The only thing it changes in the game is the icon beside VISE Plugins, a gear, and
only on build 1.0.2.1 without Extras Menu, which needs the same place in the game.

![VISE Plugins in the pause menu, and the list it opens](docs/images/menu.png)

![The page of a mod: a switch, a slider and the help text](docs/images/page.png)

## Install

Extract the zip into the folder with your launcher's `.exe` (the one with `vise_core.dll`). You should then have
`plugins\mod-settings.asi`, the folder `plugins\mod_settings\` and `scripts\lib\mod_settings.luau`.

**Update:** close the game and extract the new version over the old one. Your settings are kept.

These mods have a page:

- [Better Shopping](https://github.com/clock-worked/better-shopping) 1.1.0 or newer
- [Better ATMs](https://github.com/clock-worked/better-atms) 1.2.0 or newer
- [Just Quit](https://github.com/clock-worked/just-quit) 1.2.0 or newer
- Vehicle Trunk: [Extended Trunk Outfits](https://gta6-mods.fr/en/extended-trunk-outfits/), by Vausito
- Hair Control: [Hair Control](https://gta6-mods.fr/en/hair-control/), by Vausito
- Saved Outfits: [More Saved Outfits and Rename](https://gta6-mods.fr/en/more-saved-outfits-and-rename/), by Vausito

None is included. Report bugs in the menu here, not to Vausito.

## Use it

1. Pause the game and pick **VISE Plugins**, then a mod.
2. Change what you like, with a controller, the keyboard or the mouse. The text on the right explains the chosen row.
3. Go back. It is already saved. A row that says "Restart needed" is used from the next start.

The page follows the game's language: English, French, German, Italian, Spanish, Portuguese (Brazil), Polish, Russian,
Korean, Japanese and Chinese. A mod's own texts stay as its author wrote them. Corrections go in `src/words.hpp`.

A mod is in the list only if its author added it, or a settings file for it is in `plugins\mod_settings\`.

## For developers: add your mod

New here? [docs/START.md](docs/START.md) takes you through it in five steps. Your mod does not depend on Mod Settings:
it also works for players who do not have it.

Pick the way that fits your mod. All three give you the same page. The files are in this repository and in
`Mod-Settings-SDK-<version>.zip`.

| Your mod | What to do |
| --- | --- |
| A Luau script | Use `scripts\lib\mod_settings.luau` |
| A C++ plugin for VISE | Use `sdk\cpp\mod_settings.hpp` |
| Anything that reads a `.txt`, `.ini` or `.cfg` | Ship a settings file. No code |

There are three kinds of row: a **switch**, a **list** and a **number**. If your mod reads a setting only when the game
starts, add `restart = true` (C++: `.needs_restart()` after it): the page then tells the player.

Want a page in your own look instead? [docs/LOOK.md](docs/LOOK.md) says what you can change here, and how to hook a page
you draw yourself into the same list, with an example to copy.

### Luau

Put a copy of `mod_settings.luau` in your package's `scripts\lib\`. Your mod then also works for players who do
not have Mod Settings: `get` gives the defaults, or the last values it heard.

```lua
local ModSettings = require("@/mod_settings") -- in a loose script: "mod_settings"

local settings = ModSettings.register({
    id = "my_mod",       -- unique among mods: letters, digits, _ or -
    name = "My Mod",     -- its line in the list, keep it short
    rows = {
        { kind = "switch", key = "enabled", label = "Enabled", default = true },
        { kind = "list", key = "show", label = "Show as", options = { "Fraction", "Percentage" }, default = 1 },
        { kind = "number", key = "range", label = "Range", low = 1, high = 10, default = 5,
          help = "Shown beside the list when the row is chosen." },
    },
    on_change = function(key, value)
        vise.log(key .. " is now " .. tostring(value))
    end,
})

settings.ready(function() ... end) -- runs once: from here on `get` gives what the player chose
if settings.get("enabled") then ... end
settings.set("enabled", false) -- when your mod changes it itself, say by a hotkey
```

`get` returns true or false for a switch, a number, or the option's place (from 1) for a list. Call `register` while
the script loads. What you need at the start, read in `ready`: before that `get` can still give an older value. A mistake stops the script, and `vise.log` names the row and what is wrong.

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

if (settings.get("enabled")) { /* ... */ } // after start(), from any thread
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
      "help": "How far away the mod looks.", "restart": true }
  ]
}
```

Mod Settings changes only the value on that line. The rest of the file stays as it is, and the player's first
version is kept as `my_mod.ini.before-mod-settings`. The three files in `plugins\mod_settings\` are examples.
All fields are in [docs/FORMAT.md](docs/FORMAT.md).

## Good to know

- A value is saved as the player changes it (a slider once it rests). Your mod hears of it when the game is unpaused, because
  VISE scripts do not run while it is paused. If the player quits first, it hears of it at the next start.
- Add new options at the end of a list: what is saved is the option's place.
- 30 mods, 128 rows in one mod and 512 in all, 96 options in a list.
- VISE has 64 lines for all plugins together. A mod that has a page of its own under the same name gets "(Mod Settings)" behind it here.
- Whole numbers only. No text entry, buttons or key binding. No translations.

## Build and test

```powershell
.\build.cmd ..\vise-src out
```

```powershell
python tests\run.py
```

`python mod_page.py <declaration.json> <picture.jpg> "HEADLINE"` draws a picture of any mod's page.

`build.cmd` also runs the C++ tests and builds the C++ examples. `python tests\picture.py out\page.txt out\page.png` makes a picture of
the page the tests drew. `tests\cases.json` holds declarations that both
libraries must judge alike.

| File | What it holds |
| --- | --- |
| `src\settings.hpp` | The kinds of setting and their rules |
| `src\store.hpp` | All mods' settings, their values, saving. No game in it |
| `src\page.hpp` | A mod's page: the buttons and the drawing. No game in it |
| `src\input.hpp` | Reads the keyboard, mouse and controllers |
| `src\icon.hpp`, `src\gear.hpp` | The gear beside VISE Plugins. The only part a game update can break; the row then keeps VISE's icon |
| `src\mod_settings.cpp` | Joins them and talks to mods |

## License

MIT. Copy the libraries into your mod, whatever its license. The page follows the look of VISE's own (MIT): see `THIRD-PARTY.txt`.
