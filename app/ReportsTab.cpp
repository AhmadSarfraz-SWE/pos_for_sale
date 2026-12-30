#include "ReportsTab.h"

#include "ReportManager.h"

#include <QComboBox>
#include <QDateEdit>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QHeaderView>
#include <QGroupBox>
#include <QMessageBox>
#include <QAbstractItemView>
#include <QDate>

#include <QString>
#include <string>

namespace
{
    QString money(double amount)
    {
        return QString::number(amount, 'f', 2);
    }

    void prepareTable(QTableWidget* table,
        const QStringList& headers)
    {
        table->clear();
        table->setRowCount(0);
        table->setColumnCount(headers.size());
        table->setHorizontalHeaderLabels(headers);

        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->horizontalHeader()->setSectionResizeMode(
            QHeaderView::Stretch);
    }

    void addCell(QTableWidget* table,
        int row,
        int column,
        const QString& value)
    {
        table->setItem(row, column, new QTableWidgetItem(value));
    }
}

ReportsTab::ReportsTab(ReportManager& manager, QWidget* parent)
    : QWidget(parent),
    manager_(manager)
{
    auto* mainLayout = new QVBoxLayout(this);

    auto* filterGroup = new QGroupBox("Report Filters", this);
    auto* filterLayout = new QFormLayout(filterGroup);

    reportTypeCombo = new QComboBox(this);

    reportTypeCombo->addItems({
        "Incomplete Orders",
        "Completed Orders",
        "Cash Sales",
        "All Sales",
        "All Sales - Custom Date Range",
        "Top 10 Most Sold Products",
        "Top 10 Products by Remaining Stock"
        });

    periodCombo = new QComboBox(this);

    periodCombo->addItem("Daily");
    periodCombo->addItem("Weekly");
    periodCombo->addItem("Monthly");
    periodCombo->addItem("Yearly");

    referenceDateEdit = new QDateEdit(QDate::currentDate(), this);
    referenceDateEdit->setCalendarPopup(true);
    referenceDateEdit->setDisplayFormat("yyyy-MM-dd");

    fromDateEdit = new QDateEdit(
        QDate::currentDate().addDays(-30), this);
    fromDateEdit->setCalendarPopup(true);
    fromDateEdit->setDisplayFormat("yyyy-MM-dd");

    toDateEdit = new QDateEdit(QDate::currentDate(), this);
    toDateEdit->setCalendarPopup(true);
    toDateEdit->setDisplayFormat("yyyy-MM-dd");

    filterLayout->addRow("Report:", reportTypeCombo);
    filterLayout->addRow("Cash sales period:", periodCombo);
    filterLayout->addRow("Reference date:", referenceDateEdit);
    filterLayout->addRow("From date:", fromDateEdit);
    filterLayout->addRow("To date:", toDateEdit);

    mainLayout->addWidget(filterGroup);

    auto* actionLayout = new QHBoxLayout();

    generateButton = new QPushButton("Generate Report", this);
    actionLayout->addWidget(generateButton);
    actionLayout->addStretch();

    mainLayout->addLayout(actionLayout);

    summaryLabel = new QLabel("Select a report and click Generate Report.", this);
    summaryLabel->setWordWrap(true);
    mainLayout->addWidget(summaryLabel);

    dateRangeLabel = new QLabel(this);
    mainLayout->addWidget(dateRangeLabel);

    reportTable = new QTableWidget(this);
    reportTable->setAlternatingRowColors(true);
    reportTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    reportTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    reportTable->horizontalHeader()->setSectionResizeMode(
        QHeaderView::Stretch);

    mainLayout->addWidget(reportTable);

    connect(generateButton, &QPushButton::clicked,
        this, &ReportsTab::generateReport);

    connect(reportTypeCombo,
        &QComboBox::currentIndexChanged,
        this,
        [this](int) {
            updateControls();
        });

    updateControls();
    generateReport();
}

void ReportsTab::updateControls()
{
    int reportIndex = reportTypeCombo->currentIndex();

    bool isCashSales = (reportIndex == 2);
    bool isCustomAllSales = (reportIndex == 4);

    periodCombo->setVisible(isCashSales);
    referenceDateEdit->setVisible(isCashSales);

    fromDateEdit->setVisible(isCustomAllSales);
    toDateEdit->setVisible(isCustomAllSales);

    // The form labels are managed by QFormLayout, so hide their widgets.
    // The controls themselves remain available for the relevant report.
    generateButton->setEnabled(true);
}

void ReportsTab::refresh()
{
    generateReport();
}

void ReportsTab::generateReport()
{
    int reportIndex = reportTypeCombo->currentIndex();

    switch (reportIndex)
    {
    case 0:
        showOrderReport(true);
        break;

    case 1:
        showOrderReport(false);
        break;

    case 2:
        showCashSalesReport();
        break;

    case 3:
        showAllSalesReport(false);
        break;

    case 4:
        showAllSalesReport(true);
        break;

    case 5:
        showTopSoldProducts();
        break;

    case 6:
        showTopRemainingProducts();
        break;

    default:
        break;
    }
}

void ReportsTab::showOrderReport(bool incomplete)
{
    OrderReport report;

    if (incomplete)
        report = manager_.getIncompleteOrdersReport();
    else
        report = manager_.getCompletedOrdersReport();

    prepareTable(
        reportTable,
        {
            "Order ID",
            "Date",
            "Time",
            "Customer",
            "Status",
            "Amount"
        });

    for (const OrderReportRow& item : report.rows)
    {
        int row = reportTable->rowCount();
        reportTable->insertRow(row);

        addCell(reportTable, row, 0,
            QString::fromStdString(item.orderId));

        addCell(reportTable, row, 1,
            QString::fromStdString(item.orderDate));

        addCell(reportTable, row, 2,
            QString::fromStdString(item.orderTime));

        addCell(reportTable, row, 3,
            QString::fromStdString(item.customerName));

        addCell(reportTable, row, 4,
            QString::fromStdString(item.status));

        addCell(reportTable, row, 5,
            money(item.totalAmount));
    }

    summaryLabel->setText(
        QString("%1 orders: %2 | Total amount: %3")
        .arg(incomplete ? "Incomplete" : "Completed")
        .arg(report.rows.size())
        .arg(money(report.grandTotal)));

    dateRangeLabel->clear();
}

void ReportsTab::showCashSalesReport()
{
    SalesPeriod period;

    switch (periodCombo->currentIndex())
    {
    case 0:
        period = SalesPeriod::Daily;
        break;

    case 1:
        period = SalesPeriod::Weekly;
        break;

    case 2:
        period = SalesPeriod::Monthly;
        break;

    case 3:
        period = SalesPeriod::Yearly;
        break;

    default:
        period = SalesPeriod::Daily;
        break;
    }

    std::string referenceDate =
        referenceDateEdit->date().toString("yyyy-MM-dd").toStdString();

    CashSalesReport report =
        manager_.getCashSalesReport(period, referenceDate);

    if (!report.error.empty())
    {
        QMessageBox::warning(
            this,
            "Cash Sales Report",
            QString::fromStdString(report.error));
        return;
    }

    prepareTable(
        reportTable,
        {
            "Bill ID",
            "Order ID",
            "Date",
            "Time",
            "Customer",
            "Cash Amount"
        });

    for (const CashSaleRow& item : report.rows)
    {
        int row = reportTable->rowCount();
        reportTable->insertRow(row);

        addCell(reportTable, row, 0,
            QString::fromStdString(item.billId));

        addCell(reportTable, row, 1,
            QString::fromStdString(item.orderId));

        addCell(reportTable, row, 2,
            QString::fromStdString(item.billDate));

        addCell(reportTable, row, 3,
            QString::fromStdString(item.billTime));

        addCell(reportTable, row, 4,
            QString::fromStdString(item.customerName));

        addCell(reportTable, row, 5,
            money(item.amount));
    }

    summaryLabel->setText(
        QString("Cash transactions: %1 | Total cash sales: %2")
        .arg(report.rows.size())
        .arg(money(report.totalCashSales)));

    dateRangeLabel->setText(
        QString("Period: %1 to %2")
        .arg(QString::fromStdString(report.fromDate))
        .arg(QString::fromStdString(report.toDate)));
}

void ReportsTab::showAllSalesReport(bool customRange)
{
    AllSalesReport report;

    if (customRange)
    {
        std::string fromDate =
            fromDateEdit->date().toString("yyyy-MM-dd").toStdString();

        std::string toDate =
            toDateEdit->date().toString("yyyy-MM-dd").toStdString();

        report = manager_.getAllSalesReport(fromDate, toDate);
    }
    else
    {
        report = manager_.getAllSalesReport();
    }

    if (!report.error.empty())
    {
        QMessageBox::warning(
            this,
            "All Sales Report",
            QString::fromStdString(report.error));
        return;
    }

    prepareTable(
        reportTable,
        {
            "Metric",
            "Amount"
        });

    auto addMetric = [this](const QString& name, double value)
        {
            int row = reportTable->rowCount();
            reportTable->insertRow(row);

            addCell(reportTable, row, 0, name);
            addCell(reportTable, row, 1, money(value));
        };

    addMetric("Sales before tax", report.totalWithoutTax);
    addMetric("Total tax", report.totalTax);
    addMetric("Product discounts", report.totalDiscount);
    addMetric("Seasonal discounts", report.totalSeasonalDiscount);
    addMetric("Special discounts", report.totalSpecialDiscount);
    addMetric("Total sales / payable", report.totalSales);

    summaryLabel->setText(
        QString("Bills included: %1 | Total sales: %2")
        .arg(report.billCount)
        .arg(money(report.totalSales)));

    dateRangeLabel->setText(
        QString("Period: %1 to %2")
        .arg(QString::fromStdString(report.fromDate))
        .arg(QString::fromStdString(report.toDate)));
}

void ReportsTab::showTopSoldProducts()
{
    const auto products = manager_.getTopTenSoldProducts();

    prepareTable(
        reportTable,
        {
            "Rank",
            "Product",
            "Acronym",
            "Quantity Sold",
            "Remaining Stock"
        });

    for (const ProductSalesRow& item : products)
    {
        int row = reportTable->rowCount();
        reportTable->insertRow(row);

        addCell(reportTable, row, 0,
            QString::number(item.rank));

        addCell(reportTable, row, 1,
            QString::fromStdString(item.productName));

        addCell(reportTable, row, 2,
            QString::fromStdString(item.acronym));

        addCell(reportTable, row, 3,
            QString::number(item.quantitySold, 'f', 2));

        addCell(reportTable, row, 4,
            QString::number(item.remainingStock, 'f', 2));
    }

    summaryLabel->setText(
        QString("Showing %1 most sold products.")
        .arg(products.size()));

    dateRangeLabel->clear();
}

void ReportsTab::showTopRemainingProducts()
{
    const auto products = manager_.getTopTenRemainingProducts();

    prepareTable(
        reportTable,
        {
            "Rank",
            "Product",
            "Acronym",
            "Remaining Stock"
        });

    for (const ProductStockRow& item : products)
    {
        int row = reportTable->rowCount();
        reportTable->insertRow(row);

        addCell(reportTable, row, 0,
            QString::number(item.rank));

        addCell(reportTable, row, 1,
            QString::fromStdString(item.productName));

        addCell(reportTable, row, 2,
            QString::fromStdString(item.acronym));

        addCell(reportTable, row, 3,
            QString::number(item.remainingStock, 'f', 2));
    }

    summaryLabel->setText(
        QString("Showing %1 products with the highest remaining stock.")
        .arg(products.size()));

    dateRangeLabel->clear();
}