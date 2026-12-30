
#include "orderstab.h"

#include <optional>
#include <vector>

#include "ProductManager.h"
#include "OrderManager.h"
#include "OrderFileHandler.h"
#include "OrderEditService.h"
#include "EditApproval.h"
#include "Order.h"
#include "OrderItem.h"
#include "OrderResult.h"
#include "BillingManager.h"
#include "billdialog.h"
#include "Bill.h"

#include <QLineEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QDoubleSpinBox>
#include <QMessageBox>
#include <QAbstractItemView>
#include <QGroupBox>
#include <QStyle>
#include <QInputDialog>

// ------------------------------------------------------------
// Constructor
// ------------------------------------------------------------

OrdersTab::OrdersTab(ProductManager& products,
                     OrderManager& orders,
                     OrderFileHandler& orderFiles,
                     OrderEditService& editService,
                     EditApprovalRegistry& approvals,
                     BillingManager& billing,
                     UserRole role,
                     QWidget* parent)
    : QWidget(parent),
    products_(products),
    orders_(orders),
    orderFiles_(orderFiles),
    editService_(editService),
    billing_(billing),
    role_(role)
{
    (void)approvals;

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 20, 20, 20);
    root->setSpacing(12);

    auto* heading = new QLabel("Order Management", this);
    heading->setObjectName("pageTitle");

    auto* description = new QLabel(
        "Select an order to view and edit its products.", this);
    description->setObjectName("mutedText");

    statusLabel_ = new QLabel("Select an order to get started.", this);
    statusLabel_->setWordWrap(true);
    statusLabel_->setMinimumHeight(30);

    root->addWidget(heading);
    root->addWidget(description);
    root->addWidget(statusLabel_);

    // --------------------------------------------------------
    // Orders table
    // --------------------------------------------------------

    auto* ordersGroup = new QGroupBox("Paid Order History", this);
    auto* ordersLayout = new QVBoxLayout(ordersGroup);

    searchInput_ = new QLineEdit(ordersGroup);
    searchInput_->setPlaceholderText(
        "Search by Order ID or customer name...");

    ordersLayout->addWidget(searchInput_);

    ordersTable_ = new QTableWidget(0, 5, ordersGroup);

    ordersTable_->setHorizontalHeaderLabels({
        "Order ID",
        "Customer",
        "Date",
        "Status",
        "Payment"
    });

    ordersTable_->horizontalHeader()->setSectionResizeMode(
        QHeaderView::Stretch);

    ordersTable_->setSelectionBehavior(
        QAbstractItemView::SelectRows);

    ordersTable_->setSelectionMode(
        QAbstractItemView::SingleSelection);

    ordersTable_->setEditTriggers(
        QAbstractItemView::NoEditTriggers);

    ordersTable_->setAlternatingRowColors(true);

    ordersLayout->addWidget(ordersTable_);

    // --------------------------------------------------------
    // Order action buttons
    // --------------------------------------------------------

    auto* orderButtons = new QHBoxLayout;

    receiptButton_ = new QPushButton("Reprint Receipt", this);
    auto* refreshButton = new QPushButton("Refresh", this);

    orderButtons->addWidget(receiptButton_);
    orderButtons->addStretch();
    orderButtons->addWidget(refreshButton);

    ordersLayout->addLayout(orderButtons);

    root->addWidget(ordersGroup, 2);

    // --------------------------------------------------------
    // Order items
    // --------------------------------------------------------

    auto* editGroup = new QGroupBox("Order Items", this);
    auto* editLayout = new QVBoxLayout(editGroup);

    itemsTable_ = new QTableWidget(0, 3, editGroup);

    itemsTable_->setHorizontalHeaderLabels({
        "Product ID",
        "Barcode",
        "Quantity"
    });

    itemsTable_->horizontalHeader()->setSectionResizeMode(
        QHeaderView::Stretch);

    itemsTable_->setSelectionBehavior(
        QAbstractItemView::SelectRows);

    itemsTable_->setSelectionMode(
        QAbstractItemView::SingleSelection);

    itemsTable_->setEditTriggers(
        QAbstractItemView::NoEditTriggers);

    editLayout->addWidget(itemsTable_);

    // --------------------------------------------------------
    // Product editing controls
    // --------------------------------------------------------

    auto* productRow = new QHBoxLayout;

    barcodeInput_ = new QLineEdit(this);
    barcodeInput_->setPlaceholderText("Enter product barcode");
    barcodeInput_->setMaxLength(6);

    quantityInput_ = new QDoubleSpinBox(this);
    quantityInput_->setRange(0.001, 1000000);
    quantityInput_->setDecimals(3);
    quantityInput_->setValue(1);

    addButton_ = new QPushButton("Add Product", this);
    removeButton_ = new QPushButton("Remove Selected", this);
    updateButton_ = new QPushButton("Update Quantity", this);

    productRow->addWidget(barcodeInput_, 2);
    productRow->addWidget(quantityInput_);
    productRow->addWidget(addButton_);
    productRow->addWidget(removeButton_);
    productRow->addWidget(updateButton_);

    editLayout->addLayout(productRow);

    // --------------------------------------------------------
    // Save and cancel
    // --------------------------------------------------------

    auto* editActions = new QHBoxLayout;

    saveButton_ = new QPushButton("Save Changes", this);
    cancelButton_ = new QPushButton("Cancel Editing", this);

    saveButton_->setObjectName("primaryButton");

    editActions->addStretch();
    editActions->addWidget(cancelButton_);
    editActions->addWidget(saveButton_);

    editLayout->addLayout(editActions);

    root->addWidget(editGroup, 2);

    // --------------------------------------------------------
    // Button connections
    // --------------------------------------------------------

    connect(refreshButton, &QPushButton::clicked,
            this, &OrdersTab::refreshOrders);

    connect(receiptButton_, &QPushButton::clicked,
            this, &OrdersTab::viewReceipt);

    connect(addButton_, &QPushButton::clicked,
            this, &OrdersTab::addProduct);

    connect(removeButton_, &QPushButton::clicked,
            this, &OrdersTab::removeProduct);

    connect(updateButton_, &QPushButton::clicked,
            this, &OrdersTab::updateQuantity);

    connect(saveButton_, &QPushButton::clicked,
            this, &OrdersTab::saveChanges);

    connect(cancelButton_, &QPushButton::clicked,
            this, &OrdersTab::cancelEditing);

    connect(searchInput_, &QLineEdit::textChanged,
            this, &OrdersTab::filterOrders);

    // --------------------------------------------------------
    // Initial states
    // --------------------------------------------------------

    receiptButton_->setEnabled(false);

    barcodeInput_->setEnabled(false);
    quantityInput_->setEnabled(false);

    addButton_->setEnabled(false);
    removeButton_->setEnabled(false);
    updateButton_->setEnabled(false);
    saveButton_->setEnabled(false);
    cancelButton_->setEnabled(false);

    // --------------------------------------------------------
    // Handle an actual row click.
    // --------------------------------------------------------

    connect(ordersTable_, &QTableWidget::cellClicked,
            this, [this](int row, int column) {

                Q_UNUSED(column);

                if (editing_ || refreshingOrders_)
                    return;

                if (row < 0 || row >= ordersTable_->rowCount())
                    return;

                QTableWidgetItem* idItem = ordersTable_->item(row, 0);

                if (!idItem) {
                    setStatus("Selected order has no ID.", true);
                    return;
                }

                const QString id = idItem->text().trimmed();

                if (id.isEmpty()) {
                    setStatus("Invalid order ID.", true);
                    return;
                }

                ordersTable_->selectRow(row);

                setStatus("Loading selected order...");

                auto order = editService_.findOrderById(id.toStdString());

                if (!order) {
                    itemsTable_->setRowCount(0);
                    receiptButton_->setEnabled(false);
                    setStatus("Order could not be found.", true);
                    return;
                }

                const bool paid =
                    order->getOrderStatus() == OrderStatus::Paid;

                receiptButton_->setEnabled(paid);

                // Display saved order items first.
                itemsTable_->setRowCount(0);

                for (const OrderItem& item : order->getItems()) {
                    const int itemRow = itemsTable_->rowCount();
                    itemsTable_->insertRow(itemRow);

                    itemsTable_->setItem(
                        itemRow, 0,
                        new QTableWidgetItem(
                            QString::number(item.getProductId())));

                    itemsTable_->setItem(
                        itemRow, 1,
                        new QTableWidgetItem(
                            QString::fromStdString(item.getBarcode())));

                    itemsTable_->setItem(
                        itemRow, 2,
                        new QTableWidgetItem(
                            QString::number(item.getQuantity())));
                }

                // Start editing automatically.
                const OrderResult result =
                    editService_.editOrder(id.toStdString(), role_);

                if (result != OrderResult::Success) {
                    setStatus(
                        QString::fromLocal8Bit(describe(result)),
                        true);
                    return;
                }

                editing_ = true;

                ordersTable_->setEnabled(false);
                searchInput_->setEnabled(false);
                receiptButton_->setEnabled(false);

                barcodeInput_->setEnabled(true);
                quantityInput_->setEnabled(true);

                addButton_->setEnabled(true);
                removeButton_->setEnabled(true);
                updateButton_->setEnabled(true);
                saveButton_->setEnabled(true);
                cancelButton_->setEnabled(true);

                refreshItems();

                setStatus(
                    "Editing started. Add, remove or update products, "
                    "then click Save Changes.");
            });

    refreshOrders();
}

// ------------------------------------------------------------
// Get selected order ID
// ------------------------------------------------------------

QString OrdersTab::selectedOrderId() const
{
    if (!ordersTable_)
        return {};

    const int row = ordersTable_->currentRow();

    if (row < 0 || !ordersTable_->item(row, 0))
        return {};

    return ordersTable_->item(row, 0)->text();
}

// ------------------------------------------------------------
// Refresh paid order history
// ------------------------------------------------------------

void OrdersTab::refreshOrders()
{
    if (editing_)
        return;

    refreshingOrders_ = true;

    ordersTable_->clearSelection();
    ordersTable_->setCurrentCell(-1, -1);
    ordersTable_->setRowCount(0);

    itemsTable_->setRowCount(0);

    receiptButton_->setEnabled(false);

    barcodeInput_->clear();
    barcodeInput_->setEnabled(false);

    quantityInput_->setValue(1);
    quantityInput_->setEnabled(false);

    addButton_->setEnabled(false);
    removeButton_->setEnabled(false);
    updateButton_->setEnabled(false);
    saveButton_->setEnabled(false);
    cancelButton_->setEnabled(false);

    const std::vector<Order> allOrders =
        orderFiles_.loadOrders();

    int paidOrderCount = 0;

    for (const Order& order : allOrders) {

        if (order.getOrderStatus() != OrderStatus::Paid)
            continue;

        ++paidOrderCount;

        const int row = ordersTable_->rowCount();
        ordersTable_->insertRow(row);

        const QString id =
            QString::fromStdString(order.getOrderId());

        const QString values[] = {
            id,
            QString::fromStdString(order.getCustomerName()),
            QString::fromStdString(order.getOrderDate()),
            QString::fromStdString(toString(order.getOrderStatus())),
            QString("PKR %1").arg(
                order.getPaymentAmount(), 0, 'f', 2)
        };

        for (int column = 0; column < 5; ++column) {
            ordersTable_->setItem(
                row,
                column,
                new QTableWidgetItem(values[column]));
        }
    }

    filterOrders();

    refreshingOrders_ = false;

    searchInput_->setEnabled(true);
    ordersTable_->setEnabled(true);

    setStatus(
        QString("Loaded %1 paid orders. Select an order to edit.")
            .arg(paidOrderCount));
}

// ------------------------------------------------------------
// Search by order ID or customer name
// ------------------------------------------------------------

void OrdersTab::filterOrders()
{
    if (!searchInput_ || !ordersTable_)
        return;

    const QString search =
        searchInput_->text().trimmed();

    for (int row = 0; row < ordersTable_->rowCount(); ++row) {

        if (!ordersTable_->item(row, 0) ||
            !ordersTable_->item(row, 1)) {

            ordersTable_->setRowHidden(row, true);
            continue;
        }

        const QString orderId =
            ordersTable_->item(row, 0)->text();

        const QString customer =
            ordersTable_->item(row, 1)->text();

        const bool matches =
            orderId.contains(search, Qt::CaseInsensitive) ||
            customer.contains(search, Qt::CaseInsensitive);

        ordersTable_->setRowHidden(row, !matches);
    }
}

// ------------------------------------------------------------
// Refresh selected order items
// ------------------------------------------------------------

void OrdersTab::refreshItems()
{
    itemsTable_->setRowCount(0);

    const Order* order = nullptr;
    std::optional<Order> savedOrder;

    if (editing_) {
        order = orders_.getCurrentOrder();
    }
    else {
        const QString id = selectedOrderId();

        if (id.isEmpty())
            return;

        savedOrder =
            editService_.findOrderById(id.toStdString());

        if (savedOrder)
            order = &(*savedOrder);
    }

    if (!order)
        return;

    for (const OrderItem& item : order->getItems()) {

        const int row = itemsTable_->rowCount();
        itemsTable_->insertRow(row);

        itemsTable_->setItem(
            row, 0,
            new QTableWidgetItem(
                QString::number(item.getProductId())));

        itemsTable_->setItem(
            row, 1,
            new QTableWidgetItem(
                QString::fromStdString(item.getBarcode())));

        itemsTable_->setItem(
            row, 2,
            new QTableWidgetItem(
                QString::number(item.getQuantity())));
    }
}

// ------------------------------------------------------------
// Add product
// ------------------------------------------------------------

void OrdersTab::addProduct()
{
    if (!editing_)
        return;

    const QString barcode =
        barcodeInput_->text().trimmed();

    if (barcode.isEmpty()) {
        setStatus("Enter a barcode first.", true);
        return;
    }

    const OrderResult result =
        orders_.addProductToOrder(
            barcode.toStdString(),
            quantityInput_->value());

    setStatus(
        QString::fromLocal8Bit(describe(result)),
        result != OrderResult::Success);

    if (result == OrderResult::Success) {
        barcodeInput_->clear();
        quantityInput_->setValue(1);
        refreshItems();
    }
}

// ------------------------------------------------------------
// Remove selected product
// ------------------------------------------------------------

void OrdersTab::removeProduct()
{
    if (!editing_)
        return;

    const int row = itemsTable_->currentRow();

    if (row < 0 || !itemsTable_->item(row, 1)) {
        setStatus("Select a product first.", true);
        return;
    }

    const QString barcode =
        itemsTable_->item(row, 1)->text();

    const OrderResult result =
        orders_.removeProductFromOrder(
            barcode.toStdString());

    setStatus(
        QString::fromLocal8Bit(describe(result)),
        result != OrderResult::Success);

    if (result == OrderResult::Success)
        refreshItems();
}

// ------------------------------------------------------------
// Update selected product quantity using popup
// ------------------------------------------------------------

void OrdersTab::updateQuantity()
{
    if (!editing_)
        return;

    const int row = itemsTable_->currentRow();

    if (row < 0 ||
        !itemsTable_->item(row, 1) ||
        !itemsTable_->item(row, 2)) {

        setStatus("Select a product first.", true);
        return;
    }

    const QString barcode =
        itemsTable_->item(row, 1)->text();

    bool currentQuantityValid = false;

    double currentQuantity =
        itemsTable_->item(row, 2)->text().toDouble(
            &currentQuantityValid);

    if (!currentQuantityValid || currentQuantity <= 0)
        currentQuantity = 1.0;

    bool accepted = false;

    const double newQuantity = QInputDialog::getDouble(
        this,
        "Update Product Quantity",
        "Enter the new quantity:",
        currentQuantity,
        0.001,
        1000000.0,
        3,
        &accepted
        );

    if (!accepted)
        return;

    const OrderResult result =
        orders_.updateProductQuantity(
            barcode.toStdString(),
            newQuantity);

    setStatus(
        QString::fromLocal8Bit(describe(result)),
        result != OrderResult::Success);

    if (result == OrderResult::Success) {
        refreshItems();
        setStatus(
            QString("Quantity updated to %1.")
                .arg(newQuantity, 0, 'f', 3));
    }
}

// ------------------------------------------------------------
// Reprint receipt
// ------------------------------------------------------------

void OrdersTab::viewReceipt()
{
    if (editing_)
        return;

    const QString id = selectedOrderId();

    if (id.isEmpty()) {
        setStatus("Select an order first.", true);
        return;
    }

    auto order =
        editService_.loadOrder(id.toStdString());

    if (!order) {
        setStatus("Order could not be found.", true);
        return;
    }

    auto bill =
        billing_.findBillByOrderId(id.toStdString());

    if (!bill) {
        setStatus("Saved bill could not be found.", true);
        return;
    }

    BillDialog dialog(*bill, *order, products_, this);
    dialog.exec();
}

// ------------------------------------------------------------
// Save changes and show customer refund
// ------------------------------------------------------------


void OrdersTab::saveChanges()
{
    if (!editing_)
        return;

    // Save the selected order ID before ending the editing session.
    const QString orderId = selectedOrderId();

    if (orderId.isEmpty()) {
        setStatus("Could not identify the order being edited.", true);
        return;
    }

    const OrderResult result = editService_.updateOrder();

    if (result != OrderResult::Success) {
        setStatus(
            QString::fromLocal8Bit(describe(result)),
            true);
        return;
    }

    // End editing mode.
    editing_ = false;

    ordersTable_->setEnabled(true);
    searchInput_->setEnabled(true);

    barcodeInput_->clear();
    barcodeInput_->setEnabled(false);

    quantityInput_->setValue(1);
    quantityInput_->setEnabled(false);

    addButton_->setEnabled(false);
    removeButton_->setEnabled(false);
    updateButton_->setEnabled(false);
    saveButton_->setEnabled(false);
    cancelButton_->setEnabled(false);

    products_.loadProducts();

    // Refresh the order history.
    refreshOrders();

    // Load the updated order from storage.
    auto updatedOrder =
        editService_.loadOrder(orderId.toStdString());

    if (!updatedOrder) {
        setStatus(
            "Order was saved, but the updated order could not be loaded.",
            true);
        return;
    }

    // Load the updated bill from storage.
    auto updatedBill =
        billing_.findBillByOrderId(orderId.toStdString());

    if (!updatedBill) {
        setStatus(
            "Order was saved, but the updated bill could not be found.",
            true);
        return;
    }

    const double refundDue =
        updatedBill->getBalanceReturned();

    // Set the status message.
    if (refundDue > 0.005) {
        setStatus(
            QString("Changes saved. Customer Refund Due: PKR %1")
                .arg(refundDue, 0, 'f', 2));
    }
    else {
        setStatus(
            "Changes saved successfully. No refund is due.");
    }

    // Automatically open the updated receipt.
    BillDialog dialog(
        *updatedBill,
        *updatedOrder,
        products_,
        this);

    dialog.setWindowTitle("Updated Order Receipt");
    dialog.exec();
}

// ------------------------------------------------------------
// Cancel editing
// ------------------------------------------------------------

void OrdersTab::cancelEditing()
{
    if (!editing_)
        return;

    const auto answer = QMessageBox::question(
        this,
        "Cancel Editing",
        "Discard all changes made to this order?",
        QMessageBox::Yes | QMessageBox::No);

    if (answer != QMessageBox::Yes)
        return;

    const OrderResult result =
        editService_.cancelEdit();

    if (result != OrderResult::Success) {
        setStatus(
            QString::fromLocal8Bit(describe(result)),
            true);
        return;
    }

    editing_ = false;

    ordersTable_->setEnabled(true);
    searchInput_->setEnabled(true);

    barcodeInput_->clear();
    barcodeInput_->setEnabled(false);

    quantityInput_->setValue(1);
    quantityInput_->setEnabled(false);

    addButton_->setEnabled(false);
    removeButton_->setEnabled(false);
    updateButton_->setEnabled(false);
    saveButton_->setEnabled(false);
    cancelButton_->setEnabled(false);

    refreshOrders();

    setStatus("Editing cancelled. Original POS order restored.");
}

// ------------------------------------------------------------
// Status message
// ------------------------------------------------------------

void OrdersTab::setStatus(const QString& message, bool error)
{
    statusLabel_->setText(message);
    statusLabel_->setProperty("error", error);

    statusLabel_->style()->unpolish(statusLabel_);
    statusLabel_->style()->polish(statusLabel_);
}



