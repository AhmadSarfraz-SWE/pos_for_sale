#include "Bill.h"
#include <algorithm>
#include <cctype>
#include <cmath>

using namespace std;

namespace {
    bool isAllDigits(const string& text) {
        if (text.empty()) {
            return false;
        }
        for (size_t i = 0; i < text.size(); ++i) {
            if (!isdigit(static_cast<unsigned char>(text[i]))) {
                return false;
            }
        }
        return true;
    }

    bool isFiniteNonNegative(double value) {
        return isfinite(value) && value >= 0.0;
    }
} // namespace

Bill::Bill()
    : billId_("000000000"),
      customerName_("Walk-in Customer"),
      orderId_(""),
      totalBillWithoutTax_(0.0),
      totalTax_(0.0),
      totalApplicableDiscount_(0.0),
      totalPayableBill_(0.0),
      amountReceived_(0.0),
      balanceReturned_(0.0),
      billPaymentStatus_("Unpaid"),
      seasonalDiscount_(0.0),
      specialDiscount_(0.0),
      billDate_(""),
      billTime_("") {
}

Bill::Bill(
    const string& billId,
    const string& customerName,
    const string& orderId,
    double totalBillWithoutTax,
    double totalTax,
    double totalApplicableDiscount,
    double totalPayableBill,
    double amountReceived,
    double balanceReturned,
    const string& billPaymentStatus,
    double seasonalDiscount,
    double specialDiscount,
    const string& billDate,
    const string& billTime
)
    : billId_(billId),
      customerName_(customerName),
      orderId_(orderId),
      totalBillWithoutTax_(totalBillWithoutTax),
      totalTax_(totalTax),
      totalApplicableDiscount_(totalApplicableDiscount),
      totalPayableBill_(totalPayableBill),
      amountReceived_(amountReceived),
      balanceReturned_(balanceReturned),
      billPaymentStatus_(billPaymentStatus),
      seasonalDiscount_(seasonalDiscount),
      specialDiscount_(specialDiscount),
      billDate_(billDate),
      billTime_(billTime) {
}

const string& Bill::getBillId() const {
    return billId_;
}

const string& Bill::getCustomerName() const {
    return customerName_;
}

const string& Bill::getOrderId() const {
    return orderId_;
}

double Bill::getTotalBillWithoutTax() const {
    return totalBillWithoutTax_;
}

double Bill::getTotalTax() const {
    return totalTax_;
}

double Bill::getTotalApplicableDiscount() const {
    return totalApplicableDiscount_;
}

double Bill::getTotalPayableBill() const {
    return totalPayableBill_;
}

double Bill::getAmountReceived() const {
    return amountReceived_;
}

double Bill::getBalanceReturned() const {
    return balanceReturned_;
}

const string& Bill::getBillPaymentStatus() const {
    return billPaymentStatus_;
}

double Bill::getSeasonalDiscount() const {
    return seasonalDiscount_;
}

double Bill::getSpecialDiscount() const {
    return specialDiscount_;
}

const string& Bill::getBillDate() const {
    return billDate_;
}

const string& Bill::getBillTime() const {
    return billTime_;
}

void Bill::setBillId(const string& value) {
    billId_ = value;
}

void Bill::setCustomerName(const string& value) {
    customerName_ = value;
}

void Bill::setOrderId(const string& value) {
    orderId_ = value;
}

void Bill::setTotalBillWithoutTax(double value) {
    totalBillWithoutTax_ = value;
}

void Bill::setTotalTax(double value) {
    totalTax_ = value;
}

void Bill::setTotalApplicableDiscount(double value) {
    totalApplicableDiscount_ = value;
}

void Bill::setTotalPayableBill(double value) {
    totalPayableBill_ = value;
}

void Bill::setAmountReceived(double value) {
    amountReceived_ = value;
}

void Bill::setBalanceReturned(double value) {
    balanceReturned_ = value;
}

void Bill::setBillPaymentStatus(const string& value) {
    billPaymentStatus_ = value;
}

void Bill::setSeasonalDiscount(double value) {
    seasonalDiscount_ = value;
}

void Bill::setSpecialDiscount(double value) {
    specialDiscount_ = value;
}

void Bill::setBillDate(const string& value) {
    billDate_ = value;
}

void Bill::setBillTime(const string& value) {
    billTime_ = value;
}

void Bill::recalculateAmounts() {
    if (totalApplicableDiscount_ <= 0.0 && (seasonalDiscount_ > 0.0 || specialDiscount_ > 0.0)) {
        totalApplicableDiscount_ = seasonalDiscount_ + specialDiscount_;
    }
    double gross = totalBillWithoutTax_ + totalTax_ - totalApplicableDiscount_;
    totalPayableBill_ = max(0.0, gross);
    balanceReturned_ = max(0.0, amountReceived_ - totalPayableBill_);
}

bool Bill::hasValidNineDigitBillId() const {
    return billId_.size() == 9 && isAllDigits(billId_);
}

bool Bill::isValid() const {
    if (!hasValidNineDigitBillId()) {
        return false;
    }
    if (orderId_.empty() || billPaymentStatus_.empty()) {
        return false;
    }
    return isFiniteNonNegative(totalBillWithoutTax_)
        && isFiniteNonNegative(totalTax_)
        && isFiniteNonNegative(totalApplicableDiscount_)
        && isFiniteNonNegative(totalPayableBill_)
        && isFiniteNonNegative(amountReceived_)
        && isFiniteNonNegative(balanceReturned_)
        && isFiniteNonNegative(seasonalDiscount_)
        && isFiniteNonNegative(specialDiscount_);
}
