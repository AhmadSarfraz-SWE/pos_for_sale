#include "SeasonTab.h"

#include "SeasonManager.h"
#include "Season.h"
#include <QAbstractItemView>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QPushButton>
#include <QLabel>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QHeaderView>
#include <QGroupBox>
#include <QDate>

SeasonTab::SeasonTab(SeasonManager& manager, QWidget* parent)
    : QWidget(parent),
    manager_(manager)
{
    auto* mainLayout = new QVBoxLayout(this);

    auto* formGroup = new QGroupBox("Season Configuration", this);
    auto* formLayout = new QFormLayout(formGroup);

    startDateEdit = new QDateEdit(QDate::currentDate(), this);
    startDateEdit->setCalendarPopup(true);
    startDateEdit->setDisplayFormat("yyyy-MM-dd");

    endDateEdit = new QDateEdit(QDate::currentDate().addDays(30), this);
    endDateEdit->setCalendarPopup(true);
    endDateEdit->setDisplayFormat("yyyy-MM-dd");

    discountSpinBox = new QDoubleSpinBox(this);
    discountSpinBox->setRange(0.01, 100.00);
    discountSpinBox->setDecimals(2);
    discountSpinBox->setSuffix("%");

    activeCheckBox = new QCheckBox("Activate immediately", this);
    activeCheckBox->setChecked(true);

    formLayout->addRow("Start date:", startDateEdit);
    formLayout->addRow("End date:", endDateEdit);
    formLayout->addRow("Discount percentage:", discountSpinBox);
    formLayout->addRow("", activeCheckBox);

    mainLayout->addWidget(formGroup);

    auto* buttonLayout = new QHBoxLayout();

    addButton = new QPushButton("Add Season", this);
    updateButton = new QPushButton("Update Selected", this);
    activateButton = new QPushButton("Activate", this);
    deactivateButton = new QPushButton("Deactivate", this);
    clearButton = new QPushButton("Clear Form", this);

    buttonLayout->addWidget(addButton);
    buttonLayout->addWidget(updateButton);
    buttonLayout->addWidget(activateButton);
    buttonLayout->addWidget(deactivateButton);
    buttonLayout->addWidget(clearButton);

    mainLayout->addLayout(buttonLayout);

    seasonsTable = new QTableWidget(this);
    seasonsTable->setColumnCount(5);
    seasonsTable->setHorizontalHeaderLabels({
        "ID",
        "Start Date",
        "End Date",
        "Discount",
        "Status"
        });

    seasonsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    seasonsTable->setSelectionMode(QAbstractItemView::SingleSelection);
    seasonsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    seasonsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    mainLayout->addWidget(new QLabel("Saved Seasons", this));
    mainLayout->addWidget(seasonsTable);

    connect(addButton, &QPushButton::clicked,
        this, &SeasonTab::addSeason);

    connect(updateButton, &QPushButton::clicked,
        this, &SeasonTab::updateSeason);

    connect(activateButton, &QPushButton::clicked,
        this, &SeasonTab::activateSeason);

    connect(deactivateButton, &QPushButton::clicked,
        this, &SeasonTab::deactivateSeason);

    connect(clearButton, &QPushButton::clicked,
        this, &SeasonTab::clearForm);

    connect(seasonsTable, &QTableWidget::cellClicked,
        this, [this](int row, int) {
            seasonsTable->selectRow(row);
            loadSelectedSeason();
        });

    refresh();
}

void SeasonTab::refresh()
{
    seasonsTable->setRowCount(0);

    const auto& seasons = manager_.getAllSeasons();

    for (const Season& season : seasons)
    {
        int row = seasonsTable->rowCount();
        seasonsTable->insertRow(row);

        auto* idItem = new QTableWidgetItem(
            QString::number(season.getId()));

        idItem->setData(Qt::UserRole, season.getId());

        seasonsTable->setItem(row, 0, idItem);

        seasonsTable->setItem(
            row, 1,
            new QTableWidgetItem(
                QString::fromStdString(season.getStartDate())));

        seasonsTable->setItem(
            row, 2,
            new QTableWidgetItem(
                QString::fromStdString(season.getEndDate())));

        seasonsTable->setItem(
            row, 3,
            new QTableWidgetItem(
                QString::number(season.getDiscountPercentage(), 'f', 2) + "%"));

        seasonsTable->setItem(
            row, 4,
            new QTableWidgetItem(
                season.isActive() ? "Active" : "Inactive"));
    }
}

int SeasonTab::selectedSeasonId() const
{
    int row = seasonsTable->currentRow();

    if (row < 0)
        return -1;

    QTableWidgetItem* item = seasonsTable->item(row, 0);

    if (!item)
        return -1;

    return item->data(Qt::UserRole).toInt();
}

void SeasonTab::clearForm()
{
    startDateEdit->setDate(QDate::currentDate());
    endDateEdit->setDate(QDate::currentDate().addDays(30));
    discountSpinBox->setValue(0.0);
    activeCheckBox->setChecked(true);

    seasonsTable->clearSelection();
}

void SeasonTab::loadSelectedSeason()
{
    int id = selectedSeasonId();

    if (id < 0)
        return;

    auto season = manager_.findSeasonById(id);

    if (!season.has_value())
        return;

    startDateEdit->setDate(
        QDate::fromString(
            QString::fromStdString(season->getStartDate()),
            "yyyy-MM-dd"));

    endDateEdit->setDate(
        QDate::fromString(
            QString::fromStdString(season->getEndDate()),
            "yyyy-MM-dd"));

    discountSpinBox->setValue(season->getDiscountPercentage());
    activeCheckBox->setChecked(season->isActive());
}

void SeasonTab::addSeason()
{
    QString startDate = startDateEdit->date().toString("yyyy-MM-dd");
    QString endDate = endDateEdit->date().toString("yyyy-MM-dd");

    Season createdSeason;
    std::string error;

    bool success = manager_.addSeason(
        startDate.toStdString(),
        endDate.toStdString(),
        discountSpinBox->value(),
        activeCheckBox->isChecked(),
        createdSeason,
        error);

    if (!success)
    {
        QMessageBox::warning(
            this,
            "Unable to Add Season",
            QString::fromStdString(error));
        return;
    }

    QMessageBox::information(
        this,
        "Success",
        "Season added successfully.");

    refresh();
    clearForm();
}

void SeasonTab::updateSeason()
{
    int id = selectedSeasonId();

    if (id < 0)
    {
        QMessageBox::warning(
            this,
            "Select Season",
            "Please select a season from the table first.");
        return;
    }

    QString startDate = startDateEdit->date().toString("yyyy-MM-dd");
    QString endDate = endDateEdit->date().toString("yyyy-MM-dd");

    std::string error;

    bool success = manager_.updateSeason(
        id,
        startDate.toStdString(),
        endDate.toStdString(),
        discountSpinBox->value(),
        error);

    if (!success)
    {
        QMessageBox::warning(
            this,
            "Unable to Update Season",
            QString::fromStdString(error));
        return;
    }

    // Apply the selected active/inactive state after updating.
    bool currentlyActive = false;
    auto updatedSeason = manager_.findSeasonById(id);

    if (updatedSeason.has_value())
        currentlyActive = updatedSeason->isActive();

    if (activeCheckBox->isChecked() && !currentlyActive)
    {
        if (!manager_.setSeasonActive(id, error))
        {
            QMessageBox::warning(
                this,
                "Season Updated",
                "Season details were updated, but activation failed:\n" +
                QString::fromStdString(error));
        }
    }
    else if (!activeCheckBox->isChecked() && currentlyActive)
    {
        if (!manager_.setSeasonInactive(id, error))
        {
            QMessageBox::warning(
                this,
                "Season Updated",
                "Season details were updated, but deactivation failed:\n" +
                QString::fromStdString(error));
        }
    }

    refresh();

    QMessageBox::information(
        this,
        "Success",
        "Season updated successfully.");
}

void SeasonTab::activateSeason()
{
    int id = selectedSeasonId();

    if (id < 0)
    {
        QMessageBox::warning(
            this,
            "Select Season",
            "Please select a season first.");
        return;
    }

    std::string error;

    if (!manager_.setSeasonActive(id, error))
    {
        QMessageBox::warning(
            this,
            "Unable to Activate",
            QString::fromStdString(error));
        return;
    }

    refresh();

    QMessageBox::information(
        this,
        "Success",
        "Season activated successfully.");
}

void SeasonTab::deactivateSeason()
{
    int id = selectedSeasonId();

    if (id < 0)
    {
        QMessageBox::warning(
            this,
            "Select Season",
            "Please select a season first.");
        return;
    }

    std::string error;

    if (!manager_.setSeasonInactive(id, error))
    {
        QMessageBox::warning(
            this,
            "Unable to Deactivate",
            QString::fromStdString(error));
        return;
    }

    refresh();

    QMessageBox::information(
        this,
        "Success",
        "Season deactivated successfully.");
}