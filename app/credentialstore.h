#ifndef CREDENTIALSTORE_H
#define CREDENTIALSTORE_H

#include <QString>
#include <QByteArray>

#include "userrole.h"

class CredentialStore
{
public:
    explicit CredentialStore(const QString &filePath);

    bool isConfigured() const;

    bool initializePasswords(
        const QString &managerPassword,
        const QString &managerConfirmation,
        const QString &cashierPassword,
        const QString &cashierConfirmation,
        QString &error
    );

    bool authenticate(UserRole role, const QString &password) const;

    bool changePassword(
        UserRole role,
        const QString &currentPassword,
        const QString &newPassword,
        const QString &confirmation,
        QString &error
        );
private:
    struct PasswordRecord {
        QByteArray salt;
        QByteArray hash;
    };

    static QByteArray hashPassword(
        const QString &password,
        const QByteArray &salt
    );

    static bool validatePassword(const QString &password, QString &error);

    bool loadRecords(PasswordRecord &manager, PasswordRecord &cashier) const;
    bool saveRecords(const PasswordRecord &manager, const PasswordRecord &cashier) const;

    QString path_;
};

#endif