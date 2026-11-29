#pragma once
#include <cstdint>
#include <string>

namespace grp {

class DrmDisplay {
 public:
    DrmDisplay() = default;
    ~DrmDisplay();
    DrmDisplay(const DrmDisplay&) = delete;
    DrmDisplay& operator=(const DrmDisplay&) = delete;

    bool open(const char* path = "/dev/dri/card0");
    bool present(const uint32_t* pixels, int width, int height);
    void close();

    int width() const { return width_; }
    int fb_width() const { return fb_w_; }
    int fb_height() const { return fb_h_; }
    int height() const { return height_; }
    const std::string& error() const { return error_; }

 private:
    bool set_error(const char* what);
    bool find_connector();
    bool create_framebuffer(int width, int height);

    int fd_ = -1;
    uint32_t connector_id_ = 0;
    uint32_t crtc_id_ = 0;
    uint32_t plane_id_ = 0;
    uint32_t fb_id_ = 0;
    uint32_t handle_ = 0;
    uint32_t pitch_ = 0;
    uint64_t size_ = 0;
    uint8_t* map_ = nullptr;
    int width_ = 0;
    int height_ = 0;
    int fb_w_ = 0;
    int fb_h_ = 0;
    bool master_ = false;
    std::string error_;
};

}  // namespace grp
