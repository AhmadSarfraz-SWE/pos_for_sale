#pragma once
#include <ctime>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "Season.h"
#include "SeasonFileHandler.h"

using namespace std;

// Seasonal discount management (Member 4, Increment 3).
//
// Rules
//  - Dates are YYYY-MM-DD (DD-MM-YYYY is also accepted on input and converted).
//  - Two ACTIVE seasons may not share a day, so at most one season applies on any date.
//  - Every change is written to Seasons.txt straight away; if saving fails the in-memory
//    list is restored and false is returned.
class SeasonManager {
public:
    using Clock = function<time_t()>;

    explicit SeasonManager(SeasonFileHandler handler,
                           Clock clock = [] { return time(nullptr); });

    bool loadSeasons();
    bool saveSeasons() const;

    bool addSeason(const string& startDate, const string& endDate,
                   double discountPercentage, bool isActive,
                   Season& added, string& errorMessage);
    bool updateSeason(int id, const string& startDate, const string& endDate,
                      double discountPercentage, string& errorMessage);
    bool setSeasonActive(int id, string& errorMessage);
    bool setSeasonInactive(int id, string& errorMessage);

    // The active season that covers today (clock) / the given date; nullopt if none.
    optional<Season> getActiveSeason() const;
    optional<Season> getActiveSeason(const string& date) const;
    // true if 'date' lies inside the given season (start and end day included)
    bool isWithinSeason(const Season& season, const string& date) const;
    // true if some ACTIVE season covers 'date'
    bool isWithinSeason(const string& date) const;

    optional<Season> findSeasonById(int id) const;
    const vector<Season>& getAllSeasons() const { return seasons_; }
    int generateSeasonId() const;
    const string& getSeasonFilePath() const { return handler_.filePath(); }
    string today() const;

private:
    // Does 'candidate' (if active) clash with another active season? 'ignoreId' is skipped.
    bool clashesWithActiveSeason(const Season& candidate, int ignoreId, string& errorMessage) const;
    // Applies 'updated' to the list and saves; rolls back on failure.
    bool commit(vector<Season> updated, string& errorMessage);

    SeasonFileHandler handler_;
    Clock clock_;
    vector<Season> seasons_;
};
