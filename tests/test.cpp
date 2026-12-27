// Everything that needs no game: test.exe <folder of the source>
#include "../src/gear.hpp"
#include "../src/page.hpp"

#include <mod_settings.hpp>

#include <cstdio>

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
        CHECK(n(p) == 10 && !p.page.asking());
        p.press(LEFT), p.press(LEFT), p.press(LEFT), p.press(LEFT), p.rest();
        CHECK(n(p) == 6 && !p.page.asking() && g_changes == 2);

        p.press(LEFT), p.rest(); // lower: time to go on, then the question
        CHECK(!p.page.asking() && p.page.value(0) == 5 && n(p) == 6);
        p.press(LEFT), p.rest(), p.rest(), p.rest();
        CHECK(p.page.asking() && n(p) == 6 && drawn("Lower it to 4?") && drawn("restart. Above 4 is lost, not 4.") && drawn("last save is lost"));
        p.press(ACCEPT); // Cancel is chosen
        CHECK(!p.page.asking() && n(p) == 6 && p.page.value(0) == 6 && g_changes == 2);

        p.press(LEFT), p.press(ACCEPT); // Enter asks at once
        CHECK(p.page.asking());
        p.press(BACK); // that is a no, and the page stays
        CHECK(!p.page.asking() && p.open_ && n(p) == 6);

        p.press(LEFT), p.press(DOWN); // so does going to another row
        CHECK(p.page.asking() && p.page.chosen() == 0);
        p.press(RIGHT), p.press(LEFT), p.press(ACCEPT); // save, quit later
        CHECK(n(p) == 5 && g_quits == 0 && g_changes == 3 && p.open_ && drawn("the mod uses: 6"));
        p.press(RIGHT), p.rest(); // back up without a question
        CHECK(n(p) == 6 && !drawn("Restart needed") && drawn("Applies after a restart."));

        p.press(LEFT);
        p.in.keys = BACK, p.frame(); // going back asks too, and does not go while Back is held
        CHECK(p.page.asking() && n(p) == 6);
        p.frame(3000);
        CHECK(p.page.asking());
        p.in.keys = 0, p.frame();
        CHECK(p.open_ && p.page.asking());
        p.press(LEFT), p.press(LEFT), p.press(LEFT), p.press(ACCEPT); // save and quit
        CHECK(n(p) == 5 && g_quits == 1 && drawn("Closing the game"));
        p.press(RIGHT), p.rest(), p.press(ACCEPT);
        CHECK(n(p) == 5 && g_quits == 1);
    }
    {
        Player p(RISKY); // the next start: 5 is what the mod has now
        CHECK(p.page.value(0) == 5 && !drawn("Restart needed"));
        p.press(LEFT);
        p.page.leave(); // the menu went away: nobody said yes
        CHECK(n(p) == 5 && g_changes == 0);
        p.page.show(0), p.frame(), p.press(LEFT), p.press(ACCEPT);
        p.page.leave();
        CHECK(n(p) == 5 && !p.page.asking());
    }
    fresh();
    {
        Player p(RISKY); // a reset asks for each, and does the rest
        p.press(UP), p.press(ACCEPT), p.press(ACCEPT);
        CHECK(p.page.asking() && drawn("Lower it to 2?") && g_changes == 0);
        p.press(LEFT), p.press(LEFT), p.press(ACCEPT); // quit, but only after the other question
        CHECK(p.page.asking() && drawn("Lower it to 3?") && n(p) == 2 && g_quits == 0);
        p.press(ACCEPT);
        CHECK(!p.page.asking() && g_quits == 1 && p.store.values("risk").dump() == R"({"n":2,"m":7,"s":true})");
    }
    fresh();
    {
        Player p(RISKY); // the mouse: no question while the slider is held
        const Rect t = p.layout().track(0);
        p.mouse(t.x + 1, t.y + 5, true);
        p.frame(3000);
        CHECK(!p.page.asking() && p.page.value(0) == 1);
        p.mouse(t.x + 1, t.y + 5, false), p.frame(1300);
        CHECK(p.page.asking());
        const Rect box = p.layout().box(), later = p.layout().button(1);
        p.mouse(box.x + 5, box.y + 5, true), p.mouse(box.x + 5, box.y + 5, false); // beside the buttons
        CHECK(p.page.asking() && n(p) == 6);
        p.mouse(later.x + 5, later.y + 5, true), p.mouse(later.x + 5, later.y + 5, false);
        CHECK(!p.page.asking() && n(p) == 1 && g_quits == 0);
    }
    fresh();
    {
        Player p(RISKY);
        CHECK(!p.store.change(0, 5) && p.store.change(0, 5, true));
        CHECK(p.store.set("risk", "n", Json(8)) && !p.store.change(0, 7)); // the mod itself uses 8 now
        p.press(LEFT), p.press(ACCEPT);
        p.store.remove("risk"); // while the question is open
        p.frame();
        CHECK(!p.open_);
    }
    {
        write_file(g_game / "plugins/risk.txt", "n=6\n"); // the file is gone: say so, and do not quit
        Player p(R"({"version":1,"id":"risk","name":"Risk","file":"plugins/risk.txt","rows":[
            {"kind":"number","key":"n","label":"N","low":1,"high":10,"default":2,"restart":true,"lower_warning":"Gone."}]})");
        fs::remove(g_game / "plugins/risk.txt");
        p.press(LEFT), p.press(ACCEPT), p.press(LEFT), p.press(LEFT), p.press(ACCEPT);
        CHECK(!p.page.asking() && g_quits == 0 && g_changes == 0 && drawn("could not be saved") && p.page.value(0) == 6);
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

        p.press(DOWN), p.press(LEFT), p.press(ACCEPT); // no restart: no word of one, and no quitting
        CHECK(p.page.asking() && drawn("\tAbove 8 goes.") && drawn("\tLower it\n") && !drawn("quit"));
        const Rect none = p.layout().button(0);
        p.mouse(none.x + 5, none.y + 5, true), p.mouse(none.x + 5, none.y + 5, false);
        CHECK(p.page.asking());
        p.press(LEFT), p.press(LEFT), p.press(LEFT), p.press(ACCEPT);
        CHECK(!p.page.asking() && p.page.value(3) == 8 && g_quits == 0);
        p.press(RIGHT), p.rest(), p.press(LEFT), p.press(ACCEPT); // the mod used 9 at once, so it asks again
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
    q.press(ACCEPT);
    CHECK(q.page.asking());
    write_file("question.txt", g_drawn);
}

int main(int count, char** given)
{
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
    fs::remove_all(g_game);
    std::printf("%d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
