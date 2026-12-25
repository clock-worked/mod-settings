// Our row in the pause menu: knowing when it has the focus, and its gear icon.
#pragma once

#include <atomic>

#include "game.hpp"
#include "gear.hpp"

namespace {

constexpr char kRow[] = "Mod Settings";
constexpr u64 kPressMs = 5000; // a press on our row opens the screen within this time

void (*o_message)(void*, void*);

// ---- which pause row has the focus. VISE can lose a press (mouse, or after a visit
// to Settings); the game itself tells each row when it gets the focus.
constexpr u32 VT_ROW = 0x6310470, VT_TEXT = 0x61A2C90, VT_TEXT2 = 0x61A38E0, VT_GAINED = 0x6317300,
              VT_LOST = 0x6317340;
constexpr u32 W_CHILDREN = 0x16C, W_CHILD = 0x170, W_LABEL = 0x198;
std::atomic<u64> g_focus{0}, g_lost{0}, g_press{0};
std::atomic<u32> g_label{0}; // the text number of our row, once seen

bool vise_text(u32 h) { return h - 0x4C415251u < 256 || h - 0x4C41424Du < 1024; }

bool our_label(u32 h)
{
    if (const u32 known = g_label.load())
        return h == known;
    if (!vise_text(h))
        return false;
    u64 table = 0xFFFFFFFF00000000;
    const char* words = fn<const char* (*)(void*, u32, u8)>(TEXT)(&table, h, 1);
    char read[sizeof kRow]{};
    if (!peek(reinterpret_cast<u64>(words), read, sizeof read) || memcmp(read, kRow, sizeof kRow))
        return false;
    g_label = h;
    return true;
}

u32 row_label(u64 w, int depth, int& budget) // the text number a row shows
{
    if (!w || depth > 8 || --budget < 0)
        return 0;
    const u64 vt = get<u64>(w) - g_game;
    if (vt == VT_TEXT || vt == VT_TEXT2)
        return get<u32>(w + W_LABEL);
    const u64 p = reinterpret_cast<u64>(fn<void* (*)(void*)>(AS_PANEL)(reinterpret_cast<void*>(w)));
    if (!p)
        return 0;
    const u32 n = get<u32>(p + W_CHILDREN);
    const u64 kids = get<u64>(p + W_CHILD);
    if (n > 64)
        return 0;
    u32 best = 0;
    for (u32 i = 0; i < n && !vise_text(best); ++i)
        if (const u32 label = row_label(get<u64>(kids + i * 8ull), depth + 1, budget))
            if (!best || vise_text(label))
                best = label;
    return best;
}

void focus_moved(u64 w, bool gained)
{
    if (!gained) {
        if (g_focus == w)
            g_lost = GetTickCount64();
        return;
    }
    int budget = 200;
    g_focus = our_label(row_label(w, 0, budget)) ? w : 0;
    g_lost = 0;
}

// ---- our row's icon. The row is a copy of Settings; we point its two pictures at a
// gear of our own. VISE offers only the game's icons for a row.
constexpr u32 VT_ICON = 0x619DBA0, W_PARENT = 0x70, W_SET = 0x188, W_PICTURE = 0x190;
constexpr u64 PAUSE_SET = 0xF12C8D5E71C5119B;
constexpr u32 SETTINGS_ICON = 0xEEEF2841, SETTINGS_ICON_FOCUS = 0xB832F9A3;
struct Picture {
    const char* name; // also the name of the one texture it holds
    u8 r, g, b;
    u32 was;
    std::atomic<u64> set{0};
};
Picture g_picture[] = {{"mod_settings_gear", 236, 236, 240, SETTINGS_ICON},
                       {"mod_settings_gear_focus", 32, 32, 44, SETTINGS_ICON_FOCUS}};

constexpr u32 joaat(const char* s)
{
    u32 h = 0;
    for (; *s; ++s) {
        h += static_cast<u8>(*s);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}

u64 children(u64 w, u32& count) // of a widget that can hold some
{
    const u64 p = reinterpret_cast<u64>(fn<void* (*)(void*)>(AS_PANEL)(reinterpret_cast<void*>(w)));
    count = p ? get<u32>(p + W_CHILDREN) : 0;
    if (count > 64)
        count = 0;
    return p ? get<u64>(p + W_CHILD) : 0;
}

void use_gear(u64 w, int depth, int& budget)
{
    if (!w || depth > 8 || --budget < 0)
        return;
    if (get<u64>(w) - g_game == VT_ICON) {
        if (get<u64>(w + W_SET) != PAUSE_SET)
            return;
        for (const Picture& p : g_picture)
            if (get<u32>(w + W_PICTURE) == p.was && p.set) {
                *reinterpret_cast<u64*>(w + W_SET) = p.set;
                *reinterpret_cast<u32*>(w + W_PICTURE) = joaat(p.name);
            }
        return;
    }
    u32 count = 0;
    const u64 kids = children(w, count);
    for (u32 i = 0; i < count; ++i)
        use_gear(get<u64>(kids + i * 8ull), depth + 1, budget);
}

// Any row of a list getting the focus: find our row beside it.
void dress_our_row(u64 focused)
{
    if (!g_picture[0].set || !g_picture[1].set)
        return;
    u32 count = 0;
    const u64 kids = children(get<u64>(focused + W_PARENT), count);
    for (u32 i = 0; i < count; ++i) {
        const u64 row = get<u64>(kids + i * 8ull);
        int budget = 200;
        if (row && get<u64>(row) - g_game == VT_ROW && our_label(row_label(row, 0, budget))) {
            budget = 200;
            use_gear(row, 0, budget);
        }
    }
}

void message(void* widget, void* msg)
{
    __try {
        const u64 m = *static_cast<u64*>(msg) - g_game;
        if ((m == VT_GAINED || m == VT_LOST) && *static_cast<u64*>(widget) - g_game == VT_ROW) {
            focus_moved(reinterpret_cast<u64>(widget), m == VT_GAINED);
            if (m == VT_GAINED)
                dress_our_row(reinterpret_cast<u64>(widget));
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_focus = 0;
    }
    o_message(widget, msg);
}

// Whether the Settings screen that opens now was asked for by our row.
bool opened_by_us()
{
    const u64 now = GetTickCount64(), press = g_press.exchange(0), focus = g_focus, lost = g_lost;
    const bool by_vise = press && now - press < kPressMs;
    const bool by_focus = focus && (!lost || now - lost < kPressMs);
    if (by_vise || by_focus)
        say("Settings opens as ours (VISE saw the press: %d, focus on our row: %d)", by_vise, by_focus);
    return by_vise || by_focus;
}

void fetch_icon(const vise_gameui_api_v1& ui)
{
    if (ui.size < offsetof(vise_gameui_api_v1, picture_rgba) + sizeof ui.picture_rgba || !ui.picture_rgba)
        return;
    for (Picture& p : g_picture) {
        if (p.set)
            continue;
        const auto pixels = gear::draw(p.r, p.g, p.b);
        u64 set = 0;
        if (ui.picture_rgba(ui.ctx, p.name, gear::kSize, gear::kSize, pixels.data(), pixels.size(), &set) == VISE_OK)
            p.set = set;
    }
}

// The player picked our row. 0: the game opens its Settings screen, which we then fill.
int32_t VISE_CALL on_select(void*, vise_handle_t)
{
    g_press = GetTickCount64();
    return 0;
}

vise_status_t add_pause_row(vise_handle_t* handle)
{
    // VISE 0.9.8 and newer move mod rows into a submenu unless they ask to stay
    // (VISE_PAUSE_ENTRY_FLAG_TOP_LEVEL, 1). 0.9.7 refuses any flag.
    vise_pause_entry_desc_v1 row{};
    row.size = sizeof row;
    row.label = {kRow, sizeof kRow - 1};
    row.on_select = on_select;
    row.flags = 1;
    const auto status = g_host.register_pause_entry(&row, handle);
    if (status == VISE_OK)
        return status;
    row.flags = 0;
    return g_host.register_pause_entry(&row, handle);
}

} // namespace
