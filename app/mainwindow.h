
#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <memory>

#include "userrole.h"

class QTabWidget;
class QStackedWidget;
class QWidget;

class GenerateTab;
class ReadTab;
class PosTab;
class LoginDialog;
class CredentialStore;
class ProductTab;

class ProductFileHandler;
class ProductManager;
class ProductManagerCatalog;
class OrderManager;
class BillingManager;
class OrderFileHandler;
class BillFileHandler;
class BillDetailFileHandler;

class CategoryFileHandler;
class CategoryManager;

class SeasonManager;
class ReportManager;

class ProductManagerStockAdapter;
class OrderStockService;
class OrderFileRepository;
class EditApprovalFileStore;
class EditApprovalRegistry;
class OrderEditService;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(CredentialStore &credentialStore,
                        QWidget *parent = nullptr);

    ~MainWindow() override;

private:
    void showWorkspace(UserRole role);

    QStackedWidget *mainStack = nullptr;
    LoginDialog *loginPage = nullptr;

    QWidget *workspacePage = nullptr;
    QWidget *managerWorkspacePage = nullptr;

    QTabWidget *tabs = nullptr;
    GenerateTab *generateTab = nullptr;
    ReadTab *readTab = nullptr;
    PosTab *posTab = nullptr;
    ProductTab *productTab = nullptr;

    UserRole authenticatedRole = UserRole::Cashier;

    // Product and order objects shared by both workspaces
    std::unique_ptr<ProductFileHandler> productFileHandler_;
    std::unique_ptr<ProductManager> productManager_;
    std::unique_ptr<ProductManagerCatalog> productCatalog_;
    std::unique_ptr<OrderManager> orderManager_;
    std::unique_ptr<OrderFileHandler> orderFileHandler_;

    std::unique_ptr<BillFileHandler> billFileHandler_;
    std::unique_ptr<BillDetailFileHandler> billDetailFileHandler_;

    // SeasonManager must outlive BillingManager because
    // BillingManager keeps a non-owning pointer to it.
    std::unique_ptr<SeasonManager> seasonManager_;
    std::unique_ptr<BillingManager> billingManager_;

    // Reporting
    std::unique_ptr<ReportManager> reportManager_;

    // Category management
    std::unique_ptr<CategoryFileHandler> categoryFileHandler_;
    std::unique_ptr<CategoryManager> categoryManager_;

    // Order editing and approval services
    std::unique_ptr<ProductManagerStockAdapter> productStockAdapter_;
    std::unique_ptr<OrderStockService> orderStockService_;
    std::unique_ptr<OrderFileRepository> orderRepository_;
    std::unique_ptr<EditApprovalFileStore> approvalFileStore_;
    std::unique_ptr<EditApprovalRegistry> approvalRegistry_;
    std::unique_ptr<OrderEditService> orderEditService_;
};

#endif // MAINWINDOW_H
