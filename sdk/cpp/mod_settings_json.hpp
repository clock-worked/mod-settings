// Mod Settings 1.1.0. MIT License, Copyright (c) 2026 Chadwick2332.
// A small JSON reader and writer for mod_settings.hpp and the Mod Settings plugin.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mod_settings {

class Json {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };
    Type type = Type::Null;
    bool flag = false;
    double number = 0;
    std::string text;
    std::vector<Json> items;
    std::vector<std::pair<std::string, Json>> fields;

    Json() = default;
    Json(bool v) : type(Type::Bool), flag(v) {}
    Json(int v) : type(Type::Number), number(v) {}
    Json(std::string v) : type(Type::String), text(std::move(v)) {}
    Json(const char* v) : type(Type::String), text(v) {}
    static Json array() { return of(Type::Array); }
    static Json object() { return of(Type::Object); }

    bool is(Type t) const { return type == t; }
    bool whole() const { return type == Type::Number && std::abs(number) <= 1e9 && number == std::floor(number); }
    int integer() const { return whole() ? static_cast<int>(number) : 0; }

    // A field of an object; a null when it is not there.
    const Json& operator[](std::string_view name) const
    {
        static const Json none;
        for (const auto& [key, value] : fields)
            if (key == name)
                return value;
        return none;
    }
    Json& put(std::string_view name, Json value)
    {
        for (auto& [key, old] : fields)
            if (key == name) {
                old = std::move(value);
                return *this;
            }
        fields.emplace_back(std::string(name), std::move(value));
        return *this;
    }

    static bool parse(std::string_view from, Json& to)
    {
        if (from.starts_with("\xEF\xBB\xBF")) // what Notepad may put first
            from.remove_prefix(3);
        Reader r{from};
        to = {};
        if (!r.value(to, 0))
            return false;
        r.space();
        return r.at == from.size();
    }

    std::string dump() const
    {
        std::string out;
        write(out);
        return out;
    }

private:
    static Json of(Type t)
    {
        Json j;
        j.type = t;
        return j;
    }

    static void quote(std::string& out, std::string_view s)
    {
        out += '"';
        for (const char c : s) {
            if (c == '"' || c == '\\') {
                out += '\\';
                out += c;
            } else if (static_cast<unsigned char>(c) < 0x20) {
                char code[8];
                std::snprintf(code, sizeof code, "\\u%04x", c);
                out += code;
            } else {
                out += c;
            }
        }
        out += '"';
    }

    void write(std::string& out) const
    {
        switch (type) {
        case Type::Null: out += "null"; break;
        case Type::Bool: out += flag ? "true" : "false"; break;
        case Type::String: quote(out, text); break;
        case Type::Number: {
            char digits[40];
            std::snprintf(digits, sizeof digits, "%.15g", number);
            out += digits;
            break;
        }
        case Type::Array:
            out += '[';
            for (size_t i = 0; i < items.size(); ++i) {
                if (i)
                    out += ',';
                items[i].write(out);
            }
            out += ']';
            break;
        case Type::Object:
            out += '{';
            for (size_t i = 0; i < fields.size(); ++i) {
                if (i)
                    out += ',';
                quote(out, fields[i].first);
                out += ':';
                fields[i].second.write(out);
            }
            out += '}';
            break;
        }
    }

    struct Reader {
        std::string_view s;
        size_t at = 0;

        void space()
        {
            while (at < s.size() && (s[at] == ' ' || s[at] == '\t' || s[at] == '\r' || s[at] == '\n'))
                ++at;
        }
        bool take(char c)
        {
            space();
            if (at >= s.size() || s[at] != c)
                return false;
            ++at;
            return true;
        }
        bool word(std::string_view w)
        {
            if (s.substr(at, w.size()) != w)
                return false;
            at += w.size();
            return true;
        }
        bool hex(uint32_t& code)
        {
            code = 0;
            if (at + 4 > s.size())
                return false;
            for (int i = 0; i < 4; ++i) {
                const char c = s[at++];
                const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
                            : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
                if (v < 0)
                    return false;
                code = code * 16 + static_cast<uint32_t>(v);
            }
            return true;
        }
        static void utf8(std::string& out, uint32_t c)
        {
            const auto add = [&](uint32_t b) { out += static_cast<char>(b); };
            if (c < 0x80) {
                add(c);
            } else if (c < 0x800) {
                add(0xC0 | c >> 6), add(0x80 | (c & 0x3F));
            } else if (c < 0x10000) {
                add(0xE0 | c >> 12), add(0x80 | (c >> 6 & 0x3F)), add(0x80 | (c & 0x3F));
            } else {
                add(0xF0 | c >> 18), add(0x80 | (c >> 12 & 0x3F)), add(0x80 | (c >> 6 & 0x3F)), add(0x80 | (c & 0x3F));
            }
        }
        bool string(std::string& out)
        {
            out.clear();
            if (!take('"'))
                return false;
            while (at < s.size()) {
                const char c = s[at++];
                if (c == '"')
                    return true;
                if (c != '\\') {
                    out += c;
                    continue;
                }
                if (at >= s.size())
                    return false;
                const char e = s[at++];
                uint32_t code = 0, low = 0;
                switch (e) {
                case 'n': out += '\n'; break;
                case 't': out += '\t'; break;
                case 'r': out += '\r'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case '"': case '\\': case '/': out += e; break;
                case 'u':
                    if (!hex(code))
                        return false;
                    if (code >= 0xD800 && code < 0xDC00) {
                        if (!word("\\u") || !hex(low) || low < 0xDC00 || low > 0xDFFF)
                            return false;
                        code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                    }
                    utf8(out, code);
                    break;
                default: return false;
                }
            }
            return false;
        }
        bool value(Json& to, int depth)
        {
            space();
            if (at >= s.size() || depth > 16)
                return false;
            const char c = s[at];
            if (c == '"') {
                to.type = Type::String;
                return string(to.text);
            }
            if (c == '{') {
                ++at;
                to.type = Type::Object;
                if (take('}'))
                    return true;
                do {
                    std::string key;
                    Json item;
                    if (!string(key) || !take(':') || !value(item, depth + 1))
                        return false;
                    to.put(key, std::move(item));
                } while (take(','));
                return take('}');
            }
            if (c == '[') {
                ++at;
                to.type = Type::Array;
                if (take(']'))
                    return true;
                do {
                    to.items.emplace_back();
                    if (!value(to.items.back(), depth + 1))
                        return false;
                } while (take(','));
                return take(']');
            }
            if (word("true")) {
                to = Json(true);
                return true;
            }
            if (word("false")) {
                to = Json(false);
                return true;
            }
            if (word("null"))
                return true;
            const size_t from = at;
            while (at < s.size() && std::string_view("+-.0123456789eE").find(s[at]) != std::string_view::npos)
                ++at;
            const std::string digits(s.substr(from, at - from));
            char* end = nullptr;
            to.number = std::strtod(digits.c_str(), &end);
            to.type = Type::Number;
            return !digits.empty() && end == digits.c_str() + digits.size() && std::isfinite(to.number);
        }
    };
};

} // namespace mod_settings
