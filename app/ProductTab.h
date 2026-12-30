
#ifndef PRODUCTTAB_H
#define PRODUCTTAB_H

#include <QWidget>
#include <optional>

class ProductManager;
class CategoryManager;
class QComboBox;
class QLineEdit;
class QDoubleSpinBox;
class QTableWidget;
class QPushButton;
class QLabel;

class ProductTab : public QWidget
{
    Q_OBJECT

public:
    explicit ProductTab(
        ProductManager& products,
        CategoryManager& categories,
        QWidget* parent = nullptr
    );

public slots:
    void refresh();

private:
    void addOrUpdateProduct();
    void editSelectedProduct();
    void clearForm();
    void loadProductIntoForm(int row);
    void refreshTable();
    void refreshCategories();
    bool saveBarcodeImage(const QString& barcode);

    ProductManager& products_;
    CategoryManager& categories_;

    QComboBox* categoryInput_ = nullptr;
    QComboBox* unitInput_ = nullptr;

    QLineEdit* acronymInput_ = nullptr;
    QLineEdit* nameInput_ = nullptr;

    QDoubleSpinBox* priceInput_ = nullptr;
    QDoubleSpinBox* taxInput_ = nullptr;
    QDoubleSpinBox* discountInput_ = nullptr;
    QDoubleSpinBox* quantityInput_ = nullptr;

    QTableWidget* table_ = nullptr;

    QPushButton* saveButton_ = nullptr;
    QPushButton* editButton_ = nullptr;

    QLabel* messageLabel_ = nullptr;

    std::optional<int> editingId_;
};

#endif

