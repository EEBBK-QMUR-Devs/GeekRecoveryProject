#pragma once
#include <cstdint>

namespace grp {
struct GrpGlyph {
    char32_t codepoint;
    uint16_t advance;
    uint16_t width;
    uint16_t height;
    uint32_t alpha_offset;
};
const GrpGlyph* font14_glyph(char32_t cp);
const GrpGlyph* font22_glyph(char32_t cp);
const GrpGlyph* font28_glyph(char32_t cp);
const GrpGlyph* font44_glyph(char32_t cp);
const uint8_t* font14_alpha();
const uint8_t* font22_alpha();
const uint8_t* font28_alpha();
const uint8_t* font44_alpha();
int font14_height();
int font22_height();
int font28_height();
int font44_height();
}  // namespace grp
