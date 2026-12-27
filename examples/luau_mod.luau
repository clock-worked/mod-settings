--!strict
-- Every kind of setting, from a Luau script. Copy it to scripts\ to try it.
local ModSettings = require("mod_settings") -- in a package: "@/mod_settings"

local settings = ModSettings.register({
    id = "luau_example",
    name = "Luau Example",
    rows = {
        { kind = "switch", key = "enabled", label = "Enabled", help = "Used at once.", default = true },
        { kind = "list", key = "show", label = "Show as", options = { "Fraction", "Percentage", "None" }, default = 1 },
        -- The script reads this one only when it starts, so the page asks for a restart.
        { kind = "switch", key = "sounds", label = "Load the sounds", default = true, restart = true },
        -- Lowering this one loses something, so the page asks first.
        { kind = "number", key = "places", label = "Saved places", low = 1, high = 20, default = 10, restart = true,
          lower_warning = "Places above {value} are then deleted." },
    },
    on_change = function(key: string, value: any)
        vise.log("luau_example: " .. key .. " is now " .. tostring(value))
    end,
})

-- While a script loads, `get` can still give an older value. In here it is what the player chose.
settings.ready(function()
    vise.log("luau_example: starts with " .. tostring(settings.get("places")) .. " places")
end)
