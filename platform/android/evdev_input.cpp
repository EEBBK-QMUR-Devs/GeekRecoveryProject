#include "evdev_input.h"

#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>

namespace grp {

namespace {
int scale(int v, int from, int to) {
    if (from <= 0) return 0;
    int r = int64_t(v) * to / from;
    return r < 0 ? 0 : (r >= to ? to - 1 : r);
}
}  // namespace

EvdevInput::~EvdevInput() { close(); }

bool EvdevInput::open(int screen_w, int screen_h) {
    touch_fd_ = ::open("/dev/input/event2", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    key_fd0_ = ::open("/dev/input/event0", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    key_fd5_ = ::open("/dev/input/event5", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    (void)screen_w;
    (void)screen_h;
    return touch_fd_ >= 0;
}

void EvdevInput::handle_event(Shell& shell, int type, int code, int value, int screen_w, int screen_h) {
    if (type == EV_ABS) {
        if (code == ABS_MT_POSITION_X || code == ABS_X) {
            touch_x_ = value;
            if (reported_down_) moved_ = true;
        } else if (code == ABS_MT_POSITION_Y || code == ABS_Y) {
            touch_y_ = value;
            if (reported_down_) moved_ = true;
        }
    } else if (type == EV_KEY && code == BTN_TOUCH) {
        if (value) {
            touching_ = true;
            touch_start_x_ = touch_x_;
            touch_start_y_ = touch_y_;
        } else {
            touching_ = false;
            if (reported_down_) {
                shell.on_pointer_up(scale(touch_x_, 1600, screen_w), scale(touch_y_, 2176, screen_h));
                reported_down_ = false;
            }
        }
    } else if (type == EV_KEY && value == 1) {
        switch (code) {
            case KEY_BACK: shell.on_key(Key::Back); break;
            case KEY_HOMEPAGE: shell.on_key(Key::Home); break;
            case KEY_APPSELECT: shell.on_key(Key::Recents); break;
            case KEY_POWER: break;
            default: break;
        }
    } else if (type == EV_SYN && code == SYN_REPORT) {
        if (touching_ && !reported_down_) {
            shell.on_pointer_down(scale(touch_x_, 1600, screen_w), scale(touch_y_, 2176, screen_h));
            reported_down_ = true;
            moved_ = false;
        } else if (touching_ && reported_down_ && moved_) {
            shell.on_pointer_move(scale(touch_x_, 1600, screen_w), scale(touch_y_, 2176, screen_h));
            moved_ = false;
        }
    }
}

bool EvdevInput::poll(Shell& shell, int timeout_ms) {
    pollfd fds[3] = {{touch_fd_, POLLIN, 0}, {key_fd0_, POLLIN, 0}, {key_fd5_, POLLIN, 0}};
    const int n = ::poll(fds, 3, timeout_ms);
    if (n <= 0) return false;
    bool any = false;
    for (int i = 0; i < 3; ++i) {
        if (!(fds[i].revents & POLLIN) || fds[i].fd < 0) continue;
        input_event ev[16];
        ssize_t got;
        while ((got = ::read(fds[i].fd, ev, sizeof(ev))) > 0) {
            const int count = int(got / sizeof(input_event));
            for (int k = 0; k < count; ++k) {
                handle_event(shell, ev[k].type, ev[k].code, ev[k].value, shell.width(), shell.height());
                any = true;
            }
        }
    }
    return any;
}

void EvdevInput::close() {
    if (touch_fd_ >= 0) ::close(touch_fd_);
    if (key_fd0_ >= 0) ::close(key_fd0_);
    if (key_fd5_ >= 0) ::close(key_fd5_);
    touch_fd_ = key_fd0_ = key_fd5_ = -1;
}

}  // namespace grp
