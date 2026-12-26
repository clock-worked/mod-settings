// Mod Settings: a row in the pause menu that opens the game's own Settings screen with
// one tab for each mod, so the game stays paused. This file joins the parts:
//   settings.hpp, store.hpp   what mods declared, the values, saving (no game in them)
//   screen.hpp, pause_row.hpp the game's menu
// and speaks the format of docs/FORMAT.md with other mods.
#include "screen.hpp"

namespace {

vise_handle_t g_row{}, g_tick{}, g_declare{}, g_set{}, g_remove{};

using mod_settings::Json;

// Later, not at once: a mod that is still loading does not hear us yet.
void tell(const char* event, const Json& what)
{
    g_host.emit_event(event, what.dump(), VISE_EVENT_EMIT_DEFERRED);
}

void told(int i)
{
    const auto& slot = g_store->at(i);
    const std::string& id = g_store->mod(slot.mod).id;
    const Json value = g_store->value(i);
    tell("mod-settings:changed", Json::object().put("mod", id).put("key", slot.s.key).put("value", value));
    say("%s: %s = %s", id.c_str(), slot.s.key.c_str(), value.dump().c_str());
}

void VISE_CALL on_declare(void*, vise_str_view_t, vise_str_view_t json) try
{
    std::lock_guard l(g_lock);
    const auto [id, why] = g_store->declare({json.data, json.len});
    if (!why.empty()) {
        say("%s refused: %s", id.empty() ? "a declaration" : id.c_str(), why.c_str());
        tell("mod-settings:refused", Json::object().put("mod", id).put("why", why));
        return;
    }
    want_words();
    const Json values = g_store->values(id);
    tell("mod-settings:values", Json::object().put("mod", id).put("values", values));
    say("%s declared %zu setting(s)", id.c_str(), values.fields.size());
} catch (...) {
    say("a declaration failed");
}

void VISE_CALL on_set(void*, vise_str_view_t, vise_str_view_t json) try
{
    Json j;
    if (!Json::parse({json.data, json.len}, j))
        return;
    std::lock_guard l(g_lock);
    g_store->set(j["mod"].text, j["key"].text, j["value"]);
} catch (...) {
}

void VISE_CALL on_remove(void*, vise_str_view_t, vise_str_view_t json) try
{
    Json j;
    if (!Json::parse({json.data, json.len}, j))
        return;
    std::lock_guard l(g_lock);
    g_store->remove(j["mod"].text);
} catch (...) {
}

// Runs on the script thread, only while playing: the pause menu is closed.
void VISE_CALL on_tick(void*, double) try
{
    std::lock_guard l(g_lock);
    g_focus = 0;
    static bool first = true;
    if (std::exchange(first, false)) {
        g_store->declare_files();
        want_words();
        say("%d mod(s) here with a settings file", g_store->count());
    }
    typedef int(VISE_CALL * Get)(void*, uint32_t);
    const HMODULE core = GetModuleHandleW(L"vise_core.dll");
    const Get api = core ? reinterpret_cast<Get>(GetProcAddress(core, "vise_core_get_gameui_api")) : nullptr;
    vise_gameui_api_v1 ui{};
    if (!api || !api(&ui, sizeof ui) || !ui.available)
        return;
    fetch_icon(ui);
    if (ui.text_key)
        fetch_words(ui);
} catch (...) {
}

settings::fs::path game_folder()
{
    wchar_t path[1024]{};
    const DWORD n = GetModuleFileNameW(GetModuleHandleW(L"vise_core.dll"), path, 1024);
    return n && n < 1024 ? settings::fs::path(path).parent_path() : settings::fs::path();
}

} // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) try
{
    const vise::Host api(host);
    if (!host || host->abi_major != 1 || host->abi_minor < 9)
        return VISE_ERR_ABI_MISMATCH;
    if (g_store)
        return VISE_ERR_ALREADY_REGISTERED;
    if (!api.has_pause_menu() || !api.has_hooks())
        return VISE_ERR_NOT_SUPPORTED;
    if (const auto status = vise::fill_info(info, "mod-settings", "1.0.0", "Chadwick2332"); status != VISE_OK)
        return status;
    info->abi_minor = 9;
    g_host = api;
    const auto folder = game_folder();
    if (folder.empty())
        return VISE_ERR_NOT_SUPPORTED;
    static settings::Store store(folder, [](const std::string& line) { say("%s", line.c_str()); });
    g_store = &store;
    g_told = told;

    // Without the screen we still keep the mods' values, so nothing they do is lost.
    const bool screen = hook_screen();
    auto status = api.subscribe_event("mod-settings:declare", on_declare, nullptr, &g_declare);
    if (status == VISE_OK)
        status = api.subscribe_event("mod-settings:set", on_set, nullptr, &g_set);
    if (status == VISE_OK)
        status = api.subscribe_event("mod-settings:remove", on_remove, nullptr, &g_remove);
    if (status == VISE_OK)
        status = api.register_tick(on_tick, nullptr, &g_tick);
    if (status == VISE_OK && screen)
        status = add_pause_row(&g_row);
    if (status != VISE_OK)
        say("could not start, status %d", static_cast<int>(status));
    else if (screen)
        say("row added");
    else if (GetModuleHandleW(L"extras_menu.asi"))
        say("no row: Extras Menu has the Settings screen. Take extras_menu.asi out of plugins to use Mod Settings; its mods' settings are here too");
    else
        say("no row added");
    return status;
} catch (...) {
    return VISE_ERR_INTERNAL;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) {}
