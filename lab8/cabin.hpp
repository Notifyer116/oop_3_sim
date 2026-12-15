#pragma once

#include <deque>
#include <istream>
#include <list>
#include <string>
#include <vector>

struct Passenger {
    std::string booking, name, serviceClass, preference, requestedSeat, groupId;
};

struct Seat {
    int row;
    char letter;
    std::string serviceClass, type;
    std::string booking, name;

    bool occupied() const { return !booking.empty(); }
    std::string number() const { return std::to_string(row) + letter; }
};

// Один блок состоит из соседних кресел одного ряда без проходов.
using Block = std::vector<Seat>;

struct Cabin {
    std::string model;
    std::vector<Block> blocks;
    std::deque<Passenger> waiting;
    std::list<std::string> history;
};

bool buildCabin(Cabin& cabin, const std::string& code);
void seatPassengers(Cabin& cabin, std::istream& input);
bool releaseSeat(Cabin& cabin, const std::string& number);
