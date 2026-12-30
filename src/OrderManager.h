#pragma once
#include <ctime>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include "IProductCatalog.h"
#include "Order.h"
#include "OrderIdGenerator.h"
#include "OrderResult.h"

// Order workflow: create -> scan/add products -> place -> pay, plus hold/resume/cancel,
// and (increment 3) an "edit session" for reopening an existing order.
// Products are resolved and stock-checked through IProductCatalog; this class
// does no file I/O, billing maths or GUI work.
//
// Stock: this class only CHECKS stock; it never changes it. Stock is deducted exactly
// once, by BillingManager::finalizeBill() when the bill is paid. Changes to an order
// that is already paid are reconciled by OrderEditService (difference only).
class OrderManager {
public:
    using Clock = std::function<std::time_t()>;

    explicit OrderManager(const IProductCatalog& catalog,
                          OrderIdGenerator idGenerator = OrderIdGenerator(),
                          Clock clock = [] { return std::time(nullptr); });

    // Call for each ID loaded from Order.txt so new IDs never collide.
    void registerExistingOrderId(const std::string& id) { idGenerator_.registerExistingId(id); }

    OrderResult createOrder(const std::string& customerName, const std::string& customerContact = "");

    // 'quantity' is the amount requested now; stock is checked against
    // (quantity already in the order + quantity).
    OrderResult addProductToOrder(const std::string& barcode, double quantity);
    OrderResult removeProductFromOrder(const std::string& barcode);
    // 'quantity' is the new total for the product (also stock-checked).
    OrderResult updateProductQuantity(const std::string& barcode, double quantity);

    const Order* getCurrentOrder() const { return current_ ? &*current_ : nullptr; }
    // Sum of unit price * quantity, before tax and discount. 0 if no order.
    double calculateOrderSubtotal() const;

    // Locks the order so it is ready for billing (Member 4).
    OrderResult placeOrder();
    // After payment: marks the order paid, releases it from the manager and returns it
    // for saving. Returns nullopt if there is no placed order (or an edit is open).
    std::optional<Order> completePayment(double amount, PaymentMode mode, const std::string& merchant);

    OrderResult holdOrder();
    OrderResult resumeOrder(const std::string& orderId);
    // Restores a persisted on-hold order at startup without changing its contents.
    bool restoreHeldOrder(const Order& order);
    OrderResult cancelOrder();                     // discards the current order (or the edit in progress)
    const std::map<std::string, Order>& getHeldOrders() const { return held_; }
    bool discardHeldOrder(const std::string& orderId) { return held_.erase(orderId) > 0; }

    // ---- editing an existing order (used by OrderEditService) ----
    // Opens a copy of 'order' as the current order so the normal add/remove/update
    // functions work on it. The original is remembered until finishEdit()/abortEdit().
    OrderResult beginEdit(const Order& order);
    bool isEditing() const { return editOriginal_.has_value(); }
    const Order* getEditOriginal() const { return editOriginal_ ? &*editOriginal_ : nullptr; }
    // The order as it would be saved: edited items, original status and payment details.
    std::optional<Order> getEditedOrder() const;
    OrderResult finishEdit();                      // call after the edited order was saved
    OrderResult abortEdit();                       // throw the changes away

private:
    OrderResult validateQuantity(const ProductInfo& product, double quantity) const;
    bool hasActiveOrder() const { return current_.has_value(); }
    // Quantity of a product that stock has already been deducted for (paid order being edited).
    double alreadyDeducted(int productId) const;
std::optional<Order> suspendedCurrent_;
    const IProductCatalog& catalog_;
    OrderIdGenerator idGenerator_;
    Clock clock_;
    std::optional<Order> current_;
    std::optional<Order> editOriginal_;
    std::map<std::string, Order> held_;
};
