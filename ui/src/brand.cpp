#include "grp/ui/brand.h"

#include <cmath>

namespace grp {
namespace {
void arc(Canvas& c, int cx, int cy, int r, int a0, int a1, int thick, Color col) {
    for (int deg = a0; deg <= a1; deg += 2) {
        const double a = deg * 3.14159265358979323846 / 180.0;
        c.fill_circle(cx + int(std::lround(r * std::cos(a))),
                      cy + int(std::lround(r * std::sin(a))),
                      thick / 2, col);
    }
}
}  // namespace

void draw_grp_logo(Canvas& c, const Rect& box, const Theme& theme, bool tile) {
    const int s = std::min(box.w, box.h);
    if (s <= 8) return;
    const int cx = box.x + box.w / 2;
    const int cy = box.y + box.h / 2;
    if (tile) {
        c.fill_round_rect(box, std::max(4, s / 4), theme.surface_container_high);
    }
    const int r = s * 28 / 100;
    const int thick = std::max(2, s * 9 / 100);
    // G ring open on the right.
    arc(c, cx, cy, r, 38, 322, thick, theme.primary);
    // G crossbar + recovery arrow pointing into the ring.
    c.draw_line(cx + r - thick / 2, cy, cx + r / 3, cy, theme.on_surface, thick);
    const int ax = cx + r / 3;
    c.draw_line(ax, cy, ax + thick, cy - thick, theme.tertiary, thick);
    c.draw_line(ax, cy, ax + thick, cy + thick, theme.tertiary, thick);
}
}  // namespace grp
