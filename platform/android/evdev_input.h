#pragma once
#include "grp/ui/shell.h"

namespace grp {

class EvdevInput {
 public:
    EvdevInput() = default;
    ~EvdevInput();
    bool open(int screen_w, int screen_h);
    // Wait up to timeout_ms; dispatch events to shell. Returns true if an event was dispatched.
    bool poll(Shell& shell, int timeout_ms);

 private:
    void handle_event(Shell& shell, int type, int code, int value, int screen_w, int screen_h);
    void flush_touch(Shell& shell, int screen_w, int screen_h);
    void close();

    int touch_fd_ = -1;
    int key_fd0_ = -1;
    int key_fd5_ = -1;
    int touch_x_ = 0;
    int touch_y_ = 0;
    int touch_start_x_ = 0;
    int touch_start_y_ = 0;
    bool touching_ = false;
    bool reported_down_ = false;
    bool moved_ = false;
};

}  // namespace grp
