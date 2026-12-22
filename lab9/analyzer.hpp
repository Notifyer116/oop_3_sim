#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>

using IpAddress = unsigned int;
static_assert(std::numeric_limits<IpAddress>::digits == 32);

struct Request {
    IpAddress ip;
    std::string method;
    std::string path;
    int status;
    std::uint64_t bytes;
};

struct Route {
    std::string method;
    std::string path;

    bool operator<(const Route& other) const;
    bool operator==(const Route& other) const;
};

struct RouteHash {
    std::size_t operator()(const Route& route) const;
};

template <typename Key>
using Counts = std::unordered_map<Key, std::size_t>;

struct Statistics {
    std::size_t total = 0;
    std::set<IpAddress> sortedIps;
    std::unordered_set<IpAddress> seenIps;
    std::map<int, std::size_t> byStatus;
    Counts<std::string> byPath;
    Counts<IpAddress> byIp;
    std::unordered_map<IpAddress, std::uint64_t> bytesByIp;
    std::unordered_map<Route, std::size_t, RouteHash> byRoute;
};

bool readRequest(std::istream& input, Request& request);
void addRequest(Statistics& stats, const Request& request);
void writeReport(std::ostream& out, const Statistics& stats);
