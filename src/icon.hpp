// A gear for the "VISE Plugins" row of the pause menu. VISE gives that row a copy of the
// Settings icon, so the menu would show the same one twice. This is the only thing here that
// is tied to the game (1.0.2.1): on any other build, or when another mod has changed these
// functions, the row keeps VISE's icon and everything else works.
// The functions were found by Extras Menu, by Vausito (MIT, see THIRD-PARTY.txt).
#pragma once

#include <vise.hpp>
#include <vise/game_ui.hpp>

#include <windows.h>

#include <atomic>
#include <cstring>

#include "gear.hpp"

namespace icon {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;

constexpr char kRow[] = "VISE Plugins";

struct Site {
    u32 rva;
    u8 bytes[16]; // it must start with these
};
constexpr Site MESSAGE{0x0591190, {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x38, 0x48, 0x8B, 0x02, 0x48, 0x8D, 0x5C, 0x24, 0x34}},
    AS_PANEL{0x0593240, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x8D, 0x7C, 0x24, 0x24, 0x48, 0x89, 0xCE, 0x48, 0x89}},
    TEXT{0x375D280, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x45, 0x31, 0xC9, 0x31, 0xF6, 0xE8, 0x3F, 0xAE, 0xFF}};

constexpr u32 VT_ROW = 0x6310470, VT_TEXT = 0x61A2C90, VT_TEXT2 = 0x61A38E0, VT_ICON = 0x619DBA0, VT_GAINED = 0x6317300;
constexpr u32 W_PARENT = 0x70, W_CHILDREN = 0x16C, W_CHILD = 0x170, W_SET = 0x188, W_PICTURE = 0x190, W_LABEL = 0x198;
constexpr u64 PAUSE_SET = 0xF12C8D5E71C5119B; // the pictures of the game's pause menu
constexpr u32 SETTINGS = 0xEEEF2841, SETTINGS_FOCUS = 0xB832F9A3;

inline u64 g_game = 0;
inline void (*o_message)(void*, void*) = nullptr;
inline std::atomic<u32> g_label{0}; // the number of VISE's words for the row, once seen

struct Picture {
    const char* name; // also the name of the one texture it holds
    u8 r, g, b;
    u32 was;
    std::atomic<u64> set{0};
};
inline Picture g_picture[] = {{"mod_settings_gear", 236, 236, 240, SETTINGS}, {"mod_settings_gear_focus", 32, 32, 44, SETTINGS_FOCUS}};

inline bool peek(u64 from, void* to, size_t n)
{
    SIZE_T read = 0;
    return from && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(from), to, n, &read) && read == n;
}
template <class T> T get(u64 from)
{
    T value{};
    peek(from, &value, sizeof value);
    return value;
}
template <class F> F fn(const Site& site) { return reinterpret_cast<F>(g_game + site.rva); }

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

inline bool is_row(u32 label) // whether these are VISE's words for the row
{
    if (const u32 known = g_label.load())
        return label == known;
    if (label - 0x4C414000u > 0x4000u) // where VISE numbers its words
        return false;
    u64 table = 0xFFFFFFFF00000000;
    const char* const words = fn<const char* (*)(void*, u32, u8)>(TEXT)(&table, label, 1);
    char read[sizeof kRow]{};
    if (!peek(reinterpret_cast<u64>(words), read, sizeof read) || memcmp(read, kRow, sizeof kRow))
        return false;
    g_label = label;
    return true;
}

inline u64 children(u64 w, u32& count) // of a widget that can hold some
{
    const u64 p = reinterpret_cast<u64>(fn<void* (*)(void*)>(AS_PANEL)(reinterpret_cast<void*>(w)));
    count = p ? get<u32>(p + W_CHILDREN) : 0;
    if (count > 64)
        count = 0;
    return p ? get<u64>(p + W_CHILD) : 0;
}

inline bool says_it(u64 w, int depth, int& budget) // a text in this widget is the row's
{
    if (!w || depth > 8 || --budget < 0)
        return false;
    const u64 vt = get<u64>(w) - g_game;
    if (vt == VT_TEXT || vt == VT_TEXT2)
        return is_row(get<u32>(w + W_LABEL));
    if (vt == VT_ICON)
        return false;
    u32 count = 0;
    const u64 kids = children(w, count);
    for (u32 i = 0; i < count; ++i)
        if (says_it(get<u64>(kids + i * 8ull), depth + 1, budget))
            return true;
    return false;
}

inline void use_gear(u64 w, int depth, int& budget)
{
    if (!w || depth > 8 || --budget < 0)
        return;
    if (get<u64>(w) - g_game == VT_ICON) {
        if (get<u64>(w + W_SET) == PAUSE_SET)
            for (const Picture& p : g_picture)
                if (get<u32>(w + W_PICTURE) == p.was) {
                    *reinterpret_cast<u64*>(w + W_SET) = p.set;
                    *reinterpret_cast<u32*>(w + W_PICTURE) = joaat(p.name);
                    return;
                }
        return;
    }
    u32 count = 0;
    const u64 kids = children(w, count);
    for (u32 i = 0; i < count; ++i)
        use_gear(get<u64>(kids + i * 8ull), depth + 1, budget);
}

// The game tells a row that it has the focus: look for VISE's row beside it.
inline void message(void* widget, void* what)
{
    __try {
        if (g_picture[0].set && g_picture[1].set && *static_cast<u64*>(what) - g_game == VT_GAINED &&
            *static_cast<u64*>(widget) - g_game == VT_ROW) {
            u32 count = 0;
            const u64 kids = children(get<u64>(reinterpret_cast<u64>(widget) + W_PARENT), count);
            for (u32 i = 0; i < count; ++i) {
                const u64 row = get<u64>(kids + i * 8ull);
                int budget = 200;
                if (row && get<u64>(row) - g_game == VT_ROW && says_it(row, 0, budget)) {
                    budget = 200;
                    use_gear(row, 0, budget);
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    o_message(widget, what);
}

// False: the row keeps VISE's icon.
inline bool start(const vise::Host& host)
{
    vise_target_image_info_v1 image{};
    image.size = sizeof image;
    if (!host.has_hooks() || host.target_image(&image) != VISE_OK || !image.base_address)
        return false;
    g_game = image.base_address;
    for (const Site* site : {&MESSAGE, &AS_PANEL, &TEXT}) {
        u8 bytes[16];
        if (!peek(g_game + site->rva, bytes, 16) || memcmp(bytes, site->bytes, 16))
            return false;
    }
    static vise_handle_t handle;
    vise_hook_desc_v1 d{};
    d.size = sizeof d;
    d.target_rva = MESSAGE.rva;
    d.detour = reinterpret_cast<void*>(message);
    d.original = reinterpret_cast<void**>(&o_message);
    d.expected = MESSAGE.bytes;
    d.expected_len = 16;
    return host.register_hook(&d, &handle) == VISE_OK;
}

// On the script thread: gives the game our two pictures, once it takes any.
inline void fetch()
{
    if (g_picture[0].set && g_picture[1].set)
        return;
    using Get = int(VISE_CALL*)(void*, uint32_t);
    const HMODULE core = GetModuleHandleW(L"vise_core.dll");
    const Get api = core ? reinterpret_cast<Get>(GetProcAddress(core, "vise_core_get_gameui_api")) : nullptr;
    vise_gameui_api_v1 ui{};
    if (!api || !api(&ui, sizeof ui) || !ui.available ||
        ui.size < offsetof(vise_gameui_api_v1, picture_rgba) + sizeof ui.picture_rgba || !ui.picture_rgba)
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

} // namespace icon
