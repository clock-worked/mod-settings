// Adds "Mod Settings" to the pause menu. It opens the game's own Settings screen
// with one tab for each mod that declared settings, so the game stays paused.
//   script -> plugin  mod-settings:declare  (see model.hpp)
//                     mod-settings:remove   "<id>"
//   plugin -> script  mod-settings:changed  {"mod","key","value"}
// Scripts do not tick while the game is paused: a change reaches its mod on unpause.
//
// How the Settings screen is filled comes from Extras Menu by Vausito (MIT, see
// THIRD-PARTY.txt). Game 1.0.2.1 only.
#include <vise.hpp>
#include <vise/game_ui.hpp>

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "gear.hpp"
#include "model.hpp"
#include "sites.hpp"

namespace {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;

constexpr char kRow[] = "Mod Settings";
constexpr char kEmpty[] = "No mod has settings yet";
constexpr u64 kPressMs = 5000; // a press on our row opens the screen within this time

vise::Host g_host{nullptr};
vise_handle_t g_row{}, g_tick{}, g_declare{}, g_remove{};
u64 g_game = 0;

void say(const char* format, ...)
{
    char line[300] = "mod-settings: ";
    va_list args;
    va_start(args, format);
    vsnprintf(line + 14, sizeof line - 14, format, args);
    va_end(args);
    g_host.log(VISE_LOG_INFO, line);
}

bool peek(u64 from, void* to, size_t n)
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
template <class F> F fn(int site) { return reinterpret_cast<F>(g_game + SITE[site].rva); }

void (*o_fill_tabs)(void*);
void (*o_fill_rows)(void*, const u32*);
void (*o_press)(void*);
void (*o_message)(void*, void*);
void (*o_changed)(void*);
void (*o_restore_all)(void*);
void (*o_restore_one)(void*);
void (*o_to_text)(void*, void*, u64, u32, void*, const void*, u64, u8, void*);

// ---- words. VISE gives each a number the game then uses like its own.
struct Text {
    std::string words;
    u32 id = 0;
};
std::recursive_mutex g_lock; // guards everything below
std::vector<Text> g_texts;

int text(const std::string& words) // the text's place; its number comes on the next tick
{
    for (size_t i = 0; i < g_texts.size(); ++i)
        if (g_texts[i].words == words)
            return static_cast<int>(i);
    g_texts.push_back({words});
    return static_cast<int>(g_texts.size() - 1);
}
u32 number_of(int at) { return at < 0 ? 0 : g_texts[at].id; }

// ---- what mods declared. A slot holds the value its row changes, so it never moves.
struct Slot {
    int mod = -1; // -1: free
    model::Setting s;
    int label = -1, help = -1, option[model::kMaxOptions]{};
};
struct Tab {
    std::string id, name;
    int text = -1;
};
Tab g_mod[model::kMaxMods];
Slot g_slot[model::kMaxSettings];
int g_value[model::kMaxSettings]; // what rows show and change (a switch: the first byte)
float g_real[model::kMaxSettings]; // the same, for a number row of the kind that wants it
int g_empty = -1, g_row_text = -1;

void set(int i, int v)
{
    g_value[i] = model::clamp(g_slot[i].s, v);
    g_real[i] = static_cast<float>(g_value[i]);
}

int mod_at(const std::string& id)
{
    for (int m = 0; m < model::kMaxMods; ++m)
        if (g_mod[m].id == id)
            return m;
    return -1;
}

void forget(int m)
{
    for (Slot& slot : g_slot)
        if (slot.mod == m)
            slot.mod = -1;
    g_mod[m] = {};
}

void declare(const model::Mod& mod)
{
    std::lock_guard l(g_lock);
    int m = mod_at(mod.id);
    if (m >= 0)
        forget(m);
    else
        m = mod_at("");
    if (m < 0) {
        say("no room for %s: %d mods at most", mod.id.c_str(), model::kMaxMods);
        return;
    }
    g_mod[m] = {mod.id, mod.name, text(mod.name)};
    size_t next = 0;
    for (int i = 0; i < model::kMaxSettings && next < mod.settings.size(); ++i) {
        Slot& slot = g_slot[i];
        if (slot.mod >= 0)
            continue;
        slot = {m, mod.settings[next++]};
        slot.label = text(slot.s.label);
        slot.help = slot.s.help.empty() ? -1 : text(slot.s.help);
        for (size_t k = 0; k < slot.s.options.size(); ++k)
            slot.option[k] = text(slot.s.options[k]);
        set(i, slot.s.value);
    }
    say("%s declared %zu setting(s)", mod.id.c_str(), mod.settings.size());
}

void VISE_CALL on_declare(void*, vise_str_view_t, vise_str_view_t json)
{
    std::string lines;
    model::Mod mod;
    if (!model::unquote({json.data, json.len}, lines) || !model::parse(lines, mod)) {
        say("a declaration could not be read");
        return;
    }
    declare(mod);
}

void VISE_CALL on_remove(void*, vise_str_view_t, vise_str_view_t json)
{
    std::string id;
    if (!model::unquote({json.data, json.len}, id) || id.empty())
        return;
    std::lock_guard l(g_lock);
    if (const int m = mod_at(id); m >= 0) {
        forget(m);
        say("%s removed", id.c_str());
    }
}

void moved(int i) // the player gave a row a new value
{
    const Slot& slot = g_slot[i];
    if (slot.mod < 0)
        return;
    char json[200];
    snprintf(json, sizeof json, "{\"mod\":\"%s\",\"key\":\"%s\",\"value\":%d}",
             g_mod[slot.mod].id.c_str(), slot.s.key.c_str(), g_value[i]);
    g_host.emit_event("mod-settings:changed", json);
    say("%s: %s = %d", g_mod[slot.mod].id.c_str(), slot.s.key.c_str(), g_value[i]);
}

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
        if ((m == VT_GAINED || m == VT_LOST) && *static_cast<u64*>(widget) - g_game == VT_ROW)
        {
            focus_moved(reinterpret_cast<u64>(widget), m == VT_GAINED);
            if (m == VT_GAINED)
                dress_our_row(reinterpret_cast<u64>(widget));
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_focus = 0;
    }
    o_message(widget, msg);
}

// ---- the screen
constexpr u32 OUR_KIND = 0x4D4F4453; // the kind of our line of text
constexpr u32 TAB_KEY = 0x4D4F4400;  // + the mod's place
constexpr u32 TAB_TOKEN = 0x1723E64B, TAB_STYLE = 0xE4DF46D5; // as the game's Gameplay tab
constexpr u32 GAME_TAB[] = {0x8CB118F1, 0xBD09C566, 0xE1FAE40B, 0xB2A81841, 0x85556C49};
constexpr u32 IS_SWITCH = 0x61CAE80, IS_INT = 0x61CACA0, IS_FLOAT = 0x61CAE20; // kinds of row
constexpr u32 CURRENT_KEY = 0xB565DA65;
constexpr u32 S_TABS = 0xED8, S_CURRENT = 0x1B6C, S_BIND = 0xE00, S_ROWS = 0x1008, S_ROWS_TAB = 0x1234,
              S_FOCUS = 0x1B70, S_REDRAW = 0x1B8C;

u8* g_screen = nullptr;                   // the Settings screen, while it is ours
int g_rows[model::kMaxSettings], g_shown; // the settings on the tab, top to bottom

int our_tab(u32 key) { return key - TAB_KEY < model::kMaxMods ? static_cast<int>(key - TAB_KEY) : -1; }

// What a row is bound to: a field of the game's settings (its rules) and where the value is.
struct Ref {
    void* field;
    void* type;
    void* value;
};
struct Models {
    Ref on_off, number;
    u32 number_vt;
    bool have_on_off, have_number;
};

// Rows of the game's tab on screen that are shown and usable: ours copy one.
void find_models(u8* rows, Models& m)
{
    __try {
        const u32 n = *reinterpret_cast<u32*>(rows + 0x21C);
        u8* const groups = *reinterpret_cast<u8**>(rows + 0x220);
        if (!groups || n > 512)
            return;
        for (u32 i = 0; i < n; ++i) {
            u8* const g = groups + i * 0x20ull;
            const u32 count = *reinterpret_cast<u32*>(g + 4);
            u8** const list = *reinterpret_cast<u8***>(g + 8);
            if (!list || count > 512)
                continue;
            for (u32 k = 0; k < count; ++k) {
                u8* const w = list[k];
                if (!w)
                    continue;
                const u64 vt = *reinterpret_cast<u64*>(w) - g_game;
                const bool good = !w[0x38] && !w[0x3A];
                const Ref r = {*reinterpret_cast<void**>(w + 0x40), *reinterpret_cast<void**>(w + 0x48), nullptr};
                if (vt == IS_SWITCH && good && w[0x6A] && !m.have_on_off) {
                    m.on_off = r;
                    m.have_on_off = true;
                }
                if ((vt == IS_INT || vt == IS_FLOAT) && good &&
                    (!m.have_number || (vt == IS_INT && m.number_vt == IS_FLOAT))) {
                    m.number = r;
                    m.number_vt = static_cast<u32>(vt);
                    m.have_number = true;
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

// The setting whose value is at this address, -1: not one of ours.
int setting_at(const void* value)
{
    const u64 v = reinterpret_cast<u64>(value);
    const u64 whole = v - reinterpret_cast<u64>(g_value), real = v - reinterpret_cast<u64>(g_real);
    if (whole < sizeof g_value && whole % 4 == 0)
        return static_cast<int>(whole / 4);
    if (real < sizeof g_real && real % 4 == 0)
        return static_cast<int>(real / 4);
    return -1;
}
int setting_of(void* row) { return setting_at(*reinterpret_cast<void**>(static_cast<u8*>(row) + 0x50)); }

// Our rows are the game's but for the function that shows them again, which also
// lights "Restore default" from our default and not the copied setting's.
constexpr u32 NOT_DEFAULT = 0x654F7DF1;
constexpr int TABLE = 12, SHOW = 9; // the game gives each kind of row 12 functions
void* g_table[3][TABLE];
void (*o_show[3])(void*, void*);

template <int K> void show(void* w, void* where)
{
    o_show[K](w, where);
    __try {
        if (const int i = setting_of(w); i >= 0)
            fn<void (*)(void*, u8, void*, u32)>(TELL)(static_cast<u8*>(w) + 0x3A, g_value[i] != g_slot[i].s.normal,
                                                      where, NOT_DEFAULT);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void own_table(u8* w, int k)
{
    void** const f = *reinterpret_cast<void***>(w);
    if (!o_show[k]) {
        memcpy(g_table[k], f, sizeof g_table[k]);
        o_show[k] = reinterpret_cast<void (*)(void*, void*)>(f[SHOW]);
        g_table[k][SHOW] = k == 0   ? reinterpret_cast<void*>(show<0>)
                           : k == 1 ? reinterpret_cast<void*>(show<1>)
                                    : reinterpret_cast<void*>(show<2>);
    }
    *reinterpret_cast<void***>(w) = g_table[k];
}

// A list row: the game's whole-number row with the look of its lists. Its number goes
// to the game's "to text" function, which answers with our word.
constexpr u32 LIST_LOOK = 0xE87016BD, LIST_WORDS = 0xFF1C2A78, ENABLED = 0x769B5CD3, VALUE = 0xF4E53011,
              ALONG = 0x3DBCF2F4, LENGTH = 0x3790F4F2, HELP = 0x2A6B6DFE;
constexpr int READ = 7, PART = 10, WRITTEN = 11;
constexpr int LIST_BASE = 6194176; // numbers nothing else in the game uses, exact as floats
void* g_list_table[TABLE];

// A list row holds LIST_BASE + slot * kMaxOptions + option (from 0).
int list_base(int i) { return LIST_BASE + i * model::kMaxOptions; }

void list_read(void*) {}

void list_show(void* row, void* where)
{
    __try {
        u8* const w = static_cast<u8*>(row);
        const int i = setting_of(w);
        if (i < 0)
            return;
        const auto flag = fn<void (*)(void*, u8, void*, u32)>(TELL);
        const auto number = fn<void (*)(void*, u32, void*, u32)>(TELL_NUMBER);
        flag(w + 0x3A, g_value[i] != g_slot[i].s.normal, where, NOT_DEFAULT);
        flag(w + 0x39, w[0x38] != 1, where, ENABLED);
        number(w + 0x68, list_base(i) + g_value[i] - 1, where, VALUE);
        number(w + 0x78, g_value[i] - 1, where, ALONG);
        number(w + 0x7C, g_slot[i].s.high - 1, where, LENGTH);
        number(w + 0x20, number_of(g_slot[i].help), where, HELP);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void list_written(void* part)
{
    int i = -1;
    __try {
        u8* const w = static_cast<u8*>(part) - 0x60;
        i = setting_of(w);
        if (i >= 0)
            set(i, *reinterpret_cast<int*>(w + 0x68) - list_base(i) + 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        i = -1;
    }
    if (i >= 0)
        moved(i);
}

void as_list(u8* w, int i)
{
    if (!g_list_table[0]) {
        memcpy(g_list_table, reinterpret_cast<void*>(g_game + IS_INT), sizeof g_list_table);
        g_list_table[READ] = reinterpret_cast<void*>(list_read);
        g_list_table[SHOW] = reinterpret_cast<void*>(list_show);
        g_list_table[WRITTEN] = reinterpret_cast<void*>(list_written);
    }
    int* const n = reinterpret_cast<int*>(w + 0x68);
    n[0] = list_base(i) + g_value[i] - 1;
    n[1] = list_base(i);
    n[2] = n[1] + g_slot[i].s.high - 1;
    n[3] = 1;
    n[4] = n[0] - n[1];
    n[5] = n[2] - n[1];
    *reinterpret_cast<u32*>(w + 0x20) = number_of(g_slot[i].help);
    *reinterpret_cast<u32*>(w + 0x34) = LIST_LOOK;
    *reinterpret_cast<u32*>(w + 0x58) = LIST_WORDS;
    *reinterpret_cast<u32*>(w + 0x5C) = 0;
    *reinterpret_cast<void***>(w) = g_list_table;
    *reinterpret_cast<void***>(w + 0x60) = g_list_table + PART;
}

u32 word_of(int number) // the text of one of our list numbers, 0: not one
{
    const int n = number - LIST_BASE;
    if (n < 0 || n >= model::kMaxSettings * model::kMaxOptions)
        return 0;
    std::lock_guard l(g_lock);
    const Slot& slot = g_slot[n / model::kMaxOptions];
    const int k = n % model::kMaxOptions;
    return slot.mod >= 0 && k < static_cast<int>(slot.s.options.size()) ? number_of(slot.option[k]) : 0;
}

// The game's lists of words: for a number of ours it works on an empty list whose
// word for "not found" is ours.
struct Words {
    void* table;
    u64 unused;
    u8 has_other, pad[3];
    u32 other, count, pad2;
    void* list;
};

void to_text(void* list, void* to, u64 size, u32 type, void* rule, const void* from, u64 from_size, u8 from_type,
             void* from_rule)
{
    u32 v = 0, t = 0;
    if (from_size == 4 && peek(reinterpret_cast<u64>(from), &v, 4))
        t = word_of(static_cast<int>(v));
    if (!t)
        return o_to_text(list, to, size, type, rule, from, from_size, from_type, from_rule);
    Words w{get<void*>(reinterpret_cast<u64>(list)), 0, 1, {}, t, 0, 0, nullptr};
    o_to_text(&w, to, size, type, rule, from, from_size, from_type, from_rule);
}

void make_row(u8* g, Ref r, u32 vt, void* value, int i)
{
    const Slot& slot = g_slot[i];
    r.value = value;
    u8* const w = static_cast<u8*>(fn<void* (*)(const Ref*)>(MAKE_ROW)(&r));
    if (!w || *reinterpret_cast<u64*>(w) != g_game + vt || *reinterpret_cast<void**>(w + 0x50) != value)
        return; // never a row bound to a value of the game
    void** const f = *reinterpret_cast<void***>(w);
    reinterpret_cast<void (*)(void*)>(f[7])(w); // reads the value
    reinterpret_cast<bool (*)(void*)>(f[8])(w); // shown or not
    *reinterpret_cast<u32*>(w + 0x18) = model::kMaxSettings - g_shown; // order
    *reinterpret_cast<u32*>(w + 0x1C) = number_of(slot.label);
    *reinterpret_cast<u32*>(w + 0x20) = number_of(slot.help);
    *reinterpret_cast<u32*>(w + 0x24) = 0; // no side panel
    if (vt == IS_INT) {
        int* const n = reinterpret_cast<int*>(w + 0x68); // value, low, high, step, how far, how long
        n[0] = g_value[i], n[1] = slot.s.low, n[2] = slot.s.high, n[3] = 1, n[4] = n[0] - n[1], n[5] = n[2] - n[1];
    }
    if (vt == IS_FLOAT) {
        float* const n = reinterpret_cast<float*>(w + 0x68);
        n[0] = g_real[i], n[1] = static_cast<float>(slot.s.low), n[2] = static_cast<float>(slot.s.high), n[3] = 1,
        n[4] = n[0] - n[1], n[5] = n[2] - n[1];
    }
    const u32 n = *reinterpret_cast<u32*>(g + 4);
    if (n == *reinterpret_cast<u32*>(g))
        fn<void (*)(void*, u32)>(GROW_GROUP)(g, n + 4);
    u8** const list = *reinterpret_cast<u8***>(g + 8);
    if (!list || n >= *reinterpret_cast<u32*>(g))
        return;
    w[0x3A] = g_value[i] != slot.s.normal;
    if (slot.s.kind == model::Kind::List)
        as_list(w, i);
    else
        own_table(w, vt == IS_SWITCH ? 0 : vt == IS_INT ? 1 : 2);
    list[n] = w;
    *reinterpret_cast<u32*>(g + 4) = n + 1;
    g_rows[g_shown++] = i;
}

void add_note(u8* g, u32 label) // a plain line of text
{
    fn<void (*)(void*, u32, u32, u32)>(ADD_ROW)(g, label, 0, 0);
    const u32 n = *reinterpret_cast<u32*>(g + 4);
    u8** const list = *reinterpret_cast<u8***>(g + 8);
    if (!n || !list || *reinterpret_cast<u32*>(list[n - 1] + 0x1C) != label)
        return;
    *reinterpret_cast<u32*>(list[n - 1] + 0x24) = 0;
    *reinterpret_cast<u32*>(list[n - 1] + 0x48) = OUR_KIND; // was 1: "A opens the controller page"
    *reinterpret_cast<u32*>(list[n - 1] + 0x4C) = 0;
}

int fill(u8* rows, int mod, const Models& models, u32 title) // how many rows show, -1: failed
{
    __try {
        const u32 key[2] = {title, 0};
        u8* const g = static_cast<u8*>(fn<void* (*)(void*, const u32*)>(GROUP)(rows, key));
        if (!g)
            return -1;
        g_shown = 0;
        for (int i = 0; i < model::kMaxSettings; ++i) {
            const Slot& slot = g_slot[i];
            if (slot.mod != mod)
                continue;
            if (slot.s.kind == model::Kind::Switch) {
                if (models.have_on_off)
                    make_row(g, models.on_off, IS_SWITCH, &g_value[i], i);
            } else if (models.have_number) {
                void* const value = models.number_vt == IS_INT || slot.s.kind == model::Kind::List
                                        ? static_cast<void*>(&g_value[i])
                                        : static_cast<void*>(&g_real[i]);
                make_row(g, models.number, models.number_vt, value, i);
            }
        }
        if (!g_shown)
            add_note(g, number_of(g_empty));
        const u32 shown = fn<u32 (*)(void*)>(GROUP_SHOWN)(g);
        fn<void (*)(void*, u32)>(ROWS_COUNT)(rows, shown + 1);
        fn<void (*)(void*, u32, u32)>(ROWS_CHANGED)(rows + 0x228, shown, 0);
        return static_cast<int>(shown);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

bool game_rows(void* rows, const u32* tab)
{
    __try {
        o_fill_rows(rows, tab);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void fill_rows(void* rows, const u32* tab)
{
    const int mod = tab && g_screen ? our_tab(*tab) : -1;
    if (mod < 0)
        return o_fill_rows(rows, tab);
    std::lock_guard l(g_lock);
    // The game fills its own tabs first, so we can note how one of its on/off rows
    // and one of its numbers are made. Our tab then replaces them before drawing.
    Models models{};
    for (const u32& game : GAME_TAB) {
        if (models.have_on_off && models.have_number && models.number_vt == IS_INT)
            break;
        if (!game_rows(rows, &game))
            break;
        find_models(static_cast<u8*>(rows), models);
    }
    o_fill_rows(rows, tab);
    const u32 title = number_of(g_mod[mod].id.empty() ? g_row_text : g_mod[mod].text);
    const int shown = fill(static_cast<u8*>(rows), mod, models, title);
    say("tab %d shown: %d row(s), on/off model %d, number model %d", mod, shown, models.have_on_off,
        models.have_number ? (models.number_vt == IS_INT ? 1 : 2) : 0);
}

bool add_tabs(u8* s) // as the game's function does, with our tabs in place of its own
{
    int mods = 0;
    for (const Tab& mod : g_mod)
        mods += !mod.id.empty();
    __try {
        u32 key = CURRENT_KEY;
        fn<void (*)(void*)>(CLEAR_TABS)(s + S_TABS);
        void* const with = fn<void* (*)()>(BIND_WITH)();
        fn<void (*)(void*, int, void*, void*, u32*)>(BIND)(s + S_CURRENT, -1, with, s + S_BIND, &key);
        for (int m = 0; m < model::kMaxMods; ++m) {
            if (mods ? g_mod[m].id.empty() : m != 0)
                continue;
            u32 tab = TAB_KEY + m;
            fn<void (*)(void*, const u32*, u32, u32, u32)>(ADD_TAB)(
                s, &tab, TAB_TOKEN, number_of(mods ? g_mod[m].text : g_row_text), TAB_STYLE);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool texts_ready()
{
    for (const Text& t : g_texts)
        if (!t.id)
            return false;
    return true;
}

void fill_tabs(void* screen)
{
    g_screen = nullptr;
    const u64 now = GetTickCount64(), press = g_press.exchange(0), focus = g_focus, lost = g_lost;
    const bool by_vise = press && now - press < kPressMs;
    const bool by_focus = focus && (!lost || now - lost < kPressMs);
    if (!by_vise && !by_focus)
        return o_fill_tabs(screen);
    std::lock_guard l(g_lock);
    say("Settings opens as ours (VISE saw the press: %d, focus on our row: %d)", by_vise, by_focus);
    if (!texts_ready()) {
        say("our texts are not ready: the game's Settings open");
        return o_fill_tabs(screen);
    }
    if (add_tabs(static_cast<u8*>(screen)))
        g_screen = static_cast<u8*>(screen);
    else {
        say("our tabs failed: the game's Settings open");
        o_fill_tabs(screen);
    }
}

bool ours(void* screen)
{
    return screen == g_screen && our_tab(get<u32>(reinterpret_cast<u64>(screen) + S_ROWS_TAB)) >= 0;
}

void changed(void* value) // a row of the Settings screen wrote its value
{
    const int i = setting_at(value);
    if (i < 0)
        return o_changed(value);
    if (value == &g_real[i])
        set(i, static_cast<int>(g_real[i] + .5f));
    else
        set(i, g_slot[i].s.kind == model::Kind::Switch ? (g_value[i] & 0xFF) != 0 : g_value[i]);
    moved(i); // ours: the game has nothing to do with it
}

void restore(int i)
{
    set(i, g_slot[i].s.normal);
    moved(i);
}

void redraw(void* screen) { static_cast<u8*>(screen)[S_REDRAW] = 1; } // rows read their values again

void restore_all(void* screen)
{
    if (!ours(screen))
        return o_restore_all(screen);
    for (int k = 0; k < g_shown; ++k)
        restore(g_rows[k]);
    redraw(screen);
}

void restore_one(void* screen)
{
    if (!ours(screen))
        return o_restore_one(screen);
    const u32 k = get<u32>(reinterpret_cast<u64>(screen) + S_FOCUS);
    if (k < static_cast<u32>(g_shown)) {
        restore(g_rows[k]);
        redraw(screen);
    }
}

bool on_note(u8* s)
{
    __try {
        u32 kind = 0, value = 0;
        fn<void (*)(void*, u32, u32*, u32*)>(ROW_AT)(s + S_ROWS, *reinterpret_cast<u32*>(s + S_FOCUS), &kind, &value);
        return kind == OUR_KIND;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void press_a(void* screen)
{
    if (!on_note(static_cast<u8*>(screen)))
        o_press(screen);
}

// All or nothing: with one unknown function or one refused hook, no row is added.
bool prepare()
{
    vise_target_image_info_v1 image{};
    image.size = sizeof image;
    if (g_host.target_image(&image) != VISE_OK || !image.base_address) {
        say("game not recognised by VISE");
        return false;
    }
    g_game = image.base_address;
    for (const Site& site : SITE) {
        u8 bytes[16];
        if (peek(g_game + site.rva, bytes, 16) && !memcmp(bytes, site.bytes, 16))
            continue;
        // A hooked function no longer starts with its own bytes: most likely Extras Menu.
        say("'%s' is not as expected: another mod has changed it, or this is not game 1.0.2.1", site.what);
        return false;
    }
    void* const to[HOOKS] = {reinterpret_cast<void*>(fill_tabs),   reinterpret_cast<void*>(fill_rows),
                             reinterpret_cast<void*>(press_a),     reinterpret_cast<void*>(message),
                             reinterpret_cast<void*>(changed),     reinterpret_cast<void*>(restore_all),
                             reinterpret_cast<void*>(restore_one), reinterpret_cast<void*>(to_text)};
    void** const from[HOOKS] = {reinterpret_cast<void**>(&o_fill_tabs),   reinterpret_cast<void**>(&o_fill_rows),
                                reinterpret_cast<void**>(&o_press),       reinterpret_cast<void**>(&o_message),
                                reinterpret_cast<void**>(&o_changed),     reinterpret_cast<void**>(&o_restore_all),
                                reinterpret_cast<void**>(&o_restore_one), reinterpret_cast<void**>(&o_to_text)};
    static vise_handle_t handle[HOOKS];
    for (int k = 0; k < HOOKS; ++k) {
        vise_hook_desc_v1 d{};
        d.size = sizeof d;
        d.target_rva = SITE[k].rva;
        d.detour = to[k];
        d.original = from[k];
        d.expected = SITE[k].bytes;
        d.expected_len = 16;
        const auto status = g_host.register_hook(&d, &handle[k]);
        if (status == VISE_OK)
            continue;
        say("hook refused (%s), status %d", SITE[k].what, static_cast<int>(status));
        while (k-- > 0)
            g_host.unregister_hook(handle[k]);
        return false;
    }
    return true;
}

// The player picked our row. 0: the game opens its Settings screen, which fill_tabs fills.
int32_t VISE_CALL on_select(void*, vise_handle_t)
{
    g_press = GetTickCount64();
    say("row selected");
    return 0;
}

// Text numbers can only be had on the script thread, while playing.
void VISE_CALL on_tick(void*, double)
{
    typedef int(VISE_CALL * Get)(void*, uint32_t);
    const HMODULE core = GetModuleHandleW(L"vise_core.dll");
    const Get api = core ? reinterpret_cast<Get>(GetProcAddress(core, "vise_core_get_gameui_api")) : nullptr;
    vise_gameui_api_v1 ui{};
    std::lock_guard l(g_lock);
    g_focus = 0; // scripts tick only while playing: the pause menu is closed
    if (api && api(&ui, sizeof ui) && ui.available && ui.size >= offsetof(vise_gameui_api_v1, picture_rgba) + sizeof ui.picture_rgba &&
        ui.picture_rgba) {
        for (Picture& p : g_picture) {
            if (p.set)
                continue;
            const auto pixels = gear::draw(p.r, p.g, p.b);
            u64 set = 0;
            if (ui.picture_rgba(ui.ctx, p.name, gear::kSize, gear::kSize, pixels.data(), pixels.size(), &set) == VISE_OK) {
                p.set = set;
                say("icon %s ready", p.name);
            }
        }
    }
    if (texts_ready() || !api || !api(&ui, sizeof ui) || !ui.available || !ui.text_key)
        return;
    for (Text& t : g_texts)
        if (!t.id && ui.text_key(ui.ctx, t.words.c_str(), &t.id) != VISE_OK)
            return;
}

} // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) try
{
    const vise::Host api(host);
    if (!host || host->abi_major != 1 || host->abi_minor < 9)
        return VISE_ERR_ABI_MISMATCH;
    if (g_game)
        return VISE_ERR_ALREADY_REGISTERED;
    if (!api.has_pause_menu() || !api.has_hooks())
        return VISE_ERR_NOT_SUPPORTED;
    if (const auto status = vise::fill_info(info, "mod-settings", "0.1.0", "Chadwick2332"); status != VISE_OK)
        return status;
    info->abi_minor = 9;
    g_host = api;
    g_row_text = text(kRow);
    g_empty = text(kEmpty);
    if (!prepare()) {
        say("no row added");
        return VISE_OK; // stay loaded: the game is as it was
    }
    auto status = api.subscribe_event("mod-settings:declare", on_declare, nullptr, &g_declare);
    if (status == VISE_OK)
        status = api.subscribe_event("mod-settings:remove", on_remove, nullptr, &g_remove);
    if (status == VISE_OK)
        status = api.register_tick(on_tick, nullptr, &g_tick);
    if (status == VISE_OK)
        {
        // VISE 0.9.8 and newer move mod rows into a submenu unless they ask to stay
        // (VISE_PAUSE_ENTRY_FLAG_TOP_LEVEL, 1). 0.9.7 refuses any flag.
        vise_pause_entry_desc_v1 row{};
        row.size = sizeof row;
        row.label = {kRow, sizeof kRow - 1};
        row.on_select = on_select;
        for (const uint32_t flags : {1u, 0u}) {
            row.flags = flags;
            status = api.register_pause_entry(&row, &g_row);
            if (status == VISE_OK)
                break;
        }
    }
    if (status == VISE_OK)
        say("row added");
    else
        say("could not start, status %d", static_cast<int>(status));
    return status;
} catch (...) {
    return VISE_ERR_INTERNAL;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) {}
