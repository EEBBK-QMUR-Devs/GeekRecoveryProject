#include "drm_display.h"

#include <drm/drm.h>
#include <drm/drm_fourcc.h>
#include <drm/drm_mode.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <cmath>
#include <vector>

namespace grp {

namespace {

int xioctl(int fd, unsigned long req, void* arg) {
    int r;
    do { r = ioctl(fd, req, arg); } while (r == -1 && errno == EINTR);
    return r;
}

}  // namespace

DrmDisplay::~DrmDisplay() { close(); }

bool DrmDisplay::set_error(const char* what) {
    error_ = std::string(what) + ": " + std::strerror(errno);
    return false;
}

bool DrmDisplay::open(const char* path) {
    fd_ = ::open(path, O_RDWR | O_CLOEXEC);
    if (fd_ < 0) return set_error(path);
    if (xioctl(fd_, DRM_IOCTL_SET_MASTER, nullptr) == 0) master_ = true;
    if (!find_connector()) { close(); return false; }
    return true;
}

bool DrmDisplay::find_connector() {
    drm_mode_card_res res{};
    if (xioctl(fd_, DRM_IOCTL_MODE_GETRESOURCES, &res) < 0) return set_error("GETRESOURCES");
    std::vector<uint32_t> connectors(res.count_connectors);
    std::vector<uint32_t> crtcs(res.count_crtcs);
    std::vector<uint32_t> encoders(res.count_encoders);
    res.connector_id_ptr = reinterpret_cast<uint64_t>(connectors.data());
    res.crtc_id_ptr = reinterpret_cast<uint64_t>(crtcs.data());
    res.encoder_id_ptr = reinterpret_cast<uint64_t>(encoders.data());
    if (xioctl(fd_, DRM_IOCTL_MODE_GETRESOURCES, &res) < 0) return set_error("GETRESOURCES(2)");
    std::vector<uint32_t> planes;
    drm_mode_get_plane_res pres{};
    if (xioctl(fd_, DRM_IOCTL_MODE_GETPLANERESOURCES, &pres) == 0) {
        planes.resize(pres.count_planes);
        pres.plane_id_ptr = reinterpret_cast<uint64_t>(planes.data());
        if (xioctl(fd_, DRM_IOCTL_MODE_GETPLANERESOURCES, &pres) < 0) planes.clear();
    }
    drm_mode_modeinfo best_mode{};
    bool found = false;
    for (uint32_t id : connectors) {
        drm_mode_get_connector conn{};
        conn.connector_id = id;
        if (xioctl(fd_, DRM_IOCTL_MODE_GETCONNECTOR, &conn) < 0) continue;
        std::vector<drm_mode_modeinfo> modes(conn.count_modes);
        std::vector<uint32_t> encs(conn.count_encoders);
        std::vector<uint32_t> props(conn.count_props);
        std::vector<uint64_t> prop_values(conn.count_props);
        conn.modes_ptr = reinterpret_cast<uint64_t>(modes.data());
        conn.encoders_ptr = reinterpret_cast<uint64_t>(encs.data());
        conn.props_ptr = reinterpret_cast<uint64_t>(props.data());
        conn.prop_values_ptr = reinterpret_cast<uint64_t>(prop_values.data());
        if (xioctl(fd_, DRM_IOCTL_MODE_GETCONNECTOR, &conn) < 0) continue;
        if (conn.connection != 1 || modes.empty()) continue;  // DRM_MODE_CONNECTED
        const drm_mode_modeinfo* pick = &modes[0];
        for (const auto& m : modes) {
            if (m.type & DRM_MODE_TYPE_PREFERRED) { pick = &m; break; }
            if (uint64_t(m.hdisplay) * m.vdisplay > uint64_t(pick->hdisplay) * pick->vdisplay) pick = &m;
        }
        best_mode = *pick;
        connector_id_ = id;
        uint32_t encoder_id = conn.encoder_id;
        if (encoder_id == 0 && !encs.empty()) encoder_id = encs[0];
        if (encoder_id != 0) {
            drm_mode_get_encoder enc{};
            enc.encoder_id = encoder_id;
            if (xioctl(fd_, DRM_IOCTL_MODE_GETENCODER, &enc) == 0) crtc_id_ = enc.crtc_id;
        }
        found = true;
        break;
    }
    if (!found) { error_ = "no connected DRM connector with modes"; return false; }
    if (crtc_id_ == 0 && !crtcs.empty()) crtc_id_ = crtcs[0];
    if (!create_framebuffer(best_mode.hdisplay, best_mode.vdisplay)) return false;
    width_ = best_mode.hdisplay;
    height_ = best_mode.vdisplay;
    fb_w_ = width_;
    fb_h_ = height_;

    drm_mode_crtc set{};
    set.crtc_id = crtc_id_;
    set.fb_id = fb_id_;
    set.set_connectors_ptr = reinterpret_cast<uint64_t>(&connector_id_);
    set.count_connectors = 1;
    set.mode_valid = 1;
    set.mode = best_mode;
    if (xioctl(fd_, DRM_IOCTL_MODE_SETCRTC, &set) < 0) return set_error("SETCRTC");
    return true;
}

bool DrmDisplay::create_framebuffer(int width, int height) {
    drm_mode_create_dumb create{};
    create.width = width;
    create.height = height;
    create.bpp = 32;
    if (xioctl(fd_, DRM_IOCTL_MODE_CREATE_DUMB, &create) < 0) return set_error("CREATE_DUMB");
    handle_ = create.handle;
    pitch_ = create.pitch;
    size_ = create.size;

    drm_mode_map_dumb map{};
    map.handle = handle_;
    if (xioctl(fd_, DRM_IOCTL_MODE_MAP_DUMB, &map) < 0) return set_error("MAP_DUMB");
    map_ = static_cast<uint8_t*>(mmap(nullptr, size_, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, map.offset));
    if (map_ == MAP_FAILED) { map_ = nullptr; return set_error("mmap"); }

    drm_mode_fb_cmd2 fb{};
    fb.width = width;
    fb.height = height;
    fb.pixel_format = DRM_FORMAT_XRGB8888;
    fb.handles[0] = handle_;
    fb.pitches[0] = pitch_;
    if (xioctl(fd_, DRM_IOCTL_MODE_ADDFB2, &fb) < 0) return set_error("ADDFB2");
    fb_id_ = fb.fb_id;
    return true;
}

bool DrmDisplay::present(const uint32_t* pixels, int width, int height) {
    if (!map_ || width <= 0 || height <= 0) return false;
    const float fx = float(width) / float(width_);
    const float fy = float(height) / float(height_);
    for (int y = 0; y < height_; ++y) {
        uint32_t* row = reinterpret_cast<uint32_t*>(map_ + uint64_t(y) * pitch_);
        float syf = (float(y) + 0.5f) * fy - 0.5f;
        int y0 = int(std::floor(syf));
        float ay = syf - float(y0);
        if (y0 < 0) { y0 = 0; ay = 0; }
        int y1 = std::min(y0 + 1, height - 1);
        if (y0 >= height) { y0 = height - 1; y1 = y0; ay = 0; }
        for (int x = 0; x < width_; ++x) {
            float sxf = (float(x) + 0.5f) * fx - 0.5f;
            int x0 = int(std::floor(sxf));
            float ax = sxf - float(x0);
            if (x0 < 0) { x0 = 0; ax = 0; }
            int x1 = std::min(x0 + 1, width - 1);
            if (x0 >= width) { x0 = width - 1; x1 = x0; ax = 0; }
            const uint32_t p00 = pixels[int64_t(y0) * width + x0];
            const uint32_t p10 = pixels[int64_t(y0) * width + x1];
            const uint32_t p01 = pixels[int64_t(y1) * width + x0];
            const uint32_t p11 = pixels[int64_t(y1) * width + x1];
            auto mix = [&](uint32_t a, uint32_t b, float t) {
                return uint32_t(float(a) + (float(b) - float(a)) * t);
            };
            auto ch = [&](int shift) {
                const uint32_t a = (p00 >> shift) & 0xff, b = (p10 >> shift) & 0xff;
                const uint32_t c = (p01 >> shift) & 0xff, d = (p11 >> shift) & 0xff;
                const uint32_t top = mix(a, b, ax);
                const uint32_t bot = mix(c, d, ax);
                return mix(top, bot, ay) & 0xff;
            };
            row[x] = 0xff000000u | (ch(16) << 16) | (ch(8) << 8) | ch(0);
        }
    }
    drm_mode_fb_dirty_cmd dirty{};
    dirty.fb_id = fb_id_;
    dirty.flags = DRM_MODE_FB_DIRTY_ANNOTATE_COPY;
    xioctl(fd_, DRM_IOCTL_MODE_DIRTYFB, &dirty);
    return true;
}

void DrmDisplay::close() {
    if (map_) { munmap(map_, size_); map_ = nullptr; }
    if (fd_ >= 0) {
        if (fb_id_) { drm_mode_destroy_dumb destroy{}; destroy.handle = handle_; xioctl(fd_, DRM_IOCTL_MODE_DESTROY_DUMB, &destroy); }
        if (master_) xioctl(fd_, DRM_IOCTL_DROP_MASTER, nullptr);
        ::close(fd_);
        fd_ = -1;
    }
}

}  // namespace grp
