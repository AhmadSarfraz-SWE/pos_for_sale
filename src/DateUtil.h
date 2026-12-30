#pragma once
// Date helpers shared by Seasons and Reports (plain C++, no Qt).
// The project stores dates in two layouts:
//   Order.txt  -> DD-MM-YYYY      Bill.txt / Seasons.txt -> YYYY-MM-DD
// parseDate() understands both ('-' or '/' separators), so callers never care which one they got.
#include <ctime>
#include <cstdio>
#include <string>

namespace dateutil {

inline bool isLeapYear(int y) {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

inline int daysInMonth(int y, int m) {
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m < 1 || m > 12) {
        return 0;
    }
    return (m == 2 && isLeapYear(y)) ? 29 : days[m - 1];
}

inline bool isValidYmd(int y, int m, int d) {
    return y >= 1900 && y <= 9999 && m >= 1 && m <= 12 && d >= 1 && d <= daysInMonth(y, m);
}

// Accepts YYYY-MM-DD or DD-MM-YYYY (also with '/'). Returns false for anything else,
// including impossible dates such as 31-02-2026.
inline bool parseDate(const std::string& text, int& y, int& m, int& d) {
    std::string s = text;
    for (char& c : s) {
        if (c == '/') {
            c = '-';
        }
    }
    int a = 0, b = 0, c = 0;
    char tail = 0;
    if (std::sscanf(s.c_str(), "%d-%d-%d%c", &a, &b, &c, &tail) != 3) {
        return false;
    }
    // the first part has four digits when the layout is YYYY-MM-DD
    const size_t firstDash = s.find('-');
    if (firstDash == 4) {
        y = a; m = b; d = c;
    } else if (firstDash == 1 || firstDash == 2) {
        d = a; m = b; y = c;
    } else {
        return false;
    }
    return isValidYmd(y, m, d);
}

inline bool isValidDate(const std::string& text) {
    int y, m, d;
    return parseDate(text, y, m, d);
}

inline std::string toIso(int y, int m, int d) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", y, m, d);
    return buf;
}

// YYYY-MM-DD, or "" if the text is not a valid date.
inline std::string normalize(const std::string& text) {
    int y, m, d;
    if (!parseDate(text, y, m, d)) {
        return "";
    }
    return toIso(y, m, d);
}

// Days since 1970-01-01 (proleptic Gregorian), so dates can be subtracted.
inline long toDayNumber(int y, int m, int d) {
    y -= m <= 2;
    const long era = (y >= 0 ? y : y - 399) / 400;
    const long yoe = y - era * 400;
    const long doy = (153L * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

// Inverse of toDayNumber().
inline void fromDayNumber(long z, int& y, int& m, int& d) {
    z += 719468;
    const long era = (z >= 0 ? z : z - 146096) / 146097;
    const long doe = z - era * 146097;
    const long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const long yy = yoe + era * 400;
    const long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const long mp = (5 * doy + 2) / 153;
    d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    y = static_cast<int>(yy + (m <= 2));
}

inline std::string isoFromDayNumber(long z) {
    int y, m, d;
    fromDayNumber(z, y, m, d);
    return toIso(y, m, d);
}

// 0 = Monday ... 6 = Sunday (1970-01-01 was a Thursday).
inline int weekdayMonday0(long dayNumber) {
    return static_cast<int>(((dayNumber + 3) % 7 + 7) % 7);
}

// -1000000000 if text is not a valid date.
inline long dayNumberOf(const std::string& text) {
    int y, m, d;
    if (!parseDate(text, y, m, d)) {
        return -1000000000L;
    }
    return toDayNumber(y, m, d);
}

inline std::string todayIso(std::time_t now) {
    std::tm tmv{};
#ifdef _WIN32
    localtime_s(&tmv, &now);
#else
    localtime_r(&now, &tmv);
#endif
    return toIso(tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday);
}

} // namespace dateutil
