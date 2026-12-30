#include "productmanagementtab.h"
#include "uihelpers.h"
#include "ProductManager.h"
#include "CategoryManager.h"
#include "Barcode_Encoder.h"

#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {
QDoubleSpinBox *makeMoneyBox(QWidget *parent, double max = 1000000000)
{
    auto *box = new QDoubleSpinBox(parent);
    box->setRange(0, max);
    box->setDecimals(2);
    return box;
}
}

ProductManagementTab::ProductManagementTab(ProductManager &products, CategoryManager &categories,
                                           const QString &dataDirectory, QWidget *parent)
    : QWidget(parent), products_(products), categories_(categories), dataDirectory_(dataDirectory)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(14);

    auto *title = new QLabel("Product management", this);
    title->setObjectName("pageTitle");
    root->addWidget(title);

    // ---- form card (fields on the left, barcode preview on the right) ----
    auto *card = new QWidget(this);
    card->setObjectName("card");
    auto *cardLayout = new QHBoxLayout(card);
    cardLayout->setContentsMargins(18, 16, 18, 16);
    cardLayout->setSpacing(24);

    auto *left = new QVBoxLayout;
    formTitle_ = new QLabel("Add a new product", card);
    formTitle_->setObjectName("sectionTitle");
    left->addWidget(formTitle_);

    auto *form = new QFormLayout;
    form->setSpacing(8);
    categoryBox_ = new QComboBox(card);
    acronymInput_ = new QLineEdit(card);
    acronymInput_->setPlaceholderText("1-8 characters, no spaces");
    acronymInput_->setMaxLength(8);
    nameInput_ = new QLineEdit(card);
    unitBox_ = new QComboBox(card);
    unitBox_->addItems({"count", "weight"});
    priceInput_ = makeMoneyBox(card);
    taxInput_ = makeMoneyBox(card);
    discountInput_ = makeMoneyBox(card);
    quantityInput_ = makeMoneyBox(card);
    quantityInput_->setDecimals(3);
    form->addRow("Category", categoryBox_);
    form->addRow("Acronym", acronymInput_);
    form->addRow("Name", nameInput_);
    form->addRow("Unit", unitBox_);
    form->addRow("Unit price", priceInput_);
    form->addRow("Tax per unit", taxInput_);
    form->addRow("Discount per unit", discountInput_);
    form->addRow("Opening quantity", quantityInput_);
    left->addLayout(form);

    auto *buttons = new QHBoxLayout;
    addButton_ = new QPushButton("Add Product", card);
    addButton_->setObjectName("primaryButton");
    saveButton_ = new QPushButton("Save Changes", card);
    saveButton_->setObjectName("primaryButton");
    auto *clearButton = new QPushButton("Clear / New", card);
    buttons->addWidget(addButton_);
    buttons->addWidget(saveButton_);
    buttons->addWidget(clearButton);
    left->addLayout(buttons);
    cardLayout->addLayout(left, 3);

    auto *right = new QVBoxLayout;
    generateButton_ = new QPushButton("Generate Barcode", card);
    barcodePreview_ = new QLabel("Barcode preview", card);
    barcodePreview_->setAlignment(Qt::AlignCenter);
    barcodePreview_->setFixedSize(360, 130);
    barcodePreview_->setStyleSheet("background: white; border: 2px dashed #999999; border-radius: 10px; color: #777777;");
    barcodeNumber_ = new QLabel("------", card);
    barcodeNumber_->setAlignment(Qt::AlignCenter);
    barcodeNumber_->setStyleSheet("font-size: 18pt; font-weight: bold; letter-spacing: 5px;");
    right->addWidget(generateButton_);
    right->addWidget(barcodePreview_);
    right->addWidget(barcodeNumber_);
    right->addStretch();
    cardLayout->addLayout(right, 2);
    root->addWidget(card);

    messageLabel_ = new QLabel(this);
    messageLabel_->setWordWrap(true);
    root->addWidget(messageLabel_);

    // ---- product list ----
    table_ = new QTableWidget(0, 9, this);
    table_->setHorizontalHeaderLabels({"ID", "Barcode", "Name", "Acronym", "Category",
                                       "Unit", "Price", "Tax", "Discount"});
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->verticalHeader()->hide();
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setAlternatingRowColors(true);
    root->addWidget(table_, 1);

    connect(generateButton_, &QPushButton::clicked, this, &ProductManagementTab::showBarcodePreview);
    connect(categoryBox_, &QComboBox::currentIndexChanged, this, [this] {
        if (editingId_ < 0) showBarcodePreview();
    });
    connect(addButton_, &QPushButton::clicked, this, &ProductManagementTab::addProduct);
    connect(saveButton_, &QPushButton::clicked, this, &ProductManagementTab::saveEdit);
    connect(clearButton, &QPushButton::clicked, this, &ProductManagementTab::clearForm);
    connect(table_, &QTableWidget::itemSelectionChanged, this, &ProductManagementTab::loadSelectedIntoForm);

    setEditMode(false);
    refresh();
}

void ProductManagementTab::refresh()
{
    reloadCategories();
    reloadTable();
    if (editingId_ < 0)
        showBarcodePreview();
}

void ProductManagementTab::reloadCategories()
{
    const QVariant current = categoryBox_->currentData();
    QSignalBlocker block(categoryBox_);
    categoryBox_->clear();
    for (const auto &c : categories_.getAllCategories()) {
        categoryBox_->addItem(QString("%1 - %2 (%3)")
                                  .arg(QString::fromStdString(c.getAcronym()),
                                       QString::fromStdString(c.getName()),
                                       QString::fromStdString(c.getId())),
                              QString::fromStdString(c.getId()));
    }
    const int idx = categoryBox_->findData(current);
    if (idx >= 0) categoryBox_->setCurrentIndex(idx);
    addButton_->setEnabled(editingId_ < 0 && categoryBox_->count() > 0);
    if (categoryBox_->count() == 0)
        setMessage(messageLabel_, "Add a category first (Categories tab) before adding products.", true);
}

void ProductManagementTab::reloadTable()
{
    const auto &all = products_.getAllProducts();
    table_->blockSignals(true);
    table_->setRowCount(static_cast<int>(all.size()));
    for (int row = 0; row < static_cast<int>(all.size()); ++row) {
        const auto &p = all[row];
        const QStringList cells{
            QString::number(p.getId()),
            QString::fromStdString(p.getBarcode()),
            QString::fromStdString(p.getName()),
            QString::fromStdString(p.getAcronym()),
            QString::fromStdString(p.getCategoryId()),
            QString::fromStdString(p.getUnit()),
            QString::number(p.getPrice(), 'f', 2),
            QString::number(p.getTax(), 'f', 2),
            QString::number(p.getDiscount(), 'f', 2)};
        for (int col = 0; col < cells.size(); ++col)
            table_->setItem(row, col, new QTableWidgetItem(cells[col]));
        if (p.getId() == editingId_)
            table_->selectRow(row);
    }
    table_->blockSignals(false);
}

QPixmap ProductManagementTab::renderBarcode(const std::string &code) const
{
    const std::string pattern = BarcodeEncoder::encode(code);
    if (pattern.empty())
        return {};

    const int moduleWidth = 6, barcodeHeight = 90, quietZone = 10;
    const int imageWidth = (static_cast<int>(pattern.length()) + 2 * quietZone) * moduleWidth;
    QPixmap image(imageWidth, 150);
    image.fill(Qt::white);

    QPainter painter(&image);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::black);
    for (int i = 0; i < static_cast<int>(pattern.length()); ++i)
        if (pattern[i] == '1')
            painter.drawRect((quietZone + i) * moduleWidth, 25, moduleWidth, barcodeHeight);
    painter.end();
    return image;
}

void ProductManagementTab::showBarcodePreview()
{
    std::string code;
    if (editingId_ >= 0) {
        if (auto p = products_.findById(editingId_)) code = p->getBarcode();
    } else if (categoryBox_->count() > 0) {
        code = products_.generateProductBarcode(categoryBox_->currentData().toString().toStdString(),
                                                categories_);
    }

    if (code.empty()) {
        barcodePreview_->setPixmap(QPixmap());
        barcodePreview_->setText("Barcode preview");
        barcodeNumber_->setText("------");
        return;
    }
    const QPixmap image = renderBarcode(code);
    if (image.isNull()) {
        setMessage(messageLabel_, "Barcode generation failed.", true);
        return;
    }
    barcodePreview_->setPixmap(image.scaled(barcodePreview_->size(), Qt::KeepAspectRatio,
                                            Qt::FastTransformation));
    barcodeNumber_->setText(QString::fromStdString(code));
}

bool ProductManagementTab::saveBarcodeImage(const QString &barcode)
{
    // Product.getBarcodePath() is "barcodes/<barcode>.png", relative to the data directory
    const QDir dir(dataDirectory_);
    dir.mkpath("barcodes");
    const QPixmap image = renderBarcode(barcode.toStdString());
    return !image.isNull() && image.save(dir.filePath("barcodes/" + barcode + ".png"), "PNG");
}

void ProductManagementTab::addProduct()
{
    Product added;
    std::string error;
    const bool ok = products_.addProduct(
        categoryBox_->currentData().toString().toStdString(),
        acronymInput_->text().trimmed().toStdString(),
        nameInput_->text().trimmed().toStdString(),
        unitBox_->currentText().toStdString(),
        priceInput_->value(), taxInput_->value(), discountInput_->value(),
        quantityInput_->value(), categories_, added, error);

    if (!ok) {
        setMessage(messageLabel_, QString::fromStdString(error), true);
        return;
    }

    const QString barcode = QString::fromStdString(added.getBarcode());
    if (saveBarcodeImage(barcode))
        setMessage(messageLabel_, "Product added with barcode " + barcode + " (image saved).");
    else
        setMessage(messageLabel_, "Product added with barcode " + barcode
                                      + ", but the barcode image could not be saved.", true);
    clearForm();
    reloadTable();
}

void ProductManagementTab::saveEdit()
{
    if (editingId_ < 0) return;
    std::string error;
    const bool ok = products_.editProduct(
        editingId_,
        acronymInput_->text().trimmed().toStdString(),
        nameInput_->text().trimmed().toStdString(),
        unitBox_->currentText().toStdString(),
        priceInput_->value(), taxInput_->value(), discountInput_->value(),
        categories_, error);

    if (!ok) {
        setMessage(messageLabel_, QString::fromStdString(error), true);
        return;
    }
    setMessage(messageLabel_, "Product updated.");
    clearForm();
    reloadTable();
}

void ProductManagementTab::loadSelectedIntoForm()
{
    const int row = table_->currentRow();
    if (row < 0 || !table_->item(row, 0)) return;
    const auto p = products_.findById(table_->item(row, 0)->text().toInt());
    if (!p) return;

    editingId_ = p->getId();
    categoryBox_->setCurrentIndex(categoryBox_->findData(QString::fromStdString(p->getCategoryId())));
    acronymInput_->setText(QString::fromStdString(p->getAcronym()));
    nameInput_->setText(QString::fromStdString(p->getName()));
    unitBox_->setCurrentText(QString::fromStdString(p->getUnit()));
    priceInput_->setValue(p->getPrice());
    taxInput_->setValue(p->getTax());
    discountInput_->setValue(p->getDiscount());
    quantityInput_->setValue(p->getQuantity());
    setEditMode(true);
    showBarcodePreview();
}

void ProductManagementTab::clearForm()
{
    editingId_ = -1;
    table_->blockSignals(true);
    table_->clearSelection();
    table_->blockSignals(false);
    acronymInput_->clear();
    nameInput_->clear();
    unitBox_->setCurrentIndex(0);
    priceInput_->setValue(0);
    taxInput_->setValue(0);
    discountInput_->setValue(0);
    quantityInput_->setValue(0);
    setEditMode(false);
    showBarcodePreview();
}

void ProductManagementTab::setEditMode(bool editing)
{
    // Category, barcode and quantity are fixed once a product exists
    // (stock is changed from the Inventory tab).
    categoryBox_->setEnabled(!editing);
    quantityInput_->setEnabled(!editing);
    addButton_->setEnabled(!editing && categoryBox_->count() > 0);
    saveButton_->setEnabled(editing);
    formTitle_->setText(editing ? QString("Editing product #%1").arg(editingId_) : "Add a new product");
}
