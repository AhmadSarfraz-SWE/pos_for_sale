
#include "mainwindow.h"

#include "logindialog.h"
#include "credentialstore.h"
#include "ProductTab.h"
#include "generatetab.h"
#include "readtab.h"
#include "postab.h"

#include "dashboardtab.h"
#include "inventorytab.h"
#include "categorytab.h"

#include "orderstab.h"
#include "editapprovalstab.h"

#include "ProductFileHandler.h"
#include "ProductManager.h"
#include "ProductManagerCatalog.h"
#include "CategoryFileHandler.h"
#include "CategoryManager.h"
#include "SeasonTab.h"
#include "ReportsTab.h"
#include "SeasonManager.h"
#include "SeasonFileHandler.h"
#include "ReportManager.h"
#include "BillDetailFileHandler.h"
#include "OrderManager.h"
#include "BillingManager.h"
#include "OrderStockService.h"
#include "OrderFileRepository.h"
#include "EditApprovalFileStore.h"
#include "EditApproval.h"
#include "OrderEditService.h"
#include "IStockAdjuster.h"

#include <QVariant>
#include <QStackedWidget>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <QDir>
#include <QCoreApplication>
#include <QFileInfo>
#include <QTabBar>
#include <QStyle>
#include <QFile>
#include <QMessageBox>
#include <QStringList>
#include <QList>
#include <QDialog>
#include <QFormLayout>
#include <QLineEdit>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QTextStream>

#include <fstream>
#include <string>

// --------------------------------------------------
// Adapter: connects ProductManager to OrderStockService
// --------------------------------------------------

class ProductManagerStockAdapter : public IStockAdjuster
{
public:
    explicit ProductManagerStockAdapter(ProductManager& products)
        : products_(products)
    {
    }

    bool adjustStock(const std::string& barcode, double change) override
    {
        return products_.updateStock(barcode, change);
    }

private:
    ProductManager& products_;
};


// --------------------------------------------------
// MainWindow constructor
// --------------------------------------------------

MainWindow::MainWindow(CredentialStore &credentialStore,
                       QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("Counterpoint | Retail POS");
    setMinimumSize(980, 640);
    resize(1380, 900);

    // --------------------------------------------------
    // Main application stack and login page
    // --------------------------------------------------

    mainStack = new QStackedWidget(this);

    loginPage = new LoginDialog(credentialStore, mainStack);
    mainStack->addWidget(loginPage);

    // --------------------------------------------------
    // Application data directory
    // --------------------------------------------------

    const QString dataDirectory = QCoreApplication::applicationDirPath();

    QDir dataDir(dataDirectory);
    dataDir.mkpath("barcodes");

    bool transactionFilesReady = true;
    QStringList failedStartupPaths;

    const QStringList requiredFiles{
        "Product.txt",
        "Order.txt",
        "OrderDetail.txt",
        "Bill.txt",
        "BillDetail.txt",
        "PCategory.txt",
        "EditApproval.txt",
        "Seasons.txt",
        "SpecialDiscount.txt"
    };

    for (const QString &fileName : requiredFiles)
    {
        QFile file(dataDir.filePath(fileName));

        if (!file.exists() && !file.open(QIODevice::WriteOnly))
        {
            transactionFilesReady = false;
            failedStartupPaths << QFileInfo(file).absoluteFilePath();
        }

        if (file.isOpen())
            file.close();
    }

    // --------------------------------------------------
    // Product management
    // --------------------------------------------------

    const QString dataPath = dataDir.filePath("Product.txt");

    productFileHandler_ =
        std::make_unique<ProductFileHandler>(
            QFileInfo(dataPath).absoluteFilePath().toStdString());

    productManager_ =
        std::make_unique<ProductManager>(*productFileHandler_);

    const bool productFileOpened = productManager_->loadProducts();

    // Check whether Product.txt records were loaded correctly.
    std::ifstream productInput(dataPath.toStdString());

    size_t nonEmptyLines = 0;
    std::string productLine;

    while (std::getline(productInput, productLine))
    {
        if (productLine.find_first_not_of(" \t\r\n")
            != std::string::npos)
        {
            ++nonEmptyLines;
        }
    }

    const bool productsLoaded =
        productFileOpened &&
        nonEmptyLines > 0 &&
        nonEmptyLines == productManager_->getAllProducts().size();

    productCatalog_ =
        std::make_unique<ProductManagerCatalog>(*productManager_);

    // --------------------------------------------------
    // Order and billing management
    // --------------------------------------------------

    orderManager_ =
        std::make_unique<OrderManager>(*productCatalog_);

    orderFileHandler_ =
        std::make_unique<OrderFileHandler>(
            dataDir.filePath("Order.txt").toStdString(),
            dataDir.filePath("OrderDetail.txt").toStdString());

    billFileHandler_ =
        std::make_unique<BillFileHandler>(
            dataDir.filePath("Bill.txt").toStdString());

    billDetailFileHandler_ =
        std::make_unique<BillDetailFileHandler>(
            dataDir.filePath("BillDetail.txt").toStdString());

    // Load seasonal discount configuration.
    SeasonFileHandler seasonFileHandler(
        dataDir.filePath("Seasons.txt").toStdString());

    seasonManager_ =
        std::make_unique<SeasonManager>(seasonFileHandler);

    if (!seasonManager_->loadSeasons())
    {
        QMessageBox::warning(
            this,
            "Season Data",
            "Could not load Seasons.txt. Seasonal discounts may be unavailable.");
    }

    // BillingManager receives all three storage handlers.
    billingManager_ =
        std::make_unique<BillingManager>(
            *productManager_,
            *orderManager_,
            *orderFileHandler_,
            *billFileHandler_,
            *billDetailFileHandler_);

    // Connect seasonal discounts to billing.
    billingManager_->setSeasonManager(seasonManager_.get());

    // --------------------------------------------------
    // Load saved global special discount
    // --------------------------------------------------

    double savedSpecialDiscount = 0.0;

    QFile specialDiscountFile(
        dataDir.filePath("SpecialDiscount.txt"));

    if (specialDiscountFile.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        QTextStream input(&specialDiscountFile);
        input >> savedSpecialDiscount;
        specialDiscountFile.close();
    }

    if (!billingManager_->setSpecialDiscountPercent(savedSpecialDiscount))
    {
        billingManager_->setSpecialDiscountPercent(0.0);
    }

    // Reporting manager uses the same application data files.
    reportManager_ =
        std::make_unique<ReportManager>(
            *productManager_,
            *orderFileHandler_,
            *billFileHandler_,
            *billDetailFileHandler_);

    // --------------------------------------------------
    // Category management
    // --------------------------------------------------

    categoryFileHandler_ =
        std::make_unique<CategoryFileHandler>(
            dataDir.filePath("PCategory.txt").toStdString());

    categoryManager_ =
        std::make_unique<CategoryManager>(*categoryFileHandler_);

    categoryManager_->loadCategories();

    // --------------------------------------------------
    // Order editing, stock adjustment and approvals
    // --------------------------------------------------

    productStockAdapter_ =
        std::make_unique<ProductManagerStockAdapter>(*productManager_);

    orderStockService_ =
        std::make_unique<OrderStockService>(*productStockAdapter_);

    orderRepository_ =
        std::make_unique<OrderFileRepository>(*orderFileHandler_);

    approvalFileStore_ =
        std::make_unique<EditApprovalFileStore>(
            dataDir.filePath("EditApproval.txt").toStdString());

    approvalRegistry_ =
        std::make_unique<EditApprovalRegistry>(approvalFileStore_.get());

    orderEditService_ =
        std::make_unique<OrderEditService>(
            *orderManager_,
            *orderRepository_,
            *approvalRegistry_,
            orderStockService_.get());

    // Keep the bill synchronized whenever an existing order is edited.
    orderEditService_->setBeforeSaveHook(
        [this](Order& editedOrder) -> bool
        {
            auto existingBill =
                billingManager_->findBillByOrderId(editedOrder.getOrderId());

            if (!existingBill)
                return true;

            return billingManager_->updateBillForEditedOrder(editedOrder);
        });

    // --------------------------------------------------
    // Workspace builder
    // Creates a sidebar, top bar and hidden-tab navigation.
    // --------------------------------------------------

    auto createWorkspace =
        [this, &credentialStore](const QStringList& pageNames,
                                 const QList<QWidget*>& pages,
                                 QTabWidget** tabOutput) -> QWidget*
    {
        auto* shell = new QWidget(mainStack);

        auto* shellLayout = new QHBoxLayout(shell);
        shellLayout->setContentsMargins(0, 0, 0, 0);
        shellLayout->setSpacing(0);

        // ---------------- Sidebar ----------------

        auto* sidebar = new QWidget(shell);
        sidebar->setObjectName("sidebar");
        sidebar->setFixedWidth(228);

        auto* sideLayout = new QVBoxLayout(sidebar);
        sideLayout->setContentsMargins(18, 24, 18, 18);
        sideLayout->setSpacing(8);

        auto* brand = new QLabel("COUNTERPOINT", sidebar);
        brand->setObjectName("brand");

        auto* brandSub = new QLabel("RETAIL POS", sidebar);
        brandSub->setObjectName("brandSub");

        auto* navCaption = new QLabel("WORKSPACE", sidebar);
        navCaption->setObjectName("navCaption");

        sideLayout->addWidget(brand);
        sideLayout->addWidget(brandSub);
        sideLayout->addSpacing(30);
        sideLayout->addWidget(navCaption);

        // ---------------- Main content ----------------

        auto* content = new QWidget(shell);
        content->setObjectName("contentArea");

        auto* contentLayout = new QVBoxLayout(content);
        contentLayout->setContentsMargins(0, 0, 0, 0);
        contentLayout->setSpacing(0);

        // ---------------- Top bar ----------------

        auto* topbar = new QWidget(content);
        topbar->setObjectName("topbar");

        auto* topLayout = new QHBoxLayout(topbar);
        topLayout->setContentsMargins(28, 12, 28, 12);

        auto* topTitle = new QLabel("Store operations", topbar);
        topTitle->setObjectName("topTitle");

        auto* storeStatus = new QLabel(
            "●  Inventory and services initialized", topbar);

        storeStatus->setObjectName("storeStatus");

        auto* logoutButton = new QPushButton("Logout", topbar);
        logoutButton->setObjectName("logoutButton");
        logoutButton->setMinimumHeight(36);

        auto* changePasswordButton =
            new QPushButton("Change Password", topbar);

        changePasswordButton->setObjectName("changePasswordButton");
        changePasswordButton->setMinimumHeight(36);

        topLayout->addWidget(topTitle);
        topLayout->addStretch();
        topLayout->addWidget(storeStatus);
        topLayout->addSpacing(18);
        topLayout->addWidget(changePasswordButton);
        topLayout->addSpacing(10);
        topLayout->addWidget(logoutButton);

        connect(logoutButton, &QPushButton::clicked,
                this, [this]()
                {
                    const auto answer = QMessageBox::question(
                        this,
                        "Confirm Logout",
                        "Are you sure you want to log out?",
                        QMessageBox::Yes | QMessageBox::No,
                        QMessageBox::No);

                    if (answer != QMessageBox::Yes)
                        return;

                    authenticatedRole = UserRole::Cashier;
                    setProperty("authenticatedRole", QVariant());

                    setWindowTitle("Counterpoint | Login");
                    mainStack->setCurrentWidget(loginPage);
                });

        connect(changePasswordButton, &QPushButton::clicked,
                this, [this, &credentialStore]()
                {
                    QDialog dialog(this);
                    dialog.setWindowTitle("Change Password");
                    dialog.setMinimumWidth(420);

                    auto* form = new QFormLayout(&dialog);

                    auto* currentPassword = new QLineEdit(&dialog);
                    auto* newPassword = new QLineEdit(&dialog);
                    auto* confirmPassword = new QLineEdit(&dialog);

                    currentPassword->setEchoMode(QLineEdit::Password);
                    newPassword->setEchoMode(QLineEdit::Password);
                    confirmPassword->setEchoMode(QLineEdit::Password);

                    form->addRow("Current Password:", currentPassword);
                    form->addRow("New Password:", newPassword);
                    form->addRow("Confirm New Password:", confirmPassword);

                    auto* buttons = new QDialogButtonBox(
                        QDialogButtonBox::Save | QDialogButtonBox::Cancel,
                        &dialog);

                    form->addRow(buttons);

                    connect(buttons, &QDialogButtonBox::accepted,
                            &dialog, &QDialog::accept);

                    connect(buttons, &QDialogButtonBox::rejected,
                            &dialog, &QDialog::reject);

                    if (dialog.exec() != QDialog::Accepted)
                        return;

                    QString error;

                    if (!credentialStore.changePassword(
                            authenticatedRole,
                            currentPassword->text(),
                            newPassword->text(),
                            confirmPassword->text(),
                            error))
                    {
                        QMessageBox::warning(
                            this, "Password Change Failed", error);
                        return;
                    }

                    QMessageBox::information(
                        this,
                        "Password Updated",
                        "Your password has been changed successfully.");
                });

        // ---------------- Pages ----------------

        auto* pageTabs = new QTabWidget(content);
        pageTabs->tabBar()->hide();

        for (int i = 0; i < pages.size(); ++i)
        {
            pageTabs->addTab(pages[i], pageNames.value(i));
        }

        // ---------------- Sidebar navigation ----------------

        for (int i = 0; i < pageNames.size(); ++i)
        {
            auto* button = new QPushButton(pageNames[i], sidebar);

            button->setCheckable(true);
            button->setChecked(i == 0);

            button->setObjectName(
                i == 0 ? "navButtonActive" : "navButton");

            sideLayout->addWidget(button);

            connect(button, &QPushButton::clicked,
                    pageTabs,
                    [button, pageTabs, sidebar, i]()
                    {
                        pageTabs->setCurrentIndex(i);

                        const auto buttons =
                            sidebar->findChildren<QPushButton*>();

                        for (auto* candidate : buttons)
                        {
                            const bool active = (candidate == button);

                            candidate->setChecked(active);

                            candidate->setObjectName(
                                active ? "navButtonActive" : "navButton");

                            candidate->style()->unpolish(candidate);
                            candidate->style()->polish(candidate);
                        }
                    });
        }

        sideLayout->addStretch();

        contentLayout->addWidget(topbar);
        contentLayout->addWidget(pageTabs, 1);

        shellLayout->addWidget(sidebar);
        shellLayout->addWidget(content, 1);

        if (tabOutput)
            *tabOutput = pageTabs;

        return shell;
    };


    // ==================================================
    // CASHIER WORKSPACE
    // ==================================================

    generateTab = new GenerateTab(mainStack);

    readTab = new ReadTab(
        *productManager_,
        dataDirectory,
        mainStack);

    posTab = new PosTab(
        *productManager_,
        *orderManager_,
        *billingManager_,
        *orderFileHandler_,
        credentialStore,
        dataDirectory,
        mainStack);

    auto* cashierOrdersTab = new OrdersTab(
        *productManager_,
        *orderManager_,
        *orderFileHandler_,
        *orderEditService_,
        *approvalRegistry_,
        *billingManager_,
        UserRole::Cashier,
        mainStack);

    workspacePage = createWorkspace(
        {
            "Point of Sale",
            "Barcode reader",
            "Order Management"
        },
        {
            posTab,
            readTab,
            cashierOrdersTab
        },
        &tabs);

    mainStack->addWidget(workspacePage);

    // Existing camera scan connection.
    connect(posTab, &PosTab::cameraScanRequested,
            this, [this]()
            {
                readTab->startCameraScan(true);
            });

    // Existing barcode reader connection.
    connect(readTab, &ReadTab::barcodeDecoded,
            posTab, &PosTab::acceptBarcode);


    // ==================================================
    // MANAGER WORKSPACE
    // ==================================================

    auto* dashboardTab = new DashboardTab(
        *productManager_,
        *categoryManager_,
        mainStack);

    auto* categoryTab = new CategoryTab(
        *categoryManager_,
        mainStack);

    // Product management
    productTab = new ProductTab(
        *productManager_,
        *categoryManager_,
        mainStack);

    // Inventory management
    auto* inventoryTab = new InventoryTab(
        *productManager_,
        *categoryManager_,
        mainStack);

    // Barcode generator belongs to Manager
    generateTab = new GenerateTab(mainStack);

    // Manager order management
    auto* managerOrdersTab = new OrdersTab(
        *productManager_,
        *orderManager_,
        *orderFileHandler_,
        *orderEditService_,
        *approvalRegistry_,
        *billingManager_,
        UserRole::Manager,
        mainStack);

    // Edit approvals
    auto* approvalsTab = new EditApprovalsTab(
        *orderEditService_,
        *approvalRegistry_,
        *orderFileHandler_,
        mainStack);

    // Seasons and discounts management
    auto* seasonTab = new SeasonTab(
        *seasonManager_,
        mainStack);

    // Sales and inventory reports
    auto* reportsTab = new ReportsTab(
        *reportManager_,
        mainStack);

    // --------------------------------------------------
    // Special Discount Settings page
    // --------------------------------------------------

    auto* specialDiscountTab = new QWidget(mainStack);

    auto* specialDiscountLayout =
        new QVBoxLayout(specialDiscountTab);

    specialDiscountLayout->setContentsMargins(28, 24, 28, 24);
    specialDiscountLayout->setSpacing(16);

    auto* discountTitle =
        new QLabel("Special Discount Settings", specialDiscountTab);

    discountTitle->setObjectName("pageTitle");

    auto* discountDescription = new QLabel(
        "Configure the special discount automatically applied to cashier bills. "
        "The maximum allowed discount is 8%.",
        specialDiscountTab);

    discountDescription->setObjectName("mutedText");
    discountDescription->setWordWrap(true);

    auto* discountCard = new QWidget(specialDiscountTab);
    discountCard->setObjectName("card");

    auto* discountForm = new QFormLayout(discountCard);
    discountForm->setContentsMargins(20, 20, 20, 20);
    discountForm->setSpacing(14);

    auto* discountSpin = new QDoubleSpinBox(discountCard);
    discountSpin->setRange(0.0, 8.0);
    discountSpin->setDecimals(2);
    discountSpin->setSingleStep(0.5);
    discountSpin->setSuffix(" %");
    discountSpin->setMinimumHeight(40);
    discountSpin->setValue(
        billingManager_->getSpecialDiscountPercent());

    auto* saveDiscountButton =
        new QPushButton("Save Special Discount", discountCard);

    saveDiscountButton->setObjectName("primaryButton");
    saveDiscountButton->setMinimumHeight(42);

    discountForm->addRow("Discount percentage:", discountSpin);
    discountForm->addRow("", saveDiscountButton);

    specialDiscountLayout->addWidget(discountTitle);
    specialDiscountLayout->addWidget(discountDescription);
    specialDiscountLayout->addWidget(discountCard);
    specialDiscountLayout->addStretch();

    connect(saveDiscountButton, &QPushButton::clicked,
            this, [this, discountSpin, dataDir]()
            {
                const double percentage = discountSpin->value();

                if (percentage < 0.0 || percentage > 8.0)
                {
                    QMessageBox::warning(
                        this,
                        "Invalid Discount",
                        "Special discount must be between 0% and 8%.");
                    return;
                }

                QFile file(dataDir.filePath("SpecialDiscount.txt"));

                if (!file.open(QIODevice::WriteOnly |
                               QIODevice::Text |
                               QIODevice::Truncate))
                {
                    QMessageBox::warning(
                        this,
                        "Save Failed",
                        "Could not save SpecialDiscount.txt.");
                    return;
                }

                QTextStream output(&file);
                output << QString::number(percentage, 'f', 2) << '\n';
                file.close();

                if (!billingManager_->setSpecialDiscountPercent(percentage))
                {
                    QMessageBox::warning(
                        this,
                        "Invalid Discount",
                        "Could not apply the selected discount.");
                    return;
                }

                QMessageBox::information(
                    this,
                    "Discount Saved",
                    QString("Special discount set to %1%.")
                        .arg(percentage, 0, 'f', 2));
            });

    // Keep a reference to Manager navigation tabs
    QTabWidget* managerTabs = nullptr;

    managerWorkspacePage = createWorkspace(
        {
            "Dashboard",
            "Categories",
            "Products",
            "Inventory",
            "Barcode generator",
            "Order Management",
            "Edit approvals",
            "Seasons & Discounts",
            "Reports",
            "Special Discount"
        },
        {
            dashboardTab,
            categoryTab,
            productTab,
            inventoryTab,
            generateTab,
            managerOrdersTab,
            approvalsTab,
            seasonTab,
            reportsTab,
            specialDiscountTab
        },
        &managerTabs);

    mainStack->addWidget(managerWorkspacePage);

    // Refresh Products and Inventory when opened.
    // This also makes newly-created categories available
    // in the Product category dropdown.
    connect(managerTabs, &QTabWidget::currentChanged, this,
            [this, inventoryTab](int index)
            {
                if (index == 2 && productTab)
                    productTab->refresh();

                if (index == 3 && inventoryTab)
                    inventoryTab->refresh();
            });


    // --------------------------------------------------
    // Main window setup
    // --------------------------------------------------

    setCentralWidget(mainStack);

    connect(loginPage, &LoginDialog::authenticated,
            this, &MainWindow::showWorkspace);

    mainStack->setCurrentWidget(loginPage);

    // --------------------------------------------------
    // Application stylesheet
    // --------------------------------------------------

    setStyleSheet(R"(
        QWidget {
            font-family: "Segoe UI";
            font-size: 10pt;
            color: #1e293b;
        }

        QMainWindow {
            background: #f3f6fb;
        }

        #sidebar {
            background: #132238;
        }

        #brand {
            color: white;
            font-size: 18pt;
            font-weight: 800;
            letter-spacing: 1px;
        }

        #brandSub, #navCaption {
            color: #8293aa;
            font-size: 8pt;
            font-weight: 700;
            letter-spacing: 1.2px;
        }

        #navCaption {
            margin-top: 8px;
            margin-bottom: 4px;
        }

        QPushButton#navButton,
        QPushButton#navButtonActive {
            text-align: left;
            color: #c1ccdb;
            background: transparent;
            border: 0;
            border-radius: 9px;
            padding: 12px 13px;
            font-weight: 600;
        }

        QPushButton#navButton:hover {
            background: #233952;
            color: white;
        }

        QPushButton#navButtonActive {
            background: #2c5e9e;
            color: white;
        }

        #sidebarFoot {
            color: #8293aa;
            font-size: 8pt;
            padding: 10px 4px;
        }

        #contentArea {
            background: #f3f6fb;
        }

        #topbar {
            background: white;
            border-bottom: 1px solid #e5eaf1;
        }

        #topTitle {
            font-size: 11pt;
            font-weight: 650;
        }

        #storeStatus {
            color: #16835d;
            font-size: 9pt;
            font-weight: 600;
        }

        #storeStatusError {
            color: #bd4b4b;
            font-size: 9pt;
            font-weight: 600;
        }

        #pageTitle {
            font-size: 23pt;
            font-weight: 750;
            color: #14243a;
        }

        #mutedText {
            color: #738198;
        }

        QLabel[error="true"] {
            color: #b33d45;
        }

        #card {
            background: white;
            border: 1px solid #e5eaf1;
            border-radius: 12px;
        }

        #sectionTitle {
            font-size: 11pt;
            font-weight: 700;
            color: #1b2c43;
        }

        #productInfo {
            color: #35465c;
            background: #f6f8fb;
            border-radius: 7px;
            padding: 8px 10px;
        }

        #totalLabel {
            color: #14243a;
            font-weight: 750;
            font-size: 11pt;
        }

        QLineEdit,
        QComboBox,
        QDoubleSpinBox {
            background: white;
            border: 1px solid #d7dfeb;
            border-radius: 7px;
            padding: 7px 10px;
            selection-background-color: #3978bc;
        }

        QLineEdit:focus,
        QComboBox:focus,
        QDoubleSpinBox:focus {
            border: 1px solid #3978bc;
        }

        QPushButton {
            background: #eaf0f7;
            color: #253951;
            border: 1px solid #dce4ee;
            border-radius: 7px;
            padding: 8px 12px;
            font-weight: 600;
        }

        QPushButton:hover {
            background: #dce8f5;
        }

        QPushButton#primaryButton {
            background: #2766a8;
            color: white;
            border: 1px solid #2766a8;
        }

        QPushButton#primaryButton:hover {
            background: #1e568f;
        }

        QPushButton#secondaryButton {
            background: #e9f3ff;
            color: #24609d;
            border: 1px solid #d4e6f8;
        }

        QTableWidget {
            background: white;
            alternate-background-color: #f8fafc;
            border: 1px solid #e5eaf1;
            border-radius: 7px;
            gridline-color: #edf0f5;
        }

        QHeaderView::section {
            background: #f2f5f9;
            color: #52627a;
            border: 0;
            border-bottom: 1px solid #e4e9f0;
            padding: 9px 7px;
            font-weight: 700;
        }

        QTableWidget::item {
            padding: 5px;
        }

        QTabWidget::pane {
            border: 0;
        }

        QScrollBar:vertical {
            background: transparent;
            width: 10px;
            margin: 0;
        }

        QScrollBar::handle:vertical {
            background: #c4cedb;
            border-radius: 5px;
            min-height: 25px;
        }

        QPushButton#logoutButton {
            background: #fff1f1;
            color: #b4232c;
            border: 1px solid #f3cccc;
            border-radius: 7px;
            padding: 8px 16px;
            font-weight: 700;
        }

        QPushButton#logoutButton:hover {
            background: #ffe1e1;
        }
    )");

    // --------------------------------------------------
    // Startup warnings
    // --------------------------------------------------

    if (!productsLoaded)
    {
        const QString reason =
            productFileOpened
                ? "Product.txt is empty or contains malformed product records."
                : "Product.txt could not be opened.";

        QMessageBox::warning(
            this,
            "Inventory unavailable",
            reason + "\nFile:\n" +
                QFileInfo(dataPath).absoluteFilePath());
    }
    else if (!transactionFilesReady)
    {
        QMessageBox::warning(
            this,
            "Data files unavailable",
            "Could not create or open these data files:\n" +
                failedStartupPaths.join("\n"));
    }
}


// --------------------------------------------------
// Show workspace according to authenticated role
// --------------------------------------------------

void MainWindow::showWorkspace(UserRole role)
{
    authenticatedRole = role;

    setProperty(
        "authenticatedRole",
        role == UserRole::Manager ? "manager" : "cashier");

    if (role == UserRole::Manager)
    {
        setWindowTitle("Counterpoint | Manager Workspace");
        mainStack->setCurrentWidget(managerWorkspacePage);
    }
    else
    {
        setWindowTitle("Counterpoint | Cashier Workspace");
        mainStack->setCurrentWidget(workspacePage);
    }
}


// --------------------------------------------------
// Destructor
// --------------------------------------------------

MainWindow::~MainWindow() = default;
