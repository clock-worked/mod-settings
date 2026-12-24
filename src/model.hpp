// What mods declare, kept apart from the game so it can be tested without it.
//
// A declaration is one JSON string (scripts/lib/mod_settings.luau makes it) of
// tab-separated lines:
//   mod     <id> <name>
//   switch  <key> <label> <help> <value> <default>
//   number  <key> <label> <help> <value> <default> <low> <high>
//   list    <key> <label> <help> <value> <default> <option>...
// A switch is 0 or 1; a list value is the option's place, from 1.
#pragma once

#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace model {

constexpr int kMaxMods = 30;     // tabs: 30 were paged through in game
constexpr int kMaxSettings = 512; // rows, all mods together
constexpr int kMaxOptions = 32;

enum class Kind { Switch, Number, List };

struct Setting {
    Kind kind{};
    std::string key, label, help;
    int value = 0, normal = 0, low = 0, high = 1;
    std::vector<std::string> options;
};

struct Mod {
    std::string id, name;
    std::vector<Setting> settings;
};

// The text of a JSON string. Only what our library's strings can hold.
inline bool unquote(std::string_view json, std::string& out)
{
    out.clear();
    if (json.size() < 2 || json.front() != '"' || json.back() != '"')
        return false;
    for (size_t i = 1; i + 1 < json.size(); ++i) {
        char c = json[i];
        if (c != '\\') {
            out += c;
            continue;
        }
        if (++i + 1 >= json.size())
            return false;
        c = json[i];
        if (c == 'n')
            out += '\n';
        else if (c == 't')
            out += '\t';
        else if (c == '"' || c == '\\' || c == '/')
            out += c;
        else if (c == 'u' && i + 5 < json.size()) {
            const unsigned long code = std::strtoul(std::string(json.substr(i + 1, 4)).c_str(), nullptr, 16);
            i += 4;
            if (code == '\t' || code == '\n')
                out += static_cast<char>(code);
            else if (code >= 0x20 && code < 0x80)
                out += static_cast<char>(code);
        } else
            return false;
    }
    return true;
}

inline bool plain_id(std::string_view s)
{
    if (s.empty() || s.size() > 48)
        return false;
    for (const char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
            return false;
    return true;
}

inline std::vector<std::string> split(std::string_view s, char at)
{
    std::vector<std::string> parts;
    for (;;) {
        const size_t end = s.find(at);
        parts.emplace_back(s.substr(0, end));
        if (end == std::string_view::npos)
            return parts;
        s.remove_prefix(end + 1);
    }
}

inline int clamp(const Setting& s, int v) { return v < s.low ? s.low : v > s.high ? s.high : v; }

// False leaves `mod` unusable; a line that is wrong rejects the whole mod.
inline bool parse(std::string_view text, Mod& mod)
{
    mod = {};
    for (const std::string& line : split(text, '\n')) {
        if (line.empty())
            continue;
        const auto f = split(line, '\t');
        if (mod.id.empty()) {
            if (f.size() != 3 || f[0] != "mod" || !plain_id(f[1]) || f[2].empty())
                return false;
            mod.id = f[1];
            mod.name = f[2];
            continue;
        }
        Setting s;
        if (f.size() < 6 || !plain_id(f[1]) || f[2].empty())
            return false;
        s.key = f[1];
        s.label = f[2];
        s.help = f[3];
        if (f[0] == "switch" && f.size() == 6) {
            s.kind = Kind::Switch;
        } else if (f[0] == "number" && f.size() == 8) {
            s.kind = Kind::Number;
            s.low = std::atoi(f[6].c_str());
            s.high = std::atoi(f[7].c_str());
            if (s.low >= s.high)
                return false;
        } else if (f[0] == "list" && f.size() >= 8 && f.size() <= 6 + kMaxOptions) {
            s.kind = Kind::List;
            s.options.assign(f.begin() + 6, f.end());
            s.low = 1;
            s.high = static_cast<int>(s.options.size());
        } else {
            return false;
        }
        s.value = clamp(s, std::atoi(f[4].c_str()));
        s.normal = clamp(s, std::atoi(f[5].c_str()));
        mod.settings.push_back(std::move(s));
    }
    return !mod.id.empty() && !mod.settings.empty();
}

} // namespace model
