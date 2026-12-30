#include "OrderEditService.h"
#include <utility>


OrderEditService::OrderEditService(
    OrderManager& manager,
    IOrderRepository& repository,
    EditApprovalRegistry& approvals,
    OrderStockService* stock,
    OrderEditPolicy policy,
    Clock clock
    )
    : manager_(manager),
    repository_(repository),
    approvals_(approvals),
    stock_(stock),
    policy_(policy),
    clock_(std::move(clock))
{
}

// Load an order directly from storage.
std::optional<Order> OrderEditService::loadOrder(
    const std::string& orderId
    ) const
{
    return repository_.findOrderById(orderId);
}

// Find an order in held orders first, then storage.
std::optional<Order> OrderEditService::findOrderById(
    const std::string& orderId
    ) const
{
    const auto& held = manager_.getHeldOrders();

    auto it = held.find(orderId);

    if (it != held.end())
        return it->second;

    return loadOrder(orderId);
}

OrderResult OrderEditService::validateOrderEdit(const Order& order, UserRole role) const
{
    (void)role; // Both Cashier and Manager have the same editing permission.

    switch (order.getOrderStatus()) {
    case OrderStatus::InProgress:
    case OrderStatus::OnHold:
        return OrderResult::Success;

    case OrderStatus::Archived:
        return OrderResult::OrderArchived;

    case OrderStatus::Paid:
        // Both Cashier and Manager can edit paid orders within seven days.
        if (policy_.isWithinEditPeriod(order, clock_()))
            return OrderResult::Success;

        return OrderResult::EditPeriodExpired;
    }

    return OrderResult::NotAuthorized;
}


OrderResult OrderEditService::editOrder(const std::string& orderId, UserRole role) {
    if (manager_.isEditing()) return OrderResult::EditSessionActive;
    auto order = findOrderById(orderId);
    if (!order) return OrderResult::OrderNotFound;

    OrderResult allowed = validateOrderEdit(*order, role);
    if (allowed != OrderResult::Success) return allowed;
    OrderResult result = manager_.beginEdit(*order);
    if (result == OrderResult::Success) activeEditRole_ = role;
    return result;
}

OrderResult OrderEditService::updateOrder() {
    if (!manager_.isEditing()) return OrderResult::NoEditSession;

    const Order* original = manager_.getEditOriginal();
    auto edited = manager_.getEditedOrder();
    if (!original || !edited) return OrderResult::NoEditSession;
    if (!activeEditRole_) return OrderResult::NoEditSession;
    const OrderResult allowed = validateOrderEdit(*original, *activeEditRole_);
    if (allowed != OrderResult::Success) return allowed;
    if (edited->getItems().empty()) return OrderResult::EmptyOrder;   // use deleteOrder to remove an order

    // Stock was deducted when a paid order was paid, so only the difference changes now.
    // In-progress and on-hold orders never had stock deducted.
    const bool adjustStock = stock_ && original->getOrderStatus() == OrderStatus::Paid;
    if (adjustStock && !stock_->applyEdit(original->getItems(), edited->getItems()))
        return OrderResult::StockUpdateFailed;

    Order toSave = *edited;

    if (beforeSave_ && !beforeSave_(toSave)) {
        if (adjustStock)
            stock_->applyEdit(edited->getItems(), original->getItems());

        return OrderResult::SaveFailed;
    }

    if (!repository_.saveOrder(toSave)) {
        // Restore the original bill if the order could not be saved.
        if (beforeSave_) {
            Order rollbackOrder = *original;
            beforeSave_(rollbackOrder);
        }

        if (adjustStock)
            stock_->applyEdit(edited->getItems(), original->getItems());

        return OrderResult::SaveFailed;
    }
    approvals_.consume(edited->getOrderId());    // one approval = one edit
    const OrderResult result = manager_.finishEdit();
    activeEditRole_.reset();
    return result;
}

// ---------------------------------------------------------------------------
// B. paid order editing
// ---------------------------------------------------------------------------
bool OrderEditService::isWithinEditPeriod(const Order& order) const {
    return policy_.isWithinEditPeriod(order, clock_());
}
OrderResult OrderEditService::cancelEdit()
{
    if (!manager_.isEditing())
        return OrderResult::NoEditSession;

    const OrderResult result = manager_.abortEdit();

    if (result == OrderResult::Success)
        activeEditRole_.reset();

    return result;
}
OrderResult OrderEditService::requestEditApproval(const std::string& orderId) {
    auto order = findOrderById(orderId);

    if (!order)
        return OrderResult::OrderNotFound;

    if (order->getOrderStatus() == OrderStatus::Archived)
        return OrderResult::OrderArchived;

    if (order->getOrderStatus() != OrderStatus::Paid)
        return OrderResult::ApprovalNotNeeded;

    if (!isWithinEditPeriod(*order))
        return OrderResult::EditPeriodExpired;

    // Approval is no longer required.
    return OrderResult::Success;
}

OrderResult OrderEditService::approveOrderEdit(const std::string& orderId, UserRole role) {
    if (role != UserRole::Manager) return OrderResult::NotAuthorized;
    auto order = findOrderById(orderId);
    if (!order) return OrderResult::OrderNotFound;
    if (order->getOrderStatus() != OrderStatus::Paid)
        return order->getOrderStatus() == OrderStatus::Archived
            ? OrderResult::OrderArchived : OrderResult::ApprovalNotNeeded;
    if (approvals_.stateOf(orderId) != ApprovalState::Pending) return OrderResult::NoPendingRequest;
    if (!isWithinEditPeriod(*order)) return OrderResult::EditPeriodExpired;
    return approvals_.approve(orderId) ? OrderResult::Success : OrderResult::SaveFailed;
}

OrderResult OrderEditService::rejectOrderEdit(const std::string& orderId, UserRole role) {
    if (role != UserRole::Manager) return OrderResult::NotAuthorized;
    if (approvals_.stateOf(orderId) != ApprovalState::Pending) return OrderResult::NoPendingRequest;
    return approvals_.reject(orderId) ? OrderResult::Success : OrderResult::SaveFailed;
}

// ---------------------------------------------------------------------------
// C. deleting a stored order
// ---------------------------------------------------------------------------
OrderResult OrderEditService::deleteOrder(const std::string& orderId, UserRole role) {
    if (const Order* editing = manager_.getCurrentOrder();
        manager_.isEditing() && editing && editing->getOrderId() == orderId)
        return OrderResult::EditSessionActive;

    auto order = findOrderById(orderId);
    if (!order) return OrderResult::OrderNotFound;

    OrderResult allowed;
    if (order->getOrderStatus() == OrderStatus::Archived) {
        allowed = OrderResult::OrderArchived;
    } else if (order->getOrderStatus() == OrderStatus::Paid) {
        // An edit approval cannot be reused to delete a paid order.
        if (role != UserRole::Manager) return OrderResult::NotAuthorized;
        allowed = isWithinEditPeriod(*order) ? OrderResult::Success : OrderResult::EditPeriodExpired;
    } else {
        allowed = validateOrderEdit(*order, role);
    }
    if (allowed != OrderResult::Success) return allowed;

    const bool stockWasDeducted = stock_ && order->getOrderStatus() == OrderStatus::Paid;
    if (stockWasDeducted && !stock_->restore(*order)) return OrderResult::StockUpdateFailed;

    if (!repository_.deleteOrder(orderId)) {
        if (stockWasDeducted) stock_->deduct(*order);          // undo
        return OrderResult::SaveFailed;
    }

    manager_.discardHeldOrder(orderId);
    approvals_.consume(orderId);
    return OrderResult::Success;
}
