
#ifndef EDITAPPROVALSTAB_H
#define EDITAPPROVALSTAB_H

#include <QWidget>

class OrderEditService;
class EditApprovalRegistry;
class OrderFileHandler;
class QTableWidget;
class QLabel;

class EditApprovalsTab : public QWidget
{
    Q_OBJECT

public:
    EditApprovalsTab(OrderEditService& editService,
        EditApprovalRegistry& approvals,
        OrderFileHandler& orderFiles,
        QWidget* parent = nullptr);

public slots:
    void refresh();

private:
    QString selectedOrderId() const;
    void approve();
    void reject();
    void setStatus(const QString& message, bool error = false);

    OrderEditService& editService_;
    EditApprovalRegistry& approvals_;
    OrderFileHandler& orderFiles_;

    QTableWidget* table_ = nullptr;
    QLabel* statusLabel_ = nullptr;
};

#endif
