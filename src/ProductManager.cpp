#include "ProductManager.h"
#include <algorithm>
#include <sstream>
#include <cctype> 
#include "CategoryManager.h"   

#include <cmath>

bool    isWholeNumber(double x) {
    return std::floor(x) == x;
}
ProductManager::ProductManager(const ProductFileHandler& handler)
    : handler(handler) {}

bool ProductManager::loadProducts() {
    if (!handler.isFileAvailable()) return false;
    products = handler.loadProducts();
    return true;
}

std::optional<Product> ProductManager::findByBarcode(const std::string& barcode) const {
    auto it = std::find_if(products.begin(), products.end(),
        [&](const Product& p) { return p.getBarcode() == barcode; });
    if (it == products.end()) return std::nullopt;
    return *it;
}

std::optional<Product> ProductManager::findById(int id) const {
    auto it = std::find_if(products.begin(), products.end(),
        [&](const Product& p) { return p.getId() == id; });
    if (it == products.end()) return std::nullopt;
    return *it;
}

const std::vector<Product>& ProductManager::getAllProducts() const {
    return products;
}

bool ProductManager::productExists(const std::string& barcode) const {
    return findByBarcode(barcode).has_value();
}

bool ProductManager::checkStock(const std::string& barcode, double quantity) const {
    if (quantity <= 0) return false;
    auto p = findByBarcode(barcode);
    if (!p) return false;
    return quantity <= p->getQuantity();
}

std::string ProductManager::getProductDescription(const std::string& barcode) const {
    auto p = findByBarcode(barcode);
    if (!p) return "";
    std::ostringstream out;
    out << "Product ID: " << p->getId() << "\n"
        << "Name: " << p->getName() << " (" << p->getAcronym() << ")\n"
        << "Barcode: " << p->getBarcode() << "\n"
        << "Category ID: " << p->getCategoryId() << "\n"
        << "Unit: " << p->getUnit() << "\n"
        << "Unit price: PKR " << p->getPrice() << "\n"
        << "Tax: PKR " << p->getTax() << "\n"
        << "Discount per unit: PKR " << p->getDiscount() << "\n"
        << "Available quantity: " << p->getQuantity() << "\n";
    return out.str();
}

bool ProductManager::updateStock(const std::string& barcode, double change) {
    auto it = std::find_if(products.begin(), products.end(),
        [&](const Product& p) { return p.getBarcode() == barcode; });
    if (it == products.end()) return false;

    double oldQty = it->getQuantity();
    double newQty = oldQty + change;
    if (newQty < 0) return false;

    it->setQuantity(newQty);
    if (!handler.updateProductRecord(*it)) {
        it->setQuantity(oldQty);
        return false;
    }
    return true;
}

bool ProductManager::validateProduct(const Product& product,const CategoryManager& categories,
    std::string& errorMessage) const {
    // name
    if (product.getName().empty()) {
        errorMessage = "Product name cannot be empty.";
        return false;
    }
    if (product.getName().find('#') != std::string::npos) {
        errorMessage = "Product name cannot contain '#'.";
        return false;
    }

    // acronym
    const std::string& acr = product.getAcronym();
    if (acr.empty() || acr.size() > 8) {
        errorMessage = "Acronym must be 1 to 8 characters.";
        return false;
    }
    if (acr.find(' ') != std::string::npos || acr.find('#') != std::string::npos) {
        errorMessage = "Acronym cannot contain spaces or '#'.";
        return false;
    }

    // unit
    if (product.getUnit() != "count" && product.getUnit() != "weight") {
        errorMessage = "Unit must be 'count' or 'weight'.";
        return false;
    }

    // numbers
    if (product.getPrice() <= 0) {
        errorMessage = "Price must be greater than 0.";
        return false;
    }
        if (product.getUnit() == "count" && !isWholeNumber(product.getQuantity())) {
            errorMessage = "Quantity of a count product must be a whole number.";
            return false;
        }
    if (product.getTax() < 0 || product.getDiscount() < 0 || product.getQuantity() < 0) {
        errorMessage = "Tax, discount and quantity cannot be negative.";
        return false;
    }
    if (product.getDiscount() > product.getPrice()) {
        errorMessage = "Discount cannot be more than the price.";
        return false;
    }

    // category
    if (!categories.categoryExists(product.getCategoryId())) {
        errorMessage = "Category does not exist.";
        return false;
    }

    // barcode: 6 digits, first two digits = category id
    const std::string& code = product.getBarcode();
    if (code.size() != 6) {
        errorMessage = "Barcode must be 6 digits.";
        return false;
    }
    for (char ch : code) {
        if (!std::isdigit(static_cast<unsigned char>(ch))) {
            errorMessage = "Barcode must contain digits only.";
            return false;
        }
    }
    if (code.substr(0, 2) != product.getCategoryId()) {
        errorMessage = "Barcode must start with the category id.";
        return false;
    }

    // barcode path
    const std::string& path = product.getBarcodePath();
    if (path.empty() || path.find(' ') != std::string::npos ||
        path.find('#') != std::string::npos) {
        errorMessage = "Barcode path cannot be empty or contain spaces or '#'.";
        return false;
    }

    // duplicates (skip the product itself, so editing works)
    for (const Product& p : products) {
        if (p.getId() == product.getId()) continue;
        if (p.getAcronym() == acr) {
            errorMessage = "Another product already uses this acronym.";
            return false;
        }
        if (p.getBarcode() == code) {
            errorMessage = "Another product already uses this barcode.";
            return false;
        }
    }
    return true;
}


std::string ProductManager::generateProductBarcode(
    const std::string& categoryId,
    const CategoryManager& categories) const {

    if (!categories.categoryExists(categoryId)) return "";

    bool taken[10000] = { false };        // taken[7] means serial "0007" is used

    for (const Product& p : products) {
        const std::string& code = p.getBarcode();
        if (code.size() != 6) continue;
        if (code.substr(0, 2) != categoryId) continue;

        // only use the serial if the last 4 characters are all digits
        bool allDigits = true;
        for (size_t i = 2; i < 6; i++)
            if (!std::isdigit(static_cast<unsigned char>(code[i])))
                allDigits = false;
        if (!allDigits) continue;

        taken[std::stoi(code.substr(2))] = true;
    }

    for (int serial = 0; serial <= 9999; serial++) {      // skip 0000
        if (!taken[serial]) {
            std::string s = std::to_string(serial);
            s = std::string(4 - s.size(), '0') + s;       // 7 becomes "0007"
            return categoryId + s;
        }
    }
    return "";                                            // category is full
}


bool ProductManager::addProduct(const std::string& categoryId,
    const std::string& acronym,
    const std::string& name,
    const std::string& unit,
    double price, double tax, double discount,
    double quantity,
    const CategoryManager& categories,
    Product& added, std::string& errorMessage) {
    // 1. category must exist
    if (!categories.categoryExists(categoryId)) {
        errorMessage = "Category does not exist.";
        return false;
    }

    // 2. barcode number
    std::string barcode = generateProductBarcode(categoryId, categories);
    if (barcode.empty()) {
        errorMessage = "No free barcode left in this category.";
        return false;
    }

    // 3. product id = biggest id + 1
    int maxId = 0;
    for (const Product& p : products)
        maxId = std::max(maxId, p.getId());
    int newId = maxId + 1;

    // 4. build the product
    std::string path = "barcodes/" + barcode + ".png";
    Product product(newId, barcode, categoryId, acronym, name, unit,
        price, tax, discount, quantity, path);

    // 5. validate
    if (!validateProduct(product, categories, errorMessage))
        return false;

    // 6. add in memory, then save, roll back if save fails
    products.push_back(product);
    if (!handler.addProductRecord(product)) {
        products.pop_back();
        errorMessage = "Could not save Product.txt.";
        return false;
    }

    added = product;
    return true;
}


const std::vector<Product>& ProductManager::getInventory() const {
    return getAllProducts();
}

std::optional<double> ProductManager::getProductStock(const std::string& barcode) const {
    auto p = findByBarcode(barcode);
    if (!p) return std::nullopt;
    return p->getQuantity();
}
bool ProductManager::increaseStock(const std::string& barcode, double amount,
    std::string& errorMessage) {
    auto p = findByBarcode(barcode);
    if (!p) {
        errorMessage = "Product not found.";
        return false;
    }
    if (amount <= 0) {
        errorMessage = "Amount must be greater than 0.";
        return false;
    }
    if (p->getUnit() == "count" && !isWholeNumber(amount)) {
        errorMessage = "This product is sold by count, so use a whole number.";
        return false;
    }
    if (!updateStock(barcode, amount)) {
        errorMessage = "Could not save Product.txt.";
        return false;
    }
    return true;
}

bool ProductManager::decreaseStock(const std::string& barcode, double amount,
    std::string& errorMessage) {
    auto p = findByBarcode(barcode);
    if (!p) {
        errorMessage = "Product not found.";
        return false;
    }
    if (amount <= 0) {
        errorMessage = "Amount must be greater than 0.";
        return false;
    }
    if (p->getUnit() == "count" && !isWholeNumber(amount)) {
        errorMessage = "This product is sold by count, so use a whole number.";
        return false;
    }
    if (amount > p->getQuantity()) {
        errorMessage = "Not enough stock.";
        return false;
    }
    if (!updateStock(barcode, -amount)) {
        errorMessage = "Could not save Product.txt.";
        return false;
    }
    return true;
}

bool ProductManager::setStock(const std::string& barcode, double newQuantity,std::string& errorMessage) {
    auto it = std::find_if(products.begin(), products.end(),
        [&](const Product& p) { return p.getBarcode() == barcode; });

    if (it == products.end()) {
        errorMessage = "Product not found.";
        return false;
    }
    if (newQuantity < 0) {
        errorMessage = "Quantity cannot be negative.";
        return false;
    }
    if (it->getUnit() == "count" && !isWholeNumber(newQuantity)) {
        errorMessage = "This product is sold by count, so use a whole number.";
        return false;
    }

    double oldQty = it->getQuantity();
    it->setQuantity(newQuantity);
    if (!handler.updateProductRecord(*it)) {
        it->setQuantity(oldQty);
        errorMessage = "Could not save Product.txt.";
        return false;
    }
    return true;
}

std::vector<Product> ProductManager::getLowStockProducts(double threshold) const {
    std::vector<Product> low;
    for (const Product& p : products)
        if (p.getQuantity() <= threshold)
            low.push_back(p);
    return low;
}

bool ProductManager::editProduct(int id, const std::string& acronym,
    const std::string& name,
    const std::string& unit,
    double price, double tax, double discount,
    const CategoryManager& categories,
    std::string& errorMessage) {
    auto it = std::find_if(products.begin(), products.end(),
        [&](const Product& p) { return p.getId() == id; });
    if (it == products.end()) {
        errorMessage = "Product not found.";
        return false;
    }

    Product old = *it;

    Product edited(old.getId(), old.getBarcode(), old.getCategoryId(),
        acronym, name, unit, price, tax, discount,
        old.getQuantity(), old.getBarcodePath());

    if (!validateProduct(edited, categories, errorMessage))
        return false;

    *it = edited;
    if (!handler.updateProductRecord(edited)) {
        *it = old;
        errorMessage = "Could not save Product.txt.";
        return false;
    }
    return true;
}