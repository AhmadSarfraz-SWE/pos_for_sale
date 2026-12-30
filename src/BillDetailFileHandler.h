#pragma once
#include <string>
#include <vector>
#include "BillDetail.h"

// Reads and writes BillDetail.txt with space-separated fields and a trailing #.
class BillDetailFileHandler {
public:
    explicit BillDetailFileHandler(std::string billDetailFilePath = "BillDetail.txt");

    // Saves all lines of ONE bill (every detail must carry the same, valid Bill ID).
    // Any lines already stored for that bill are replaced, other bills are untouched.
    bool saveBillDetails(const std::vector<BillDetail>& details) const;
    std::vector<BillDetail> loadBillDetails() const;
    std::vector<BillDetail> findBillDetailsById(const std::string& billId) const;
    // Replaces the stored lines of 'billId' with 'details' (used after a paid order is edited).
    // An empty 'details' removes the bill's lines.
    bool updateBillDetails(const std::string& billId, const std::vector<BillDetail>& details) const;
    bool removeBillDetails(const std::string& billId) const;
    bool validateBillDetail(const BillDetail& detail) const;

    const std::string& filePath() const { return billDetailFilePath_; }

private:
    std::string formatLine(const BillDetail& detail) const;
    bool parseLine(const std::string& rawLine, BillDetail& out) const;
    bool replaceBill(const std::string& billId, const std::vector<BillDetail>& details) const;

    std::string billDetailFilePath_;
};
