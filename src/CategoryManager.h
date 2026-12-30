#ifndef CATEGORYMANAGER_H
#define CATEGORYMANAGER_H
#include <string>
#include <vector>
#include <optional>
#include "Category.h"
#include "CategoryFileHandler.h"

class CategoryManager {
private:
    CategoryFileHandler handler;
    std::vector<Category> categories;
public:
    explicit CategoryManager(const CategoryFileHandler& handler);
    size_t loadCategories();
    std::vector<Category> getAllCategories() const;
    std::optional<Category> findCategoryById(const std::string& id) const;
    bool categoryExists(const std::string& id) const;
    std::string generateCategoryId() const;
    bool validateCategory(const std::string& name, const std::string& acronym,
                          std::string& errorMessage) const;
    bool addCategory(const std::string& name, const std::string& acronym,
                     std::string& errorMessage);
};
#endif
