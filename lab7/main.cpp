#include "statement.hpp"

#include <iostream>

std::vector<std::string> parseCommandLine(int argc, char* argv[]) {
    return {argv + 1, argv + argc};
}

int main(int argc, char* argv[]) {
    const auto paths = parseCommandLine(argc, argv);
    if (paths.empty()) {
        std::cout << "Usage: " << argv[0]
                  << " valid_statement.txt missing_statement.txt"
                     " mixed_statement.txt edge_cases_statement.txt\n";
        return 0;
    }

    bool fileError = false;
    for (const auto& path : paths) {
        try {
            const auto report = importStatement(path);
            printImportReport(std::cout, path, report);
        } catch (const std::runtime_error& error) {
            std::cerr << "File error: " << error.what() << '\n';
            fileError = true;
        }
    }
    return fileError ? 1 : 0;
}
