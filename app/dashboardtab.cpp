#include "dashboardtab.h"
#include "ProductManager.h"
#include "CategoryManager.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

namespace { constexpr double kLowStockThreshold = 10; }

DashboardTab::DashboardTab(ProductManager &products, CategoryManager &categories, QWidget *parent)
    : QWidget(parent), products_(products), categories_(categories)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(16);

    auto *title = new QLabel("Manager dashboard", this);
    title->setObjectName("pageTitle");
    root->addWidget(title);

    auto *cards = new QHBoxLayout;
    cards->setSpacing(14);
    cards->addWidget(makeStatCard("Products", productCount_));
    cards->addWidget(makeStatCard("Categories", categoryCount_));
    cards->addWidget(makeStatCard("Low stock (10 or fewer)", lowCount_));
    cards->addWidget(makeStatCard("Out of stock", outCount_));
    root->addLayout(cards);

    auto *listTitle = new QLabel("Products running low", this);
    listTitle->setObjectName("sectionTitle");
    root->addWidget(listTitle);

    lowTable_ = new QTableWidget(0, 3, this);
    lowTable_->setHorizontalHeaderLabels({"Barcode", "Product", "Available"});
    lowTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    lowTable_->verticalHeader()->hide();
    lowTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    lowTable_->setAlternatingRowColors(true);
    root->addWidget(lowTable_, 1);

    refresh();
}

QWidget *DashboardTab::makeStatCard(const QString &caption, QLabel *&valueLabel)
{
    auto *card = new QWidget(this);
    card->setObjectName("card");
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(18, 14, 18, 14);
    valueLabel = new QLabel("0", card);
    valueLabel->setObjectName("pageTitle");
    auto *cap = new QLabel(caption, card);
    cap->setObjectName("mutedText");
    layout->addWidget(valueLabel);
    layout->addWidget(cap);
    return card;
}

void DashboardTab::refresh()
{
    const auto &all = products_.getInventory();
    const auto low = products_.getLowStockProducts(kLowStockThreshold);
    int out = 0;
    for (const auto &p : all)
        if (p.getQuantity() <= 0) ++out;

    productCount_->setText(QString::number(all.size()));
    categoryCount_->setText(QString::number(categories_.getAllCategories().size()));
    lowCount_->setText(QString::number(low.size()));
    outCount_->setText(QString::number(out));

    lowTable_->setRowCount(static_cast<int>(low.size()));
    for (int row = 0; row < static_cast<int>(low.size()); ++row) {
        const auto &p = low[row];
        lowTable_->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(p.getBarcode())));
        lowTable_->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(p.getName())));
        lowTable_->setItem(row, 2, new QTableWidgetItem(QString::number(p.getQuantity(), 'g', 10)));
    }
}
