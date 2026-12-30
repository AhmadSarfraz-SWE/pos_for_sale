#pragma once
#include <string>

// A discount season (one row of Seasons.txt):
//   SeasonId#StartDate#EndDate#DiscountPercentage#IsActive
// Dates are stored as YYYY-MM-DD; the start and end days are both inside the season.
class Season {
public:
    static constexpr double kMaxDiscountPercent = 100.0;

    Season();
    Season(int id, const std::string& startDate, const std::string& endDate,
           double discountPercentage, bool isActive);

    int getId() const;
    const std::string& getStartDate() const;
    const std::string& getEndDate() const;
    double getDiscountPercentage() const;
    bool isActive() const;

    void setId(int value);
    void setStartDate(const std::string& value);
    void setEndDate(const std::string& value);
    void setDiscountPercentage(double value);
    void setActive(bool value);

    // true if 'date' (any layout understood by DateUtil.h) lies in [start, end]
    bool containsDate(const std::string& date) const;
    // true if the two seasons share at least one day
    bool overlaps(const Season& other) const;
    // Dates valid, start <= end, 0 < percentage <= 100. errorMessage says what is wrong.
    bool validate(std::string& errorMessage) const;
    bool isValid() const;

private:
    int id_;
    std::string startDate_;
    std::string endDate_;
    double discountPercentage_;
    bool isActive_;
};
