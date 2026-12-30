#include "inventorytab.h"
#include "uihelpers.h"
#include "ProductManager.h"
#include "CategoryManager.h"

#include <QBrush>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

InventoryTab::InventoryTab(ProductManager &products, CategoryManager &categories, QWidget *parent)
    : QWidget(parent), products_(products), categories_(categories)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(14);

    auto *title = new QLabel("Inventory management", this);
    title->setObjectName("pageTitle");
    root->addWidget(title);

    // Search + low stock filter
    auto *filterRow = new QHBoxLayout;
    searchInput_ = new QLineEdit(this);
    searchInput_->setPlaceholderText("Search by name, acronym or barcode");
    searchInput_->setClearButtonEnabled(true);
    lowOnly_ = new QCheckBox("Low stock only (at or below", this);
    thresholdInput_ = new QDoubleSpinBox(this);
    thresholdInput_->setRange(0, 1000000);
    thresholdInput_->setDecimals(0);
    thresholdInput_->setValue(10);
    auto *closeParen = new QLabel(")", this);
    filterRow->addWidget(searchInput_, 1);
    filterRow->addWidget(lowOnly_);
    filterRow->addWidget(thresholdInput_);
    filterRow->addWidget(closeParen);
    root->addLayout(filterRow);

    table_ = new QTableWidget(0, 5, this);
    table_->setHorizontalHeaderLabels({"Barcode", "Product", "Category", "Unit", "Available"});
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->verticalHeader()->hide();
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setAlternatingRowColors(true);
    root->addWidget(table_, 1);

    // Stock actions for the selected product
    auto *card = new QWidget(this);
    card->setObjectName("card");
    auto *actions = new QHBoxLayout(card);
    actions->setContentsMargins(16, 12, 16, 12);
    amountInput_ = new QDoubleSpinBox(card);
    amountInput_->setRange(0, 1000000000);
    amountInput_->setDecimals(3);
    amountInput_->setValue(1);
    auto *increase = new QPushButton("Increase stock", card);
    auto *decrease = new QPushButton("Decrease stock", card);
    auto *set = new QPushButton("Set quantity", card);
    set->setObjectName("primaryButton");
    actions->addWidget(new QLabel("Amount / quantity", card));
    actions->addWidget(amountInput_);
    actions->addWidget(increase);
    actions->addWidget(decrease);
    actions->addWidget(set);
    actions->addStretch();
    root->addWidget(card);

    messageLabel_ = new QLabel("Select a product, enter an amount and choose an action.", this);
    messageLabel_->setWordWrap(true);
    root->addWidget(messageLabel_);

    connect(searchInput_, &QLineEdit::textChanged, this, &InventoryTab::refresh);
    connect(lowOnly_, &QCheckBox::toggled, this, &InventoryTab::refresh);
    connect(thresholdInput_, &QDoubleSpinBox::valueChanged, this, &InventoryTab::refresh);
    connect(increase, &QPushButton::clicked, this, [this] { applyStock(Action::Increase); });
    connect(decrease, &QPushButton::clicked, this, [this] { applyStock(Action::Decrease); });
    connect(set, &QPushButton::clicked, this, [this] { applyStock(Action::Set); });

    refresh();
}

QString InventoryTab::selectedBarcode() const
{
    const int row = table_->currentRow();
    if (row < 0 || !table_->item(row, 0))
        return {};
    return table_->item(row, 0)->text();
}

void InventoryTab::refresh()
{
    const QString keepSelected = selectedBarcode();
    const double threshold = thresholdInput_->value();
    const std::vector<Product> list = lowOnly_->isChecked() ? products_.getLowStockProducts(threshold)
                                                            : products_.getInventory();
    const QString needle = searchInput_->text().trimmed();

    table_->setRowCount(0);
    for (const Product &p : list) {
        const QString barcode = QString::fromStdString(p.getBarcode());
        const QString name = QString::fromStdString(p.getName());
        const QString acronym = QString::fromStdString(p.getAcronym());
        if (!needle.isEmpty()
            && !barcode.contains(needle, Qt::CaseInsensitive)
            && !name.contains(needle, Qt::CaseInsensitive)
            && !acronym.contains(needle, Qt::CaseInsensitive))
            continue;

        const auto category = categories_.findCategoryById(p.getCategoryId());
        const QString categoryText = category ? QString::fromStdString(category->getAcronym())
                                              : QString::fromStdString(p.getCategoryId());

        const int row = table_->rowCount();
        table_->insertRow(row);
        table_->setItem(row, 0, new QTableWidgetItem(barcode));
        table_->setItem(row, 1, new QTableWidgetItem(name + " (" + acronym + ")"));
        table_->setItem(row, 2, new QTableWidgetItem(categoryText));
        table_->setItem(row, 3, new QTableWidgetItem(QString::fromStdString(p.getUnit())));
        auto *qty = new QTableWidgetItem(QString::number(p.getQuantity(), 'g', 10));
        qty->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        if (p.getQuantity() <= threshold)
            qty->setForeground(QBrush(QColor("#b33d45")));
        table_->setItem(row, 4, qty);

        if (barcode == keepSelected)
            table_->selectRow(row);
    }
}

void InventoryTab::applyStock(Action action)
{
    const QString barcode = selectedBarcode();
    if (barcode.isEmpty()) {
        setMessage(messageLabel_, "Select a product first.", true);
        return;
    }
    const double amount = amountInput_->value();
    const std::string code = barcode.toStdString();
    std::string error;
    bool ok = false;
    QString done;

    switch (action) {
    case Action::Increase:
        ok = products_.increaseStock(code, amount, error);
        done = "Increased stock by " + QString::number(amount, 'g', 10) + ".";
        break;
    case Action::Decrease:
        ok = products_.decreaseStock(code, amount, error);
        done = "Decreased stock by " + QString::number(amount, 'g', 10) + ".";
        break;
    case Action::Set:
        ok = products_.setStock(code, amount, error);
        done = "Quantity set to " + QString::number(amount, 'g', 10) + ".";
        break;
    }

    if (!ok) {
        setMessage(messageLabel_, QString::fromStdString(error), true);
        return;
    }
    setMessage(messageLabel_, done);
    refresh();
}
