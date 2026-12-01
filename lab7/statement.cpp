#include "statement.hpp"

#include <array>
#include <cassert>
#include <charconv>
#include <fstream>
#include <limits>
#include <ostream>
#include <system_error>
#include <unordered_set>
#include <utility>

namespace {

int parseDatePart(std::string_view text) {
    int value = 0;
    for (char digit : text) {
        if (digit < '0' || digit > '9') {
            throw RowError("Date must use the YYYY-MM-DD format");
        }
        value = value * 10 + (digit - '0');
    }
    return value;
}

std::string formatAmount(Cents amount) {
    // Dividing first also makes this safe for the smallest signed value.
    const Cents units = amount / 100;
    const Cents remainder = amount % 100;
    const Cents fraction = remainder < 0 ? -remainder : remainder;
    return std::string(amount < 0 ? "-" : "")
         + std::to_string(units < 0 ? -units : units)
         + (fraction < 10 ? ".0" : ".")
         + std::to_string(fraction);
}

Totals addAmount(Totals totals, Cents amount) {
    constexpr Cents maxTotal = std::numeric_limits<Cents>::max();
    if (amount > 0) {
        if (amount > maxTotal - totals.income) {
            throw RowError("Income total would overflow");
        }
        totals.income += amount;
    } else {
        // Check before subtraction, including when amount is INT64_MIN.
        if (amount < totals.expenses - maxTotal) {
            throw RowError("Expense total would overflow");
        }
        totals.expenses -= amount;
    }
    return totals;
}

} // namespace

OperationType parseOperationType(std::string_view text) {
    if (text == "INCOME") {
        return OperationType::Income;
    }
    if (text == "PAYMENT") {
        return OperationType::Payment;
    }
    if (text == "TRANSFER") {
        return OperationType::Transfer;
    }
    if (text == "FEE") {
        return OperationType::Fee;
    }
    throw RowError("Unknown operation type");
}

std::chrono::year_month_day parseDate(std::string_view text) {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') {
        throw RowError("Date must use the YYYY-MM-DD format");
    }

    const int year = parseDatePart(text.substr(0, 4));
    const auto month = static_cast<unsigned>(parseDatePart(text.substr(5, 2)));
    const auto day = static_cast<unsigned>(parseDatePart(text.substr(8, 2)));
    const std::chrono::year_month_day date{
        std::chrono::year{year}, std::chrono::month{month}, std::chrono::day{day}
    };
    if (year == 0 || !date.ok()) {
        throw RowError("Date does not exist in the calendar");
    }
    return date;
}

Cents parseAmount(std::string_view text) {
    const bool negative = !text.empty() && text.front() == '-';
    if (negative) {
        text.remove_prefix(1);
    }
    if (text.size() < 4 || text[text.size() - 3] != '.') {
        throw RowError("Amount must use digits and exactly two decimal places");
    }

    const auto decimalPoint = text.size() - 3;
    const auto whole = text.substr(0, decimalPoint);
    const auto fraction = text.substr(decimalPoint + 1);

    std::uint64_t units = 0;
    unsigned hundredths = 0;
    const auto wholeResult = std::from_chars(whole.data(), whole.data() + whole.size(), units);
    const auto fractionResult = std::from_chars(
        fraction.data(), fraction.data() + fraction.size(), hundredths);
    if (wholeResult.ptr != whole.data() + whole.size()
        || fractionResult.ec != std::errc{}
        || fractionResult.ptr != fraction.data() + fraction.size()) {
        throw RowError("Amount must use digits and exactly two decimal places");
    }

    constexpr auto maxPositive = static_cast<std::uint64_t>(std::numeric_limits<Cents>::max());
    const auto limit = negative ? maxPositive + 1 : maxPositive;
    if (wholeResult.ec == std::errc::result_out_of_range
        || units > (limit - hundredths) / 100) {
        throw RowError("Amount is out of the 64-bit range");
    }

    const auto magnitude = units * 100 + hundredths;
    if (negative && magnitude == maxPositive + 1) {
        return std::numeric_limits<Cents>::min();
    }
    const auto amount = static_cast<Cents>(magnitude);
    return negative ? -amount : amount;
}

Transaction parseTransaction(std::string_view line) {
    if (line.empty()) {
        throw RowError("Empty line");
    }

    std::array<std::string_view, 5> fields;
    for (std::size_t index = 0; index + 1 < fields.size(); ++index) {
        const auto separator = line.find(';');
        if (separator == std::string_view::npos) {
            throw RowError("Expected exactly five fields");
        }
        fields[index] = line.substr(0, separator);
        line.remove_prefix(separator + 1);
    }
    if (line.find(';') != std::string_view::npos) {
        throw RowError("Expected exactly five fields");
    }
    fields.back() = line;

    Transaction transaction{
        std::string(fields[0]), parseDate(fields[1]), parseOperationType(fields[2]),
        parseAmount(fields[3]), std::nullopt
    };
    if (!fields[4].empty()) {
        transaction.description.emplace(fields[4]);
    }
    return transaction;
}

void validateTransaction(const Transaction& transaction) {
    if (transaction.id.empty()) {
        throw RowError("Empty transaction ID");
    }

    const Cents amount = transaction.amount;
    switch (transaction.type) {
        case OperationType::Income:
            if (amount <= 0) {
                throw RowError("INCOME requires a positive amount");
            }
            break;
        case OperationType::Payment:
        case OperationType::Fee:
            if (amount >= 0) {
                throw RowError("PAYMENT and FEE require a negative amount");
            }
            break;
        case OperationType::Transfer:
            if (amount == 0) {
                throw RowError("TRANSFER requires a nonzero amount");
            }
            break;
    }
}

Cents calculateBalance(const Totals& totals) {
    return totals.income - totals.expenses;
}

ImportReport importStatement(const std::string& path) {
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("Cannot open " + path);
    }

    ImportReport report;
    std::unordered_set<std::string> acceptedIds;
    std::string line;
    while (std::getline(input, line)) {
        ++report.lineCount;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        try {
            auto transaction = parseTransaction(line);
            validateTransaction(transaction);
            if (acceptedIds.contains(transaction.id)) {
                throw RowError("Duplicate transaction ID: " + transaction.id);
            }
            const Totals updated = addAmount(report.totals, transaction.amount);

            acceptedIds.insert(transaction.id);
            report.transactions.push_back(std::move(transaction));
            report.totals = updated;
        } catch (const RowError& error) {
            report.errors.push_back({report.lineCount, error.what()});
        }
    }
    if (input.bad() || !input.eof()) {
        throw std::runtime_error("Cannot read " + path);
    }

    assert(report.lineCount == report.transactions.size() + report.errors.size());
    assert(acceptedIds.size() == report.transactions.size());
    return report;
}

void printImportReport(std::ostream& out, const std::string& path,
                       const ImportReport& report) {
    out << "File: " << path << '\n'
        << "Lines: " << report.lineCount << '\n'
        << "Accepted: " << report.transactions.size() << '\n'
        << "Errors: " << report.errors.size() << '\n';
    for (const auto& error : report.errors) {
        out << "  Line " << error.lineNumber << ": " << error.reason << '\n';
    }

    out << "Balance: " << formatAmount(calculateBalance(report.totals)) << '\n'
        << "Income: " << formatAmount(report.totals.income) << '\n'
        << "Expenses: " << formatAmount(report.totals.expenses) << "\n\n";
}
