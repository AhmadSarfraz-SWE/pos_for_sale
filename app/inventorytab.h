#ifndef INVENTORYTAB_H
#define INVENTORYTAB_H

#include <QWidget>
#include <QString>

class ProductManager;
class CategoryManager;
class QLabel;
class QLineEdit;
class QTableWidget;
class QDoubleSpinBox;
class QCheckBox;

class InventoryTab : public QWidget
{
    Q_OBJECT
public:
    InventoryTab(ProductManager &products, CategoryManager &categories, QWidget *parent = nullptr);

public slots:
    void refresh();

private:
    enum class Action { Increase, Decrease, Set };
    void applyStock(Action action);
    QString selectedBarcode() const;

    ProductManager &products_;
    CategoryManager &categories_;
    QLineEdit *searchInput_ = nullptr;
    QCheckBox *lowOnly_ = nullptr;
    QDoubleSpinBox *thresholdInput_ = nullptr;
    QDoubleSpinBox *amountInput_ = nullptr;
    QTableWidget *table_ = nullptr;
    QLabel *messageLabel_ = nullptr;
};

#endif // INVENTORYTAB_H
