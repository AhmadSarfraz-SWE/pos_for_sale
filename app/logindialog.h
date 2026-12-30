
#ifndef LOGINDIALOG_H
#define LOGINDIALOG_H

#include <QWidget>
#include "userrole.h"

class CredentialStore;
class QLineEdit;
class QLabel;
class QComboBox;
class QStackedWidget;

class LoginDialog : public QWidget
{
    Q_OBJECT

public:
    explicit LoginDialog(CredentialStore &store, QWidget *parent = nullptr);

signals:
    void authenticated(UserRole role);

private:
    void setupFirstRunPage();
    void setupLoginPage();
    void submitFirstRun();
    void submitLogin();
    void showMessage(const QString &message, bool error = true);

    CredentialStore &store_;

    QStackedWidget *pages_ = nullptr;

    QLineEdit *managerPassword_ = nullptr;
    QLineEdit *managerConfirm_ = nullptr;
    QLineEdit *cashierPassword_ = nullptr;
    QLineEdit *cashierConfirm_ = nullptr;

    QLineEdit *loginPassword_ = nullptr;
    QComboBox *roleCombo_ = nullptr;

    QLabel *message_ = nullptr;
};

#endif
