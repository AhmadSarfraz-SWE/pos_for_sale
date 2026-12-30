
#include "billdialog.h"

#include "ProductManager.h"

#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextDocument>
#include <QVBoxLayout>
#include <QFrame>
#include <QPrinter>
#include <QPrintDialog>
#include <QAbstractItemView>
#include <QScrollArea>
#include <QSizePolicy>

#include <algorithm>

BillDialog::BillDialog(
    const Bill &bill,
    const Order &order,
    const ProductManager &products,
    QWidget *parent)
    : QDialog(parent),
    bill_(bill),
    order_(order),
    products_(products)
{
    setWindowTitle("Counterpoint - Order Receipt");

    // Compact dialog size. Buttons remain visible at the bottom.
    resize(760, 650);
    setMinimumSize(620, 450);

    setStyleSheet(
        "QDialog {"
        "   background-color: #f1f3f6;"
        "}"
        "QFrame#receiptCard {"
        "   background-color: white;"
        "   border: 1px solid #dce2e9;"
        "   border-radius: 10px;"
        "}"
        "QLabel {"
        "   color: #263445;"
        "   font-size: 10pt;"
        "}"
        "QTableWidget {"
        "   background-color: white;"
        "   alternate-background-color: #f7f9fc;"
        "   border: 1px solid #e1e6ed;"
        "   border-radius: 6px;"
        "   gridline-color: #e5eaf0;"
        "   font-size: 9pt;"
        "}"
        "QHeaderView::section {"
        "   background-color: #edf2f8;"
        "   color: #263d58;"
        "   font-weight: bold;"
        "   padding: 6px;"
        "   border: none;"
        "   border-bottom: 2px solid #d5deea;"
        "}"
        "QPushButton {"
        "   background-color: #edf2f8;"
        "   color: #193653;"
        "   border: 1px solid #d3deea;"
        "   border-radius: 7px;"
        "   padding: 8px 18px;"
        "   font-size: 10pt;"
        "   font-weight: 600;"
        "   min-width: 90px;"
        "}"
        "QPushButton:hover {"
        "   background-color: #dce8f5;"
        "}"
        );

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(8);

    // --------------------------------------------------------
    // Scrollable receipt area
    // --------------------------------------------------------

    auto *scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    auto *receiptCard = new QFrame;
    receiptCard->setObjectName("receiptCard");

    auto *layout = new QVBoxLayout(receiptCard);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(8);

    // --------------------------------------------------------
    // Store heading
    // --------------------------------------------------------

    auto *storeName = new QLabel("COUNTERPOINT", receiptCard);
    storeName->setAlignment(Qt::AlignCenter);
    storeName->setStyleSheet(
        "font-size: 20pt;"
        "font-weight: 800;"
        "letter-spacing: 2px;"
        "color: #173858;"
        );

    auto *storeSubtitle = new QLabel(
        "RETAIL POS  |  CUSTOMER RECEIPT",
        receiptCard);

    storeSubtitle->setAlignment(Qt::AlignCenter);
    storeSubtitle->setStyleSheet(
        "font-size: 8pt;"
        "font-weight: 600;"
        "letter-spacing: 1px;"
        "color: #7b8999;"
        );

    layout->addWidget(storeName);
    layout->addWidget(storeSubtitle);

    auto *separator1 = new QFrame(receiptCard);
    separator1->setFrameShape(QFrame::HLine);
    separator1->setStyleSheet("color: #dce3eb;");
    layout->addWidget(separator1);

    // --------------------------------------------------------
    // Receipt information
    // --------------------------------------------------------

    auto *metadata = new QLabel(
        QString(
            "<b>Bill ID:</b> %1"
            "&nbsp;&nbsp;&nbsp; <b>Order ID:</b> %2<br>"
            "<b>Customer:</b> %3<br>"
            "<b>Date:</b> %4"
            "&nbsp;&nbsp;&nbsp; <b>Time:</b> %5"
            )
            .arg(QString::fromStdString(
                     bill_.getBillId()).toHtmlEscaped())
            .arg(QString::fromStdString(
                     order_.getOrderId()).toHtmlEscaped())
            .arg(QString::fromStdString(
                     bill_.getCustomerName().empty()
                         ? "Walk-in customer"
                         : bill_.getCustomerName()).toHtmlEscaped())
            .arg(QString::fromStdString(
                     bill_.getBillDate()).toHtmlEscaped())
            .arg(QString::fromStdString(
                     bill_.getBillTime()).toHtmlEscaped()),
        receiptCard);

    metadata->setTextFormat(Qt::RichText);
    metadata->setStyleSheet(
        "font-size: 9pt;"
        "color: #34465b;"
        );

    layout->addWidget(metadata);

    // --------------------------------------------------------
    // Products table
    // --------------------------------------------------------

    itemsTable_ = new QTableWidget(0, 6, receiptCard);

    itemsTable_->setHorizontalHeaderLabels({
        "Product",
        "Unit price",
        "Discount / unit",
        "Quantity",
        "Tax",
        "Line total"
    });

    itemsTable_->horizontalHeader()->setSectionResizeMode(
        0, QHeaderView::Stretch);

    for (int col = 1; col < 6; ++col)
    {
        itemsTable_->horizontalHeader()->setSectionResizeMode(
            col, QHeaderView::ResizeToContents);
    }

    itemsTable_->verticalHeader()->setVisible(false);
    itemsTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    itemsTable_->setSelectionMode(QAbstractItemView::NoSelection);
    itemsTable_->setAlternatingRowColors(true);
    itemsTable_->setShowGrid(true);

    // Keep the table compact; its own scrollbar handles many products.
    itemsTable_->setMinimumHeight(130);
    itemsTable_->setMaximumHeight(190);

    for (const auto &item : bill_.getItems())
    {
        const auto product =
            products_.findByBarcode(item.barcode);

        const QString name = product
                                 ? QString::fromStdString(
                                       product->getAcronym() + " · " + product->getName())
                                 : QString::fromStdString(item.productAcronym);

        const int row = itemsTable_->rowCount();
        itemsTable_->insertRow(row);

        const QString cells[] = {
            name,
            QString("PKR %1").arg(
                item.unitPriceWithoutTax, 0, 'f', 2),
            QString("PKR %1").arg(
                item.discountPerUnit, 0, 'f', 2),
            QString::number(item.quantity, 'f', 0),
            QString("PKR %1").arg(
                item.getLineTax(), 0, 'f', 2),
            QString("PKR %1").arg(
                std::max(0.0, item.getLinePayable()), 0, 'f', 2)
        };

        for (int col = 0; col < 6; ++col)
        {
            auto *cell = new QTableWidgetItem(cells[col]);

            if (col > 0)
                cell->setTextAlignment(Qt::AlignCenter);

            itemsTable_->setItem(row, col, cell);
        }

        itemsTable_->setRowHeight(row, 30);
    }

    layout->addWidget(itemsTable_);

    // --------------------------------------------------------
    // Calculate outstanding balance and refund
    // --------------------------------------------------------

    const double totalPayable = bill_.getTotalPayable();
    const double amountReceived = bill_.getAmountReceived();

    const double balanceYetToReceive =
        std::max(0.0, totalPayable - amountReceived);

    const double balanceReturned =
        std::max(0.0, bill_.getBalanceReturned());

    QString paymentStatus;

    if (balanceYetToReceive > 0.005)
    {
        paymentStatus = amountReceived <= 0.005
                            ? "Unpaid"
                            : "Partially paid";
    }
    else if (balanceReturned > 0.005)
    {
        paymentStatus = "Refund due";
    }
    else
    {
        paymentStatus = "Paid";
    }

    // --------------------------------------------------------
    // Totals
    // --------------------------------------------------------

    auto *separator2 = new QFrame(receiptCard);
    separator2->setFrameShape(QFrame::HLine);
    separator2->setStyleSheet("color: #dce3eb;");
    layout->addWidget(separator2);

    const double productDiscount =
        std::max(
            0.0,
            bill_.getTotalDiscount()
                - bill_.getSeasonalDiscount()
                - bill_.getSpecialDiscount());

    QString totalsText = QString(
                             "<table width='100%' cellspacing='3'>"

                             "<tr><td>Subtotal</td>"
                             "<td align='right'>PKR %1</td></tr>"

                             "<tr><td>Total tax</td>"
                             "<td align='right'>PKR %2</td></tr>"

                             "<tr><td>Product discounts</td>"
                             "<td align='right'>PKR %3</td></tr>"

                             "<tr><td>Seasonal discount</td>"
                             "<td align='right'>PKR %4</td></tr>"

                             "<tr><td>Special discount</td>"
                             "<td align='right'>PKR %5</td></tr>"

                             "</table><hr>"

                             "<table width='100%' cellspacing='4'>"

                             "<tr><td><b>Total payable</b></td>"
                             "<td align='right'><b>PKR %6</b></td></tr>"

                             "<tr><td>Amount received</td>"
                             "<td align='right'>PKR %7</td></tr>"

                             "<tr><td><b>Balance yet to receive</b></td>"
                             "<td align='right'>"
                             "<b style='color:#c0392b;'>PKR %8</b>"
                             "</td></tr>"

                             "<tr><td>Balance returned / refund</td>"
                             "<td align='right'>PKR %9</td></tr>"

                             "<tr><td><b>Payment status</b></td>"
                             "<td align='right'><b>%10</b></td></tr>"

                             "</table>"
                             )
                             .arg(bill_.getTotalWithoutTax(), 0, 'f', 2)
                             .arg(bill_.getTotalTax(), 0, 'f', 2)
                             .arg(productDiscount, 0, 'f', 2)
                             .arg(bill_.getSeasonalDiscount(), 0, 'f', 2)
                             .arg(bill_.getSpecialDiscount(), 0, 'f', 2)
                             .arg(totalPayable, 0, 'f', 2)
                             .arg(amountReceived, 0, 'f', 2)
                             .arg(balanceYetToReceive, 0, 'f', 2)
                             .arg(balanceReturned, 0, 'f', 2)
                             .arg(paymentStatus.toHtmlEscaped());

    summaryLabel_ = new QLabel(totalsText, receiptCard);
    summaryLabel_->setTextFormat(Qt::RichText);
    summaryLabel_->setWordWrap(true);
    summaryLabel_->setStyleSheet(
        "font-size: 9pt;"
        "color: #34465b;"
        );

    layout->addWidget(summaryLabel_);

    // --------------------------------------------------------
    // Payment method
    // --------------------------------------------------------

    if (order_.getPaymentMode() != PaymentMode::NotSet)
    {
        QString paymentText =
            "Payment method: " +
            QString::fromStdString(
                toString(order_.getPaymentMode())).toHtmlEscaped();

        if (!order_.getMerchantName().empty())
        {
            paymentText +=
                " (" +
                QString::fromStdString(
                    order_.getMerchantName()).toHtmlEscaped() +
                ")";
        }

        auto *paymentLabel =
            new QLabel(paymentText, receiptCard);

        paymentLabel->setTextFormat(Qt::RichText);
        paymentLabel->setStyleSheet(
            "font-size: 9pt;"
            "color: #718096;"
            );

        layout->addWidget(paymentLabel);
    }

    // --------------------------------------------------------
    // Footer
    // --------------------------------------------------------

    auto *separator3 = new QFrame(receiptCard);
    separator3->setFrameShape(QFrame::HLine);
    separator3->setStyleSheet("color: #dce3eb;");
    layout->addWidget(separator3);

    auto *footer = new QLabel(
        "Thank you for shopping with Counterpoint!<br>"
        "Please visit us again.",
        receiptCard);

    footer->setAlignment(Qt::AlignCenter);
    footer->setTextFormat(Qt::RichText);
    footer->setStyleSheet(
        "font-size: 9pt;"
        "font-weight: 600;"
        "color: #718096;"
        "padding: 3px;"
        );

    layout->addWidget(footer);

    // Put the full receipt inside the scroll area.
    scrollArea->setWidget(receiptCard);
    mainLayout->addWidget(scrollArea, 1);

    // --------------------------------------------------------
    // Print and close buttons - always visible
    // --------------------------------------------------------

    auto *buttons = new QDialogButtonBox(this);

    auto *printButton =
        buttons->addButton(
            "Print Receipt",
            QDialogButtonBox::ActionRole);

    auto *closeButton =
        buttons->addButton(
            "Close",
            QDialogButtonBox::RejectRole);

    printButton->setMinimumHeight(38);
    closeButton->setMinimumHeight(38);

    mainLayout->addWidget(buttons);

    connect(
        printButton,
        &QPushButton::clicked,
        this,
        &BillDialog::printBill);

    connect(
        closeButton,
        &QPushButton::clicked,
        this,
        &QDialog::reject);
}


// ------------------------------------------------------------
// Printable receipt
// ------------------------------------------------------------

QString BillDialog::printableText() const
{
    const double totalPayable =
        bill_.getTotalPayable();

    const double amountReceived =
        bill_.getAmountReceived();

    const double balanceYetToReceive =
        std::max(0.0, totalPayable - amountReceived);

    const double balanceReturned =
        std::max(0.0, bill_.getBalanceReturned());

    QString paymentStatus;

    if (balanceYetToReceive > 0.005)
    {
        paymentStatus = amountReceived <= 0.005
                            ? "Unpaid"
                            : "Partially paid";
    }
    else if (balanceReturned > 0.005)
    {
        paymentStatus = "Refund due";
    }
    else
    {
        paymentStatus = "Paid";
    }

    const double productDiscount =
        std::max(
            0.0,
            bill_.getTotalDiscount()
                - bill_.getSeasonalDiscount()
                - bill_.getSpecialDiscount());

    QString text = QString(
                       "<html><body>"
                       "<h1 align='center'>COUNTERPOINT</h1>"
                       "<p align='center'>RETAIL POS | CUSTOMER RECEIPT</p>"
                       "<hr>"
                       "<p>"
                       "<b>Bill ID:</b> %1<br>"
                       "<b>Order ID:</b> %2<br>"
                       "<b>Customer:</b> %3<br>"
                       "<b>Date:</b> %4<br>"
                       "<b>Time:</b> %5"
                       "</p>"

                       "<table border='1' cellspacing='0' cellpadding='6' width='100%'>"
                       "<tr>"
                       "<th>Product</th>"
                       "<th>Unit price</th>"
                       "<th>Discount</th>"
                       "<th>Qty</th>"
                       "<th>Tax</th>"
                       "<th>Line total</th>"
                       "</tr>"
                       )
                       .arg(QString::fromStdString(
                                bill_.getBillId()).toHtmlEscaped())
                       .arg(QString::fromStdString(
                                order_.getOrderId()).toHtmlEscaped())
                       .arg(QString::fromStdString(
                                bill_.getCustomerName().empty()
                                    ? "Walk-in customer"
                                    : bill_.getCustomerName()).toHtmlEscaped())
                       .arg(QString::fromStdString(
                                bill_.getBillDate()).toHtmlEscaped())
                       .arg(QString::fromStdString(
                                bill_.getBillTime()).toHtmlEscaped());

    for (const auto &item : bill_.getItems())
    {
        const auto product =
            products_.findByBarcode(item.barcode);

        const QString name = product
                                 ? QString::fromStdString(product->getName())
                                 : QString::fromStdString(item.productAcronym);

        text += QString(
                    "<tr>"
                    "<td>%1</td>"
                    "<td>PKR %2</td>"
                    "<td>PKR %3</td>"
                    "<td>%4</td>"
                    "<td>PKR %5</td>"
                    "<td>PKR %6</td>"
                    "</tr>"
                    )
                    .arg(name.toHtmlEscaped())
                    .arg(item.unitPriceWithoutTax, 0, 'f', 2)
                    .arg(item.discountPerUnit, 0, 'f', 2)
                    .arg(item.quantity, 0, 'f', 0)
                    .arg(item.getLineTax(), 0, 'f', 2)
                    .arg(std::max(0.0, item.getLinePayable()), 0, 'f', 2);
    }

    text += QString(
                "</table>"

                "<p>"
                "Subtotal: PKR %1<br>"
                "Total tax: PKR %2<br>"
                "Product discounts: PKR %3<br>"
                "Seasonal discount: PKR %4<br>"
                "Special discount: PKR %5<br>"
                "<hr>"
                "<b>Total payable: PKR %6</b><br>"
                "Amount received: PKR %7<br>"
                "<b>Balance yet to receive: PKR %8</b><br>"
                "Balance returned / refund: PKR %9<br>"
                "Payment status: %10"
                "</p>"
                )
                .arg(bill_.getTotalWithoutTax(), 0, 'f', 2)
                .arg(bill_.getTotalTax(), 0, 'f', 2)
                .arg(productDiscount, 0, 'f', 2)
                .arg(bill_.getSeasonalDiscount(), 0, 'f', 2)
                .arg(bill_.getSpecialDiscount(), 0, 'f', 2)
                .arg(totalPayable, 0, 'f', 2)
                .arg(amountReceived, 0, 'f', 2)
                .arg(balanceYetToReceive, 0, 'f', 2)
                .arg(balanceReturned, 0, 'f', 2)
                .arg(paymentStatus.toHtmlEscaped());

    if (order_.getPaymentMode() != PaymentMode::NotSet)
    {
        text += QString("<p>Payment method: %1")
        .arg(QString::fromStdString(
                 toString(order_.getPaymentMode())).toHtmlEscaped());

        if (!order_.getMerchantName().empty())
        {
            text += " (" +
                    QString::fromStdString(
                        order_.getMerchantName()).toHtmlEscaped() +
                    ")";
        }

        text += "</p>";
    }

    text +=
        "<hr>"
        "<p align='center'>"
        "Thank you for shopping with Counterpoint!<br>"
        "Please visit us again."
        "</p>"
        "</body></html>";

    return text;
}


// ------------------------------------------------------------
// Print receipt
// ------------------------------------------------------------

void BillDialog::printBill()
{
    QPrinter printer(QPrinter::HighResolution);

    QPrintDialog dialog(&printer, this);

    if (dialog.exec() != QDialog::Accepted)
        return;

    QTextDocument document;
    document.setHtml(printableText());
    document.print(&printer);
}
