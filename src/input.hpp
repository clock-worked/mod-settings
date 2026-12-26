// The keyboard, the mouse and the controllers, read while a page is open. The game does
// not hand its input to plugins; VISE's own pages read it the same way, and the reading
// of controllers follows VISE's (MIT, see THIRD-PARTY.txt).
#pragma once

#include "page.hpp"

#include <windows.h>
#include <xinput.h>

namespace input {

using page::Pad;
using u32 = page::u32;

template <class F> F function(HMODULE from, const char* name) { return reinterpret_cast<F>(GetProcAddress(from, name)); }

inline u32 directions(int x, int y) // y: down is positive
{
    constexpr int far_enough = 14000;
    return (y < -far_enough ? page::UP : 0u) | (y > far_enough ? page::DOWN : 0u) | (x < -far_enough ? page::LEFT : 0u) |
           (x > far_enough ? page::RIGHT : 0u);
}

inline void xinput(page::Input& in)
{
    static const HMODULE dll = [] {
        const HMODULE loaded = GetModuleHandleW(L"xinput1_4.dll");
        return loaded ? loaded : LoadLibraryExW(L"xinput1_4.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    }();
    static const auto read = dll ? function<DWORD(WINAPI*)(DWORD, XINPUT_STATE*)>(dll, "XInputGetState") : nullptr;
    static ULONGLONG next[XUSER_MAX_COUNT]{}; // asking for a controller that is not there is slow
    for (DWORD i = 0; read && i < XUSER_MAX_COUNT; ++i) {
        const ULONGLONG now = GetTickCount64();
        if (now < next[i])
            continue;
        XINPUT_STATE state{};
        if (read(i, &state) != ERROR_SUCCESS) {
            next[i] = now + 2000;
            continue;
        }
        const auto& pad = state.Gamepad;
        const auto down = [&](WORD button, u32 as) { return pad.wButtons & button ? as : 0u; };
        in.kind = Pad::Xbox;
        in.pad |= directions(pad.sThumbLX, -pad.sThumbLY) | down(XINPUT_GAMEPAD_DPAD_UP, page::UP) |
                  down(XINPUT_GAMEPAD_DPAD_DOWN, page::DOWN) | down(XINPUT_GAMEPAD_DPAD_LEFT, page::LEFT) |
                  down(XINPUT_GAMEPAD_DPAD_RIGHT, page::RIGHT) | down(XINPUT_GAMEPAD_A, page::ACCEPT) |
                  down(XINPUT_GAMEPAD_B, page::BACK);
    }
}

// Other controllers, through the SDL the game runs on. One the game has open is only looked at.
inline void sdl(page::Input& in)
{
    const HMODULE dll = GetModuleHandleW(L"SDL3.dll");
    if (!dll)
        return;
    static const auto list = function<uint32_t* (*)(int*)>(dll, "SDL_GetGamepads");
    static const auto find = function<void* (*)(uint32_t)>(dll, "SDL_GetGamepadFromID");
    static const auto open = function<void* (*)(uint32_t)>(dll, "SDL_OpenGamepad");
    static const auto close = function<void (*)(void*)>(dll, "SDL_CloseGamepad");
    static const auto button = function<bool (*)(void*, int)>(dll, "SDL_GetGamepadButton");
    static const auto axis = function<int16_t (*)(void*, int)>(dll, "SDL_GetGamepadAxis");
    static const auto type = function<int (*)(void*)>(dll, "SDL_GetGamepadType");
    static const auto release = function<void (*)(void*)>(dll, "SDL_free");
    if (!list || !find || !open || !close || !button || !axis || !type || !release)
        return;
    int count = 0;
    uint32_t* const ids = list(&count);
    for (int i = 0; ids && i < count; ++i) {
        void* pad = find(ids[i]);
        const bool ours = !pad;
        if (ours && !(pad = open(ids[i])))
            continue;
        const u32 before = in.pad;
        in.pad |= directions(axis(pad, 0), axis(pad, 1));
        constexpr u32 as[][2] = {{0, page::ACCEPT}, {1, page::BACK}, {11, page::UP}, {12, page::DOWN}, {13, page::LEFT}, {14, page::RIGHT}};
        for (const auto& [number, what] : as)
            if (button(pad, static_cast<int>(number)))
                in.pad |= what;
        const int t = type(pad); // 4 to 6: PlayStation, 7 to 10: Nintendo
        const Pad kind = t >= 4 && t <= 6 ? Pad::PlayStation : t >= 7 && t <= 10 ? Pad::Nintendo : Pad::Xbox;
        if (in.kind == Pad::None || (kind != Pad::Xbox && in.pad != before))
            in.kind = kind;
        if (ours)
            close(pad);
    }
    if (ids)
        release(ids);
}

inline page::Input read(const vise_draw_api_v1& d)
{
    page::Input in;
    const HWND window = GetForegroundWindow();
    DWORD process = 0;
    if (!window || !GetWindowThreadProcessId(window, &process) || process != GetCurrentProcessId())
        return in;
    xinput(in);
    sdl(in);
    constexpr struct {
        int key;
        u32 as;
    } keys[] = {{VK_UP, page::UP},       {'W', page::UP},        {VK_DOWN, page::DOWN},   {'S', page::DOWN},
                {VK_LEFT, page::LEFT},   {'A', page::LEFT},      {VK_RIGHT, page::RIGHT}, {'D', page::RIGHT},
                {VK_RETURN, page::ACCEPT}, {VK_SPACE, page::ACCEPT}, {VK_ESCAPE, page::BACK}, {VK_BACK, page::BACK},
                {VK_RBUTTON, page::BACK}, {VK_LBUTTON, page::CLICK}};
    for (const auto& k : keys)
        if (GetAsyncKeyState(k.key) & 0x8000)
            in.keys |= k.as;
    POINT p{};
    RECT r{};
    if (GetCursorPos(&p) && ScreenToClient(window, &p) && GetClientRect(window, &r) && r.right > 0 && r.bottom > 0) {
        in.x = static_cast<float>(p.x) * d.viewport_width / static_cast<float>(r.right);
        in.y = static_cast<float>(p.y) * d.viewport_height / static_cast<float>(r.bottom);
    }
    return in;
}

} // namespace input
