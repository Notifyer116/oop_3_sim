#include "cabin.hpp"
#include <array>
#include <sstream>

using namespace std;

// В ряду до трёх блоков. Для A321 третья строка массива пустая.
void addRows(Cabin& cabin, int first, int last, const string& serviceClass,
             const array<string, 3>& layout) {
    char rightWindow = layout[2].empty() ? layout[1].back() : layout[2].back();
    for (int row = first; row <= last; ++row) {
        for (const string& letters : layout) {
            if (letters.empty()) continue;
            Block block;
            for (char letter : letters) {
                string type = "MIDDLE";
                if (letter == 'A' || letter == rightWindow)
                    type = "WINDOW";
                else if (letter == letters.front() || letter == letters.back())
                    type = "AISLE";
                block.push_back({row, letter, serviceClass, type, "", ""});
            }
            cabin.blocks.push_back(block);
        }
    }
}

bool buildCabin(Cabin& cabin, const string& code) {
    if (code == "A321") {
        cabin.model = "Airbus A321";
        addRows(cabin, 1, 4, "BUSINESS", {"AC", "DF", ""});
        addRows(cabin, 5, 30, "ECONOMY", {"ABC", "DEF", ""});
    } else if (code == "A350") {
        cabin.model = "Airbus A350";
        addRows(cabin, 1, 8, "BUSINESS", {"AC", "DG", "HK"});
        addRows(cabin, 9, 40, "ECONOMY", {"ABC", "DEG", "HJK"});
    } else if (code == "B777") {
        cabin.model = "Boeing 777 (B777)";
        addRows(cabin, 1, 10, "BUSINESS", {"AC", "DG", "HK"});
        addRows(cabin, 11, 45, "ECONOMY", {"ABC", "DEFG", "HJK"});
    } else {
        return false;
    }
    return true;
}

void book(Cabin& cabin, Seat& seat, const Passenger& p) {
    seat.booking = p.booking;
    seat.name = p.name;
    cabin.history.push_back(p.booking + " -> " + seat.number());
}

bool releaseSeat(Cabin& cabin, const string& number) {
    for (Block& block : cabin.blocks) {
        for (Seat& seat : block) {
            if (seat.number() != number || !seat.occupied()) continue;
            cabin.history.push_back(seat.booking + " released " + number);
            seat.booking.clear();
            seat.name.clear();
            return true;
        }
    }
    return false;
}

void waitForSeat(Cabin& cabin, const Passenger& p, const string& reason) {
    cabin.waiting.push_back(p);
    cabin.history.push_back(p.booking + " -> WAIT (" + reason + ")");
}

void seatOne(Cabin& cabin, const Passenger& p) {
    for (Block& block : cabin.blocks) {
        for (Seat& seat : block) {
            if (seat.occupied() || seat.serviceClass != p.serviceClass) continue;
            if (!p.requestedSeat.empty()) {
                if (seat.number() != p.requestedSeat) continue;
            } else if (p.preference != "ANY" && p.preference != seat.type) {
                continue;
            }
            book(cabin, seat, p);
            return;
        }
    }
    waitForSeat(cabin, p, p.requestedSeat.empty() ? "no matching seat"
                                                  : p.requestedSeat + " unavailable");
}

bool seatGroup(Cabin& cabin, const vector<Passenger>& group) {
    if (group.size() < 2 || group.size() > 3) return false;
    for (Block& block : cabin.blocks) {
        // Сначала проверяем все места, затем занимаем их вместе.
        for (size_t start = 0; start + group.size() <= block.size(); ++start) {
            bool fits = true;
            for (size_t j = 0; j < group.size(); ++j) {
                const Seat& seat = block[start + j];
                if (seat.occupied() || seat.serviceClass != group[j].serviceClass) {
                    fits = false;
                    break;
                }
            }
            if (fits) {
                for (size_t j = 0; j < group.size(); ++j)
                    book(cabin, block[start + j], group[j]);
                return true;
            }
        }
    }
    return false;
}

Passenger parseLine(const string& line) {
    istringstream fields(line);
    Passenger p;
    getline(fields, p.booking, ',');
    getline(fields, p.name, ',');
    getline(fields, p.serviceClass, ',');
    getline(fields, p.preference, ',');
    getline(fields, p.requestedSeat, ',');
    getline(fields, p.groupId);
    return p;
}

void seatPassengers(Cabin& cabin, istream& input) {
    deque<Passenger> pending;
    vector<Passenger> singles;
    string line;
    getline(input, line); // Заголовок CSV
    while (getline(input, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        Passenger p = parseLine(line);
        if (!p.requestedSeat.empty()) seatOne(cabin, p);
        else if (p.preference == "TOGETHER") pending.push_back(p);
        else singles.push_back(p);
    }

    while (!pending.empty()) {
        Passenger first = pending.front();
        pending.pop_front();
        if (first.groupId.empty()) {
            waitForSeat(cabin, first, "missing group ID");
            continue;
        }

        vector<Passenger> group{first};
        for (auto it = pending.begin(); it != pending.end();) {
            if (it->groupId == first.groupId) {
                group.push_back(*it);
                it = pending.erase(it);
            } else {
                ++it;
            }
        }
        if (!seatGroup(cabin, group)) {
            for (const Passenger& p : group)
                waitForSeat(cabin, p, "no adjacent seats for " + first.groupId);
        }
    }

    for (const Passenger& p : singles) seatOne(cabin, p);
}
