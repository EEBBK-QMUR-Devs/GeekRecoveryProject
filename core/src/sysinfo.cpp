#include "grp/core/sysinfo.h"

#include <dirent.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace grp {
namespace {

std::string read_file(const char* path) {
    std::ifstream f(path);
    if (!f) return {};
    std::string line;
    std::getline(f, line);
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
    return line;
}

std::string human_size(uint64_t bytes) {
    const char* units[] = {"B", "KiB", "MiB", "GiB", "TiB"};
    double v = double(bytes);
    int u = 0;
    while (v >= 1024.0 && u < 4) { v /= 1024.0; ++u; }
    char buf[64];
    std::snprintf(buf, sizeof(buf), (u == 0 ? "%.0f %s" : "%.1f %s"), v, units[u]);
    return buf;
}

std::string recovery_size() {
    int fd = ::open("/dev/block/by-name/recovery", O_RDONLY | O_CLOEXEC);
    if (fd < 0) return {};
    uint64_t bytes = 0;
    const bool ok = ioctl(fd, BLKGETSIZE64, &bytes) == 0;
    ::close(fd);
    return ok ? human_size(bytes) : std::string();
}

}  // namespace

std::string human_bytes(uint64_t bytes) { return human_size(bytes); }

DeviceInfo query_device_info() {
    DeviceInfo d;
    d.soc = read_file("/sys/devices/soc0/chip_name");
    if (d.soc.empty()) d.soc = read_file("/sys/devices/soc0/machine");
    d.gpu = read_file("/sys/class/kgsl/kgsl-3d0/gpu_model");
    d.kernel = read_file("/proc/version");
    d.display = read_file("/sys/class/drm/card0-DSI-1/modes");
    d.recovery = recovery_size();
    d.battery = read_file("/sys/class/power_supply/battery/capacity");
    d.abi = read_file("/proc/sys/kernel/arch");
    if (d.abi.empty()) {
#if defined(__aarch64__)
        d.abi = "aarch64";
#elif defined(__x86_64__)
        d.abi = "x86_64";
#endif
    }
    if (!d.battery.empty()) d.battery += "%";
    if (!d.display.empty()) {
        int w = 0, h = 0, hz = 0;
        if (std::sscanf(d.display.c_str(), "%dx%dx%d", &w, &h, &hz) == 3) {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%dx%d @%d", w, h, hz);
            d.display = buf;
        }
    }
    return d;
}

std::vector<BlockInfo> list_blocks(size_t max_entries) {
    std::vector<BlockInfo> out;
    std::ifstream f("/proc/partitions");
    std::string line;
    std::getline(f, line);  // header
    std::getline(f, line);  // blank
    while (std::getline(f, line)) {
        std::istringstream ss(line);
        unsigned major = 0, minor = 0;
        uint64_t blocks = 0;
        std::string name;
        if (!(ss >> major >> minor >> blocks >> name)) continue;
        if (name.empty()) continue;
        BlockInfo b;
        b.name = name;
        b.bytes = blocks * 1024ull;
        const std::string ro = read_file(("/sys/class/block/" + name + "/ro").c_str());
        b.read_only = ro == "1";
        out.push_back(std::move(b));
        if (out.size() >= max_entries) break;
    }
    std::sort(out.begin(), out.end(), [](const BlockInfo& a, const BlockInfo& b) {
        if (a.name.rfind("sd", 0) != 0 && b.name.rfind("sd", 0) == 0) return false;
        if (a.name.rfind("sd", 0) == 0 && b.name.rfind("sd", 0) != 0) return true;
        return a.name < b.name;
    });
    return out;
}

std::vector<FileEntry> list_dir(const std::string& path, size_t max_entries) {
    std::vector<FileEntry> out;
    DIR* dir = ::opendir(path.c_str());
    if (!dir) return out;
    while (dirent* e = ::readdir(dir)) {
        if (std::strcmp(e->d_name, ".") == 0 || std::strcmp(e->d_name, "..") == 0) continue;
        FileEntry f;
        f.name = e->d_name;
        f.path = path;
        if (!f.path.empty() && f.path.back() != '/') f.path += '/';
        f.path += f.name;
        struct stat st {};
        if (::lstat(f.path.c_str(), &st) == 0) {
            f.is_dir = S_ISDIR(st.st_mode);
            f.size = uint64_t(st.st_size);
        }
        out.push_back(std::move(f));
        if (out.size() >= max_entries) break;
    }
    ::closedir(dir);
    std::sort(out.begin(), out.end(), [](const FileEntry& a, const FileEntry& b) {
        if (a.is_dir != b.is_dir) return a.is_dir > b.is_dir;
        return a.name < b.name;
    });
    return out;
}

std::string parent_path(const std::string& path) {
    if (path.empty() || path == "/") return "/";
    std::string p = path;
    while (p.size() > 1 && p.back() == '/') p.pop_back();
    const size_t slash = p.find_last_of('/');
    if (slash == std::string::npos || slash == 0) return "/";
    return p.substr(0, slash);
}

std::string base_name(const std::string& path) {
    if (path == "/" || path.empty()) return "/";
    std::string p = path;
    while (p.size() > 1 && p.back() == '/') p.pop_back();
    const size_t slash = p.find_last_of('/');
    return slash == std::string::npos ? p : p.substr(slash + 1);
}

}  // namespace grp
