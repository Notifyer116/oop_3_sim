#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using Cents = std::int64_t;

enum class OperationType { Income, Payment, Transfer, Fee };

struct Transaction {
    std::string id;
    std::chrono::year_month_day date;
    OperationType type;
    Cents amount;
    std::optional<std::string> description;
};

struct Totals {
    Cents income = 0;
    Cents expenses = 0;
};

struct ImportError {
    std::size_t lineNumber;
    std::string reason;
};

struct ImportReport {
    std::size_t lineCount = 0;
    std::vector<Transaction> transactions;
    std::vector<ImportError> errors;
    Totals totals;
};

class RowError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

OperationType parseOperationType(std::string_view text);
std::chrono::year_month_day parseDate(std::string_view text);
Cents parseAmount(std::string_view text);
Transaction parseTransaction(std::string_view line);

void validateTransaction(const Transaction& transaction);
Cents calculateBalance(const Totals& totals);
ImportReport importStatement(const std::string& path);
void printImportReport(std::ostream& out, const std::string& path,
                       const ImportReport& report);
