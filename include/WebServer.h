#ifndef CPMS_WEB_SERVER_H
#define CPMS_WEB_SERVER_H

#include <functional>
#include <map>
#include <string>

namespace cpms {

struct HttpRequest {
    std::string method;
    std::string path;
    std::string query;
    std::map<std::string, std::string> headers;  // lowercase keys
    std::map<std::string, std::string> cookies;
    std::string body;

    std::string getCookie(const std::string& name) const;
};

struct HttpResponse {
    int statusCode{200};
    std::string statusText{"OK"};
    std::string contentType{"application/json; charset=utf-8"};
    std::string body;
    std::map<std::string, std::string> extraHeaders;

    static HttpResponse json(int code, const std::string& jsonBody);
    static HttpResponse text(int code, const std::string& contentType, const std::string& content);
};

// Lightweight zero-dependency HTTP/1.1 server (POSIX + Windows Winsock2)
class SimpleHttpServer {
public:
    using Handler = std::function<HttpResponse(const HttpRequest&)>;

private:
    int port_;
    Handler handler_;
    bool running_{false};

    static HttpRequest parseRequest(const std::string& raw);
    static std::string serializeResponse(const HttpResponse& res);

public:
    SimpleHttpServer(int port, Handler handler);
    ~SimpleHttpServer();

    // Blocking server loop (Ctrl+C to stop)
    bool start();
    void stop();

    // Direct request dispatch for automated HTTP/WebController testing without opening a port
    HttpResponse dispatchForTest(const HttpRequest& req) const;
};

// Minimal JSON helpers (no external JSON library required)
namespace json {
std::string escape(const std::string& s);
std::string quote(const std::string& s);
std::map<std::string, std::string> parseFlatObject(const std::string& body);
std::string getString(const std::map<std::string, std::string>& obj,
                      const std::string& key,
                      const std::string& fallback = "");
bool getBool(const std::map<std::string, std::string>& obj,
             const std::string& key,
             bool fallback = false);
int getInt(const std::map<std::string, std::string>& obj,
           const std::string& key,
           int fallback = 0);
}  // namespace json

}  // namespace cpms

#endif  // CPMS_WEB_SERVER_H
