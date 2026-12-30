
#ifndef ORDERSTAB_H
#define ORDERSTAB_H

#include <QWidget>
#include <QString>

#include "OrderTypes.h"

class ProductManager;
class OrderManager;
class OrderFileHandler;
class OrderEditService;
class EditApprovalRegistry;
class BillingManager;

class QTableWidget;
class QLineEdit;
class QDoubleSpinBox;
class QLabel;
class QPushButton;

class OrdersTab : public QWidget
{
    Q_OBJECT

public:
    OrdersTab(ProductManager& products,
              OrderManager& orders,
              OrderFileHandler& orderFiles,
              OrderEditService& editService,
              EditApprovalRegistry& approvals,
              BillingManager& billing,
              UserRole role,
              QWidget* parent = nullptr);

public slots:
    void refreshOrders();

private:
    QString selectedOrderId() const;

    void refreshItems();
    void filterOrders();
    void viewReceipt();
    void setStatus(const QString& message, bool error = false);

    void addProduct();
    void removeProduct();
    void updateQuantity();
    void saveChanges();
    void cancelEditing();

    ProductManager& products_;
    OrderManager& orders_;
    OrderFileHandler& orderFiles_;
    OrderEditService& editService_;
    BillingManager& billing_;
    UserRole role_;

    QLineEdit* searchInput_ = nullptr;

    QTableWidget* ordersTable_ = nullptr;
    QTableWidget* itemsTable_ = nullptr;

    QLineEdit* barcodeInput_ = nullptr;
    QDoubleSpinBox* quantityInput_ = nullptr;

    QLabel* statusLabel_ = nullptr;

    QPushButton* receiptButton_ = nullptr;

    QPushButton* addButton_ = nullptr;
    QPushButton* removeButton_ = nullptr;
    QPushButton* updateButton_ = nullptr;
    QPushButton* saveButton_ = nullptr;
    QPushButton* cancelButton_ = nullptr;

    bool editing_ = false;
    bool refreshingOrders_ = false;
};

#endif
