#ifndef CPMS_WEB_CONTROLLER_H
#define CPMS_WEB_CONTROLLER_H

#include <chrono>
#include <map>
#include <memory>
#include <string>

#include "Services.h"
#include "WebServer.h"

namespace cpms {

struct WebSession {
    std::string token;
    std::string userId;
    std::chrono::steady_clock::time_point lastActivity;
};

// MVC Web Controller: routes HTTP requests & enforces 15-min NFR2 session timeout and RBAC
class WebController {
private:
    std::shared_ptr<AuthService> authService_;
    std::shared_ptr<VehicleService> vehicleService_;
    std::shared_ptr<PermitService> permitService_;
    std::shared_ptr<ParkingService> parkingService_;
    std::shared_ptr<GateService> gateService_;
    std::shared_ptr<ViolationService> violationService_;
    std::shared_ptr<ReportService> reportService_;
    std::shared_ptr<INotificationService> notificationService_;
    std::string webRoot_;

    std::map<std::string, WebSession> sessions_;
    int sessionCounter_{0};

    std::shared_ptr<User> resolveSessionUser(const HttpRequest& req, bool& expiredFlag);
    std::string createSession(const std::string& userId);
    HttpResponse serveStaticFile(const std::string& relPath, const std::string& contentType) const;

    // JSON serializers for domain models
    static std::string userToJson(const std::shared_ptr<User>& u);
    static std::string vehicleToJson(const Vehicle& v);
    static std::string permitToJson(const std::shared_ptr<Permit>& p);
    static std::string spaceToJson(const ParkingSpace& s);
    static std::string violationToJson(const Violation& v);
    static std::string paymentToJson(const Payment& p);

public:
    WebController(std::shared_ptr<AuthService> authService,
                  std::shared_ptr<VehicleService> vehicleService,
                  std::shared_ptr<PermitService> permitService,
                  std::shared_ptr<ParkingService> parkingService,
                  std::shared_ptr<GateService> gateService,
                  std::shared_ptr<ViolationService> violationService,
                  std::shared_ptr<ReportService> reportService,
                  std::shared_ptr<INotificationService> notificationService,
                  const std::string& webRoot = "web");

    HttpResponse handleRequest(const HttpRequest& req);
    void simulateSessionIdleMinutes(const std::string& token, int minutes);
};

}  // namespace cpms

#endif  // CPMS_WEB_CONTROLLER_H
