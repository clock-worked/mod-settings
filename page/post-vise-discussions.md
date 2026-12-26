# Mod Settings: give your mod a tab in the game's own Settings screen

Mod Settings adds a row to the pause menu. It opens GTA VI's Settings screen with one tab per mod, using the game's real switches, lists and sliders, while the game stays paused. Any mod can add a tab.

**Your mod already reads a .txt, .ini or .cfg?** Ship one JSON file, no code:

```json
{
  "version": 1,
  "id": "my_mod",
  "name": "My Mod",
  "file": "plugins/my_mod.ini",
  "rows": [
    { "kind": "switch", "key": "enabled", "label": "Enabled", "default": true },
    { "kind": "number", "key": "range", "label": "Range", "low": 1, "high": 10, "default": 5 }
  ]
}
```

**Luau:**

```lua
local ModSettings = require("@/mod_settings") -- your own copy, in your package's scripts/lib

local settings = ModSettings.register({
    id = "my_mod", name = "My Mod",
    rows = { { kind = "switch", key = "enabled", label = "Enabled", default = true } },
    on_change = function(key, value) vise.log(key .. " is now " .. tostring(value)) end,
})
```

The Luau library also works for players who don't have Mod Settings: your mod just gets its defaults. There is a C++ header for `.asi` plugins too.

**Limits, so nobody is surprised**
- Game build 1.0.2.1 only. Tested in game with VISE 0.9.10 on LMB 0.8.1.
- It can't run together with Extras Menu, and probably not with Native Settings: they change the same screen.
- Whole numbers only. No text entry or key binding yet.
- Scripts don't run while the game is paused, so your mod hears of a change when the player unpauses.

Guide, examples and downloads: https://github.com/clock-worked/mod-settings (MIT)

Want a tab for your mod but no time? Tell me which settings file it reads and I'll write the JSON for you. I'd also like to hear what's missing for your mod.
