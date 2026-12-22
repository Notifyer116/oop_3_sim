#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>

struct RequestKey {
    std::string method;
    std::string path;

    bool operator<(const RequestKey& other) const;
    bool operator==(const RequestKey& other) const;
};

struct RequestKeyHash {
    std::size_t operator()(const RequestKey& key) const;
};

class LogAnalyzer {
public:
    void readLog(std::istream& input);
    void writeReport(std::ostream& out) const;

private:
    std::size_t totalRequests = 0;
    std::set<std::string> orderedIps;
    std::unordered_set<std::string> seenIps;
    std::map<int, std::size_t> requestsByStatus;
    std::unordered_map<std::string, std::size_t> requestsByPath;
    std::unordered_map<std::string, std::size_t> requestsByIp;
    std::unordered_map<std::string, std::uint64_t> bytesByIp;
    std::unordered_map<RequestKey, std::size_t, RequestKeyHash> requestsByKey;
};
