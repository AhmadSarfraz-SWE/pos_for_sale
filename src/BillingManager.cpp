
#include "BillingManager.h"
#include "SeasonManager.h"

#include <utility>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <vector>

using namespace std;


namespace {

tm toLocal(time_t t)
{
    tm tmStruct{};

#ifdef _WIN32
    localtime_s(&tmStruct, &t);
#else
    localtime_r(&t, &tmStruct);
#endif

    return tmStruct;
}

} // namespace

BillingManager::BillingManager(
    ProductManager& productManager,
    OrderManager& orderManager,
    OrderFileHandler orderFileHandler,
    BillFileHandler billFileHandler,
    BillDetailFileHandler billDetailFileHandler,
    Clock clock
    )
    : productManager_(productManager),
    orderManager_(orderManager),
    orderFileHandler_(std::move(orderFileHandler)),
    billFileHandler_(std::move(billFileHandler)),
    billDetailFileHandler_(std::move(billDetailFileHandler)),
    clock_(std::move(clock))
{
    for (const auto& existingBill : billFileHandler_.loadBills()) {
        registerExistingBillId(existingBill.getBillId());

        // Migrate older inline bill items into BillDetail.txt.
        if (!existingBill.getItems().empty()
            && billDetailFileHandler_
                   .findBillDetailsById(existingBill.getBillId()).empty()) {

            vector<BillDetail> migrated;

            for (const BillItem& item : existingBill.getItems()) {
                migrated.emplace_back(
                    existingBill.getBillId(),
                    item.productAcronym,
                    item.unitPriceWithoutTax,
                    item.quantity,
                    item.discountPerUnit * item.quantity
                    );
            }

            billDetailFileHandler_.saveBillDetails(migrated);
        }
    }

    restoreSavedOrders();
}

void BillingManager::restoreSavedOrders()
{
    for (const Order& existingOrder : orderFileHandler_.loadOrders()) {
        orderManager_.registerExistingOrderId(existingOrder.getOrderId());

        if (existingOrder.getOrderStatus() == OrderStatus::OnHold) {
            orderManager_.restoreHeldOrder(existingOrder);
        }
    }
}

void BillingManager::registerExistingBillId(const string& billId)
{
    if (billId.size() != 9) {
        return;
    }

    for (char c : billId) {
        if (!isdigit(static_cast<unsigned char>(c))) {
            return;
        }
    }

    usedBillIds_.insert(billId);
}

string BillingManager::currentDateString() const
{
    tm tmStruct = toLocal(clock_());

    ostringstream oss;
    oss << setfill('0')
        << setw(4) << (tmStruct.tm_year + 1900) << '-'
        << setw(2) << (tmStruct.tm_mon + 1) << '-'
        << setw(2) << tmStruct.tm_mday;

    return oss.str();
}

string BillingManager::currentTimeString() const
{
    tm tmStruct = toLocal(clock_());

    ostringstream oss;
    oss << setfill('0')
        << setw(2) << tmStruct.tm_hour << ':'
        << setw(2) << tmStruct.tm_min << ':'
        << setw(2) << tmStruct.tm_sec;

    return oss.str();
}

string BillingManager::generateBillId()
{
    tm tmStruct = toLocal(clock_());
    int dayOfMonth = tmStruct.tm_mday;

    if (dayOfMonth < 1 || dayOfMonth > 31) {
        dayOfMonth = 1;
    }

    for (int seq = 1; seq <= 9999999; ++seq) {
        char buf[16];
        snprintf(buf, sizeof(buf), "%07d%02d", seq, dayOfMonth);

        if (usedBillIds_.insert(buf).second) {
            return buf;
        }
    }

    throw runtime_error("No free 9-digit Bill IDs left.");
}

double BillingManager::calculateSubtotal(const Order& order) const
{
    double subtotal = 0.0;

    for (const auto& item : order.getItems()) {
        auto prod = productManager_.findByBarcode(item.getBarcode());

        if (prod) {
            subtotal += prod->getPrice() * item.getQuantity();
        }
    }

    return subtotal;
}

double BillingManager::calculateTotalTax(const Order& order) const
{
    double totalTax = 0.0;

    for (const auto& item : order.getItems()) {
        auto prod = productManager_.findByBarcode(item.getBarcode());

        if (prod) {
            totalTax += prod->getTax() * item.getQuantity();
        }
    }

    return totalTax;
}


double BillingManager::calculateItemDiscount(const Order& order) const
{
    double itemDiscount = 0.0;

    for (const auto& item : order.getItems()) {
        auto prod = productManager_.findByBarcode(item.getBarcode());

        if (prod) {
            itemDiscount += prod->getDiscount() * item.getQuantity();
        }
    }

    return itemDiscount;
}

bool BillingManager::validateSpecialDiscount(double percent) const
{
    return isfinite(percent)
    && percent >= 0.0
        && percent <= kMaxSpecialDiscountPercent;
}

bool BillingManager::setSpecialDiscountPercent(double percent)
{
    if (!validateSpecialDiscount(percent)) {
        return false;
    }

    specialDiscountPercent_ = percent;
    return true;
}

double BillingManager::getSpecialDiscountPercent() const
{
    return specialDiscountPercent_;
}

double BillingManager::applySpecialDiscount(
    const Order& order,
    double percent
    ) const
{
    if (!validateSpecialDiscount(percent)) {
        return 0.0;
    }

    return calculateSubtotal(order) * (percent / 100.0);
}

// Seasonal discount connection and lookup.

double BillingManager::getSeasonalDiscountPercent() const
{
    if (!seasonManager_) {
        return 0.0;
    }

    const string today = currentDateString();

    auto season = seasonManager_->getActiveSeason(today);

    if (!season) {
        return 0.0;
    }

    return season->getDiscountPercentage();
}


double BillingManager::calculateSeasonalDiscount(const Order& order) const
{
    return calculateSubtotal(order)
    * (getSeasonalDiscountPercent() / 100.0);
}

double BillingManager::calculateSpecialDiscount(const Order& order) const
{
    return applySpecialDiscount(order, specialDiscountPercent_);
}

double BillingManager::calculateTotalDiscount(const Order& order) const
{
    const double total =
        calculateItemDiscount(order)
        + calculateSeasonalDiscount(order)
        + calculateSpecialDiscount(order);

    const double ceiling = calculateSubtotal(order) + calculateTotalTax(order);

    return min(total, ceiling);
}

double BillingManager::calculateTotalPayable(const Order& order) const
{
    double payable =
        calculateSubtotal(order)
        + calculateTotalTax(order)
        - calculateTotalDiscount(order);

    if (payable < 0.0) {
        payable = 0.0;
    }

    return payable;
}

vector<BillItem> BillingManager::buildBillItems(const Order& order) const
{
    vector<BillItem> items;
    items.reserve(order.getItems().size());

    for (const auto& item : order.getItems()) {
        auto prod = productManager_.findByBarcode(item.getBarcode());

        if (!prod) {
            continue;
        }

        BillItem line;
        line.barcode = prod->getBarcode();
        line.productAcronym = prod->getAcronym();
        line.unitPriceWithoutTax = prod->getPrice();
        line.taxPerUnit = prod->getTax();
        line.discountPerUnit = prod->getDiscount();
        line.quantity = item.getQuantity();

        items.push_back(line);
    }

    return items;
}

vector<BillItem> BillingManager::buildBillItems(
    const vector<BillDetail>& details
    ) const
{
    vector<BillItem> items;
    items.reserve(details.size());

    for (const auto& detail : details) {
        BillItem line;

        line.productAcronym = detail.getProductAcronym();
        line.unitPriceWithoutTax = detail.getProductUnitPriceWithoutTax();
        line.quantity = detail.getProductQuantity();

        if (line.quantity > 0.0) {
            line.discountPerUnit =
                detail.getDiscountOnBoughtProduct() / line.quantity;
        }

        for (const auto& prod : productManager_.getAllProducts()) {
            if (prod.getAcronym() == line.productAcronym) {
                line.barcode = prod.getBarcode();
                line.taxPerUnit = prod.getTax();
                break;
            }
        }

        items.push_back(line);
    }

    return items;
}

optional<Bill> BillingManager::withItems(optional<Bill> bill) const
{
    if (bill) {
        const auto details =
            billDetailFileHandler_.findBillDetailsById(bill->getBillId());

        if (!details.empty()) {
            bill->setItems(buildBillItems(details));
        }
    }

    return bill;
}

vector<BillDetail> BillingManager::buildBillDetails(
    const Order& order,
    const string& billId
    ) const
{
    vector<BillDetail> details;
    details.reserve(order.getItems().size());

    for (const auto& item : order.getItems()) {
        auto prod = productManager_.findByBarcode(item.getBarcode());

        if (!prod) {
            return {};
        }

        details.emplace_back(
            billId,
            prod->getAcronym(),
            prod->getPrice(),
            item.getQuantity(),
            prod->getDiscount() * item.getQuantity()
            );
    }

    return details;
}

optional<Bill> BillingManager::buildBill(
    const Order& order,
    const string& billId
    ) const
{
    if (order.getItems().empty()) {
        return nullopt;
    }

    for (const auto& item : order.getItems()) {
        auto prod = productManager_.findByBarcode(item.getBarcode());

        if (!prod) {
            return nullopt;
        }
    }

    double withoutTax = calculateSubtotal(order);
    double tax = calculateTotalTax(order);
    double totalDiscount = calculateTotalDiscount(order);
    double payable = calculateTotalPayable(order);
    double seasonalAmount = calculateSeasonalDiscount(order);
    double specialAmount = calculateSpecialDiscount(order);
    double balance = max(0.0, paymentAmount_ - payable);

    Bill bill(
        billId,
        order.getCustomerName(),
        order.getOrderId(),
        withoutTax,
        tax,
        totalDiscount,
        payable,
        paymentAmount_,
        balance,
        toString(order.getOrderStatus()),
        seasonalAmount,
        specialAmount,
        currentDateString(),
        currentTimeString()
        );

    bill.setItems(buildBillItems(order));

    return bill;
}

optional<Bill> BillingManager::generateBill(const Order& order)
{
    if (order.getItems().empty()) {
        return nullopt;
    }

    string id = generateBillId();
    auto bill = buildBill(order, id);

    if (!bill) {
        usedBillIds_.erase(id);
    }

    return bill;
}

optional<Bill> BillingManager::previewBill(const Order& order) const
{
    return buildBill(order, "000000000");
}

void BillingManager::setPaymentDetails(
    double amount,
    PaymentMode mode,
    const string& merchant
    )
{
    paymentAmount_ = amount;
    paymentMode_ = mode;
    merchantName_ = merchant;
}

bool BillingManager::validatePayment(const Order& order) const
{
    if (order.getItems().empty()) {
        return false;
    }

    if (paymentMode_ == PaymentMode::NotSet) {
        return false;
    }

    if (paymentMode_ != PaymentMode::Cash && merchantName_.empty()) {
        return false;
    }

    double payable = calculateTotalPayable(order);

    if (paymentAmount_ + 1e-6 < payable) {
        return false;
    }

    return true;
}

bool BillingManager::updatePaymentStatus(
    Bill& bill,
    const string& status
    ) const
{
    if (status.empty()) {
        return false;
    }

    bill.setBillPaymentStatus(status);
    return true;
}

BillingResult BillingManager::finalizeBill(optional<Bill>& outBill)
{
    outBill.reset();
    changeReturned_ = 0.0;
    lastPersistenceErrorPath_.clear();

    const Order* current = orderManager_.getCurrentOrder();

    if (!current) {
        return BillingResult::NoActiveOrder;
    }

    if (!current->isLocked()) {
        return BillingResult::OrderNotPlaced;
    }

    if (current->getItems().empty()) {
        return BillingResult::EmptyOrder;
    }

    for (const auto& item : current->getItems()) {
        auto prod = productManager_.findByBarcode(item.getBarcode());

        if (!prod) {
            return BillingResult::ProductNotFound;
        }

        if (!productManager_.checkStock(
                item.getBarcode(),
                item.getQuantity())) {
            return BillingResult::InsufficientStock;
        }
    }

    if (!validatePayment(*current)) {
        return BillingResult::InvalidPayment;
    }

    const string billId = generateBillId();
    auto billOpt = buildBill(*current, billId);

    if (!billOpt) {
        usedBillIds_.erase(billId);
        return BillingResult::ProductNotFound;
    }

    vector<BillDetail> details = buildBillDetails(*current, billId);

    if (details.empty()) {
        usedBillIds_.erase(billId);
        return BillingResult::ProductNotFound;
    }

    Bill bill = std::move(*billOpt);
    updatePaymentStatus(bill, toString(OrderStatus::Paid));

    Order completed = *current;
    const double payable = bill.getTotalPayableBill();

    completed.setPayment(payable, paymentMode_, merchantName_);

    tm paidAt = toLocal(clock_());
    char paymentDate[48];

    snprintf(
        paymentDate,
        sizeof(paymentDate),
        "%02d-%02d-%04d",
        paidAt.tm_mday,
        paidAt.tm_mon + 1,
        paidAt.tm_year + 1900
        );

    completed.setPaymentDate(paymentDate);
    completed.setOrderStatus(OrderStatus::Paid);

    const string orderId = completed.getOrderId();

    optional<Order> previous =
        orderFileHandler_.findOrderById(orderId);

    auto fail = [&](BillingResult result, const string& path) {
        lastPersistenceErrorPath_ = path;
        usedBillIds_.erase(billId);
        return result;
    };

    auto restoreOrderFiles = [&]() {
        if (previous) {
            if (!orderFileHandler_.saveOrder(*previous)) {
                lastPersistenceErrorPath_ +=
                    "\nCleanup also failed: Order.txt";
            }

            const bool detailsOk = previous->getItems().empty()
                                       ? orderFileHandler_.removeOrderDetails(orderId)
                                       : orderFileHandler_.saveOrderDetails(*previous);

            if (!detailsOk) {
                lastPersistenceErrorPath_ +=
                    "\nCleanup also failed: OrderDetail.txt";
            }
        }
        else {
            if (!orderFileHandler_.removeOrderDetails(orderId)) {
                lastPersistenceErrorPath_ +=
                    "\nCleanup also failed: OrderDetail.txt";
            }

            if (!orderFileHandler_.removeOrderRecord(orderId)) {
                lastPersistenceErrorPath_ +=
                    "\nCleanup also failed: Order.txt";
            }
        }
    };

    if (!orderFileHandler_.saveOrder(completed)) {
        BillingResult r =
            fail(BillingResult::PersistenceFailed, "Order.txt");

        restoreOrderFiles();
        return r;
    }

    if (!orderFileHandler_.saveOrderDetails(completed)) {
        BillingResult r =
            fail(BillingResult::PersistenceFailed, "OrderDetail.txt");

        restoreOrderFiles();
        return r;
    }

    vector<pair<string, double>> deducted;

    auto rollbackStock = [&]() {
        for (const auto& prev : deducted) {
            if (!productManager_.updateStock(prev.first, prev.second)) {
                lastPersistenceErrorPath_ +=
                    "\nInventory rollback also failed: "
                    + productManager_.getProductFilePath();
            }
        }
    };

    for (const auto& item : completed.getItems()) {
        if (!productManager_.updateStock(
                item.getBarcode(),
                -item.getQuantity())) {

            BillingResult r = fail(
                BillingResult::InventoryUpdateFailed,
                productManager_.getProductFilePath()
                );

            rollbackStock();
            restoreOrderFiles();
            return r;
        }

        deducted.emplace_back(
            item.getBarcode(),
            item.getQuantity()
            );
    }

    if (!billFileHandler_.saveBill(bill)) {
        BillingResult r =
            fail(BillingResult::PersistenceFailed, "Bill.txt");

        rollbackStock();
        restoreOrderFiles();
        return r;
    }

    if (!billDetailFileHandler_.saveBillDetails(details)) {
        BillingResult r =
            fail(BillingResult::PersistenceFailed, "BillDetail.txt");

        billFileHandler_.removeBill(bill.getBillId());
        rollbackStock();
        restoreOrderFiles();
        return r;
    }

    orderManager_.completePayment(
        payable,
        paymentMode_,
        merchantName_
        );
    changeReturned_ = bill.getBalanceReturned();

    if (changeReturned_ < 0.0) {
        changeReturned_ = 0.0;
    }

    // Return the successfully finalized bill to the caller.
    outBill = bill;

    paymentAmount_ = 0.0;
    paymentMode_ = PaymentMode::NotSet;
    merchantName_.clear();

    return BillingResult::Success;

}

BillingResult BillingManager::holdCurrentOrder()
{
    lastPersistenceErrorPath_.clear();

    const Order* current = orderManager_.getCurrentOrder();

    if (!current) {
        return BillingResult::NoActiveOrder;
    }

    const string id = current->getOrderId();

    switch (orderManager_.holdOrder()) {
    case OrderResult::Success:
        break;

    case OrderResult::NoActiveOrder:
        return BillingResult::NoActiveOrder;

    case OrderResult::EmptyOrder:
        return BillingResult::EmptyOrder;

    default:
        return BillingResult::OrderNotEditable;
    }

    const Order& held = orderManager_.getHeldOrders().at(id);

    if (!orderFileHandler_.saveOrder(held)) {
        lastPersistenceErrorPath_ = "Order.txt";
        orderManager_.resumeOrder(id);
        return BillingResult::PersistenceFailed;
    }

    if (!orderFileHandler_.saveOrderDetails(held)) {
        lastPersistenceErrorPath_ = "OrderDetail.txt";
        orderFileHandler_.removeOrderRecord(id);
        orderManager_.resumeOrder(id);
        return BillingResult::PersistenceFailed;
    }

    return BillingResult::Success;
}

OrderResult BillingManager::resumeHeldOrder(const string& orderId)
{
    return orderManager_.resumeOrder(orderId);
}

BillingResult BillingManager::cancelCurrentOrder()
{
    lastPersistenceErrorPath_.clear();

    const Order* current = orderManager_.getCurrentOrder();

    if (!current) {
        return BillingResult::NoActiveOrder;
    }

    const string id = current->getOrderId();

    orderManager_.cancelOrder();

    const bool detailsOk =
        orderFileHandler_.removeOrderDetails(id);

    const bool recordOk =
        orderFileHandler_.removeOrderRecord(id);

    if (!detailsOk || !recordOk) {
        lastPersistenceErrorPath_ =
            !recordOk ? "Order.txt" : "OrderDetail.txt";

        return BillingResult::PersistenceFailed;
    }

    return BillingResult::Success;
}

optional<Bill> BillingManager::findBillByOrderId(
    const string& orderId
    ) const
{
    return withItems(
        billFileHandler_.findBillByOrderId(orderId)
        );
}

optional<Bill> BillingManager::findBillById(
    const string& billId
    ) const
{
    return withItems(
        billFileHandler_.findBillById(billId)
        );
}

vector<BillDetail> BillingManager::getBillDetails(
    const string& billId
    ) const
{
    return billDetailFileHandler_.findBillDetailsById(billId);
}

optional<Bill> BillingManager::rebuildBillForOrder(
    const Order& editedOrder
    ) const
{
    auto old =
        billFileHandler_.findBillByOrderId(editedOrder.getOrderId());

    if (!old || editedOrder.getItems().empty()) {
        return nullopt;
    }

    for (const auto& item : editedOrder.getItems()) {
        if (!productManager_.findByBarcode(item.getBarcode())) {
            return nullopt;
        }
    }

    const double withoutTax = calculateSubtotal(editedOrder);
    const double tax = calculateTotalTax(editedOrder);
    const double oldSubtotal = old->getTotalBillWithoutTax();

    // Preserve the discount percentages from the original bill.
    double seasonalAmount = 0.0;
    double specialAmount = 0.0;

    if (oldSubtotal > 0.0) {
        seasonalAmount =
            withoutTax * (old->getSeasonalDiscount() / oldSubtotal);

        specialAmount =
            withoutTax * (old->getSpecialDiscount() / oldSubtotal);
    }

    const double totalDiscount = min(
        calculateItemDiscount(editedOrder)
            + seasonalAmount
            + specialAmount,
        withoutTax + tax
        );

    const double payable =
        max(0.0, withoutTax + tax - totalDiscount);

    const double received = old->getAmountReceived();

    Bill rebuilt(
        old->getBillId(),
        editedOrder.getCustomerName(),
        editedOrder.getOrderId(),
        withoutTax,
        tax,
        totalDiscount,
        payable,
        received,
        max(0.0, received - payable),
        old->getBillPaymentStatus(),
        seasonalAmount,
        specialAmount,
        old->getBillDate(),
        old->getBillTime()
        );

    rebuilt.setItems(buildBillItems(editedOrder));

    return rebuilt;
}

bool BillingManager::updateBillForEditedOrder(
    const Order& editedOrder
    )
{
    lastPersistenceErrorPath_.clear();

    auto rebuilt = rebuildBillForOrder(editedOrder);

    if (!rebuilt) {
        return false;
    }

    const vector<BillDetail> newDetails =
        buildBillDetails(editedOrder, rebuilt->getBillId());

    if (newDetails.empty()) {
        return false;
    }

    const auto oldBill =
        billFileHandler_.findBillById(rebuilt->getBillId());

    if (!billFileHandler_.updateBill(*rebuilt)) {
        lastPersistenceErrorPath_ = "Bill.txt";
        return false;
    }

    if (!billDetailFileHandler_.updateBillDetails(
            rebuilt->getBillId(),
            newDetails)) {

        lastPersistenceErrorPath_ = "BillDetail.txt";

        if (oldBill) {
            billFileHandler_.updateBill(*oldBill);
        }

        return false;
    }

    return true;
}

const char* describe(BillingResult result)
{
    switch (result.value) {
    case BillingResult::Success:
        return "Operation completed successfully.";

    case BillingResult::NoActiveOrder:
        return "There is no active order.";

    case BillingResult::OrderNotPlaced:
        return "Place the order before payment.";

    case BillingResult::EmptyOrder:
        return "Cannot process an empty order.";

    case BillingResult::ProductNotFound:
        return "One or more products in the order were not found.";

    case BillingResult::InsufficientStock:
        return "Insufficient stock for one or more items.";

    case BillingResult::InvalidPayment:
        return "Invalid payment details or insufficient amount.";

    case BillingResult::OrderNotEditable:
        return "Order cannot be modified in its current state.";

    case BillingResult::PersistenceFailed:
        return "Failed to save order or billing records.";

    case BillingResult::InventoryUpdateFailed:
        return "Failed to update product inventory.";

    default:
        return "Billing operation failed.";
    }
}
