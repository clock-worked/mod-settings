// Everything that needs no game: test.exe <folder of the source>
#include "../src/gear.hpp"
#include "../src/page.hpp"

#include <mod_settings.hpp>

#include <cstdio>
#include <map>

static int checks = 0, failed = 0;
#define CHECK(x) (++checks, (x) ? 0 : (++failed, std::printf("FAIL line %d: %s\n", __LINE__, #x)))

using namespace settings;

static fs::path g_game;
static std::vector<std::string> g_log;

static Store open() { return Store(g_game, [](const std::string& line) { g_log.push_back(line); }); }
static std::string text_of(const std::string& path)
{
    std::string text;
    read_file(g_game / path, text);
    return text;
}
static int slot(const Store& store, const char* id, const char* key)
{
    for (int i = 0; i < kMaxSettings; ++i)
        if (store.at(i).mod >= 0 && store.mod(store.at(i).mod).id == id && store.at(i).s.key == key)
            return i;
    std::printf("no slot %s %s\n", id, key);
    std::exit(1);
}

static const char SHOP[] = R"({"version":1,"id":"shop","name":"Shop","rows":[
    {"kind":"switch","key":"on","label":"On","default":true},
    {"kind":"list","key":"show","label":"Show","options":["A","B","C"],"default":1,"value":2},
    {"kind":"number","key":"n","label":"N","low":1,"high":10,"default":5,"value":99}]})";

static void json()
{
    Json j;
    CHECK(Json::parse(R"( {"a":[1,-2.5e1,"x\n\u00e9\ud83d\ude00"],"b":{"c":null,"d":true}} )", j));
    CHECK(j["a"].items.size() == 3 && j["a"].items[1].number == -25 && j["b"]["d"].flag);
    CHECK(j["a"].items[2].text == "x\n\xC3\xA9\xF0\x9F\x98\x80");
    Json again;
    CHECK(Json::parse(j.dump(), again) && again.dump() == j.dump());
    CHECK(Json::parse("\xEF\xBB\xBF{}", j));
    for (const char* bad : {"", "{", "[1,]", "{\"a\"}", "1 2", "\"\\u12\"", "\"\\ud800\"", "nul", "--1", "[[[[[[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]]]]]]"})
        CHECK(!Json::parse(bad, j));
}

static void cases(const fs::path& source) // the Luau library runs the same ones
{
    std::string text;
    Json all;
    CHECK(read_file(source / "tests" / "cases.json", text) && Json::parse(text, all) && all.items.size() > 20);
    for (const Json& c : all.items) {
        Mod mod;
        const std::string why = read(c["declaration"], mod), &expected = c["why"].text;
        const bool good = expected.empty() ? why.empty() : why.find(expected) != why.npos;
        CHECK(good);
        if (!good)
            std::printf("  %s: %s\n", c["what"].text.c_str(), why.c_str());
    }
}

static void values()
{
    {
        Store store = open();
        const auto [id, why] = store.declare(SHOP);
        CHECK(id == "shop" && why.empty() && store.count() == 1); // the answer goes to this id
        CHECK(store.values("shop").dump() == R"({"on":true,"show":2,"n":10})"); // what the mod knew, inside its range
        CHECK(store.change(slot(store, "shop", "on"), 0));
        CHECK(store.change(slot(store, "shop", "n"), 3));
        CHECK(!store.change(slot(store, "shop", "n"), 3)); // nothing new
        // Saved at once: quitting from the pause menu loses nothing.
        CHECK(text_of("plugins/mod_settings/saved/shop.json") == R"({"on":false,"show":2,"n":3})");
        CHECK(store.set("shop", "show", Json(3)) && !store.set("shop", "show", Json("B")) && !store.set("shop", "gone", Json(1)));
        CHECK(!store.set("other", "on", Json(true)));
    }
    Store store = open(); // the next start; what is saved wins over what the mod knew
    CHECK(store.declare(SHOP).why.empty());
    CHECK(store.values("shop").dump() == R"({"on":false,"show":3,"n":3})");
    const std::string all = text_of("plugins/mod_settings/saved/shop.json");
    CHECK(store.declare(R"({"version":1,"id":"shop","name":"Shop","rows":[{"kind":"switch","key":"new","label":"New","default":false}]})").why.empty());
    CHECK(store.values("shop").dump() == R"({"new":false})");
    CHECK(store.change(slot(store, "shop", "new"), 1));
    CHECK(text_of("plugins/mod_settings/saved/shop.json").starts_with(all.substr(0, all.size() - 1))); // old keys are kept

    CHECK(store.declare(R"({"version":1,"id":"shop","name":"Other","rows":[{"kind":"switch","key":"a","label":"A","default":false}]})").why ==
          "the id is taken by Shop");
    CHECK(store.mod(store.find("shop")).name == "Shop");
    store.remove("shop");
    CHECK(store.count() == 0 && store.values("shop").fields.empty());
    CHECK(store.declare("nonsense").why == "not valid JSON");
}

static std::string many(const std::string& id, int rows)
{
    Json all = Json::array();
    for (int i = 0; i < rows; ++i)
        all.items.push_back(Json::object().put("kind", "switch").put("key", "k" + std::to_string(i)).put("label", "L").put("default", false));
    return Json::object().put("version", 1).put("id", id).put("name", id).put("rows", all).dump();
}

static void room()
{
    Store store = open();
    for (int m = 0; m < 4; ++m)
        CHECK(store.declare(many("m" + std::to_string(m), 128)).why.empty());
    CHECK(store.declare(many("m4", 1)).why.starts_with("no room: 512"));
    CHECK(store.declare(many("m0", 128)).why.empty()); // again: it takes its own place
    Store tabs = open();
    for (int m = 0; m < kMaxMods; ++m)
        CHECK(tabs.declare(many("t" + std::to_string(m), 1)).why.empty());
    CHECK(tabs.declare(many("one_more", 1)).why.starts_with("no room: 30"));
}

static void own_file(const fs::path& source)
{
    const std::string hair = "# key=Z\r\nkey=L\r\npad = R3+DOWN  # both\r\nwheel_key=none\r\n";
    write_file(g_game / "plugins/tie_up_hair.txt", hair);
    write_file(g_game / "plugins/saved_outfits.txt", "saved_outfits=25\nrename=0\n");
    write_file(g_game / "plugins/saved_outfits.asi", "x");
    for (const auto& entry : fs::directory_iterator(source / "plugins" / "mod_settings"))
        fs::copy_file(entry.path(), g_game / "plugins/mod_settings" / entry.path().filename());
    g_log.clear();
    {
        Store store = open();
        store.declare_files();
        CHECK(store.count() == 1); // Hair Control has its file but not its plugin
        CHECK(g_log.size() == 2 && g_log[0].find("not installed") != std::string::npos);
    }
    write_file(g_game / "plugins/tie_up_hair.asi", "x");
    Store store = open();
    store.declare_files();
    CHECK(store.count() == 2);

    const int key = slot(store, "tie_up_hair", "key"), pad = slot(store, "tie_up_hair", "pad");
    CHECK(store.at(key).s.option(store.at(key).s.value) == "L" && store.at(key).s.value == store.at(key).s.normal);
    CHECK(store.at(pad).s.option(store.at(pad).s.value) == kInFile); // a word no option has
    CHECK(!store.at(slot(store, "tie_up_hair", "wheel_pad")).s.shown); // no such line
    CHECK(store.change(key, 2) && store.change(pad, 5));
    CHECK(text_of("plugins/tie_up_hair.txt") == "# key=Z\r\nkey=A\r\npad = Y  # both\r\nwheel_key=none\r\n");
    CHECK(text_of("plugins/tie_up_hair.txt.before-mod-settings") == hair);
    CHECK(store.change(pad, store.at(pad).s.high) && text_of("plugins/tie_up_hair.txt").find("R3+DOWN") != std::string::npos);
    CHECK(!fs::exists(g_game / "plugins/mod_settings/saved/tie_up_hair.json"));

    write_file(g_game / "plugins/tie_up_hair.txt", "key=f5\npad=none\nwheel_key=none\nwheel_pad=X\n"); // edited by hand
    store.refresh();
    CHECK(store.at(key).s.option(store.at(key).s.value) == "F5" && store.at(slot(store, "tie_up_hair", "wheel_pad")).s.shown);

    const int places = slot(store, "saved_outfits", "saved_outfits");
    CHECK(!store.change(places, 20) && store.at(places).s.value == 25); // lowering it would delete outfits
    CHECK(store.change(places, 31) && text_of("plugins/saved_outfits.txt") == "saved_outfits=31\nrename=0\n");
    fs::remove(g_game / "plugins/saved_outfits.txt");
    CHECK(!store.change(slot(store, "saved_outfits", "rename"), 1) && !store.at(slot(store, "saved_outfits", "rename")).s.value);
}

static void sections()
{
    const std::string ini = "; Speed=1\n[A]\nSpeed=1\nOn=true ; yes\n[B]\nSpeed = 2\n";
    write_file(g_game / "plugins/x.ini", ini);
    Store store = open();
    CHECK(store.declare(R"({"version":1,"id":"x","name":"X","file":"plugins/x.ini","rows":[
        {"kind":"number","key":"b_speed","section":"B","name":"Speed","label":"S","low":0,"high":9,"default":1},
        {"kind":"switch","key":"on","section":"a","name":"On","label":"O","default":true}]})").why.empty());
    CHECK(store.values("x").dump() == R"({"b_speed":2,"on":true})");
    CHECK(store.change(slot(store, "x", "b_speed"), 7) && store.change(slot(store, "x", "on"), 0));
    CHECK(text_of("plugins/x.ini") == "; Speed=1\n[A]\nSpeed=1\nOn=false ; yes\n[B]\nSpeed = 7\n");
}

static void cpp_library() // what it says, the store understands
{
    mod_settings::Mod mod("cpp", "C++ \"mod\"");
    mod.toggle("on", "On", true, "Help").list("show", "Show", {"A", "B"}, 2).number("n", "N", 5, 1, 10, "", "Gone above {value}.").needs_restart();
    Store store = open();
    CHECK(store.declare(mod.declaration()).why.empty() && store.at(2).s.warning == "Gone above {value}." && store.at(2).s.restart && !store.at(1).s.restart);
    CHECK(store.values("cpp").dump() == R"({"on":true,"show":2,"n":5})");
    CHECK(mod.get("show") == 2 && mod.get("gone") == 0);

    // What was saved is there when the mod starts, before the plugin can answer.
    CHECK(store.change(slot(store, "cpp", "n"), 9) && store.change(slot(store, "cpp", "on"), 0));
    CHECK(mod.get("n") == 5 && mod.get("on") == 1);
    mod.read_saved(g_game);
    CHECK(mod.get("n") == 9 && mod.get("on") == 0 && mod.get("show") == 2);
    const fs::path saved = g_game / "plugins/mod_settings/saved/cpp.json";
    write_file(saved, R"({"on":7,"show":9,"n":-4,"other":1})"); // values that do not fit
    mod.read_saved(g_game);
    CHECK(mod.get("on") == 0 && mod.get("show") == 2 && mod.get("n") == 1);
    write_file(saved, "{broken");
    mod.read_saved(g_game);
    mod.read_saved(g_game / "nowhere");
    CHECK(mod.get("n") == 1);
    fs::remove(saved);
}

static void example_file(const fs::path& source) // the one developers start from
{
    std::string text;
    CHECK(read_file(source / "examples/settings_file/my_mod.ini", text) && write_file(g_game / "plugins/my_mod.ini", text));
    write_file(g_game / "plugins/my_mod.asi", "x");
    CHECK(read_file(source / "examples/settings_file/my_mod.json", text));
    Store store = open();
    CHECK(store.declare(text).why.empty());
    for (const char* key : {"enabled", "open_with", "places"})
        CHECK(store.at(slot(store, "my_mod", key)).s.shown);
    CHECK(store.change(slot(store, "my_mod", "open_with"), 2) && store.change(slot(store, "my_mod", "places"), 12));
    text = text_of("plugins/my_mod.ini");
    CHECK(text.find("open_with = HOME") != text.npos && text.find("max_places = 12") != text.npos);
}

static void icon()
{
    const auto icon = gear::draw(1, 2, 3);
    const auto alpha = [&](int x, int y) { return icon[(y * gear::kSize + x) * 4 + 3]; };
    CHECK(icon.size() == gear::kSize * gear::kSize * 4);
    CHECK(alpha(0, 0) == 0 && alpha(32, 32) == 0); // corner and hole are empty
    CHECK(alpha(40, 32) == 255);                    // the ring round the hole
}

// ---- the page, with a stand-in for VISE's drawing that writes down what is drawn

static std::string g_drawn;
static void VISE_CALL rect(void*, float x, float y, float w, float h, float r, float g, float b, float a, float round)
{
    char line[200];
    std::snprintf(line, sizeof line, "R\t%g\t%g\t%g\t%g\t%g\t%g\t%g\t%g\t%g\n", x, y, w, h, r, g, b, a, round);
    g_drawn += line;
}
static void VISE_CALL fade(void*, float x, float y, float w, float h, float r, float g, float b, float a, float r2, float g2,
                           float b2, float a2, int32_t way)
{
    char line[240];
    std::snprintf(line, sizeof line, "G\t%g\t%g\t%g\t%g\t%g\t%g\t%g\t%g\t%g\t%g\t%g\t%g\t%d\n", x, y, w, h, r, g, b, a, r2, g2, b2, a2, way);
    g_drawn += line;
}
static void VISE_CALL words_at(void*, float x, float y, vise_str_view_t s, float size, int32_t weight, float r, float g,
                               float b, float a, int32_t align)
{
    char line[200];
    std::snprintf(line, sizeof line, "T\t%g\t%g\t%g\t%d\t%g\t%g\t%g\t%g\t%d\t", x, y, size, weight, r, g, b, a, align);
    g_drawn += line + std::string(s.data, s.len) + "\n";
}
static void VISE_CALL measured(void*, vise_str_view_t s, float size, int32_t, float* w, float* h)
{
    *w = static_cast<float>(s.len) * size * .5f, *h = size * 1.3f;
}

// VISE's canvases: numbered from 1, at most g_canvas_room of them
static std::map<uint32_t, std::vector<uint8_t>> g_canvas;
static uint32_t g_canvas_next = 1;
static size_t g_canvas_room = 16;
static int g_uploads;
static uint32_t VISE_CALL canvas_new(void*, uint32_t w, uint32_t h)
{
    if (g_canvas.size() >= g_canvas_room || w > 1024 || h > 1024)
        return 0;
    g_canvas[g_canvas_next].assign(size_t{w} * h * 4, 0);
    return g_canvas_next++;
}
static int32_t VISE_CALL canvas_fill(void*, uint32_t id, const uint8_t* p, size_t n, uint32_t)
{
    const auto at = g_canvas.find(id);
    if (at == g_canvas.end() || at->second.size() != n)
        return 0;
    ++g_uploads;
    at->second.assign(p, p + n);
    return 1;
}
static int32_t VISE_CALL canvas_draw(void*, uint32_t id, float x, float y, float w, float h, float r, float g, float b, float a)
{
    if (!g_canvas.contains(id))
        return 0;
    char line[240];
    std::snprintf(line, sizeof line, "C\tcanvas%u.raw\t%g\t%g\t%g\t%g\t%g\t%g\t%g\t%g\n", id, x, y, w, h, r, g, b, a);
    g_drawn += line;
    return 1;
}
static void VISE_CALL canvas_gone(void*, uint32_t id) { g_canvas.erase(id); }
static void VISE_CALL clip_on(void*, float x, float y, float w, float h)
{
    char line[120];
    std::snprintf(line, sizeof line, "K\t%g\t%g\t%g\t%g\n", x, y, w, h);
    g_drawn += line;
}
static void VISE_CALL clip_off(void*) {}
static int g_changes, g_quits;
static bool drawn(const char* s) { return g_drawn.find(s) != g_drawn.npos; }

struct Player { // someone at the page
    Store store = open();
    page::Page page{store, [](int) { ++g_changes; }, [] { ++g_quits; }};
    vise_draw_api_v1 d{};
    unsigned long long now = 1000;
    page::Input in;
    bool open_ = true;

    explicit Player(const char* declaration, float w = 1920, float h = 1080)
    {
        d.size = sizeof d, d.viewport_width = w, d.viewport_height = h;
        d.draw_rect = rect, d.draw_rect_gradient = fade, d.draw_text_px = words_at, d.measure_text_px = measured;
        d.create_canvas = canvas_new, d.update_canvas = canvas_fill, d.draw_canvas = canvas_draw, d.destroy_canvas = canvas_gone;
        d.push_clip_rect = clip_on, d.pop_clip_rect = clip_off;
        CHECK(store.declare(declaration).why.empty());
        g_changes = g_quits = 0;
        page.show(0);
        frame();
    }
    void frame(int ms = 16)
    {
        now += ms;
        g_drawn.clear();
        open_ = page.frame(in, d, now);
    }
    void press(page::u32 b) { in.keys = b, frame(), in.keys = 0, frame(); }
    void hold(page::u32 b, int ms)
    {
        in.keys = b;
        for (; ms > 0; ms -= 16)
            frame();
        in.keys = 0;
        frame();
    }
    void rest() { frame(500); }
    page::Layout layout() const { return {d.viewport_width, d.viewport_height}; }
    void mouse(float x, float y, bool click)
    {
        in.x = x, in.y = y, in.keys = click ? page::CLICK : 0u;
        frame();
    }
};

static void page_buttons()
{
    using namespace page;
    fs::remove_all(g_game / "plugins/mod_settings/saved");
    Player p(SHOP); // on = true, show = 2 of 3, n = 10 of 1 to 10
    CHECK(p.open_ && p.page.count() == 3 && p.page.chosen() == 0 && drawn("\tShop\n"));

    p.press(ACCEPT); // a switch is saved at once
    CHECK(p.page.value(0) == 0 && g_changes == 1 && p.store.values("shop")["on"].flag == false);
    p.press(LEFT);
    CHECK(g_changes == 1); // it is off already
    p.press(RIGHT);
    CHECK(p.page.value(0) == 1 && g_changes == 2);

    p.press(DOWN); // a list goes round, and is saved when it rests
    p.press(ACCEPT);
    CHECK(p.page.chosen() == 1 && p.page.value(1) == 3 && g_changes == 2 && drawn("<   C   >"));
    p.press(RIGHT);
    CHECK(p.page.value(1) == 1);
    p.press(LEFT);
    p.rest();
    CHECK(p.page.value(1) == 3 && g_changes == 3 && p.store.values("shop")["show"].integer() == 3);

    p.press(DOWN);
    p.press(RIGHT); // a number stops at its ends
    CHECK(p.page.value(2) == 10);
    p.hold(LEFT, 2500);
    CHECK(p.page.value(2) == 1 && g_changes == 4); // it rested at the end
    p.press(RIGHT);
    p.press(UP); // going to another row saves it
    CHECK(g_changes == 5 && p.store.values("shop")["n"].integer() == 2);

    p.press(UP), p.press(UP); // from the first row to the last line
    CHECK(p.page.chosen() == 3);
    p.press(ACCEPT); // it wants to be sure
    CHECK(g_changes == 5 && drawn("Press again"));
    p.frame(5000);
    p.press(ACCEPT);
    CHECK(g_changes == 5);
    p.press(ACCEPT);
    CHECK(p.store.values("shop").dump() == R"({"on":true,"show":1,"n":5})" && g_changes == 7);

    p.press(UP);
    p.press(RIGHT);
    p.in.keys = BACK; // saved at once; the page goes when the button is up
    p.frame();
    CHECK(p.open_ && g_changes == 8 && text_of("plugins/mod_settings/saved/shop.json").find("\"n\":6") != std::string::npos);
    p.frame(1000);
    CHECK(p.open_);
    p.in.keys = 0;
    p.frame();
    CHECK(!p.open_);
}

static void page_opening() // the button that opened it is still down
{
    using namespace page;
    Player p(SHOP);
    p.page.show(0);
    p.in.keys = ACCEPT | BACK;
    p.frame(), p.frame();
    CHECK(p.open_ && g_changes == 0);
    p.in = {};
    p.frame();
    p.in.pad = DOWN, p.in.kind = Pad::PlayStation; // a controller, and its names for the buttons
    p.frame();
    CHECK(p.page.chosen() == 1 && drawn("\tO\n"));
    p.in.pad = 0;
    p.frame();
    p.press(DOWN);
    CHECK(p.page.chosen() == 2 && drawn("\tESC\n"));
    p.press(LEFT);
    p.page.leave(); // the menu went away
    CHECK(!p.page.open() && g_changes == 1);
    p.page.show(0);
    p.store.remove("shop"); // so did the mod
    p.frame();
    CHECK(!p.open_);
}

static void page_mouse()
{
    using namespace page;
    fs::remove_all(g_game / "plugins/mod_settings/saved");
    Player p(SHOP);
    const Layout l = p.layout();
    const auto middle = [&](int line) { return l.at(line).y + l.row / 2; };
    p.mouse(l.left + 50, middle(0), false);
    p.mouse(l.left + 50, middle(0), true);
    CHECK(p.page.value(0) == 0 && g_changes == 1);
    const Rect track = l.track(2);
    p.mouse(track.x + track.w / 2, middle(2), false);
    CHECK(p.page.chosen() == 2 && p.page.value(2) == 10);
    p.mouse(track.x + track.w / 2, middle(2), true);
    CHECK(p.page.value(2) == 6 || p.page.value(2) == 5);
    p.mouse(track.x - 500, middle(0), true); // dragged away: still this row
    CHECK(p.page.chosen() == 2 && p.page.value(2) == 1 && p.page.value(0) == 0 && g_changes == 1);
    p.mouse(track.x - 500, middle(2), false);
    p.rest();
    CHECK(g_changes == 2 && p.store.values("shop")["n"].integer() == 1);
    const Rect list = l.at(1);
    p.mouse(list.x + 20, middle(1), false);
    p.mouse(list.x + 20, middle(1), true);
    CHECK(p.page.value(1) == 3);
    p.mouse(list.x + 20, middle(1), false);
    p.mouse(list.x + list.w - 130, middle(1), true); // the arrow on the left
    CHECK(p.page.value(1) == 2);
}

static void page_long() // more rows than fit, at several sizes of screen
{
    using namespace page;
    std::string rows;
    for (int i = 0; i < kMaxModSettings; ++i)
        rows += (i ? "," : "") + std::string(R"({"kind":"number","key":"k)") + std::to_string(i) + R"(","label":"Row )" + std::to_string(i) +
                R"(","low":0,"high":1000,"default":500})";
    const std::string declaration = R"({"version":1,"id":"long","name":"Long","rows":[)" + rows + "]}";
    for (const auto& [w, h] : {std::pair{1280.f, 720.f}, {1920.f, 1080.f}, {3440.f, 1440.f}, {1024.f, 768.f}}) {
        Player p(declaration.c_str(), w, h);
        const std::string first = "\tRow 0\n";
        CHECK(drawn(first.c_str()) && p.layout().top + p.layout().rows() * p.layout().row < h - 90 * p.layout().s);
        p.press(UP);
        CHECK(p.page.chosen() == kMaxModSettings && drawn("Press again") == false && drawn("Reset to defaults") && !drawn(first.c_str()));
        p.press(UP);
        CHECK(drawn("\tRow 127\n"));
        p.press(DOWN), p.press(DOWN);
        CHECK(p.page.chosen() == 0 && drawn(first.c_str()));
        p.hold(RIGHT, 3500); // the longer, the faster
        CHECK(p.page.value(0) == 1000);
    }
}

static void page_lower() // a number that is risky to lower
{
    using namespace page;
    constexpr char RISKY[] = R"({"version":1,"id":"risk","name":"Risk","rows":[
        {"kind":"number","key":"n","label":"N","low":1,"high":10,"default":2,"value":6,"restart":true,"lower_warning":"Above {value} is lost, not {value}."},
        {"kind":"number","key":"m","label":"M","low":1,"high":10,"default":3,"value":7,"restart":true,"lower_warning":"Mm."},
        {"kind":"switch","key":"s","label":"S","default":true,"value":false}]})";
    const auto fresh = [] { fs::remove_all(g_game / "plugins/mod_settings/saved"); };
    const auto n = [](Player& p) { return p.store.values("risk")["n"].integer(); };
    fresh();
    {
        Player p(RISKY);
        p.hold(RIGHT, 3500), p.rest(); // up is free, and so is the way back to the start
        CHECK(n(p) == 10);
        p.press(LEFT), p.press(LEFT), p.press(LEFT), p.press(LEFT), p.rest();
        CHECK(n(p) == 6 && g_changes == 2 && !drawn("Not saved yet"));

        p.press(LEFT), p.press(LEFT); // lower: no question while the player is on the page
        for (int i = 0; i < 20; ++i)
            p.rest();
        p.press(ACCEPT);
        CHECK(!p.page.asking() && p.page.value(0) == 4 && n(p) == 6 && drawn("\tNot saved yet\n") && drawn("when you leave"));
        p.press(DOWN), p.press(DOWN), p.press(ACCEPT); // other rows work, and are saved
        CHECK(!p.page.asking() && p.page.value(0) == 4 && p.store.values("risk")["s"].flag && drawn("\tNot saved yet\n"));

        p.in.keys = BACK, p.frame(); // leaving asks
        CHECK(p.page.asking() && p.page.chosen() == 0 && n(p) == 6);
        CHECK(drawn("Lower it to 4?") && drawn("restart. Above 4 is lost, not 4.") && drawn("last save is lost") && drawn("\tKeep 6\n"));
        p.frame(3000), p.in.keys = 0, p.frame();
        CHECK(p.open_ && p.page.asking()); // Back was only let go
        p.press(BACK); // back to the page, nothing decided
        CHECK(p.open_ && !p.page.asking() && p.page.value(0) == 4 && n(p) == 6);

        p.press(BACK), p.in.keys = ACCEPT, p.frame(); // Keep is chosen: it leaves, once Enter is up
        CHECK(p.open_ && !p.page.asking() && n(p) == 6);
        p.in.keys = 0, p.frame();
        CHECK(!p.open_ && g_quits == 0);
    }
    {
        Player p(RISKY);
        CHECK(p.page.value(0) == 6);
        p.press(LEFT), p.rest(), p.press(RIGHT), p.rest(); // put back: nothing to ask
        CHECK(!drawn("Not saved yet"));
        p.press(BACK);
        CHECK(!p.open_ && g_changes == 0);
    }
    {
        Player p(RISKY);
        p.press(LEFT), p.press(BACK); // at once, before it rests
        CHECK(p.page.asking());
        p.press(LEFT), p.press(ACCEPT); // save, quit later
        CHECK(!p.open_ && n(p) == 5 && g_quits == 0 && g_changes == 1);
        p.page.show(0), p.frame();
        CHECK(drawn("the mod uses: 6"));
        p.press(BACK);
        CHECK(!p.open_); // it was asked already
        p.page.show(0), p.frame(), p.press(RIGHT), p.rest(); // back up without a question
        CHECK(n(p) == 6 && !drawn("Restart needed") && drawn("Applies after a restart."));

        p.press(LEFT), p.press(BACK), p.press(LEFT), p.press(LEFT), p.press(LEFT), p.press(ACCEPT); // save and quit
        CHECK(n(p) == 5 && g_quits == 1 && p.open_ && drawn("Closing the game"));
        p.press(RIGHT), p.rest(), p.press(ACCEPT);
        CHECK(n(p) == 5 && g_quits == 1);
    }
    {
        Player p(RISKY); // the next start: 5 is what the mod has now
        CHECK(p.page.value(0) == 5 && !drawn("Restart needed"));
        p.press(LEFT), p.rest();
        p.page.leave(); // the menu went away: nobody said yes
        CHECK(n(p) == 5 && g_changes == 0);
        p.page.show(0), p.frame();
        CHECK(p.page.value(0) == 5);
        p.press(LEFT), p.press(BACK);
        p.page.leave();
        CHECK(n(p) == 5 && !p.page.asking());
    }
    fresh();
    {
        Player p(RISKY); // a reset does what it can; leaving asks for each of the rest
        p.press(UP), p.press(ACCEPT), p.press(ACCEPT);
        CHECK(!p.page.asking() && g_changes == 1 && p.store.values("risk").dump() == R"({"n":6,"m":7,"s":true})");
        p.press(BACK);
        CHECK(drawn("Lower it to 2?"));
        p.press(LEFT), p.press(LEFT), p.press(ACCEPT); // quit, but only after the other question
        CHECK(p.page.asking() && drawn("Lower it to 3?") && n(p) == 2 && g_quits == 0);
        p.press(BACK); // not leaving after all: no quitting either
        CHECK(p.open_ && !p.page.asking() && g_quits == 0 && p.page.value(1) == 3);
        p.press(BACK), p.press(LEFT), p.press(LEFT), p.press(ACCEPT);
        CHECK(g_quits == 1 && p.store.values("risk").dump() == R"({"n":2,"m":3,"s":true})");
    }
    fresh();
    {
        Player p(RISKY); // the mouse
        const Rect t = p.layout().track(0);
        p.mouse(t.x + 1, t.y + 5, true);
        p.frame(3000);
        p.mouse(t.x + 1, t.y + 5, false), p.frame(3000);
        CHECK(!p.page.asking() && p.page.value(0) == 1 && n(p) == 6);
        p.press(BACK);
        const Rect box = p.layout().box(), later = p.layout().button(1);
        p.mouse(box.x + 5, box.y + 5, true), p.mouse(box.x + 5, box.y + 5, false); // beside the buttons
        CHECK(p.page.asking() && n(p) == 6);
        p.mouse(later.x + 5, later.y + 5, true), p.mouse(later.x + 5, later.y + 5, false);
        CHECK(!p.open_ && n(p) == 1 && g_quits == 0);
    }
    fresh();
    {
        Player p(RISKY);
        CHECK(!p.store.change(0, 5) && p.store.change(0, 5, true));
        CHECK(p.store.set("risk", "n", Json(8)) && !p.store.change(0, 7)); // the mod itself uses 8 now
        p.press(LEFT), p.rest();
        CHECK(p.store.set("risk", "n", Json(4))); // and then less than the player's 7: nothing to ask
        p.press(BACK);
        CHECK(!p.open_ && n(p) == 4);
        p.page.show(0), p.frame(), p.press(LEFT), p.press(BACK);
        CHECK(p.page.asking());
        p.store.remove("risk"); // while the question is open
        p.frame();
        CHECK(!p.open_);
    }
    {
        write_file(g_game / "plugins/risk.txt", "n=6\n"); // the file is gone: say so, and do not quit
        Player p(R"({"version":1,"id":"risk","name":"Risk","file":"plugins/risk.txt","rows":[
            {"kind":"number","key":"n","label":"N","low":1,"high":10,"default":2,"restart":true,"lower_warning":"Gone."}]})");
        fs::remove(g_game / "plugins/risk.txt");
        p.press(LEFT), p.press(BACK), p.press(LEFT), p.press(LEFT), p.press(ACCEPT);
        CHECK(p.open_ && !p.page.asking() && g_quits == 0 && g_changes == 0 && drawn("could not be saved") && p.page.value(0) == 6);
    }
}

static void page_restart() // rows a mod reads only when the game starts
{
    using namespace page;
    fs::remove_all(g_game / "plugins/mod_settings/saved");
    constexpr char SLOW[] = R"({"version":1,"id":"slow","name":"Slow","rows":[
        {"kind":"switch","key":"s","label":"S","default":true,"restart":true},
        {"kind":"list","key":"l","label":"L","options":["Aa","Bb"],"default":2,"restart":true},
        {"kind":"switch","key":"now","label":"Now","default":true},
        {"kind":"number","key":"n","label":"N","low":1,"high":10,"default":9,"lower_warning":"Above {value} goes."}]})";
    {
        Player p(SLOW);
        CHECK(drawn("Applies after a restart.") && !drawn("Restart needed"));
        p.press(ACCEPT);
        CHECK(drawn("\tRestart needed\n") && drawn("the mod uses: On"));
        p.press(ACCEPT); // back to what it was: nothing to restart for
        CHECK(!drawn("Restart needed"));
        p.press(DOWN), p.press(RIGHT), p.rest();
        CHECK(drawn("the mod uses: Bb"));
        p.press(DOWN), p.press(ACCEPT); // the mark stays on the row; this one needs none
        CHECK(drawn("\tRestart needed\n") && !drawn("the mod uses") && !drawn("Applies after"));

        p.press(DOWN), p.press(LEFT), p.press(BACK); // no restart: no word of one, and no quitting
        CHECK(p.page.asking() && drawn("\tAbove 8 goes.") && drawn("\tLower it\n") && !drawn("quit"));
        const Rect none = p.layout().button(0);
        p.mouse(none.x + 5, none.y + 5, true), p.mouse(none.x + 5, none.y + 5, false);
        CHECK(p.page.asking());
        p.press(LEFT), p.press(LEFT), p.press(LEFT), p.press(ACCEPT);
        CHECK(!p.open_ && p.page.value(3) == 8 && g_quits == 0);
        p.page.show(0), p.frame(), p.press(UP), p.press(UP), p.press(RIGHT), p.rest();
        CHECK(p.page.value(3) == 9);
        p.press(LEFT), p.press(BACK); // the mod used 9 at once, so it asks again
        CHECK(p.page.asking());
    }
    Player p(SLOW); // the next start
    CHECK(p.page.value(1) == 1 && !drawn("Restart needed"));
}

// What the page of a real mod looks like: tests/picture.py makes a picture of it.
static void page_picture(const fs::path& source)
{
    using namespace page;
    std::string text;
    CHECK(read_file(source / "tests/picture.json", text));
    Player p(text.c_str());
    p.in.kind = Pad::Xbox, p.in.pad = DOWN;
    p.frame();
    p.in.pad = 0;
    p.frame(), p.in.pad = DOWN, p.frame(), p.in.pad = 0, p.frame(500);
    write_file("page.txt", g_drawn);

    write_file(g_game / "plugins/saved_outfits.txt", "saved_outfits=20\nrename=1\n");
    write_file(g_game / "plugins/saved_outfits.asi", "x");
    CHECK(read_file(source / "plugins/mod_settings/saved_outfits.json", text));
    Player q(text.c_str());
    q.frame(500), q.press(DOWN);
    q.press(UP), q.press(ACCEPT), q.press(DOWN), q.press(RIGHT), q.rest();
    CHECK(drawn("Restart needed"));
    write_file("restart.txt", g_drawn);
    for (int i = 0; i < 9; ++i)
        q.press(LEFT);
    q.rest();
    CHECK(drawn("Not saved yet"));
    write_file("unsaved.txt", g_drawn);
    q.press(BACK);
    CHECK(q.page.asking());
    write_file("question.txt", g_drawn);
}

// ---- languages

static float wide_as(std::string_view s, float size, int weight) // on the screen, with Windows' fonts
{
    const bool latin = !letters::Letters::foreign(s);
    const bool hangul = std::ranges::any_of(letters::points(s), letters::is_hangul), cjk = std::ranges::any_of(letters::points(s), letters::is_wide);
    const wchar_t* face = hangul ? L"Malgun Gothic" : cjk && !latin ? L"Microsoft YaHei UI" : weight == 1 ? L"Segoe UI Semibold" : L"Segoe UI";
    const HDC dc = CreateCompatibleDC(nullptr);
    const HFONT font = CreateFontW(static_cast<int>(size), 0, 0, 0, weight == 0 ? 400 : weight == 1 ? 600 : 700, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, face);
    const HGDIOBJ old = SelectObject(dc, font);
    std::wstring w(s.size(), 0);
    w.resize(MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), static_cast<int>(w.size())));
    SIZE box{};
    GetTextExtentPoint32W(dc, w.data(), static_cast<int>(w.size()), &box);
    SelectObject(dc, old), DeleteObject(font), DeleteDC(dc);
    return static_cast<float>(box.cx) * (hangul || (cjk && !latin) ? 1.15f : 1.f);
}
static void VISE_CALL measured_well(void*, vise_str_view_t s, float size, int32_t weight, float* w, float* h)
{
    *w = wide_as({s.data, s.len}, size, weight), *h = size;
}

// Every phrase has room where it stands, on a 1080p screen (everything scales) and on a 4:3 one.
static void phrases()
{
    CHECK(words::of(0x08659ED8) == &words::kEnglish && words::of(0xAA176149) == &words::kWords[1]); // seen in the game
    CHECK(!words::of(0) && !words::of(12345) && std::size(words::kWords) == 12);
    for (const words::Code& code : words::kCodes)
        CHECK(words::of(words::joaat(code.code)) && words::of(words::joaat(code.code))->code == code.words);
    constexpr int HALF = VISE_TEXT_WEIGHT_SEMIBOLD, BOLD = VISE_TEXT_WEIGHT_BOLD;
    for (const words::Words& w : words::kWords)
        for (const page::Layout& l : {page::Layout(1920, 1080), page::Layout(1440, 1080)}) {
            const auto fits = [&](const std::string& s, float size, int weight, float room) {
                const float wide = wide_as(s, std::round(size * l.s), weight);
                CHECK(wide <= room);
                if (wide > room)
                    std::printf("  %s at %g wide: \"%s\" is %g, room %g\n", w.code, l.w, s.c_str(), wide, room);
            };
            const auto number = [](std::string s) { return s.replace(s.find("{value}"), 7, "1000"); };
            for (const char* mark : {w.not_saved, w.restart_needed})
                fits(mark, 15, HALF, l.width / 2 - 32 * l.s);
            for (const char* s : {w.reset, w.reset_sure})
                fits(s, 20, HALF, l.width - 32 * l.s);
            fits(w.reset, 28, BOLD, l.about_w);
            fits(w.off_big, 16, HALF, 190 * l.s - 80 * l.s);
            for (const std::string& s : {std::string(w.save_quit), std::string(w.save_later), std::string(w.lower_it), number(w.keep)})
                fits(s, 20, HALF, l.button(0).w - 12 * l.s);
            fits(number(w.lower_to), 32, BOLD, l.box().w - 80 * l.s);
            float keys = 0; // the widest row of buttons at the foot
            const auto key = [&](const char* what, const char* name) {
                return wide_as(what, std::round(18 * l.s), HALF) + std::max(28 * l.s, wide_as(name, std::round(15 * l.s), BOLD) + 16 * l.s) + 38 * l.s;
            };
            for (const float second : {key(w.change, w.left_right), key(w.put_back, "ENTER"), key(w.toggle, "ENTER")})
                keys = std::max(keys, key(w.back, "ESC") + second);
            for (const char* s : {w.automatic, w.failed, w.closing})
                fits(s, 16, HALF, l.right - l.left - keys);
            for (const char* s : {w.not_saved, w.restart_needed, w.reset, w.reset_sure, w.on, w.off, w.on_big, w.off_big, w.nothing, w.reset_help,
                                  w.not_saved_help, w.until_restart, w.after_restart, w.closing, w.failed, w.automatic, w.back, w.change, w.left_right,
                                  w.put_back, w.toggle, w.select, w.lower_to, w.applies_later, w.quit_loses, w.save_quit, w.save_later, w.lower_it, w.keep}) {
                letters::Letters drawer;
                drawer.han = w.han;
                CHECK(*s && drawer.can(s)); // there, and Windows has every letter
            }
        }
}

static const char KOREAN_MOD[] = R"({"version":1,"id":"kr","name":"내 모드","rows":[
    {"kind":"number","key":"n","label":"개수","low":1,"high":10,"default":6,"restart":true,"lower_warning":"{value} 위는 삭제됩니다."}]})";

static const words::Words& in(const char* code)
{
    for (const words::Words& w : words::kWords)
        if (std::string_view(w.code) == code)
            return w;
    return words::kEnglish;
}

static void languages(const fs::path& source)
{
    using namespace page;
    fs::remove_all(g_game / "plugins/mod_settings/saved");
    std::string text;
    CHECK(read_file(source / "plugins/mod_settings/saved_outfits.json", text));
    for (const words::Words& w : words::kWords) { // the page and the question in each: tests/picture.py makes pictures
        write_file(g_game / "plugins/saved_outfits.txt", "saved_outfits=20\nrename=1\n");
        g_canvas.clear();
        Player p(text.c_str());
        p.d.measure_text_px = measured_well;
        p.page.speak(w);
        p.frame(500), p.press(ACCEPT), p.rest();
        const bool own = letters::Letters::foreign(w.reset);
        CHECK(drawn("C\tcanvas") == own && (own || drawn((std::string("\t") + w.restart_needed + "\n").c_str())));
        const int before = g_uploads;
        p.frame(), p.frame();
        CHECK(g_uploads == before && g_canvas.size() == (own ? 1u : 0u)); // drawn once, then only shown
        const std::string code = w.code;
        write_file("page-" + code + ".txt", g_drawn);
        p.press(DOWN), p.press(LEFT), p.rest(), p.press(BACK);
        CHECK(p.page.asking());
        write_file("question-" + code + ".txt", g_drawn);
        for (const auto& [id, pixels] : g_canvas)
            write_file("canvas" + std::to_string(id) + ".raw", std::string(pixels.begin(), pixels.end()));
    }
    g_canvas.clear();
    fs::remove_all(g_game / "plugins/mod_settings/saved");
    {
        Player p(KOREAN_MOD); // a mod's own Korean words, in an English game
        CHECK(g_canvas.size() == 1 && drawn("C\tcanvas") && drawn("Changes are saved"));
        const auto [first, pixels] = *g_canvas.begin();
        CHECK(std::ranges::count_if(pixels, [n = 0](uint8_t v) mutable { return n++ % 4 == 3 && v > 200; }) > 100); // letters are on it
        g_canvas.clear(); // VISE starts its drawing anew: ours is gone
        p.frame(), p.frame();
        CHECK(g_canvas.size() == 1 && !g_canvas.contains(first) && drawn("C\tcanvas"));

        for (int i = 0; i < 3000; ++i) { // more texts than the sheets hold
            Json all;
            CHECK(Json::parse(KOREAN_MOD, all) && all.fields.size());
            std::string next = KOREAN_MOD;
            next.replace(next.find("개수"), 6, "개수 " + std::to_string(i) + " 가나다라마바사아자차카타파하");
            if (i % 10 == 0)
                p.store.declare(next);
            p.frame();
        }
        p.frame();
        CHECK(g_canvas.size() <= 2 && drawn("C\tcanvas"));
    }
    g_canvas.clear();
    g_canvas_room = 0; // other mods have all of VISE's canvases
    {
        Player p(SHOP);
        p.page.speak(in("ja"));
        for (int i = 0; i < 10; ++i)
            p.frame();
        CHECK(drawn("Changes are saved") && !drawn("C\t")); // English, not question marks
        p.page.speak(in("ru"));
        p.frame();
        CHECK(drawn(in("ru").automatic)); // VISE has these letters
    }
    g_canvas_room = 16;
    {
        Player p(SHOP); // an older drawing table
        p.d.size = offsetof(vise_draw_api_v1, create_canvas);
        p.page.speak(in("ko")), p.frame();
        CHECK(drawn("Changes are saved") && g_canvas.empty());
        p.page.speak(in("de")), p.frame();
        CHECK(drawn(in("de").automatic));
    }
}

// test.exe draw <declaration.json> <out.txt>: the page of any mod at 4K, for tests/picture.py.
static int draw_page(const char* declaration, const char* out)
{
    g_game = fs::temp_directory_path() / "mod-settings-draw";
    fs::remove_all(g_game);
    fs::create_directories(g_game / "plugins/mod_settings");
    std::string text;
    CHECK(read_file(declaration, text));
    if (!failed) {
        Player p(text.c_str(), 3840, 2160);
        p.frame(500), p.rest();
        CHECK(write_file(out, g_drawn));
    }
    fs::remove_all(g_game);
    return failed ? 1 : 0;
}

int main(int count, char** given)
{
    if (count == 4 && !std::strcmp(given[1], "draw"))
        return draw_page(given[2], given[3]);
    const fs::path source = count > 1 ? given[1] : ".";
    g_game = fs::temp_directory_path() / "mod-settings-test";
    fs::remove_all(g_game);
    fs::create_directories(g_game / "plugins/mod_settings");
    json();
    cases(source);
    values();
    room();
    own_file(source);
    sections();
    cpp_library();
    example_file(source);
    icon();
    page_buttons();
    page_opening();
    page_mouse();
    page_long();
    page_lower();
    page_restart();
    page_picture(source);
    phrases();
    languages(source);
    fs::remove_all(g_game);
    std::printf("%d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
