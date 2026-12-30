#include "credentialstore.h"

#include <QCryptographicHash>
#include <QFile>
#include <QRandomGenerator>
#include <QTextStream>
#include <QDir>
#include <QFileInfo>

namespace {
constexpr int ITERATIONS = 210000;
constexpr int SALT_SIZE = 16;
constexpr int MIN_PASSWORD_LENGTH = 8;
}

CredentialStore::CredentialStore(const QString &filePath)
    : path_(filePath)
{
}

QByteArray CredentialStore::hashPassword(
    const QString &password,
    const QByteArray &salt)
{
    QByteArray result = salt + password.toUtf8();

    for (int i = 0; i < ITERATIONS; ++i) {
        result = QCryptographicHash::hash(
            result + salt,
            QCryptographicHash::Sha256
        );
    }

    return result;
}

bool CredentialStore::validatePassword(
    const QString &password,
    QString &error)
{
    if (password.length() < MIN_PASSWORD_LENGTH) {
        error = "Password must contain at least 8 characters.";
        return false;
    }

    return true;
}

bool CredentialStore::isConfigured() const
{
    PasswordRecord manager, cashier;
    return loadRecords(manager, cashier);
}

bool CredentialStore::loadRecords(
    PasswordRecord &manager,
    PasswordRecord &cashier) const
{
    QFile file(path_);

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    QTextStream in(&file);

    bool foundManager = false;
    bool foundCashier = false;

    while (!in.atEnd()) {
        QStringList parts = in.readLine().split('#');

        if (parts.size() != 3)
            continue;

        PasswordRecord record;
        record.salt = QByteArray::fromHex(parts[1].toUtf8());
        record.hash = QByteArray::fromHex(parts[2].toUtf8());

        if (parts[0] == "manager") {
            manager = record;
            foundManager = true;
        }
        else if (parts[0] == "cashier") {
            cashier = record;
            foundCashier = true;
        }
    }

    return foundManager && foundCashier;
}

bool CredentialStore::saveRecords(
    const PasswordRecord &manager,
    const PasswordRecord &cashier) const
{
    QFileInfo info(path_);

    if (!QDir().mkpath(info.absolutePath()))
        return false;

    QFile file(path_);

    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;

    QTextStream out(&file);

    out << "manager#" << manager.salt.toHex()
        << "#" << manager.hash.toHex() << '\n';

    out << "cashier#" << cashier.salt.toHex()
        << "#" << cashier.hash.toHex() << '\n';

    return true;
}

bool CredentialStore::initializePasswords(
    const QString &managerPassword,
    const QString &managerConfirmation,
    const QString &cashierPassword,
    const QString &cashierConfirmation,
    QString &error)
{
    if (isConfigured()) {
        error = "Passwords have already been configured.";
        return false;
    }

    if (!validatePassword(managerPassword, error))
        return false;

    if (!validatePassword(cashierPassword, error))
        return false;

    if (managerPassword != managerConfirmation) {
        error = "Manager passwords do not match.";
        return false;
    }

    if (cashierPassword != cashierConfirmation) {
        error = "Cashier passwords do not match.";
        return false;
    }

    PasswordRecord manager, cashier;

    manager.salt = QByteArray(SALT_SIZE, 0);
    cashier.salt = QByteArray(SALT_SIZE, 0);

    for (int i = 0; i < SALT_SIZE; ++i) {
        manager.salt[i] =
            static_cast<char>(QRandomGenerator::system()->bounded(256));

        cashier.salt[i] =
            static_cast<char>(QRandomGenerator::system()->bounded(256));
    }

    manager.hash = hashPassword(managerPassword, manager.salt);
    cashier.hash = hashPassword(cashierPassword, cashier.salt);

    if (!saveRecords(manager, cashier)) {
        error = "Could not save password configuration.";
        return false;
    }

    return true;
}

bool CredentialStore::authenticate(
    UserRole role,
    const QString &password) const
{
    PasswordRecord manager, cashier;

    if (!loadRecords(manager, cashier))
        return false;

    const PasswordRecord &record =
        (role == UserRole::Manager) ? manager : cashier;

    const QByteArray enteredHash = hashPassword(password, record.salt);

    return enteredHash == record.hash;
}

bool CredentialStore::changePassword(
    UserRole role,
    const QString &currentPassword,
    const QString &newPassword,
    const QString &confirmation,
    QString &error)
{
    PasswordRecord manager, cashier;

    if (!loadRecords(manager, cashier)) {
        error = "Password configuration could not be loaded.";
        return false;
    }

    PasswordRecord &record =
        (role == UserRole::Manager) ? manager : cashier;

    if (hashPassword(currentPassword, record.salt) != record.hash) {
        error = "Current password is incorrect.";
        return false;
    }

    if (!validatePassword(newPassword, error))
        return false;

    if (newPassword != confirmation) {
        error = "New passwords do not match.";
        return false;
    }

    if (newPassword == currentPassword) {
        error = "New password must be different from current password.";
        return false;
    }

    record.salt = QByteArray(SALT_SIZE, 0);

    for (int i = 0; i < SALT_SIZE; ++i) {
        record.salt[i] =
            static_cast<char>(
                QRandomGenerator::system()->bounded(256)
                );
    }

    record.hash = hashPassword(newPassword, record.salt);

    if (!saveRecords(manager, cashier)) {
        error = "Could not save the new password.";
        return false;
    }

    return true;
}