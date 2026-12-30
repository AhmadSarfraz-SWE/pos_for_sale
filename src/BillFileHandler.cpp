#include "BillFileHandler.h"
#include "AtomicFileUtil.h"
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <utility>

using namespace std;

namespace {
    constexpr int kBillFieldCount = 14;

    string trimWhitespace(const string& text) {
        size_t start = 0;
        while (start < text.size() && isspace(static_cast<unsigned char>(text[start]))) {
            ++start;
        }
        size_t end = text.size();
        while (end > start && isspace(static_cast<unsigned char>(text[end - 1]))) {
            --end;
        }
        return text.substr(start, end - start);
    }

    string formatDouble(double value) {
        ostringstream oss;
        oss << fixed << setprecision(2) << value;
        return oss.str();
    }

    bool parseDoubleStrict(const string& raw, double& outValue) {
        string cleaned = trimWhitespace(raw);
        if (cleaned.empty()) {
            return false;
        }
        char* endPtr = nullptr;
        errno = 0;
        double parsed = strtod(cleaned.c_str(), &endPtr);
        if (errno != 0 || endPtr == cleaned.c_str()) {
            return false;
        }
        while (*endPtr != '\0') {
            if (!isspace(static_cast<unsigned char>(*endPtr))) {
                return false;
            }
            ++endPtr;
        }
        outValue = parsed;
        return true;
    }

    vector<string> splitFields(const string& line) {
        istringstream input(line);
        vector<string> fields;
        string field;
        while (input >> field) fields.push_back(field);
        if (!fields.empty() && fields.back() == "#") fields.pop_back();
        else if (!fields.empty() && fields.back().size() > 1 && fields.back().back() == '#')
            fields.back().pop_back();
        return fields;
    }

    string recordId(const string& line) {
        const size_t end = line.find_first_of(" \t#");
        return line.substr(0, end);
    }

    vector<string> readLines(const string& path) {
        vector<string> lines;
        ifstream in(path);
        string line;
        while (getline(in, line)) lines.push_back(line);
        return lines;
    }
} // namespace

BillFileHandler::BillFileHandler(string billFilePath)
    : billFilePath_(move(billFilePath)) {
}

string BillFileHandler::encodeToken(const string& raw) {
    if (raw.empty()) return "-";
    string encoded;
    encoded.reserve(raw.size());
    for (size_t i = 0; i < raw.size(); ++i) {
        char ch = raw[i];
        if (ch == '%') {
            encoded += "%25";
        } else if (ch == '#') {
            encoded += "%23";
        } else if (ch == '_') {
            encoded += "%5F";
        } else if (ch == '\n') {
            encoded += "%0A";
        } else if (ch == '\r') {
            encoded += "%0D";
        } else if (ch == ' ') {
            encoded.push_back('_');
        } else {
            encoded.push_back(ch);
        }
    }
    return encoded;
}

string BillFileHandler::decodeToken(const string& token) {
    if (token == "-") return "";
    string decoded;
    decoded.reserve(token.size());
    for (size_t i = 0; i < token.size(); ++i) {
        if (token[i] == '%' && i + 2 < token.size()) {
            string hex = token.substr(i + 1, 2);
            if (hex == "25") {
                decoded.push_back('%');
                i += 2;
                continue;
            }
            if (hex == "23") {
                decoded.push_back('#');
                i += 2;
                continue;
            }
            if (hex == "5F" || hex == "5f") {
                decoded.push_back('_');
                i += 2;
                continue;
            }
            if (hex == "0A" || hex == "0a") {
                decoded.push_back('\n');
                i += 2;
                continue;
            }
            if (hex == "0D" || hex == "0d") {
                decoded.push_back('\r');
                i += 2;
                continue;
            }
        }
        decoded.push_back(token[i] == '_' ? ' ' : token[i]);
    }
    return decoded;
}

bool BillFileHandler::validateBillRecord(const Bill& bill) const {
    return bill.isValid() && !bill.getBillDate().empty() && !bill.getBillTime().empty();
}

string BillFileHandler::formatBillLine(const Bill& bill) const {
    ostringstream oss;
    oss << encodeToken(bill.getBillId()) << ' '
        << encodeToken(bill.getCustomerName()) << ' '
        << encodeToken(bill.getOrderId()) << ' '
        << formatDouble(bill.getTotalBillWithoutTax()) << ' '
        << formatDouble(bill.getTotalTax()) << ' '
        << formatDouble(bill.getTotalApplicableDiscount()) << ' '
        << formatDouble(bill.getTotalPayableBill()) << ' '
        << formatDouble(bill.getAmountReceived()) << ' '
        << formatDouble(bill.getBalanceReturned()) << ' '
        << encodeToken(bill.getBillPaymentStatus()) << ' '
        << formatDouble(bill.getSeasonalDiscount()) << ' '
        << formatDouble(bill.getSpecialDiscount()) << ' '
        << encodeToken(bill.getBillDate()) << ' '
        << encodeToken(bill.getBillTime()) << " #";
    return oss.str();
}

bool BillFileHandler::parseBillLine(const string& rawLine, Bill& out) const {
    string line = rawLine;
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    if (trimWhitespace(line).empty()) {
        return false;
    }

    vector<string> fields = splitFields(line);
    if (fields.size() == 9) {
        double withoutTax = 0.0, tax = 0.0, discount = 0.0, payable = 0.0;
        if (!parseDoubleStrict(fields[4], withoutTax) || !parseDoubleStrict(fields[5], tax)
            || !parseDoubleStrict(fields[6], discount) || !parseDoubleStrict(fields[7], payable))
            return false;

        Bill legacy(decodeToken(fields[0]), decodeToken(fields[1]), decodeToken(fields[2]),
                    withoutTax, tax, discount, payable, payable, 0.0,
                    decodeToken(fields[8]), 0.0, 0.0, "", "");
        istringstream itemStream(fields[3]);
        string itemText;
        vector<BillItem> items;
        while (getline(itemStream, itemText, ';')) {
            istringstream columns(itemText);
            string acronym, priceText, taxText, discountText, quantityText, extra;
            if (!getline(columns, acronym, ':') || !getline(columns, priceText, ':')
                || !getline(columns, taxText, ':') || !getline(columns, discountText, ':')
                || !getline(columns, quantityText, ':') || getline(columns, extra, ':'))
                return false;
            BillItem item;
            item.productAcronym = decodeToken(acronym);
            if (!parseDoubleStrict(priceText, item.unitPriceWithoutTax)
                || !parseDoubleStrict(taxText, item.taxPerUnit)
                || !parseDoubleStrict(discountText, item.discountPerUnit)
                || !parseDoubleStrict(quantityText, item.quantity))
                return false;
            items.push_back(item);
        }
        legacy.setItems(items);
        if (!legacy.isValid()) return false;
        out = legacy;
        return true;
    }
    if (fields.size() != kBillFieldCount) {
        return false;
    }

    double totalWithoutTax = 0.0;
    double totalTax = 0.0;
    double totalDiscount = 0.0;
    double totalPayable = 0.0;
    double amountReceived = 0.0;
    double balanceReturned = 0.0;
    double seasonalDiscount = 0.0;
    double specialDiscount = 0.0;

    if (!parseDoubleStrict(fields[3], totalWithoutTax)
        || !parseDoubleStrict(fields[4], totalTax)
        || !parseDoubleStrict(fields[5], totalDiscount)
        || !parseDoubleStrict(fields[6], totalPayable)
        || !parseDoubleStrict(fields[7], amountReceived)
        || !parseDoubleStrict(fields[8], balanceReturned)
        || !parseDoubleStrict(fields[10], seasonalDiscount)
        || !parseDoubleStrict(fields[11], specialDiscount)) {
        return false;
    }

    Bill candidate(
        decodeToken(fields[0]),
        decodeToken(fields[1]),
        decodeToken(fields[2]),
        totalWithoutTax,
        totalTax,
        totalDiscount,
        totalPayable,
        amountReceived,
        balanceReturned,
        decodeToken(fields[9]),
        seasonalDiscount,
        specialDiscount,
        decodeToken(fields[12]),
        decodeToken(fields[13])
    );

    if (!candidate.isValid()) {
        return false;
    }

    out = candidate;
    return true;
}

bool BillFileHandler::writeLinesAtomic(const string& targetPath, const vector<string>& lines) const {
    return atomicfile::writeLines(targetPath, lines);
}

bool BillFileHandler::saveBill(const Bill& bill) const {
    if (!validateBillRecord(bill)) {
        return false;
    }

    vector<string> lines = readLines(billFilePath_);
    for (const auto& line : lines)
        if (recordId(line) == bill.getBillId()) return false; // Bill IDs are unique.
    lines.push_back(formatBillLine(bill));
    return writeLinesAtomic(billFilePath_, lines);
}

bool BillFileHandler::updateBill(const Bill& bill) const {
    if (!validateBillRecord(bill)) return false;
    vector<string> lines = readLines(billFilePath_);
    size_t matches = 0;
    for (auto& line : lines) {
        if (recordId(line) == bill.getBillId()) {
            line = formatBillLine(bill);
            ++matches;
        }
    }
    return matches == 1 && writeLinesAtomic(billFilePath_, lines);
}

vector<Bill> BillFileHandler::loadBills() const {
    vector<Bill> bills;
    ifstream in(billFilePath_, ios::in);
    if (!in.is_open()) {
        return bills;
    }

    string line;
    while (getline(in, line)) {
        Bill parsed;
        if (parseBillLine(line, parsed)) {
            bills.push_back(parsed);
        }
    }
    return bills;
}

optional<Bill> BillFileHandler::findBillById(const string& billId) const {
    vector<Bill> bills = loadBills();
    for (size_t i = 0; i < bills.size(); ++i) {
        if (bills[i].getBillId() == billId) {
            return bills[i];
        }
    }
    return nullopt;
}

optional<Bill> BillFileHandler::findBillByOrderId(const string& orderId) const {
    vector<Bill> bills = loadBills();
    for (size_t i = bills.size(); i > 0; --i) {   // newest bill of the order wins
        if (bills[i - 1].getOrderId() == orderId) {
            return bills[i - 1];
        }
    }
    return nullopt;
}

bool BillFileHandler::removeBill(const string& billId) const {
    vector<string> existing = readLines(billFilePath_);
    vector<string> lines;
    lines.reserve(existing.size());
    for (const auto& line : existing)
        if (recordId(line) != billId) lines.push_back(line);
    return writeLinesAtomic(billFilePath_, lines);
}
