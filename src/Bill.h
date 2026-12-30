#pragma once
#include <string>
#include <vector>


// One product line of a bill, kept in memory for display / printing (not stored in Bill.txt;
// the stored lines live in BillDetail.txt).
struct BillItem {
    std::string barcode;
    std::string productAcronym;
    double unitPriceWithoutTax = 0.0;
    double taxPerUnit = 0.0;
    double discountPerUnit = 0.0;
    double quantity = 0.0;

    double getLineSubtotal() const { return unitPriceWithoutTax * quantity; }
    double getLineTax() const { return taxPerUnit * quantity; }
    double getLineDiscount() const { return discountPerUnit * quantity; }
    double getLinePayable() const { return getLineSubtotal() + getLineTax() - getLineDiscount(); }
};

class Bill {
public:
    Bill();
    Bill(
        const std::string& billId,
        const std::string& customerName,
        const std::string& orderId,
        double totalBillWithoutTax,
        double totalTax,
        double totalApplicableDiscount,
        double totalPayableBill,
        double amountReceived,
        double balanceReturned,
        const std::string& billPaymentStatus,
        double seasonalDiscount,
        double specialDiscount,
        const std::string& billDate,
        const std::string& billTime
        );

    const std::string& getBillId() const;
    const std::string& getCustomerName() const;
    const std::string& getOrderId() const;
    double getTotalBillWithoutTax() const;
    double getTotalTax() const;
    double getTotalApplicableDiscount() const;
    double getTotalPayableBill() const;
    double getAmountReceived() const;
    double getBalanceReturned() const;
    const std::string& getBillPaymentStatus() const;
    double getSeasonalDiscount() const;
    double getSpecialDiscount() const;
    const std::string& getBillDate() const;
    const std::string& getBillTime() const;

    void setBillId(const std::string& value);
    void setCustomerName(const std::string& value);
    void setOrderId(const std::string& value);
    void setTotalBillWithoutTax(double value);
    void setTotalTax(double value);
    void setTotalApplicableDiscount(double value);
    void setTotalPayableBill(double value);
    void setAmountReceived(double value);
    void setBalanceReturned(double value);
    void setBillPaymentStatus(const std::string& value);
    void setSeasonalDiscount(double value);
    void setSpecialDiscount(double value);
    void setBillDate(const std::string& value);
    void setBillTime(const std::string& value);

    // Short names used by the UI (same values as the longer getters above)
    double getTotalWithoutTax() const { return totalBillWithoutTax_; }
    double getTotalDiscount() const { return totalApplicableDiscount_; }
    double getTotalPayable() const { return totalPayableBill_; }
    const std::string& getPaymentStatus() const { return billPaymentStatus_; }

    // Product lines for display / printing. Not part of Bill.txt.
    const std::vector<BillItem>& getItems() const { return items_; }
    void setItems(const std::vector<BillItem>& items) { items_ = items; }

    void recalculateAmounts();
    bool hasValidNineDigitBillId() const;
    bool isValid() const;

private:
    std::string billId_;
    std::string customerName_;
    std::string orderId_;
    double totalBillWithoutTax_;
    double totalTax_;
    double totalApplicableDiscount_;
    double totalPayableBill_;
    double amountReceived_;
    double balanceReturned_;
    std::string billPaymentStatus_;
    double seasonalDiscount_;
    double specialDiscount_;
    std::string billDate_;
    std::string billTime_;
    std::vector<BillItem> items_;
};
