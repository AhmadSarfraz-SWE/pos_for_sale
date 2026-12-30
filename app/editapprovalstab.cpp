
#include "editapprovalstab.h"

#include "OrderEditService.h"
#include "EditApproval.h"
#include "OrderFileHandler.h"
#include "Order.h"
#include "OrderResult.h"
#include "OrderTypes.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QAbstractItemView>

EditApprovalsTab::EditApprovalsTab(
    OrderEditService& editService,
    EditApprovalRegistry& approvals,
    OrderFileHandler& orderFiles,
    QWidget* parent)
    : QWidget(parent),
    editService_(editService),
    approvals_(approvals),
    orderFiles_(orderFiles)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 20, 20, 20);
    root->setSpacing(12);

    auto* heading = new QLabel("Edit Approval Requests", this);
    heading->setObjectName("pageTitle");

    auto* description = new QLabel(
        "Review Cashier requests to edit paid orders.",
        this);
    description->setObjectName("mutedText");

    root->addWidget(heading);
    root->addWidget(description);

    table_ = new QTableWidget(0, 4, this);

    table_->setHorizontalHeaderLabels({
        "Order ID", "Customer", "Payment Date", "Amount"
        });

    table_->horizontalHeader()->setSectionResizeMode(
        QHeaderView::Stretch);

    table_->setSelectionBehavior(
        QAbstractItemView::SelectRows);

    table_->setSelectionMode(
        QAbstractItemView::SingleSelection);

    table_->setEditTriggers(
        QAbstractItemView::NoEditTriggers);

    table_->setAlternatingRowColors(true);

    root->addWidget(table_);

    auto* buttons = new QHBoxLayout;

    auto* approveButton = new QPushButton("Approve Request", this);
    auto* rejectButton = new QPushButton("Reject Request", this);
    auto* refreshButton = new QPushButton("Refresh", this);

    approveButton->setObjectName("primaryButton");

    buttons->addWidget(approveButton);
    buttons->addWidget(rejectButton);
    buttons->addStretch();
    buttons->addWidget(refreshButton);

    root->addLayout(buttons);

    statusLabel_ = new QLabel("Ready.", this);
    statusLabel_->setObjectName("mutedText");

    root->addWidget(statusLabel_);

    connect(approveButton, &QPushButton::clicked,
        this, &EditApprovalsTab::approve);

    connect(rejectButton, &QPushButton::clicked,
        this, &EditApprovalsTab::reject);

    connect(refreshButton, &QPushButton::clicked,
        this, &EditApprovalsTab::refresh);

    refresh();
}

// ------------------------------------------------------------

QString EditApprovalsTab::selectedOrderId() const
{
    const int row = table_->currentRow();

    if (row < 0 || !table_->item(row, 0))
        return {};

    return table_->item(row, 0)->text();
}

// ------------------------------------------------------------

void EditApprovalsTab::refresh()
{
    table_->setRowCount(0);

    const std::vector<std::string> pending =
        approvals_.pendingOrderIds();

    for (const std::string& orderId : pending) {
        auto order = editService_.findOrderById(orderId);

        if (!order) continue;

        const int row = table_->rowCount();
        table_->insertRow(row);

        const QString values[] = {
            QString::fromStdString(orderId),
            QString::fromStdString(order->getCustomerName()),
            QString::fromStdString(order->getPaymentDate()),
            QString("PKR %1").arg(
                order->getPaymentAmount(), 0, 'f', 2)
        };

        for (int column = 0; column < 4; ++column) {
            table_->setItem(
                row, column,
                new QTableWidgetItem(values[column]));
        }
    }

    setStatus(QString("%1 pending approval request(s).")
        .arg(table_->rowCount()));
}

// ------------------------------------------------------------

void EditApprovalsTab::approve()
{
    const QString id = selectedOrderId();

    if (id.isEmpty()) {
        setStatus("Select a request first.", true);
        return;
    }

    const OrderResult result =
        editService_.approveOrderEdit(
            id.toStdString(), UserRole::Manager);

    setStatus(
        QString::fromLocal8Bit(describe(result)),
        result != OrderResult::Success);

    refresh();
}

// ------------------------------------------------------------

void EditApprovalsTab::reject()
{
    const QString id = selectedOrderId();

    if (id.isEmpty()) {
        setStatus("Select a request first.", true);
        return;
    }

    const OrderResult result =
        editService_.rejectOrderEdit(
            id.toStdString(), UserRole::Manager);

    setStatus(
        QString::fromLocal8Bit(describe(result)),
        result != OrderResult::Success);

    refresh();
}

// ------------------------------------------------------------

void EditApprovalsTab::setStatus(
    const QString& message, bool error)
{
    statusLabel_->setText(message);
    statusLabel_->setProperty("error", error);
    statusLabel_->style()->unpolish(statusLabel_);
    statusLabel_->style()->polish(statusLabel_);
}
