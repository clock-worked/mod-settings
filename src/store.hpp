// Every setting of every mod: what it is, its value, and where that is saved. It knows
// nothing of the game, so tests run it as it is. Not thread-safe: the plugin locks.
//
// Values are saved the moment they change, in one of two places:
//   plugins/mod_settings/saved/<id>.json   for a mod that asks us for its values
//   the mod's own .txt or .ini             when its declaration names that file
#pragma once

#include "settings.hpp"

#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>

namespace settings {

namespace fs = std::filesystem;

inline fs::path utf8_path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }

inline bool read_file(const fs::path& path, std::string& to)
{
    std::error_code error;
    const auto size = fs::file_size(path, error);
    if (error || size > 256 * 1024)
        return false;
    std::ifstream in(path, std::ios::binary);
    to.assign(std::istreambuf_iterator<char>(in), {});
    return in.good() || in.eof();
}

// A new file beside the old one, then swapped: a crash leaves one or the other, whole.
inline bool write_file(const fs::path& path, const std::string& text)
{
    std::error_code error;
    fs::path fresh = path;
    fresh += ".new";
    {
        std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
        out << text;
        out.close();
        if (!out) {
            fs::remove(fresh, error);
            return false;
        }
    }
    fs::rename(fresh, path, error);
    if (!error)
        return true;
    fs::remove(fresh, error);
    return false;
}

// Where the value of "name = value" is. The last such line counts. "#" and ";" start a comment.
inline bool find_line(std::string_view text, std::string_view section, std::string_view name, size_t& from, size_t& to)
{
    const auto trim = [&](size_t& a, size_t& z) {
        while (a < z && (text[a] == ' ' || text[a] == '\t'))
            ++a;
        while (z > a && (text[z - 1] == ' ' || text[z - 1] == '\t' || text[z - 1] == '\r'))
            --z;
    };
    bool found = false;
    std::string_view in;
    for (size_t line = 0; line < text.size();) {
        size_t end = std::min(text.find('\n', line), text.size());
        const size_t next = end + 1;
        size_t a = line, z = end;
        line = next;
        trim(a, z);
        if (a == z || text[a] == '#' || text[a] == ';')
            continue;
        if (text[a] == '[') {
            const size_t close = text.find(']', a);
            in = close < z ? text.substr(a + 1, close - a - 1) : std::string_view();
            continue;
        }
        const size_t equals = text.find('=', a);
        if (equals >= z || !same(in, section))
            continue;
        size_t b = equals;
        size_t start = a;
        trim(start, b);
        if (!same(text.substr(start, b - start), name))
            continue;
        a = equals + 1;
        z = std::min(z, text.find_first_of("#;", a));
        trim(a, z);
        from = a, to = z, found = true;
    }
    return found;
}

class Store {
public:
    struct Slot {
        int mod = -1; // -1: free
        Setting s;
    };
    struct Answer {
        std::string id, why; // why it was refused, "" when it was not
    };
    using Log = std::function<void(const std::string&)>;

    Store(fs::path game, Log log) : game_(std::move(game)), log_(std::move(log)) {}

    // A mod says what it has. Saying it again replaces what it said before.
    Answer declare(std::string_view text)
    {
        Json j;
        if (text.size() > 256 * 1024 || !Json::parse(text, j))
            return {"", "not valid JSON"};
        Mod mod;
        std::string why = read(j, mod);
        const std::string id = mod.id; // place() takes the rest of it
        if (why.empty())
            why = place(mod);
        return {id, why};
    }

    // Declarations that come as files, for mods that do not talk to us.
    void declare_files()
    {
        std::error_code error;
        std::vector<fs::path> files;
        for (const auto& entry : fs::directory_iterator(folder(), error))
            if (entry.path().extension() == ".json")
                files.push_back(entry.path());
        std::sort(files.begin(), files.end());
        for (const auto& path : files) {
            const auto name = path.filename().u8string();
            const std::string shown(name.begin(), name.end());
            std::string text;
            if (!read_file(path, text)) {
                log_(shown + " could not be read");
                continue;
            }
            const Answer answer = declare(text);
            if (!answer.why.empty())
                log_(shown + ": " + answer.why);
        }
    }

    void remove(std::string_view id)
    {
        const int m = find(id);
        if (m < 0)
            return;
        for (Slot& slot : slots_)
            if (slot.mod == m)
                slot = {};
        mods_[m] = {};
    }

    const Mod& mod(int m) const { return mods_[m]; } // a free one has no id
    const Slot& at(int i) const { return slots_[i]; }
    int count() const
    {
        return static_cast<int>(std::count_if(std::begin(mods_), std::end(mods_), [](const Mod& m) { return !m.id.empty(); }));
    }
    int find(std::string_view id) const
    {
        for (int m = 0; m < kMaxMods; ++m)
            if (!id.empty() && mods_[m].id == id)
                return m;
        return -1;
    }

    // The player's new value for a slot. True when it was taken; it is saved by then.
    // sure: the player has seen the warning, if there is one.
    bool change(int i, int v, bool sure = false)
    {
        Slot& slot = slots_[i];
        if (slot.mod < 0)
            return false;
        v = slot.s.clamp(v);
        if (v == slot.s.value || (!sure && v < slot.s.lowest()))
            return false;
        const int old = slot.s.value;
        slot.s.value = v;
        if (save(slot.mod, slot.s))
            return true;
        if (!mods_[slot.mod].file.empty())
            slot.s.value = old; // the file is the only one who counts
        return mods_[slot.mod].file.empty();
    }

    // The mod's own new value.
    bool set(std::string_view id, std::string_view key, const Json& value)
    {
        const int m = find(id);
        for (int i = 0; m >= 0 && i < kMaxSettings; ++i)
            if (slots_[i].mod == m && slots_[i].s.key == key) {
                const auto v = rules(slots_[i].s).from_json(slots_[i].s, value);
                if (!v)
                    return false;
                const bool taken = change(i, *v, true);
                slots_[i].s.start = slots_[i].s.value; // the mod uses this one now
                return taken;
            }
        return false;
    }

    Json value(int i) const { return rules(slots_[i].s).to_json(slots_[i].s.value); }
    Json values(std::string_view id) const
    {
        Json all = Json::object();
        const int m = find(id);
        for (int i = 0; m >= 0 && i < kMaxSettings; ++i)
            if (slots_[i].mod == m)
                all.put(slots_[i].s.key, value(i));
        return all;
    }

    // Reads the mods' own files again: they may have been edited by hand.
    void refresh()
    {
        for (int m = 0; m < kMaxMods; ++m)
            if (!mods_[m].file.empty())
                from_file(m);
    }

private:
    fs::path folder() const { return game_ / "plugins" / "mod_settings"; }
    fs::path saved(const std::string& id) const { return folder() / "saved" / (id + ".json"); }

    std::string place(Mod& mod)
    {
        std::error_code error;
        if (!mod.needs.empty() && !fs::exists(game_ / utf8_path(mod.needs), error))
            return "its mod is not installed";
        std::string text;
        if (!mod.file.empty() && !read_file(game_ / utf8_path(mod.file), text))
            return mod.file + " could not be read";
        int m = find(mod.id);
        if (m >= 0 && mods_[m].name != mod.name)
            return "the id is taken by " + mods_[m].name;
        int room = 0;
        for (const Slot& slot : slots_)
            room += slot.mod < 0 || slot.mod == m;
        if (room < static_cast<int>(mod.rows.size()))
            return "no room: " + std::to_string(kMaxSettings) + " rows at most, all mods together";
        if (m >= 0)
            remove(mod.id);
        else
            for (m = 0; m < kMaxMods && !mods_[m].id.empty(); ++m) {
            }
        if (m == kMaxMods)
            return "no room: " + std::to_string(kMaxMods) + " mods at most";

        Json known;
        if (mod.file.empty() && read_file(saved(mod.id), text) && !Json::parse(text, known))
            log_(mod.id + ": its saved values could not be read");
        size_t next = 0;
        for (int i = 0; i < kMaxSettings && next < mod.rows.size(); ++i)
            if (slots_[i].mod < 0) {
                slots_[i] = {m, std::move(mod.rows[next++])};
                Setting& s = slots_[i].s;
                if (const auto v = rules(s).from_json(s, known[s.key]))
                    s.value = *v;
            }
        mod.rows.clear();
        mods_[m] = std::move(mod);
        if (!mods_[m].file.empty())
            from_file(m);
        for (Slot& slot : slots_)
            if (slot.mod == m)
                slot.s.start = slot.s.value;
        return "";
    }

    void from_file(int m)
    {
        std::string text;
        const bool readable = read_file(game_ / utf8_path(mods_[m].file), text);
        for (Slot& slot : slots_) {
            if (slot.mod != m)
                continue;
            size_t a = 0, z = 0;
            const bool was = slot.s.shown;
            slot.s.shown = readable && find_line(text, slot.s.section, slot.s.name, a, z) &&
                           rules(slot.s).from_file(slot.s, std::string_view(text).substr(a, z - a));
            if (was && !slot.s.shown)
                log_(mods_[m].file + " has no usable line " + slot.s.name + "=");
        }
    }

    bool save(int m, const Setting& changed)
    {
        const Mod& mod = mods_[m];
        std::error_code error;
        std::string text;
        if (mod.file.empty()) {
            Json all;
            if (!read_file(saved(mod.id), text) || !Json::parse(text, all) || !all.is(Type::Object))
                all = Json::object(); // keys the mod no longer has are kept
            for (const auto& [key, value] : values(mod.id).fields)
                all.put(key, value);
            fs::create_directories(saved(mod.id).parent_path(), error);
            if (write_file(saved(mod.id), all.dump()))
                return true;
            log_(mod.id + ": the new value could not be saved");
            return false;
        }
        const fs::path path = game_ / utf8_path(mod.file);
        size_t a = 0, z = 0;
        bool good = read_file(path, text) && find_line(text, changed.section, changed.name, a, z);
        if (good) {
            fs::path first = path; // the player's own file, kept once
            first += ".before-mod-settings";
            if (!fs::exists(first, error))
                good = fs::copy_file(path, first, error);
        }
        if (good) {
            text.replace(a, z - a, rules(changed).to_file(changed, std::string_view(text).substr(a, z - a)));
            good = write_file(path, text);
        }
        if (!good)
            log_(mod.file + " could not be changed");
        return good;
    }

    fs::path game_;
    Log log_;
    Mod mods_[kMaxMods];
    Slot slots_[kMaxSettings];
};

} // namespace settings
