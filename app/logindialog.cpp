
#include "logindialog.h"
#include "credentialstore.h"

#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QStackedWidget>
#include <QFrame>

LoginDialog::LoginDialog(CredentialStore &store, QWidget *parent)
    : QWidget(parent), store_(store)
{
    setObjectName("loginPage");

    auto *outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(30, 30, 30, 30);
    outerLayout->addStretch();

    auto *card = new QFrame(this);
    card->setObjectName("card");
    card->setMaximumWidth(480);

    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(35, 32, 35, 32);
    cardLayout->setSpacing(15);

    auto *brand = new QLabel("COUNTERPOINT", card);
    brand->setAlignment(Qt::AlignCenter);
    brand->setStyleSheet(
        "font-size: 22pt; font-weight: 800; color: #132238;"
        );

    auto *subtitle = new QLabel("RETAIL POS MANAGEMENT SYSTEM", card);
    subtitle->setAlignment(Qt::AlignCenter);
    subtitle->setObjectName("mutedText");

    pages_ = new QStackedWidget(card);

    message_ = new QLabel(card);
    message_->setWordWrap(true);
    message_->setAlignment(Qt::AlignCenter);

    cardLayout->addWidget(brand);
    cardLayout->addWidget(subtitle);
    cardLayout->addSpacing(12);
    cardLayout->addWidget(pages_);
    cardLayout->addWidget(message_);

    outerLayout->addWidget(card, 0, Qt::AlignHCenter);
    outerLayout->addStretch();

    setupFirstRunPage();
    setupLoginPage();

    if (store_.isConfigured()) {
        pages_->setCurrentIndex(1);
    } else {
        pages_->setCurrentIndex(0);
    }
}

void LoginDialog::setupFirstRunPage()
{
    auto *page = new QWidget(pages_);
    auto *layout = new QVBoxLayout(page);
    layout->setSpacing(12);

    auto *title = new QLabel("Initial Account Setup", page);
    title->setObjectName("sectionTitle");

    auto *description = new QLabel(
        "Create the passwords for the fixed Manager and Cashier accounts.",
        page
        );
    description->setWordWrap(true);
    description->setObjectName("mutedText");

    auto *form = new QFormLayout;

    managerPassword_ = new QLineEdit(page);
    managerPassword_->setEchoMode(QLineEdit::Password);
    managerPassword_->setPlaceholderText("At least 8 characters");

    managerConfirm_ = new QLineEdit(page);
    managerConfirm_->setEchoMode(QLineEdit::Password);
    managerConfirm_->setPlaceholderText("Confirm Manager password");

    cashierPassword_ = new QLineEdit(page);
    cashierPassword_->setEchoMode(QLineEdit::Password);
    cashierPassword_->setPlaceholderText("At least 8 characters");

    cashierConfirm_ = new QLineEdit(page);
    cashierConfirm_->setEchoMode(QLineEdit::Password);
    cashierConfirm_->setPlaceholderText("Confirm Cashier password");

    form->addRow("Manager password:", managerPassword_);
    form->addRow("Confirm Manager:", managerConfirm_);
    form->addRow("Cashier password:", cashierPassword_);
    form->addRow("Confirm Cashier:", cashierConfirm_);

    auto *saveButton = new QPushButton("Save passwords", page);
    saveButton->setObjectName("primaryButton");
    saveButton->setMinimumHeight(42);

    layout->addWidget(title);
    layout->addWidget(description);
    layout->addSpacing(8);
    layout->addLayout(form);
    layout->addSpacing(8);
    layout->addWidget(saveButton);

    connect(saveButton, &QPushButton::clicked,
            this, &LoginDialog::submitFirstRun);

    pages_->addWidget(page);
}

void LoginDialog::setupLoginPage()
{
    auto *page = new QWidget(pages_);
    auto *layout = new QVBoxLayout(page);
    layout->setSpacing(14);

    auto *title = new QLabel("Welcome Back", page);
    title->setObjectName("sectionTitle");

    auto *description = new QLabel(
        "Sign in to access your Counterpoint workspace.",
        page
        );
    description->setObjectName("mutedText");
    description->setWordWrap(true);

    auto *form = new QFormLayout;

    roleCombo_ = new QComboBox(page);
    roleCombo_->addItem("Manager");
    roleCombo_->addItem("Cashier");

    loginPassword_ = new QLineEdit(page);
    loginPassword_->setEchoMode(QLineEdit::Password);
    loginPassword_->setPlaceholderText("Enter your password");

    form->addRow("Account:", roleCombo_);
    form->addRow("Password:", loginPassword_);

    auto *loginButton = new QPushButton("Sign In", page);
    loginButton->setObjectName("primaryButton");
    loginButton->setMinimumHeight(42);

    layout->addWidget(title);
    layout->addWidget(description);
    layout->addSpacing(8);
    layout->addLayout(form);
    layout->addSpacing(8);
    layout->addWidget(loginButton);

    connect(loginButton, &QPushButton::clicked,
            this, &LoginDialog::submitLogin);

    connect(loginPassword_, &QLineEdit::returnPressed,
            this, &LoginDialog::submitLogin);

    pages_->addWidget(page);
}

void LoginDialog::submitFirstRun()
{
    QString error;

    if (!store_.initializePasswords(
            managerPassword_->text(),
            managerConfirm_->text(),
            cashierPassword_->text(),
            cashierConfirm_->text(),
            error)) {
        showMessage(error);
        return;
    }

    managerPassword_->clear();
    managerConfirm_->clear();
    cashierPassword_->clear();
    cashierConfirm_->clear();

    message_->setText(
        "Passwords saved successfully. You can now sign in."
        );
    message_->setProperty("error", false);
    message_->style()->unpolish(message_);
    message_->style()->polish(message_);

    pages_->setCurrentIndex(1);
    loginPassword_->setFocus();
}

void LoginDialog::submitLogin()
{
    UserRole selectedRole =
        (roleCombo_->currentIndex() == 0)
            ? UserRole::Manager
            : UserRole::Cashier;

    if (!store_.authenticate(selectedRole, loginPassword_->text())) {
        loginPassword_->clear();
        showMessage("Incorrect password. Please try again.");
        return;
    }

    loginPassword_->clear();
    message_->clear();

    emit authenticated(selectedRole);
}

void LoginDialog::showMessage(const QString &message, bool error)
{
    message_->setText(message);
    message_->setProperty("error", error);
    message_->style()->unpolish(message_);
    message_->style()->polish(message_);
}
