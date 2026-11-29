// Offscreen GRP Home renderer for device bring-up.
// Writes a PPM to /data/local/tmp/grp-home.ppm (or argv[1]); does not touch
// display hardware or Android framework state.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "grp/ui/canvas.h"
#include "grp/ui/shell.h"
#include "grp/ui/i18n.h"

int main(int argc, char** argv) {
    if (const char* lang = std::getenv("GRP_LANG"); lang && std::strcmp(lang, "zh") == 0) grp::i18n::set_lang(grp::i18n::Lang::Zh);
    int w = 800;
    int h = 1088;
    int scale = 1;
    const char* path = "/data/local/tmp/grp-home.ppm";
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--width") == 0 && i + 1 < argc) w = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--height") == 0 && i + 1 < argc) h = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--scale") == 0 && i + 1 < argc) scale = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--light") == 0) { /* theme toggle via key below */ }
        else if (std::strcmp(argv[i], "--zh") == 0) grp::i18n::set_lang(grp::i18n::Lang::Zh);
        else path = argv[i];
    }
    grp::Canvas canvas(w, h, scale);
    grp::Shell shell;
    shell.resize(w, h);
    shell.tick(1);
    shell.tick(1000);
    shell.render(canvas);
    FILE* f = std::fopen(path, "wb");
    if (!f) {
        std::perror(path);
        return 1;
    }
    std::fprintf(f, "P6\n%d %d\n255\n", canvas.pixel_width(), canvas.pixel_height());
    const uint32_t* p = canvas.data();
    for (int i = 0; i < canvas.pixel_width() * canvas.pixel_height(); ++i) {
        unsigned char rgb[3] = {uint8_t(p[i] >> 16), uint8_t(p[i] >> 8), uint8_t(p[i])};
        std::fwrite(rgb, 1, 3, f);
    }
    std::fclose(f);
    std::fprintf(stderr, "wrote %s (%dx%d)\n", path, canvas.pixel_width(), canvas.pixel_height());
    return 0;
}
