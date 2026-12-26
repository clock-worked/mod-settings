// Mod Settings 1.0.0. MIT License, Copyright (c) 2026 Chadwick2332.
// Mod Settings for C++ plugins of VISE: your settings, in the game's own Settings screen.
// Copy this file and mod_settings_json.hpp into your project. Guide: README.md.
//
//   static mod_settings::Mod settings("my_mod", "My Mod");
//   ...in vise_plugin_init:
//   settings.toggle("on", "Enabled", true)
//           .list("show", "Show as", {"Fraction", "Percentage"}, 1)
//           .number("range", "Range", 5, 1, 10)
//           .on_change([](std::string_view key, int value) { ... })
//           .start(host);
//   ...anywhere, from any thread:
//   if (settings.get("on")) ...
//
// A value is one whole number: 0 or 1 for a toggle, the option's place (from 1) for a list.
// Without the Mod Settings plugin every value stays at its default.
#pragma once

#include <vise.hpp>

#include "mod_settings_json.hpp"

#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace mod_settings {

class Mod { // make it static: VISE keeps its address
public:
    Mod(std::string id, std::string name) : id_(std::move(id)), name_(std::move(name)) {}
    Mod(const Mod&) = delete;
    Mod& operator=(const Mod&) = delete;

    Mod& toggle(std::string key, std::string label, bool normal, std::string help = "")
    {
        return add(std::move(key), Json::object().put("kind", "switch").put("default", normal), std::move(label),
                   std::move(help), normal);
    }
    Mod& number(std::string key, std::string label, int normal, int low, int high, std::string help = "")
    {
        return add(std::move(key), Json::object().put("kind", "number").put("default", normal).put("low", low).put("high", high),
                   std::move(label), std::move(help), normal);
    }
    Mod& list(std::string key, std::string label, std::vector<std::string> options, int normal, std::string help = "")
    {
        Json all = Json::array();
        for (std::string& option : options)
            all.items.emplace_back(std::move(option));
        return add(std::move(key), Json::object().put("kind", "list").put("default", normal).put("options", std::move(all)),
                   std::move(label), std::move(help), normal);
    }
    // Called on VISE's script thread, once the game is no longer paused.
    Mod& on_change(std::function<void(std::string_view key, int value)> fn)
    {
        on_change_ = std::move(fn);
        return *this;
    }

    vise_status_t start(const vise::Host& host)
    {
        host_ = host;
        auto status = host_.subscribe_event("mod-settings:values", on_values, this, &handles_[0]);
        if (status == VISE_OK)
            status = host_.subscribe_event("mod-settings:changed", on_changed, this, &handles_[1]);
        if (status == VISE_OK)
            status = host_.subscribe_event("mod-settings:refused", on_refused, this, &handles_[2]);
        return status == VISE_OK ? host_.emit_event("mod-settings:declare", declaration()) : status;
    }

    int get(std::string_view key) const // 0 for a key you did not add
    {
        std::lock_guard lock(mutex_);
        for (const Row& row : rows_)
            if (row.key == key)
                return row.value;
        return 0;
    }

    // For a change your mod makes itself. It does not call on_change.
    void set(std::string_view key, int value)
    {
        Json j;
        {
            std::lock_guard lock(mutex_);
            for (Row& row : rows_)
                if (row.key == key) {
                    row.value = value;
                    j = Json::object().put("mod", id_).put("key", row.key).put("value", row.toggle ? Json(value != 0) : Json(value));
                }
        }
        if (j.is(Json::Type::Object))
            host_.emit_event("mod-settings:set", j.dump());
    }

    std::string declaration() const
    {
        Json rows = Json::array();
        for (const Row& row : rows_)
            rows.items.push_back(row.json);
        return Json::object().put("version", 1).put("id", id_).put("name", name_).put("rows", std::move(rows)).dump();
    }

private:
    struct Row {
        std::string key;
        Json json;
        int value;
        bool toggle;
    };

    Mod& add(std::string key, Json json, std::string label, std::string help, int value)
    {
        const bool toggle = json["kind"].text == "switch";
        json.put("key", key).put("label", std::move(label)).put("help", std::move(help));
        rows_.push_back({std::move(key), std::move(json), value, toggle});
        return *this;
    }

    void heard(std::string_view key, const Json& j)
    {
        const int value = j.is(Json::Type::Bool) ? j.flag : j.integer();
        bool changed = false;
        {
            std::lock_guard lock(mutex_);
            for (Row& row : rows_)
                if (row.key == key && row.value != value) {
                    row.value = value;
                    changed = true;
                }
        }
        if (changed && on_change_)
            on_change_(key, value);
    }

    static bool ours(void* self, vise_str_view_t text, Json& j)
    {
        return Json::parse({text.data, text.len}, j) && j["mod"].text == static_cast<Mod*>(self)->id_;
    }
    static void VISE_CALL on_values(void* self, vise_str_view_t, vise_str_view_t text) noexcept try
    {
        if (Json j; ours(self, text, j))
            for (const auto& [key, value] : j["values"].fields)
                static_cast<Mod*>(self)->heard(key, value);
    } catch (...) {
    }
    static void VISE_CALL on_changed(void* self, vise_str_view_t, vise_str_view_t text) noexcept try
    {
        if (Json j; ours(self, text, j))
            static_cast<Mod*>(self)->heard(j["key"].text, j["value"]);
    } catch (...) {
    }
    static void VISE_CALL on_refused(void* self, vise_str_view_t, vise_str_view_t text) noexcept try
    {
        if (Json j; ours(self, text, j))
            static_cast<Mod*>(self)->host_.log(VISE_LOG_WARN, (j["mod"].text + " is not in Mod Settings: " + j["why"].text).c_str());
    } catch (...) {
    }

    std::string id_, name_;
    std::vector<Row> rows_;
    std::function<void(std::string_view, int)> on_change_;
    vise::Host host_{nullptr};
    vise_handle_t handles_[3]{};
    mutable std::mutex mutex_;
};

} // namespace mod_settings
