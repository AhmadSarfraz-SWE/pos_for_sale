#pragma once
#include <ctime>
#include <functional>
#include <optional>
#include <string>
#include "EditApproval.h"
#include "IOrderRepository.h"
#include "Order.h"
#include "OrderEditPolicy.h"
#include "OrderManager.h"
#include "OrderResult.h"
#include "OrderStockService.h"

// Reopening and changing orders that already exist (increment 3).
//
// Rules (validateOrderEdit):
//   in-progress / on-hold  -> editable
//   paid                   -> within 7 days AND manager approval (a manager editing needs none)
//   archived               -> never editable
//
// Flow:  findOrderById -> editOrder -> (add / remove / update products on OrderManager)
//        -> updateOrder.  For a paid order first: requestEditApproval -> approveOrderEdit.
//
// The products themselves are changed through OrderManager (unchanged functions);
// this class decides whether an edit is allowed and saves it, with stock and storage kept consistent.
class OrderEditService {
public:
    using Clock = std::function<std::time_t()>;
    // Runs on a copy of the edited order just before it is saved, e.g. to refresh the payment
    // amount from BillingManager. It must not change the items (stock was computed from them).
    using BeforeSaveHook = std::function<bool(Order&)>;

    OrderEditService(OrderManager& manager,
                     IOrderRepository& repository,
                     EditApprovalRegistry& approvals,
                     OrderStockService* stock = nullptr,       // null: stock is not adjusted
                     OrderEditPolicy policy = OrderEditPolicy(),
                     Clock clock = [] { return std::time(nullptr); });

    // ---- A. existing order editing ----
    std::optional<Order> findOrderById(const std::string& orderId) const;  // held orders first, then storage
    std::optional<Order> loadOrder(const std::string& orderId) const;      // from storage, with its items
    OrderResult validateOrderEdit(const Order& order, UserRole role) const;
    OrderResult editOrder(const std::string& orderId, UserRole role);      // opens it on the OrderManager
    OrderResult updateOrder();
OrderResult cancelEdit();    // saves the modifications
    void setBeforeSaveHook(BeforeSaveHook hook) { beforeSave_ = std::move(hook); }

    // ---- B. paid order editing ----
    bool isWithinEditPeriod(const Order& order) const;
    OrderResult requestEditApproval(const std::string& orderId);
    OrderResult approveOrderEdit(const std::string& orderId, UserRole role);
    OrderResult rejectOrderEdit(const std::string& orderId, UserRole role);
    bool canEditOrder(const Order& order, UserRole role) const { return validateOrderEdit(order, role) == OrderResult::Success; }

    // ---- C. deleting a stored order (restores stock if it had been deducted) ----
    OrderResult deleteOrder(const std::string& orderId, UserRole role);

private:
    OrderManager& manager_;
    IOrderRepository& repository_;
    EditApprovalRegistry& approvals_;
    OrderStockService* stock_;
    OrderEditPolicy policy_;
    Clock clock_;
    BeforeSaveHook beforeSave_;
    std::optional<UserRole> activeEditRole_;
};
