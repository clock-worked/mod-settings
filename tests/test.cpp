#include "../src/gear.hpp"
#include "../src/model.hpp"

#include <cstdio>

static int failed = 0;
#define CHECK(x) ((x) ? 0 : (++failed, std::printf("FAIL line %d: %s\n", __LINE__, #x)))

int main()
{
    std::string text;
    CHECK(model::unquote("\"a\\tb\\nc\\\"d\"", text) && text == "a\tb\nc\"d");
    CHECK(model::unquote("\"a\\u0009b\"", text) && text == "a\tb");
    CHECK(!model::unquote("{}", text));
    CHECK(!model::unquote("\"a\\", text));

    model::Mod mod;
    CHECK(model::parse("mod\tshop\tBetter Shopping\n"
                       "switch\ton\tOn\t\t1\t0\n"
                       "number\tn\tCount\tHow many\t99\t5\t1\t10\n"
                       "list\tshow\tShow as\t\t2\t1\tFraction\tPercentage",
                       mod));
    CHECK(mod.id == "shop" && mod.name == "Better Shopping" && mod.settings.size() == 3);
    CHECK(mod.settings[0].value == 1 && mod.settings[0].normal == 0);
    CHECK(mod.settings[1].value == 10); // kept inside its range
    CHECK(mod.settings[2].options.size() == 2 && mod.settings[2].value == 2 && mod.settings[2].high == 2);

    CHECK(!model::parse("", mod));
    CHECK(!model::parse("mod\tshop\tShop", mod));                        // nothing to show
    CHECK(!model::parse("mod\tbad id\tShop\nswitch\ta\tA\t\t0\t0", mod)); // id goes into JSON
    CHECK(!model::parse("mod\ts\tS\nlist\ta\tA\t\t1\t1\tOnly", mod));     // a list needs two
    CHECK(!model::parse("mod\ts\tS\nnumber\ta\tA\t\t1\t1\t5\t5", mod));
    CHECK(!model::parse("mod\ts\tS\nwheel\ta\tA\t\t0\t0", mod));

    const auto icon = gear::draw(1, 2, 3);
    const auto alpha = [&](int x, int y) { return icon[(y * gear::kSize + x) * 4 + 3]; };
    CHECK(icon.size() == gear::kSize * gear::kSize * 4);
    CHECK(alpha(0, 0) == 0 && alpha(32, 32) == 0); // corner and hole are empty
    CHECK(alpha(40, 32) == 255);                    // the ring round the hole

    // For looking at it: gear.pgm in the build folder.
    if (std::FILE* out = std::fopen("gear.pgm", "wb")) {
        std::fprintf(out, "P5 %d %d 255\n", gear::kSize, gear::kSize);
        for (size_t i = 3; i < icon.size(); i += 4)
            std::fputc(icon[i], out);
        std::fclose(out);
    }

    std::printf("%s\n", failed ? "tests FAILED" : "tests passed");
    return failed ? 1 : 0;
}
