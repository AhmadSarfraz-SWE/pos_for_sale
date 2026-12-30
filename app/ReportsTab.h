#ifndef REPORTSTAB_H
#define REPORTSTAB_H

#include <QWidget>

class ReportManager;
class QComboBox;
class QDateEdit;
class QTableWidget;
class QLabel;
class QPushButton;

class ReportsTab : public QWidget
{
    Q_OBJECT

public:
    explicit ReportsTab(ReportManager& manager, QWidget* parent = nullptr);

    void refresh();

private:
    ReportManager& manager_;

    QComboBox* reportTypeCombo;
    QComboBox* periodCombo;

    QDateEdit* referenceDateEdit;
    QDateEdit* fromDateEdit;
    QDateEdit* toDateEdit;

    QLabel* summaryLabel;
    QLabel* dateRangeLabel;

    QTableWidget* reportTable;
    QPushButton* generateButton;

    void updateControls();
    void showOrderReport(bool incomplete);
    void showCashSalesReport();
    void showAllSalesReport(bool customRange);
    void showTopSoldProducts();
    void showTopRemainingProducts();

private slots:
    void generateReport();
};

#endif