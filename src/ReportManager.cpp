#include "ReportManager.h"
#include <algorithm>
#include <map>
#include <unordered_map>
#include <utility>
#include "DateUtil.h"
#include "OrderTypes.h"

using namespace std;

ReportManager::ReportManager(const ProductManager& products,
                             OrderFileHandler orderFiles,
                             BillFileHandler billFiles,
                             BillDetailFileHandler billDetailFiles,
                             Clock clock)
    : products_(products),
      orderFiles_(move(orderFiles)),
      billFiles_(move(billFiles)),
      billDetailFiles_(move(billDetailFiles)),
      clock_(move(clock)) {
}

bool ReportManager::isSaleStatus(const string& billStatus) const {
    return billStatus == toString(OrderStatus::Paid) || billStatus == toString(OrderStatus::Archived);
}

// subtotal + tax - item discount, from the current product prices
double ReportManager::orderTotalFromProducts(const Order& order) const {
    double total = 0.0;
    for (const auto& item : order.getItems()) {
        auto product = products_.findByBarcode(item.getBarcode());
        if (!product) {
            continue;
        }
        total += (product->getPrice() + product->getTax() - product->getDiscount()) * item.getQuantity();
    }
    return max(0.0, total);
}

// ---------------------------------------------------------------------------
// Incomplete / completed orders
// ---------------------------------------------------------------------------
OrderReport ReportManager::getIncompleteOrdersReport() const {
    OrderReport report;
    for (const Order& order : orderFiles_.loadOrders()) {
        const OrderStatus status = order.getOrderStatus();
        if (status == OrderStatus::Paid || status == OrderStatus::Archived) {
            continue;   // unpaid and non-archived only
        }
        OrderReportRow row;
        row.orderId = order.getOrderId();
        row.orderDate = order.getOrderDate();
        row.orderTime = order.getOrderTime();
        row.customerName = order.getCustomerName();
        row.status = toString(status);
        row.totalAmount = orderTotalFromProducts(order);
        report.grandTotal += row.totalAmount;
        report.rows.push_back(row);
    }
    return report;
}

OrderReport ReportManager::getCompletedOrdersReport() const {
    OrderReport report;
    for (const Order& order : orderFiles_.loadOrders()) {
        const OrderStatus status = order.getOrderStatus();
        if (status != OrderStatus::Paid && status != OrderStatus::Archived) {
            continue;
        }
        OrderReportRow row;
        row.orderId = order.getOrderId();
        row.orderDate = order.getOrderDate();
        row.orderTime = order.getOrderTime();
        row.customerName = order.getCustomerName();
        row.status = toString(status);
        // The bill holds the real payable amount; Order.txt keeps the same figure as a fallback.
        auto bill = billFiles_.findBillByOrderId(order.getOrderId());
        row.totalAmount = bill ? bill->getTotalPayableBill() : order.getPaymentAmount();
        report.grandTotal += row.totalAmount;
        report.rows.push_back(row);
    }
    return report;
}

// ---------------------------------------------------------------------------
// Sales by period
// ---------------------------------------------------------------------------
bool ReportManager::resolvePeriod(SalesPeriod period, const string& referenceDate,
                                  string& fromDate, string& toDate) const {
    const string reference = referenceDate.empty() ? dateutil::todayIso(clock_())
                                                   : dateutil::normalize(referenceDate);
    int y = 0, m = 0, d = 0;
    if (reference.empty() || !dateutil::parseDate(reference, y, m, d)) {
        return false;
    }

    switch (period) {
    case SalesPeriod::Daily:
        fromDate = toDate = reference;
        return true;
    case SalesPeriod::Weekly: {
        const long day = dateutil::toDayNumber(y, m, d);
        const long monday = day - dateutil::weekdayMonday0(day);
        fromDate = dateutil::isoFromDayNumber(monday);
        toDate = dateutil::isoFromDayNumber(monday + 6);
        return true;
    }
    case SalesPeriod::Monthly:
        fromDate = dateutil::toIso(y, m, 1);
        toDate = dateutil::toIso(y, m, dateutil::daysInMonth(y, m));
        return true;
    case SalesPeriod::Yearly:
        fromDate = dateutil::toIso(y, 1, 1);
        toDate = dateutil::toIso(y, 12, 31);
        return true;
    case SalesPeriod::Custom:
        break;   // needs two dates: use getCashSalesReport(from, to)
    }
    return false;
}

CashSalesReport ReportManager::getCashSalesReport(SalesPeriod period, const string& referenceDate) const {
    CashSalesReport report;
    string from, to;
    if (!resolvePeriod(period, referenceDate, from, to)) {
        report.error = "Invalid date or period.";
        return report;
    }
    return getCashSalesReport(from, to);
}

CashSalesReport ReportManager::getCashSalesReport(const string& fromDate, const string& toDate) const {
    CashSalesReport report;
    report.fromDate = dateutil::normalize(fromDate);
    report.toDate = dateutil::normalize(toDate);
    if (report.fromDate.empty() || report.toDate.empty()) {
        report.error = "Invalid date. Use YYYY-MM-DD.";
        return report;
    }
    const long from = dateutil::dayNumberOf(report.fromDate);
    const long to = dateutil::dayNumberOf(report.toDate);
    if (from > to) {
        report.error = "The start date is after the end date.";
        return report;
    }

    // The payment mode lives in Order.txt, the date and amount in Bill.txt.
    unordered_map<string, PaymentMode> modeByOrder;
    for (const Order& order : orderFiles_.loadOrders()) {
        modeByOrder[order.getOrderId()] = order.getPaymentMode();
    }

    for (const Bill& bill : billFiles_.loadBills()) {
        if (!isSaleStatus(bill.getBillPaymentStatus())) {
            continue;
        }
        auto mode = modeByOrder.find(bill.getOrderId());
        if (mode == modeByOrder.end() || mode->second != PaymentMode::Cash) {
            continue;
        }
        if (!dateutil::isValidDate(bill.getBillDate())) {
            continue;
        }
        const long day = dateutil::dayNumberOf(bill.getBillDate());
        if (day < from || day > to) {
            continue;
        }
        CashSaleRow row;
        row.billId = bill.getBillId();
        row.orderId = bill.getOrderId();
        row.billDate = bill.getBillDate();
        row.billTime = bill.getBillTime();
        row.customerName = bill.getCustomerName();
        row.amount = bill.getTotalPayableBill();
        report.totalCashSales += row.amount;
        report.rows.push_back(row);
    }
    // oldest first
    stable_sort(report.rows.begin(), report.rows.end(), [](const CashSaleRow& a, const CashSaleRow& b) {
        if (a.billDate != b.billDate) return a.billDate < b.billDate;
        return a.billTime < b.billTime;
    });
    return report;
}

AllSalesReport ReportManager::getAllSalesReport() const {
    AllSalesReport report;
    for (const Bill& bill : billFiles_.loadBills()) {
        if (!isSaleStatus(bill.getBillPaymentStatus())) {
            continue;
        }
        ++report.billCount;
        report.totalWithoutTax += bill.getTotalBillWithoutTax();
        report.totalTax += bill.getTotalTax();
        report.totalDiscount += bill.getTotalApplicableDiscount();
        report.totalSeasonalDiscount += bill.getSeasonalDiscount();
        report.totalSpecialDiscount += bill.getSpecialDiscount();
        report.totalSales += bill.getTotalPayableBill();
    }
    return report;
}

AllSalesReport ReportManager::getAllSalesReport(const string& fromDate, const string& toDate) const {
    AllSalesReport report;
    report.fromDate = dateutil::normalize(fromDate);
    report.toDate = dateutil::normalize(toDate);
    if (report.fromDate.empty() || report.toDate.empty()) {
        report.error = "Invalid date. Use YYYY-MM-DD.";
        return report;
    }
    const long from = dateutil::dayNumberOf(report.fromDate);
    const long to = dateutil::dayNumberOf(report.toDate);
    if (from > to) {
        report.error = "The start date is after the end date.";
        return report;
    }
    for (const Bill& bill : billFiles_.loadBills()) {
        if (!isSaleStatus(bill.getBillPaymentStatus()) || !dateutil::isValidDate(bill.getBillDate())) {
            continue;
        }
        const long day = dateutil::dayNumberOf(bill.getBillDate());
        if (day < from || day > to) {
            continue;
        }
        ++report.billCount;
        report.totalWithoutTax += bill.getTotalBillWithoutTax();
        report.totalTax += bill.getTotalTax();
        report.totalDiscount += bill.getTotalApplicableDiscount();
        report.totalSeasonalDiscount += bill.getSeasonalDiscount();
        report.totalSpecialDiscount += bill.getSpecialDiscount();
        report.totalSales += bill.getTotalPayableBill();
    }
    return report;
}

// ---------------------------------------------------------------------------
// Top ten products
// ---------------------------------------------------------------------------
vector<ProductSalesRow> ReportManager::getTopTenSoldProducts() const {
    // Only lines of bills that still exist and were paid count as sold.
    unordered_map<string, bool> paidBills;
    for (const Bill& bill : billFiles_.loadBills()) {
        paidBills[bill.getBillId()] = isSaleStatus(bill.getBillPaymentStatus());
    }

    map<string, double> sold;
    for (const BillDetail& detail : billDetailFiles_.loadBillDetails()) {
        auto bill = paidBills.find(detail.getBillId());
        if (bill == paidBills.end() || !bill->second) {
            continue;
        }
        sold[detail.getProductAcronym()] += detail.getProductQuantity();
    }

    vector<ProductSalesRow> rows;
    rows.reserve(sold.size());
    for (const auto& entry : sold) {
        ProductSalesRow row;
        row.acronym = entry.first;
        row.quantitySold = entry.second;
        for (const Product& product : products_.getAllProducts()) {
            if (product.getAcronym() == entry.first) {
                row.productName = product.getName();
                row.remainingStock = product.getQuantity();
                break;
            }
        }
        rows.push_back(row);
    }

    stable_sort(rows.begin(), rows.end(), [](const ProductSalesRow& a, const ProductSalesRow& b) {
        if (a.quantitySold != b.quantitySold) return a.quantitySold > b.quantitySold;
        return a.acronym < b.acronym;
    });
    if (rows.size() > 10) {
        rows.resize(10);
    }
    for (size_t i = 0; i < rows.size(); ++i) {
        rows[i].rank = static_cast<int>(i) + 1;
    }
    return rows;
}

vector<ProductStockRow> ReportManager::getTopTenRemainingProducts() const {
    vector<ProductStockRow> rows;
    for (const Product& product : products_.getAllProducts()) {
        ProductStockRow row;
        row.acronym = product.getAcronym();
        row.productName = product.getName();
        row.remainingStock = product.getQuantity();
        rows.push_back(row);
    }
    stable_sort(rows.begin(), rows.end(), [](const ProductStockRow& a, const ProductStockRow& b) {
        if (a.remainingStock != b.remainingStock) return a.remainingStock > b.remainingStock;
        return a.acronym < b.acronym;
    });
    if (rows.size() > 10) {
        rows.resize(10);
    }
    for (size_t i = 0; i < rows.size(); ++i) {
        rows[i].rank = static_cast<int>(i) + 1;
    }
    return rows;
}
