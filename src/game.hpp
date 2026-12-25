// What every part of the plugin needs from the game: its memory, its functions, and
// numbers for our words. Game 1.0.2.1 only.
#pragma once

#include <vise.hpp>
#include <vise/game_ui.hpp>

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>

#include "sites.hpp"

namespace {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;

vise::Host g_host{nullptr};
u64 g_game = 0;
std::recursive_mutex g_lock; // the menu and the scripts run on different threads

void say(const char* format, ...)
{
    char line[400] = "mod-settings: ";
    va_list args;
    va_start(args, format);
    vsnprintf(line + 14, sizeof line - 14, format, args);
    va_end(args);
    g_host.log(VISE_LOG_INFO, line);
}

bool peek(u64 from, void* to, size_t n)
{
    SIZE_T read = 0;
    return from && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(from), to, n, &read) && read == n;
}
template <class T> T get(u64 from)
{
    T value{};
    peek(from, &value, sizeof value);
    return value;
}
template <class F> F fn(int site) { return reinterpret_cast<F>(g_game + SITE[site].rva); }

// ---- words. VISE gives each a number the game then uses like its own. It has 1024 of
// them for all mods together, and only gives them out on the script thread.
struct Word {
    u32 id = 0;
    bool refused = false;
};
std::unordered_map<std::string, Word> g_words;

void want(const std::string& words)
{
    if (!words.empty())
        g_words.try_emplace(words);
}
u32 number_of(const std::string& words) // 0: none, or not yet
{
    const auto it = g_words.find(words);
    return it == g_words.end() ? 0 : it->second.id;
}
void fetch_words(const vise_gameui_api_v1& ui)
{
    int refused = 0;
    for (auto& [words, word] : g_words) {
        if (word.id || word.refused)
            continue;
        const auto status = ui.text_key(ui.ctx, words.c_str(), &word.id);
        if (status == VISE_OK)
            continue;
        word.id = 0;
        if (status != VISE_ERR_OUT_OF_MEMORY && status != VISE_ERR_INVALID_ARG)
            return; // not yet
        word.refused = true;
        ++refused;
    }
    if (refused)
        say("%d text(s) got no number from VISE: their rows stay hidden", refused);
}

} // namespace
