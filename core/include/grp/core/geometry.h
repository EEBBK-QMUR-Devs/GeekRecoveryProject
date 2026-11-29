#pragma once
#include <algorithm>

namespace grp {

struct Point { int x = 0; int y = 0; };
struct Size { int w = 0; int h = 0; };

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;

    constexpr int right() const { return x + w; }
    constexpr int bottom() const { return y + h; }
    constexpr bool empty() const { return w <= 0 || h <= 0; }
    constexpr bool contains(int px, int py) const {
        return px >= x && py >= y && px < x + w && py < y + h;
    }
    constexpr Rect inset(int dx, int dy) const { return {x + dx, y + dy, w - 2 * dx, h - 2 * dy}; }
    constexpr Rect intersect(const Rect& o) const {
        int nx = std::max(x, o.x);
        int ny = std::max(y, o.y);
        int nr = std::min(right(), o.right());
        int nb = std::min(bottom(), o.bottom());
        return {nx, ny, std::max(0, nr - nx), std::max(0, nb - ny)};
    }
};

}  // namespace grp
