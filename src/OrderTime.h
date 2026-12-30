#pragma once
#include <ctime>

// Thread-safe-ish local time conversion shared by the order classes (portable: Windows + POSIX).
inline std::tm localTime(std::time_t t) {
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    return tm;
}
