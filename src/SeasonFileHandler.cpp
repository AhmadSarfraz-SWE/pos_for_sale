#include "SeasonFileHandler.h"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <utility>
#include "HashFileUtil.h"

using namespace std;

namespace {
    constexpr int kSeasonFieldCount = 4;
} // namespace

SeasonFileHandler::SeasonFileHandler(string seasonFilePath)
    : seasonFilePath_(move(seasonFilePath)) {
}

bool SeasonFileHandler::isFileAvailable() const {
    ifstream in(seasonFilePath_);
    return in.is_open();
}

string SeasonFileHandler::formatLine(const Season& season) const {
    ostringstream oss;
    oss << hashfile::encodeToken(season.getStartDate()) << ' '
        << hashfile::encodeToken(season.getEndDate()) << ' '
        << hashfile::formatDouble(season.getDiscountPercentage()) << ' '
        << (season.isActive() ? "true" : "false") << " #";
    return oss.str();
}

bool SeasonFileHandler::parseLine(const string& rawLine, int generatedId, Season& out) const {
    string line = rawLine;
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    if (hashfile::trim(line).empty()) {
        return false;
    }

    if (!line.empty() && line.back() == '#') line.pop_back();
    vector<string> fields;
    int id = generatedId;
    if (line.find('#') != string::npos) {
        fields = hashfile::splitByHash(line);
        if (fields.size() != 5) return false;
        double parsedId = 0.0;
        if (!hashfile::parseDouble(fields[0], parsedId) || parsedId < 1.0
            || parsedId != static_cast<int>(parsedId)) return false;
        id = static_cast<int>(parsedId);
        fields.erase(fields.begin());
    } else {
        istringstream input(line);
        string field;
        while (input >> field) fields.push_back(field);
    }
    if (static_cast<int>(fields.size()) != kSeasonFieldCount) {
        return false;
    }

    double percent = 0.0;
    if (!hashfile::parseDouble(fields[2], percent)) {
        return false;
    }
    if (fields[3] != "true" && fields[3] != "false" && fields[3] != "1" && fields[3] != "0") {
        return false;
    }

    Season candidate(id,
                     hashfile::decodeToken(fields[0]),
                     hashfile::decodeToken(fields[1]),
                     percent,
                     fields[3] == "true" || fields[3] == "1");
    if (!candidate.isValid()) {
        return false;
    }
    out = candidate;
    return true;
}

vector<Season> SeasonFileHandler::loadSeasons() const {
    vector<Season> seasons;
    ifstream in(seasonFilePath_, ios::in);
    if (!in.is_open()) {
        return seasons;
    }
    string line;
    int nextId = 1;
    while (getline(in, line)) {
        Season parsed;
        if (parseLine(line, nextId, parsed)) {
            seasons.push_back(parsed);
            nextId = max(nextId, parsed.getId() + 1);
        }
    }
    return seasons;
}

bool SeasonFileHandler::saveSeasons(const vector<Season>& seasons) const {
    vector<string> lines;
    lines.reserve(seasons.size());
    for (const auto& season : seasons) {
        if (!season.isValid() || season.getId() < 1) {
            return false;
        }
        lines.push_back(formatLine(season));
    }
    return hashfile::writeLinesAtomic(seasonFilePath_, lines);
}
