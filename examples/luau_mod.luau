--!strict
-- Every kind of setting, from a Luau script. Copy it to scripts\ to try it.
local ModSettings = require("mod_settings")

ModSettings.register({
    id = "settings_test",
    name = "Test",
    rows = {
        { kind = "switch", key = "switch", label = "A switch", help = "Only here for the test.", default = true },
        { kind = "list", key = "list", label = "A list", options = { "Fraction", "Percentage", "Remaining", "None" }, default = 1 },
        { kind = "number", key = "number", label = "A number", low = 1, high = 10, default = 5 },
    },
    on_change = function(key: string, value: any)
        vise.log("mod_settings_test: " .. key .. " is now " .. tostring(value))
    end,
})

vise.log("mod_settings_test: loaded")
