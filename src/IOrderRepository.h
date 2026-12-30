#pragma once
#include <optional>
#include <string>
#include "Order.h"

// Where existing orders are read from and written to. The order module only
// knows this interface; the text-file version is OrderFileRepository.
class IOrderRepository {
public:
    virtual ~IOrderRepository() = default;
    // Header and items together; nullopt if there is no such order.
    virtual std::optional<Order> findOrderById(const std::string& orderId) const = 0;
    // Inserts or replaces the order and its items.
    virtual bool saveOrder(const Order& order) = 0;
    virtual bool deleteOrder(const std::string& orderId) = 0;
};
