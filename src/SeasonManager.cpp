#include "SeasonManager.h"
#include <algorithm>
#include <utility>
#include "DateUtil.h"

using namespace std;

SeasonManager::SeasonManager(SeasonFileHandler handler, Clock clock)
    : handler_(move(handler)), clock_(move(clock)) {
}

string SeasonManager::today() const {
    return dateutil::todayIso(clock_());
}

bool SeasonManager::loadSeasons() {
    // A missing file simply means "no seasons yet"; it is created on the first save.
    seasons_ = handler_.loadSeasons();
    return true;
}

bool SeasonManager::saveSeasons() const {
    return handler_.saveSeasons(seasons_);
}

int SeasonManager::generateSeasonId() const {
    int maxId = 0;
    for (const auto& season : seasons_) {
        maxId = max(maxId, season.getId());
    }
    return maxId + 1;
}

optional<Season> SeasonManager::findSeasonById(int id) const {
    for (const auto& season : seasons_) {
        if (season.getId() == id) {
            return season;
        }
    }
    return nullopt;
}

bool SeasonManager::clashesWithActiveSeason(const Season& candidate, int ignoreId, string& errorMessage) const {
    if (!candidate.isActive()) {
        return false;
    }
    for (const auto& other : seasons_) {
        if (other.getId() == ignoreId || !other.isActive()) {
            continue;
        }
        if (candidate.overlaps(other)) {
            errorMessage = "Dates overlap with the active season " + other.getStartDate()
                           + " to " + other.getEndDate() + ". Deactivate it first.";
            return true;
        }
    }
    return false;
}

bool SeasonManager::commit(vector<Season> updated, string& errorMessage) {
    SeasonFileHandler& handler = handler_;
    if (!handler.saveSeasons(updated)) {
        errorMessage = "Could not write " + handler.filePath() + ".";
        return false;
    }
    seasons_ = move(updated);
    return true;
}

bool SeasonManager::addSeason(const string& startDate, const string& endDate,
                              double discountPercentage, bool isActive,
                              Season& added, string& errorMessage) {
    Season candidate(generateSeasonId(), startDate, endDate, discountPercentage, isActive);
    if (!candidate.validate(errorMessage)) {
        return false;
    }
    if (clashesWithActiveSeason(candidate, candidate.getId(), errorMessage)) {
        return false;
    }
    vector<Season> updated = seasons_;
    updated.push_back(candidate);
    if (!commit(move(updated), errorMessage)) {
        return false;
    }
    added = candidate;
    errorMessage.clear();
    return true;
}

bool SeasonManager::updateSeason(int id, const string& startDate, const string& endDate,
                                 double discountPercentage, string& errorMessage) {
    auto existing = findSeasonById(id);
    if (!existing) {
        errorMessage = "Season not found.";
        return false;
    }
    Season candidate(id, startDate, endDate, discountPercentage, existing->isActive());
    if (!candidate.validate(errorMessage)) {
        return false;
    }
    if (clashesWithActiveSeason(candidate, id, errorMessage)) {
        return false;
    }
    vector<Season> updated = seasons_;
    for (auto& season : updated) {
        if (season.getId() == id) {
            season = candidate;
        }
    }
    if (!commit(move(updated), errorMessage)) {
        return false;
    }
    errorMessage.clear();
    return true;
}

bool SeasonManager::setSeasonActive(int id, string& errorMessage) {
    auto existing = findSeasonById(id);
    if (!existing) {
        errorMessage = "Season not found.";
        return false;
    }
    if (existing->isActive()) {
        errorMessage.clear();
        return true;
    }
    Season candidate = *existing;
    candidate.setActive(true);
    if (clashesWithActiveSeason(candidate, id, errorMessage)) {
        return false;
    }
    vector<Season> updated = seasons_;
    for (auto& season : updated) {
        if (season.getId() == id) {
            season.setActive(true);
        }
    }
    if (!commit(move(updated), errorMessage)) {
        return false;
    }
    errorMessage.clear();
    return true;
}

bool SeasonManager::setSeasonInactive(int id, string& errorMessage) {
    auto existing = findSeasonById(id);
    if (!existing) {
        errorMessage = "Season not found.";
        return false;
    }
    vector<Season> updated = seasons_;
    for (auto& season : updated) {
        if (season.getId() == id) {
            season.setActive(false);
        }
    }
    if (!commit(move(updated), errorMessage)) {
        return false;
    }
    errorMessage.clear();
    return true;
}

bool SeasonManager::isWithinSeason(const Season& season, const string& date) const {
    return season.containsDate(date);
}

bool SeasonManager::isWithinSeason(const string& date) const {
    return getActiveSeason(date).has_value();
}

optional<Season> SeasonManager::getActiveSeason(const string& date) const {
    for (const auto& season : seasons_) {
        if (season.isActive() && isWithinSeason(season, date)) {
            return season;
        }
    }
    return nullopt;
}

optional<Season> SeasonManager::getActiveSeason() const {
    return getActiveSeason(today());
}
