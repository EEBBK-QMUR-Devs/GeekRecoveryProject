#pragma once
#include <cstdint>

namespace grp {

struct Color {
    uint32_t argb = 0xff000000u;

    constexpr Color() = default;
    constexpr explicit Color(uint32_t v) : argb(v) {}
    constexpr Color(uint8_t a, uint8_t r, uint8_t g, uint8_t b)
        : argb((uint32_t(a) << 24) | (uint32_t(r) << 16) | (uint32_t(g) << 8) | b) {}

    static constexpr Color rgb(uint8_t r, uint8_t g, uint8_t b) { return Color(0xff, r, g, b); }
    static constexpr Color hex(uint32_t rgb) {
        return Color(0xff, uint8_t((rgb >> 16) & 0xff), uint8_t((rgb >> 8) & 0xff), uint8_t(rgb & 0xff));
    }
    static constexpr Color hexa(uint32_t argb) { return Color(argb); }

    constexpr uint8_t a() const { return uint8_t(argb >> 24); }
    constexpr uint8_t r() const { return uint8_t(argb >> 16); }
    constexpr uint8_t g() const { return uint8_t(argb >> 8); }
    constexpr uint8_t b() const { return uint8_t(argb); }
    constexpr uint32_t value() const { return argb; }

    constexpr Color with_alpha(uint8_t alpha) const {
        return Color(alpha, r(), g(), b());
    }
    constexpr Color opaque() const { return with_alpha(0xff); }
};

inline Color blend(Color src, Color dst) {
    const uint32_t sa = src.a();
    if (sa == 255) return src;
    if (sa == 0) return dst;
    const uint32_t ia = 255 - sa;
    const uint32_t oa = sa * 255 + ia * dst.a();
    auto ch = [&](uint8_t s, uint8_t d) -> uint8_t {
        return uint8_t((s * sa * 255 + d * dst.a() * ia) / (oa ? oa : 1));
    };
    return Color(uint8_t(oa / 255), ch(src.r(), dst.r()), ch(src.g(), dst.g()), ch(src.b(), dst.b()));
}

}  // namespace grp
