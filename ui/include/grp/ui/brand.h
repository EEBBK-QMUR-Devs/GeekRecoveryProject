#pragma once
#include "grp/ui/canvas.h"
#include "grp/ui/theme.h"

namespace grp {
// Draw the GRP mark (G + recovery arrow) inside box. If tile is true, draws a
// rounded dark tile behind it so it works on any surface.
void draw_grp_logo(Canvas& c, const Rect& box, const Theme& theme, bool tile = true);
}  // namespace grp
