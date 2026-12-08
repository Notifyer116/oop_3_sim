#include "seat_allocator.hpp"

#include <exception>
#include <fstream>
#include <iostream>

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <A321|A350|B777> <passengers.txt>\n";
        return 1;
    }

    try {
        SeatAllocator allocator(argv[1]);
        std::ifstream input(argv[2]);
        if (!input) {
            std::cerr << "Cannot open passenger file: " << argv[2] << '\n';
            return 1;
        }

        auto passengers = readPassengers(input);
        allocator.allocate(passengers);
        allocator.printReport(std::cout, passengers);
        demonstrateIteratorInvalidation(std::cout);
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
