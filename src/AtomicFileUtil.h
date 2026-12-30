#pragma once

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>
#include <filesystem>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace atomicfile {

inline bool writeLines(const std::string& targetPath, const std::vector<std::string>& lines) {
    const std::string tempPath = targetPath + ".tmp";
    {
        std::ofstream out(tempPath, std::ios::out | std::ios::trunc);
        if (!out.is_open()) return false;
        for (const auto& line : lines) out << line << '\n';
        out.flush();
        if (!out.good()) {
            out.close();
            std::remove(tempPath.c_str());
            return false;
        }
    }

#ifdef _WIN32
    const auto from = std::filesystem::path(tempPath).wstring();
    const auto to = std::filesystem::path(targetPath).wstring();
    if (!MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::remove(tempPath.c_str());
        return false;
    }
#else
    if (std::rename(tempPath.c_str(), targetPath.c_str()) != 0) {
        std::remove(tempPath.c_str());
        return false;
    }
#endif
    return true;
}

} // namespace atomicfile
