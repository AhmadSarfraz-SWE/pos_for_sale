#pragma once
#include <optional>
#include <string>
#include <vector>
#include "Product.h"
#include "ProductFileHandler.h"
#include "CategoryManager.h"

class ProductManager {
public:
    explicit ProductManager(const ProductFileHandler& handler);

    bool loadProducts();
    std::optional<Product> findByBarcode(const std::string& barcode) const;
    std::optional<Product> findById(int id) const;
    const std::vector<Product>& getAllProducts() const;
    bool productExists(const std::string& barcode) const;
    bool checkStock(const std::string& barcode, double quantity) const;
    std::string getProductDescription(const std::string& barcode) const;
    bool updateStock(const std::string& barcode, double change);

    bool validateProduct(const Product& product,
        const CategoryManager& categories,
        std::string& errorMessage) const;
    std::string generateProductBarcode(const std::string& categoryId,
        const CategoryManager& categories) const;
    bool addProduct(const std::string& categoryId, const std::string& acronym,
        const std::string& name, const std::string& unit,
        double price, double tax, double discount, double quantity,
        const CategoryManager& categories,
        Product& added, std::string& errorMessage);
    bool editProduct(int id, const std::string& acronym, const std::string& name,
        const std::string& unit, double price, double tax,
        double discount, const CategoryManager& categories,
        std::string& errorMessage);

    const std::vector<Product>& getInventory() const;
    std::optional<double> getProductStock(const std::string& barcode) const;
    bool increaseStock(const std::string& barcode, double amount, std::string& errorMessage);
    bool decreaseStock(const std::string& barcode, double amount, std::string& errorMessage);
    bool setStock(const std::string& barcode, double newQuantity, std::string& errorMessage);
    std::vector<Product> getLowStockProducts(double threshold = 10) const;

    const std::string& getProductFilePath() const { return handler.filePath(); }

private:
    ProductFileHandler handler;
    std::vector<Product> products;
};
