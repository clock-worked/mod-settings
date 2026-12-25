// The game's Settings screen, filled with the store's settings: one tab for each mod.
// All that is tied to game 1.0.2.1 is here, in pause_row.hpp and in sites.hpp.
// How the screen is filled comes from Extras Menu by Vausito (MIT, see THIRD-PARTY.txt).
#pragma once

#include "game.hpp"
#include "pause_row.hpp"
#include "store.hpp"

namespace {

constexpr char kEmpty[] = "No mod has settings yet";

settings::Store* g_store = nullptr;
void (*g_told)(int) = nullptr; // the player changed this slot, and it is saved

void (*o_fill_tabs)(void*);
void (*o_fill_rows)(void*, const u32*);
void (*o_press)(void*);
void (*o_changed)(void*);
void (*o_restore_all)(void*);
void (*o_restore_one)(void*);
void (*o_to_text)(void*, void*, u64, u32, void*, const void*, u64, u8, void*);

// The words the screen will need for what the store has now.
void want_words()
{
    want(kRow);
    want(kEmpty);
    for (int m = 0; m < settings::kMaxMods; ++m)
        want(g_store->mod(m).name);
    for (int i = 0; i < settings::kMaxSettings; ++i) {
        const auto& slot = g_store->at(i);
        if (slot.mod < 0)
            continue;
        want(slot.s.label);
        want(slot.s.help);
        for (int k = 1; k <= static_cast<int>(slot.s.options.size()); ++k)
            want(slot.s.option(k));
        if (slot.s.kind == settings::Kind::List && !g_store->mod(slot.mod).file.empty())
            want(settings::kInFile);
    }
}
u32 tab_words(int m) // the title of a mod's tab
{
    const u32 name = number_of(g_store->mod(m).name);
    return name ? name : number_of(kRow);
}

constexpr u32 OUR_KIND = 0x4D4F4453; // the kind of our line of text
constexpr u32 TAB_KEY = 0x4D4F4400;  // + the mod's place
constexpr u32 TAB_TOKEN = 0x1723E64B, TAB_STYLE = 0xE4DF46D5; // as the game's Gameplay tab
constexpr u32 GAME_TAB[] = {0x8CB118F1, 0xBD09C566, 0xE1FAE40B, 0xB2A81841, 0x85556C49};
constexpr u32 IS_SWITCH = 0x61CAE80, IS_INT = 0x61CACA0, IS_FLOAT = 0x61CAE20; // kinds of row
constexpr u32 CURRENT_KEY = 0xB565DA65;
constexpr u32 S_TABS = 0xED8, S_CURRENT = 0x1B6C, S_BIND = 0xE00, S_ROWS = 0x1008, S_ROWS_TAB = 0x1234,
              S_FOCUS = 0x1B70, S_REDRAW = 0x1B8C;

u8* g_screen = nullptr;                   // the Settings screen, while it is ours
int g_rows[settings::kMaxSettings], g_shown; // the settings on the tab, top to bottom

// What the rows show and change; a slot's place never moves. The store has the values.
int g_cell[settings::kMaxSettings];    // a switch: the first byte
float g_real[settings::kMaxSettings];  // the same, for a number row of the kind that wants it

const settings::Setting& setting(int i) { return g_store->at(i).s; }

void load(int i)
{
    g_cell[i] = setting(i).value;
    g_real[i] = static_cast<float>(g_cell[i]);
}

int our_tab(u32 key) { return key - TAB_KEY < settings::kMaxMods ? static_cast<int>(key - TAB_KEY) : -1; }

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

void redraw(void* screen) { static_cast<u8*>(screen)[S_REDRAW] = 1; } // rows read their values again

// The player gave a row a new value. The store may refuse it: the row then goes back.
void took(int i, int v)
{
    std::lock_guard l(g_lock);
    if (g_store->at(i).mod < 0)
        return;
    const bool taken = g_store->change(i, v);
    load(i);
    if (taken)
        g_told(i);
    else if (g_screen && setting(i).value != v)
        redraw(g_screen);
}

// The setting whose value is at this address, -1: not one of ours.
int setting_at(const void* value)
{
    const u64 v = reinterpret_cast<u64>(value);
    const u64 whole = v - reinterpret_cast<u64>(g_cell), real = v - reinterpret_cast<u64>(g_real);
    if (whole < sizeof g_cell && whole % 4 == 0)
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
            fn<void (*)(void*, u8, void*, u32)>(TELL)(static_cast<u8*>(w) + 0x3A, g_cell[i] != setting(i).normal,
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
int list_base(int i) { return LIST_BASE + i * settings::kMaxOptions; }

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
        flag(w + 0x3A, g_cell[i] != setting(i).normal, where, NOT_DEFAULT);
        flag(w + 0x39, w[0x38] != 1, where, ENABLED);
        number(w + 0x68, list_base(i) + g_cell[i] - 1, where, VALUE);
        number(w + 0x78, g_cell[i] - 1, where, ALONG);
        number(w + 0x7C, setting(i).high - 1, where, LENGTH);
        number(w + 0x20, number_of(setting(i).help), where, HELP);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void list_written(void* part)
{
    int i = -1, chosen = 0;
    __try {
        u8* const w = static_cast<u8*>(part) - 0x60;
        i = setting_of(w);
        if (i >= 0)
            chosen = *reinterpret_cast<int*>(w + 0x68) - list_base(i) + 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        i = -1;
    }
    if (i >= 0)
        took(i, chosen);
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
    n[0] = list_base(i) + g_cell[i] - 1;
    n[1] = list_base(i);
    n[2] = n[1] + setting(i).high - 1;
    n[3] = 1;
    n[4] = n[0] - n[1];
    n[5] = n[2] - n[1];
    *reinterpret_cast<u32*>(w + 0x20) = number_of(setting(i).help);
    *reinterpret_cast<u32*>(w + 0x34) = LIST_LOOK;
    *reinterpret_cast<u32*>(w + 0x58) = LIST_WORDS;
    *reinterpret_cast<u32*>(w + 0x5C) = 0;
    *reinterpret_cast<void***>(w) = g_list_table;
    *reinterpret_cast<void***>(w + 0x60) = g_list_table + PART;
}

u32 word_of(int number) // the text of one of our list numbers, 0: not one
{
    const int n = number - LIST_BASE;
    if (n < 0 || n >= settings::kMaxSettings * settings::kMaxOptions)
        return 0;
    std::lock_guard l(g_lock);
    const auto& slot = g_store->at(n / settings::kMaxOptions);
    const int k = n % settings::kMaxOptions;
    return slot.mod >= 0 && slot.s.kind == settings::Kind::List && k < slot.s.high ? number_of(slot.s.option(k + 1)) : 0;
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
    const settings::Setting& s = setting(i);
    r.value = value;
    u8* const w = static_cast<u8*>(fn<void* (*)(const Ref*)>(MAKE_ROW)(&r));
    if (!w || *reinterpret_cast<u64*>(w) != g_game + vt || *reinterpret_cast<void**>(w + 0x50) != value)
        return; // never a row bound to a value of the game
    void** const f = *reinterpret_cast<void***>(w);
    reinterpret_cast<void (*)(void*)>(f[7])(w); // reads the value
    reinterpret_cast<bool (*)(void*)>(f[8])(w); // shown or not
    *reinterpret_cast<u32*>(w + 0x18) = settings::kMaxSettings - g_shown; // order
    *reinterpret_cast<u32*>(w + 0x1C) = number_of(s.label);
    *reinterpret_cast<u32*>(w + 0x20) = number_of(s.help);
    *reinterpret_cast<u32*>(w + 0x24) = 0; // no side panel
    if (vt == IS_INT) {
        int* const n = reinterpret_cast<int*>(w + 0x68); // value, low, high, step, how far, how long
        n[0] = g_cell[i], n[1] = s.low, n[2] = s.high, n[3] = 1, n[4] = n[0] - n[1], n[5] = n[2] - n[1];
    }
    if (vt == IS_FLOAT) {
        float* const n = reinterpret_cast<float*>(w + 0x68);
        n[0] = g_real[i], n[1] = static_cast<float>(s.low), n[2] = static_cast<float>(s.high), n[3] = 1,
        n[4] = n[0] - n[1], n[5] = n[2] - n[1];
    }
    const u32 n = *reinterpret_cast<u32*>(g + 4);
    if (n == *reinterpret_cast<u32*>(g))
        fn<void (*)(void*, u32)>(GROW_GROUP)(g, n + 4);
    u8** const list = *reinterpret_cast<u8***>(g + 8);
    if (!list || n >= *reinterpret_cast<u32*>(g))
        return;
    w[0x3A] = g_cell[i] != s.normal;
    if (s.kind == settings::Kind::List)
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

int fill(u8* rows, int mod, const Models& models, u32 title, u32 empty) // how many rows show, -1: failed
{
    __try {
        const u32 key[2] = {title, 0};
        u8* const g = static_cast<u8*>(fn<void* (*)(void*, const u32*)>(GROUP)(rows, key));
        if (!g)
            return -1;
        g_shown = 0;
        for (int i = 0; i < settings::kMaxSettings; ++i) {
            const auto& slot = g_store->at(i);
            if (slot.mod != mod || !slot.s.shown || !number_of(slot.s.label))
                continue;
            load(i);
            if (slot.s.kind == settings::Kind::Switch) {
                if (models.have_on_off)
                    make_row(g, models.on_off, IS_SWITCH, &g_cell[i], i);
            } else if (models.have_number) {
                void* const value = models.number_vt == IS_INT || slot.s.kind == settings::Kind::List
                                        ? static_cast<void*>(&g_cell[i])
                                        : static_cast<void*>(&g_real[i]);
                make_row(g, models.number, models.number_vt, value, i);
            }
        }
        if (!g_shown)
            add_note(g, empty);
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
    const u32 title = tab_words(mod);
    const int shown = fill(static_cast<u8*>(rows), mod, models, title, number_of(kEmpty));
    say("tab %d shown: %d row(s), on/off model %d, number model %d", mod, shown, models.have_on_off,
        models.have_number ? (models.number_vt == IS_INT ? 1 : 2) : 0);
}

bool add_tabs(u8* s) // as the game's function does, with our tabs in place of its own
{
    const int mods = g_store->count();
    __try {
        u32 key = CURRENT_KEY;
        fn<void (*)(void*)>(CLEAR_TABS)(s + S_TABS);
        void* const with = fn<void* (*)()>(BIND_WITH)();
        fn<void (*)(void*, int, void*, void*, u32*)>(BIND)(s + S_CURRENT, -1, with, s + S_BIND, &key);
        for (int m = 0; m < settings::kMaxMods; ++m) {
            if (mods ? g_store->mod(m).id.empty() : m != 0)
                continue;
            u32 tab = TAB_KEY + m;
            fn<void (*)(void*, const u32*, u32, u32, u32)>(ADD_TAB)(
                s, &tab, TAB_TOKEN, tab_words(m), TAB_STYLE);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void fill_tabs(void* screen)
{
    g_screen = nullptr;
    if (!opened_by_us())
        return o_fill_tabs(screen);
    std::lock_guard l(g_lock);
    if (!number_of(kRow) || !number_of(kEmpty)) {
        say("our words are not ready: the game's Settings open");
        return o_fill_tabs(screen);
    }
    g_store->refresh();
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
        took(i, static_cast<int>(g_real[i] + .5f));
    else // ours: the game has nothing to do with it
        took(i, setting(i).kind == settings::Kind::Switch ? (g_cell[i] & 0xFF) != 0 : g_cell[i]);
}

void restore_all(void* screen)
{
    if (!ours(screen))
        return o_restore_all(screen);
    for (int k = 0; k < g_shown; ++k)
        took(g_rows[k], setting(g_rows[k]).normal);
    redraw(screen);
}

void restore_one(void* screen)
{
    if (!ours(screen))
        return o_restore_one(screen);
    const u32 k = get<u32>(reinterpret_cast<u64>(screen) + S_FOCUS);
    if (k < static_cast<u32>(g_shown)) {
        took(g_rows[k], setting(g_rows[k]).normal);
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
bool hook_screen()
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

} // namespace
