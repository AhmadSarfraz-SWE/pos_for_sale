#include "OrderEditPolicy.h"
#include <cmath>
#include <cstdio>
#include "OrderTime.h"

bool OrderEditPolicy::isWithinEditPeriod(const std::string& paymentDate, std::time_t now) const {
    int d = 0, m = 0, y = 0;
    char extra = 0;
    if (std::sscanf(paymentDate.c_str(), "%d-%d-%d%c", &d, &m, &y, &extra) != 3) return false;

    std::tm pay{};                       // noon avoids daylight-saving edge cases
    pay.tm_mday = d; pay.tm_mon = m - 1; pay.tm_year = y - 1900;
    pay.tm_hour = 12; pay.tm_isdst = -1;
    std::time_t payTime = std::mktime(&pay);
    if (payTime == static_cast<std::time_t>(-1)) return false;
    if (pay.tm_mday != d || pay.tm_mon != m - 1 || pay.tm_year != y - 1900) return false;   // e.g. 31-02-2026

    std::tm today = localTime(now);
    today.tm_hour = 12; today.tm_min = 0; today.tm_sec = 0; today.tm_isdst = -1;
    std::time_t todayTime = std::mktime(&today);

    long days = std::lround(std::difftime(todayTime, payTime) / 86400.0);
    return days >= 0 && days <= editPeriodDays_;
}

bool OrderEditPolicy::isWithinEditPeriod(const Order& order, std::time_t now) const {
    return isWithinEditPeriod(order.getPaymentDate(), now);
}
