#include "analyzer.hpp"

#include <algorithm>
#include <functional>
#include <istream>
#include <ostream>
#include <utility>
#include <vector>

bool Route::operator<(const Route& other) const {
    if (path != other.path) {
        return path < other.path;
    }
    return method < other.method;
}

bool Route::operator==(const Route& other) const {
    return method == other.method && path == other.path;
}

std::size_t RouteHash::operator()(const Route& route) const {
    std::hash<std::string> hash;
    return hash(route.method) ^ (hash(route.path) << 1);
}

bool readRequest(std::istream& input, Request& request) {
    input >> request.ip >> request.method >> request.path
          >> request.status >> request.bytes;
    return !input.fail();
}

void addRequest(Statistics& stats, const Request& request) {
    ++stats.total;

    // insert возвращает true во втором поле пары только для нового IP.
    if (stats.seenIps.insert(request.ip).second) {
        stats.sortedIps.insert(request.ip);
    }

    ++stats.byStatus[request.status];
    ++stats.byPath[request.path];
    ++stats.byIp[request.ip];
    stats.bytesByIp[request.ip] += request.bytes;
    ++stats.byRoute[{request.method, request.path}];
}

using Entry = std::pair<std::string, std::size_t>;

bool moreRequests(const Entry& left, const Entry& right) {
    if (left.second != right.second) {
        return left.second > right.second;
    }
    return left.first < right.first;
}

std::vector<Entry> top10(const Counts& counts) {
    std::vector<Entry> result(counts.begin(), counts.end());
    std::sort(result.begin(), result.end(), moreRequests);
    if (result.size() > 10) {
        result.resize(10);
    }
    return result;
}

void writeReport(std::ostream& out, const Statistics& stats) {
    out << "Total requests: " << stats.total << '\n';
    out << "Unique IPs: " << stats.sortedIps.size() << '\n';

    out << "\nHTTP status codes (map):\n";
    for (const auto& [status, count] : stats.byStatus) {
        out << status << ' ' << count << '\n';
    }

    out << "\nFirst 10 IPs (set, sorted):\n";
    int shown = 0;
    for (const auto& ip : stats.sortedIps) {
        out << ip << '\n';
        if (++shown == 10) break;
    }

    out << "\nFirst 10 IPs (unordered_set, unspecified order):\n";
    shown = 0;
    for (const auto& ip : stats.seenIps) {
        out << ip << '\n';
        if (++shown == 10) break;
    }

    out << "\nTop 10 resources by requests:\n";
    for (const auto& [path, count] : top10(stats.byPath)) {
        out << path << ' ' << count << '\n';
    }

    const auto clients = top10(stats.byIp);
    out << "\nTop 10 clients by requests:\n";
    for (const auto& [ip, count] : clients) {
        out << ip << ' ' << count << '\n';
    }

    // Для вывода упорядочиваем маршруты по пути, затем по методу.
    std::map<Route, std::size_t> routes(stats.byRoute.begin(), stats.byRoute.end());
    out << "\nFirst 10 routes (method, path, requests):\n";
    shown = 0;
    for (const auto& [route, count] : routes) {
        out << route.method << ' ' << route.path << ' ' << count << '\n';
        if (++shown == 10) break;
    }

    out << "\nResponse bytes for top 5 clients by requests:\n";
    for (std::size_t i = 0; i < clients.size() && i < 5; ++i) {
        const auto& ip = clients[i].first;
        out << ip << ' ' << stats.bytesByIp.at(ip) << '\n';
    }
}
