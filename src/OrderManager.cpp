#include "OrderManager.h"
#include <cmath>
#include <cstdio>
#include <utility>
#include "OrderTime.h"

OrderManager::OrderManager(const IProductCatalog& catalog, OrderIdGenerator idGenerator, Clock clock)
    : catalog_(catalog), idGenerator_(std::move(idGenerator)), clock_(std::move(clock)) {}

OrderResult OrderManager::createOrder(const std::string& customerName, const std::string& customerContact) {
    if (isEditing()) return OrderResult::OrderAlreadyActive;
    // An untouched empty order may be replaced; one with items must be dealt with first.
    if (current_ && !current_->getItems().empty()) return OrderResult::OrderAlreadyActive;

    std::tm tm = localTime(clock_());
    char date[48], time[48];
    std::snprintf(date, sizeof date, "%02d-%02d-%04d", tm.tm_mday, tm.tm_mon + 1, tm.tm_year + 1900);
    std::snprintf(time, sizeof time, "%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);

    current_.emplace(idGenerator_.generate(tm.tm_mday), date, time, customerName, customerContact);
    return OrderResult::Success;
}

OrderResult OrderManager::validateQuantity(const ProductInfo& product, double quantity) const {
    if (!(quantity > 0.0)) return OrderResult::InvalidQuantity;
    // "count" products can only be sold in whole units
    if (!product.soldByWeight && std::fabs(quantity - std::round(quantity)) > 1e-9)
        return OrderResult::InvalidQuantity;
    return OrderResult::Success;
}

double OrderManager::alreadyDeducted(int productId) const {
    if (!editOriginal_ || editOriginal_->getOrderStatus() != OrderStatus::Paid) return 0.0;
    return editOriginal_->getItemQuantity(productId);
}

OrderResult OrderManager::addProductToOrder(const std::string& barcode, double quantity) {
    if (!hasActiveOrder()) return OrderResult::NoActiveOrder;
    if (!current_->isEditable()) return OrderResult::OrderNotEditable;

    auto product = catalog_.findByBarcode(barcode);
    if (!product) return OrderResult::ProductNotFound;

    OrderResult valid = validateQuantity(*product, quantity);
    if (valid != OrderResult::Success) return valid;

    // Only the part not already deducted for this (paid) order needs to be in stock.
    double combined = current_->getItemQuantity(product->id) + quantity;
    double needed = combined - alreadyDeducted(product->id);
    if (needed > 1e-9 && !catalog_.checkStock(product->barcode, needed)) return OrderResult::InsufficientStock;

    current_->addItem(OrderItem(product->id, product->barcode, quantity));
    return OrderResult::Success;
}

OrderResult OrderManager::removeProductFromOrder(const std::string& barcode) {
    if (!hasActiveOrder()) return OrderResult::NoActiveOrder;
    if (!current_->isEditable()) return OrderResult::OrderNotEditable;

    auto product = catalog_.findByBarcode(barcode);
    if (!product) return OrderResult::ProductNotFound;
    return current_->removeItem(product->id) ? OrderResult::Success : OrderResult::ItemNotInOrder;
}

OrderResult OrderManager::updateProductQuantity(const std::string& barcode, double quantity) {
    if (!hasActiveOrder()) return OrderResult::NoActiveOrder;
    if (!current_->isEditable()) return OrderResult::OrderNotEditable;

    auto product = catalog_.findByBarcode(barcode);
    if (!product) return OrderResult::ProductNotFound;
    if (!current_->findItem(product->id)) return OrderResult::ItemNotInOrder;

    OrderResult valid = validateQuantity(*product, quantity);
    if (valid != OrderResult::Success) return valid;
    double needed = quantity - alreadyDeducted(product->id);
    if (needed > 1e-9 && !catalog_.checkStock(product->barcode, needed)) return OrderResult::InsufficientStock;

    current_->updateItemQuantity(product->id, quantity);
    return OrderResult::Success;
}

double OrderManager::calculateOrderSubtotal() const {
    if (!current_) return 0.0;
    double subtotal = 0.0;
    for (const OrderItem& item : current_->getItems())
        if (auto product = catalog_.findByBarcode(item.getBarcode()))
            subtotal += product->unitPrice * item.getQuantity();
    return subtotal;
}

OrderResult OrderManager::placeOrder() {
    if (isEditing()) return OrderResult::EditSessionActive;
    if (!hasActiveOrder()) return OrderResult::NoActiveOrder;
    if (!current_->isEditable()) return OrderResult::OrderNotEditable;
    if (current_->getItems().empty()) return OrderResult::EmptyOrder;
    current_->lock();
    return OrderResult::Success;
}

std::optional<Order> OrderManager::completePayment(double amount, PaymentMode mode, const std::string& merchant) {
    if (isEditing() || !current_ || !current_->isLocked()) return std::nullopt;   // must be placed first

    const std::tm paidAt = localTime(clock_());
    char paymentDate[48];
    std::snprintf(paymentDate, sizeof paymentDate, "%02d-%02d-%04d",
                  paidAt.tm_mday, paidAt.tm_mon + 1, paidAt.tm_year + 1900);
    current_->setPayment(amount, mode, merchant);
    current_->setPaymentDate(paymentDate);
    current_->setOrderStatus(OrderStatus::Paid);
    Order done = std::move(*current_);
    current_.reset();
    return done;
}

OrderResult OrderManager::holdOrder() {
    if (isEditing()) return OrderResult::EditSessionActive;
    if (!hasActiveOrder()) return OrderResult::NoActiveOrder;
    if (!current_->isEditable()) return OrderResult::OrderNotEditable;
    if (current_->getItems().empty()) return OrderResult::EmptyOrder;

    current_->setOrderStatus(OrderStatus::OnHold);
    std::string id = current_->getOrderId();
    held_.emplace(id, std::move(*current_));
    current_.reset();
    return OrderResult::Success;
}

OrderResult OrderManager::resumeOrder(const std::string& orderId) {
    if (isEditing()) return OrderResult::EditSessionActive;
    auto it = held_.find(orderId);
    if (it == held_.end()) return OrderResult::HeldOrderNotFound;
    if (current_ && !current_->getItems().empty()) return OrderResult::OrderAlreadyActive;

    it->second.setOrderStatus(OrderStatus::InProgress);
    it->second.unlock();
    current_ = std::move(it->second);
    held_.erase(it);
    return OrderResult::Success;
}

bool OrderManager::restoreHeldOrder(const Order& order) {
    if (order.getOrderId().empty() || order.getOrderStatus() != OrderStatus::OnHold
        || order.getItems().empty() || held_.count(order.getOrderId()) != 0) {
        return false;
    }
    Order restored = order;
    restored.setOrderStatus(OrderStatus::OnHold);
    restored.unlock();
    idGenerator_.registerExistingId(restored.getOrderId());
    held_.emplace(restored.getOrderId(), std::move(restored));
    return true;
}

OrderResult OrderManager::cancelOrder() {
    if (isEditing()) return abortEdit();
    if (!hasActiveOrder()) return OrderResult::NoActiveOrder;
    current_.reset();
    return OrderResult::Success;
}

// ---------------------------------------------------------------------------
// Edit session
// ---------------------------------------------------------------------------
OrderResult OrderManager::beginEdit(const Order& order)
{
    if (isEditing())
        return OrderResult::EditSessionActive;

    if (order.getOrderId().empty())
        return OrderResult::OrderNotFound;

    // Preserve the current POS order instead of rejecting the edit.
    if (current_) {
        suspendedCurrent_ = std::move(current_);
        current_.reset();
    }

    editOriginal_ = order;

    Order working = order;
    working.setOrderStatus(OrderStatus::InProgress);
    working.unlock();

    current_ = std::move(working);

    held_.erase(order.getOrderId());
    idGenerator_.registerExistingId(order.getOrderId());

    return OrderResult::Success;
}

std::optional<Order> OrderManager::getEditedOrder() const {
    if (!editOriginal_ || !current_) return std::nullopt;
    Order edited = *current_;
    edited.setOrderStatus(editOriginal_->getOrderStatus());
    edited.unlock();
    return edited;
}
OrderResult OrderManager::finishEdit()
{
    if (!isEditing())
        return OrderResult::NoEditSession;

    auto edited = getEditedOrder();

    if (!edited)
        return OrderResult::NoEditSession;

    // Restore held-order tracking if the original order was on hold.
    if (editOriginal_->getOrderStatus() == OrderStatus::OnHold) {
        held_[edited->getOrderId()] = *edited;
    }

    current_.reset();
    editOriginal_.reset();

    // Restore the POS order that was active before editing.
    if (suspendedCurrent_) {
        current_ = std::move(suspendedCurrent_);
        suspendedCurrent_.reset();
    }

    return OrderResult::Success;
}

OrderResult OrderManager::abortEdit()
{
    if (!isEditing())
        return OrderResult::NoEditSession;

    // Restore the original held order if it was being edited.
    if (editOriginal_->getOrderStatus() == OrderStatus::OnHold) {
        held_[editOriginal_->getOrderId()] = *editOriginal_;
    }

    current_.reset();
    editOriginal_.reset();

    // Restore the untouched POS order.
    if (suspendedCurrent_) {
        current_ = std::move(suspendedCurrent_);
        suspendedCurrent_.reset();
    }

    return OrderResult::Success;
}