// A settings page in your own look, without Mod Settings: a line in VISE Plugins that opens
// a page you draw. It has one switch and one slider, for the keyboard. build.cmd builds it.
// For controllers and the mouse see src/input.hpp, for longer lists src/page.hpp (both MIT).
#include <vise.hpp>

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <string>
#include <utility>

namespace {

// ---- the look: change these
struct Color {
    float r, g, b, a;
};
constexpr Color BACK{.04f, .04f, .08f, .96f}, ROW{.10f, .10f, .14f, 1}, CHOSEN{.29f, .13f, .22f, 1}, ACCENT{1, .41f, .61f, 1},
    BED{.27f, .27f, .31f, 1}, WORDS{1, 1, 1, 1}, SOFT{.65f, .65f, .71f, 1};
constexpr float WIDTH = 1040, ROW_HEIGHT = 32, GAP = 5; // on a screen 1080 high

// ---- the settings
bool g_on = true;
int g_traffic = 100; // per cent

vise::Host g_host{nullptr};
vise_handle_t g_line{};
std::atomic<bool> g_open{false}, g_fresh{false};

enum { UP = 1, DOWN = 2, LEFT = 4, RIGHT = 8, ENTER = 16, BACK_KEY = 32 };

int held()
{
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    if (process != GetCurrentProcessId())
        return 0;
    const auto down = [](int key, int as) { return GetAsyncKeyState(key) & 0x8000 ? as : 0; };
    return down(VK_UP, UP) | down(VK_DOWN, DOWN) | down(VK_LEFT, LEFT) | down(VK_RIGHT, RIGHT) | down(VK_RETURN, ENTER) |
           down(VK_ESCAPE, BACK_KEY);
}

void rect(const vise_draw_api_v1& d, float x, float y, float w, float h, Color c, float round)
{
    d.draw_rect(d.ctx, x, y, w, h, c.r, c.g, c.b, c.a, round);
}
void text(const vise_draw_api_v1& d, float x, float y, const std::string& s, float size, int weight, Color c, int align = VISE_TEXT_ALIGN_LEFT)
{
    d.draw_text_px(d.ctx, x, y, {s.data(), s.size()}, size, weight, c.r, c.g, c.b, c.a, align);
}

// Your line was picked. Take the pause menu's buttons, then draw from the next frame on.
int32_t VISE_CALL on_select(void*, vise_handle_t line)
{
    if (g_host.set_pause_page_active(line, true) == VISE_OK)
        g_fresh = true, g_open = true;
    return 1;
}

// The pause menu is still there, behind your page. 1: it does not see the button.
int32_t VISE_CALL on_command(void*, vise_handle_t, const vise_pause_command_v1*) { return 1; }

// Every frame, also while the game is paused. Scripts and ticks do not run then.
void VISE_CALL on_draw(void*, const vise_draw_api_v1* draw)
{
    static int before = 0, chosen = 0;
    static bool leaving = false;
    if (!g_open || !draw || draw->size < offsetof(vise_draw_api_v1, measure_text_px))
        return;
    const vise_draw_api_v1& d = *draw;
    const int now = held();
    if (g_fresh.exchange(false))
        before = now, leaving = false; // Enter, which opened the page, is still down
    const int pressed = now & ~std::exchange(before, now);
    if (pressed & BACK_KEY)
        leaving = true;
    if (leaving && !(now & BACK_KEY)) { // when it is up again, or the list would close too
        // Save your settings here.
        g_open = false;
        g_host.return_to_pause_entry(g_line);
        return;
    }
    if (pressed & (UP | DOWN))
        chosen = !chosen; // there are two rows
    if (chosen == 0 && (pressed & (ENTER | LEFT | RIGHT)))
        g_on = !g_on;
    if (chosen == 1 && (pressed & (LEFT | RIGHT)))
        g_traffic = std::clamp(g_traffic + (pressed & RIGHT ? 5 : -5), 0, 100);

    const float s = d.viewport_height / 1080, w = WIDTH * s, x = (d.viewport_width - w) / 2, h = ROW_HEIGHT * s;
    float y = 160 * s;
    rect(d, 0, 0, d.viewport_width, d.viewport_height, BACK, 0);
    text(d, x, 54 * s, "MY MOD", 34 * s, VISE_TEXT_WEIGHT_BOLD, WORDS);
    text(d, x, 106 * s, "Changes are saved when you leave this page.", 18 * s, VISE_TEXT_WEIGHT_REGULAR, SOFT);

    const auto row = [&](int i, const char* label, const std::string& value) {
        rect(d, x, y, w, h, i == chosen ? CHOSEN : ROW, 3 * s);
        text(d, x + 18 * s, y + 5 * s, label, 18 * s, VISE_TEXT_WEIGHT_SEMIBOLD, i == chosen ? WORDS : SOFT);
        text(d, x + w - 18 * s, y + 5 * s, value, 18 * s, VISE_TEXT_WEIGHT_SEMIBOLD, WORDS, VISE_TEXT_ALIGN_RIGHT);
    };
    row(0, "Enabled", g_on ? "ON" : "OFF");
    const float pill = 40 * s, knob = 16 * s, px = x + w - 122 * s;
    rect(d, px, y + (h - 20 * s) / 2, pill, 20 * s, g_on ? ACCENT : BED, 10 * s);
    rect(d, g_on ? px + pill - knob - 2 * s : px + 2 * s, y + (h - knob) / 2, knob, knob, WORDS, knob / 2);
    y += h + GAP * s;

    row(1, "Traffic", std::to_string(g_traffic) + "%");
    const float track = w * .34f, tx = x + w * .46f, part = track * static_cast<float>(g_traffic) / 100;
    rect(d, tx, y + h / 2 - 3 * s, track, 6 * s, BED, 3 * s);
    rect(d, tx, y + h / 2 - 3 * s, part, 6 * s, ACCENT, 3 * s);
    rect(d, tx + part - 5 * s, y + h / 2 - 10 * s, 10 * s, 20 * s, WORDS, 3 * s);

    text(d, x, y + h + 40 * s, "Up / Down: choose     Left / Right: change     Esc: back", 15 * s, VISE_TEXT_WEIGHT_REGULAR, SOFT);
}

// Runs only while playing, so a page still open was left together with the menu.
void VISE_CALL on_tick(void*, double)
{
    if (g_open.exchange(false))
        g_host.set_pause_page_active(g_line, false); // save your settings here too
}

} // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info)
{
    g_host = vise::Host(host);
    if (const auto status = vise::fill_info(info, "own-page", "1.0.0", "you"); status != VISE_OK)
        return status;
    static vise_handle_t draw, tick;
    if (const auto status = g_host.register_hud(on_draw, nullptr, &draw); status != VISE_OK)
        return status;
    if (const auto status = g_host.register_tick(on_tick, nullptr, &tick); status != VISE_OK)
        return status;
    static constexpr char NAME[] = "My Mod";
    vise_pause_entry_desc_v1 line{};
    line.size = sizeof line;
    line.label = {NAME, sizeof NAME - 1};
    line.on_select = on_select;
    line.on_command = on_command;
    return g_host.register_pause_entry(&line, &g_line);
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) {}
