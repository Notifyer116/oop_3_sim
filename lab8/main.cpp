#include "cabin.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>

using namespace std;

void printReport(const Cabin& cabin) {
    cout << "Aircraft: " << cabin.model << "\n\nAssigned seats:\n";
    int business = 0, economy = 0, total = 0;
    vector<string> freeSeats;
    for (const Block& block : cabin.blocks) {
        for (const Seat& seat : block) {
            ++total;
            if (!seat.occupied()) {
                if (freeSeats.size() < 10) freeSeats.push_back(seat.number());
                continue;
            }
            cout << seat.number() << ' ' << seat.booking << ' ' << seat.name << '\n';
            if (seat.serviceClass == "BUSINESS") ++business;
            else ++economy;
        }
    }

    cout << "\nWaiting list (" << cabin.waiting.size() << "):\n";
    for (const Passenger& p : cabin.waiting)
        cout << p.booking << ' ' << p.name << '\n';

    double percent = 100.0 * (business + economy) / total;
    cout << "\nBUSINESS: " << business << "\nECONOMY: " << economy
         << "\nOccupancy: " << fixed << setprecision(2) << percent << "%\n";
    cout << "First 10 free seats:";
    if (freeSeats.empty()) cout << " none";
    for (const string& number : freeSeats) cout << ' ' << number;

    cout << "\n\nHistory:\n";
    for (const string& entry : cabin.history) cout << entry << '\n';
}

void iteratorExample() {
    vector<string> seats{"5A", "5B", "5C"};
    auto it = seats.begin();
    cout << "\nIterator demo: " << *it;
    // erase делает старую позицию недействительной и возвращает следующую.
    it = seats.erase(it);
    cout << " -> " << *it << '\n';
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        cerr << "Usage: seat_allocator A321|A350|B777 passengers.txt\n";
        return 1;
    }

    Cabin cabin;
    if (!buildCabin(cabin, argv[1])) {
        cerr << "Unknown aircraft: " << argv[1] << '\n';
        return 1;
    }
    ifstream file(argv[2]);
    if (!file) {
        cerr << "Cannot open file: " << argv[2] << '\n';
        return 1;
    }

    seatPassengers(cabin, file);
    printReport(cabin);
    iteratorExample();
}
