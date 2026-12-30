#ifndef CATEGORYTAB_H
#define CATEGORYTAB_H

#include <QWidget>

class CategoryManager;
class QLabel;
class QLineEdit;
class QTableWidget;

class CategoryTab : public QWidget
{
    Q_OBJECT
public:
    explicit CategoryTab(CategoryManager &categories, QWidget *parent = nullptr);

public slots:
    void refresh();

private:
    void addCategory();

    CategoryManager &categories_;
    QLineEdit *nameInput_ = nullptr;
    QLineEdit *acronymInput_ = nullptr;
    QLabel *idLabel_ = nullptr;
    QLabel *messageLabel_ = nullptr;
    QTableWidget *table_ = nullptr;
};

#endif // CATEGORYTAB_H
