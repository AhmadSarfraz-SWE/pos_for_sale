#ifndef CATEGORY_H
#define CATEGORY_H
#include <string>

class Category {
private:
    std::string id;
    std::string name;
    std::string acronym;
public:
    Category();
    Category(const std::string& id, const std::string& name, const std::string& acronym);
    std::string getId() const;
    std::string getName() const;
    std::string getAcronym() const;
};
#endif
