// The row's icon: a gear drawn as a thin outline, like the game's pause icons.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gear {

constexpr int kSize = 64;

// kSize x kSize RGBA8 in one colour; the shape is in the alpha.
inline std::vector<uint8_t> draw(uint8_t r, uint8_t g, uint8_t b)
{
    constexpr double pi = 3.14159265358979323846;
    constexpr int kTeeth = 8;
    constexpr double kTip = 27.0, kRoot = 20.5, kHole = 8.5, kStroke = 4.4;

    // The outline: for each tooth, up its side, across the tip, down, along the valley.
    struct Point {
        double x, y;
    };
    std::vector<Point> outline;
    const double step = 2 * pi / kTeeth;
    for (int t = 0; t < kTeeth; ++t) {
        const double at = t * step;
        const auto add = [&](double turn, double radius) {
            outline.push_back({radius * std::cos(at + turn * step), radius * std::sin(at + turn * step)});
        };
        add(-0.30, kRoot);
        add(-0.17, kTip);
        add(0.17, kTip);
        add(0.30, kRoot);
        add(0.50, kRoot);
    }

    std::vector<uint8_t> pixels(kSize * kSize * 4);
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const double px = x + 0.5 - kSize / 2.0, py = y + 0.5 - kSize / 2.0;
            double nearest = std::abs(std::hypot(px, py) - kHole);
            for (size_t i = 0; i < outline.size(); ++i) {
                const Point a = outline[i], c = outline[(i + 1) % outline.size()];
                const double dx = c.x - a.x, dy = c.y - a.y;
                const double along = std::clamp(((px - a.x) * dx + (py - a.y) * dy) / (dx * dx + dy * dy), 0.0, 1.0);
                nearest = std::min(nearest, std::hypot(px - a.x - along * dx, py - a.y - along * dy));
            }
            const double cover = std::clamp(kStroke / 2 + 0.5 - nearest, 0.0, 1.0);
            uint8_t* const out = &pixels[(y * kSize + x) * 4];
            out[0] = r, out[1] = g, out[2] = b, out[3] = static_cast<uint8_t>(cover * 255 + 0.5);
        }
    }
    return pixels;
}

} // namespace gear
