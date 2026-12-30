#include "EditApprovalFileStore.h"
#include <filesystem>
#include <fstream>
#include <sstream>

std::vector<EditApprovalRecord> EditApprovalFileStore::load() const {
    std::vector<EditApprovalRecord> records;
    std::ifstream in(filePath_);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream words(line);
        std::string id, state, end;
        if (!(words >> id >> state >> end) || end != "#") continue;     // skip damaged lines
        EditApprovalRecord r;
        r.orderId = id;
        if (approvalStateFromString(state, r.state)) records.push_back(r);
    }
    return records;
}

bool EditApprovalFileStore::save(const std::vector<EditApprovalRecord>& records) {
    const std::string tempPath = filePath_ + ".tmp";
    {
        std::ofstream out(tempPath, std::ios::trunc);
        if (!out.is_open()) return false;
        for (const auto& r : records)
            out << r.orderId << " " << toString(r.state) << " #\n";
        out.flush();
        if (!out.good()) return false;
    }
    std::error_code ec;
    std::filesystem::rename(tempPath, filePath_, ec);
    if (ec) { std::filesystem::remove(tempPath, ec); return false; }
    return true;
}
