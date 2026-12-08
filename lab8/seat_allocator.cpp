#include "seat_allocator.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <iomanip>
#include <ostream>
#include <stdexcept>

namespace {

using namespace std::literals::string_view_literals;

constexpr std::array a321Business{"AC"sv, "DF"sv};
constexpr std::array a321Economy{"ABC"sv, "DEF"sv};
constexpr std::array wideBodyBusiness{"AC"sv, "DG"sv, "HK"sv};
constexpr std::array a350Economy{"ABC"sv, "DEG"sv, "HJK"sv};
constexpr std::array b777Economy{"ABC"sv, "DEFG"sv, "HJK"sv};

struct AircraftLayout {
    std::string_view code;
    std::string_view model;
    int lastBusinessRow;
    int lastRow;
    std::span<const std::string_view> businessBlocks;
    std::span<const std::string_view> economyBlocks;
};

constexpr std::array layouts{
    AircraftLayout{"A321", "Airbus A321", 4, 30, a321Business, a321Economy},
    AircraftLayout{"A350", "Airbus A350", 8, 40, wideBodyBusiness, a350Economy},
    AircraftLayout{"B777", "Boeing 777", 10, 45, wideBodyBusiness, b777Economy}
};

SeatType classifySeat(std::size_t block, std::size_t blockCount,
                      std::size_t position, std::size_t blockSize) {
    const bool leftEdge = position == 0;
    const bool rightEdge = position + 1 == blockSize;
    if ((block == 0 && leftEdge) || (block + 1 == blockCount && rightEdge)) {
        return SeatType::Window;
    }
    if (leftEdge || rightEdge) {
        return SeatType::Aisle;
    }
    return SeatType::Middle;
}

bool matchesPreference(SeatType type, Preference preference) {
    switch (preference) {
        case Preference::Window: return type == SeatType::Window;
        case Preference::Aisle: return type == SeatType::Aisle;
        case Preference::Middle: return type == SeatType::Middle;
        case Preference::Any: return true;
        case Preference::Together: return false;
    }
    return false;
}

std::string seatLabel(const Seat& seat) {
    return std::to_string(seat.row) + seat.letter;
}

std::string_view className(ServiceClass serviceClass) {
    return serviceClass == ServiceClass::Business ? "BUSINESS" : "ECONOMY";
}

std::string_view typeName(SeatType type) {
    switch (type) {
        case SeatType::Window: return "WINDOW";
        case SeatType::Aisle: return "AISLE";
        case SeatType::Middle: return "MIDDLE";
    }
    return {};
}

bool needsGroupSeats(const Passenger& passenger) {
    return passenger.status == SeatingStatus::Pending
        && passenger.requestedSeat.empty() && passenger.preference == Preference::Together;
}

}

SeatAllocator::SeatAllocator(std::string_view aircraftCode) {
    const auto layout = std::find_if(layouts.begin(), layouts.end(),
        [aircraftCode](const AircraftLayout& candidate) {
            return candidate.code == aircraftCode;
        });
    if (layout == layouts.end()) {
        throw std::invalid_argument("Unknown aircraft code: " + std::string(aircraftCode));
    }

    model_ = layout->model;
    appendRows(1, layout->lastBusinessRow, ServiceClass::Business, layout->businessBlocks);
    appendRows(layout->lastBusinessRow + 1, layout->lastRow,
               ServiceClass::Economy, layout->economyBlocks);
}

void SeatAllocator::appendRows(int firstRow, int lastRow, ServiceClass serviceClass,
                               std::span<const std::string_view> blocks) {
    for (int row = firstRow; row <= lastRow; ++row) {
        for (std::size_t block = 0; block < blocks.size(); ++block) {
            const auto letters = blocks[block];
            for (std::size_t position = 0; position < letters.size(); ++position) {
                const auto type = classifySeat(block, blocks.size(), position, letters.size());
                seats_.push_back({row, letters[position], block, serviceClass, type, std::nullopt});
            }
        }
    }
}

SeatAllocator::SeatIterator SeatAllocator::findSeat(int row, char letter) {
    return std::find_if(seats_.begin(), seats_.end(), [row, letter](const Seat& seat) {
        return seat.row == row && seat.letter == letter;
    });
}

SeatAllocator::SeatIterator SeatAllocator::findFreeSeat(ServiceClass serviceClass,
                                                        Preference preference) {
    return std::find_if(seats_.begin(), seats_.end(), [serviceClass, preference](const Seat& seat) {
        return !seat.occupant && seat.serviceClass == serviceClass
            && matchesPreference(seat.type, preference);
    });
}

SeatAllocator::SeatIterator SeatAllocator::findAdjacentSeats(ServiceClass serviceClass,
                                                             std::size_t count) {
    std::size_t consecutive = 0;
    for (auto seat = seats_.begin(); seat != seats_.end(); ++seat) {
        if (seat->occupant || seat->serviceClass != serviceClass) {
            consecutive = 0;
            continue;
        }
        if (consecutive > 0) {
            const auto previous = seat - 1;
            if (previous->row != seat->row || previous->block != seat->block) {
                consecutive = 0;
            }
        }
        if (++consecutive == count) {
            return seat - static_cast<std::ptrdiff_t>(count - 1);
        }
    }
    return seats_.end();
}

void SeatAllocator::assign(Seat& seat, Passenger& passenger) {
    seat.occupant = Occupant{passenger.booking, passenger.name};
    passenger.status = SeatingStatus::Assigned;
    history_.push_back("Assigned " + passenger.booking + " to " + seatLabel(seat));
}

void SeatAllocator::wait(Passenger& passenger, std::string_view reason) {
    passenger.status = SeatingStatus::Waiting;
    history_.push_back("Waitlisted " + passenger.booking + ": " + std::string(reason));
}

void SeatAllocator::allocateRequested(Passenger& passenger) {
    const auto& code = passenger.requestedSeat;
    const char* letter = code.data() + code.size() - 1;
    int row = 0;
    const auto [end, error] = std::from_chars(code.data(), letter, row);
    if (error != std::errc{} || end != letter) {
        wait(passenger, "invalid seat number");
        return;
    }

    const auto seat = findSeat(row, *letter);
    if (seat == seats_.end()) {
        wait(passenger, "requested seat does not exist");
    } else if (seat->serviceClass != passenger.serviceClass) {
        wait(passenger, "requested seat is in a different service class");
    } else if (seat->occupant) {
        wait(passenger, "requested seat is occupied");
    } else {
        assign(*seat, passenger);
    }
}

void SeatAllocator::allocateGroup(Passenger& first, std::deque<Passenger>& passengers) {
    if (first.groupId.empty()) {
        wait(first, "TOGETHER requires a group ID");
        return;
    }

    std::vector<Passenger*> group;
    for (auto& passenger : passengers) {
        if (needsGroupSeats(passenger) && passenger.groupId == first.groupId) {
            group.push_back(&passenger);
        }
    }

    std::string_view reason;
    if (group.size() < 2 || group.size() > 3) {
        reason = "a group must have two or three TOGETHER passengers";
    } else if (std::any_of(group.begin(), group.end(), [&first](const Passenger* passenger) {
                   return passenger->serviceClass != first.serviceClass;
               })) {
        reason = "group members have different service classes";
    } else {
        auto seat = findAdjacentSeats(first.serviceClass, group.size());
        if (seat != seats_.end()) {
            for (auto* passenger : group) {
                assign(*seat, *passenger);
                ++seat;
            }
            return;
        }
        reason = "no adjacent seats in one block";
    }

    for (auto* passenger : group) {
        wait(*passenger, reason);
    }
}

void SeatAllocator::allocate(std::deque<Passenger>& passengers) {
    for (auto& passenger : passengers) {
        if (passenger.status == SeatingStatus::Pending && !passenger.requestedSeat.empty()) {
            allocateRequested(passenger);
        }
    }
    for (auto& passenger : passengers) {
        if (needsGroupSeats(passenger)) {
            allocateGroup(passenger, passengers);
        }
    }
    for (auto& passenger : passengers) {
        if (passenger.status != SeatingStatus::Pending) {
            continue;
        }
        const auto seat = findFreeSeat(passenger.serviceClass, passenger.preference);
        if (seat == seats_.end()) {
            wait(passenger, "no free seat matches the preference");
        } else {
            assign(*seat, passenger);
        }
    }

    std::erase_if(passengers, [](const Passenger& passenger) {
        return passenger.status == SeatingStatus::Assigned;
    });
}

bool SeatAllocator::releaseSeat(int row, char letter) {
    const auto seat = findSeat(row, letter);
    if (seat == seats_.end() || !seat->occupant) {
        return false;
    }

    history_.push_back("Released " + seatLabel(*seat) + " (" + seat->occupant->booking + ")");
    seat->occupant.reset();
    return true;
}

void SeatAllocator::printReport(std::ostream& output, const std::deque<Passenger>& waiting) const {
    output << "Aircraft: " << model_ << "\n\nAssigned seats:\n";
    std::size_t businessOccupied = 0;
    std::size_t economyOccupied = 0;
    for (auto seat = seats_.begin(); seat != seats_.end(); ++seat) {
        if (!seat->occupant) {
            continue;
        }
        output << "  " << seatLabel(*seat) << " [" << className(seat->serviceClass)
               << ", " << typeName(seat->type) << "] " << seat->occupant->booking
               << ' ' << seat->occupant->name << '\n';
        if (seat->serviceClass == ServiceClass::Business) {
            ++businessOccupied;
        } else {
            ++economyOccupied;
        }
    }
    const auto occupied = businessOccupied + economyOccupied;
    if (occupied == 0) {
        output << "  (none)\n";
    }

    output << "\nWaiting list (" << waiting.size() << "):\n";
    for (auto passenger = waiting.begin(); passenger != waiting.end(); ++passenger) {
        output << "  " << passenger->booking << ' ' << passenger->name
               << " [" << className(passenger->serviceClass) << "]\n";
    }
    if (waiting.empty()) {
        output << "  (none)\n";
    }

    const double percent = 100.0 * static_cast<double>(occupied)
                         / static_cast<double>(seats_.size());
    const auto originalFlags = output.flags();
    const auto originalPrecision = output.precision();
    output << "\nOccupancy: " << occupied << '/' << seats_.size() << " ("
           << std::fixed << std::setprecision(2) << percent << "%)\n";
    output.flags(originalFlags);
    output.precision(originalPrecision);
    output << "Occupied BUSINESS: " << businessOccupied
           << "\nOccupied ECONOMY: " << economyOccupied << "\nFirst 10 free seats:";
    std::size_t printed = 0;
    for (auto seat = seats_.begin(); seat != seats_.end() && printed < 10; ++seat) {
        if (!seat->occupant) {
            output << ' ' << seatLabel(*seat);
            ++printed;
        }
    }
    if (printed == 0) {
        output << " (none)";
    }

    output << "\n\nSeating history:\n";
    for (auto entry = history_.begin(); entry != history_.end(); ++entry) {
        output << "  " << *entry << '\n';
    }
    if (history_.empty()) {
        output << "  (none)\n";
    }
}

void demonstrateIteratorInvalidation(std::ostream& output) {
    std::vector<int> values{10, 20};
    auto first = values.begin();
    const auto oldCapacity = values.capacity();
    output << "\nVector iterator demo:\n"
           << "  Before reserve: first = " << *first << ", capacity = " << oldCapacity << '\n';

    values.reserve(oldCapacity + 1);
    // Reallocation invalidated the old iterator. Obtain a new one before reading.
    first = values.begin();
    output << "  After reserve: first = " << *first << ", capacity = " << values.capacity() << '\n';
}
