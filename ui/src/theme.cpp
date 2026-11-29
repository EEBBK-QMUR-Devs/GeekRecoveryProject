#include "grp/ui/theme.h"

namespace grp {

Theme dark_theme() {
    Theme t;
    t.dark = true;
    t.primary = Color::hex(0xA8C7FA);
    t.on_primary = Color::hex(0x00315F);
    t.primary_container = Color::hex(0x004787);
    t.on_primary_container = Color::hex(0xD6E3FF);
    t.secondary = Color::hex(0xBEC6DC);
    t.on_secondary = Color::hex(0x283141);
    t.secondary_container = Color::hex(0x3E4759);
    t.on_secondary_container = Color::hex(0xDAE2F9);
    t.tertiary = Color::hex(0xDDBCE0);
    t.on_tertiary = Color::hex(0x3F2844);
    t.error = Color::hex(0xFFB4AB);
    t.on_error = Color::hex(0x690005);
    t.error_container = Color::hex(0x93000A);
    t.on_error_container = Color::hex(0xFFDAD6);
    t.surface = Color::hex(0x111318);
    t.on_surface = Color::hex(0xE2E2E9);
    t.surface_variant = Color::hex(0x44474F);
    t.on_surface_variant = Color::hex(0xC4C6D0);
    t.surface_container_lowest = Color::hex(0x0C0E13);
    t.surface_container_low = Color::hex(0x191C20);
    t.surface_container = Color::hex(0x1D2024);
    t.surface_container_high = Color::hex(0x282A2F);
    t.surface_container_highest = Color::hex(0x33353A);
    t.outline = Color::hex(0x8E9099);
    t.outline_variant = Color::hex(0x44474F);
    t.inverse_surface = Color::hex(0xE2E2E9);
    t.inverse_on_surface = Color::hex(0x2F3036);
    t.scrim = Color::hexa(0x99000000);
    return t;
}

Theme light_theme() {
    Theme t;
    t.dark = false;
    t.primary = Color::hex(0x2A5EA8);
    t.on_primary = Color::hex(0xFFFFFF);
    t.primary_container = Color::hex(0xD6E3FF);
    t.on_primary_container = Color::hex(0x001B3D);
    t.secondary = Color::hex(0x565E71);
    t.on_secondary = Color::hex(0xFFFFFF);
    t.secondary_container = Color::hex(0xDAE2F9);
    t.on_secondary_container = Color::hex(0x131C2B);
    t.tertiary = Color::hex(0x705574);
    t.on_tertiary = Color::hex(0xFFFFFF);
    t.error = Color::hex(0xBA1A1A);
    t.on_error = Color::hex(0xFFFFFF);
    t.error_container = Color::hex(0xFFDAD6);
    t.on_error_container = Color::hex(0x410002);
    t.surface = Color::hex(0xF9F9FF);
    t.on_surface = Color::hex(0x191C20);
    t.surface_variant = Color::hex(0xDFE2EB);
    t.on_surface_variant = Color::hex(0x43474E);
    t.surface_container_lowest = Color::hex(0xFFFFFF);
    t.surface_container_low = Color::hex(0xF3F3FA);
    t.surface_container = Color::hex(0xEEF0F7);
    t.surface_container_high = Color::hex(0xE8EAF1);
    t.surface_container_highest = Color::hex(0xE2E4EB);
    t.outline = Color::hex(0x74777F);
    t.outline_variant = Color::hex(0xC4C6D0);
    t.inverse_surface = Color::hex(0x2F3036);
    t.inverse_on_surface = Color::hex(0xF1F0F7);
    t.scrim = Color::hexa(0x99000000);
    return t;
}

Theme make_theme(bool dark) { return dark ? dark_theme() : light_theme(); }

}  // namespace grp
