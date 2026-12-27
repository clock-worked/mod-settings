// Text on the page. VISE draws Latin letters itself. Its font has no Korean, Japanese or Chinese ones, and
// Cyrillic in one thickness only, so those texts are drawn here with Windows' fonts, on a canvas of VISE that
// serves as a sheet of ready texts: a text is the whole sheet, clipped to its place.
// VISE has 16 canvases for all mods together. We take one when it is first needed, and at most kMostSheets.
#pragma once

#include "words.hpp"

#include <vise.h>
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace letters {

inline std::u32string points(std::string_view s) // broken UTF-8 gives wrong letters, nothing worse
{
    std::u32string out;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = s[i];
        const int more = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3;
        char32_t p = more == 0 ? c : c & (0x3F >> more);
        for (int k = 1; k <= more && i + k < s.size(); ++k)
            p = p << 6 | (s[i + k] & 0x3F);
        out += p;
        i += more + 1;
    }
    return out;
}
inline bool is_hangul(char32_t p) { return (p >= 0x1100 && p < 0x1200) || (p >= 0x3130 && p < 0x3190) || (p >= 0xAC00 && p < 0xD7B0); }
inline bool is_kana(char32_t p) { return p >= 0x3040 && p < 0x3100; }
inline bool is_wide(char32_t p) // written without spaces between words
{
    return ((p >= 0x2E80 && p < 0xA000) || (p >= 0xF900 && p < 0xFB00) || (p >= 0xFF00 && p < 0xFFF0) || p >= 0x20000) && !is_hangul(p);
}

class Letters {
public:
    words::Han han = words::Han::Simplified;

    void begin(const vise_draw_api_v1& d) // before a frame's texts
    {
        if (d.size < offsetof(vise_draw_api_v1, destroy_canvas) + sizeof d.destroy_canvas)
            able_ = false;
        if (full_ || lost_)
            clear(d);
        if (lost_ && ++misses_ > 5)
            able_ = false; // no canvas to be had: VISE's own letters from here on
        full_ = lost_ = false;
    }
    void end(const vise_draw_api_v1& d) // after them; VISE shows a canvas as it is at the end of the frame
    {
        bool good = !sheets_.empty() && !lost_;
        for (Sheet& sheet : sheets_)
            if (sheet.changed) {
                sheet.changed = false;
                good = d.update_canvas(d.ctx, sheet.id, sheet.pixels.data(), sheet.pixels.size(), 0) && good;
                lost_ = lost_ || !good;
            }
        if (good)
            misses_ = 0;
    }

    float measure(const vise_draw_api_v1& d, std::string_view s, float size, int weight)
    {
        if (const Text* const t = ours(s) ? find(s, size, weight) : nullptr)
            return t->w / t->scale;
        float w = 0, h = 0;
        d.measure_text_px(d.ctx, {s.data(), s.size()}, size, weight, &w, &h);
        return w;
    }
    void draw(const vise_draw_api_v1& d, float x, float y, std::string_view s, float size, int weight, float r, float g, float b,
              float a, int align)
    {
        Text* const t = ours(s) ? find(s, size, weight) : nullptr;
        if (!t)
            return d.draw_text_px(d.ctx, x, y, {s.data(), s.size()}, size, weight, r, g, b, a, align);
        if (full_ || lost_ || (t->sheet < 0 && !place(d, s, weight, *t)))
            return; // the next frame starts with an empty sheet
        const float w = t->w / t->scale, k = 1 / t->scale;
        x = std::round(align == VISE_TEXT_ALIGN_RIGHT ? x - w : align == VISE_TEXT_ALIGN_CENTER ? x - w / 2 : x);
        y = std::round(y - t->up);
        d.push_clip_rect(d.ctx, x - kEdge * k, y - kEdge * k, (t->w + 2 * kEdge) * k, (t->h + 2 * kEdge) * k);
        if (!d.draw_canvas(d.ctx, sheets_[t->sheet].id, x - t->x * k, y - t->y * k, kSide * k, kSide * k, r, g, b, a))
            lost_ = true;
        d.pop_clip_rect(d.ctx);
    }

    bool able() const { return able_; }
    // Whether these words can be drawn: there is a canvas, and Windows has the letters.
    bool can(std::string_view s) const
    {
        if (!foreign(s))
            return true;
        if (!able_)
            return !std::ranges::any_of(points(s), [](char32_t p) { return p >= 0x500 && !(p >= 0x2000 && p < 0x2070); });
        const Font font(face(s, VISE_TEXT_WEIGHT_REGULAR), 20, FW_NORMAL);
        const std::wstring w = wide(s);
        std::vector<WORD> glyphs(w.size());
        return GetGlyphIndicesW(font.dc, w.data(), static_cast<int>(w.size()), glyphs.data(), GGI_MARK_NONEXISTING_GLYPHS) != GDI_ERROR &&
               std::ranges::find(glyphs, WORD{0xFFFF}) == glyphs.end();
    }
    static bool foreign(std::string_view s) // has letters that VISE's sharp font lacks
    {
        return std::ranges::any_of(points(s), [](char32_t p) { return p >= 0x180 && !(p >= 0x2000 && p < 0x2070); });
    }

private:
    static constexpr int kSide = 1024, kEdge = 2;
    static constexpr size_t kMostSheets = 2;

    struct Text {
        int w = 0, h = 0;    // on the sheet
        float scale = 1;     // pixels of the sheet for one of the page
        float up = 0;        // how much higher it starts, being taller than asked for
        int sheet = -1, x = 0, y = 0;
    };
    struct Sheet {
        uint32_t id = 0;
        std::vector<uint8_t> pixels;
        bool changed = false;
        int x = 0, y = 0, row = 0; // where the next text goes
    };
    struct Font { // a device context with a font in it
        HDC dc = CreateCompatibleDC(nullptr);
        HFONT font;
        HGDIOBJ old;
        Font(const wchar_t* name, int pixels, int weight) // pixels: a line's height, as VISE's sizes are
            : font(CreateFontW(pixels, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, name)),
              old(SelectObject(dc, font))
        {
        }
        ~Font()
        {
            SelectObject(dc, old);
            DeleteObject(font);
            DeleteDC(dc);
        }
        Font(const Font&) = delete;
        Font& operator=(const Font&) = delete;
    };

    bool ours(std::string_view s) const
    {
        return able_ && foreign(s);
    }
    static std::wstring wide(std::string_view s)
    {
        std::wstring out(s.size(), 0);
        out.resize(MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), static_cast<int>(out.size())));
        return out;
    }
    const wchar_t* face(std::string_view s, int weight) const
    {
        const std::u32string p = points(s);
        if (std::ranges::any_of(p, is_hangul))
            return L"Malgun Gothic";
        if (std::ranges::any_of(p, is_kana))
            return L"Yu Gothic UI";
        if (std::ranges::any_of(p, is_wide))
            return han == words::Han::Japanese ? L"Yu Gothic UI" : han == words::Han::Traditional ? L"Microsoft JhengHei UI" : L"Microsoft YaHei UI";
        return weight == VISE_TEXT_WEIGHT_SEMIBOLD ? L"Segoe UI Semibold" : L"Segoe UI";
    }
    static int thickness(int weight) { return weight == VISE_TEXT_WEIGHT_REGULAR ? FW_NORMAL : weight == VISE_TEXT_WEIGHT_BOLD ? FW_BOLD : FW_SEMIBOLD; }

    // Drawn at twice the size and shown at half: small letters stay clear, and it is sharp on a 4K screen, where VISE's
    // units can be two pixels. Letters with many strokes also get a little more height than Latin ones.
    static constexpr float kScale = 2;
    static float grown(std::string_view s)
    {
        return std::ranges::any_of(points(s), [](char32_t p) { return is_wide(p) || is_hangul(p); }) ? 1.15f : 1.f;
    }

    Text* find(std::string_view s, float size, int weight)
    {
        const int height = std::max(1, static_cast<int>(std::round(size)));
        const auto [at, fresh] = texts_.try_emplace({std::string(s), height, weight});
        Text& t = at->second;
        if (fresh) {
            const std::wstring w = wide(s);
            t.scale = kScale, t.up = height * (grown(s) - 1) / 2;
            for (;;) {
                t.h = std::max(1, static_cast<int>(std::round(height * grown(s) * t.scale)));
                const Font font(face(s, weight), t.h, thickness(weight));
                SIZE box{};
                GetTextExtentPoint32W(font.dc, w.data(), static_cast<int>(w.size()), &box);
                t.w = std::max(1L, box.cx);
                if (t.w <= kSide - 2 * kEdge || t.h <= 4)
                    break;
                t.scale *= std::min(.95f, float(kSide - 2 * kEdge) / t.w); // too long for the sheet: smaller letters, stretched
            }
            t.w = std::min(t.w, kSide - 2 * kEdge);
        }
        return &t;
    }

    bool place(const vise_draw_api_v1& d, std::string_view s, int weight, Text& t)
    {
        const int w = t.w + 2 * kEdge, h = t.h + 2 * kEdge;
        Sheet* sheet = sheets_.empty() ? nullptr : &sheets_.back();
        if (sheet && sheet->x + w > kSide)
            sheet->x = 0, sheet->y += sheet->row, sheet->row = 0;
        if (!sheet || sheet->y + h > kSide) {
            if (sheets_.size() == kMostSheets) {
                full_ = true;
                return false;
            }
            const uint32_t id = d.create_canvas(d.ctx, kSide, kSide);
            if (!id) {
                (sheets_.empty() ? lost_ : full_) = true;
                return false;
            }
            sheet = &sheets_.emplace_back();
            sheet->id = id;
            sheet->pixels.assign(size_t{kSide} * kSide * 4, 0);
        }
        t.sheet = static_cast<int>(sheets_.size()) - 1, t.x = sheet->x + kEdge, t.y = sheet->y + kEdge;
        sheet->x += w, sheet->row = std::max(sheet->row, h);
        paint(s, weight, t, *sheet);
        sheet->changed = true;
        return true;
    }
    void paint(std::string_view s, int weight, const Text& t, Sheet& sheet) const // white, as solid as the letter covers
    {
        const Font font(face(s, weight), t.h, thickness(weight));
        BITMAPINFO info{};
        info.bmiHeader = {sizeof info.bmiHeader, t.w + 2 * kEdge, -(t.h + 2 * kEdge), 1, 32, BI_RGB, 0, 0, 0, 0, 0};
        void* bits = nullptr;
        const HBITMAP bitmap = CreateDIBSection(font.dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bitmap)
            return;
        const HGDIOBJ old = SelectObject(font.dc, bitmap);
        SetTextColor(font.dc, RGB(255, 255, 255));
        SetBkMode(font.dc, TRANSPARENT);
        const std::wstring w = wide(s);
        TextOutW(font.dc, kEdge, kEdge, w.data(), static_cast<int>(w.size()));
        GdiFlush();
        const int across = t.w + 2 * kEdge;
        for (int y = 0; y < t.h + 2 * kEdge; ++y)
            for (int x = 0; x < across; ++x) {
                uint8_t* const to = &sheet.pixels[(size_t(t.y - kEdge + y) * kSide + t.x - kEdge + x) * 4];
                to[0] = to[1] = to[2] = 255;
                to[3] = static_cast<const uint8_t*>(bits)[(size_t(y) * across + x) * 4 + 1];
            }
        SelectObject(font.dc, old);
        DeleteObject(bitmap);
    }
    void clear(const vise_draw_api_v1& d)
    {
        for (const Sheet& sheet : sheets_)
            d.destroy_canvas(d.ctx, sheet.id);
        sheets_.clear();
        texts_.clear();
    }

    std::map<std::tuple<std::string, int, int>, Text> texts_;
    std::vector<Sheet> sheets_;
    bool able_ = true, full_ = false, lost_ = false;
    int misses_ = 0;
};

} // namespace letters
