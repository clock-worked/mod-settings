// Mod Settings: every mod that says what it can be set to gets a line in the pause menu's
// VISE Plugins list, and we draw the page behind it. This file joins the parts:
//   settings.hpp, store.hpp  what mods declared, the values, saving
//   page.hpp, input.hpp      the page and the buttons
//   icon.hpp                 the gear beside VISE Plugins, all we change in the game
// and speaks the format of docs/FORMAT.md with other mods.
#include <vise.hpp>
#include <vise_natives.hpp>

#include "icon.hpp"
#include "input.hpp"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <thread>

namespace {

using mod_settings::Json;

vise::Host g_host{nullptr};
std::recursive_mutex g_lock; // the page and the scripts run on different threads
settings::Store* g_store = nullptr;
page::Page* g_page = nullptr;

struct Line { // of a mod, in the list
    std::string id, name;
    vise_handle_t handle{};
};
Line g_line[settings::kMaxMods];
vise_handle_t g_opened{}; // the line whose page is open
bool g_menu = false;      // VISE can show the list and draw the page
bool g_icon = false;      // the list's row can have our gear

void say(const char* format, ...)
{
    char line[400] = "mod-settings: ";
    va_list args;
    va_start(args, format);
    vsnprintf(line + 14, sizeof line - 14, format, args);
    va_end(args);
    g_host.log(VISE_LOG_INFO, line);
}

// ---- the list and the page

int32_t VISE_CALL on_select(void* user, vise_handle_t handle) // the player picked a line
{
    std::lock_guard l(g_lock);
    const int m = static_cast<int>(static_cast<Line*>(user) - g_line);
    if (g_page->open() || g_store->mod(m).id.empty())
        return 1;
    if (const auto status = g_host.set_pause_page_active(handle, true); status != VISE_OK) {
        say("the page of %s could not open, status %d", g_line[m].id.c_str(), static_cast<int>(status));
        return 1;
    }
    g_opened = handle;
    g_page->show(m);
    say("the page of %s is open", g_line[m].id.c_str());
    return 1;
}

// While a page is open the pause menu behind it must not react.
int32_t VISE_CALL on_command(void*, vise_handle_t, const vise_pause_command_v1*) { return 1; }

void VISE_CALL on_draw(void*, const vise_draw_api_v1* d) try
{
    std::lock_guard l(g_lock);
    if (!g_page->open() || !d || d->viewport_width <= 0 || d->viewport_height <= 0)
        return;
    if (d->size >= offsetof(vise_draw_api_v1, draw_rect_gradient) + sizeof d->draw_rect_gradient &&
        g_page->frame(input::read(*d), *d, GetTickCount64()))
        return;
    g_page->leave();
    if (g_host.return_to_pause_entry(g_opened) != VISE_OK) // back to the list
        g_host.set_pause_page_active(g_opened, false);
} catch (...) {
}

// Makes the list say what the store has.
void update_lines()
{
    for (int m = 0; g_menu && m < settings::kMaxMods; ++m) {
        const settings::Mod& mod = g_store->mod(m);
        Line& line = g_line[m];
        if (line.id == mod.id && line.name == mod.name)
            continue;
        if (!line.id.empty())
            g_host.unregister_pause_entry(line.handle);
        line = {};
        if (mod.id.empty())
            continue;
        vise_pause_entry_desc_v1 d{};
        d.size = sizeof d;
        d.on_select = on_select;
        d.on_command = on_command;
        d.user = &line;
        std::string words = mod.name;
        d.label = {words.data(), words.size()};
        auto status = g_host.register_pause_entry(&d, &line.handle);
        if (status == VISE_ERR_ALREADY_REGISTERED) { // the mod has a page of its own
            words = mod.name.substr(0, 200) + " (Mod Settings)";
            d.label = {words.data(), words.size()};
            status = g_host.register_pause_entry(&d, &line.handle);
        }
        if (status != VISE_OK) {
            say("%s got no line in VISE Plugins, status %d", mod.id.c_str(), static_cast<int>(status));
            line = {};
        }
        line.id = mod.id, line.name = mod.name; // do not try the same again
    }
}

// The player wants the game closed: ask its window to, as Alt+F4 does, and end it if that does nothing.
BOOL CALLBACK close_window(HWND window, LPARAM)
{
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    if (process == GetCurrentProcessId() && IsWindowVisible(window) && !GetWindow(window, GW_OWNER))
        PostMessageW(window, WM_CLOSE, 0, 0);
    return TRUE;
}
void quit()
{
    static std::atomic<bool> once{false};
    if (once.exchange(true))
        return;
    say("quitting, as the player asked");
    HMODULE self = nullptr; // the thread runs this module's code, so keep it loaded
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                       reinterpret_cast<LPCWSTR>(&close_window), &self);
    EnumWindows(close_window, 0);
    std::thread([] {
        Sleep(10000);
        ExitProcess(0);
    }).detach();
}

// ---- talking to mods

// Later, not at once: a mod that is still loading does not hear us yet.
void tell(const char* event, const Json& what) { g_host.emit_event(event, what.dump(), VISE_EVENT_EMIT_DEFERRED); }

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
    update_lines();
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
    update_lines();
} catch (...) {
}

// The game's language, asked once a second. Natives can only be called here, on the script thread.
void follow_language()
{
    static ULONGLONG next = 0;
    static std::uint32_t known = 0;
    if (GetTickCount64() < next)
        return;
    next = GetTickCount64() + 1000;
    vise::NativeCall call;
    if (g_host.invoke_native(vise::natives::LOCALIZATION::GET_CURRENT_LANGUAGE, call) != VISE_OK || !call.ctx.return_count ||
        call.return_u32() == known)
        return;
    known = call.return_u32();
    const words::Words* const w = words::of(known);
    g_page->speak(w ? *w : words::kEnglish);
    say("language 0x%08X: %s", known, w ? w->code : "not known, so English");
}

// Runs on the script thread, only while playing: a page still open was left with the menu.
void VISE_CALL on_tick(void*, double) try
{
    std::lock_guard l(g_lock);
    follow_language();
    if (g_icon)
        icon::fetch();
    if (!g_page->open())
        return;
    g_page->leave();
    g_host.set_pause_page_active(g_opened, false);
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
    if (!host || host->abi_major != 1 || host->abi_minor < 10)
        return VISE_ERR_ABI_MISMATCH;
    if (g_store)
        return VISE_ERR_ALREADY_REGISTERED;
    if (const auto status = vise::fill_info(info, "mod-settings", "1.1.0", "Chadwick2332"); status != VISE_OK)
        return status;
    info->abi_minor = 10;
    g_host = api;
    const auto folder = game_folder();
    if (folder.empty())
        return VISE_ERR_NOT_SUPPORTED;
    static settings::Store store(folder, [](const std::string& line) { say("%s", line.c_str()); });
    static page::Page page(store, told, quit);
    g_store = &store;
    g_page = &page;

    std::lock_guard l(g_lock);
    static vise_handle_t handle[5];
    auto status = api.subscribe_event("mod-settings:declare", on_declare, nullptr, &handle[0]);
    if (status == VISE_OK)
        status = api.subscribe_event("mod-settings:set", on_set, nullptr, &handle[1]);
    if (status == VISE_OK)
        status = api.subscribe_event("mod-settings:remove", on_remove, nullptr, &handle[2]);
    if (status == VISE_OK)
        status = api.register_tick(on_tick, nullptr, &handle[3]);
    if (status != VISE_OK) {
        say("could not start, status %d", static_cast<int>(status));
        return status;
    }
    store.declare_files();
    // Without the menu we still keep the mods' values, so nothing they do is lost.
    if (!api.has_pause_menu() || api.register_hud(on_draw, nullptr, &handle[4]) != VISE_OK) {
        say("no menu: VISE's overlay or pause menu is off");
        return VISE_OK;
    }
    g_menu = true;
    update_lines();
    // Extras Menu needs the same function of the game, and VISE gives it to one plugin only:
    // without it Extras turns itself off, while we only lose a picture. So it goes first.
    std::error_code error;
    if (GetModuleHandleW(L"extras_menu.asi") || settings::fs::exists(folder / "plugins" / "extras_menu.asi", error))
        say("VISE Plugins keeps VISE's icon: Extras Menu is here and needs that place in the game");
    else if (g_icon = icon::start(api); !g_icon)
        say("VISE Plugins keeps VISE's icon: this is another game build, or another mod has changed its menu");
    say("%d mod(s) here with a settings file", store.count());
    return VISE_OK;
} catch (...) {
    return VISE_ERR_INTERNAL;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) {}
