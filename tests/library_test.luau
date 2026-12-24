-- Run by tests/run.py, which puts the library above this as `ModSettings` and
-- a stand-in `vise` as `game`.
local checks, failed = 0, 0
local function check(ok: boolean, what: string)
    checks += 1
    if not ok then
        failed += 1
        print("FAIL " .. what)
    end
end

local function spec(extra: { [string]: any }?): any
    local mod: any = {
        id = "shop",
        name = "Better\tShopping",
        rows = {
            { kind = "switch", key = "on", label = "Enabled", default = true },
            { kind = "list", key = "show", label = "Show as", options = { "Fraction", "Percentage" }, default = 1 },
            { kind = "number", key = "range", label = "Range", low = 1, high = 10, default = 5 },
        },
    }
    for k, v in pairs(extra or {}) do
        mod[k] = v
    end
    return mod
end

local heard = {}
game.saved["mod_settings.shop.range"] = 99
local settings = ModSettings.register(spec({
    on_change = function(key, value)
        table.insert(heard, key .. "=" .. tostring(value))
    end,
}))
check(settings.get("on") == true and settings.get("show") == 1, "defaults")
check(settings.get("range") == 10, "a saved value is kept inside its range")
check(game.sent[1].name == "mod-settings:declare", "declares at once")
local declared = game.sent[1].data
check(string.find(declared, "mod\tshop\tBetter Shopping\n", 1, true) == 1, "tabs in a name are cleared")
check(string.find(declared, "number\trange\tRange\t\t10\t5\t1\t10", 1, true) ~= nil, "number row")

game.fire("mod-settings:changed", { mod = "shop", key = "on", value = 0 })
game.fire("mod-settings:changed", { mod = "shop", key = "show", value = 2 })
game.fire("mod-settings:changed", { mod = "other", key = "range", value = 1 })
game.fire("mod-settings:changed", { mod = "shop", key = "gone", value = 1 })
check(settings.get("on") == false and settings.get("show") == 2 and settings.get("range") == 10, "changes")
check(table.concat(heard, " ") == "on=false show=2", "on_change")
check(game.saved["mod_settings.shop.on"] == false, "saved")

local before = #game.sent
settings.set("range", 3)
check(settings.get("range") == 3 and #game.sent == before + 1, "set declares again")
settings.set("range", 3)
check(#game.sent == before + 1, "set with no change says nothing")
check(#heard == 2, "set does not call on_change")
check(not pcall(settings.set, "range", "three"), "set refuses a wrong type")
check(not pcall(settings.get, "rnage"), "get refuses an unknown key")

game.fire_unload("reload")
check(game.sent[#game.sent].name == "mod-settings:remove", "removed on reload")

local function refused(change: (any) -> (), expect: string)
    local mod = spec()
    change(mod)
    local problem = ModSettings.problem(mod)
    check(problem ~= nil and string.find(problem, expect, 1, true) ~= nil, expect .. " / " .. tostring(problem))
end
check(ModSettings.problem(spec()) == nil, "a good declaration")
refused(function(m) m.id = "my mod" end, "id must be")
refused(function(m) m.name = "" end, "name is missing")
refused(function(m) m.rows = {} end, "rows must be")
refused(function(m) m.rows[2].key = "on" end, "used twice")
refused(function(m) m.rows[1].default = 1 end, "true or false")
refused(function(m) m.rows[2].options = { "Only" } end, "2 to")
refused(function(m) m.rows[2].default = 3 end, "option's place")
refused(function(m) m.rows[3].low = 10 end, "low below high")
refused(function(m) m.rows[3].default = 11 end, "from low to high")
refused(function(m) m.rows[1].kind = "toggle" end, "kind must be")

print(string.format("%d checks, %d failed", checks, failed))
