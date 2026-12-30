#include "OrderFileRepository.h"

std::optional<Order> OrderFileRepository::findOrderById(const std::string& orderId) const {
    return handler_.findOrderById(orderId);
}

bool OrderFileRepository::saveOrder(const Order& order) {
    return handler_.saveOrderDetails(order) && handler_.saveOrder(order);
}

bool OrderFileRepository::deleteOrder(const std::string& orderId) {
    return handler_.removeOrderDetails(orderId) && handler_.removeOrderRecord(orderId);
}
