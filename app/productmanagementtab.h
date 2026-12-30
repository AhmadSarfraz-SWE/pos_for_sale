#ifndef PRODUCTMANAGEMENTTAB_H
#define PRODUCTMANAGEMENTTAB_H

#include <QWidget>
#include <QString>
#include <QPixmap>
#include <string>

class ProductManager;
class CategoryManager;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

class ProductManagementTab : public QWidget
{
    Q_OBJECT
public:
    ProductManagementTab(ProductManager &products, CategoryManager &categories,
                         const QString &dataDirectory, QWidget *parent = nullptr);

public slots:
    void refresh();

private:
    void reloadCategories();
    void reloadTable();
    void showBarcodePreview();
    void addProduct();
    void saveEdit();
    void loadSelectedIntoForm();
    void clearForm();
    void setEditMode(bool editing);
    QPixmap renderBarcode(const std::string &code) const;
    bool saveBarcodeImage(const QString &barcode);

    ProductManager &products_;
    CategoryManager &categories_;
    QString dataDirectory_;
    int editingId_ = -1;

    QLabel *formTitle_ = nullptr;
    QComboBox *categoryBox_ = nullptr;
    QLineEdit *acronymInput_ = nullptr;
    QLineEdit *nameInput_ = nullptr;
    QComboBox *unitBox_ = nullptr;
    QDoubleSpinBox *priceInput_ = nullptr;
    QDoubleSpinBox *taxInput_ = nullptr;
    QDoubleSpinBox *discountInput_ = nullptr;
    QDoubleSpinBox *quantityInput_ = nullptr;
    QLabel *barcodePreview_ = nullptr;
    QLabel *barcodeNumber_ = nullptr;
    QLabel *messageLabel_ = nullptr;
    QPushButton *generateButton_ = nullptr;
    QPushButton *addButton_ = nullptr;
    QPushButton *saveButton_ = nullptr;
    QTableWidget *table_ = nullptr;
};

#endif // PRODUCTMANAGEMENTTAB_H
