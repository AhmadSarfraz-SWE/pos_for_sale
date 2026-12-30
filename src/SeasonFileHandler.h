#pragma once
#include <string>
#include <vector>
#include "Season.h"

// Reads and writes the required four space-separated season fields, ending in '#'.
class SeasonFileHandler {
public:
    explicit SeasonFileHandler(std::string seasonFilePath = "Seasons.txt");

    bool isFileAvailable() const;
    std::vector<Season> loadSeasons() const;
    bool saveSeasons(const std::vector<Season>& seasons) const;
    const std::string& filePath() const { return seasonFilePath_; }

private:
    std::string formatLine(const Season& season) const;
    bool parseLine(const std::string& rawLine, int generatedId, Season& out) const;

    std::string seasonFilePath_;
};
