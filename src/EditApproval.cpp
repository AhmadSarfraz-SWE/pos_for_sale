#include "EditApproval.h"

EditApprovalRegistry::EditApprovalRegistry(IEditApprovalStore* store) : store_(store) {
    if (store_)
        for (const auto& r : store_->load())
            if (r.state != ApprovalState::None) states_[r.orderId] = r.state;
}

ApprovalState EditApprovalRegistry::stateOf(const std::string& orderId) const {
    auto it = states_.find(orderId);
    return it == states_.end() ? ApprovalState::None : it->second;
}

bool EditApprovalRegistry::commit(std::map<std::string, ApprovalState> next) {
    if (store_) {
        std::vector<EditApprovalRecord> records;
        for (const auto& [id, state] : next) records.push_back({id, state});
        if (!store_->save(records)) return false;      // keep the old state if saving failed
    }
    states_ = std::move(next);
    return true;
}

bool EditApprovalRegistry::request(const std::string& orderId) {
    ApprovalState s = stateOf(orderId);
    if (s == ApprovalState::Pending || s == ApprovalState::Approved) return false;
    auto next = states_;
    next[orderId] = ApprovalState::Pending;
    return commit(std::move(next));
}

bool EditApprovalRegistry::approve(const std::string& orderId) {
    if (stateOf(orderId) != ApprovalState::Pending) return false;
    auto next = states_;
    next[orderId] = ApprovalState::Approved;
    return commit(std::move(next));
}

bool EditApprovalRegistry::reject(const std::string& orderId) {
    if (stateOf(orderId) != ApprovalState::Pending) return false;
    auto next = states_;
    next[orderId] = ApprovalState::Rejected;
    return commit(std::move(next));
}

bool EditApprovalRegistry::consume(const std::string& orderId) {
    if (states_.find(orderId) == states_.end()) return true;
    auto next = states_;
    next.erase(orderId);
    return commit(std::move(next));
}

std::vector<std::string> EditApprovalRegistry::pendingOrderIds() const {
    std::vector<std::string> ids;
    for (const auto& [id, state] : states_)
        if (state == ApprovalState::Pending) ids.push_back(id);
    return ids;
}
