#ifndef SEASONTAB_H
#define SEASONTAB_H

#include <QWidget>

class SeasonManager;
class QDateEdit;
class QDoubleSpinBox;
class QCheckBox;
class QTableWidget;
class QPushButton;

class SeasonTab : public QWidget
{
    Q_OBJECT

public:
    explicit SeasonTab(SeasonManager& manager, QWidget* parent = nullptr);

    void refresh();

private:
    SeasonManager& manager_;

    QDateEdit* startDateEdit;
    QDateEdit* endDateEdit;
    QDoubleSpinBox* discountSpinBox;
    QCheckBox* activeCheckBox;

    QTableWidget* seasonsTable;

    QPushButton* addButton;
    QPushButton* updateButton;
    QPushButton* activateButton;
    QPushButton* deactivateButton;
    QPushButton* clearButton;

    int selectedSeasonId() const;
    void clearForm();
    void loadSelectedSeason();

private slots:
    void addSeason();
    void updateSeason();
    void activateSeason();
    void deactivateSeason();
};

#endif