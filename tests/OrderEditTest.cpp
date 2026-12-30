// Tests for editing existing orders, the 7-day rule, manager approval and stock handling.
// Uses in-memory fakes only (no files, no Qt). Build:
//   g++ -std=c++17 -I../src OrderEditTest.cpp ../src/Order*.cpp ../src/EditApproval.cpp -o edit_test
#include <cmath>
#include <ctime>
#include <iostream>
#include <map>
#include "OrderEditService.h"

#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAILED line " << __LINE__ << ": " #cond "\n"; return 1; } } while (0)

// One fake shop acts as the product catalog AND the stock adjuster, sharing one stock table.
class FakeShop : public IProductCatalog, public IStockAdjuster {
public:
    std::map<std::string, ProductInfo> byBarcode;
    std::map<std::string, double> stock;
    std::optional<ProductInfo> findByBarcode(const std::string& b) const override {
        auto it = byBarcode.find(b);
        if (it == byBarcode.end()) return std::nullopt;
        return it->second;
    }
    bool checkStock(const std::string& b, double q) const override {
        auto it = stock.find(b);
        return q > 0 && it != stock.end() && q <= it->second;
    }
    bool adjustStock(const std::string& b, double change) override {
        auto it = stock.find(b);
        if (it == stock.end() || it->second + change < 0) return false;
        it->second += change;
        return true;
    }
};

class FakeRepository : public IOrderRepository {
public:
    std::map<std::string, Order> orders;
    bool failSave = false;
    std::optional<Order> findOrderById(const std::string& id) const override {
        auto it = orders.find(id);
        if (it == orders.end()) return std::nullopt;
        return it->second;
    }
    bool saveOrder(const Order& o) override { if (failSave) return false; orders[o.getOrderId()] = o; return true; }
    bool deleteOrder(const std::string& id) override { orders.erase(id); return true; }
};

static std::time_t at(int d, int m, int y) {
    std::tm tm{}; tm.tm_mday = d; tm.tm_mon = m - 1; tm.tm_year = y - 1900; tm.tm_hour = 12; tm.tm_isdst = -1;
    return std::mktime(&tm);
}

static Order makeOrder(const std::string& id, const std::string& date, OrderStatus status) {
    Order o(id, date, "10:00:00", "Ali");
    o.addItem(OrderItem(1, "100001", 3));    // rice x3
    o.addItem(OrderItem(2, "200002", 2));    // sugar x2 (weight)
    o.setOrderStatus(status);
    if (status == OrderStatus::Paid) o.setPaymentDate(date);
    return o;
}

int main() {
    FakeShop shop;
    shop.byBarcode["100001"] = {1, "100001", 50.0, false};
    shop.byBarcode["200002"] = {2, "200002", 120.0, true};
    shop.stock["100001"] = 7;      // stock AFTER the paid order took its 3
    shop.stock["200002"] = 10;

    const std::time_t now = at(22, 11, 2026);
    FakeRepository repo;
    repo.orders["00000118"] = makeOrder("00000118", "01-11-2026", OrderStatus::Paid);        // created earlier, paid 4 days ago
    repo.orders["00000118"].setPaymentDate("18-11-2026");
    repo.orders["00000112"] = makeOrder("00000112", "01-11-2026", OrderStatus::Paid);        // paid 10 days ago
    repo.orders["00000112"].setPaymentDate("12-11-2026");
    repo.orders["00000120"] = makeOrder("00000120", "20-11-2026", OrderStatus::InProgress);
    repo.orders["00000101"] = makeOrder("00000101", "01-11-2026", OrderStatus::Archived);

    OrderManager manager(shop, OrderIdGenerator(), [now] { return now; });
    OrderStockService stockService(shop);
    EditApprovalRegistry approvals;
    OrderEditService edits(manager, repo, approvals, &stockService, OrderEditPolicy(), [now] { return now; });

    // ---- seven-day rule ----
    OrderEditPolicy policy;
    CHECK(policy.isWithinEditPeriod("22-11-2026", now));       // same day
    CHECK(policy.isWithinEditPeriod("15-11-2026", now));       // exactly 7 days
    CHECK(!policy.isWithinEditPeriod("14-11-2026", now));      // 8 days
    CHECK(!policy.isWithinEditPeriod("23-11-2026", now));      // future
    CHECK(!policy.isWithinEditPeriod("31-02-2026", now));      // not a real date
    CHECK(!policy.isWithinEditPeriod("garbage", now));
    CHECK(policy.isWithinEditPeriod(repo.orders["00000118"], now));  // payment date controls, not creation date
    CHECK(!policy.isWithinEditPeriod(repo.orders["00000112"], now));

    // ---- finding / loading ----
    CHECK(edits.findOrderById("00000118").has_value());
    CHECK(!edits.findOrderById("99999999").has_value());
    CHECK(edits.loadOrder("00000118")->getItems().size() == 2);
    CHECK(edits.editOrder("99999999", UserRole::Cashier) == OrderResult::OrderNotFound);

    // ---- rules per status ----
    CHECK(edits.editOrder("00000101", UserRole::Manager) == OrderResult::OrderArchived);
    CHECK(edits.editOrder("00000112", UserRole::Manager) == OrderResult::EditPeriodExpired);
    CHECK(edits.requestEditApproval("00000112") == OrderResult::EditPeriodExpired);
    CHECK(edits.requestEditApproval("00000120") == OrderResult::ApprovalNotNeeded);
    CHECK(edits.requestEditApproval("00000101") == OrderResult::OrderArchived);

    // ---- paid order: request -> reject -> request -> approve ----
    CHECK(edits.editOrder("00000118", UserRole::Cashier) == OrderResult::ApprovalRequired);
    CHECK(edits.approveOrderEdit("00000118", UserRole::Manager) == OrderResult::NoPendingRequest);
    CHECK(edits.requestEditApproval("00000118") == OrderResult::Success);
    CHECK(edits.requestEditApproval("00000118") == OrderResult::ApprovalPending);
    CHECK(edits.editOrder("00000118", UserRole::Cashier) == OrderResult::ApprovalPending);
    CHECK(edits.approveOrderEdit("00000118", UserRole::Cashier) == OrderResult::NotAuthorized);
    CHECK(edits.rejectOrderEdit("00000118", UserRole::Cashier) == OrderResult::NotAuthorized);
    CHECK(approvals.pendingOrderIds().size() == 1);
    CHECK(edits.rejectOrderEdit("00000118", UserRole::Manager) == OrderResult::Success);
    CHECK(edits.editOrder("00000118", UserRole::Cashier) == OrderResult::ApprovalRejected);
    CHECK(edits.requestEditApproval("00000118") == OrderResult::Success);      // may ask again
    CHECK(edits.approveOrderEdit("00000118", UserRole::Manager) == OrderResult::Success);
    CHECK(edits.canEditOrder(*edits.findOrderById("00000118"), UserRole::Cashier));

    // ---- edit the paid order: stock is adjusted by the difference only ----
    CHECK(edits.editOrder("00000118", UserRole::Cashier) == OrderResult::Success);
    CHECK(manager.isEditing());
    CHECK(manager.holdOrder() == OrderResult::EditSessionActive);
    CHECK(manager.placeOrder() == OrderResult::EditSessionActive);
    CHECK(manager.createOrder("X") == OrderResult::OrderAlreadyActive);
    CHECK(edits.editOrder("00000120", UserRole::Cashier) == OrderResult::EditSessionActive);

    CHECK(manager.addProductToOrder("100001", 2) == OrderResult::Success);       // 3 -> 5 (needs 2 more, 7 left)
    CHECK(manager.addProductToOrder("100001", 6) == OrderResult::InsufficientStock);   // 11 total: needs 8 > 7
    CHECK(manager.updateProductQuantity("200002", 1) == OrderResult::Success);   // 2 -> 1 (gives 1 back)
    CHECK(manager.updateProductQuantity("100001", 10) == OrderResult::Success);  // needs 7 more: exactly what is left
    CHECK(manager.updateProductQuantity("100001", 11) == OrderResult::InsufficientStock);
    CHECK(manager.updateProductQuantity("100001", 5) == OrderResult::Success);
    CHECK(shop.stock["100001"] == 7);                                            // nothing changes until saved

    CHECK(edits.updateOrder() == OrderResult::Success);
    CHECK(!manager.isEditing() && manager.getCurrentOrder() == nullptr);
    CHECK(shop.stock["100001"] == 5);      // 7 - 2
    CHECK(shop.stock["200002"] == 11);     // 10 + 1
    const Order& saved = repo.orders["00000118"];
    CHECK(saved.getOrderStatus() == OrderStatus::Paid);
    CHECK(saved.getItemQuantity(1) == 5 && saved.getItemQuantity(2) == 1);
    CHECK(approvals.stateOf("00000118") == ApprovalState::None);                 // approval was single use
    CHECK(edits.editOrder("00000118", UserRole::Cashier) == OrderResult::ApprovalRequired);

    // ---- removing a product returns its stock; cancelling an edit changes nothing ----
    CHECK(edits.editOrder("00000118", UserRole::Manager) == OrderResult::ApprovalRequired);
    CHECK(edits.requestEditApproval("00000118") == OrderResult::Success);
    CHECK(edits.approveOrderEdit("00000118", UserRole::Manager) == OrderResult::Success);
    CHECK(edits.editOrder("00000118", UserRole::Manager) == OrderResult::Success);
    CHECK(manager.removeProductFromOrder("200002") == OrderResult::Success);
    CHECK(manager.cancelOrder() == OrderResult::Success);                              // discards the edit
    CHECK(!manager.isEditing() && repo.orders["00000118"].getItemQuantity(2) == 1 && shop.stock["200002"] == 11);
    // The approval remains valid because this edit was cancelled, not saved.
    CHECK(edits.editOrder("00000118", UserRole::Manager) == OrderResult::Success);
    CHECK(manager.removeProductFromOrder("200002") == OrderResult::Success);
    CHECK(edits.updateOrder() == OrderResult::Success);
    CHECK(shop.stock["200002"] == 12);                                                 // the 1 came back

    // ---- an edit that empties the order is refused; save failure rolls stock back ----
    CHECK(edits.requestEditApproval("00000118") == OrderResult::Success);
    CHECK(edits.approveOrderEdit("00000118", UserRole::Manager) == OrderResult::Success);
    CHECK(edits.editOrder("00000118", UserRole::Manager) == OrderResult::Success);
    CHECK(manager.removeProductFromOrder("100001") == OrderResult::Success);
    CHECK(edits.updateOrder() == OrderResult::EmptyOrder);
    CHECK(manager.isEditing());                                                        // still open
    CHECK(manager.addProductToOrder("200002", 3) == OrderResult::Success);
    repo.failSave = true;
    CHECK(edits.updateOrder() == OrderResult::SaveFailed);
    CHECK(shop.stock["100001"] == 5 && shop.stock["200002"] == 12);                    // rolled back
    repo.failSave = false;
    CHECK(manager.cancelOrder() == OrderResult::Success);
    CHECK(edits.updateOrder() == OrderResult::NoEditSession);

    // ---- in-progress order: editable by a cashier, stock untouched; hook can refresh the payment amount ----
    edits.setBeforeSaveHook([](Order& o) {
        o.setPayment(
            999.0,
            o.getPaymentMode(),
            o.getMerchantName()
            );

        return true;
    });
    CHECK(edits.editOrder("00000120", UserRole::Cashier) == OrderResult::Success);
    CHECK(manager.addProductToOrder("100001", 1) == OrderResult::Success);
    CHECK(edits.updateOrder() == OrderResult::Success);
    edits.setBeforeSaveHook(nullptr);
    CHECK(repo.orders["00000120"].getPaymentAmount() == 999.0);
    CHECK(repo.orders["00000120"].getOrderStatus() == OrderStatus::InProgress);
    CHECK(repo.orders["00000120"].getItemQuantity(1) == 4);
    CHECK(shop.stock["100001"] == 5);

    // ---- on-hold order: leaves the hold list while edited, returns after ----
    CHECK(manager.createOrder("Sara") == OrderResult::Success);
    CHECK(manager.addProductToOrder("100001", 1) == OrderResult::Success);
    std::string heldId = manager.getCurrentOrder()->getOrderId();
    CHECK(manager.holdOrder() == OrderResult::Success);
    CHECK(manager.getHeldOrders().count(heldId) == 1);
    CHECK(edits.editOrder(heldId, UserRole::Cashier) == OrderResult::Success);
    CHECK(manager.getHeldOrders().count(heldId) == 0);
    CHECK(manager.cancelOrder() == OrderResult::Success);                               // abort puts it back
    CHECK(manager.getHeldOrders().count(heldId) == 1);
    CHECK(edits.editOrder(heldId, UserRole::Cashier) == OrderResult::Success);
    CHECK(manager.addProductToOrder("100001", 1) == OrderResult::Success);
    repo.orders[heldId] = *manager.getEditedOrder();                                     // storage knows the order
    CHECK(edits.updateOrder() == OrderResult::Success);
    CHECK(manager.getHeldOrders().at(heldId).getItemQuantity(1) == 2);
    CHECK(manager.getHeldOrders().at(heldId).getOrderStatus() == OrderStatus::OnHold);

    // ---- OrderManager never changes stock (BillingManager deducts it, once, when the bill is paid) ----
    CHECK(manager.cancelOrder() == OrderResult::NoActiveOrder);
    CHECK(manager.resumeOrder(heldId) == OrderResult::Success);
    double before = shop.stock["100001"];
    CHECK(manager.addProductToOrder("100001", 1) == OrderResult::Success);
    CHECK(manager.placeOrder() == OrderResult::Success);
    auto paid = manager.completePayment(150, PaymentMode::Cash, "-");
    CHECK(paid && paid->getOrderStatus() == OrderStatus::Paid);
    CHECK(shop.stock["100001"] == before);
    CHECK(!manager.completePayment(150, PaymentMode::Cash, "-").has_value());

    // ---- deleting stored orders ----
    shop.stock["100001"] = 5; shop.stock["200002"] = 12;
    CHECK(edits.deleteOrder("00000101", UserRole::Manager) == OrderResult::OrderArchived);
    CHECK(edits.deleteOrder("00000118", UserRole::Cashier) == OrderResult::NotAuthorized);
    CHECK(edits.deleteOrder("00000120", UserRole::Cashier) == OrderResult::Success);     // never deducted
    CHECK(shop.stock["100001"] == 5);
    CHECK(repo.orders.count("00000120") == 0);
    CHECK(edits.deleteOrder("00000118", UserRole::Manager) == OrderResult::Success);     // was deducted: restore
    CHECK(shop.stock["100001"] == 10);                                                   // its 5 rice came back
    CHECK(shop.stock["200002"] == 12);                                                   // order had no sugar left
    CHECK(repo.orders.count("00000118") == 0);

    std::cout << "All order edit tests passed\n";
    return 0;
}
