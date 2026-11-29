#pragma once
#include <cstdint>
#include <string_view>
#include <vector>

#include "grp/core/color.h"
#include "grp/core/geometry.h"

namespace grp {

class Canvas {
 public:
    explicit Canvas(int width, int height, int scale = 1);
    void resize(int width, int height);

    int width() const { return width_; }
    int height() const { return height_; }
    int scale() const { return scale_; }
    int pixel_width() const { return width_ * scale_; }
    int pixel_height() const { return height_ * scale_; }
    const uint32_t* data() const { return pixels_.data(); }
    uint32_t* data() { return pixels_.data(); }

    void copy_from(const Canvas& other);
    void set_clip(const Rect& r);
    void clear_clip();

    void clear(Color c);
    void blend_pixel(int x, int y, Color c);
    void fill_rect(const Rect& r, Color c);
    void fill_round_rect(const Rect& r, int radius, Color c);
    void stroke_round_rect(const Rect& r, int radius, Color c, int thickness = 1);
    void fill_circle(int cx, int cy, int radius, Color c);
    void draw_line(int x0, int y0, int x1, int y1, Color c, int thickness = 1);

    void draw_text(int x, int y, std::string_view text, Color c, int size = 14);
    int measure_text(std::string_view text, int size = 14) const;
    void draw_text_centered(const Rect& box, std::string_view text, Color c, int size = 14);

 private:
    void blend_phys(int px, int py, Color c);
    void fill_rect_phys(const Rect& r, Color c);
    bool clip_contains(int px, int py) const;

    int width_ = 0;
    int height_ = 0;
    int scale_ = 1;
    bool has_clip_ = false;
    Rect clip_{};
    std::vector<uint32_t> pixels_;
};

}  // namespace grp
