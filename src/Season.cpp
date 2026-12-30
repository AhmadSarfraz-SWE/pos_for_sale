#include "Season.h"
#include <cmath>
#include "DateUtil.h"

using namespace std;

Season::Season()
    : id_(0), startDate_(""), endDate_(""), discountPercentage_(0.0), isActive_(false) {
}

Season::Season(int id, const string& startDate, const string& endDate,
               double discountPercentage, bool isActive)
    : id_(id),
      startDate_(dateutil::normalize(startDate).empty() ? startDate : dateutil::normalize(startDate)),
      endDate_(dateutil::normalize(endDate).empty() ? endDate : dateutil::normalize(endDate)),
      discountPercentage_(discountPercentage),
      isActive_(isActive) {
}

int Season::getId() const { return id_; }
const string& Season::getStartDate() const { return startDate_; }
const string& Season::getEndDate() const { return endDate_; }
double Season::getDiscountPercentage() const { return discountPercentage_; }
bool Season::isActive() const { return isActive_; }

void Season::setId(int value) { id_ = value; }
void Season::setStartDate(const string& value) {
    const string iso = dateutil::normalize(value);
    startDate_ = iso.empty() ? value : iso;
}
void Season::setEndDate(const string& value) {
    const string iso = dateutil::normalize(value);
    endDate_ = iso.empty() ? value : iso;
}
void Season::setDiscountPercentage(double value) { discountPercentage_ = value; }
void Season::setActive(bool value) { isActive_ = value; }

bool Season::containsDate(const string& date) const {
    const long day = dateutil::dayNumberOf(date);
    const long start = dateutil::dayNumberOf(startDate_);
    const long end = dateutil::dayNumberOf(endDate_);
    if (!dateutil::isValidDate(date) || !dateutil::isValidDate(startDate_) || !dateutil::isValidDate(endDate_)) {
        return false;
    }
    return day >= start && day <= end;
}

bool Season::overlaps(const Season& other) const {
    if (!isValid() || !other.isValid()) {
        return false;
    }
    return dateutil::dayNumberOf(startDate_) <= dateutil::dayNumberOf(other.endDate_)
        && dateutil::dayNumberOf(other.startDate_) <= dateutil::dayNumberOf(endDate_);
}

bool Season::validate(string& errorMessage) const {
    if (!dateutil::isValidDate(startDate_)) {
        errorMessage = "Start date is not a valid date (use YYYY-MM-DD).";
        return false;
    }
    if (!dateutil::isValidDate(endDate_)) {
        errorMessage = "End date is not a valid date (use YYYY-MM-DD).";
        return false;
    }
    if (dateutil::dayNumberOf(startDate_) > dateutil::dayNumberOf(endDate_)) {
        errorMessage = "Start date must not be after the end date.";
        return false;
    }
    if (!isfinite(discountPercentage_) || discountPercentage_ <= 0.0 || discountPercentage_ > kMaxDiscountPercent) {
        errorMessage = "Discount percentage must be greater than 0 and at most 100.";
        return false;
    }
    errorMessage.clear();
    return true;
}

bool Season::isValid() const {
    string ignored;
    return validate(ignored);
}
