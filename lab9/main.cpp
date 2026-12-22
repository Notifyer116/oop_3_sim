#include "log_analyzer.hpp"

#include <fstream>
#include <iostream>
#include <sstream>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: log_analyzer <access.log>\n";
        return 1;
    }

    std::ifstream input(argv[1]);
    if (!input) {
        std::cerr << "Cannot open " << argv[1] << '\n';
        return 1;
    }

    LogAnalyzer analyzer;
    analyzer.readLog(input);
    if (input.bad() || !input.eof()) {
        std::cerr << "Cannot read " << argv[1] << '\n';
        return 1;
    }

    // формируем текст один раз для файла и консоли
    std::ostringstream report;
    analyzer.writeReport(report);
    const auto text = report.str();
    std::ofstream output("report.txt");
    output << text;
    output.close();
    if (!output) {
        std::cerr << "Cannot write report.txt\n";
        return 1;
    }
    std::cout << text;
}
