#pragma once

#include <cstddef>
#include <deque>
#include <iosfwd>
#include <list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

enum class ServiceClass { Business, Economy };
enum class SeatType { Window, Aisle, Middle };
enum class Preference { Window, Aisle, Middle, Together, Any };
enum class SeatingStatus { Pending, Assigned, Waiting };

struct Passenger {
    std::string booking;
    std::string name;
    ServiceClass serviceClass;
    Preference preference;
    std::string requestedSeat;
    std::string groupId;
    SeatingStatus status = SeatingStatus::Pending;
};

struct Occupant {
    std::string booking;
    std::string name;
};

struct Seat {
    int row;
    char letter;
    std::size_t block;
    ServiceClass serviceClass;
    SeatType type;
    std::optional<Occupant> occupant;
};

class SeatAllocator {
public:
    explicit SeatAllocator(std::string_view aircraftCode);

    void allocate(std::deque<Passenger>& passengers);
    bool releaseSeat(int row, char letter);
    void printReport(std::ostream& output, const std::deque<Passenger>& waiting) const;

private:
    using SeatIterator = std::vector<Seat>::iterator;

    void appendRows(int firstRow, int lastRow, ServiceClass serviceClass,
                    std::span<const std::string_view> blocks);
    SeatIterator findSeat(int row, char letter);
    SeatIterator findFreeSeat(ServiceClass serviceClass, Preference preference);
    SeatIterator findAdjacentSeats(ServiceClass serviceClass, std::size_t count);
    void assign(Seat& seat, Passenger& passenger);
    void wait(Passenger& passenger, std::string_view reason);
    void allocateRequested(Passenger& passenger);
    void allocateGroup(Passenger& first, std::deque<Passenger>& passengers);

    std::string_view model_;
    std::vector<Seat> seats_;
    std::list<std::string> history_;
};

std::deque<Passenger> readPassengers(std::istream& input);
void demonstrateIteratorInvalidation(std::ostream& output);
