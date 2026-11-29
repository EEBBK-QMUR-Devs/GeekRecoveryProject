#pragma once
#include "grp/core/color.h"

namespace grp {

struct Theme {
    bool dark = true;

    Color primary;
    Color on_primary;
    Color primary_container;
    Color on_primary_container;
    Color secondary;
    Color on_secondary;
    Color secondary_container;
    Color on_secondary_container;
    Color tertiary;
    Color on_tertiary;
    Color error;
    Color on_error;
    Color error_container;
    Color on_error_container;

    Color surface;
    Color on_surface;
    Color surface_variant;
    Color on_surface_variant;
    Color surface_container_lowest;
    Color surface_container_low;
    Color surface_container;
    Color surface_container_high;
    Color surface_container_highest;
    Color outline;
    Color outline_variant;
    Color inverse_surface;
    Color inverse_on_surface;
    Color scrim;

    // shape / spacing (dp)
    int radius_xs = 4;
    int radius_sm = 8;
    int radius_md = 12;
    int radius_lg = 16;
    int radius_xl = 28;
    int status_bar_h = 32;
    int taskbar_h = 72;
    int touch_min = 48;
};

Theme make_theme(bool dark);
Theme dark_theme();
Theme light_theme();

}  // namespace grp
