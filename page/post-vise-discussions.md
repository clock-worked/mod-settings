# Mod Settings: a settings page for your mod in VISE Plugins, without drawing one

Mod Settings gives each mod a line in the pause menu's VISE Plugins list and draws its page: switches, lists and sliders, with controller, keyboard and mouse, while the game stays paused. Any mod can join.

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

The Luau library also works for players who don't have Mod Settings: your mod keeps the values it knew, or its defaults. Start here: https://github.com/clock-worked/mod-settings/blob/master/docs/START.md There is a C++ header for `.asi` plugins too.

**Limits, so nobody is surprised**
- Needs VISE 0.9.8 or newer.
- The only thing it changes in the game is the icon beside VISE Plugins (a gear, on build 1.0.2.1).
- Whole numbers only. No text entry or key binding yet.
- Scripts don't run while the game is paused, so your mod hears of a change when the player unpauses.

Guide, examples and downloads: https://github.com/clock-worked/mod-settings (MIT)

Want a page for your mod but no time? Tell me which settings file it reads and I'll write the JSON for you. I'd also like to hear what's missing for your mod.
