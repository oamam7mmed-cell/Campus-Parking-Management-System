#include "WebServer.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <iostream>
#include <sstream>

#include "Security.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using SocketHandle = SOCKET;
static constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
static void closeSocket(SocketHandle s) { closesocket(s); }
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using SocketHandle = int;
static constexpr SocketHandle kInvalidSocket = -1;
static void closeSocket(SocketHandle s) { close(s); }
#endif

namespace cpms {

// ============================================================================
// HttpRequest & HttpResponse
// ============================================================================

std::string HttpRequest::getCookie(const std::string& name) const {
    auto it = cookies.find(name);
    return it == cookies.end() ? "" : it->second;
}

static std::string statusPhrase(int code) {
    switch (code) {
        case 200: return "OK";
        case 201: return "Created";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 500: return "Internal Server Error";
        default: return "OK";
    }
}

HttpResponse HttpResponse::json(int code, const std::string& jsonBody) {
    HttpResponse r;
    r.statusCode = code;
    r.statusText = statusPhrase(code);
    r.contentType = "application/json; charset=utf-8";
    r.body = jsonBody;
    return r;
}

HttpResponse HttpResponse::text(int code, const std::string& contentType, const std::string& content) {
    HttpResponse r;
    r.statusCode = code;
    r.statusText = statusPhrase(code);
    r.contentType = contentType;
    r.body = content;
    return r;
}

// ============================================================================
// Minimal JSON Helpers
// ============================================================================

namespace json {

std::string escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    out += ' ';
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    return out;
}

std::string quote(const std::string& s) {
    return "\"" + escape(s) + "\"";
}

// Parses a flat JSON object {"key":"val", "num":123, "flag":true}
std::map<std::string, std::string> parseFlatObject(const std::string& body) {
    std::map<std::string, std::string> result;
    size_t i = 0;
    size_t n = body.size();

    auto skipWs = [&]() {
        while (i < n && std::isspace(static_cast<unsigned char>(body[i]))) ++i;
    };

    auto parseStr = [&]() -> std::string {
        std::string out;
        if (i >= n || body[i] != '"') return out;
        ++i;  // skip opening quote
        while (i < n && body[i] != '"') {
            if (body[i] == '\\' && i + 1 < n) {
                ++i;
                switch (body[i]) {
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    default: out += body[i]; break;
                }
            } else {
                out += body[i];
            }
            ++i;
        }
        if (i < n && body[i] == '"') ++i;  // skip closing quote
        return out;
    };

    skipWs();
    if (i >= n || body[i] != '{') return result;
    ++i;

    while (i < n) {
        skipWs();
        if (i >= n || body[i] == '}') break;
        if (body[i] == ',') {
            ++i;
            continue;
        }
        if (body[i] != '"') break;
        std::string key = parseStr();
        skipWs();
        if (i >= n || body[i] != ':') break;
        ++i;
        skipWs();
        std::string val;
        if (i < n && body[i] == '"') {
            val = parseStr();
        } else {
            size_t start = i;
            while (i < n && body[i] != ',' && body[i] != '}' &&
                   !std::isspace(static_cast<unsigned char>(body[i]))) {
                ++i;
            }
            val = body.substr(start, i - start);
            if (val == "null") val = "";
        }
        result[key] = val;
    }
    return result;
}

std::string getString(const std::map<std::string, std::string>& obj,
                      const std::string& key,
                      const std::string& fallback) {
    auto it = obj.find(key);
    return it == obj.end() ? fallback : it->second;
}

bool getBool(const std::map<std::string, std::string>& obj,
             const std::string& key,
             bool fallback) {
    auto it = obj.find(key);
    if (it == obj.end()) return fallback;
    std::string v = utils::toLower(utils::trim(it->second));
    if (v == "true" || v == "1" || v == "yes") return true;
    if (v == "false" || v == "0" || v == "no") return false;
    return fallback;
}

int getInt(const std::map<std::string, std::string>& obj,
           const std::string& key,
           int fallback) {
    auto it = obj.find(key);
    if (it == obj.end() || it->second.empty()) return fallback;
    try {
        return std::stoi(it->second);
    } catch (...) {
        return fallback;
    }
}

}  // namespace json

// ============================================================================
// SimpleHttpServer
// ============================================================================

SimpleHttpServer::SimpleHttpServer(int port, Handler handler)
    : port_(port), handler_(std::move(handler)) {}

SimpleHttpServer::~SimpleHttpServer() { stop(); }

HttpRequest SimpleHttpServer::parseRequest(const std::string& raw) {
    HttpRequest req;
    size_t headerEnd = raw.find("\r\n\r\n");
    std::string headerPart = (headerEnd == std::string::npos) ? raw : raw.substr(0, headerEnd);
    if (headerEnd != std::string::npos) {
        req.body = raw.substr(headerEnd + 4);
    }

    std::istringstream iss(headerPart);
    std::string requestLine;
    if (std::getline(iss, requestLine)) {
        if (!requestLine.empty() && requestLine.back() == '\r') requestLine.pop_back();
        std::istringstream rl(requestLine);
        std::string target;
        rl >> req.method >> target;
        size_t qPos = target.find('?');
        if (qPos != std::string::npos) {
            req.path = target.substr(0, qPos);
            req.query = target.substr(qPos + 1);
        } else {
            req.path = target;
        }
    }

    std::string line;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string k = utils::toLower(utils::trim(line.substr(0, colon)));
            std::string v = utils::trim(line.substr(colon + 1));
            req.headers[k] = v;
        }
    }

    auto cookieIt = req.headers.find("cookie");
    if (cookieIt != req.headers.end()) {
        std::istringstream cs(cookieIt->second);
        std::string pair;
        while (std::getline(cs, pair, ';')) {
            size_t eq = pair.find('=');
            if (eq != std::string::npos) {
                req.cookies[utils::trim(pair.substr(0, eq))] = utils::trim(pair.substr(eq + 1));
            }
        }
    }
    return req;
}

std::string SimpleHttpServer::serializeResponse(const HttpResponse& res) {
    std::ostringstream oss;
    oss << "HTTP/1.1 " << res.statusCode << " " << res.statusText << "\r\n";
    oss << "Content-Type: " << res.contentType << "\r\n";
    oss << "Content-Length: " << res.body.size() << "\r\n";
    oss << "Connection: close\r\n";
    oss << "Cache-Control: no-store\r\n";
    for (const auto& [k, v] : res.extraHeaders) {
        oss << k << ": " << v << "\r\n";
    }
    oss << "\r\n" << res.body;
    return oss.str();
}

HttpResponse SimpleHttpServer::dispatchForTest(const HttpRequest& req) const {
    return handler_(req);
}

bool SimpleHttpServer::start() {
#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "[ERROR] WSAStartup failed.\n";
        return false;
    }
#endif

    SocketHandle serverSock = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSock == kInvalidSocket) {
        std::cerr << "[ERROR] Could not create socket.\n";
        return false;
    }

    int opt = 1;
#ifdef _WIN32
    setsockopt(serverSock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));
#else
    setsockopt(serverSock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(static_cast<uint16_t>(port_));

    if (bind(serverSock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::cerr << "[ERROR] Could not bind to port " << port_ << ".\n";
        closeSocket(serverSock);
        return false;
    }

    if (listen(serverSock, 32) < 0) {
        std::cerr << "[ERROR] Could not listen on port " << port_ << ".\n";
        closeSocket(serverSock);
        return false;
    }

    running_ = true;
    while (running_) {
        sockaddr_in clientAddr{};
#ifdef _WIN32
        int clientLen = sizeof(clientAddr);
#else
        socklen_t clientLen = sizeof(clientAddr);
#endif
        SocketHandle clientSock =
            accept(serverSock, reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
        if (clientSock == kInvalidSocket) {
            if (!running_) break;
            continue;
        }

        // Read HTTP request (headers + optional Content-Length body)
        std::string raw;
        char buf[4096];
        size_t expectedTotal = 0;
        size_t headerEnd = std::string::npos;

        while (true) {
            int bytes = recv(clientSock, buf, sizeof(buf), 0);
            if (bytes <= 0) break;
            raw.append(buf, static_cast<size_t>(bytes));
            if (headerEnd == std::string::npos) {
                headerEnd = raw.find("\r\n\r\n");
                if (headerEnd != std::string::npos) {
                    // Check Content-Length
                    std::string lowerHdr = utils::toLower(raw.substr(0, headerEnd));
                    size_t clPos = lowerHdr.find("content-length:");
                    size_t contentLen = 0;
                    if (clPos != std::string::npos) {
                        size_t lineEnd = lowerHdr.find("\r\n", clPos);
                        std::string clVal = utils::trim(
                            lowerHdr.substr(clPos + 15, lineEnd - (clPos + 15)));
                        try {
                            contentLen = static_cast<size_t>(std::stoul(clVal));
                        } catch (...) {
                            contentLen = 0;
                        }
                    }
                    expectedTotal = headerEnd + 4 + contentLen;
                }
            }
            if (headerEnd != std::string::npos && raw.size() >= expectedTotal) {
                break;
            }
            if (raw.size() > 1024 * 1024) break;  // 1MB safety cap
        }

        if (!raw.empty()) {
            HttpRequest req = parseRequest(raw);
            HttpResponse res = handler_(req);
            std::string wire = serializeResponse(res);
            size_t sent = 0;
            while (sent < wire.size()) {
                int n = send(clientSock, wire.data() + sent,
                             static_cast<int>(wire.size() - sent), 0);
                if (n <= 0) break;
                sent += static_cast<size_t>(n);
            }
        }
        closeSocket(clientSock);
    }

    closeSocket(serverSock);
#ifdef _WIN32
    WSACleanup();
#endif
    return true;
}

void SimpleHttpServer::stop() { running_ = false; }

}  // namespace cpms
