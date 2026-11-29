#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace grp {

struct DeviceInfo {
    std::string soc;
    std::string gpu;
    std::string kernel;
    std::string display;
    std::string recovery;
    std::string battery;
    std::string abi;
};

struct BlockInfo {
    std::string name;
    uint64_t bytes = 0;
    bool read_only = false;
};

struct FileEntry {
    std::string name;
    std::string path;
    bool is_dir = false;
    uint64_t size = 0;
};

DeviceInfo query_device_info();
std::vector<BlockInfo> list_blocks(size_t max_entries = 24);
std::vector<FileEntry> list_dir(const std::string& path, size_t max_entries = 200);
std::string human_bytes(uint64_t bytes);
std::string parent_path(const std::string& path);
std::string base_name(const std::string& path);

}  // namespace grp
