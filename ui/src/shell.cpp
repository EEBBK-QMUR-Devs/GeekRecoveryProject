#include "grp/ui/shell.h"
#include "grp/ui/i18n.h"
#include "grp/ui/brand.h"
#include "grp/core/sysinfo.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cmath>
#include <ctime>
#include <string>
#include <string_view>
#include <vector>

namespace grp {
namespace {

constexpr int kAppCount = static_cast<int>(AppId::Count);
constexpr double kPi = 3.14159265358979323846;

bool compact_ui(int width) { return width < 600; }
int status_height(int width) { return compact_ui(width) ? 30 : 36; }

std::string ascii_upper(std::string s) {
    for (char& ch : s) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    return s;
}

struct ClockText { std::string time; std::string date; };

ClockText local_clock() {
    ClockText out{"09:41", "THU, NOV 27"};
    const std::time_t now = std::time(nullptr);
    const std::tm* tmv = std::localtime(&now);
    if (!tmv) return out;
    char buf[64];
    if (std::strftime(buf, sizeof(buf), "%H:%M", tmv) > 0) out.time = buf;
    if (i18n::lang() == i18n::Lang::Zh) {
        static const char* wd[] = {"周日", "周一", "周二", "周三", "周四", "周五", "周六"};
        std::snprintf(buf, sizeof(buf), "%s, %d月%d日", wd[tmv->tm_wday % 7], tmv->tm_mon + 1, tmv->tm_mday);
        out.date = buf;
    } else if (std::strftime(buf, sizeof(buf), "%a, %b %d", tmv) > 0) {
        out.date = ascii_upper(buf);
    }
    return out;
}

int clamp_i(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

uint8_t lerp8(uint8_t a, uint8_t b, int t) {
    return static_cast<uint8_t>(int(a) + (int(b) - int(a)) * clamp_i(t, 0, 255) / 255);
}

Color mix(Color a, Color b, int t) {
    return Color(255, lerp8(a.r(), b.r(), t), lerp8(a.g(), b.g(), t), lerp8(a.b(), b.b(), t));
}

Color ink_on(Color bg) {
    const int lum = (int(bg.r()) * 299 + int(bg.g()) * 587 + int(bg.b()) * 114) / 1000;
    return lum > 150 ? Color::hex(0x101820) : Color::hex(0xFFFFFF);
}

size_t utf8_seq_len(unsigned char c) {
    if (c < 0x80) return 1;
    if ((c & 0xe0) == 0xc0) return 2;
    if ((c & 0xf0) == 0xe0) return 3;
    if ((c & 0xf8) == 0xf0) return 4;
    return 1;
}

std::string fit(Canvas& c, std::string_view s, int max_w, int size) {
    if (max_w <= 0) return std::string();
    if (c.measure_text(s, size) <= max_w) return std::string(s);
    std::string out;
    for (size_t i = 0; i < s.size();) {
        const size_t n = std::min(utf8_seq_len(static_cast<unsigned char>(s[i])), s.size() - i);
        std::string candidate = out;
        candidate.append(s.substr(i, n));
        candidate += "..";
        if (c.measure_text(candidate, size) > max_w) break;
        out.append(s.substr(i, n));
        i += n;
    }
    out += "..";
    return out;
}

void draw_arc(Canvas& c, int cx, int cy, int r, int a0, int a1, Color col, int thick) {
    if (r <= 0) return;
    const int step = r > 40 ? 3 : 2;
    for (int deg = a0; deg <= a1; deg += step) {
        const double a = deg * kPi / 180.0;
        const int x = cx + static_cast<int>(std::lround(r * std::cos(a)));
        const int y = cy + static_cast<int>(std::lround(r * std::sin(a)));
        if (thick <= 1) c.blend_pixel(x, y, col);
        else c.fill_circle(x, y, thick / 2, col);
    }
}

void draw_ring(Canvas& c, int cx, int cy, int r, Color col, int thick) {
    draw_arc(c, cx, cy, r, 0, 358, col, thick);
}

void draw_search(Canvas& c, int cx, int cy, int r, Color col) {
    draw_ring(c, cx, cy, r, col, 2);
    c.draw_line(cx + r - 1, cy + r - 1, cx + r + 5, cy + r + 5, col, 2);
}

void draw_wifi(Canvas& c, int cx, int cy, int size, Color col) {
    const int base = cy + size / 3;
    draw_arc(c, cx, base, std::max(3, size / 6), 214, 326, col, 2);
    draw_arc(c, cx, base, std::max(6, size / 3), 214, 326, col, 2);
    draw_arc(c, cx, base, std::max(9, size / 2), 214, 326, col, 2);
    c.fill_circle(cx, base, std::max(1, size / 12), col);
}

void draw_sun(Canvas& c, int cx, int cy, int size, Color col) {
    const int r = std::max(3, size / 5);
    c.fill_circle(cx, cy, r, col);
    for (int i = 0; i < 8; ++i) {
        const double a = i * kPi / 4.0;
        const int x0 = cx + static_cast<int>(std::lround((r + 2) * std::cos(a)));
        const int y0 = cy + static_cast<int>(std::lround((r + 2) * std::sin(a)));
        const int x1 = cx + static_cast<int>(std::lround((r + 5) * std::cos(a)));
        const int y1 = cy + static_cast<int>(std::lround((r + 5) * std::sin(a)));
        c.draw_line(x0, y0, x1, y1, col, 2);
    }
}

void draw_lock(Canvas& c, int cx, int cy, int size, Color col) {
    const int w = std::max(10, size / 2);
    const int h = std::max(8, size / 3);
    Rect body{cx - w / 2, cy - h / 4, w, h};
    c.fill_round_rect(body, 3, col);
    draw_arc(c, cx, cy - h / 4, w / 3, 200, 340, col, 2);
}

void draw_chip_icon(Canvas& c, int cx, int cy, int size, Color col) {
    const int w = std::max(12, size / 2);
    Rect r{cx - w / 2, cy - w / 2, w, w};
    c.stroke_round_rect(r, 3, col, 2);
    for (int i = -1; i <= 1; ++i) {
        const int p = cy + i * w / 4;
        c.draw_line(r.x - 3, p, r.x - 1, p, col, 2);
        c.draw_line(r.right(), p, r.right() + 2, p, col, 2);
        const int q = cx + i * w / 4;
        c.draw_line(q, r.y - 3, q, r.y - 1, col, 2);
        c.draw_line(q, r.bottom(), q, r.bottom() + 2, col, 2);
    }
}

void draw_plane(Canvas& c, int cx, int cy, int size, Color col) {
    const int s = std::max(12, size);
    c.draw_line(cx - s / 2, cy + s / 5, cx + s / 2, cy - s / 5, col, 2);
    c.draw_line(cx - s / 8, cy + s / 8, cx - s / 3, cy - s / 3, col, 2);
    c.draw_line(cx - s / 8, cy + s / 8, cx + s / 4, cy + s / 3, col, 2);
}

void draw_monitor(Canvas& c, int cx, int cy, int size, Color col) {
    const int w = std::max(14, size);
    const int h = std::max(9, size * 2 / 3);
    Rect r{cx - w / 2, cy - h / 2, w, h};
    c.stroke_round_rect(r, 3, col, 2);
    c.draw_line(cx, r.bottom(), cx, r.bottom() + 4, col, 2);
    c.draw_line(cx - w / 4, r.bottom() + 4, cx + w / 4, r.bottom() + 4, col, 2);
}

void draw_switch(Canvas& c, int x, int y, bool on, const Theme& t) {
    Rect track{x, y, 40, 22};
    c.fill_round_rect(track, 11, on ? t.primary : t.surface_container_highest);
    c.fill_circle(on ? x + 29 : x + 11, y + 11, 8, on ? t.on_primary : t.outline);
}

void draw_chevron(Canvas& c, int x, int y, Color col) {
    c.draw_line(x, y - 5, x + 5, y, col, 2);
    c.draw_line(x + 5, y, x, y + 5, col, 2);
}

void draw_kv(Canvas& c, int x, int y, int w, const char* k, const char* v, Color kc, Color vc) {
    c.draw_text(x, y, k, kc, 14);
    const std::string val = fit(c, v, w * 3 / 5, 14);
    const int vw = c.measure_text(val, 14);
    c.draw_text(x + w - vw, y, val, vc, 14);
}

std::vector<AppId>& recent_apps() {
    static std::vector<AppId> items = {AppId::Files, AppId::Backup, AppId::Flash, AppId::Settings};
    return items;
}

const char* recent_hint(AppId id) {
    switch (id) {
        case AppId::Files: return "Internal storage / Download";
        case AppId::Disks: return "sda - /data mounted read-write";
        case AppId::Backup: return "Backup to USB drive - 32.4 GB free";
        case AppId::Flash: return "boot.img preflight - ready to flash";
        case AppId::Terminal: return "grp:/ # dmesg | tail";
        case AppId::Settings: return "Appearance - dark theme";
        case AppId::Network: return "WLAN0 - GRP-5G connected";
        case AppId::Logs: return "grp-logd - live system events";
        case AppId::About: return "EEBBK S6 - SM7150P";
        default: return "GRP";
    }
}

}  // namespace

const AppInfo& app_info(AppId id) {
    static const AppInfo apps[] = {
        {AppId::Files, "Files", "Browse storage", Color::hex(0x8AB4F8), 'F'},
        {AppId::Disks, "Disks", "Partitions", Color::hex(0xD9A066), 'D'},
        {AppId::Backup, "Backup", "Protect data", Color::hex(0x7FD8A8), 'B'},
        {AppId::Flash, "Flash", "Write images", Color::hex(0xFFB86B), 'L'},
        {AppId::Terminal, "Terminal", "Shell access", Color::hex(0xA9B6C9), 'T'},
        {AppId::Settings, "Settings", "Preferences", Color::hex(0xC9B6E8), 'S'},
        {AppId::Network, "Network", "Wi-Fi and USB", Color::hex(0x86C8FF), 'N'},
        {AppId::Logs, "Logs", "System events", Color::hex(0xE6A8C8), 'G'},
        {AppId::About, "About", "Device info", Color::hex(0xA8C7FA), 'A'},
    };
    const int i = static_cast<int>(id);
    if (i < 0 || i >= kAppCount) return apps[0];
    return apps[i];
}

Shell::Shell() {
    theme_ = dark_theme();
    app_ = AppId::Count;
    recent_apps() = {AppId::Files, AppId::Backup, AppId::Flash, AppId::Settings};
}

void Shell::resize(int width, int height) {
    width_ = std::max(240, width);
    height_ = std::max(320, height);
}

void Shell::add_hit(const Rect& r, Action a, AppId app) {
    if (!r.empty()) hits_.push_back(Hit{r, a, app, {}});
}

void Shell::add_hit_path(const Rect& r, const std::string& path) {
    if (!r.empty()) hits_.push_back(Hit{r, Action::OpenPath, AppId::Count, path});
}

void Shell::refresh_files() {
    files_entries_ = list_dir(files_path_, 100);
    files_loaded_ = true;
}

void Shell::dispatch(const Hit& h) {
    switch (h.action) {
        case Action::OpenPath:
            if (!h.path.empty()) {
                files_path_ = h.path;
                files_loaded_ = false;
                app_ = AppId::Files;
                drawer_open_ = false;
                recents_open_ = false;
                shade_open_ = false;
            }
            break;
        case Action::OpenApp:
            if (h.app != AppId::Count) {
                app_ = h.app;
                app_anim_ = 1.0f;  // app switch is instant; only overlays animate
                drawer_open_ = false;
                recents_open_ = false;
                shade_open_ = false;
                auto& rec = recent_apps();
                rec.erase(std::remove(rec.begin(), rec.end(), h.app), rec.end());
                rec.insert(rec.begin(), h.app);
                if (rec.size() > 6) rec.resize(6);
            }
            break;
        case Action::OpenDrawer:
            app_ = AppId::Count;
            drawer_open_ = true;
            recents_open_ = false;
            shade_open_ = false;
            break;
        case Action::CloseDrawer:
            drawer_open_ = false;
            break;
        case Action::OpenRecents:
            app_ = AppId::Count;
            recents_open_ = true;
            drawer_open_ = false;
            shade_open_ = false;
            break;
        case Action::CloseRecents:
            recents_open_ = false;
            break;
        case Action::OpenShade:
            shade_open_ = true;
            drawer_open_ = false;
            recents_open_ = false;
            break;
        case Action::CloseShade:
            shade_open_ = false;
            break;
        case Action::ToggleLanguage:
            i18n::toggle();
            home_cache_valid_ = false;
            break;
        case Action::Back:
            if (shade_open_) shade_open_ = false;
            else if (drawer_open_) drawer_open_ = false;
            else if (recents_open_) recents_open_ = false;
            else if (app_ != AppId::Count) app_ = AppId::Count;
            break;
        case Action::Home:
            app_ = AppId::Count;
            drawer_open_ = recents_open_ = shade_open_ = false;
            break;
        case Action::ToggleTheme:
            dark_ = !dark_;
            theme_ = make_theme(dark_);
            break;
        case Action::ClearRecents:
            recent_apps().clear();
            break;
        case Action::None:
        default:
            break;
    }
}

namespace {
float ease_out_cubic(float t) {
    t = std::max(0.0f, std::min(1.0f, t));
    const float u = 1.0f - t;
    return 1.0f - u * u * u;
}
}  // namespace

void Shell::tick(uint64_t now_ms) {
    if (!animations_enabled_) {
        drawer_anim_ = drawer_open_ ? 1.0f : 0.0f;
        shade_anim_ = shade_open_ ? 1.0f : 0.0f;
        recents_anim_ = recents_open_ ? 1.0f : 0.0f;
        app_anim_ = (app_ != AppId::Count) ? 1.0f : 0.0f;
        last_tick_ms_ = now_ms;
        return;
    }
    if (last_tick_ms_ == 0) { last_tick_ms_ = now_ms; return; }
    float dt = float(now_ms - last_tick_ms_) / 1000.0f;
    last_tick_ms_ = now_ms;
    dt = std::min(dt, 0.08f);
    auto move = [&](float& v, bool target, float duration) {
        const float step = dt / duration;
        if (v < (target ? 1.0f : 0.0f)) v = std::min(target ? 1.0f : 0.0f, v + step);
        else if (v > (target ? 1.0f : 0.0f)) v = std::max(target ? 1.0f : 0.0f, v - step);
    };
    move(drawer_anim_, drawer_open_, 0.22f);
    move(shade_anim_, shade_open_, 0.24f);
    move(recents_anim_, recents_open_, 0.22f);
    if (app_ != AppId::Count) move(app_anim_, true, 0.18f);
    else app_anim_ = 0.0f;
}

bool Shell::animating() const {
    return drawer_anim_ > 0.001f || shade_anim_ > 0.001f ||
           recents_anim_ > 0.001f || (app_ != AppId::Count && app_anim_ < 0.999f);
}

void Shell::render(Canvas& c) {
    hits_.clear();
    const int w = std::min(c.width(), width_);
    const int h = std::min(c.height(), height_);
    if (w != width_ || h != height_) resize(w, h);
    c.clear(theme_.surface);

    // Soft tonal backdrop so the CPU surface still has MD3 depth.
    const Color top = mix(theme_.surface_container_low, theme_.surface, 40);
    const Color bottom = theme_.surface;
    const int bands = 12;
    for (int i = 0; i < bands; ++i) {
        const Color band = mix(top, bottom, i * 255 / (bands - 1));
        const int y0 = height_ * i / bands;
        const int y1 = height_ * (i + 1) / bands;
        c.fill_rect({0, y0, width_, y1 - y0 + 1}, band);
    }

    const float aa = ease_out_cubic(app_anim_);
    const float ra = ease_out_cubic(recents_anim_);
    const float da = ease_out_cubic(drawer_anim_);
    const float sa = ease_out_cubic(shade_anim_);

    const bool overlay = (recents_open_ || ra > 0.001f || drawer_open_ || da > 0.001f ||
                          shade_open_ || sa > 0.001f) && app_ == AppId::Count;
    if (app_ != AppId::Count) {
        render_app(c, aa);
    } else if (overlay && home_cache_valid_ &&
               home_cache_.width() == width_ && home_cache_.height() == height_) {
        c.copy_from(home_cache_);
    } else {
        render_home(c);
        if (overlay) {
            home_cache_.copy_from(c);
            home_cache_valid_ = true;
        }
    }

    if (recents_open_ || ra > 0.001f) render_recents(c, ra);
    if (drawer_open_ || da > 0.001f) render_app_drawer(c, da);
    if (shade_open_ || sa > 0.001f) render_shade(c, sa);
}

void Shell::render_status_bar(Canvas& c) {
    const int h = status_height(width_);
    const int pad = compact_ui(width_) ? 12 : 20;
    c.fill_rect({0, 0, width_, h}, theme_.surface);
    const int ty = (h - 20) / 2;
    const ClockText clock = local_clock();
    c.draw_text(pad, ty, clock.time, theme_.on_surface, 14);
    if (width_ >= 600) c.draw_text(pad + 52, ty, clock.date, theme_.on_surface_variant, 14);

    int x = width_ - pad;
    // Battery
    Rect bat{x - 24, h / 2 - 6, 22, 12};
    c.stroke_round_rect(bat, 3, theme_.on_surface_variant, 1);
    c.fill_rect({bat.x + 3, bat.y + 3, 12, 6}, theme_.primary);
    c.fill_rect({bat.right(), h / 2 - 3, 2, 6}, theme_.on_surface_variant);
    x -= 34;
    // USB
    c.fill_round_rect({x - 16, h / 2 - 5, 12, 10}, 2, theme_.on_surface_variant);
    c.draw_line(x - 4, h / 2, x + 1, h / 2, theme_.on_surface_variant, 2);
    c.fill_circle(x + 3, h / 2, 2, theme_.on_surface_variant);
    x -= 26;
    // Wi-Fi
    draw_wifi(c, x - 8, h / 2 - 5, 20, theme_.on_surface_variant);
    x -= 34;
    // Notification dot
    c.fill_circle(x - 3, h / 2, 4, theme_.error);

    add_hit({0, 0, width_, h}, Action::OpenShade);
}

void Shell::render_home(Canvas& c) {
    const bool compact = compact_ui(width_);
    const int sb = status_height(width_);
    const int pad = compact ? 16 : 32;
    render_status_bar(c);

    int y = sb + (compact ? 10 : 18);
    const int search_w = compact ? width_ - 2 * pad : std::min(width_ - 2 * pad, 720);
    Rect search{(width_ - search_w) / 2, y, search_w, compact ? 44 : 52};
    c.fill_round_rect(search, search.h / 2, theme_.surface_container_high);
    draw_search(c, search.x + 22, search.y + search.h / 2, 7, theme_.on_surface_variant);
    const std::string hint = fit(c, "Search apps, files, settings", search.w - 56, 14);
    c.draw_text(search.x + 42, search.y + (search.h - 20) / 2, hint, theme_.on_surface_variant, 14);
    add_hit(search, Action::OpenDrawer);

    const int gy = search.bottom() + (compact ? 18 : 24);
    const int logo_s = compact ? 30 : 36;
    draw_grp_logo(c, {pad, gy - 2, logo_s, logo_s}, theme_, true);
    c.draw_text(pad + logo_s + 10, gy, "Recovery workspace", theme_.on_surface, 22);
    c.draw_text(pad, gy + 30,
                compact ? "All tools ready." : "Device tools, backups and flashing in one place.",
                theme_.on_surface_variant, 14);

    int grid_top = gy + (compact ? 62 : 70);
    if (height_ >= (compact ? 560 : 480)) {
        const int card_w = compact ? width_ - 2 * pad : std::min(width_ - 2 * pad, 720);
        Rect glance{(width_ - card_w) / 2, gy + (compact ? 56 : 62), card_w, compact ? 86 : 78};
        c.fill_round_rect(glance, theme_.radius_lg, theme_.surface_container_low);
        c.stroke_round_rect(glance, theme_.radius_lg, theme_.outline_variant, 1);
        c.draw_text(glance.x + 16, glance.y + 8, "AT A GLANCE", theme_.on_surface_variant, 14);
        c.draw_text(glance.x + 16, glance.y + 28,
                    fit(c, "SM7150P - Adreno 618 - 1600x2176", glance.w - 32, 14),
                    theme_.on_surface, 14);
        const char* chips[3] = {"A-only", "recovery 96 MB", "GRP 0.1"};
        const Color chip_bg[3] = {theme_.primary_container, theme_.secondary_container,
                                  theme_.surface_container_high};
        const Color chip_fg[3] = {theme_.on_primary_container, theme_.on_secondary_container,
                                  theme_.on_surface_variant};
        int total_chips = -8;
        for (int i = 0; i < 3; ++i) total_chips += c.measure_text(chips[i], 14) + 28;
        int chip_x = glance.w >= 520 ? glance.right() - 16 - total_chips : glance.x + 16;
        for (int i = 0; i < 3; ++i) {
            const int cw = c.measure_text(chips[i], 14) + 20;
            if (chip_x + cw > glance.right() - 16) break;
            Rect chip{chip_x, glance.y + 52, cw, 24};
            c.fill_round_rect(chip, 12, chip_bg[i]);
            c.draw_text_centered(chip, chips[i], chip_fg[i], 14);
            chip_x += cw + 8;
        }
        add_hit(glance, Action::OpenApp, AppId::About);
        grid_top = glance.bottom() + (compact ? 14 : 16);
    }

    const int cols = compact ? 4 : 6;
    const int bottom_reserved = compact ? (30 + 88 + 8) : (64 + 16);
    const int cell_w = (width_ - 2 * pad) / cols;
    int icon_size = clamp_i(std::min(cell_w - (compact ? 18 : 28), compact ? 56 : 80),
                            36, compact ? 72 : 80);
    const int cell_h = icon_size + (compact ? 36 : 46);
    const int grid_avail = std::max(cell_h, height_ - bottom_reserved - grid_top - 8);
    const int needed_rows = (kAppCount + cols - 1) / cols;
    const int rows = clamp_i(grid_avail / cell_h, 1, needed_rows);
    const int per_page = rows * cols;
    const int pages = std::max(1, (kAppCount + per_page - 1) / per_page);
    home_page_ = clamp_i(home_page_, 0, pages - 1);
    const int start = home_page_ * per_page;
    const int grid_y = grid_top + std::max(0, std::min((grid_avail - rows * cell_h) / 2,
                                                           compact ? 44 : 96));

    for (int i = start; i < kAppCount && i < start + per_page; ++i) {
        const int slot = i - start;
        const int col = slot % cols;
        const int row = slot / cols;
        Rect cell{pad + col * cell_w, grid_y + row * cell_h, cell_w, cell_h};
        Rect box{cell.x + (cell_w - icon_size) / 2, cell.y + 2, icon_size, icon_size};
        const AppInfo& info = app_info(static_cast<AppId>(i));
        render_icon(c, box, info, true);
        add_hit(cell, Action::OpenApp, static_cast<AppId>(i));
    }

    if (pages > 1) {
        const int py = grid_y + rows * cell_h + 4;
        const int total_w = pages * 14;
        for (int p = 0; p < pages; ++p) {
            const bool on = p == home_page_;
            c.fill_round_rect({width_ / 2 - total_w / 2 + p * 14, py, on ? 10 : 6, 6}, 3,
                              on ? theme_.primary : theme_.outline_variant);
        }
    }

    render_dock(c, compact ? height_ - 30 - 88 : height_ - 64);
    if (compact) {
        const int pill_y = height_ - 18;
        draw_pill(c, width_ / 2 - 48, pill_y, 96, 4, theme_.on_surface_variant);
        add_hit({width_ / 2 - 80, height_ - 34, 160, 34}, Action::Home);
    }
}

void Shell::render_dock(Canvas& c, int y) {
    const bool compact = compact_ui(width_);
    const int pad = compact ? 16 : 0;
    if (compact) {
        Rect dock{pad, y, width_ - 2 * pad, 88};
        c.fill_round_rect(dock, 28, theme_.surface_container);
        const AppId ids[] = {AppId::Files, AppId::Backup, AppId::Flash, AppId::Terminal};
        const int slot = dock.w / 4;
        for (int i = 0; i < 4; ++i) {
            const int cx = dock.x + slot * i + slot / 2;
            Rect icon{cx - 24, dock.y + 10, 48, 48};
            render_icon(c, icon, app_info(ids[i]), true);
            add_hit({dock.x + slot * i, dock.y, slot, dock.h}, Action::OpenApp, ids[i]);
        }
        return;
    }

    Rect bar{0, y, width_, 64};
    c.fill_rect(bar, theme_.surface_container_high);
    c.fill_rect({0, y, width_, 1}, theme_.outline_variant);
    const int cy = y + 32;
    // Navigation cluster
    Rect home{20, cy - 20, 40, 40};
    c.fill_round_rect(home, 12, theme_.surface_container);
    draw_pill(c, home.x + 10, cy - 2, 20, 4, theme_.on_surface);
    add_hit(home, Action::Home);
    Rect back{66, cy - 20, 40, 40};
    draw_back_arrow(c, back.x + 20, cy, theme_.on_surface);
    add_hit(back, Action::Back);
    Rect recent{112, cy - 20, 40, 40};
    c.fill_round_rect(recent, 8, theme_.surface_container);
    c.fill_round_rect({recent.x + 10, recent.y + 12, 15, 18}, 3, theme_.on_surface_variant);
    c.fill_round_rect({recent.x + 17, recent.y + 9, 15, 18}, 3, theme_.on_surface);
    add_hit(recent, Action::OpenRecents);

    const AppId ids[] = {AppId::Files, AppId::Disks, AppId::Backup,
                         AppId::Flash, AppId::Terminal, AppId::Settings};
    const int shortcut_w = 6 * 48;
    int x = width_ / 2 - shortcut_w / 2;
    for (AppId id : ids) {
        Rect icon{x + 4, cy - 20, 40, 40};
        render_icon(c, icon, app_info(id), false);
        add_hit({x, cy - 24, 48, 48}, Action::OpenApp, id);
        x += 48;
    }

    const std::string clock = local_clock().time;
    const int cw = c.measure_text(clock, 14);
    c.draw_text(width_ - 24 - cw, cy - 10, clock, theme_.on_surface_variant, 14);
    c.fill_circle(width_ - 16, cy - 18, 3, theme_.error);
}

void Shell::render_icon(Canvas& c, const Rect& box, const AppInfo& info, bool labeled) {
    c.fill_round_rect(box, std::max(12, box.w / 5), info.color);
    draw_glyph(c, info.id, box.x + box.w / 2, box.y + box.h / 2, box.w / 2, ink_on(info.color));
    if (labeled) {
        const std::string label = fit(c, info.title, box.w + 20, 14);
        const int lw = c.measure_text(label, 14);
        c.draw_text(box.x + box.w / 2 - lw / 2, box.y + box.h + 4, label, theme_.on_surface, 14);
    }
}

void Shell::render_app_drawer(Canvas& c, float t) {
    const bool compact = compact_ui(width_);
    const int h = height_;
    c.fill_rect({0, 0, width_, h}, theme_.scrim.with_alpha(uint8_t(0x99 * std::max(0.0f, std::min(1.0f, t)))));
    add_hit({0, 0, width_, h}, Action::CloseDrawer);

    const int sheet_top0 = compact ? h * 22 / 100 : std::max(64, h * 12 / 100);
    const int sheet_w = compact ? width_ : std::min(width_ - 128, 760);
    const int sheet_h = h - sheet_top0 - (compact ? 0 : 24);
    const int sheet_top = sheet_top0 + int((1.0f - std::max(0.0f, std::min(1.0f, t))) * sheet_h);
    Rect sheet{(width_ - sheet_w) / 2, sheet_top, sheet_w, sheet_h};
    c.fill_round_rect(sheet, theme_.radius_xl, theme_.surface_container_low);
    add_hit(sheet, Action::None);
    draw_pill(c, sheet.x + sheet.w / 2 - 20, sheet.y + 10, 40, 4, theme_.outline_variant);

    Rect back{sheet.x + 16, sheet.y + 24, 40, 40};
    draw_back_arrow(c, back.x + 20, back.y + 20, theme_.on_surface);
    add_hit(back, Action::CloseDrawer);
    c.draw_text(sheet.x + 66, sheet.y + 30, "All apps", theme_.on_surface, 22);

    Rect search{sheet.x + 20, sheet.y + 76, sheet.w - 40, 44};
    c.fill_round_rect(search, 22, theme_.surface_container_high);
    draw_search(c, search.x + 20, search.y + 22, 7, theme_.on_surface_variant);
    c.draw_text(search.x + 40, search.y + 12,
                fit(c, "Search apps", search.w - 60, 14), theme_.on_surface_variant, 14);
    add_hit(search, Action::None);

    const int cols = compact ? 4 : 6;
    const int top = search.bottom() + 18;
    const int cw = (sheet.w - 40) / cols;
    const int icon_size = clamp_i(std::min(cw - 18, 56), 32, 60);
    const int ch = icon_size + 38;
    const int rows = std::max(1, (sheet.bottom() - 24 - top) / ch);
    const int per_page = rows * cols;
    const int pages = std::max(1, (kAppCount + per_page - 1) / per_page);
    drawer_page_ = clamp_i(drawer_page_, 0, pages - 1);
    const int start = drawer_page_ * per_page;
    const int grid_y = top + 8;

    for (int i = start; i < kAppCount && i < start + per_page; ++i) {
        const int slot = i - start;
        const int col = slot % cols;
        const int row = slot / cols;
        Rect cell{sheet.x + 20 + col * cw, grid_y + row * ch, cw, ch};
        Rect box{cell.x + (cw - icon_size) / 2, cell.y + 2, icon_size, icon_size};
        const AppId id = static_cast<AppId>(i);
        render_icon(c, box, app_info(id), true);
        add_hit(cell, Action::OpenApp, id);
    }

    if (pages > 1) {
        for (int p = 0; p < pages; ++p) {
            const bool on = p == drawer_page_;
            c.fill_round_rect({sheet.x + sheet.w / 2 - pages * 7 + p * 14, sheet.bottom() - 16,
                               on ? 10 : 6, 6},
                              3, on ? theme_.primary : theme_.outline_variant);
        }
    }
}

void Shell::render_recents(Canvas& c, float t) {
    const bool compact = compact_ui(width_);
    const float e = std::max(0.0f, std::min(1.0f, t));
    c.fill_rect({0, 0, width_, height_}, theme_.scrim.with_alpha(uint8_t(0xE8 * e)));
    add_hit({0, 0, width_, height_}, Action::CloseRecents);

    const int sb = status_height(width_);
    const int pad = compact ? 16 : 32;
    Rect back{pad, sb + 12, 40, 40};
    draw_back_arrow(c, back.x + 20, back.y + 20, theme_.on_surface);
    add_hit(back, Action::CloseRecents);
    c.draw_text(back.right() + 12, sb + 18, "Recents", theme_.on_surface, 22);

    Rect clear{width_ - pad - 92, sb + 16, 92, 34};
    c.fill_round_rect(clear, 17, theme_.surface_container_high);
    c.draw_text_centered(clear, "Clear all", theme_.on_surface, 14);
    add_hit(clear, Action::ClearRecents);

    const auto& rec = recent_apps();
    const int n = std::min<int>(3, static_cast<int>(rec.size()));
    if (n == 0) {
        Rect empty{width_ / 2 - 150, height_ / 2 - 76, 300, 140};
        c.fill_round_rect(empty, theme_.radius_xl, theme_.surface_container);
        c.stroke_round_rect(empty, theme_.radius_xl, theme_.outline_variant, 1);
        draw_pill(c, empty.x + empty.w / 2 - 18, empty.y + 22, 36, 4, theme_.outline_variant);
        c.draw_text_centered({empty.x, empty.y + 44, empty.w, 28}, "No recent items",
                             theme_.on_surface, 22);
        c.draw_text_centered({empty.x, empty.y + 82, empty.w, 20},
                             "Open an app to see it here", theme_.on_surface_variant, 14);
        return;
    }

    const int top = sb + 72 + int((1.0f - e) * 48);
    const int card_w = std::min(width_ - 2 * pad, compact ? int(width_ * 0.84) : 640);
    const int card_h = std::min(height_ - top - 40, compact ? 430 : 460);
    const int cx = (width_ - card_w) / 2;
    const int cy = top + std::max(0, (height_ - top - 40 - card_h) / 2);
    for (int i = n - 1; i >= 0; --i) {
        const AppId id = rec[static_cast<size_t>(i)];
        const AppInfo& info = app_info(id);
        Rect card{cx + i * 10, cy - i * 10, card_w, card_h};
        c.fill_round_rect(card, theme_.radius_xl, mix(theme_.surface_container, theme_.surface_container_high,
                                                     i == 0 ? 0 : 90));
        c.stroke_round_rect(card, theme_.radius_xl, theme_.outline_variant, 1);
        Rect band{card.x + 8, card.y + 8, card.w - 16, 84};
        c.fill_round_rect(band, 20, info.color.with_alpha(0x30));
        Rect icon{card.x + 22, card.y + 26, 48, 48};
        render_icon(c, icon, info, false);
        c.draw_text(card.x + 84, card.y + 26, info.title, theme_.on_surface, 22);
        c.draw_text(card.x + 84, card.y + 58, info.subtitle, theme_.on_surface_variant, 14);

        c.draw_text(card.x + 24, card.y + 112,
                    fit(c, recent_hint(id), card.w - 48, 14), theme_.on_surface_variant, 14);
        const int row_top = card.y + 144;
        const int row_count = std::max(0, std::min(6, (card.bottom() - 26 - row_top) / 38));
        for (int k = 0; k < row_count; ++k) {
            Rect row{card.x + 20, row_top + k * 38, card.w - 40, 26};
            c.fill_round_rect(row, 8, theme_.surface_container);
            c.fill_circle(row.x + 13, row.y + 13, 5,
                          mix(info.color, theme_.surface_container, 40));
            c.fill_rect({row.x + 26, row.y + 8, std::max(20, row.w / 3), 4},
                        theme_.surface_container_highest);
            c.fill_rect({row.x + 26, row.y + 16, std::max(14, row.w / 5), 3},
                        theme_.outline_variant);
        }
        add_hit(card, Action::OpenApp, id);
    }

}

void Shell::render_shade(Canvas& c, float t) {
    const bool compact = compact_ui(width_);
    const int h = height_;
    const float e = std::max(0.0f, std::min(1.0f, t));
    c.fill_rect({0, 0, width_, h}, theme_.scrim.with_alpha(uint8_t(0x99 * e)));
    add_hit({0, 0, width_, h}, Action::CloseShade);

    const int panel_margin = 0;
    const int panel_w = width_ - 2 * panel_margin;
    int panel_h = std::min(h - (compact ? 0 : 24), compact ? 620 : 420);
    if (panel_h < 360) panel_h = h;
    Rect panel{panel_margin, 0, panel_w, panel_h};
    c.set_clip({0, 0, width_, int(panel_h * e) + 1});
    c.fill_round_rect(panel, theme_.radius_xl, theme_.surface_container_low);
    add_hit(panel, Action::None);

    const int pad = compact ? 16 : 24;
    const int top = compact ? 14 : 20;
    draw_pill(c, panel.x + panel.w / 2 - 20, top - 8, 40, 4, theme_.outline_variant);
    const ClockText clock = local_clock();
    c.draw_text(panel.x + pad, top + 10, clock.time, theme_.on_surface, 22);
    c.draw_text(panel.x + pad + 74, top + 18, clock.date, theme_.on_surface_variant, 14);

    // Brightness slider
    const int slider_y = top + 54;
    draw_sun(c, panel.x + pad + 10, slider_y + 12, 18, theme_.on_surface_variant);
    Rect track{panel.x + pad + 30, slider_y + 6, panel.w - 2 * pad - 30, 12};
    c.fill_round_rect(track, 6, theme_.surface_container_highest);
    const int fill_w = track.w * 62 / 100;
    c.fill_round_rect({track.x, track.y, std::max(12, fill_w), track.h}, 6, theme_.primary);
    c.fill_circle(track.x + fill_w, track.y + 6, 8, theme_.primary);
    add_hit({track.x - 10, slider_y - 6, track.w + 20, 34}, Action::None);

    const int gap = 8;
    const int cols = compact ? 2 : 6;
    const int rows = (6 + cols - 1) / cols;
    const int notif_h = clamp_i(panel_h / 7, 48, 68);
    const int notif_block = 24 + 2 * notif_h + gap;
    const int close_h = 36;
    int tiles_top = slider_y + 34;
    const int tiles_space = panel_h - tiles_top - notif_block - close_h - top - 6;
    const int tile_h = clamp_i((tiles_space - (rows - 1) * gap) / rows, 40, 76);
    const int tile_w = (panel.w - 2 * pad - (cols - 1) * gap) / cols;

    const char* labels[6] = {"Wi-Fi", "Remote", "Theme", "GPU", "Read-only", "Language"};
    const char* states[6] = {"On", "Off", dark_ ? "Dark" : "Light", "On", "On", i18n::lang_label()};
    const bool on_state[6] = {true, false, dark_, true, true, true};
    for (int i = 0; i < 6; ++i) {
        const int col = i % cols;
        const int row = i / cols;
        Rect tile{panel.x + pad + col * (tile_w + gap), tiles_top + row * (tile_h + gap), tile_w, tile_h};
        Color bg = on_state[i] ? theme_.primary_container : theme_.surface_container_high;
        Color fg = on_state[i] ? theme_.on_primary_container : theme_.on_surface;
        if (i == 4 && on_state[i]) {
            bg = theme_.error_container;
            fg = theme_.on_error_container;
        } else if (i == 3 && on_state[i]) {
            bg = theme_.secondary_container;
            fg = theme_.on_secondary_container;
        }
        c.fill_round_rect(tile, theme_.radius_lg, bg);
        const int gx = tile.x + 20;
        const int gy = tile.y + tile_h / 2;
        if (i == 0) draw_glyph(c, AppId::Network, gx, gy, 20, fg);
        else if (i == 1) draw_monitor(c, gx, gy, 18, fg);
        else if (i == 2) draw_sun(c, gx, gy, 18, fg);
        else if (i == 3) draw_chip_icon(c, gx, gy, 22, fg);
        else if (i == 4) draw_lock(c, gx, gy, 20, fg);
        else c.draw_text(gx - 8, gy - 13, i18n::lang() == i18n::Lang::Zh ? "文" : "A", fg, 14);
        c.draw_text(tile.x + 44, gy - 20, labels[i], fg, 14);
        c.draw_text(tile.x + 44, gy, states[i], fg, 14);
        add_hit(tile, i == 2 ? Action::ToggleTheme : (i == 5 ? Action::ToggleLanguage : Action::None));
    }

    int y = tiles_top + rows * tile_h + (rows - 1) * gap + 10;
    c.draw_text(panel.x + pad, y, "Notifications", theme_.on_surface_variant, 14);
    y += 24;
    const char* n_app[2] = {"System", "GRP Backup"};
    const char* n_title[2] = {"Battery 76% - charging", "Backup finished"};
    const char* n_body[2] = {"USB-C - about 32 min to full", "userdata.img verified - 12.4 GB"};
    for (int i = 0; i < 2; ++i) {
        Rect card{panel.x + pad, y + i * (notif_h + gap), panel.w - 2 * pad, notif_h};
        c.fill_round_rect(card, theme_.radius_md, theme_.surface_container);
        Rect ic{card.x + 12, card.y + notif_h / 2 - 16, 32, 32};
        c.fill_round_rect(ic, 10, i == 0 ? theme_.primary_container : theme_.secondary_container);
        if (i == 0) draw_sun(c, ic.x + 16, ic.y + 16, 16,
                             theme_.on_primary_container);
        else draw_glyph(c, AppId::Backup, ic.x + 16, ic.y + 16, 16,
                        theme_.on_secondary_container);
        const int ty0 = card.y + (notif_h >= 60 ? 2 : 4);
        c.draw_text(card.x + 54, ty0, n_app[i], theme_.on_surface_variant, 14);
        c.draw_text(card.x + 54, ty0 + 20, fit(c, n_title[i], card.w - 70, 14),
                    theme_.on_surface, 14);
        if (notif_h >= 62) {
            c.draw_text(card.x + 54, ty0 + 40, fit(c, n_body[i], card.w - 70, 14),
                        theme_.on_surface_variant, 14);
        }
        add_hit(card, Action::None);
    }

    const int close_y = panel_h - close_h - 8;
    Rect close{panel.x + panel.w / 2 - 52, close_y, 104, close_h};
    c.fill_round_rect(close, close_h / 2, theme_.surface_container_high);
    c.draw_text_centered(close, "Close", theme_.on_surface, 14);
    add_hit(close, Action::CloseShade);
    c.clear_clip();
}

void Shell::render_app(Canvas& c, float t) {
    const bool compact = compact_ui(width_);
    const int sb = status_height(width_);
    const AppInfo& info = app_info(app_);
    render_status_bar(c);
    c.fill_rect({0, sb, width_, height_ - sb}, theme_.surface);

    const int rail_w = compact ? 0 : (width_ < 900 ? 72 : 88);
    if (rail_w > 0) {
        c.fill_rect({0, sb, rail_w, height_ - sb}, theme_.surface_container_low);
        Rect home_btn{rail_w / 2 - 20, sb + 12, 40, 40};
        c.fill_round_rect(home_btn, 12, theme_.surface_container);
        draw_pill(c, home_btn.x + 10, home_btn.y + 18, 20, 4, theme_.on_surface);
        add_hit(home_btn, Action::Home);
        const AppId rail_apps[] = {AppId::Files, AppId::Disks, AppId::Backup,
                                   AppId::Flash, AppId::Terminal, AppId::Settings};
        int ry = sb + 76;
        for (AppId id : rail_apps) {
            Rect box{rail_w / 2 - 20, ry, 40, 40};
            render_icon(c, box, app_info(id), false);
            add_hit({rail_w / 2 - 24, ry - 2, 48, 48}, Action::OpenApp, id);
            ry += 54;
        }
    }

    const int bar_h = compact ? 56 : 64;
    const int pad = compact ? 12 : 24;
    Rect back{rail_w + 8, sb + bar_h / 2 - 20, 40, 40};
    draw_back_arrow(c, back.x + 20, back.y + 20, theme_.on_surface);
    add_hit(back, Action::Back);
    c.draw_text(rail_w + 56, sb + (bar_h - 28) / 2, info.title, theme_.on_surface, 22);
    if (!compact) {
        const std::string sub = fit(c, info.subtitle, 160, 14);
        const int sw = c.measure_text(sub, 14);
        Rect chip{width_ - pad - sw - 24, sb + bar_h / 2 - 14, sw + 24, 28};
        c.fill_round_rect(chip, 14, theme_.secondary_container);
        c.draw_text_centered(chip, sub, theme_.on_secondary_container, 14);
    }
    c.fill_rect({rail_w, sb + bar_h, width_ - rail_w, 1}, theme_.outline_variant);

    Rect body{rail_w + pad, sb + bar_h + 1 + (compact ? 10 : 16),
              width_ - rail_w - 2 * pad,
              height_ - (sb + bar_h + 1 + (compact ? 10 : 16)) - (compact ? 10 : 16)};
    if (body.h > 40 && body.w > 80) render_app_content(c, body);
    const float e = std::max(0.0f, std::min(1.0f, t));
    if (e < 0.999f) c.fill_rect({0, 0, width_, height_}, theme_.surface.with_alpha(uint8_t((1.0f - e) * 220)));
}

void Shell::render_app_content(Canvas& c, const Rect& body) {
    const bool wide = body.w >= 640;
    const Color card = theme_.surface_container_low;
    const Color card_hi = theme_.surface_container;
    const Color dim = theme_.on_surface_variant;

    switch (app_) {
        case AppId::Files: {
            if (!files_loaded_) refresh_files();
            Rect side;
            Rect list;
            if (wide) {
                side = {body.x, body.y, std::max(180, body.w / 3 - 8), body.h};
                list = {side.right() + 12, body.y, body.w - side.w - 12, body.h};
            } else {
                side = {body.x, body.y, body.w, 38};
                list = {body.x, body.y + 48, body.w, body.h - 48};
            }
            struct Loc { const char* name; const char* path; };
            const Loc locs[4] = {{"Internal", "/"}, {"SD card", "/sdcard"},
                                 {"USB", "/mnt"}, {"Mounts", "/mnt"}};
            const int active = 0;
            if (wide) {
                c.fill_round_rect(side, theme_.radius_lg, card);
                c.draw_text(side.x + 16, side.y + 16, "LOCATIONS", dim, 14);
                for (int i = 0; i < 4; ++i) {
                    Rect row{side.x + 8, side.y + 44 + i * 48, side.w - 16, 40};
                    if (i == active) c.fill_round_rect(row, theme_.radius_md, theme_.primary_container);
                    c.draw_text(row.x + 12, row.y + 10, locs[i].name,
                                i == active ? theme_.on_primary_container : theme_.on_surface, 14);
                    add_hit_path(row, locs[i].path);
                }
            } else {
                for (int i = 0; i < 4; ++i) {
                    Rect chip{side.x + i * (side.w / 4), side.y, side.w / 4 - 6, side.h};
                    c.fill_round_rect(chip, theme_.radius_md, i == active ? theme_.primary_container : card_hi);
                    c.draw_text_centered(chip, locs[i].name,
                                         i == active ? theme_.on_primary_container : theme_.on_surface, 14);
                    add_hit_path(chip, locs[i].path);
                }
            }
            c.fill_round_rect(list, theme_.radius_lg, card);
            c.draw_text(list.x + 16, list.y + 12,
                        fit(c, files_path_, list.w - 32, 14), dim, 14);
            c.draw_text(list.x + 16, list.y + 38,
                        fit(c, base_name(files_path_), list.w - 32, 22), theme_.on_surface, 22);
            const int rows = std::max(0, std::min<int>(100, (list.h - 116) / 44));
            for (int i = 0; i < rows && i < int(files_entries_.size()); ++i) {
                const FileEntry& e = files_entries_[size_t(i)];
                Rect row{list.x + 8, list.y + 84 + i * 44, list.w - 16, 40};
                if (i % 2 == 0) c.fill_round_rect(row, theme_.radius_sm, card_hi);
                Rect icon{row.x + 8, row.y + 8, 24, 24};
                c.fill_round_rect(icon, 6, e.is_dir ? theme_.primary_container : theme_.surface_container_highest);
                if (e.is_dir) {
                    c.fill_round_rect({icon.x + 5, icon.y + 8, 14, 9}, 3, theme_.primary);
                } else {
                    c.fill_round_rect({icon.x + 6, icon.y + 5, 12, 15}, 2, theme_.on_surface_variant);
                }
                c.draw_text(row.x + 42, row.y + 9,
                            fit(c, e.name, row.w - 190, 14), theme_.on_surface, 14);
                if (!e.is_dir) {
                    const std::string sz = human_bytes(e.size);
                    c.draw_text(row.right() - 12 - c.measure_text(sz, 14), row.y + 9, sz, dim, 14);
                }
                if (e.is_dir) add_hit_path(row, e.path);
            }
            if (files_entries_.empty()) {
                c.draw_text_centered({list.x, list.y + 100, list.w, 40},
                                     "Empty folder", dim, 14);
            }
            if (list.h > 180) {
                c.fill_rect({list.x + 16, list.bottom() - 40, list.w - 32, 1}, theme_.outline_variant);
                char buf[96];
                std::snprintf(buf, sizeof(buf), "%zu items", files_entries_.size());
                c.draw_text(list.x + 16, list.bottom() - 30, buf, dim, 14);
            }
            break;
        }
        case AppId::Disks: {
            const auto blocks = list_blocks(16);
            c.draw_text(body.x, body.y, "Block devices", theme_.on_surface, 22);
            char sub[96];
            std::snprintf(sub, sizeof(sub), "%zu devices - /proc/partitions", blocks.size());
            c.draw_text(body.x, body.y + 30, sub, dim, 14);
            int ly = body.y + 58;
            const int row_h = 34;
            for (size_t i = 0; i < blocks.size() && ly + row_h < body.bottom() - 44; ++i) {
                const BlockInfo& b = blocks[i];
                Rect row{body.x, ly, body.w, row_h};
                if (i % 2 == 0) c.fill_round_rect(row, theme_.radius_sm, card);
                c.fill_circle(row.x + 14, row.y + 17, 5,
                              b.read_only ? theme_.outline : theme_.primary);
                c.draw_text(row.x + 28, row.y + 7, fit(c, b.name, row.w / 3, 14), theme_.on_surface, 14);
                const std::string sz = human_bytes(b.bytes);
                c.draw_text(row.x + row.w / 3 + 12, row.y + 7, sz, dim, 14);
                const std::string mode = b.read_only ? "ro" : "rw";
                c.draw_text(row.right() - 20 - c.measure_text(mode, 14), row.y + 7, mode,
                            b.read_only ? dim : theme_.primary, 14);
                ly += row_h;
            }
            if (blocks.empty()) {
                c.draw_text_centered({body.x, body.y + 80, body.w, 40},
                                     "No block devices", dim, 14);
            }
            const char* actions[3] = {"Refresh", "Verify", "Backup GPT"};
            int ax = body.x;
            for (int i = 0; i < 3; ++i) {
                Rect chip{ax, body.bottom() - 38, 104, 30};
                c.stroke_round_rect(chip, 15, theme_.outline, 1);
                c.draw_text_centered(chip, actions[i], theme_.on_surface_variant, 14);
                ax += 112;
            }
            break;
        }
        case AppId::Backup: {
            c.draw_text(body.x, body.y, "Backup targets", theme_.on_surface, 22);
            c.draw_text(body.x, body.y + 30, "Choose where the archive should be written", dim, 14);
            const char* names[3] = {"USB drive", "SD card", "Remote (SFTP)"};
            const char* subs[3] = {"32.4 GB free - sdb1", "12.1 GB free - mmcblk1p1",
                                   "192.168.1.20 - network"};
            for (int i = 0; i < 3; ++i) {
                Rect row{body.x, body.y + 52 + i * 72, body.w, 64};
                c.fill_round_rect(row, theme_.radius_md, i == 0 ? theme_.primary_container : card);
                if (i == 0) c.stroke_round_rect(row, theme_.radius_md, theme_.primary, 1);
                draw_glyph(c, i == 2 ? AppId::Network : AppId::Disks, row.x + 32, row.y + 32, 24,
                           i == 0 ? theme_.on_primary_container : theme_.on_surface);
                c.draw_text(row.x + 60, row.y + 12, names[i], theme_.on_surface, 14);
                c.draw_text(row.x + 60, row.y + 34, subs[i], dim, 14);
                Rect radio{row.right() - 40, row.y + 22, 20, 20};
                c.stroke_round_rect(radio, 10, theme_.outline, 2);
                if (i == 0) c.fill_circle(radio.x + 10, radio.y + 10, 6, theme_.primary);
            }
            int oy = body.y + 52 + 3 * 72 + 4;
            if (body.bottom() - oy > 120) {
                Rect opts{body.x, oy, body.w, 86};
                c.fill_round_rect(opts, theme_.radius_lg, card);
                c.draw_text(opts.x + 16, opts.y + 12, "Data + apps - 12.6 GB estimated", theme_.on_surface, 14);
                c.draw_text(opts.x + 16, opts.y + 34, "Verify after write - compress with zstd", dim, 14);
                c.draw_text(opts.x + 16, opts.y + 56, "Rollback point: grp/2026-11-27-2058", dim, 14);
            }
            Rect start{body.x, body.bottom() - 44, 168, 40};
            c.fill_round_rect(start, 20, theme_.primary);
            c.draw_text_centered(start, "Start backup", theme_.on_primary, 14);
            break;
        }
        case AppId::Flash: {
            const int drop_h = clamp_i(body.h * 42 / 100, 120, 190);
            Rect drop{body.x, body.y, body.w, drop_h};
            c.fill_round_rect(drop, theme_.radius_xl, card);
            c.stroke_round_rect(drop.inset(2, 2), theme_.radius_xl, theme_.outline, 1);
            draw_glyph(c, AppId::Flash, drop.x + drop.w / 2, drop.y + drop_h / 2 - 18, 34,
                       theme_.primary);
            c.draw_text_centered({drop.x, drop.y + drop_h / 2 + 8, drop.w, 28},
                                 "Drop image here", theme_.on_surface, 22);
            c.draw_text_centered({drop.x, drop.y + drop_h / 2 + 38, drop.w, 20},
                                 "or choose a file from storage", dim, 14);
            Rect choose{drop.x + drop.w / 2 - 64, drop.bottom() - 34, 128, 28};
            c.fill_round_rect(choose, 14, theme_.secondary_container);
            c.draw_text_centered(choose, "Choose file", theme_.on_secondary_container, 14);

            Rect pre{body.x, drop.bottom() + 12, body.w, std::min(250, body.bottom() - drop.bottom() - 56)};
            if (pre.h > 80) {
                c.fill_round_rect(pre, theme_.radius_lg, card);
                c.draw_text(pre.x + 16, pre.y + 12, "PREFLIGHT", dim, 14);
                const char* keys[6] = {"Device", "Target", "Image", "SHA256", "Battery", "AVB"};
                const char* vals[6] = {"EEBBK S6 (SM7150P)", "recovery", "recovery.img - 96 MB",
                                       "verified", "76% - ok", "enabled (orange)"};
                const int rows = std::max(0, std::min(6, (pre.h - 44) / 30));
                for (int i = 0; i < rows; ++i) {
                    draw_kv(c, pre.x + 16, pre.y + 38 + i * 30, pre.w - 32, keys[i], vals[i],
                            dim, i == 3 || i == 4 ? theme_.primary : theme_.on_surface);
                }
            }
            Rect flash{body.x, body.bottom() - 40, 150, 38};
            c.fill_round_rect(flash, 19, theme_.error_container);
            c.draw_text_centered(flash, "Flash image", theme_.on_error_container, 14);
            break;
        }
        case AppId::Terminal: {
            Rect term{body.x, body.y, body.w, body.h - 44};
            c.fill_round_rect(term, theme_.radius_lg, Color::hex(0x0B0E12));
            c.stroke_round_rect(term, theme_.radius_lg, theme_.outline_variant, 1);
            c.fill_circle(term.x + 18, term.y + 18, 5, theme_.error);
            c.fill_circle(term.x + 36, term.y + 18, 5, theme_.tertiary);
            c.fill_circle(term.x + 54, term.y + 18, 5, theme_.primary);
            c.fill_rect({term.x + 1, term.y + 34, term.w - 2, 1}, Color::hex(0x252A33));
            const char* lines[7] = {
                "grp:/ # uname -a",
                "Linux 4.14.190-perf+ aarch64",
                "grp:/ # ls /dev/block/by-name",
                "boot  dtbo  misc  super  userdata",
                "grp:/ # cat /proc/partitions",
                "8 0 62517248 sda",
                "grp:/ # ",
            };
            const int max_lines = std::max(0, (term.h - 50) / 30);
            for (int i = 0; i < 7 && i < max_lines; ++i) {
                const std::string line = fit(c, lines[i], term.w - 40, 14);
                c.draw_text(term.x + 18, term.y + 46 + i * 30, line, Color::hex(0xD7E3F4), 14);
                if (i == 6) {
                    const int cw = c.measure_text(line, 14);
                    c.fill_rect({term.x + 20 + cw, term.y + 46 + i * 30, 8, 16}, theme_.primary);
                }
            }
            const char* chips[3] = {"root", "aarch64", "read-write"};
            int x = body.x;
            for (int i = 0; i < 3; ++i) {
                Rect chip{x, body.bottom() - 34, 96, 28};
                c.fill_round_rect(chip, 14, theme_.surface_container_high);
                c.draw_text_centered(chip, chips[i], theme_.on_surface_variant, 14);
                x += 104;
            }
            break;
        }
        case AppId::Settings: {
            Rect panel_rect{body.x, body.y, body.w, std::min(body.h, 6 * 56 + 16)};
            c.fill_round_rect(panel_rect, theme_.radius_lg, card);
            struct Row { const char* label; const char* value; AppId icon; bool toggle; bool on; };
            const Row rows[6] = {
                {"Appearance", dark_ ? "Dark" : "Light", AppId::Settings, true, dark_},
                {"Display", "1600x2176 @60", AppId::About, false, false},
                {"Network", "Wi-Fi - connected", AppId::Network, false, false},
                {"Security", "PIN set", AppId::Disks, false, false},
                {"Storage", "52% used", AppId::Files, false, false},
                {"About", "GRP 0.1.0", AppId::About, false, false},
            };
            const int n = std::max(0, std::min(6, (panel_rect.h - 8) / 56));
            for (int i = 0; i < n; ++i) {
                Rect row{panel_rect.x + 8, panel_rect.y + 8 + i * 56, panel_rect.w - 16, 50};
                if (i == 0) c.fill_round_rect(row, theme_.radius_md, theme_.surface_container);
                Rect icon{row.x + 8, row.y + 8, 34, 34};
                c.fill_round_rect(icon, 10, app_info(rows[i].icon).color.with_alpha(0x35));
                draw_glyph(c, rows[i].icon, icon.x + 17, icon.y + 17, 17,
                           app_info(rows[i].icon).color);
                c.draw_text(row.x + 54, row.y + 15, rows[i].label, theme_.on_surface, 14);
                if (rows[i].toggle) {
                    draw_switch(c, row.right() - 52, row.y + 14, rows[i].on, theme_);
                    add_hit(row, Action::ToggleTheme);
                } else {
                    const std::string value = rows[i].value;
                    c.draw_text(row.right() - 26 - c.measure_text(value, 14), row.y + 15, value, dim, 14);
                    draw_chevron(c, row.right() - 16, row.y + 25, dim);
                }
            }
            break;
        }
        case AppId::Network: {
            Rect head{body.x, body.y, body.w, 56};
            c.fill_round_rect(head, theme_.radius_lg, card);
            draw_glyph(c, AppId::Network, head.x + 30, head.y + 28, 22, theme_.primary);
            c.draw_text(head.x + 52, head.y + 10, "Wi-Fi", theme_.on_surface, 14);
            c.draw_text(head.x + 52, head.y + 30, "GRP-5G - connected", dim, 14);
            draw_switch(c, head.right() - 56, head.y + 17, true, theme_);
            Rect list{body.x, body.y + 68, body.w, body.h - 68 - 44};
            c.fill_round_rect(list, theme_.radius_lg, card);
            const char* nets[5] = {"GRP-5G", "HomeNet", "Recovery-AP", "Neighbor", "printer"};
            const char* meta[5] = {"Connected - WPA3", "Saved - WPA2", "Open", "WPA2", "WPA2"};
            const int rows = std::max(0, std::min(5, (list.h - 16) / 52));
            for (int i = 0; i < rows; ++i) {
                Rect row{list.x + 8, list.y + 8 + i * 52, list.w - 16, 46};
                if (i == 0) c.fill_round_rect(row, theme_.radius_md, theme_.surface_container);
                draw_wifi(c, row.x + 26, row.y + 14, 20, i == 0 ? theme_.primary : dim);
                c.draw_text(row.x + 48, row.y + 8, nets[i], theme_.on_surface, 14);
                c.draw_text(row.x + 48, row.y + 26, meta[i], dim, 14);
                if (i == 2) {
                    const std::string lock = "open";
                    c.draw_text(row.right() - 16 - c.measure_text(lock, 14), row.y + 16, lock, dim, 14);
                }
            }
            Rect scan{body.x, body.bottom() - 36, 104, 32};
            c.stroke_round_rect(scan, 16, theme_.outline, 1);
            c.draw_text_centered(scan, "Scan", theme_.on_surface_variant, 14);
            break;
        }
        case AppId::Logs: {
            const char* chips[4] = {"All", "Info", "Warn", "Error"};
            int x = body.x;
            for (int i = 0; i < 4; ++i) {
                Rect chip{x, body.y, 72, 30};
                c.fill_round_rect(chip, 15, i == 0 ? theme_.primary_container : theme_.surface_container_high);
                c.draw_text_centered(chip, chips[i], i == 0 ? theme_.on_primary_container : dim, 14);
                x += 80;
            }
            Rect log{body.x, body.y + 42, body.w, body.h - 42};
            c.fill_round_rect(log, theme_.radius_lg, Color::hex(dark_ ? 0x0C0F14 : 0xFFFFFF));
            c.stroke_round_rect(log, theme_.radius_lg, theme_.outline_variant, 1);
            const char* times[9] = {"20:58:12", "20:58:12", "20:58:13", "20:58:14",
                                    "20:58:14", "20:58:15", "20:58:16", "20:58:18", "20:58:19"};
            const char* lv[9] = {"I", "I", "I", "I", "W", "I", "I", "I", "E"};
            const char* msgs[9] = {
                "grp-shell started (pid 421)",
                "storage: /dev/sda1 mounted ro",
                "backup: target usb0 ready",
                "flash: preflight passed",
                "warn: battery below 80%",
                "net: wlan0 link up",
                "gpu: kgsl probe ok",
                "audit: mount /system ro",
                "err: sdcard not present",
            };
            const int rows = std::max(0, std::min(9, (log.h - 16) / 30));
            for (int i = 0; i < rows; ++i) {
                const int ly = log.y + 10 + i * 30;
                c.draw_text(log.x + 14, ly, times[i], dim, 14);
                const char* l = lv[i];
                const Color lc = l[0] == 'E' ? theme_.error : (l[0] == 'W' ? theme_.tertiary : theme_.primary);
                c.draw_text(log.x + 88, ly, l, lc, 14);
                c.draw_text(log.x + 108, ly, fit(c, msgs[i], log.w - 126, 14), theme_.on_surface, 14);
            }
            break;
        }
        case AppId::About: {
            Rect hero{body.x, body.y, body.w, 96};
            c.fill_round_rect(hero, theme_.radius_lg, theme_.primary_container);
            Rect mark{hero.x + 18, hero.y + 18, 60, 60};
            c.fill_round_rect(mark, 18, theme_.primary);
            c.draw_text_centered(mark, "GRP", theme_.on_primary, 14);
            c.draw_text(hero.x + 94, hero.y + 20, "Geek Recovery", theme_.on_primary_container, 22);
            c.draw_text(hero.x + 94, hero.y + 54,
                        fit(c, "Project - mini PE for recovery", hero.w - 110, 14),
                        theme_.on_primary_container, 14);
            int y = hero.bottom() + 12;
            const DeviceInfo di = query_device_info();
            const char* keys[10] = {"Device", "SoC", "GPU", "Display", "Storage",
                                    "Kernel", "GRP", "Build", "AVB", "License"};
            const std::string soc = di.soc.empty() ? "SM7150P" : di.soc;
            const std::string gpu = di.gpu.empty() ? "Adreno 618" : di.gpu;
            const std::string disp = di.display.empty() ? "1600x2176 @60" : di.display;
            const std::string rec = di.recovery.empty() ? "96 MiB" : di.recovery;
            const std::string kernel = di.kernel.empty() ? "4.14.190-perf+" : di.kernel;
            const std::string vals[10] = {"EEBBK S6", soc, gpu, disp,
                                          std::string("A-only, recovery ") + rec,
                                          kernel, "0.1.0", "grp-2026.11.27",
                                          "enabled (orange)", "GPL-3.0-or-later"};
            for (int i = 0; i < 10 && y + 34 < body.bottom(); ++i) {
                Rect row{body.x, y, body.w, 32};
                if (i % 2 == 0) c.fill_round_rect(row, theme_.radius_sm, card);
                draw_kv(c, row.x + 14, row.y + 6, row.w - 28, keys[i], vals[i].c_str(), dim, theme_.on_surface);
                y += 32;
            }
            break;
        }
        default:
            break;
    }
}

void Shell::draw_glyph(Canvas& c, AppId id, int cx, int cy, int size, Color color) {
    const int s = std::max(10, size);
    const int th = std::max(2, s / 10);
    switch (id) {
        case AppId::Files: {
            const int w = s;
            const int h = s * 3 / 5;
            c.fill_round_rect({cx - w / 2, cy - h / 2, w, h}, std::max(3, s / 8), color);
            c.fill_round_rect({cx - w / 2, cy - h / 2 - s / 6, w * 2 / 5, s / 4},
                              std::max(2, s / 14), color);
            break;
        }
        case AppId::Disks:
            draw_ring(c, cx, cy, s / 2, color, th);
            c.fill_circle(cx, cy, std::max(2, s / 10), color);
            break;
        case AppId::Backup:
            c.draw_line(cx, cy + s / 4, cx, cy - s / 3, color, th);
            c.draw_line(cx, cy - s / 3, cx - s / 4, cy - s / 12, color, th);
            c.draw_line(cx, cy - s / 3, cx + s / 4, cy - s / 12, color, th);
            c.draw_line(cx - s / 3, cy + s / 2, cx + s / 3, cy + s / 2, color, th);
            break;
        case AppId::Flash:
            c.draw_line(cx + s / 6, cy - s / 2, cx - s / 5, cy + s / 12, color, th);
            c.draw_line(cx - s / 5, cy + s / 12, cx + s / 10, cy + s / 12, color, th);
            c.draw_line(cx + s / 10, cy + s / 12, cx - s / 7, cy + s / 2, color, th);
            break;
        case AppId::Terminal:
            c.draw_line(cx - s / 3, cy - s / 4, cx - s / 12, cy, color, th);
            c.draw_line(cx - s / 12, cy, cx - s / 3, cy + s / 4, color, th);
            c.draw_line(cx + s / 12, cy + s / 4, cx + s / 3, cy + s / 4, color, th);
            break;
        case AppId::Settings: {
            draw_ring(c, cx, cy, s / 3, color, th);
            for (int i = 0; i < 8; ++i) {
                const double a = i * kPi / 4.0;
                const int r0 = s / 3 + 2;
                const int r1 = s / 2;
                c.draw_line(cx + static_cast<int>(std::lround(r0 * std::cos(a))),
                            cy + static_cast<int>(std::lround(r0 * std::sin(a))),
                            cx + static_cast<int>(std::lround(r1 * std::cos(a))),
                            cy + static_cast<int>(std::lround(r1 * std::sin(a))), color, th);
            }
            break;
        }
        case AppId::Network:
            draw_wifi(c, cx, cy - s / 4, s, color);
            break;
        case AppId::Logs:
            for (int i = 0; i < 3; ++i) {
                const int ly = cy - s / 3 + i * s / 3;
                c.fill_circle(cx - s / 2, ly + 4, std::max(1, th / 2), color);
                c.draw_line(cx - s / 3, ly + 4, cx + s / 2, ly + 4, color, th);
            }
            break;
        case AppId::About:
            draw_ring(c, cx, cy, s / 2, color, th);
            c.fill_circle(cx, cy - s / 6, std::max(2, s / 12), color);
            c.draw_line(cx, cy - s / 24, cx, cy + s / 4, color, th);
            break;
        default:
            break;
    }
}

void Shell::draw_back_arrow(Canvas& c, int x, int y, Color color) {
    c.draw_line(x + 10, y - 9, x, y, color, 2);
    c.draw_line(x, y, x + 10, y + 9, color, 2);
    c.draw_line(x + 1, y, x + 18, y, color, 2);
}

void Shell::draw_pill(Canvas& c, int x, int y, int w, int h, Color color) {
    c.fill_round_rect({x, y, w, h}, std::max(1, h / 2), color);
}

bool Shell::on_pointer_down(int x, int y) {
    pointer_x_ = x;
    pointer_y_ = y;
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
        if (it->r.contains(x, y)) {
            dispatch(*it);
            return true;
        }
    }
    return false;
}

void Shell::on_pointer_move(int x, int y) {
    pointer_x_ = x;
    pointer_y_ = y;
}

void Shell::on_pointer_up(int x, int y) {
    pointer_x_ = x;
    pointer_y_ = y;
}

void Shell::on_key(Key key) {
    switch (key) {
        case Key::Back:
        case Key::Escape:
            if (shade_open_) shade_open_ = false;
            else if (drawer_open_) drawer_open_ = false;
            else if (recents_open_) recents_open_ = false;
            else if (app_ == AppId::Files && files_path_ != "/") {
                files_path_ = parent_path(files_path_);
                files_loaded_ = false;
            } else if (app_ != AppId::Count) {
                app_ = AppId::Count;
            }
            break;
        case Key::Home:
            app_ = AppId::Count;
            drawer_open_ = recents_open_ = shade_open_ = false;
            break;
        case Key::Recents:
        case Key::R:
            app_ = AppId::Count;
            shade_open_ = false;
            drawer_open_ = false;
            recents_open_ = !recents_open_;
            break;
        case Key::Tab:
        case Key::D:
            app_ = AppId::Count;
            shade_open_ = false;
            recents_open_ = false;
            drawer_open_ = !drawer_open_;
            break;
        case Key::T:
            dark_ = !dark_;
            theme_ = make_theme(dark_);
            break;
        case Key::S:
            shade_open_ = !shade_open_;
            drawer_open_ = false;
            recents_open_ = false;
            break;
        case Key::L:
            i18n::toggle();
            break;
        case Key::Q:
            app_ = AppId::Count;
            drawer_open_ = recents_open_ = shade_open_ = false;
            break;
        case Key::Left:
            if (drawer_open_) --drawer_page_;
            else if (app_ == AppId::Count) --home_page_;
            break;
        case Key::Right:
            if (drawer_open_) ++drawer_page_;
            else if (app_ == AppId::Count) ++home_page_;
            break;
        default:
            break;
    }
}

}  // namespace grp
