#pragma once
#include <string>
#include "EditApproval.h"

// Keeps edit-approval requests in EditApproval.txt: "orderId state #" per line.
class EditApprovalFileStore : public IEditApprovalStore {
public:
    explicit EditApprovalFileStore(std::string filePath = "EditApproval.txt")
        : filePath_(std::move(filePath)) {}

    std::vector<EditApprovalRecord> load() const override;
    bool save(const std::vector<EditApprovalRecord>& records) override;

private:
    std::string filePath_;
};
