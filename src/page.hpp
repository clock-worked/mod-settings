// The page of one mod: its settings, what the player does with them, and how it looks.
// It draws with VISE's drawing table and is told the buttons and the time, so tests run
// it without the game. The look follows VISE's own settings page (MIT, see THIRD-PARTY.txt),
// because both open from the same list.
#pragma once

#include "letters.hpp"
#include "store.hpp"
#include "words.hpp"

#include <vise.h>

#include <array>
#include <cmath>

namespace page {

using u32 = uint32_t;
using u64 = uint64_t;

enum Button : u32 { UP = 1, DOWN = 2, LEFT = 4, RIGHT = 8, ACCEPT = 16, BACK = 32, CLICK = 64 };
enum class Pad { None, Xbox, PlayStation, Nintendo };

struct Input {
    u32 keys = 0, pad = 0;     // Buttons held now
    Pad kind = Pad::None;      // the controller that is connected
    float x = -1, y = -1;      // the mouse, in the units of the drawing table
    int wheel = 0;             // rows to go down
};

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    bool has(const Input& in) const { return in.x >= x && in.x < x + w && in.y >= y && in.y < y + h; }
};

struct Layout {
    float w, h, s, left, width, right, top, row, about, about_w;
    Layout(float vw, float vh) : w(vw), h(vh), s(std::min(vh / 1080, vw / 1500))
    {
        left = std::round(w * .022f), right = std::round(w * .978f);
        width = std::round(w * .52f);
        top = std::round(136 * s), row = std::round(56 * s);
        about = left + width + 58 * s, about_w = std::max(100.f, right - about - 24 * s);
    }
    int rows() const { return std::max(1, static_cast<int>((h - 110 * s - top) / row)); }
    Rect at(int line) const { return {left, top + line * row, width, row}; }
    Rect track(int line) const // of a number
    {
        return {left + width * .5f, top + line * row, width * .5f - 100 * s, row};
    }
    Rect box() const { return {std::round(w / 2 - 450 * s), std::round(h / 2 - 215 * s), 900 * s, 430 * s}; } // a question
    Rect button(int b) const { return {box().x + (40 + b * 280) * s, box().y + 340 * s, 260 * s, 54 * s}; }
};

class Page {
public:
    using Told = void (*)(int slot); // the player changed it, and it is saved
    using Quit = void (*)();         // close the game

    Page(settings::Store& store, Told told, Quit quit) : store_(store), told_(told), quit_(quit) {}

    bool open() const { return mod_ >= 0; }

    void speak(const words::Words& w) // the language, from the next frame on
    {
        wanted_ = &w;
        letters_.han = w.han;
    }
    int mod() const { return mod_; }

    void show(int mod)
    {
        mod_ = mod;
        chosen_ = first_ = 0;
        waiting_ = dragged_ = asked_ = -1;
        risky_.clear();
        way_ = 0, sure_ = 0;
        started_ = closing_ = failed_ = quitting_ = false;
        id_ = store_.mod(mod).id;
        store_.refresh(); // the player may have edited a file
    }

    void leave() // saves what is not saved yet, but nothing that needs a yes
    {
        keep();
        asked_ = -1;
        risky_.clear();
        mod_ = -1;
    }

    // One frame. False: the player is done, and the buttons that said so are up again.
    bool frame(const Input& in, const vise_draw_api_v1& d, u64 now)
    {
        if (!open() || store_.mod(mod_).id != id_)
            return false;
        list();
        std::erase_if(risky_, [&](const Risky& x) { return store_.at(x.slot).mod != mod_; });
        if (asked_ >= 0 && store_.at(asked_).mod != mod_)
            asked_ = -1;
        const Layout l(d.viewport_width, d.viewport_height);
        const u32 held = in.keys | in.pad;
        if (!started_) {
            started_ = true;
            opened_ = now, was_ = held, x_ = in.x, y_ = in.y;
            pad_ = in.kind != Pad::None && (in.pad || !in.keys);
        }
        const u32 pressed = held & ~std::exchange(was_, held);
        const bool moved = in.x != x_ || in.y != y_;
        x_ = in.x, y_ = in.y;
        if (in.pad)
            pad_ = true;
        else if ((pressed & in.keys) || moved || in.wheel)
            pad_ = false;
        if (closing_ && !(held & (BACK | ACCEPT | CLICK)))
            return false;
        if (asked_ >= 0)
            answer(in, held, pressed, moved, l);
        else if (!closing_ && !quitting_)
            act(in, held, pressed, moved, l, now);
        if (waiting_ >= 0 && now - changed_ >= kSettleMs)
            keep();
        letters_.begin(d);
        if (checked_ != wanted_ || able_ != letters_.able())
            checked_ = wanted_, able_ = letters_.able(),
            w_ = letters_.can(std::string(wanted_->reset) + wanted_->back + wanted_->automatic) ? wanted_ : &words::kEnglish;
        paint(d, l, pad_ ? in.kind : Pad::None, std::min(1.f, static_cast<float>(now - opened_ + 20) / 140));
        letters_.end(d);
        return true;
    }

    int chosen() const { return chosen_; } // for tests: the row, the number of rows, a row's value
    int count() const { return count_; }
    int value(int k) const
    {
        if (waiting_ == rows_[k])
            return next_;
        const Risky* const x = unsaved(k);
        return x ? x->value : store_.at(rows_[k]).s.value;
    }
    bool asking() const { return asked_ >= 0; }

private:
    static constexpr u64 kSettleMs = 400, kRepeatMs = 320, kStepMs = 70, kFastMs = 1500, kSureMs = 4000;

    const settings::Setting& at(int k) const { return store_.at(rows_[k]).s; }
    bool on_reset() const { return count_ && chosen_ == count_; } // the last line

    void list()
    {
        count_ = 0;
        for (int i = 0; i < settings::kMaxSettings && count_ < settings::kMaxModSettings; ++i)
            if (store_.at(i).mod == mod_ && store_.at(i).s.shown)
                rows_[count_++] = i;
        chosen_ = std::clamp(chosen_, 0, count_);
    }

    struct Risky { // a number lowered so far that it needs a yes: asked when the player leaves
        int slot, value;
    };
    const Risky* unsaved(int k) const
    {
        const auto x = std::find_if(risky_.begin(), risky_.end(), [&](const Risky& y) { return y.slot == rows_[k]; });
        return x == risky_.end() ? nullptr : &*x;
    }

    // A value being changed is saved once it rests, not at every step of a slider.
    void propose(int k, int v, u64 now)
    {
        const settings::Setting& s = at(k);
        if (waiting_ != rows_[k])
            keep();
        v = s.clamp(v);
        if (v == value(k))
            return;
        waiting_ = rows_[k], next_ = v, changed_ = now, failed_ = false;
        if (s.kind == settings::Kind::Switch)
            keep();
    }
    void keep()
    {
        const int i = std::exchange(waiting_, -1);
        if (i < 0 || store_.at(i).mod != mod_)
            return;
        std::erase_if(risky_, [&](const Risky& x) { return x.slot == i; });
        if (next_ < store_.at(i).s.lowest())
            risky_.push_back({i, next_});
        else if (next_ != store_.at(i).s.value)
            save(i, next_, false);
    }
    void save(int i, int v, bool sure)
    {
        if (store_.change(i, v, sure))
            told_(i);
        else
            failed_ = true;
    }

    // The question for a lowered number, when the player leaves the page. Quitting is a choice
    // only when the mod needs a restart. Back returns to the page, with nothing decided.
    enum Pick { QUIT, LATER, CANCEL };
    int first_pick() const { return store_.at(asked_).s.restart ? QUIT : LATER; }
    bool ask() // false: nothing to ask
    {
        std::erase_if(risky_, [&](const Risky& x) { return x.value >= store_.at(x.slot).s.lowest(); }); // the mod changed it
        if (risky_.empty())
            return false;
        asked_ = risky_.front().slot, pick_ = CANCEL;
        for (int k = 0; k < count_; ++k)
            if (rows_[k] == asked_)
                chosen_ = k;
        return true;
    }
    void answer(const Input& in, u32 held, u32 pressed, bool moved, const Layout& l)
    {
        way_ = held & (UP | DOWN | LEFT | RIGHT);
        if (pressed & BACK) {
            asked_ = -1;
            quitting_ = false;
            return;
        }
        if (pressed & (LEFT | UP))
            pick_ = std::max(pick_ - 1, first_pick());
        if (pressed & (RIGHT | DOWN))
            pick_ = std::min<int>(pick_ + 1, CANCEL);
        int under = -1;
        for (int b = first_pick(); b <= CANCEL; ++b)
            if (l.button(b).has(in))
                under = b;
        const bool click = (pressed & CLICK) && under >= 0;
        if ((moved || click) && under >= 0)
            pick_ = under;
        if (!(pressed & ACCEPT) && !click)
            return;
        asked_ = -1;
        const Risky x = risky_.front();
        risky_.erase(risky_.begin());
        if (pick_ != CANCEL) {
            failed_ = false;
            save(x.slot, x.value, true);
            quitting_ = !failed_ && (quitting_ || pick_ == QUIT);
            if (failed_)
                return; // the page says so
        }
        if (ask())
            return;
        if (quitting_)
            quit_();
        else
            closing_ = true;
    }

    void step(int k, int by, bool fast, u64 now)
    {
        const settings::Setting& s = at(k);
        if (s.kind == settings::Kind::Switch)
            return propose(k, by > 0, now);
        int v = value(k);
        if (s.kind == settings::Kind::List)
            v = by > 0 ? (v >= s.high ? s.low : v + 1) : (v <= s.low ? s.high : v - 1);
        else
            v = static_cast<int>(std::clamp<long long>(
                v + by * (fast ? std::max(1ll, (0ll + s.high - s.low) / 40) : 1ll), s.low, s.high));
        propose(k, v, now);
    }

    void reset(u64 now)
    {
        if (!sure_ || now - sure_ > kSureMs) {
            sure_ = now;
            return;
        }
        sure_ = 0;
        for (int k = 0; k < count_; ++k) {
            propose(k, at(k).normal, now);
            keep();
        }
    }
    void act(const Input& in, u32 held, u32 pressed, bool moved, const Layout& l, u64 now)
    {
        if (sure_ && now - sure_ > kSureMs)
            sure_ = 0;
        if (pressed & BACK) {
            keep();
            closing_ = !ask();
            return;
        }
        // One direction at a time, again and again while it is held.
        u32 go = pressed & (UP | DOWN | LEFT | RIGHT);
        const u32 way = held & (UP | DOWN | LEFT | RIGHT);
        if (way != way_)
            way_ = way, since_ = now, again_ = now + kRepeatMs;
        else if (way && now >= again_)
            go = way, again_ = now + kStepMs;

        const int lines = count_ + (count_ ? 1 : 0), before = chosen_;
        const bool click = pressed & CLICK;
        if (!(held & CLICK))
            dragged_ = -1;
        if (!lines)
            return;
        if (go & (UP | DOWN))
            chosen_ = (chosen_ + (go & UP ? lines - 1 : 1)) % lines;
        else if (in.wheel)
            chosen_ = std::clamp(chosen_ + in.wheel, 0, lines - 1);
        int under = -1;
        for (int line = 0; line < l.rows() && first_ + line < lines; ++line)
            if (l.at(line).has(in))
                under = first_ + line;
        if ((moved || click) && under >= 0 && dragged_ < 0)
            chosen_ = under;
        if (chosen_ != before)
            keep(), sure_ = 0;
        first_ = std::clamp(first_, std::max(0, chosen_ - l.rows() + 1), chosen_);
        first_ = std::min(first_, std::max(0, lines - l.rows()));

        const bool clicked = click && under == chosen_;
        if (on_reset()) {
            if ((pressed & ACCEPT) || clicked)
                reset(now);
            return;
        }
        const settings::Setting& s = at(chosen_);
        const Rect track = l.track(chosen_ - first_);
        if (go & (LEFT | RIGHT))
            step(chosen_, go & RIGHT ? 1 : -1, now - since_ > kFastMs, now);
        else if (s.kind == settings::Kind::Number) {
            if (clicked && track.has(in))
                dragged_ = chosen_;
            if (dragged_ == chosen_)
                propose(chosen_, s.low + static_cast<int>(std::lround(std::clamp((in.x - track.x) / track.w, 0.f, 1.f) *
                                                                      (double(s.high) - s.low))), now);
        } else if ((pressed & ACCEPT) || clicked) {
            if (s.kind == settings::Kind::Switch)
                propose(chosen_, !value(chosen_), now);
            else // a click on the left arrow's side goes back
                step(chosen_, clicked && in.x >= track.x && in.x < back_until_ ? -1 : 1, false, now);
        }
    }

    // ---- drawing

    struct Color {
        float r, g, b;
    };
    static constexpr Color LIGHT{.98f, .97f, .99f}, SOFT{.92f, .86f, .95f}, DARK{.09f, .07f, .11f}, PINK{.937f, .459f, .663f};

    float measure(const vise_draw_api_v1& d, std::string_view s, float size, int weight)
    {
        return letters_.measure(d, s, size, weight);
    }
    void text(const vise_draw_api_v1& d, float x, float y, std::string_view s, float size, int weight, Color c, float a,
              int align = VISE_TEXT_ALIGN_LEFT)
    {
        letters_.draw(d, x, y, s, std::max(1.f, std::round(size)), weight, c.r, c.g, c.b, a, align);
    }
    static std::string with(std::string_view s, std::string_view value) // {value} becomes the value
    {
        std::string out(s);
        for (size_t at = 0; (at = out.find("{value}", at)) != out.npos; at += value.size())
            out.replace(at, 7, value);
        return out;
    }
    static size_t whole(std::string_view s, size_t n) // never cuts a letter in two
    {
        while (n && n < s.size() && (s[n] & 0xC0) == 0x80)
            --n;
        return n;
    }
    std::string fit(const vise_draw_api_v1& d, std::string_view s, float size, int weight, float room)
    {
        if (measure(d, s, size, weight) <= room)
            return std::string(s);
        size_t n = s.size();
        std::string cut;
        do {
            n = whole(s, n - 1);
            cut = std::string(s.substr(0, n)) + "...";
        } while (n && measure(d, cut, size, weight) > room);
        return cut;
    }
    // Where a line may end next, after byte `from`: at a space, or between two letters of a language without spaces,
    // but never before a mark that closes or after one that opens.
    static size_t next_end(std::string_view s, size_t from)
    {
        static constexpr std::u32string_view closing = U"、。，．！？：；）」』】》〉”’ーっゃゅょッャュョ", opening = U"（「『【《〈“‘";
        const auto letter = [&](size_t at) {
            size_t end = at + 1;
            while (end < s.size() && (s[end] & 0xC0) == 0x80)
                ++end;
            return letters::points(s.substr(at, end - at))[0];
        };
        for (size_t at = from; at < s.size();) {
            size_t next = at + 1;
            while (next < s.size() && (s[next] & 0xC0) == 0x80)
                ++next;
            if (next >= s.size() || s[next] == ' ')
                return next;
            const char32_t a = letter(at), b = letter(next);
            if (s[at] != ' ' && (letters::is_wide(a) || letters::is_wide(b)) && closing.find(b) == closing.npos && opening.find(a) == opening.npos)
                return next;
            at = next;
        }
        return s.size();
    }
    float paragraph(const vise_draw_api_v1& d, float x, float y, float room, std::string_view s, float size, Color c,
                    float a) // where the next line would be
    {
        for (size_t from = 0; from < s.size();) {
            size_t end = from;
            for (size_t next = from; next < s.size();) {
                next = next_end(s, next);
                if (end > from && measure(d, s.substr(from, next - from), size, VISE_TEXT_WEIGHT_REGULAR) > room)
                    break;
                end = next;
            }
            text(d, x, y, fit(d, s.substr(from, end - from), size, VISE_TEXT_WEIGHT_REGULAR, room), size,
                 VISE_TEXT_WEIGHT_REGULAR, c, a);
            y += size * 1.5f;
            from = end < s.size() && s[end] == ' ' ? end + 1 : end;
        }
        return y;
    }
    void key(const vise_draw_api_v1& d, float& right, float y, float s, std::string_view what, std::string_view name,
                    float a)
    {
        const float size = std::round(15 * s), w = std::max(28 * s, measure(d, name, size, VISE_TEXT_WEIGHT_BOLD) + 16 * s);
        d.draw_rect(d.ctx, right - w, y - 14 * s, w, 28 * s, .95f, .95f, .98f, a, name.size() == 1 ? 14 * s : 5 * s);
        text(d, right - w / 2, y - 10 * s, name, size, VISE_TEXT_WEIGHT_BOLD, DARK, a, VISE_TEXT_ALIGN_CENTER);
        right -= w + 10 * s;
        text(d, right, y - 11 * s, what, 18 * s, VISE_TEXT_WEIGHT_SEMIBOLD, LIGHT, a, VISE_TEXT_ALIGN_RIGHT);
        right -= measure(d, what, std::round(18 * s), VISE_TEXT_WEIGHT_SEMIBOLD) + 28 * s;
    }

    std::string said(const settings::Setting& s, int v) const
    {
        return s.kind == settings::Kind::Switch ? v ? w_->on : w_->off : s.kind == settings::Kind::List ? s.option(v) : std::to_string(v);
    }

    void line(const vise_draw_api_v1& d, const Layout& l, int k, float a)
    {
        const Rect r = l.at(k - first_);
        const float s = l.s, middle = r.y + r.h / 2, end = r.x + r.w - 16 * s;
        const bool chosen = k == chosen_, last = k == count_;
        const Color ink = chosen ? DARK : SOFT;
        if (chosen) {
            const float solid = std::round(r.w * .4f);
            d.draw_rect(d.ctx, r.x, r.y, solid, r.h, .99f, .98f, 1, .98f * a, 0);
            d.draw_rect_gradient(d.ctx, r.x + solid, r.y, r.w - solid, r.h, .99f, .98f, 1, .98f * a, .84f, .79f, .88f,
                                 .72f * a, VISE_GRADIENT_HORIZONTAL);
        } else
            d.draw_rect(d.ctx, r.x, r.y + r.h - 1, r.w, 1, 1, 1, 1, .14f * a, 0);
        const int weight = chosen ? VISE_TEXT_WEIGHT_SEMIBOLD : VISE_TEXT_WEIGHT_REGULAR;
        const Rect track = l.track(k - first_);
        const char* const mark = last ? nullptr : unsaved(k) ? w_->not_saved : at(k).waits() ? w_->restart_needed : nullptr;
        const auto label = [&](std::string_view words, float room) {
            text(d, r.x + 16 * s, middle - (mark ? 23 : 14) * s, fit(d, words, 20 * s, weight, room), 20 * s, weight, ink, a);
            if (mark)
                text(d, r.x + 16 * s, middle + 3 * s, mark, 15 * s, VISE_TEXT_WEIGHT_SEMIBOLD,
                     chosen ? Color{.70f, .13f, .40f} : Color{.98f, .66f, .81f}, a);
        };
        if (last)
            return label(sure_ ? w_->reset_sure : w_->reset, r.w - 32 * s);
        const settings::Setting& set = at(k);
        const int v = value(k);
        if (set.kind == settings::Kind::Switch) {
            label(set.label, r.w - 190 * s);
            const float w = std::round(48 * s), h = std::round(24 * s), x = end - w, y = middle - h / 2, pad = h * .15f,
                        knob = h - 2 * pad;
            const Color back = v ? PINK : chosen ? Color{.48f, .42f, .52f} : Color{.31f, .22f, .36f};
            d.draw_rect(d.ctx, x, y, w, h, back.r, back.g, back.b, (v ? .96f : .65f) * a, h / 2);
            d.draw_rect(d.ctx, v ? x + w - knob - pad : x + pad, y + pad, knob, knob, .99f, .98f, 1, a, knob / 2);
            text(d, x - 12 * s, middle - 11 * s, v ? w_->on_big : w_->off_big, 16 * s, VISE_TEXT_WEIGHT_SEMIBOLD, ink, a,
                 VISE_TEXT_ALIGN_RIGHT);
            return;
        }
        label(set.label, r.w * .5f - 32 * s);
        if (set.kind == settings::Kind::List) {
            const std::string words =
                "<   " + fit(d, set.option(v), 18 * s, VISE_TEXT_WEIGHT_SEMIBOLD, end - track.x - 60 * s) + "   >";
            text(d, end, middle - 13 * s, words, 18 * s, VISE_TEXT_WEIGHT_SEMIBOLD, ink, a, VISE_TEXT_ALIGN_RIGHT);
            if (chosen) {
                const float w = measure(d, words, std::round(18 * s), VISE_TEXT_WEIGHT_SEMIBOLD);
                back_until_ = end - w + std::max(30 * s, w * .3f);
            }
            return;
        }
        const float part = static_cast<float>((double(v) - set.low) / (double(set.high) - set.low)), thick = 6 * s;
        const Color bed = chosen ? Color{.35f, .28f, .40f} : Color{1, 1, 1};
        d.draw_rect(d.ctx, track.x, middle - thick / 2, track.w, thick, bed.r, bed.g, bed.b, (chosen ? .45f : .24f) * a, thick / 2);
        if (part > 0)
            d.draw_rect(d.ctx, track.x, middle - thick / 2, track.w * part, thick, PINK.r, PINK.g, PINK.b, a, thick / 2);
        const Color grip = chosen ? DARK : LIGHT;
        d.draw_rect(d.ctx, track.x + track.w * part - 5 * s, middle - 12 * s, 10 * s, 24 * s, grip.r, grip.g, grip.b, a, 3 * s);
        text(d, end, middle - 13 * s, std::to_string(v), 18 * s, VISE_TEXT_WEIGHT_SEMIBOLD, ink, a, VISE_TEXT_ALIGN_RIGHT);
    }

    void paint(const vise_draw_api_v1& d, const Layout& l, Pad pad, float a)
    {
        const float s = l.s;
        d.draw_rect_gradient(d.ctx, 0, 0, l.w, l.h, .486f, .255f, .467f, 1, .298f, .149f, .341f, 1, VISE_GRADIENT_VERTICAL);
        text(d, l.left, 30 * s, "MOD SETTINGS", 17 * s, VISE_TEXT_WEIGHT_SEMIBOLD, {.96f, .72f, .84f}, a);
        text(d, l.left, 54 * s, fit(d, store_.mod(mod_).name, 34 * s, VISE_TEXT_WEIGHT_BOLD, l.right - l.left), 34 * s,
             VISE_TEXT_WEIGHT_BOLD, LIGHT, a);

        const int lines = count_ + (count_ ? 1 : 0), shown = std::min(lines - first_, l.rows());
        for (int k = first_; k < first_ + shown; ++k)
            line(d, l, k, a);
        if (!count_)
            text(d, l.left, l.top + 8 * s, w_->nothing, 20 * s, VISE_TEXT_WEIGHT_REGULAR, SOFT, a);
        const float bar = l.left + l.width + 18 * s, whole_h = std::max(1, shown) * l.row;
        d.draw_rect(d.ctx, bar, l.top, 3 * s, whole_h, 1, 1, 1, .2f * a, 1.5f * s);
        if (lines > shown)
            d.draw_rect(d.ctx, bar, l.top + whole_h * first_ / lines, 3 * s, whole_h * shown / lines, 1, 1, 1, .8f * a, 1.5f * s);

        if (count_) {
            const bool last = on_reset();
            const std::string_view help = last ? std::string_view(w_->reset_help) : at(chosen_).help;
            text(d, l.about, l.top + 4 * s,
                 fit(d, last ? std::string_view(w_->reset) : at(chosen_).label, 28 * s, VISE_TEXT_WEIGHT_BOLD, l.about_w), 28 * s,
                 VISE_TEXT_WEIGHT_BOLD, LIGHT, a);
            d.draw_rect_gradient(d.ctx, l.about, l.top + 46 * s, std::min(320 * s, l.about_w), 2 * s, PINK.r, PINK.g, PINK.b,
                                 .9f * a, PINK.r, PINK.g, PINK.b, 0, VISE_GRADIENT_HORIZONTAL);
            float y = paragraph(d, l.about, l.top + 62 * s, l.about_w, help, std::round(19 * s), SOFT, a);
            if (!last && unsaved(chosen_))
                paragraph(d, l.about, y + (help.empty() ? 0 : 10 * s), l.about_w,
                          w_->not_saved_help, std::round(17 * s), {1, .8f, .88f}, a);
            else if (!last && at(chosen_).restart)
                paragraph(d, l.about, y + (help.empty() ? 0 : 10 * s), l.about_w,
                          at(chosen_).waits() ? with(w_->until_restart, said(at(chosen_), at(chosen_).start))
                                              : std::string(w_->after_restart),
                          std::round(17 * s), {1, .8f, .88f}, a);
            text(d, l.left, l.h - 88 * s, std::to_string(chosen_ + 1) + "  /  " + std::to_string(lines), 17 * s,
                 VISE_TEXT_WEIGHT_SEMIBOLD, SOFT, .85f * a);
        }
        const float foot = l.h - 38 * s;
        if (asked_ >= 0)
            return question(d, l, keys_of(pad), a);
        if (quitting_)
            text(d, l.left, foot - 10 * s, w_->closing, 16 * s, VISE_TEXT_WEIGHT_SEMIBOLD, LIGHT, a);
        else if (failed_)
            text(d, l.left, foot - 10 * s, w_->failed, 16 * s,
                 VISE_TEXT_WEIGHT_SEMIBOLD, {1, .6f, .6f}, a);
        else
            text(d, l.left, foot - 10 * s, w_->automatic, 16 * s, VISE_TEXT_WEIGHT_REGULAR, SOFT, .8f * a);

        const bool keys = pad == Pad::None;
        const auto [accept, back] = keys_of(pad);
        float right = l.right;
        key(d, right, foot, s, w_->back, back, a);
        if (count_ && !on_reset() && at(chosen_).kind != settings::Kind::Switch)
            key(d, right, foot, s, w_->change, keys ? "A / D" : w_->left_right, a);
        else if (count_)
            key(d, right, foot, s, on_reset() ? w_->put_back : w_->toggle, accept, a);
    }

    struct Keys {
        const char *accept, *back;
    };
    static Keys keys_of(Pad pad)
    {
        return pad == Pad::None ? Keys{"ENTER", "ESC"} : pad == Pad::PlayStation ? Keys{"X", "O"}
             : pad == Pad::Nintendo ? Keys{"B", "A"} : Keys{"A", "B"};
    }

    void question(const vise_draw_api_v1& d, const Layout& l, Keys keys, float a)
    {
        const float s = l.s;
        const Rect box = l.box();
        const settings::Setting& set = store_.at(asked_).s;
        const std::string number = std::to_string(risky_.front().value), stay = with(w_->keep, std::to_string(set.value));
        const std::string words = (set.restart ? std::string(w_->applies_later) + " " : "") + with(set.warning, number);
        d.draw_rect(d.ctx, 0, 0, l.w, l.h, .05f, .02f, .07f, .72f * a, 0);
        d.draw_rect(d.ctx, box.x, box.y, box.w, box.h, .20f, .11f, .24f, a, 10 * s);
        const float x = box.x + 40 * s, room = box.w - 80 * s;
        text(d, x, box.y + 34 * s, fit(d, set.label, 18 * s, VISE_TEXT_WEIGHT_SEMIBOLD, room), 18 * s, VISE_TEXT_WEIGHT_SEMIBOLD,
             {.96f, .72f, .84f}, a);
        text(d, x, box.y + 58 * s, with(w_->lower_to, number), 32 * s, VISE_TEXT_WEIGHT_BOLD, LIGHT, a);
        paragraph(d, x, box.y + 116 * s, room, words, std::round(20 * s), LIGHT, a);
        if (set.restart)
            paragraph(d, x, box.y + 284 * s, room, w_->quit_loses,
                      std::round(17 * s), {1, .8f, .88f}, a);
        const char* const NAMES[] = {w_->save_quit, set.restart ? w_->save_later : w_->lower_it, stay.c_str()};
        for (int b = first_pick(); b <= CANCEL; ++b) {
            const Rect r = l.button(b);
            const bool on = b == pick_;
            d.draw_rect(d.ctx, r.x, r.y, r.w, r.h, on ? .99f : .31f, on ? .98f : .22f, on ? 1 : .36f, a, 6 * s);
            text(d, r.x + r.w / 2, r.y + 13 * s, fit(d, NAMES[b], 20 * s, VISE_TEXT_WEIGHT_SEMIBOLD, r.w - 12 * s), 20 * s, VISE_TEXT_WEIGHT_SEMIBOLD, on ? DARK : SOFT, a,
                 VISE_TEXT_ALIGN_CENTER);
        }
        float right = l.right;
        key(d, right, l.h - 38 * s, s, w_->back, keys.back, a);
        key(d, right, l.h - 38 * s, s, w_->select, keys.accept, a);
    }

    settings::Store& store_;
    Told told_;
    Quit quit_;
    letters::Letters letters_;
    const words::Words *wanted_ = &words::kEnglish, *w_ = wanted_; // the game's language, and what can be drawn
    const words::Words* checked_ = nullptr;
    bool able_ = true;
    std::string id_;
    int mod_ = -1;
    std::array<int, settings::kMaxModSettings> rows_{}; // the slots shown, top to bottom
    int count_ = 0, chosen_ = 0, first_ = 0;
    int waiting_ = -1, next_ = 0; // the slot whose new value is not saved yet
    std::vector<Risky> risky_;
    int asked_ = -1, pick_ = CANCEL; // the slot the question is about, and the button chosen
    int dragged_ = -1;
    u32 was_ = 0, way_ = 0;
    u64 opened_ = 0, changed_ = 0, since_ = 0, again_ = 0, sure_ = 0;
    float x_ = 0, y_ = 0, back_until_ = 0;
    bool started_ = false, closing_ = false, failed_ = false, pad_ = false, quitting_ = false;
};

} // namespace page
