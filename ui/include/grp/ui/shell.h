#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "grp/core/sysinfo.h"

#include "grp/core/geometry.h"
#include "grp/ui/canvas.h"
#include "grp/ui/theme.h"

namespace grp {

enum class AppId {
    Files, Disks, Backup, Flash, Terminal, Settings, Network, Logs, About, Count
};

enum class Key {
    None, Back, Home, Recents, Escape, Tab, Enter, Left, Right, Up, Down, T, R, D, S, Q, L
};

struct AppInfo {
    AppId id;
    const char* title;
    const char* subtitle;
    Color color;
    char glyph;
};

const AppInfo& app_info(AppId id);

class Shell {
 public:
    Shell();
    void resize(int width, int height);
    void render(Canvas& c);
    void set_animations(bool on) { animations_enabled_ = on; }
    void tick(uint64_t now_ms);
    bool animating() const;

    bool on_pointer_down(int x, int y);
    void on_pointer_move(int x, int y);
    void on_pointer_up(int x, int y);
    void on_key(Key key);

    int width() const { return width_; }
    int height() const { return height_; }
    bool dark() const { return dark_; }
    const Theme& theme() const { return theme_; }
    AppId current_app() const { return app_; }

 private:
    enum class Action {
        None, OpenApp, OpenDrawer, CloseDrawer, OpenRecents, CloseRecents,
        OpenShade, CloseShade, Back, Home, ToggleTheme, ToggleLanguage, ClearRecents, OpenPath
    };
    struct Hit { Rect r; Action action; AppId app = AppId::Count; std::string path; };

    void add_hit(const Rect& r, Action a, AppId app = AppId::Count);
    void add_hit_path(const Rect& r, const std::string& path);
    void dispatch(const Hit& h);
    void render_status_bar(Canvas& c);
    void render_home(Canvas& c);
    void render_dock(Canvas& c, int y);
    void render_app_drawer(Canvas& c, float t);
    void render_recents(Canvas& c, float t);
    void render_shade(Canvas& c, float t);
    void render_app(Canvas& c, float t);
    void render_app_content(Canvas& c, const Rect& body);
    void render_icon(Canvas& c, const Rect& box, const AppInfo& info, bool labeled);
    void draw_glyph(Canvas& c, AppId id, int cx, int cy, int size, Color color);
    void draw_back_arrow(Canvas& c, int x, int y, Color color);
    void draw_pill(Canvas& c, int x, int y, int w, int h, Color color);

    int width_ = 800;
    int height_ = 1088;
    bool dark_ = true;
    Theme theme_ = dark_theme();
    AppId app_ = AppId::Count;
    bool drawer_open_ = false;
    bool recents_open_ = false;
    bool shade_open_ = false;
    int home_page_ = 0;
    int drawer_page_ = 0;
    float drawer_anim_ = 0.0f;
    float shade_anim_ = 0.0f;
    float recents_anim_ = 0.0f;
    float app_anim_ = 0.0f;
    uint64_t last_tick_ms_ = 0;
    bool animations_enabled_ = false;
    std::string files_path_ = "/";
    std::vector<FileEntry> files_entries_;
    bool files_loaded_ = false;
    Canvas home_cache_{1, 1};
    bool home_cache_valid_ = false;
    void refresh_files();
    int pointer_x_ = 0;
    int pointer_y_ = 0;
    std::vector<Hit> hits_;
};

}  // namespace grp
