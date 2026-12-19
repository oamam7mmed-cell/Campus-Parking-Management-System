#ifndef CPMS_SECURITY_H
#define CPMS_SECURITY_H

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <iomanip>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace cpms {

namespace utils {

inline std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) ++start;
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) --end;
    return s.substr(start, end - start);
}

inline std::string toUpper(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return out;
}

inline std::string toLower(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

inline std::string normalizeSpaces(const std::string& s) {
    std::istringstream iss(s);
    std::string word, result;
    while (iss >> word) {
        if (!result.empty()) result += ' ';
        result += toLower(word);
    }
    return result;
}

inline std::string generateId(const std::string& prefix) {
    static std::mt19937_64 rng(std::random_device{}());
    static const char* hex = "0123456789ABCDEF";
    std::uniform_int_distribution<int> dist(0, 15);
    std::string out = prefix + "-";
    for (int i = 0; i < 8; ++i) out += hex[dist(rng)];
    return out;
}

// Date utilities (YYYY-MM-DD)
inline std::string todayDate() {
    std::time_t t = std::time(nullptr);
    std::tm tmBuf{};
#ifdef _WIN32
    localtime_s(&tmBuf, &t);
#else
    localtime_r(&t, &tmBuf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%Y-%m-%d");
    return oss.str();
}

inline std::string nowTimestamp() {
    std::time_t t = std::time(nullptr);
    std::tm tmBuf{};
#ifdef _WIN32
    localtime_s(&tmBuf, &t);
#else
    localtime_r(&t, &tmBuf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

inline bool parseDate(const std::string& isoDate, std::tm& outTm) {
    if (isoDate.size() < 10) return false;
    std::tm tmVal{};
    std::istringstream iss(isoDate.substr(0, 10));
    iss >> std::get_time(&tmVal, "%Y-%m-%d");
    if (iss.fail()) return false;
    tmVal.tm_hour = 12;
    tmVal.tm_isdst = -1;
    outTm = tmVal;
    return true;
}

inline std::string addDays(const std::string& isoDate, int days) {
    std::tm tmVal{};
    if (!parseDate(isoDate, tmVal)) return isoDate;
    std::time_t t = std::mktime(&tmVal) + static_cast<std::time_t>(days) * 86400;
    std::tm res{};
#ifdef _WIN32
    localtime_s(&res, &t);
#else
    localtime_r(&t, &res);
#endif
    std::ostringstream oss;
    oss << std::put_time(&res, "%Y-%m-%d");
    return oss.str();
}

inline int daysBetween(const std::string& startIso, const std::string& endIso) {
    std::tm t1{}, t2{};
    if (!parseDate(startIso, t1) || !parseDate(endIso, t2)) return 0;
    double diff = std::difftime(std::mktime(&t2), std::mktime(&t1));
    return static_cast<int>(diff / 86400.0);
}

// Salted password hashing (NFR3: credentials stored as hashes, zero external deps)
inline std::string computeSaltedHash(const std::string& salt, const std::string& password) {
    std::string combined = salt + ":" + password;
    // 64-bit FNV-1a iterated stretching (1000 rounds) for prototype security
    uint64_t h1 = 14695981039346656037ULL;
    uint64_t h2 = 1099511628211ULL;
    for (int round = 0; round < 1000; ++round) {
        for (unsigned char c : combined) {
            h1 ^= c;
            h1 *= 1099511628211ULL;
            h2 ^= (c + static_cast<unsigned char>(round));
            h2 *= 14695981039346656037ULL;
        }
        h1 ^= (h2 >> 17);
    }
    std::ostringstream oss;
    oss << "cpms_hash$" << salt << "$" << std::hex << std::setfill('0')
        << std::setw(16) << h1 << std::setw(16) << h2;
    return oss.str();
}

inline std::string hashPassword(const std::string& password) {
    std::string salt = generateId("S").substr(2);
    return computeSaltedHash(salt, password);
}

inline bool verifyPassword(const std::string& storedHash, const std::string& plainPassword) {
    const std::string prefix = "cpms_hash$";
    if (storedHash.rfind(prefix, 0) != 0) return false;
    size_t secondDollar = storedHash.find('$', prefix.size());
    if (secondDollar == std::string::npos) return false;
    std::string salt = storedHash.substr(prefix.size(), secondDollar - prefix.size());
    return computeSaltedHash(salt, plainPassword) == storedHash;
}

// CSV escaping helpers for clean file persistence
inline std::string csvEscape(const std::string& field) {
    bool needsQuotes = field.find_first_of(",\"\n\r") != std::string::npos;
    if (!needsQuotes) return field;
    std::string out = "\"";
    for (char c : field) {
        if (c == '"') out += "\"\"";
        else out += c;
    }
    out += "\"";
    return out;
}

inline std::vector<std::string> csvParseLine(const std::string& line) {
    std::vector<std::string> fields;
    std::string cur;
    bool inQuotes = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (inQuotes) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    cur += '"';
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                cur += c;
            }
        } else {
            if (c == '"') {
                inQuotes = true;
            } else if (c == ',') {
                fields.push_back(cur);
                cur.clear();
            } else if (c != '\r') {
                cur += c;
            }
        }
    }
    fields.push_back(cur);
    return fields;
}

}  // namespace utils
}  // namespace cpms

#endif  // CPMS_SECURITY_H
