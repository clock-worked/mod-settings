# Mod Settings

Adds a **Mod Settings** row to GTA VI's pause menu. It opens the game's own Settings screen with one tab for
each mod, so the game stays paused.

For game build 1.0.2.1 with VISE 0.9.9 (0.9.7 works too). Cannot run beside Extras Menu: both change the same screen.

## Add settings to your mod

Luau, in `scripts\`. Call `register` at the top of your script, not from a tick:

```lua
local ModSettings = require("mod_settings")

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
```

| Kind | Needs | `get` returns |
| --- | --- | --- |
| `switch` | `default` true or false | boolean |
| `list` | `options` (2 to 32), `default` | the option's place, from 1 |
| `number` | `low`, `high`, `default`, all whole numbers | number |

Every row has a `key` and a `label`; `help` is optional. Rows show in the order you give them.

- `settings.get(key)` reads a value. It is right from the moment `register` returns.
- `settings.set(key, value)` is for changes your mod makes itself, such as a hotkey. It does not call `on_change`.
- Values are saved for you, in your script's own saved data.
- A change the player makes reaches your script when the game is unpaused, because VISE scripts do not run
  while it is paused.
- A mistake in the declaration stops your script loading, and `vise.log` names the row and what is wrong.

### Work without Mod Settings too

`require` fails when a player does not have it. To keep your mod running:

```lua
local ok, ModSettings = pcall(require, "mod_settings")
local settings = if ok then ModSettings.register(MY_SETTINGS) else nil
local function range(): number
    return if settings then settings.get("range") else 5
end
```

## Limits

- 30 mods, 128 rows in one mod and 512 in all, 32 options in a list.
- Switches, lists and whole numbers only: no text entry, buttons or key binding.
- Texts show as written; there are no translations.

## Build and test

```powershell
.\build.cmd ..\vise-src out
```

```powershell
python tests\run.py
```

`build.cmd` also runs the C++ tests. `plugins\mod-settings.asi` goes in the game's `plugins\`, and
`scripts\lib\mod_settings.luau` in `scripts\lib\`. `scripts\mod_settings_test.luau` is a test tab; do not ship it.

Screen handling is adapted from Extras Menu by Vausito (MIT): see `THIRD-PARTY.txt`.
