--!strict
-- Mod Settings 1.0.0. MIT License, Copyright (c) 2026 Chadwick2332. Copy it into your mod.
--
-- Settings a mod declares get a page of their own, under "VISE Plugins"
-- in the pause menu. Guide: README.md. Put a copy of this file in your own mod: it
-- also works, with the values it knows, for players who do not have Mod Settings.
--
--   local ModSettings = require("@/mod_settings")   -- in a package; a loose script: "mod_settings"
--   local settings = ModSettings.register({
--       id = "my_mod", name = "My Mod",
--       rows = {
--           { kind = "switch", key = "on", label = "Enabled", default = true },
--           { kind = "list", key = "show", label = "Show as", options = { "Fraction", "Percentage" }, default = 1 },
--           { kind = "number", key = "range", label = "Range", low = 1, high = 10, default = 5 },
--       },
--       on_change = function(key, value) end,
--   })
--   settings.ready(function() end)  -- runs once, when `get` gives what the player chose
--   settings.get("on")          --> true
--   settings.set("on", false)   -- when the mod changes it itself, say by a hotkey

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
    lower_warning: string?,
    restart: boolean?,
}

export type Mod = {
    id: string,
    name: string,
    rows: { Row },
    on_change: ((string, any) -> ())?,
}

export type Settings = {
    ready: (() -> ()) -> (),
    get: (string) -> any,
    set: (string, any) -> (),
}

local VERSION = 1 -- of the format, docs/FORMAT.md
local MAX_ROWS, MAX_OPTIONS = 128, 96
local READY_MS = 3000 -- the plugin answers within a few frames, if it is there

local function plain(id: any): boolean
    return type(id) == "string" and #id <= 48 and string.match(id, "^[%w_%-]+$") ~= nil
end

local function whole(value: any): boolean
    return type(value) == "number" and value == math.floor(value) and math.abs(value) <= 1e9
end

local function words(value: any): boolean
    return type(value) == "string" and #value >= 1 and #value <= 255 and string.find(value, "%c") == nil
end

local function between(value: any, low: number, high: number): any
    if type(value) ~= "number" or value ~= value then
        return nil
    end
    return math.floor(math.clamp(value, low, high))
end

-- Everything that depends on the kind of a row: what is wrong with its own fields, and
-- a value as the row keeps it (nil when it is not one). The plugin has the same rules
-- in src/settings.hpp; tests/cases.json holds both to them.
local KINDS: { [string]: { problem: (any) -> string?, fit: (any, any) -> any } } = {
    switch = {
        problem = function(row)
            return if type(row.default) == "boolean" then nil else "default must be true or false"
        end,
        fit = function(_, value)
            return if type(value) == "boolean" then value else nil
        end,
    },
    number = {
        problem = function(row)
            if not (whole(row.low) and whole(row.high) and row.low < row.high) then
                return "low and high must be whole numbers, low below high"
            end
            if not (whole(row.default) and row.default >= row.low and row.default <= row.high) then
                return "default must be a whole number from low to high"
            end
            if row.lower_warning ~= nil and not words(row.lower_warning) then
                return "lower_warning must be text of at most 255 letters"
            end
            return nil
        end,
        fit = function(row, value)
            return between(value, row.low, row.high)
        end,
    },
    list = {
        problem = function(row)
            if type(row.options) ~= "table" or #row.options < 2 or #row.options > MAX_OPTIONS then
                return "options must be a list of 2 to " .. MAX_OPTIONS
            end
            for _, option in ipairs(row.options) do
                if not words(option) then
                    return "every option must be text"
                end
            end
            if not (whole(row.default) and row.default >= 1 and row.default <= #row.options) then
                return "default must be an option's place, from 1"
            end
            return nil
        end,
        fit = function(row, value)
            return between(value, 1, #row.options)
        end,
    },
}

-- What is wrong with a declaration, for its author; nil when nothing is.
function ModSettings.problem(mod: any): string?
    if type(mod) ~= "table" then
        return "not a declaration"
    end
    if not plain(mod.id) then
        return "id must be 1 to 48 letters, digits, _ or -"
    end
    if not words(mod.name) then
        return "name is missing or too long"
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
            return at .. ": label is missing or too long"
        end
        if row.help ~= nil and row.help ~= "" and not words(row.help) then
            return at .. ": help must be text of at most 255 letters"
        end
        if row.restart ~= nil and type(row.restart) ~= "boolean" then
            return at .. ": restart must be true or false"
        end
        local kind = KINDS[row.kind]
        if kind == nil then
            return at .. ': kind must be "switch", "number" or "list"'
        end
        local wrong = kind.problem(row)
        if wrong ~= nil then
            return at .. ": " .. wrong
        end
    end
    return nil
end

function ModSettings.register(mod: Mod): Settings
    local problem = ModSettings.problem(mod)
    if problem ~= nil then
        error("mod_settings: " .. problem, 2)
    end

    -- The plugin owns the values and saves them. We keep the last ones we heard, so
    -- `get` is right at once, and the mod still works when the plugin is not there.
    local values: { [string]: any } = {}
    local rows: { [string]: Row } = {}
    local declared: { any } = {}
    local function kept_as(key: string): string
        return "mod_settings." .. mod.id .. "." .. key
    end
    for _, row in ipairs(mod.rows) do
        rows[row.key] = row
        local last = KINDS[row.kind].fit(row, vise.storage.get(kept_as(row.key)))
        values[row.key] = if last ~= nil then last else row.default
        table.insert(declared, {
            kind = row.kind, key = row.key, label = row.label, help = row.help, default = row.default,
            options = row.options, low = row.low, high = row.high, value = values[row.key],
            lower_warning = row.lower_warning, restart = row.restart,
        })
    end

    local function keep(key: string, value: any): boolean
        if values[key] == value then
            return false
        end
        values[key] = value
        vise.storage.set(kept_as(key), value)
        return true
    end

    local function heard(key: any, value: any)
        local row = rows[key]
        local fitted = if row ~= nil then KINDS[row.kind].fit(row, value) else nil
        if fitted ~= nil and keep(key, fitted) and mod.on_change ~= nil then
            mod.on_change(key, fitted)
        end
    end

    -- The plugin's answer comes after the script has loaded. Without the plugin there is
    -- none, and the values we kept are all there is.
    local is_ready = false
    local waiting: { () -> () } = {}
    local function now_ready()
        if is_ready then
            return
        end
        is_ready = true
        for _, fn in ipairs(waiting) do
            fn()
        end
        table.clear(waiting)
    end

    local function known(key: string): Row
        local row = rows[key]
        if row == nil then
            error("mod_settings: " .. mod.id .. " has no setting " .. tostring(key), 3)
        end
        return row
    end

    local function on(event: string, what: (any) -> ())
        vise.events.on("mod-settings:" .. event, function(payload: any)
            if type(payload) == "table" and payload.mod == mod.id then
                what(payload)
            end
        end)
    end
    on("changed", function(change)
        heard(change.key, change.value)
    end)
    on("values", function(all)
        if type(all.values) == "table" then
            for _, row in ipairs(mod.rows) do
                heard(row.key, all.values[row.key])
            end
        end
        now_ready()
    end)
    on("refused", function(answer)
        vise.log("mod_settings: " .. mod.id .. " is not in the menu: " .. tostring(answer.why))
        now_ready()
    end)
    vise.timer.after(READY_MS, now_ready)

    vise.events.emit("mod-settings:declare", { version = VERSION, id = mod.id, name = mod.name, rows = declared })
    vise.on_unload(function(reason: string)
        if reason ~= "shutdown" then
            vise.events.emit("mod-settings:remove", { mod = mod.id })
        end
    end)

    return {
        ready = function(fn: () -> ())
            if is_ready then
                fn()
            else
                table.insert(waiting, fn)
            end
        end,
        get = function(key: string): any
            known(key)
            return values[key]
        end,
        set = function(key: string, value: any)
            local row = known(key)
            local fitted = KINDS[row.kind].fit(row, value)
            if fitted == nil then
                error("mod_settings: " .. mod.id .. "." .. key .. " cannot be " .. tostring(value), 2)
            end
            if keep(key, fitted) then
                vise.events.emit("mod-settings:set", { mod = mod.id, key = key, value = fitted })
            end
        end,
    }
end

return ModSettings
