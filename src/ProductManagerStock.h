#pragma once
#include "IStockAdjuster.h"
#include "ProductManager.h"

// Adapter: lets OrderStockService change stock through Member 1's ProductManager.
class ProductManagerStock : public IStockAdjuster {
public:
    explicit ProductManagerStock(ProductManager& products) : products_(products) {}
    bool adjustStock(const std::string& barcode, double change) override {
        return products_.updateStock(barcode, change);
    }
private:
    ProductManager& products_;
};
