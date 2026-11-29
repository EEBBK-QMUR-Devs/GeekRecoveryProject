#include "grp/ui/canvas.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "font_data.h"
#include "grp/ui/i18n.h"

namespace grp {
namespace {

const GrpGlyph* glyph_for(char32_t cp, int pixel_size) {
    if (pixel_size >= 44) return font44_glyph(cp);
    if (pixel_size >= 28) return font28_glyph(cp);
    if (pixel_size >= 22) return font22_glyph(cp);
    return font14_glyph(cp);
}

int font_height_px(int pixel_size) {
    if (pixel_size >= 44) return font44_height();
    if (pixel_size >= 28) return font28_height();
    if (pixel_size >= 22) return font22_height();
    return font14_height();
}

const uint8_t* alpha_base(int pixel_size) {
    if (pixel_size >= 44) return font44_alpha();
    if (pixel_size >= 28) return font28_alpha();
    if (pixel_size >= 22) return font22_alpha();
    return font14_alpha();
}

char32_t next_utf8(std::string_view s, size_t& i) {
    if (i >= s.size()) return 0;
    unsigned char c = static_cast<unsigned char>(s[i++]);
    if (c < 0x80) return c;
    int extra = 0;
    char32_t cp = 0;
    if ((c & 0xe0) == 0xc0) { extra = 1; cp = c & 0x1f; }
    else if ((c & 0xf0) == 0xe0) { extra = 2; cp = c & 0x0f; }
    else if ((c & 0xf8) == 0xf0) { extra = 3; cp = c & 0x07; }
    else return '?';
    for (int k = 0; k < extra; ++k) {
        if (i >= s.size()) return '?';
        unsigned char cc = static_cast<unsigned char>(s[i++]);
        if ((cc & 0xc0) != 0x80) return '?';
        cp = (cp << 6) | (cc & 0x3f);
    }
    return cp;
}

}  // namespace

Canvas::Canvas(int width, int height, int scale)
    : width_(std::max(1, width)), height_(std::max(1, height)), scale_(std::clamp(scale, 1, 4)),
      pixels_(static_cast<size_t>(width_) * scale_ * height_ * scale_, 0xff000000u) {}

void Canvas::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    pixels_.assign(static_cast<size_t>(width_) * scale_ * height_ * scale_, 0xff000000u);
    has_clip_ = false;
}

void Canvas::copy_from(const Canvas& other) {
    if (width_ != other.width_ || height_ != other.height_ || scale_ != other.scale_) {
        width_ = other.width_;
        height_ = other.height_;
        scale_ = other.scale_;
    }
    pixels_ = other.pixels_;
    has_clip_ = false;
}

void Canvas::set_clip(const Rect& r) {
    clip_ = {r.x * scale_, r.y * scale_, r.w * scale_, r.h * scale_};
    has_clip_ = true;
}

void Canvas::clear_clip() { has_clip_ = false; }

bool Canvas::clip_contains(int px, int py) const {
    if (!has_clip_) return true;
    return px >= clip_.x && py >= clip_.y && px < clip_.x + clip_.w && py < clip_.y + clip_.h;
}

void Canvas::clear(Color c) {
    std::fill(pixels_.begin(), pixels_.end(), c.value());
}

void Canvas::blend_phys(int px, int py, Color c) {
    const int pw = width_ * scale_;
    const int ph = height_ * scale_;
    if (px < 0 || py < 0 || px >= pw || py >= ph) return;
    if (!clip_contains(px, py)) return;
    uint32_t& dst = pixels_[static_cast<size_t>(py) * pw + px];
    const uint32_t sa = c.a();
    if (sa == 0) return;
    if (sa == 255) { dst = c.value(); return; }
    Color d(dst);
    const uint32_t ia = 255 - sa;
    const uint32_t oa = sa * 255 + d.a() * ia;
    auto mix = [&](uint8_t s, uint8_t dd) -> uint8_t {
        return static_cast<uint8_t>((uint32_t(s) * sa * 255 + uint32_t(dd) * d.a() * ia) / (oa ? oa : 1));
    };
    dst = Color(static_cast<uint8_t>(oa / 255), mix(c.r(), d.r()), mix(c.g(), d.g()), mix(c.b(), d.b())).value();
}

void Canvas::blend_pixel(int x, int y, Color c) {
    for (int dy = 0; dy < scale_; ++dy)
        for (int dx = 0; dx < scale_; ++dx)
            blend_phys(x * scale_ + dx, y * scale_ + dy, c);
}

void Canvas::fill_rect_phys(const Rect& r, Color c) {
    Rect rr = r;
    if (has_clip_) rr = rr.intersect(clip_);
    rr = rr.intersect({0, 0, width_ * scale_, height_ * scale_});
    if (rr.empty()) return;
    if (c.a() == 255) {
        const int pw = width_ * scale_;
        for (int y = rr.y; y < rr.bottom(); ++y) {
            uint32_t* p = pixels_.data() + static_cast<size_t>(y) * pw + rr.x;
            std::fill(p, p + rr.w, c.value());
        }
    } else {
        for (int y = rr.y; y < rr.bottom(); ++y)
            for (int x = rr.x; x < rr.right(); ++x) blend_phys(x, y, c);
    }
}

void Canvas::fill_rect(const Rect& r, Color c) {
    Rect rr = r;
    if (has_clip_) {
        Rect logical_clip{clip_.x / scale_, clip_.y / scale_, clip_.w / scale_, clip_.h / scale_};
        rr = rr.intersect(logical_clip);
    }
    rr = rr.intersect({0, 0, width_, height_});
    if (rr.empty()) return;
    if (c.a() == 255) {
        const int pw = width_ * scale_;
        for (int y = 0; y < rr.h; ++y) {
            const int py = (rr.y + y) * scale_;
            for (int sy = 0; sy < scale_; ++sy) {
                uint32_t* p = pixels_.data() + static_cast<size_t>(py + sy) * pw + rr.x * scale_;
                std::fill(p, p + rr.w * scale_, c.value());
            }
        }
    } else {
        for (int y = 0; y < rr.h; ++y)
            for (int x = 0; x < rr.w; ++x)
                blend_pixel(rr.x + x, rr.y + y, c);
    }
}

void Canvas::fill_round_rect(const Rect& r, int radius, Color c) {
    if (r.empty()) return;
    if (radius <= 0) { fill_rect(r, c); return; }
    const Rect pr{r.x * scale_, r.y * scale_, r.w * scale_, r.h * scale_};
    const int rad = std::min({radius * scale_, pr.w / 2, pr.h / 2});
    if (rad <= 0) { fill_rect_phys(pr, c); return; }

    auto inside = [&](double px, double py) -> bool {
        const double cx = std::min(std::max(px, pr.x + double(rad)), pr.right() - double(rad));
        const double cy = std::min(std::max(py, pr.y + double(rad)), pr.bottom() - double(rad));
        const double dx = px - cx, dy = py - cy;
        return dx * dx + dy * dy <= double(rad) * rad;
    };
    auto coverage = [&](int px, int py) -> uint8_t {
        int hit = 0;
        for (int sy = 0; sy < 4; ++sy) {
            for (int sx = 0; sx < 4; ++sx) {
                if (inside(px + (sx + 0.5) / 4.0, py + (sy + 0.5) / 4.0)) ++hit;
            }
        }
        return uint8_t(hit * 255 / 16);
    };

    for (int y = 0; y < pr.h; ++y) {
        int inset = 0;
        if (y < rad) {
            const double dy = rad - y - 0.5;
            inset = rad - int(std::sqrt(std::max(0.0, double(rad) * rad - dy * dy)));
        } else if (y >= pr.h - rad) {
            const double dy = y - (pr.h - rad) + 0.5;
            inset = rad - int(std::sqrt(std::max(0.0, double(rad) * rad - dy * dy)));
        }
        const int x0 = pr.x + inset;
        const int x1 = pr.right() - inset;
        if (x1 <= x0) continue;
        if (x0 + 1 < x1) fill_rect_phys({x0 + 1, pr.y + y, x1 - x0 - 2, 1}, c);
        const uint8_t cl = coverage(x0, pr.y + y);
        const uint8_t cr = coverage(x1 - 1, pr.y + y);
        if (cl) blend_phys(x0, pr.y + y, c.with_alpha(uint8_t(uint32_t(c.a()) * cl / 255)));
        if (cr) blend_phys(x1 - 1, pr.y + y, c.with_alpha(uint8_t(uint32_t(c.a()) * cr / 255)));
    }
}

void Canvas::stroke_round_rect(const Rect& r, int radius, Color c, int thickness) {
    if (r.empty()) return;
    const int t = std::max(1, thickness);
    const int rad = std::min({radius, r.w / 2, r.h / 2});
    fill_rect({r.x + rad, r.y, r.w - 2 * rad, t}, c);
    fill_rect({r.x + rad, r.y + r.h - t, r.w - 2 * rad, t}, c);
    fill_rect({r.x, r.y + rad, t, r.h - 2 * rad}, c);
    fill_rect({r.x + r.w - t, r.y + rad, t, r.h - 2 * rad}, c);
    auto arc = [&](int cx, int cy, int start_deg, int end_deg) {
        for (int deg = start_deg; deg <= end_deg; deg += 2) {
            const double a = deg * 3.14159265358979323846 / 180.0;
            for (int k = 0; k < t; ++k) {
                int x = cx + static_cast<int>(std::lround((rad - k) * std::cos(a)));
                int y = cy + static_cast<int>(std::lround((rad - k) * std::sin(a)));
                blend_pixel(x, y, c);
            }
        }
    };
    arc(r.x + rad, r.y + rad, 180, 270);
    arc(r.x + r.w - rad - 1, r.y + rad, 270, 360);
    arc(r.x + r.w - rad - 1, r.y + r.h - rad - 1, 0, 90);
    arc(r.x + rad, r.y + r.h - rad - 1, 90, 180);
}

void Canvas::fill_circle(int cx, int cy, int radius, Color c) {
    fill_round_rect({cx - radius, cy - radius, radius * 2 + 1, radius * 2 + 1}, radius, c);
}

void Canvas::draw_line(int x0, int y0, int x1, int y1, Color c, int thickness) {
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    const int t = std::max(1, thickness);
    for (;;) {
        if (t <= 1) blend_pixel(x0, y0, c);
        else fill_circle(x0, y0, t / 2, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void Canvas::draw_text(int x, int y, std::string_view text, Color c, int size) {
    text = i18n::localize(text);
    const int pixel_size = std::max(1, size) * scale_;
    int pen = x * scale_;
    const int top = y * scale_;
    size_t i = 0;
    while (i < text.size()) {
        char32_t cp = next_utf8(text, i);
        const GrpGlyph* g = glyph_for(cp, pixel_size);
        if (!g) g = glyph_for('?', pixel_size);
        if (!g) continue;
        const uint8_t* alpha = alpha_base(pixel_size) + g->alpha_offset;
        for (int row = 0; row < g->height; ++row) {
            for (int col = 0; col < g->width; ++col) {
                const uint8_t a = alpha[row * g->width + col];
                if (!a) continue;
                const uint8_t ca = uint8_t((uint32_t(c.a()) * a) / 255u);
                blend_phys(pen + col, top + row, c.with_alpha(ca));
            }
        }
        pen += g->advance;
    }
}

int Canvas::measure_text(std::string_view text, int size) const {
    text = i18n::localize(text);
    const int pixel_size = std::max(1, size) * scale_;
    int w = 0;
    size_t i = 0;
    while (i < text.size()) {
        char32_t cp = next_utf8(text, i);
        const GrpGlyph* g = glyph_for(cp, pixel_size);
        if (!g) g = glyph_for('?', pixel_size);
        if (g) w += (g->advance + scale_ - 1) / scale_;
    }
    return w;
}

void Canvas::draw_text_centered(const Rect& box, std::string_view text, Color c, int size) {
    int w = measure_text(text, size);
    const int pixel_size = std::max(1, size) * scale_;
    int h = (font_height_px(pixel_size) + scale_ - 1) / scale_;
    draw_text(box.x + (box.w - w) / 2, box.y + (box.h - h) / 2, text, c, size);
}

}  // namespace grp
