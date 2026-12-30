#include "CategoryFileHandler.h"
#include <fstream>
#include <sstream>
#include <filesystem>
#include <cctype>

CategoryFileHandler::CategoryFileHandler(const std::string& filePath)
    : filePath(filePath) {}

bool CategoryFileHandler::isFileAvailable() const {
    std::ifstream file(filePath);
    return file.is_open();
}

bool CategoryFileHandler::parseCategoryLine(const std::string& rawLine, Category& out) const {
    std::string line = rawLine;
    while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back())))
        line.pop_back();
    if (line.empty() || line.back() != '#') return false;
    line.pop_back();

    std::istringstream stream(line);
    std::vector<std::string> words;
    std::string word;
    while (stream >> word) words.push_back(word);
    if (words.size() < 3) return false;

    const std::string& id = words.front();
    const std::string& acronym = words.back();
    if (id.size() != 2 || id[0] == '0') return false;
    for (char ch : id)
        if (!std::isdigit(static_cast<unsigned char>(ch))) return false;

    std::string name;
    for (size_t i = 1; i + 1 < words.size(); ++i) {
        if (i > 1) name += " ";
        name += words[i];
    }
    out = Category(id, name, acronym);
    return true;
}

std::string CategoryFileHandler::formatCategoryLine(const Category& c) const {
    return c.getId() + " " + c.getName() + " " + c.getAcronym() + " #";
}

std::vector<Category> CategoryFileHandler::loadCategories() const {
    std::vector<Category> categories;
    std::ifstream file(filePath);
    if (!file.is_open()) return categories;
    std::string line;
    while (std::getline(file, line)) {
        Category c;
        if (parseCategoryLine(line, c)) categories.push_back(c);
    }
    return categories;
}

bool CategoryFileHandler::saveCategories(const std::vector<Category>& categories) const {
    const std::string tempPath = filePath + ".tmp";
    {
        std::ofstream out(tempPath);
        if (!out.is_open()) return false;
        for (const Category& c : categories)
            out << formatCategoryLine(c) << "\n";
        if (!out.good()) return false;
    }
    std::error_code ec;
    std::filesystem::rename(tempPath, filePath, ec);
    return !ec;
}
