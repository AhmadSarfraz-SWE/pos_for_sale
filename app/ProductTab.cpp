
#include "ProductTab.h"

#include "ProductManager.h"
#include "CategoryManager.h"
#include "Product.h"
#include "Barcode_Encoder.h"

#include <QComboBox>
#include <QLineEdit>
#include <QDoubleSpinBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QPushButton>
#include <QLabel>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QDir>
#include <QFile>
#include <QCoreApplication>
#include <QPixmap>
#include <QPainter>

#include <string>

ProductTab::ProductTab(
    ProductManager& products,
    CategoryManager& categories,
    QWidget* parent
)
    : QWidget(parent),
    products_(products),
    categories_(categories)
{
    auto* mainLayout = new QVBoxLayout(this);

    auto* formLayout = new QFormLayout();

    categoryInput_ = new QComboBox(this);
    acronymInput_ = new QLineEdit(this);
    nameInput_ = new QLineEdit(this);

    unitInput_ = new QComboBox(this);
    unitInput_->addItem("count");
    unitInput_->addItem("weight");

    auto createNumberInput = [this]() {
        auto* input = new QDoubleSpinBox(this);
        input->setRange(0, 100000000);
        input->setDecimals(3);
        input->setSingleStep(1);
        return input;
        };

    priceInput_ = createNumberInput();
    taxInput_ = createNumberInput();
    discountInput_ = createNumberInput();
    quantityInput_ = createNumberInput();

    priceInput_->setMinimum(0.01);

    formLayout->addRow("Category:", categoryInput_);
    formLayout->addRow("Product acronym:", acronymInput_);
    formLayout->addRow("Product name:", nameInput_);
    formLayout->addRow("Unit:", unitInput_);
    formLayout->addRow("Unit price:", priceInput_);
    formLayout->addRow("Tax:", taxInput_);
    formLayout->addRow("Discount per unit:", discountInput_);
    formLayout->addRow("Starting quantity:", quantityInput_);

    saveButton_ = new QPushButton("Add Product", this);
    editButton_ = new QPushButton("Edit Selected", this);
    auto* clearButton = new QPushButton("Clear Form", this);

    auto* buttonLayout = new QHBoxLayout();
    buttonLayout->addWidget(saveButton_);
    buttonLayout->addWidget(editButton_);
    buttonLayout->addWidget(clearButton);

    messageLabel_ = new QLabel(this);
    messageLabel_->setWordWrap(true);

    table_ = new QTableWidget(this);
    table_->setColumnCount(8);
    table_->setHorizontalHeaderLabels({
        "ID", "Barcode", "Product", "Category",
        "Unit", "Price", "Discount", "Stock"
        });

    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    mainLayout->addLayout(formLayout);
    mainLayout->addLayout(buttonLayout);
    mainLayout->addWidget(messageLabel_);
    mainLayout->addWidget(new QLabel("Registered Products", this));
    mainLayout->addWidget(table_);

    connect(saveButton_, &QPushButton::clicked,
        this, &ProductTab::addOrUpdateProduct);

    connect(editButton_, &QPushButton::clicked,
        this, &ProductTab::editSelectedProduct);

    connect(clearButton, &QPushButton::clicked,
        this, &ProductTab::clearForm);

    connect(table_, &QTableWidget::cellDoubleClicked,
        this, [this](int row, int) {
            loadProductIntoForm(row);
        });

    refresh();
}

void ProductTab::refresh()
{
    refreshCategories();
    refreshTable();
}

void ProductTab::refreshCategories()
{
    QString previousId = categoryInput_->currentData().toString();

    categoryInput_->clear();

    const auto allCategories = categories_.getAllCategories();

    for (const auto& category : allCategories) {
        categoryInput_->addItem(
            QString::fromStdString(
                category.getId() + " - " + category.getName()
            ),
            QString::fromStdString(category.getId())
        );
    }

    int index = categoryInput_->findData(previousId);

    if (index >= 0)
        categoryInput_->setCurrentIndex(index);
}

void ProductTab::refreshTable()
{
    table_->setRowCount(0);

    const auto& allProducts = products_.getAllProducts();

    for (const Product& product : allProducts) {
        int row = table_->rowCount();
        table_->insertRow(row);

        auto* idItem = new QTableWidgetItem(
            QString::number(product.getId())
        );

        idItem->setData(Qt::UserRole, product.getId());

        table_->setItem(row, 0, idItem);

        table_->setItem(row, 1, new QTableWidgetItem(
            QString::fromStdString(product.getBarcode())
        ));

        table_->setItem(row, 2, new QTableWidgetItem(
            QString::fromStdString(product.getName())
        ));

        QString categoryName =
            QString::fromStdString(product.getCategoryId());

        auto category = categories_.findCategoryById(
            product.getCategoryId()
        );

        if (category.has_value()) {
            categoryName = QString::fromStdString(
                category->getName()
            );
        }

        table_->setItem(row, 3, new QTableWidgetItem(categoryName));

        table_->setItem(row, 4, new QTableWidgetItem(
            QString::fromStdString(product.getUnit())
        ));

        table_->setItem(row, 5, new QTableWidgetItem(
            QString::number(product.getPrice(), 'f', 2)
        ));

        table_->setItem(row, 6, new QTableWidgetItem(
            QString::number(product.getDiscount(), 'f', 2)
        ));

        table_->setItem(row, 7, new QTableWidgetItem(
            QString::number(product.getQuantity(), 'f', 3)
        ));
    }
}

bool ProductTab::saveBarcodeImage(const QString& barcode)
{
    std::string encoded = BarcodeEncoder::encode(
        barcode.toStdString()
    );

    if (encoded.empty())
        return false;

    QString directory =
        QCoreApplication::applicationDirPath() + "/barcodes";

    QDir dir;

    if (!dir.mkpath(directory))
        return false;

    int barWidth = 2;
    int margin = 20;
    int imageWidth = static_cast<int>(encoded.size()) * barWidth
        + margin * 2;

    QPixmap image(imageWidth, 130);
    image.fill(Qt::white);

    QPainter painter(&image);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::black);

    int x = margin;

    for (char bit : encoded) {
        if (bit == '1')
            painter.drawRect(x, 10, barWidth, 90);

        x += barWidth;
    }

    painter.setPen(Qt::black);
    painter.drawText(
        0, 105, imageWidth, 20,
        Qt::AlignCenter,
        barcode
    );

    painter.end();

    QString filePath =
        directory + "/" + barcode + ".png";

    return image.save(filePath, "PNG");
}

void ProductTab::addOrUpdateProduct()
{
    std::string acronym =
        acronymInput_->text().trimmed().toStdString();

    std::string name =
        nameInput_->text().trimmed().toStdString();

    std::string unit =
        unitInput_->currentText().toStdString();

    std::string errorMessage;

    double price = priceInput_->value();
    double tax = taxInput_->value();
    double discount = discountInput_->value();
    double quantity = quantityInput_->value();

    if (name.empty() || acronym.empty()) {
        messageLabel_->setText(
            "Enter both product name and acronym."
        );
        return;
    }

    if (editingId_.has_value()) {
        bool success = products_.editProduct(
            *editingId_,
            acronym,
            name,
            unit,
            price,
            tax,
            discount,
            categories_,
            errorMessage
        );

        if (!success) {
            messageLabel_->setText(
                QString::fromStdString(errorMessage)
            );
            return;
        }

        messageLabel_->setText("Product updated successfully.");
        clearForm();
        refreshTable();
        return;
    }

    if (categoryInput_->currentIndex() < 0) {
        messageLabel_->setText(
            "Create a category before adding a product."
        );
        return;
    }

    std::string categoryId =
        categoryInput_->currentData().toString().toStdString();

    // Preview the next barcode. addProduct() will assign
    // the same barcode because no product is inserted in between.
    std::string barcode =
        products_.generateProductBarcode(categoryId, categories_);

    if (barcode.empty()) {
        messageLabel_->setText(
            "Could not generate a barcode for this category."
        );
        return;
    }

    // Save barcode image before writing the product record.
    if (!saveBarcodeImage(QString::fromStdString(barcode))) {
        messageLabel_->setText(
            "Could not save the barcode PNG file."
        );
        return;
    }

    Product added;

    bool success = products_.addProduct(
        categoryId,
        acronym,
        name,
        unit,
        price,
        tax,
        discount,
        quantity,
        categories_,
        added,
        errorMessage
    );

    if (!success) {
        QString imagePath =
            QCoreApplication::applicationDirPath()
            + "/barcodes/"
            + QString::fromStdString(barcode)
            + ".png";

        QFile::remove(imagePath);

        messageLabel_->setText(
            QString::fromStdString(errorMessage)
        );
        return;
    }

    messageLabel_->setText(
        "Product added. Barcode: "
        + QString::fromStdString(added.getBarcode())
    );

    clearForm();
    refreshTable();
}

void ProductTab::editSelectedProduct()
{
    int row = table_->currentRow();

    if (row < 0) {
        messageLabel_->setText(
            "Select a product from the table first."
        );
        return;
    }

    loadProductIntoForm(row);
}

void ProductTab::loadProductIntoForm(int row)
{
    if (row < 0 || row >= table_->rowCount())
        return;

    int id = table_->item(row, 0)->data(Qt::UserRole).toInt();

    auto product = products_.findById(id);

    if (!product.has_value())
        return;

    editingId_ = id;

    acronymInput_->setText(
        QString::fromStdString(product->getAcronym())
    );

    nameInput_->setText(
        QString::fromStdString(product->getName())
    );

    unitInput_->setCurrentText(
        QString::fromStdString(product->getUnit())
    );

    priceInput_->setValue(product->getPrice());
    taxInput_->setValue(product->getTax());
    discountInput_->setValue(product->getDiscount());
    quantityInput_->setValue(product->getQuantity());

    int categoryIndex = categoryInput_->findData(
        QString::fromStdString(product->getCategoryId())
    );

    if (categoryIndex >= 0)
        categoryInput_->setCurrentIndex(categoryIndex);

    // Editing does not change the existing category or barcode.
    categoryInput_->setEnabled(false);

    // Quantity is managed through the Inventory screen.
    quantityInput_->setEnabled(false);

    saveButton_->setText("Update Product");

    messageLabel_->setText(
        "Editing product ID " + QString::number(id)
    );
}

void ProductTab::clearForm()
{
    editingId_.reset();

    categoryInput_->setEnabled(true);
    quantityInput_->setEnabled(true);

    acronymInput_->clear();
    nameInput_->clear();

    priceInput_->setValue(0.01);
    taxInput_->setValue(0);
    discountInput_->setValue(0);
    quantityInput_->setValue(0);

    unitInput_->setCurrentIndex(0);

    saveButton_->setText("Add Product");

    table_->clearSelection();
}
