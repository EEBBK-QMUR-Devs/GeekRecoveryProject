// GRP P0 recovery entry point. Runs from TWRP's recovery service slot while
// keeping TWRP init/adbd/ueventd for debugging.
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cstring>
#include <string>

#include "drm_display.h"
#include "evdev_input.h"
#include "grp/ui/canvas.h"
#include "grp/ui/i18n.h"
#include "grp/ui/shell.h"

#if __has_include(<sys/system_properties.h>)
#include <sys/system_properties.h>
#define GRP_HAVE_PROP 1
#else
#define GRP_HAVE_PROP 0
#endif

namespace {

int g_log = -1;

void logmsg(const char* msg) {
    if (g_log < 0) g_log = ::open("/tmp/grp.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (g_log < 0) return;
    char line[512];
    const int n = std::snprintf(line, sizeof(line), "[grp-recovery] %s\n", msg);
    if (n > 0) { (void)!::write(g_log, line, size_t(n)); fsync(g_log); }
}

void set_backlight(int value) {
    const char* paths[] = {
        "/sys/class/backlight/panel0-backlight/brightness",
        "/sys/class/backlight/backlight/brightness",
    };
    for (const char* p : paths) {
        int fd = ::open(p, O_WRONLY | O_CLOEXEC);
        if (fd < 0) continue;
        char buf[16];
        int n = std::snprintf(buf, sizeof(buf), "%d\n", value);
        (void)!::write(fd, buf, size_t(n));
        ::close(fd);
        logmsg(p);
        return;
    }
    logmsg("no backlight node");
}

void enable_adb() {
#if GRP_HAVE_PROP
    int rc = __system_property_set("sys.usb.config", "adb");
    char buf[64];
    std::snprintf(buf, sizeof(buf), "sys.usb.config=adb rc=%d", rc);
    logmsg(buf);
    __system_property_set("sys.usb.state", "adb");
#else
    logmsg("property API unavailable");
#endif
}

void dump_frame(const grp::Canvas& canvas, const char* path) {
    FILE* f = std::fopen(path, "wb");
    if (!f) return;
    std::fprintf(f, "P6\n%d %d\n255\n", canvas.pixel_width(), canvas.pixel_height());
    const uint32_t* p = canvas.data();
    for (int i = 0; i < canvas.pixel_width() * canvas.pixel_height(); ++i) {
        unsigned char rgb[3] = {uint8_t(p[i] >> 16), uint8_t(p[i] >> 8), uint8_t(p[i])};
        std::fwrite(rgb, 1, 3, f);
    }
    std::fclose(f);
    logmsg("frame dumped");
}

}  // namespace

int main(int /*argc*/, char** /*argv*/) {
    if (const char* lang = std::getenv("GRP_LANG"); lang && std::strcmp(lang, "zh") == 0)
        grp::i18n::set_lang(grp::i18n::Lang::Zh);
    logmsg("start");
    enable_adb();
    set_backlight(200);

    grp::DrmDisplay display;
    const bool hires = std::getenv("GRP_HIRES") && std::string(std::getenv("GRP_HIRES")) == "1";
    grp::Canvas canvas(800, 1088, hires ? 2 : 1);
    grp::Shell shell;
    shell.resize(800, 1088);
    shell.set_animations(std::getenv("GRP_ANIM") && std::string(std::getenv("GRP_ANIM")) == "1");

    if (display.open()) {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "DRM ready %dx%d", display.width(), display.height());
        logmsg(buf);
        shell.render(canvas);
        dump_frame(canvas, "/data/local/tmp/grp-recovery-frame.ppm");
        if (!display.present(canvas.data(), canvas.pixel_width(), canvas.pixel_height())) logmsg("first present failed");
    } else {
        logmsg(display.error().c_str());
    }

    grp::EvdevInput input;
    if (!input.open(shell.width(), shell.height())) logmsg("touch input unavailable");

    bool dirty = true;
    uint64_t last_present_ms = 0;
    for (;;) {
        timespec ts{};
        clock_gettime(CLOCK_MONOTONIC, &ts);
        const uint64_t now_ms = uint64_t(ts.tv_sec) * 1000ull + uint64_t(ts.tv_nsec / 1000000);
        if (input.poll(shell, 16)) dirty = true;
        shell.tick(now_ms);
        if (shell.animating()) dirty = true;
        const bool due = now_ms - last_present_ms >= 33;
        if (dirty && due && display.width() > 0) {
            timespec a{}, b{}, c{};
            clock_gettime(CLOCK_MONOTONIC, &a);
            shell.render(canvas);
            clock_gettime(CLOCK_MONOTONIC, &b);
            display.present(canvas.data(), canvas.pixel_width(), canvas.pixel_height());
            clock_gettime(CLOCK_MONOTONIC, &c);
            auto ms = [](const timespec& x, const timespec& y) {
                return int64_t(y.tv_sec - x.tv_sec) * 1000 + (y.tv_nsec - x.tv_nsec) / 1000000;
            };
            if (std::getenv("GRP_TIMING")) {
                char tb[96];
                std::snprintf(tb, sizeof(tb), "frame render=%lldms present=%lldms",
                              (long long)ms(a, b), (long long)ms(b, c));
                logmsg(tb);
            }
            last_present_ms = now_ms;
            dirty = false;
        }
        usleep(1000);
    }
    return 0;
}
