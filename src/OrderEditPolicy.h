#pragma once
#include <ctime>
#include <string>
#include "Order.h"

// The seven-day rule for editing paid orders. Pure logic, no state.
class OrderEditPolicy {
public:
    explicit OrderEditPolicy(int editPeriodDays = 7) : editPeriodDays_(editPeriodDays) {}

    // paymentDate is "DD-MM-YYYY". True if 0..editPeriodDays whole days have passed.
    // Unparsable or future dates are not editable.
    bool isWithinEditPeriod(const std::string& paymentDate, std::time_t now) const;
    // Uses the order's persisted payment date, not its creation date.
    bool isWithinEditPeriod(const Order& order, std::time_t now) const;

private:
    int editPeriodDays_;
};
