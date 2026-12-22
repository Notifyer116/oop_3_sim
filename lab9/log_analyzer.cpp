#include "log_analyzer.hpp"

#include <algorithm>
#include <functional>
#include <istream>
#include <ostream>
#include <tuple>
#include <utility>
#include <vector>

bool RequestKey::operator<(const RequestKey& other) const {
    return std::tie(method, path) < std::tie(other.method, other.path);
}

bool RequestKey::operator==(const RequestKey& other) const {
    return method == other.method && path == other.path;
}

std::size_t RequestKeyHash::operator()(const RequestKey& key) const {
    const std::hash<std::string> hash;
    return hash(key.method) ^ (hash(key.path) << 1);
}

void LogAnalyzer::readLog(std::istream& input) {
    std::string ip;
    RequestKey key;
    int status;
    std::uint64_t bytes;
    while (input >> ip >> key.method >> key.path >> status >> bytes) {
        // добавляем IP в отсортированное множество только при первом появлении
        if (seenIps.insert(ip).second) {
            orderedIps.insert(ip);
        }
        ++totalRequests;
        ++requestsByStatus[status];
        ++requestsByPath[key.path];
        ++requestsByIp[ip];
        bytesByIp[ip] += bytes;
        ++requestsByKey[key];
    }
}

static auto topTen(const std::unordered_map<std::string, std::size_t>& counts) {
    // сортируем пары по счетчику, при равенстве сравниваем ключи
    std::vector<std::pair<std::string, std::size_t>> ranking(counts.begin(), counts.end());
    std::sort(ranking.begin(), ranking.end(), [](const auto& left, const auto& right) {
        if (left.second != right.second) {
            return left.second > right.second;
        }
        return left.first < right.first;
    });
    if (ranking.size() > 10) {
        ranking.resize(10);
    }
    return ranking;
}

void LogAnalyzer::writeReport(std::ostream& out) const {
    out << "Total requests: " << totalRequests << "\nUnique IPs: " << orderedIps.size() << '\n';

    out << "\nRequests by status:\n";
    for (const auto& [status, count] : requestsByStatus) {
        out << status << ' ' << count << '\n';
    }

    out << "\nFirst 10 sorted IPs:\n";
    std::size_t shown = 0;
    for (const auto& ip : orderedIps) {
        if (shown++ == 10) {
            break;
        }
        out << ip << '\n';
    }

    out << "\nTop 10 resources (path requests):\n";
    for (const auto& [path, count] : topTen(requestsByPath)) {
        out << path << ' ' << count << '\n';
    }

    const auto topClients = topTen(requestsByIp);
    out << "\nTop 10 clients (IP requests):\n";
    for (const auto& [ip, count] : topClients) {
        out << ip << ' ' << count << '\n';
    }
    out << "\nResponse bytes for top 5 clients:\n";
    for (std::size_t rank = 0; rank < std::min<std::size_t>(5, topClients.size()); ++rank) {
        const auto& ip = topClients[rank].first;
        out << ip << ' ' << bytesByIp.at(ip) << '\n';
    }

    out << "\nAll resources (path requests):\n";
    for (const auto& [path, count] : requestsByPath) {
        out << path << ' ' << count << '\n';
    }
    out << "\nAll clients (IP requests bytes):\n";
    for (const auto& [ip, count] : requestsByIp) {
        out << ip << ' ' << count << ' ' << bytesByIp.at(ip) << '\n';
    }

    out << "\nMethod + path (hash iteration):\n";
    for (const auto& [key, count] : requestsByKey) {
        out << key.method << ' ' << key.path << ' ' << count << '\n';
    }

    // ищем начало группы GET в дереве и берем до пяти путей подряд
    const std::map<RequestKey, std::size_t> orderedRequests(
        requestsByKey.begin(), requestsByKey.end());
    out << "\nGET paths (ordered lookup, up to 5):\n";
    shown = 0;
    for (auto it = orderedRequests.lower_bound({"GET", ""});
         it != orderedRequests.end() && it->first.method == "GET" && shown < 5;
         ++it, ++shown) {
        const auto& [key, count] = *it;
        out << key.method << ' ' << key.path << ' ' << count << '\n';
    }
}
