#include "OrderStockService.h"
#include <cmath>
#include <utility>

void OrderStockService::accumulate(Changes& changes, const std::vector<OrderItem>& items, double sign) {
    for (const OrderItem& item : items)
        changes[item.getBarcode()] += sign * item.getQuantity();
}

bool OrderStockService::applyAll(const Changes& changes) {
    std::vector<std::pair<std::string, double>> done;
    for (const auto& [barcode, change] : changes) {
        if (std::fabs(change) < 1e-9) continue;
        if (!adjuster_.adjustStock(barcode, change)) {
            for (auto it = done.rbegin(); it != done.rend(); ++it)    // undo what was applied
                adjuster_.adjustStock(it->first, -it->second);
            return false;
        }
        done.emplace_back(barcode, change);
    }
    return true;
}

bool OrderStockService::deduct(const Order& order) {
    Changes c;
    accumulate(c, order.getItems(), -1.0);
    return applyAll(c);
}

bool OrderStockService::restore(const Order& order) {
    Changes c;
    accumulate(c, order.getItems(), +1.0);
    return applyAll(c);
}

bool OrderStockService::applyEdit(const std::vector<OrderItem>& before, const std::vector<OrderItem>& after) {
    Changes c;
    accumulate(c, before, +1.0);    // what was taken earlier comes back...
    accumulate(c, after, -1.0);     // ...and the new quantities are taken: net = difference
    return applyAll(c);
}
