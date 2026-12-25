-- Run by tests/run.py, which puts the library above this as `ModSettings`, tests/cases.json
-- as `CASES` and a stand-in `vise` as `game`.
local checks, failed = 0, 0
local function check(ok: boolean, what: string)
    checks += 1
    if not ok then
        failed += 1
        print("FAIL " .. what)
    end
end

for _, case in CASES do -- the plugin runs the same ones
    if not case.plugin_only then
        local problem = ModSettings.problem(case.declaration)
        local good = if case.why == "" then problem == nil
            else problem ~= nil and string.find(problem, case.why, 1, true) ~= nil
        check(good, case.what .. ": " .. tostring(problem))
    end
end

local heard = {}
game.saved["mod_settings.shop.range"] = 99
local settings = ModSettings.register({
    id = "shop",
    name = "Shop",
    rows = {
        { kind = "switch", key = "on", label = "Enabled", default = true },
        { kind = "list", key = "show", label = "Show as", options = { "Fraction", "Percentage" }, default = 1 },
        { kind = "number", key = "range", label = "Range", low = 1, high = 10, default = 5 },
    },
    on_change = function(key, value)
        table.insert(heard, key .. "=" .. tostring(value))
    end,
} :: any)
check(settings.get("on") == true and settings.get("show") == 1, "defaults")
check(settings.get("range") == 10, "a value we knew is kept inside its range")
local said = game.sent[1]
check(said.name == "mod-settings:declare" and said.data.version == 1 and said.data.id == "shop", "declares at once")
check(said.data.rows[3].value == 10 and said.data.rows[3].kind == "number", "with the values we knew")

game.fire("mod-settings:values", { mod = "shop", values = { on = false, show = 1, range = 10 } })
check(settings.get("on") == false and table.concat(heard, " ") == "on=false", "a change made just before quitting arrives")
game.fire("mod-settings:changed", { mod = "shop", key = "show", value = 2 })
game.fire("mod-settings:changed", { mod = "other", key = "range", value = 1 })
game.fire("mod-settings:changed", { mod = "shop", key = "gone", value = 1 })
check(settings.get("show") == 2 and settings.get("range") == 10, "changes")
check(table.concat(heard, " ") == "on=false show=2", "on_change")
check(game.saved["mod_settings.shop.on"] == false, "remembered")
game.fire("mod-settings:refused", { mod = "shop", why = "no room" })
check(string.find(game.logged[1], "no room", 1, true) ~= nil, "the author is told")

local before = #game.sent
settings.set("range", 3)
local set = game.sent[#game.sent]
check(settings.get("range") == 3 and set.name == "mod-settings:set" and set.data.value == 3, "set tells the plugin")
settings.set("range", 3)
check(#game.sent == before + 1, "set with no change says nothing")
check(#heard == 2, "set does not call on_change")
check(not pcall(settings.set, "range", "three"), "set refuses a wrong type")
check(not pcall(settings.get, "rnage"), "get refuses an unknown key")
check(not pcall(ModSettings.register, { id = "x" }), "register refuses a bad declaration")

game.fire_unload("shutdown")
check(#game.sent == before + 1, "nothing on shutdown")
game.fire_unload("reload")
check(game.sent[#game.sent].name == "mod-settings:remove" and game.sent[#game.sent].data.mod == "shop", "removed on reload")

print(string.format("%d checks, %d failed", checks, failed))
