#pragma once

// Outcome of an order operation. The GUI maps this to a message / dialog,
// so the backend never has to know anything about the UI.
enum class OrderResult {
    Success,
    NoActiveOrder,
    OrderAlreadyActive,
    OrderNotEditable,
    EmptyOrder,
    ProductNotFound,
    InvalidQuantity,      // <= 0, or fractional quantity for a "count" product
    InsufficientStock,
    ItemNotInOrder,
    HeldOrderNotFound,

    // ---- increment 3: editing existing orders ----
    OrderNotFound,
    OrderArchived,        // archived orders cannot be edited
    EditPeriodExpired,    // paid order older than 7 days
    ApprovalRequired,     // paid order: manager approval has not been requested
    ApprovalPending,      // requested, waiting for the manager
    ApprovalRejected,
    ApprovalNotNeeded,    // order is not paid, so no approval is required
    NoPendingRequest,     // approve/reject without a pending request
    NotAuthorized,        // action reserved for a manager
    NoEditSession,        // nothing is being edited
    EditSessionActive,    // finish or cancel the current edit first
    OrderNotPlaced,       // payment attempted before placeOrder()
    StockUpdateFailed,    // stock could not be deducted / restored
    SaveFailed            // the order could not be written to storage
};

inline const char* describe(OrderResult r) {
    switch (r) {
        case OrderResult::Success:           return "Success";
        case OrderResult::NoActiveOrder:     return "There is no active order.";
        case OrderResult::OrderAlreadyActive:return "Finish, hold or cancel the current order first.";
        case OrderResult::OrderNotEditable:  return "This order can no longer be modified.";
        case OrderResult::EmptyOrder:        return "The order has no items.";
        case OrderResult::ProductNotFound:   return "Product not found for this barcode.";
        case OrderResult::InvalidQuantity:   return "Invalid quantity.";
        case OrderResult::InsufficientStock: return "Not enough stock available.";
        case OrderResult::ItemNotInOrder:    return "This product is not in the order.";
        case OrderResult::HeldOrderNotFound: return "No held order with that ID.";
        case OrderResult::OrderNotFound:     return "No order found with that ID.";
        case OrderResult::OrderArchived:     return "Archived orders cannot be edited.";
        case OrderResult::EditPeriodExpired: return "This order was paid more than 7 days ago and can no longer be edited.";
        case OrderResult::ApprovalRequired:  return "Manager approval is required to edit a paid order.";
        case OrderResult::ApprovalPending:   return "Waiting for manager approval.";
        case OrderResult::ApprovalRejected:  return "The manager rejected the edit request.";
        case OrderResult::ApprovalNotNeeded: return "Approval is only needed for paid orders.";
        case OrderResult::NoPendingRequest:  return "There is no pending approval request for this order.";
        case OrderResult::NotAuthorized:     return "Only a manager can do this.";
        case OrderResult::NoEditSession:     return "No order is being edited.";
        case OrderResult::EditSessionActive: return "Save or cancel the order being edited first.";
        case OrderResult::OrderNotPlaced:    return "The order must be placed before payment.";
        case OrderResult::StockUpdateFailed: return "Stock could not be updated (not enough stock?).";
        case OrderResult::SaveFailed:        return "The order could not be saved.";
    }
    return "";
}
