--!strict
-- Settings a mod declares appear in the game's Settings screen, under
-- "Mod Settings" in the pause menu (plugins/mod-settings.asi). Guide: README.md.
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
--   settings.get("on")          --> true
--   settings.set("on", false)   -- when the mod changes it itself, say by a hotkey
--
-- Values are kept in the mod's own saved data. A change the player makes arrives
-- when the game is unpaused. Call register while the script loads.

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

export type Settings = {
    get: (string) -> any,
    set: (string, any) -> (),
}

local MAX_ROWS, MAX_OPTIONS = 128, 32

local function clean(text: string): string
    return (string.gsub(text, "[\t\r\n]", " "))
end

local function plain(id: any): boolean
    return type(id) == "string" and #id <= 48 and string.match(id, "^[%w_%-]+$") ~= nil
end

local function whole(value: any): boolean
    return type(value) == "number" and value == math.floor(value)
end

local function words(value: any): boolean
    return type(value) == "string" and value ~= ""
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

-- What is wrong with a declaration, for its author; nil when nothing is.
function ModSettings.problem(mod: any): string?
    if type(mod) ~= "table" then
        return "register needs a table"
    end
    if not plain(mod.id) then
        return "id must be 1 to 48 letters, digits, _ or -"
    end
    if not words(mod.name) then
        return "name is missing"
    end
    if type(mod.rows) ~= "table" or #mod.rows == 0 or #mod.rows > MAX_ROWS then
        return "rows must be a list of 1 to " .. MAX_ROWS
    end
    if mod.on_change ~= nil and type(mod.on_change) ~= "function" then
        return "on_change must be a function"
    end
    local seen: { [string]: boolean } = {}
    for i, row in ipairs(mod.rows) do
        local at = "row " .. i
        if type(row) ~= "table" or not plain(row.key) then
            return at .. ": key must be 1 to 48 letters, digits, _ or -"
        end
        at = at .. " (" .. row.key .. ")"
        if seen[row.key] then
            return at .. ": the key is used twice"
        end
        seen[row.key] = true
        if not words(row.label) then
            return at .. ": label is missing"
        end
        if row.help ~= nil and type(row.help) ~= "string" then
            return at .. ": help must be text"
        end
        if row.kind == "switch" then
            if type(row.default) ~= "boolean" then
                return at .. ": default must be true or false"
            end
        elseif row.kind == "number" then
            if not (whole(row.low) and whole(row.high) and row.low < row.high) then
                return at .. ": low and high must be whole numbers, low below high"
            end
            if not (whole(row.default) and row.default >= row.low and row.default <= row.high) then
                return at .. ": default must be a whole number from low to high"
            end
        elseif row.kind == "list" then
            if type(row.options) ~= "table" or #row.options < 2 or #row.options > MAX_OPTIONS then
                return at .. ": options must be a list of 2 to " .. MAX_OPTIONS
            end
            for _, option in ipairs(row.options) do
                if not words(option) then
                    return at .. ": every option must be text"
                end
            end
            if not (whole(row.default) and row.default >= 1 and row.default <= #row.options) then
                return at .. ": default must be an option's place, from 1"
            end
        else
            return at .. ': kind must be "switch", "number" or "list"'
        end
    end
    return nil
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

function ModSettings.register(mod: Mod): Settings
    local problem = ModSettings.problem(mod)
    if problem ~= nil then
        error("mod_settings: " .. problem, 2)
    end

    local values: { [string]: any } = {}
    local rows: { [string]: Row } = {}
    local function saved_as(key: string): string
        return "mod_settings." .. mod.id .. "." .. key
    end
    for _, row in ipairs(mod.rows) do
        rows[row.key] = row
        local saved = fit(row, vise.storage.get(saved_as(row.key)))
        values[row.key] = if saved ~= nil then saved else row.default
    end

    local function declare()
        vise.events.emit("mod-settings:declare", ModSettings.encode(mod, values))
    end

    local function keep(key: string, value: any)
        values[key] = value
        vise.storage.set(saved_as(key), value)
    end

    local function known(key: string): Row
        local row = rows[key]
        if row == nil then
            error("mod_settings: " .. mod.id .. " has no setting " .. tostring(key), 3)
        end
        return row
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
        keep(row.key, value)
        if mod.on_change ~= nil then
            mod.on_change(row.key, value)
        end
    end)

    declare()
    vise.on_unload(function(reason: string)
        if reason ~= "shutdown" then
            vise.events.emit("mod-settings:remove", mod.id)
        end
    end)

    return {
        get = function(key: string): any
            known(key)
            return values[key]
        end,
        set = function(key: string, value: any)
            local fitted = fit(known(key), value)
            if fitted == nil then
                error("mod_settings: " .. mod.id .. "." .. key .. " cannot be " .. tostring(value), 2)
            end
            if fitted ~= values[key] then
                keep(key, fitted)
                declare()
            end
        end,
    }
end

return ModSettings
