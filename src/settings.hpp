// What a mod can declare, without the game: the kinds of setting and their rules.
// The format is described in docs/FORMAT.md.
#pragma once

#include "../sdk/cpp/mod_settings_json.hpp"

#include <algorithm>
#include <charconv>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace settings {

using mod_settings::Json;
using Type = Json::Type;

constexpr int kVersion = 1;
constexpr int kMaxMods = 30;       // VISE has 64 lines for all plugins
constexpr int kMaxSettings = 512;  // rows, all mods together
constexpr int kMaxModSettings = 128;
constexpr int kMaxOptions = 96;
constexpr char kInFile[] = "Set in the file"; // a list whose file says something else

enum class Kind { Switch, Number, List };

struct Option {
    std::string label, word; // the word stands for it in a mod's own file
};

// A value is one whole number: 0 or 1 for a switch, the option's place (from 1) for a list.
struct Setting {
    Kind kind{};
    std::string key, label, help;
    int value = 0, normal = 0, low = 0, high = 1;
    std::vector<Option> options;
    std::string warning;        // for a player who lowers it
    bool restart = false;       // the mod reads it only when the game starts
    int start = 0;              // the value it had then
    std::string section, name;  // its line in the mod's own file
    std::string own;            // what that file says when no option does
    bool shown = true;          // false: the file has no such line

    int clamp(int v) const { return std::clamp(v, low, high); }
    int lowest() const // without a yes to the warning
    {
        return warning.empty() ? low : restart ? std::min(start, value) : value;
    }
    bool waits() const { return restart && value != start; } // for the restart
    const std::string& option(int place) const // from 1
    {
        static const std::string in_file = kInFile;
        return place <= static_cast<int>(options.size()) ? options[place - 1].label : in_file;
    }
};

inline bool same(std::string_view a, std::string_view b) // but for capitals
{
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [&](char x, char y) { return lower(x) == lower(y); });
}

inline bool plain(std::string_view s) // an id or a key
{
    return !s.empty() && s.size() <= 48 && std::all_of(s.begin(), s.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    });
}

inline bool words(const Json& j) // what the game can show
{
    return j.is(Type::String) && !j.text.empty() && j.text.size() <= 255 &&
           std::none_of(j.text.begin(), j.text.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20 || c == 0x7F; });
}

// Everything that depends on the kind of a setting. A new kind is a new one of these,
// its row in page.hpp, and an entry in KINDS of mod_settings.luau.
struct Rules {
    const char* name;
    std::string (*read)(const Json& row, Setting&);          // its own fields; what is wrong, or ""
    std::optional<int> (*from_json)(const Setting&, const Json&);
    Json (*to_json)(int);
    bool (*from_file)(Setting&, std::string_view word);      // sets the value; false: not a value
    std::string (*to_file)(const Setting&, std::string_view old);
};

namespace on_off {
inline std::string read(const Json& row, Setting& s)
{
    if (!row["default"].is(Type::Bool))
        return "default must be true or false";
    s.normal = row["default"].flag;
    return "";
}
inline std::optional<int> from_json(const Setting&, const Json& j)
{
    return j.is(Type::Bool) ? std::optional<int>(j.flag) : std::nullopt;
}
inline Json to_json(int v) { return Json(v != 0); }
constexpr const char* WORDS[][2] = {{"0", "1"}, {"false", "true"}, {"off", "on"}, {"no", "yes"}};
inline bool from_file(Setting& s, std::string_view word)
{
    for (const auto& pair : WORDS)
        for (int v = 0; v < 2; ++v)
            if (same(word, pair[v])) {
                s.value = v;
                return true;
            }
    return false;
}
inline std::string to_file(const Setting& s, std::string_view old) // in the words the file uses
{
    for (const auto& pair : WORDS)
        if (same(old, pair[0]) || same(old, pair[1]))
            return pair[s.value != 0];
    return s.value ? "1" : "0";
}
} // namespace on_off

namespace number {
inline std::string read(const Json& row, Setting& s)
{
    const Json &low = row["low"], &high = row["high"], &normal = row["default"];
    if (!low.whole() || !high.whole() || low.integer() >= high.integer())
        return "low and high must be whole numbers, low below high";
    s.low = low.integer(), s.high = high.integer();
    if (!normal.whole() || s.clamp(normal.integer()) != normal.integer())
        return "default must be a whole number from low to high";
    s.normal = normal.integer();
    if (const Json& warning = row["lower_warning"]; !warning.is(Type::Null)) {
        if (!words(warning))
            return "lower_warning must be text of at most 255 letters";
        s.warning = warning.text;
    }
    return "";
}
inline std::optional<int> from_json(const Setting& s, const Json& j)
{
    return j.is(Type::Number) ? std::optional<int>(static_cast<int>(
                                    std::floor(std::clamp(j.number, double(s.low), double(s.high)))))
                              : std::nullopt;
}
inline Json to_json(int v) { return Json(v); }
inline bool from_file(Setting& s, std::string_view word)
{
    int v = 0;
    if (word.starts_with('+'))
        word.remove_prefix(1);
    const auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), v);
    if (error != std::errc() || end != word.data() + word.size())
        return false;
    s.value = s.clamp(v);
    return true;
}
inline std::string to_file(const Setting& s, std::string_view) { return std::to_string(s.value); }
} // namespace number

namespace list {
inline std::string read(const Json& row, Setting& s)
{
    const Json& options = row["options"];
    if (!options.is(Type::Array) || options.items.size() < 2 || options.items.size() > kMaxOptions)
        return "options must be a list of 2 to " + std::to_string(kMaxOptions);
    for (const Json& o : options.items) {
        const Json& label = o.is(Type::Object) ? o["label"] : o;
        const Json& word = o.is(Type::Object) ? o["value"] : o;
        if (!words(label) || !words(word))
            return "every option must be text";
        s.options.push_back({label.text, word.text});
    }
    s.low = 1, s.high = static_cast<int>(s.options.size());
    const Json& normal = row["default"];
    if (!normal.whole() || s.clamp(normal.integer()) != normal.integer())
        return "default must be an option's place, from 1";
    s.normal = normal.integer();
    return "";
}
inline bool from_file(Setting& s, std::string_view word)
{
    s.own.clear();
    s.high = static_cast<int>(s.options.size());
    for (int i = 0; i < s.high; ++i)
        if (same(word, s.options[i].word)) {
            s.value = i + 1;
            return true;
        }
    if (word.empty())
        return false;
    s.own = word; // kept as one more option, so it is never lost
    s.value = ++s.high;
    return true;
}
inline std::string to_file(const Setting& s, std::string_view)
{
    return s.value <= static_cast<int>(s.options.size()) ? s.options[s.value - 1].word : s.own;
}
} // namespace list

inline const Rules RULES[] = {
    {"switch", on_off::read, on_off::from_json, on_off::to_json, on_off::from_file, on_off::to_file},
    {"number", number::read, number::from_json, number::to_json, number::from_file, number::to_file},
    {"list", list::read, number::from_json, number::to_json, list::from_file, list::to_file},
};
inline const Rules& rules(const Setting& s) { return RULES[static_cast<int>(s.kind)]; }

struct Mod {
    std::string id, name;
    std::string file, needs; // its own settings file; what must exist for the mod to be here
    std::vector<Setting> rows;
};

// A path inside the game folder that a declaration may name.
inline bool inside(const Json& j)
{
    const std::string& p = j.text;
    return words(j) && p.find("..") == std::string::npos && p.find(':') == std::string::npos && p[0] != '/' && p[0] != '\\';
}

// Reads a declaration. What is wrong with it, or "".
inline std::string read(const Json& j, Mod& mod)
{
    mod = {};
    if (!j.is(Type::Object))
        return "not a declaration";
    if (!plain(j["id"].text))
        return "id must be 1 to 48 letters, digits, _ or -";
    mod.id = j["id"].text;
    if (!j["version"].whole() || j["version"].integer() < 1)
        return "version is missing";
    if (j["version"].integer() > kVersion)
        return "made for a newer Mod Settings: update it";
    if (!words(j["name"]))
        return "name is missing or too long";
    mod.name = j["name"].text;
    if (const Json& file = j["file"]; !file.is(Type::Null)) {
        const std::string_view p = file.text;
        const auto dot = p.rfind('.');
        const std::string_view end = dot == p.npos ? "" : p.substr(dot);
        if (!inside(file) || !(same(end, ".txt") || same(end, ".ini") || same(end, ".cfg")))
            return "file must be a .txt, .ini or .cfg inside the game folder";
        mod.file = p;
    }
    if (const Json& needs = j["needs"]; !needs.is(Type::Null)) {
        if (!inside(needs))
            return "needs must be a file inside the game folder";
        mod.needs = needs.text;
    }
    const Json& rows = j["rows"];
    if (!rows.is(Type::Array) || rows.items.empty() || rows.items.size() > kMaxModSettings)
        return "rows must be a list of 1 to " + std::to_string(kMaxModSettings);
    for (size_t i = 0; i < rows.items.size(); ++i) {
        const Json& row = rows.items[i];
        std::string at = "row " + std::to_string(i + 1);
        Setting s;
        s.key = row["key"].text;
        if (!plain(s.key))
            return at + ": key must be 1 to 48 letters, digits, _ or -";
        at += " (" + s.key + ")";
        for (const Setting& other : mod.rows)
            if (other.key == s.key)
                return at + ": the key is used twice";
        if (!words(row["label"]))
            return at + ": label is missing or too long";
        s.label = row["label"].text;
        if (const Json& help = row["help"]; !help.is(Type::Null) && !(help.is(Type::String) && help.text.empty())) {
            if (!words(help))
                return at + ": help must be text of at most 255 letters";
            s.help = help.text;
        }
        if (const Json& restart = row["restart"]; !restart.is(Type::Null) && !restart.is(Type::Bool))
            return at + ": restart must be true or false";
        s.restart = row["restart"].flag;
        s.section = row["section"].text;
        s.name = row["name"].text.empty() ? s.key : row["name"].text;
        const auto kind = std::find_if(std::begin(RULES), std::end(RULES),
                                       [&](const Rules& r) { return row["kind"].text == r.name; });
        if (kind == std::end(RULES))
            return at + ": kind must be \"switch\", \"number\" or \"list\"";
        s.kind = static_cast<Kind>(kind - std::begin(RULES));
        if (const std::string wrong = kind->read(row, s); !wrong.empty())
            return at + ": " + wrong;
        s.value = s.normal;
        if (const auto known = kind->from_json(s, row["value"]))
            s.value = *known;
        mod.rows.push_back(std::move(s));
    }
    return "";
}

} // namespace settings
