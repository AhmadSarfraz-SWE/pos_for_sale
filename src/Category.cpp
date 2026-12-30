#include "Category.h"

Category::Category() {}
Category::Category(const std::string& id, const std::string& name, const std::string& acronym)
    : id(id), name(name), acronym(acronym) {}
std::string Category::getId() const { return id; }
std::string Category::getName() const { return name; }
std::string Category::getAcronym() const { return acronym; }
