#pragma once
#include <cstdio>

namespace grp {
enum class LogLevel { Debug, Info, Warn, Error };

inline void log(LogLevel level, const char* tag, const char* msg) {
    const char* p = "D";
    switch (level) {
        case LogLevel::Debug: p = "D"; break;
        case LogLevel::Info: p = "I"; break;
        case LogLevel::Warn: p = "W"; break;
        case LogLevel::Error: p = "E"; break;
    }
    std::fprintf(stderr, "[%s/%s] %s\n", p, tag, msg);
}
}  // namespace grp
