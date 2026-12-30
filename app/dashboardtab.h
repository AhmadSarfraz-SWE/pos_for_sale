#ifndef DASHBOARDTAB_H
#define DASHBOARDTAB_H

#include <QWidget>

class ProductManager;
class CategoryManager;
class QLabel;
class QTableWidget;

class DashboardTab : public QWidget
{
    Q_OBJECT
public:
    DashboardTab(ProductManager &products, CategoryManager &categories, QWidget *parent = nullptr);

public slots:
    void refresh();

private:
    QWidget *makeStatCard(const QString &caption, QLabel *&valueLabel);

    ProductManager &products_;
    CategoryManager &categories_;
    QLabel *productCount_ = nullptr;
    QLabel *categoryCount_ = nullptr;
    QLabel *lowCount_ = nullptr;
    QLabel *outCount_ = nullptr;
    QTableWidget *lowTable_ = nullptr;
};

#endif // DASHBOARDTAB_H
