#include "BillDetail.h"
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

BillDetail::BillDetail()
    : billId_("000000000"),
      productAcronym_(""),
      productUnitPriceWithoutTax_(0.0),
      productQuantity_(0.0),
      discountOnBoughtProduct_(0.0) {
}

BillDetail::BillDetail(
    const string& billId,
    const string& productAcronym,
    double productUnitPriceWithoutTax,
    double productQuantity,
    double discountOnBoughtProduct
)
    : billId_(billId),
      productAcronym_(productAcronym),
      productUnitPriceWithoutTax_(productUnitPriceWithoutTax),
      productQuantity_(productQuantity),
      discountOnBoughtProduct_(discountOnBoughtProduct) {
}

const string& BillDetail::getBillId() const { return billId_; }
const string& BillDetail::getProductAcronym() const { return productAcronym_; }
double BillDetail::getProductUnitPriceWithoutTax() const { return productUnitPriceWithoutTax_; }
double BillDetail::getProductQuantity() const { return productQuantity_; }
double BillDetail::getDiscountOnBoughtProduct() const { return discountOnBoughtProduct_; }

void BillDetail::setBillId(const string& value) { billId_ = value; }
void BillDetail::setProductAcronym(const string& value) { productAcronym_ = value; }
void BillDetail::setProductUnitPriceWithoutTax(double value) { productUnitPriceWithoutTax_ = value; }
void BillDetail::setProductQuantity(double value) { productQuantity_ = value; }
void BillDetail::setDiscountOnBoughtProduct(double value) { discountOnBoughtProduct_ = value; }

double BillDetail::getLineSubtotal() const {
    return productUnitPriceWithoutTax_ * productQuantity_;
}

bool BillDetail::hasValidNineDigitBillId() const {
    return billId_.size() == 9 && isAllDigits(billId_);
}

bool BillDetail::isValid() const {
    return hasValidNineDigitBillId()
        && !productAcronym_.empty()
        && isFiniteNonNegative(productUnitPriceWithoutTax_)
        && isFiniteNonNegative(productQuantity_)
        && productQuantity_ > 0.0
        && isFiniteNonNegative(discountOnBoughtProduct_);
}
