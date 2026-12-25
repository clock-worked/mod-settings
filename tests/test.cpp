// Everything that needs no game: test.exe <folder of the source>
#include "../src/gear.hpp"
#include "../src/store.hpp"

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
    mod.toggle("on", "On", true, "Help").list("show", "Show", {"A", "B"}, 2).number("n", "N", 5, 1, 10);
    Store store = open();
    CHECK(store.declare(mod.declaration()).why.empty());
    CHECK(store.values("cpp").dump() == R"({"on":true,"show":2,"n":5})");
    CHECK(mod.get("show") == 2 && mod.get("gone") == 0);
}

static void icon()
{
    const auto icon = gear::draw(1, 2, 3);
    const auto alpha = [&](int x, int y) { return icon[(y * gear::kSize + x) * 4 + 3]; };
    CHECK(icon.size() == gear::kSize * gear::kSize * 4);
    CHECK(alpha(0, 0) == 0 && alpha(32, 32) == 0); // corner and hole are empty
    CHECK(alpha(40, 32) == 255);                    // the ring round the hole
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
    icon();
    fs::remove_all(g_game);
    std::printf("%d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
