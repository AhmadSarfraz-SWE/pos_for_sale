#include "BillDetailFileHandler.h"
#include <fstream>
#include <sstream>
#include <utility>
#include "HashFileUtil.h"

using namespace std;

namespace {
    constexpr int kBillDetailFieldCount = 5;
} // namespace

BillDetailFileHandler::BillDetailFileHandler(string billDetailFilePath)
    : billDetailFilePath_(move(billDetailFilePath)) {
}

bool BillDetailFileHandler::validateBillDetail(const BillDetail& detail) const {
    return detail.isValid();
}

string BillDetailFileHandler::formatLine(const BillDetail& detail) const {
    ostringstream oss;
    oss << hashfile::encodeToken(detail.getBillId()) << ' '
        << hashfile::encodeToken(detail.getProductAcronym()) << ' '
        << hashfile::formatDouble(detail.getProductUnitPriceWithoutTax()) << ' '
        << hashfile::formatQuantity(detail.getProductQuantity()) << ' '
        << hashfile::formatDouble(detail.getDiscountOnBoughtProduct()) << " #";
    return oss.str();
}

bool BillDetailFileHandler::parseLine(const string& rawLine, BillDetail& out) const {
    string line = rawLine;
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    if (hashfile::trim(line).empty()) {
        return false;
    }

    if (!line.empty() && line.back() == '#') line.pop_back();
    istringstream input(line);
    vector<string> fields;
    string field;
    while (input >> field) fields.push_back(field);
    if (static_cast<int>(fields.size()) != kBillDetailFieldCount) {
        return false;
    }

    double unitPrice = 0.0;
    double quantity = 0.0;
    double discount = 0.0;
    if (!hashfile::parseDouble(fields[2], unitPrice)
        || !hashfile::parseDouble(fields[3], quantity)
        || !hashfile::parseDouble(fields[4], discount)) {
        return false;
    }

    BillDetail candidate(
        hashfile::decodeToken(fields[0]),
        hashfile::decodeToken(fields[1]),
        unitPrice,
        quantity,
        discount
    );
    if (!candidate.isValid()) {
        return false;
    }
    out = candidate;
    return true;
}

vector<BillDetail> BillDetailFileHandler::loadBillDetails() const {
    vector<BillDetail> details;
    ifstream in(billDetailFilePath_, ios::in);
    if (!in.is_open()) {
        return details;
    }
    string line;
    while (getline(in, line)) {
        BillDetail parsed;
        if (parseLine(line, parsed)) {
            details.push_back(parsed);
        }
    }
    return details;
}

vector<BillDetail> BillDetailFileHandler::findBillDetailsById(const string& billId) const {
    vector<BillDetail> matches;
    for (const auto& detail : loadBillDetails()) {
        if (detail.getBillId() == billId) {
            matches.push_back(detail);
        }
    }
    return matches;
}

// Rewrites the file: all other bills keep their lines (and order), the lines of
// 'billId' are replaced by 'details' at the end of the file.
bool BillDetailFileHandler::replaceBill(const string& billId, const vector<BillDetail>& details) const {
    vector<string> lines;
    for (const auto& existing : loadBillDetails()) {
        if (existing.getBillId() != billId) {
            lines.push_back(formatLine(existing));
        }
    }
    for (const auto& detail : details) {
        lines.push_back(formatLine(detail));
    }
    return hashfile::writeLinesAtomic(billDetailFilePath_, lines);
}

bool BillDetailFileHandler::saveBillDetails(const vector<BillDetail>& details) const {
    if (details.empty()) {
        return false;
    }
    const string billId = details.front().getBillId();
    for (const auto& detail : details) {
        if (!validateBillDetail(detail) || detail.getBillId() != billId) {
            return false;
        }
    }
    return replaceBill(billId, details);
}

bool BillDetailFileHandler::updateBillDetails(const string& billId, const vector<BillDetail>& details) const {
    for (const auto& detail : details) {
        if (!validateBillDetail(detail) || detail.getBillId() != billId) {
            return false;
        }
    }
    return replaceBill(billId, details);
}

bool BillDetailFileHandler::removeBillDetails(const string& billId) const {
    return replaceBill(billId, {});
}
