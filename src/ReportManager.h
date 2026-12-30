#pragma once
#include <ctime>
#include <functional>
#include <string>
#include <vector>
#include "BillDetailFileHandler.h"
#include "BillFileHandler.h"
#include "OrderFileHandler.h"
#include "ProductManager.h"

using namespace std;

// ---------------------------------------------------------------------------
// Report data. Plain structs so the GUI (Member 5) can put them straight into tables.
// Money is in PKR. Dates: orders use DD-MM-YYYY (as stored in Order.txt),
// bills use YYYY-MM-DD (as stored in Bill.txt).
// ---------------------------------------------------------------------------
struct OrderReportRow {
    string orderId;
    string orderDate;
    string orderTime;
    string customerName;
    string status;          // in-progress, on-hold, paid, archived
    double totalAmount = 0.0;
};

struct OrderReport {
    vector<OrderReportRow> rows;
    double grandTotal = 0.0;
};

enum class SalesPeriod { Daily, Weekly, Monthly, Yearly, Custom };

struct CashSaleRow {
    string billId;
    string orderId;
    string billDate;
    string billTime;
    string customerName;
    double amount = 0.0;    // total payable of the bill
};

struct CashSalesReport {
    string fromDate;        // YYYY-MM-DD, both ends included
    string toDate;
    vector<CashSaleRow> rows;
    double totalCashSales = 0.0;
    string error;           // empty when the report is valid (e.g. "Invalid date ...")
};

struct AllSalesReport {
    string fromDate;        // empty for "all time"
    string toDate;
    int billCount = 0;
    double totalWithoutTax = 0.0;
    double totalTax = 0.0;
    double totalDiscount = 0.0;     // item + seasonal + special
    double totalSeasonalDiscount = 0.0;
    double totalSpecialDiscount = 0.0;
    double totalSales = 0.0;        // sum of total payable
    string error;
};

struct ProductSalesRow {
    int rank = 0;
    string acronym;
    string productName;
    double quantitySold = 0.0;
    double remainingStock = 0.0;
};

struct ProductStockRow {
    int rank = 0;
    string acronym;
    string productName;
    double remainingStock = 0.0;
};

// Sales and order reports (Member 4, Increment 3). Read-only: it never changes any file.
class ReportManager {
public:
    using Clock = function<time_t()>;

    ReportManager(const ProductManager& products,
                  OrderFileHandler orderFiles,
                  BillFileHandler billFiles,
                  BillDetailFileHandler billDetailFiles,
                  Clock clock = [] { return time(nullptr); });

    // Orders that are neither paid nor archived (in-progress / on-hold), with their total amount.
    OrderReport getIncompleteOrdersReport() const;
    // Paid and archived orders with their total amount (taken from the bill).
    OrderReport getCompletedOrdersReport() const;

    // Cash sales (bills whose order was paid in cash).
    // Daily/Weekly(Monday-Sunday)/Monthly/Yearly cover the period that contains 'referenceDate'
    // (YYYY-MM-DD or DD-MM-YYYY); an empty referenceDate means today.
    CashSalesReport getCashSalesReport(SalesPeriod period, const string& referenceDate = "") const;
    // A specified period, both dates included.
    CashSalesReport getCashSalesReport(const string& fromDate, const string& toDate) const;

    // Total sales and total discounts of every paid bill (or of a date range).
    AllSalesReport getAllSalesReport() const;
    AllSalesReport getAllSalesReport(const string& fromDate, const string& toDate) const;

    // Best sellers by quantity (descending) with remaining stock, at most 10 rows.
    vector<ProductSalesRow> getTopTenSoldProducts() const;
    // Products with the most stock left (descending), at most 10 rows.
    vector<ProductStockRow> getTopTenRemainingProducts() const;

    // Resolves a period into [from, to] (YYYY-MM-DD). false if referenceDate is invalid.
    bool resolvePeriod(SalesPeriod period, const string& referenceDate,
                       string& fromDate, string& toDate) const;

private:
    double orderTotalFromProducts(const Order& order) const;
    bool isSaleStatus(const string& billStatus) const;

    const ProductManager& products_;
    OrderFileHandler orderFiles_;
    BillFileHandler billFiles_;
    BillDetailFileHandler billDetailFiles_;
    Clock clock_;
};
