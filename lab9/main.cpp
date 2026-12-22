#include "analyzer.hpp"

#include <fstream>
#include <iostream>
#include <sstream>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " access.log\n";
        return 1;
    }

    std::ifstream input(argv[1]);
    if (!input) {
        std::cerr << "Cannot open " << argv[1] << '\n';
        return 1;
    }

    Statistics stats;
    Request request;
    while (readRequest(input, request)) {
        addRequest(stats, request);
    }
    if (input.bad() || !input.eof()) {
        std::cerr << "Cannot read the log\n";
        return 1;
    }

    std::ostringstream report;
    writeReport(report, stats);
    std::cout << report.str();

    std::ofstream file("report.txt");
    file << report.str();
    file.close();
    if (!file) {
        std::cerr << "Cannot save report.txt\n";
        return 1;
    }
}
