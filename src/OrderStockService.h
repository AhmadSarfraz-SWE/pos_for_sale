#pragma once
#include <map>
#include <string>
#include <vector>
#include "IStockAdjuster.h"
#include "Order.h"

// The ONE place that decides how an order changes stock.
//   deduct()    - payment confirmed: stock goes down by the order's quantities
//   applyEdit() - a paid order was edited: only the difference is applied
//   restore()   - a paid order was deleted: its quantities go back
// Adding products to an order never touches stock (it is only checked), so
// confirming an order cannot deduct twice.
// Every call is all-or-nothing: if one product fails, earlier changes are undone.
class OrderStockService {
public:
    explicit OrderStockService(IStockAdjuster& adjuster) : adjuster_(adjuster) {}

    bool deduct(const Order& order);
    bool restore(const Order& order);
    bool applyEdit(const std::vector<OrderItem>& before, const std::vector<OrderItem>& after);

private:
    using Changes = std::map<std::string, double>;   // barcode -> change in stock
    static void accumulate(Changes& changes, const std::vector<OrderItem>& items, double sign);
    bool applyAll(const Changes& changes);

    IStockAdjuster& adjuster_;
};
