#pragma once
// Small helpers shared by the '#'-separated record files written by Member 4
// (Bill.txt style): BillDetail.txt and Seasons.txt.
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>
#include "AtomicFileUtil.h"

namespace hashfile {

inline std::string trim(const std::string& text) {
    size_t start = 0;
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start]))) {
        ++start;
    }
    size_t end = text.size();
    while (end > start && std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return text.substr(start, end - start);
}

inline std::string formatDouble(double value) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << value;
    return oss.str();
}

// Quantities may be fractional (weight products) so they keep up to 3 decimals.
inline std::string formatQuantity(double value) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3) << value;
    std::string s = oss.str();
    while (!s.empty() && s.back() == '0') {
        s.pop_back();
    }
    if (!s.empty() && s.back() == '.') {
        s.pop_back();
    }
    return s.empty() ? "0" : s;
}

inline bool parseDouble(const std::string& raw, double& outValue) {
    std::string cleaned = trim(raw);
    if (cleaned.empty()) {
        return false;
    }
    char* endPtr = nullptr;
    errno = 0;
    double parsed = std::strtod(cleaned.c_str(), &endPtr);
    if (errno != 0 || endPtr == cleaned.c_str() || *endPtr != '\0') {
        return false;
    }
    outValue = parsed;
    return true;
}

inline std::vector<std::string> splitByHash(const std::string& line) {
    std::vector<std::string> parts;
    size_t start = 0;
    while (true) {
        size_t pos = line.find('#', start);
        if (pos == std::string::npos) {
            parts.push_back(line.substr(start));
            break;
        }
        parts.push_back(line.substr(start, pos - start));
        start = pos + 1;
    }
    return parts;
}

// '%', '#', CR and LF cannot appear raw inside a field.
inline std::string encodeToken(const std::string& raw) {
    std::string encoded;
    encoded.reserve(raw.size());
    for (char ch : raw) {
        if (ch == '%') {
            encoded += "%25";
        } else if (ch == '#') {
            encoded += "%23";
        } else if (ch == '_') {
            encoded += "%5F";
        } else if (ch == '\n') {
            encoded += "%0A";
        } else if (ch == '\r') {
            encoded += "%0D";
        } else if (ch == ' ') {
            encoded.push_back('_');
        } else {
            encoded.push_back(ch);
        }
    }
    return encoded;
}

inline std::string decodeToken(const std::string& token) {
    std::string decoded;
    decoded.reserve(token.size());
    for (size_t i = 0; i < token.size(); ++i) {
        if (token[i] == '%' && i + 2 < token.size()) {
            std::string hex = token.substr(i + 1, 2);
            if (hex == "25") { decoded.push_back('%'); i += 2; continue; }
            if (hex == "23") { decoded.push_back('#'); i += 2; continue; }
            if (hex == "5F" || hex == "5f") { decoded.push_back('_'); i += 2; continue; }
            if (hex == "0A" || hex == "0a") { decoded.push_back('\n'); i += 2; continue; }
            if (hex == "0D" || hex == "0d") { decoded.push_back('\r'); i += 2; continue; }
        }
        decoded.push_back(token[i] == '_' ? ' ' : token[i]);
    }
    return decoded;
}

// Writes to "<path>.tmp" and renames, so a crash never leaves a half-written file.
inline bool writeLinesAtomic(const std::string& targetPath, const std::vector<std::string>& lines) {
    return atomicfile::writeLines(targetPath, lines);
}

} // namespace hashfile
