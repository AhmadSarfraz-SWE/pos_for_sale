#include "CategoryManager.h"
#include <cctype>

namespace {
std::string toLower(std::string s) {
    for (size_t i = 0; i < s.size(); i++) {
        s[i] = std::tolower(static_cast<unsigned char>(s[i]));
    }
    return s;
}
}

CategoryManager::CategoryManager(const CategoryFileHandler& handler)
    : handler(handler) {}

size_t CategoryManager::loadCategories() {
    categories = handler.loadCategories();
    return categories.size();
}

std::vector<Category> CategoryManager::getAllCategories() const {
    return categories;
}

std::optional<Category> CategoryManager::findCategoryById(const std::string& id) const {
    for (const Category& c : categories)
        if (c.getId() == id) return c;
    return std::nullopt;
}

bool CategoryManager::categoryExists(const std::string& id) const {
    return findCategoryById(id).has_value();
}

std::string CategoryManager::generateCategoryId() const {
    bool taken[100] = { false };
    for (const Category& c : categories) {
        taken[std::stoi(c.getId())] = true;
    }
    for (int i = 10; i <= 99; i++) {
        if (!taken[i]) return std::to_string(i);
    }
    return "";
}

bool CategoryManager::validateCategory(const std::string& name, const std::string& acronym,
                                       std::string& errorMessage) const {
    if (name.empty()) { errorMessage = "Category name cannot be empty."; return false; }
    if (acronym.empty()) { errorMessage = "Category acronym cannot be empty."; return false; }
    if (name.find('#') != std::string::npos || acronym.find('#') != std::string::npos) {
        errorMessage = "Name and acronym cannot contain '#'.";
        return false;
    }
    if (acronym.find(' ') != std::string::npos) {
        errorMessage = "Acronym cannot contain spaces.";
        return false;
    }
    for (const Category& c : categories) {
        if (toLower(c.getName()) == toLower(name)) {
            errorMessage = "A category with this name already exists.";
            return false;
        }
        if (toLower(c.getAcronym()) == toLower(acronym)) {
            errorMessage = "A category with this acronym already exists.";
            return false;
        }
    }
    return true;
}

bool CategoryManager::addCategory(const std::string& name, const std::string& acronym,
                                  std::string& errorMessage) {
    if (!validateCategory(name, acronym, errorMessage)) return false;

    std::string id = generateCategoryId();
    if (id.empty()) {
        errorMessage = "Category limit reached (maximum 90).";
        return false;
    }

    categories.push_back(Category(id, name, acronym));
    if (!handler.saveCategories(categories)) {
        categories.pop_back();
        errorMessage = "Could not save PCategory.txt.";
        return false;
    }
    return true;
}
