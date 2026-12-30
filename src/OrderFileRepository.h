#pragma once
#include "IOrderRepository.h"
#include "OrderFileHandler.h"

// Adapter: stores orders through Member 4's OrderFileHandler (Order.txt + OrderDetail.txt).
class OrderFileRepository : public IOrderRepository {
public:
    explicit OrderFileRepository(const OrderFileHandler& handler) : handler_(handler) {}

    std::optional<Order> findOrderById(const std::string& orderId) const override;
    bool saveOrder(const Order& order) override;
    bool deleteOrder(const std::string& orderId) override;

private:
    OrderFileHandler handler_;
};
