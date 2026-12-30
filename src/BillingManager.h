#ifndef BILLING_MANAGER_H
#define BILLING_MANAGER_H

#include <ctime>
#include <functional>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>
#include "Bill.h"
#include "BillDetail.h"
#include "BillDetailFileHandler.h"
#include "BillFileHandler.h"
#include "Order.h"
#include "OrderFileHandler.h"
#include "OrderManager.h"
#include "OrderResult.h"
#include "OrderTypes.h"
#include "ProductManager.h"
#include "SeasonManager.h"

using namespace std;

struct BillingResult {
    enum Value {
        Success,
        NoActiveOrder,
        OrderNotPlaced,
        EmptyOrder,
        ProductNotFound,
        InsufficientStock,
        InvalidPayment,
        OrderNotEditable,
        PersistenceFailed,
        InventoryUpdateFailed
    };

    Value value = Success;

    constexpr BillingResult() noexcept = default;
    constexpr BillingResult(Value v) noexcept : value(v) {}
    constexpr operator Value() const noexcept { return value; }

    constexpr operator OrderResult() const noexcept {
        switch (value) {
        case Success:               return OrderResult::Success;
        case NoActiveOrder:         return OrderResult::NoActiveOrder;
        case OrderNotPlaced:        return OrderResult::OrderNotPlaced;
        case EmptyOrder:            return OrderResult::EmptyOrder;
        case ProductNotFound:       return OrderResult::ProductNotFound;
        case InsufficientStock:     return OrderResult::InsufficientStock;
        case OrderNotEditable:      return OrderResult::OrderNotEditable;
        case PersistenceFailed:     return OrderResult::SaveFailed;
        case InventoryUpdateFailed: return OrderResult::StockUpdateFailed;
        case InvalidPayment:        break;
        }
        return OrderResult::OrderNotEditable;
    }
};

// Billing for Increment 3 (Member 4).
//
// Discounts on one bill:
//   item discount     - Product.txt discount per unit * quantity
//   seasonal discount - active season's percentage of the subtotal (needs setSeasonManager)
//   special discount  - percentage chosen by the manager, never above 8%, of the subtotal
// Total applicable discount = item + seasonal + special (never more than subtotal + tax).
//
// A payment writes Order.txt, OrderDetail.txt, Product.txt (stock, deducted ONCE here),
// Bill.txt and BillDetail.txt; if any step fails the earlier steps are undone.
class BillingManager {
public:
    using Clock = std::function<std::time_t()>;

    static constexpr double kMaxSpecialDiscountPercent = 8.0;

    BillingManager(
        ProductManager& productManager,
        OrderManager& orderManager,
        OrderFileHandler orderFileHandler,
        BillFileHandler billFileHandler,
        BillDetailFileHandler billDetailFileHandler = BillDetailFileHandler(),
        Clock clock = [] { return time(nullptr); }
        );

    string generateBillId();

    double calculateSubtotal(const Order& order) const;
    double calculateTotalTax(const Order& order) const;
    double calculateItemDiscount(const Order& order) const;
    double calculateSeasonalDiscount(const Order& order) const;
    double calculateSpecialDiscount(const Order& order) const;
    double calculateTotalDiscount(const Order& order) const;
    double calculateTotalPayable(const Order& order) const;

    // ---- special discount (manager) ----
    bool validateSpecialDiscount(double percent) const;                 // 0 .. 8 %
    bool setSpecialDiscountPercent(double percent);                     // false (and no change) if invalid
    double getSpecialDiscountPercent() const;
    double applySpecialDiscount(const Order& order, double percent) const;   // amount, 0 if invalid percent

    // ---- seasonal discount ----
    // The manager is not owned; pass nullptr to switch seasonal discounts off.
    void setSeasonManager(const SeasonManager* seasons) { seasonManager_ = seasons; }
    double getSeasonalDiscountPercent() const;                          // 0 when no season is active today

    optional<Bill> buildBill(const Order& order, const string& billId) const;
    vector<BillDetail> buildBillDetails(const Order& order, const string& billId) const;
    optional<Bill> generateBill(const Order& order);
    optional<Bill> previewBill(const Order& order) const;

    void setPaymentDetails(double amount, PaymentMode mode, const string& merchant = "");
    bool validatePayment(const Order& order) const;
    bool updatePaymentStatus(Bill& bill, const std::string& status) const;

    BillingResult finalizeBill(optional<Bill>& outBill);
    BillingResult holdCurrentOrder();
    OrderResult resumeHeldOrder(const string& orderId);
    BillingResult cancelCurrentOrder();

    // ---- paid-order editing (called through OrderEditService's before-save hook) ----
    // The stored bill of the order, if any.
    optional<Bill> findBillByOrderId(const string& orderId) const;
    optional<Bill> findBillById(const string& billId) const;
    // The product lines of a stored bill (BillDetail.txt), for printing / PDF.
    vector<BillDetail> getBillDetails(const string& billId) const;
    // Bill and bill lines of an edited paid order, not saved. Keeps Bill ID, date, time, customer
    // and the seasonal/special discount percentages of the original bill; amounts are recalculated.
    optional<Bill> rebuildBillForOrder(const Order& editedOrder) const;
    // Recalculates and saves Bill.txt + BillDetail.txt for the edited order. false if the order has no bill.
    bool updateBillForEditedOrder(const Order& editedOrder);

    double getLastChangeReturned() const { return changeReturned_; }
    double getChangeReturned() const { return changeReturned_; }
    const string& getLastPersistenceErrorPath() const { return lastPersistenceErrorPath_; }

private:
    void restoreSavedOrders();
    vector<BillItem> buildBillItems(const Order& order) const;
    vector<BillItem> buildBillItems(const vector<BillDetail>& details) const;
    optional<Bill> withItems(optional<Bill> bill) const;
    void registerExistingBillId(const string& billId);
    string currentDateString() const;
    string currentTimeString() const;

    ProductManager& productManager_;
    OrderManager& orderManager_;
    OrderFileHandler orderFileHandler_;
    BillFileHandler billFileHandler_;
    BillDetailFileHandler billDetailFileHandler_;
    Clock clock_;
    const SeasonManager* seasonManager_ = nullptr;

    std::unordered_set<std::string> usedBillIds_;
    double paymentAmount_ = 0.0;
    PaymentMode paymentMode_ = PaymentMode::NotSet;
    string merchantName_;
    double specialDiscountPercent_ = 0.0;
    double changeReturned_ = 0.0;
    string lastPersistenceErrorPath_;
};

const char* describe(BillingResult result);

#endif
