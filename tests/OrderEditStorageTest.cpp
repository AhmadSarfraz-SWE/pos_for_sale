// Order editing with the REAL file classes: OrderFileHandler (Order.txt / OrderDetail.txt),
// ProductManager + Product file, and EditApproval.txt. Uses temporary files in the working directory.
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iostream>
#include "EditApprovalFileStore.h"
#include "OrderEditService.h"
#include "OrderFileRepository.h"
#include "ProductManagerCatalog.h"
#include "ProductManagerStock.h"

#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAILED line " << __LINE__ << ": " #cond "\n"; cleanup(); return 1; } } while (0)

static const char* kProducts = "EditTest_Product.txt";
static const char* kOrders   = "EditTest_Order.txt";
static const char* kDetails  = "EditTest_OrderDetail.txt";
static const char* kApprovals = "EditTest_Approval.txt";

static void cleanup() {
    for (const char* f : {kProducts, kOrders, kDetails, kApprovals}) std::remove(f);
}

static std::time_t at(int d, int m, int y) {
    std::tm tm{}; tm.tm_mday = d; tm.tm_mon = m - 1; tm.tm_year = y - 1900; tm.tm_hour = 12; tm.tm_isdst = -1;
    return std::mktime(&tm);
}

int main() {
    cleanup();
    {
        std::ofstream f(kProducts);
        f << "1 123456 RICE5KG Basmati Rice count 1850 120 50 40 a.png #\n";
        f << "3 345678 SUGAR Loose Sugar weight 180 0 5 25.5 a.png #\n";
    }

    ProductManager products{ProductFileHandler(kProducts)};
    CHECK(products.loadProducts());
    ProductManagerCatalog catalog(products);
    ProductManagerStock stockAdapter(products);
    OrderStockService stock(stockAdapter);

    const std::time_t now = at(22, 11, 2026);
    OrderManager manager(catalog, OrderIdGenerator(), [now] { return now; });

    OrderFileRepository repo{OrderFileHandler(kOrders, kDetails)};
    EditApprovalFileStore approvalStore(kApprovals);
    EditApprovalRegistry approvals(&approvalStore);
    OrderEditService edits(manager, repo, approvals, &stock, OrderEditPolicy(), [now] { return now; });

    // sell: 5 rice + 2.5 sugar, pay, and store the paid order (Member 4's job in the app)
    CHECK(manager.createOrder("Ali Khan", "0300") == OrderResult::Success);
    CHECK(manager.addProductToOrder("123456", 5) == OrderResult::Success);
    CHECK(manager.addProductToOrder("345678", 2.5) == OrderResult::Success);
    CHECK(manager.placeOrder() == OrderResult::Success);
    auto paid = manager.completePayment(9700, PaymentMode::Cash, "-");
    CHECK(paid.has_value());
    CHECK(paid->getPaymentDate() == "22-11-2026");
    for (const OrderItem& item : paid->getItems())      // what BillingManager::finalizeBill does
        CHECK(products.updateStock(item.getBarcode(), -item.getQuantity()));
    CHECK(repo.saveOrder(*paid));
    const std::string id = paid->getOrderId();
    CHECK(products.findByBarcode("123456")->getQuantity() == 35);      // deducted once

    // reload from disk: the stored order comes back with items and customer name
    auto loaded = edits.loadOrder(id);
    CHECK(loaded && loaded->getItems().size() == 2 && loaded->getCustomerName() == "Ali Khan");
    CHECK(loaded->getOrderStatus() == OrderStatus::Paid);
    CHECK(loaded->getPaymentDate() == "22-11-2026");

    // approval survives a restart
    CHECK(edits.requestEditApproval(id) == OrderResult::Success);
    {
        EditApprovalRegistry reloaded(&approvalStore);
        CHECK(reloaded.stateOf(id) == ApprovalState::Pending);
    }
    CHECK(edits.approveOrderEdit(id, UserRole::Manager) == OrderResult::Success);

    // edit: rice 5 -> 8, sugar removed
    CHECK(edits.editOrder(id, UserRole::Cashier) == OrderResult::Success);
    CHECK(manager.updateProductQuantity("123456", 8) == OrderResult::Success);
    CHECK(manager.removeProductFromOrder("345678") == OrderResult::Success);
    CHECK(edits.updateOrder() == OrderResult::Success);

    // Product file on disk reflects only the differences
    ProductManager reread{ProductFileHandler(kProducts)};
    CHECK(reread.loadProducts());
    CHECK(reread.findByBarcode("123456")->getQuantity() == 32);        // 35 - 3 more
    CHECK(reread.findByBarcode("345678")->getQuantity() == 25.5);      // 2.5 came back

    // Order files on disk reflect the edit
    auto stored = repo.findOrderById(id);
    CHECK(stored && stored->getItems().size() == 1 && stored->getItemQuantity(1) == 8);
    CHECK(stored->getOrderStatus() == OrderStatus::Paid);
    {
        EditApprovalRegistry reloaded(&approvalStore);
        CHECK(reloaded.stateOf(id) == ApprovalState::None);            // approval used up and saved
    }

    // delete: stock comes back, records are gone
    CHECK(edits.deleteOrder(id, UserRole::Manager) == OrderResult::Success);
    CHECK(products.findByBarcode("123456")->getQuantity() == 40);
    CHECK(!repo.findOrderById(id).has_value());

    cleanup();
    std::cout << "Order edit storage tests passed\n";
    return 0;
}
