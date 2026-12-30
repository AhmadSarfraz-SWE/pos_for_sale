#ifndef CATEGORYFILEHANDLER_H
#define CATEGORYFILEHANDLER_H
#include <string>
#include <vector>
#include "Category.h"

class CategoryFileHandler {
private:
    std::string filePath;
    bool parseCategoryLine(const std::string& rawLine, Category& out) const;
    std::string formatCategoryLine(const Category& c) const;
public:
    explicit CategoryFileHandler(const std::string& filePath);
    bool isFileAvailable() const;
    std::vector<Category> loadCategories() const;
    bool saveCategories(const std::vector<Category>& categories) const;
};
#endif
