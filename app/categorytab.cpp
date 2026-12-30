#include "categorytab.h"
#include "uihelpers.h"
#include "CategoryManager.h"

#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

CategoryTab::CategoryTab(CategoryManager &categories, QWidget *parent)
    : QWidget(parent), categories_(categories)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(16);

    auto *title = new QLabel("Category management", this);
    title->setObjectName("pageTitle");
    root->addWidget(title);

    auto *card = new QWidget(this);
    card->setObjectName("card");
    auto *form = new QFormLayout(card);
    form->setContentsMargins(18, 16, 18, 16);
    form->setSpacing(10);

    nameInput_ = new QLineEdit(card);
    nameInput_->setPlaceholderText("e.g. Beverages");
    acronymInput_ = new QLineEdit(card);
    acronymInput_->setPlaceholderText("e.g. BEV (no spaces)");
    idLabel_ = new QLabel(card);
    idLabel_->setObjectName("productInfo");
    auto *addButton = new QPushButton("Add Category", card);
    addButton->setObjectName("primaryButton");
    messageLabel_ = new QLabel(card);
    messageLabel_->setWordWrap(true);

    form->addRow("Category name", nameInput_);
    form->addRow("Category acronym", acronymInput_);
    form->addRow("Category ID (next)", idLabel_);
    form->addRow(addButton);
    form->addRow(messageLabel_);
    root->addWidget(card);

    auto *listTitle = new QLabel("Existing categories", this);
    listTitle->setObjectName("sectionTitle");
    root->addWidget(listTitle);

    table_ = new QTableWidget(0, 3, this);
    table_->setHorizontalHeaderLabels({"ID", "Name", "Acronym"});
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->verticalHeader()->hide();
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setAlternatingRowColors(true);
    root->addWidget(table_, 1);

    connect(addButton, &QPushButton::clicked, this, &CategoryTab::addCategory);
    connect(acronymInput_, &QLineEdit::returnPressed, this, &CategoryTab::addCategory);

    refresh();
}

void CategoryTab::refresh()
{
    const auto all = categories_.getAllCategories();
    table_->setRowCount(static_cast<int>(all.size()));
    for (int row = 0; row < static_cast<int>(all.size()); ++row) {
        const auto &c = all[row];
        table_->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(c.getId())));
        table_->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(c.getName())));
        table_->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(c.getAcronym())));
    }
    const std::string nextId = categories_.generateCategoryId();
    idLabel_->setText(nextId.empty() ? "Limit reached (90 categories)" : QString::fromStdString(nextId));
}

void CategoryTab::addCategory()
{
    std::string error;
    const std::string name = nameInput_->text().trimmed().toStdString();
    const std::string acronym = acronymInput_->text().trimmed().toStdString();

    if (!categories_.addCategory(name, acronym, error)) {
        setMessage(messageLabel_, QString::fromStdString(error), true);
        return;
    }
    setMessage(messageLabel_, "Category \"" + QString::fromStdString(name) + "\" added.");
    nameInput_->clear();
    acronymInput_->clear();
    nameInput_->setFocus();
    refresh();
}
