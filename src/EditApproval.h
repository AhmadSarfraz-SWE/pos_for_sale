#pragma once
#include <map>
#include <string>
#include <vector>
#include "OrderTypes.h"

struct EditApprovalRecord {
    std::string orderId;
    ApprovalState state = ApprovalState::None;
};

// Where approval requests are kept between runs (text file in production,
// nothing in tests). Optional: without a store requests only live in memory.
class IEditApprovalStore {
public:
    virtual ~IEditApprovalStore() = default;
    virtual std::vector<EditApprovalRecord> load() const = 0;
    virtual bool save(const std::vector<EditApprovalRecord>& records) = 0;
};

// Remembers which paid orders have a pending / approved / rejected edit request.
// It only keeps state; who may approve and the 7-day rule live in OrderEditService.
class EditApprovalRegistry {
public:
    explicit EditApprovalRegistry(IEditApprovalStore* store = nullptr);

    ApprovalState stateOf(const std::string& orderId) const;     // None if unknown
    bool request(const std::string& orderId);   // None/Rejected -> Pending
    bool approve(const std::string& orderId);   // Pending -> Approved
    bool reject(const std::string& orderId);    // Pending -> Rejected
    bool consume(const std::string& orderId);   // approval used up (or order deleted): record removed
    std::vector<std::string> pendingOrderIds() const;   // for the manager's approval list

private:
    bool commit(std::map<std::string, ApprovalState> next);

    IEditApprovalStore* store_;
    std::map<std::string, ApprovalState> states_;
};
