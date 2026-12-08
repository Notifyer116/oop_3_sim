#include "seat_allocator.hpp"

#include <array>
#include <istream>
#include <stdexcept>

namespace {

constexpr std::string_view header =
    "booking,name,service_class,preference,requested_seat,group_id";

ServiceClass parseServiceClass(std::string_view value) {
    if (value == "BUSINESS") return ServiceClass::Business;
    if (value == "ECONOMY") return ServiceClass::Economy;
    throw std::invalid_argument("Unknown service class");
}

Preference parsePreference(std::string_view value) {
    if (value == "WINDOW") return Preference::Window;
    if (value == "AISLE") return Preference::Aisle;
    if (value == "MIDDLE") return Preference::Middle;
    if (value == "TOGETHER") return Preference::Together;
    if (value == "ANY") return Preference::Any;
    throw std::invalid_argument("Unknown seat preference");
}

Passenger parsePassenger(std::string_view line) {
    std::array<std::string_view, 6> fields;
    for (std::size_t index = 0; index + 1 < fields.size(); ++index) {
        const auto comma = line.find(',');
        if (comma == std::string_view::npos) {
            throw std::invalid_argument("Expected six comma-separated fields");
        }
        fields[index] = line.substr(0, comma);
        line.remove_prefix(comma + 1);
    }
    if (line.find(',') != std::string_view::npos) {
        throw std::invalid_argument("Expected six comma-separated fields");
    }
    fields.back() = line;

    return {std::string(fields[0]), std::string(fields[1]),
            parseServiceClass(fields[2]), parsePreference(fields[3]),
            std::string(fields[4]), std::string(fields[5])};
}

}

std::deque<Passenger> readPassengers(std::istream& input) {
    std::deque<Passenger> passengers;
    std::string line;
    std::size_t lineNumber = 0;
    bool firstRecord = true;
    while (std::getline(input, line)) {
        ++lineNumber;
        if (lineNumber == 1 && line.starts_with("\xEF\xBB\xBF")) {
            line.erase(0, 3);
        }
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) {
            continue;
        }
        const bool isHeader = firstRecord && line == header;
        firstRecord = false;
        if (isHeader) {
            continue;
        }

        try {
            passengers.push_back(parsePassenger(line));
        } catch (const std::invalid_argument& error) {
            throw std::runtime_error("Passenger file line " + std::to_string(lineNumber)
                                     + ": " + error.what());
        }
    }
    if (input.bad() || !input.eof()) {
        throw std::runtime_error("Could not read the passenger file");
    }
    return passengers;
}
