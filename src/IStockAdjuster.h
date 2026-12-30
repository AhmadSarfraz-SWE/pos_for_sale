#pragma once
#include <string>

// Changes stock levels. Separate from IProductCatalog (which only reads) so each
// interface stays small (ISP). Member 1's ProductManager::updateStock() sits behind it.
class IStockAdjuster {
public:
    virtual ~IStockAdjuster() = default;
    // change > 0 adds stock back, change < 0 removes stock.
    // Must return false (and change nothing) if stock would go below zero.
    virtual bool adjustStock(const std::string& barcode, double change) = 0;
};
