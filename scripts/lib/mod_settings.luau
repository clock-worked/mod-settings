--!strict
-- Settings a mod declares appear in the game's Settings screen, under
-- "Mod Settings" in the pause menu (plugins/mod-settings.asi).
--
--   local ModSettings = require("mod_settings")
--   local settings = ModSettings.register({
--       id = "my_mod", name = "My Mod",
--       rows = {
--           { kind = "switch", key = "on", label = "Enabled", default = true },
--           { kind = "list", key = "show", label = "Show as", options = { "Fraction", "Percentage" }, default = 1 },
--           { kind = "number", key = "range", label = "Range", low = 1, high = 10, default = 5 },
--       },
--       on_change = function(key, value) end,
--   })
--   settings.get("on")
--
-- Values are kept in the mod's own saved data. A change arrives when the game is
-- unpaused. Call register while the script loads.

local ModSettings = {}

export type Row = {
    kind: "switch" | "number" | "list",
    key: string,
    label: string,
    help: string?,
    default: any,
    options: { string }?,
    low: number?,
    high: number?,
}

export type Mod = {
    id: string,
    name: string,
    rows: { Row },
    on_change: ((string, any) -> ())?,
}

local function clean(text: string): string
    return (string.gsub(text, "[\t\r\n]", " "))
end

-- A value as its row keeps it, or nil when it is not one.
local function fit(row: Row, value: any): any
    if row.kind == "switch" then
        if type(value) == "boolean" then
            return value
        end
        return nil
    end
    if type(value) ~= "number" or value ~= value then
        return nil
    end
    local low = if row.kind == "list" then 1 else row.low :: number
    local high = if row.kind == "list" then #(row.options :: { string }) else row.high :: number
    return math.clamp(math.floor(value), low, high)
end

local function number(value: any): string
    if type(value) == "boolean" then
        return if value then "1" else "0"
    end
    return tostring(value)
end

function ModSettings.encode(mod: Mod, values: { [string]: any }): string
    local lines = { table.concat({ "mod", mod.id, clean(mod.name) }, "\t") }
    for _, row in ipairs(mod.rows) do
        local fields = { row.kind :: string, row.key, clean(row.label), clean(row.help or ""),
            number(values[row.key]), number(row.default) }
        if row.kind == "number" then
            table.insert(fields, tostring(row.low))
            table.insert(fields, tostring(row.high))
        elseif row.kind == "list" then
            for _, option in ipairs(row.options :: { string }) do
                table.insert(fields, clean(option))
            end
        end
        table.insert(lines, table.concat(fields, "\t"))
    end
    return table.concat(lines, "\n")
end

function ModSettings.register(mod: Mod): { get: (string) -> any }
    local values: { [string]: any } = {}
    local rows: { [string]: Row } = {}
    for _, row in ipairs(mod.rows) do
        rows[row.key] = row
        local saved = fit(row, vise.storage.get("mod_settings." .. row.key))
        values[row.key] = if saved ~= nil then saved else row.default
    end

    vise.events.on("mod-settings:changed", function(change: any)
        if type(change) ~= "table" or change.mod ~= mod.id then
            return
        end
        local row = rows[change.key]
        if row == nil then
            return
        end
        local value: any = change.value
        if row.kind == "switch" then
            value = value == 1
        end
        value = fit(row, value)
        if value == nil or value == values[row.key] then
            return
        end
        values[row.key] = value
        vise.storage.set("mod_settings." .. row.key, value)
        if mod.on_change ~= nil then
            mod.on_change(row.key, value)
        end
    end)

    vise.events.emit("mod-settings:declare", ModSettings.encode(mod, values))
    vise.on_unload(function(reason: string)
        if reason ~= "shutdown" then
            vise.events.emit("mod-settings:remove", mod.id)
        end
    end)

    return {
        get = function(key: string): any
            return values[key]
        end,
    }
end

return ModSettings
