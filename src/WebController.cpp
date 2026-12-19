#include "WebController.h"

#include <fstream>
#include <iomanip>
#include <sstream>

#include "Config.h"
#include "Security.h"

namespace cpms {

static std::string fmtMoney(double v) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << v;
    return oss.str();
}

WebController::WebController(std::shared_ptr<AuthService> authService,
                             std::shared_ptr<VehicleService> vehicleService,
                             std::shared_ptr<PermitService> permitService,
                             std::shared_ptr<ParkingService> parkingService,
                             std::shared_ptr<GateService> gateService,
                             std::shared_ptr<ViolationService> violationService,
                             std::shared_ptr<ReportService> reportService,
                             std::shared_ptr<INotificationService> notificationService,
                             const std::string& webRoot)
    : authService_(std::move(authService)),
      vehicleService_(std::move(vehicleService)),
      permitService_(std::move(permitService)),
      parkingService_(std::move(parkingService)),
      gateService_(std::move(gateService)),
      violationService_(std::move(violationService)),
      reportService_(std::move(reportService)),
      notificationService_(std::move(notificationService)),
      webRoot_(webRoot) {}

std::string WebController::createSession(const std::string& userId) {
    ++sessionCounter_;
    std::string raw = userId + ":" + std::to_string(sessionCounter_) + ":" + utils::nowTimestamp();
    std::string token = "cpms_" + utils::hashPassword(raw).substr(0, 24);
    // Strip any '$' so cookie stays clean
    for (char& c : token) {
        if (c == '$' || c == ';') c = '_';
    }
    sessions_[token] = WebSession{token, userId, std::chrono::steady_clock::now()};
    return token;
}

std::shared_ptr<User> WebController::resolveSessionUser(const HttpRequest& req, bool& expiredFlag) {
    expiredFlag = false;
    std::string token = req.getCookie("CPMS_SESSION");
    if (token.empty()) return nullptr;
    auto it = sessions_.find(token);
    if (it == sessions_.end()) return nullptr;

    auto elapsed = std::chrono::duration_cast<std::chrono::minutes>(
                       std::chrono::steady_clock::now() - it->second.lastActivity)
                       .count();
    if (elapsed >= Config::SESSION_TIMEOUT_MINUTES) {
        sessions_.erase(it);
        expiredFlag = true;
        return nullptr;
    }
    it->second.lastActivity = std::chrono::steady_clock::now();
    return authService_->getUser(it->second.userId);
}

void WebController::simulateSessionIdleMinutes(const std::string& token, int minutes) {
    auto it = sessions_.find(token);
    if (it != sessions_.end()) {
        it->second.lastActivity -= std::chrono::minutes(minutes);
    }
}

HttpResponse WebController::serveStaticFile(const std::string& relPath,
                                            const std::string& contentType) const {
    std::string fullPath = webRoot_ + "/" + relPath;
    std::ifstream in(fullPath, std::ios::binary);
    if (!in.is_open()) {
        return HttpResponse::text(404, "text/plain; charset=utf-8",
                                  "Static asset not found: " + fullPath +
                                      ". Run ./cpms from the project root directory.");
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return HttpResponse::text(200, contentType, ss.str());
}

// ============================================================================
// JSON Serializers
// ============================================================================

std::string WebController::userToJson(const std::shared_ptr<User>& u) {
    if (!u) return "null";
    std::ostringstream os;
    os << "{\"userId\":" << json::quote(u->getUserId())
       << ",\"fullName\":" << json::quote(u->getFullName())
       << ",\"email\":" << json::quote(u->getEmail())
       << ",\"role\":" << json::quote(toString(u->getRole())) << "}";
    return os.str();
}

std::string WebController::vehicleToJson(const Vehicle& v) {
    std::ostringstream os;
    os << "{\"plateNumber\":" << json::quote(v.getPlateNumber())
       << ",\"make\":" << json::quote(v.getMake())
       << ",\"model\":" << json::quote(v.getModel())
       << ",\"color\":" << json::quote(v.getColor())
       << ",\"ownerId\":" << json::quote(v.getOwnerId()) << "}";
    return os.str();
}

std::string WebController::permitToJson(const std::shared_ptr<Permit>& p) {
    std::ostringstream os;
    os << "{\"permitId\":" << json::quote(p->getPermitId())
       << ",\"permitType\":" << json::quote(p->getPermitType())
       << ",\"vehiclePlate\":" << json::quote(p->getVehiclePlate())
       << ",\"ownerId\":" << json::quote(p->getOwnerId())
       << ",\"zoneId\":" << json::quote(p->getZoneId())
       << ",\"issueDate\":" << json::quote(p->getIssueDate())
       << ",\"expiryDate\":" << json::quote(p->getExpiryDate())
       << ",\"status\":" << json::quote(toString(p->getStatus()))
       << ",\"fee\":" << fmtMoney(p->calculateFee())
       << ",\"rejectionReason\":" << json::quote(p->getRejectionReason()) << "}";
    return os.str();
}

std::string WebController::spaceToJson(const ParkingSpace& s) {
    std::ostringstream os;
    os << "{\"spaceId\":" << json::quote(s.getSpaceId())
       << ",\"spaceNumber\":" << json::quote(s.getSpaceNumber())
       << ",\"zoneId\":" << json::quote(s.getZoneId())
       << ",\"spaceType\":" << json::quote(s.getSpaceType())
       << ",\"status\":" << json::quote(toString(s.getStatus()))
       << ",\"reservedFor\":" << json::quote(s.getReservedFor()) << "}";
    return os.str();
}

std::string WebController::violationToJson(const Violation& v) {
    const Fine& f = v.getFine();
    std::ostringstream os;
    os << "{\"violationId\":" << json::quote(v.getViolationId())
       << ",\"vehiclePlate\":" << json::quote(v.getPlateNumber())
       << ",\"violationType\":" << json::quote(v.getViolationType())
       << ",\"timestamp\":" << json::quote(v.getTimestamp())
       << ",\"zoneId\":" << json::quote(v.getZoneId())
       << ",\"fineId\":" << json::quote(f.getFineId())
       << ",\"amount\":" << fmtMoney(f.getAmount())
       << ",\"dueDate\":" << json::quote(f.getDueDate())
       << ",\"status\":" << json::quote(toString(f.getStatus()))
       << ",\"appealReason\":" << json::quote(f.getAppealReason())
       << ",\"appealRef\":" << json::quote(f.getAppealRef()) << "}";
    return os.str();
}

std::string WebController::paymentToJson(const Payment& p) {
    std::ostringstream os;
    os << "{\"paymentId\":" << json::quote(p.getPaymentId())
       << ",\"fineId\":" << json::quote(p.getFineId())
       << ",\"userId\":" << json::quote(p.getUserId())
       << ",\"amount\":" << fmtMoney(p.getAmount())
       << ",\"paymentDate\":" << json::quote(p.getPaymentDate())
       << ",\"paymentMethod\":" << json::quote(p.getPaymentMethod())
       << ",\"transactionRef\":" << json::quote(p.getTransactionRef()) << "}";
    return os.str();
}

// ============================================================================
// HTTP Route Dispatcher
// ============================================================================

HttpResponse WebController::handleRequest(const HttpRequest& req) {
    // 1. Static Desktop Web UI Assets
    if (req.method == "GET") {
        if (req.path == "/" || req.path == "/index.html") {
            return serveStaticFile("index.html", "text/html; charset=utf-8");
        }
        if (req.path == "/styles.css") {
            return serveStaticFile("styles.css", "text/css; charset=utf-8");
        }
        if (req.path == "/app.js") {
            return serveStaticFile("app.js", "application/javascript; charset=utf-8");
        }
    }

    bool expired = false;
    auto user = resolveSessionUser(req, expired);

    auto unauthResponse = [&]() {
        std::string msg = expired
                              ? "Session expired after 15 minutes of inactivity. Please log in again."
                              : "Authentication required. Please log in.";
        return HttpResponse::json(
            401, "{\"ok\":false,\"expired\":" + std::string(expired ? "true" : "false") +
                     ",\"message\":" + json::quote(msg) + "}");
    };

    // 2. Public Endpoints (Auth + Visitor FR6)
    if (req.method == "GET" && req.path == "/api/me") {
        if (!user) {
            return HttpResponse::json(
                200, "{\"authenticated\":false,\"expired\":" +
                         std::string(expired ? "true" : "false") + ",\"user\":null}");
        }
        return HttpResponse::json(200, "{\"authenticated\":true,\"user\":" + userToJson(user) + "}");
    }

    if (req.method == "POST" && req.path == "/api/login") {
        auto body = json::parseFlatObject(req.body);
        auto [res, loggedIn] = authService_->authenticate(
            json::getString(body, "identifier"), json::getString(body, "password"));
        if (!res.ok || !loggedIn) {
            return HttpResponse::json(
                401, "{\"ok\":false,\"message\":" + json::quote(res.message) + "}");
        }
        std::string token = createSession(loggedIn->getUserId());
        auto httpRes = HttpResponse::json(
            200, "{\"ok\":true,\"message\":" + json::quote(res.message) +
                     ",\"user\":" + userToJson(loggedIn) + "}");
        httpRes.extraHeaders["Set-Cookie"] =
            "CPMS_SESSION=" + token + "; Path=/; HttpOnly; SameSite=Lax";
        return httpRes;
    }

    if (req.method == "POST" && req.path == "/api/logout") {
        std::string token = req.getCookie("CPMS_SESSION");
        if (!token.empty()) sessions_.erase(token);
        auto httpRes = HttpResponse::json(200, "{\"ok\":true,\"message\":\"Logged out.\"}");
        httpRes.extraHeaders["Set-Cookie"] = "CPMS_SESSION=; Path=/; Max-Age=0; HttpOnly";
        return httpRes;
    }

    // FR6 / UC10: Visitor Temporary Permit (No login required)
    if (req.method == "POST" && req.path == "/api/permits/temporary") {
        auto body = json::parseFlatObject(req.body);
        int days = json::getInt(body, "visitDays", 1);
        auto [res, permit] = permitService_->requestTemporaryPermit(
            json::getString(body, "visitorName"),
            json::getString(body, "phone"),
            json::getString(body, "plate"),
            json::getString(body, "model"),
            json::getString(body, "color"),
            days);
        return HttpResponse::json(
            res.ok ? 200 : 400,
            "{\"ok\":" + std::string(res.ok ? "true" : "false") +
                ",\"message\":" + json::quote(res.message) +
                (permit ? (",\"permit\":" + permitToJson(permit)) : "") + "}");
    }

    // 3. Authenticated Endpoints
    if (!user) return unauthResponse();

    // FR1 / UC2: Vehicles
    if (req.method == "GET" && req.path == "/api/vehicles") {
        auto list = (user->getRole() == UserRole::ParkingAdmin ||
                     user->getRole() == UserRole::SecurityOfficer)
                        ? vehicleService_->getAllVehicles()
                        : vehicleService_->getUserVehicles(user->getUserId());
        std::ostringstream os;
        os << "{\"ok\":true,\"vehicles\":[";
        for (size_t i = 0; i < list.size(); ++i) {
            if (i > 0) os << ",";
            os << vehicleToJson(list[i]);
        }
        os << "]}";
        return HttpResponse::json(200, os.str());
    }

    if (req.method == "POST" && req.path == "/api/vehicles") {
        auto body = json::parseFlatObject(req.body);
        auto [res, veh] = vehicleService_->registerVehicle(
            user->getUserId(),
            json::getString(body, "plate"),
            json::getString(body, "model"),
            json::getString(body, "color"),
            json::getString(body, "make"));
        return HttpResponse::json(
            res.ok ? 200 : 400,
            "{\"ok\":" + std::string(res.ok ? "true" : "false") +
                ",\"message\":" + json::quote(res.message) + "}");
    }

    // FR2 / FR3 / FR4 / UC3–UC7: Permits
    if (req.method == "GET" && req.path == "/api/permits") {
        bool allRoles = (user->getRole() == UserRole::ParkingAdmin ||
                         user->getRole() == UserRole::SecurityOfficer ||
                         user->getRole() == UserRole::UniversityManagement);
        auto list = allRoles ? permitService_->listAll()
                             : permitService_->listUserPermits(user->getUserId());
        std::ostringstream os;
        os << "{\"ok\":true,\"permits\":[";
        for (size_t i = 0; i < list.size(); ++i) {
            if (i > 0) os << ",";
            os << permitToJson(list[i]);
        }
        os << "]}";
        return HttpResponse::json(200, os.str());
    }

    if (req.method == "POST" && req.path == "/api/permits") {
        auto body = json::parseFlatObject(req.body);
        auto [res, permit] = permitService_->submitPermitRequest(
            user,
            json::getString(body, "plate"),
            json::getString(body, "model"),
            json::getString(body, "color"),
            json::getString(body, "zoneId", "Z1"),
            json::getInt(body, "durationDays", 120),
            json::getString(body, "semester", "Fall 2026"),
            json::getString(body, "department", "General"),
            json::getBool(body, "reservedAccess", false));
        return HttpResponse::json(
            res.ok ? 200 : 400,
            "{\"ok\":" + std::string(res.ok ? "true" : "false") +
                ",\"message\":" + json::quote(res.message) +
                (permit ? (",\"permit\":" + permitToJson(permit)) : "") + "}");
    }

    if (req.method == "POST" && req.path == "/api/permits/approve") {
        auto body = json::parseFlatObject(req.body);
        auto res = permitService_->approvePermit(user, json::getString(body, "permitId"));
        int code = res.ok ? 200 : (res.message.find("Access denied") != std::string::npos ? 403 : 400);
        return HttpResponse::json(code, "{\"ok\":" + std::string(res.ok ? "true" : "false") +
                                            ",\"message\":" + json::quote(res.message) + "}");
    }

    if (req.method == "POST" && req.path == "/api/permits/reject") {
        auto body = json::parseFlatObject(req.body);
        auto res = permitService_->rejectPermit(user, json::getString(body, "permitId"),
                                                json::getString(body, "reason"));
        int code = res.ok ? 200 : (res.message.find("Access denied") != std::string::npos ? 403 : 400);
        return HttpResponse::json(code, "{\"ok\":" + std::string(res.ok ? "true" : "false") +
                                            ",\"message\":" + json::quote(res.message) + "}");
    }

    if (req.method == "POST" && req.path == "/api/permits/renew") {
        auto body = json::parseFlatObject(req.body);
        auto res = permitService_->renewPermit(user, json::getString(body, "permitId"),
                                               json::getInt(body, "extendDays", 120));
        return HttpResponse::json(res.ok ? 200 : 400,
                                  "{\"ok\":" + std::string(res.ok ? "true" : "false") +
                                      ",\"message\":" + json::quote(res.message) + "}");
    }

    if (req.method == "POST" && req.path == "/api/permits/cancel") {
        auto body = json::parseFlatObject(req.body);
        auto res = permitService_->cancelPermit(user, json::getString(body, "permitId"));
        return HttpResponse::json(res.ok ? 200 : 400,
                                  "{\"ok\":" + std::string(res.ok ? "true" : "false") +
                                      ",\"message\":" + json::quote(res.message) + "}");
    }

    // FR5 / UC8 / UC9: Parking Status & Space State Management
    if (req.method == "GET" && req.path == "/api/parking/status") {
        auto [spaces, msg] = parkingService_->getParkingStatus(user);
        std::ostringstream os;
        os << "{\"ok\":true,\"message\":" << json::quote(msg) << ",\"spaces\":[";
        for (size_t i = 0; i < spaces.size(); ++i) {
            if (i > 0) os << ",";
            os << spaceToJson(spaces[i]);
        }
        os << "]}";
        return HttpResponse::json(200, os.str());
    }

    if (req.method == "POST" && req.path == "/api/parking/space-state") {
        auto body = json::parseFlatObject(req.body);
        auto res = parkingService_->updateSpaceState(
            user, json::getString(body, "spaceId"),
            json::getString(body, "action"),
            json::getString(body, "reservedFor"));
        int code = res.ok ? 200 : (res.message.find("Access denied") != std::string::npos ? 403 : 400);
        return HttpResponse::json(code, "{\"ok\":" + std::string(res.ok ? "true" : "false") +
                                            ",\"message\":" + json::quote(res.message) + "}");
    }

    if (req.method == "POST" && req.path == "/api/parking/spaces") {
        auto body = json::parseFlatObject(req.body);
        auto res = parkingService_->createSpace(
            user, json::getString(body, "zoneId", "Z1"),
            json::getString(body, "spaceNumber"),
            json::getString(body, "spaceType", "Standard"));
        int code = res.ok ? 200 : (res.message.find("Access denied") != std::string::npos ? 403 : 400);
        return HttpResponse::json(code, "{\"ok\":" + std::string(res.ok ? "true" : "false") +
                                            ",\"message\":" + json::quote(res.message) + "}");
    }

    // FR7 / UC11 / UC12: Gate Access Control
    if (req.method == "POST" && req.path == "/api/gate/check") {
        auto body = json::parseFlatObject(req.body);
        auto res = gateService_->decideGateEntry(
            user, json::getString(body, "plate"), json::getString(body, "direction", "Entry"));
        int code = (res.message.find("Access denied") != std::string::npos) ? 403 : 200;
        return HttpResponse::json(code, "{\"ok\":" + std::string(res.ok ? "true" : "false") +
                                            ",\"allowed\":" + std::string(res.ok ? "true" : "false") +
                                            ",\"message\":" + json::quote(res.message) + "}");
    }

    if (req.method == "GET" && req.path == "/api/gate/logs") {
        auto [res, logs] = gateService_->listEntryExitLogs(user);
        if (!res.ok) {
            return HttpResponse::json(403, "{\"ok\":false,\"message\":" + json::quote(res.message) + "}");
        }
        std::ostringstream os;
        os << "{\"ok\":true,\"logs\":[";
        for (size_t i = 0; i < logs.size(); ++i) {
            if (i > 0) os << ",";
            os << "{\"plateNumber\":" << json::quote(logs[i].plateNumber)
               << ",\"direction\":" << json::quote(logs[i].direction)
               << ",\"decision\":" << json::quote(logs[i].decision)
               << ",\"reason\":" << json::quote(logs[i].reason)
               << ",\"officerId\":" << json::quote(logs[i].officerId)
               << ",\"timestamp\":" << json::quote(logs[i].timestamp) << "}";
        }
        os << "]}";
        return HttpResponse::json(200, os.str());
    }

    // FR8 / UC13–UC16: Violations, Fines, Payments, Appeals
    if (req.method == "GET" && req.path == "/api/violations") {
        auto list = violationService_->listFinesForUser(user);
        std::ostringstream os;
        os << "{\"ok\":true,\"violations\":[";
        for (size_t i = 0; i < list.size(); ++i) {
            if (i > 0) os << ",";
            os << violationToJson(list[i]);
        }
        os << "]}";
        return HttpResponse::json(200, os.str());
    }

    if (req.method == "POST" && req.path == "/api/violations") {
        auto body = json::parseFlatObject(req.body);
        auto [res, vio] = violationService_->recordViolation(
            user,
            json::getString(body, "plate"),
            json::getString(body, "violationType"),
            json::getString(body, "date", utils::todayDate()),
            json::getString(body, "time", "12:00"),
            json::getString(body, "zoneId", "Z1"),
            json::getString(body, "evidencePhotoUrl", ""));
        int code = res.ok ? 200 : (res.message.find("Access denied") != std::string::npos ? 403 : 400);
        return HttpResponse::json(code, "{\"ok\":" + std::string(res.ok ? "true" : "false") +
                                            ",\"message\":" + json::quote(res.message) + "}");
    }

    if (req.method == "POST" && req.path == "/api/fines/pay") {
        auto body = json::parseFlatObject(req.body);
        auto [res, pay] = violationService_->payFine(
            user,
            json::getString(body, "fineId"),
            json::getString(body, "paymentMethod", "Simulated Card"),
            json::getString(body, "simulationMode", "success"));
        return HttpResponse::json(
            res.ok ? 200 : 400,
            "{\"ok\":" + std::string(res.ok ? "true" : "false") +
                ",\"message\":" + json::quote(res.message) +
                (pay ? (",\"payment\":" + paymentToJson(*pay)) : "") + "}");
    }

    if (req.method == "POST" && req.path == "/api/fines/appeal") {
        auto body = json::parseFlatObject(req.body);
        auto res = violationService_->submitAppeal(
            user, json::getString(body, "fineId"), json::getString(body, "reason"));
        return HttpResponse::json(res.ok ? 200 : 400,
                                  "{\"ok\":" + std::string(res.ok ? "true" : "false") +
                                      ",\"message\":" + json::quote(res.message) + "}");
    }

    if (req.method == "POST" && req.path == "/api/fines/appeal/review") {
        auto body = json::parseFlatObject(req.body);
        auto res = violationService_->reviewAppeal(
            user, json::getString(body, "fineId"), json::getBool(body, "accept", false));
        int code = res.ok ? 200 : (res.message.find("Access denied") != std::string::npos ? 403 : 400);
        return HttpResponse::json(code, "{\"ok\":" + std::string(res.ok ? "true" : "false") +
                                            ",\"message\":" + json::quote(res.message) + "}");
    }

    // UC18 / UC19: Reports, Payment Logs & Security Logs
    if (req.method == "GET" && req.path == "/api/reports") {
        auto [res, s] = reportService_->getReports(user);
        if (!res.ok) {
            return HttpResponse::json(403, "{\"ok\":false,\"message\":" + json::quote(res.message) + "}");
        }
        std::ostringstream os;
        os << "{\"ok\":true,\"summary\":{"
           << "\"totalVehicles\":" << s.totalVehicles
           << ",\"totalPermits\":" << s.totalPermits
           << ",\"totalSpaces\":" << s.totalSpaces
           << ",\"spacesAvailable\":" << s.spacesAvailable
           << ",\"spacesOccupied\":" << s.spacesOccupied
           << ",\"spacesReserved\":" << s.spacesReserved
           << ",\"occupancyRate\":" << fmtMoney(s.occupancyRate)
           << ",\"totalViolations\":" << s.totalViolations
           << ",\"totalFinesAmount\":" << fmtMoney(s.totalFinesAmount)
           << ",\"paidFinesAmount\":" << fmtMoney(s.paidFinesAmount)
           << ",\"unpaidFinesAmount\":" << fmtMoney(s.unpaidFinesAmount)
           << ",\"totalPaymentsCount\":" << s.totalPaymentsCount
           << ",\"totalPaymentsAmount\":" << fmtMoney(s.totalPaymentsAmount)
           << ",\"securityEventsCount\":" << s.securityEventsCount
           << "}}";
        return HttpResponse::json(200, os.str());
    }

    if (req.method == "GET" && req.path == "/api/payments") {
        auto [res, list] = reportService_->getPaymentLogs(user);
        if (!res.ok) {
            return HttpResponse::json(403, "{\"ok\":false,\"message\":" + json::quote(res.message) + "}");
        }
        std::ostringstream os;
        os << "{\"ok\":true,\"payments\":[";
        for (size_t i = 0; i < list.size(); ++i) {
            if (i > 0) os << ",";
            os << paymentToJson(list[i]);
        }
        os << "]}";
        return HttpResponse::json(200, os.str());
    }

    if (req.method == "GET" && req.path == "/api/security-logs") {
        auto [res, logs] = reportService_->listSecurityLogs(user);
        if (!res.ok) {
            return HttpResponse::json(403, "{\"ok\":false,\"message\":" + json::quote(res.message) + "}");
        }
        std::ostringstream os;
        os << "{\"ok\":true,\"logs\":[";
        for (size_t i = 0; i < logs.size(); ++i) {
            if (i > 0) os << ",";
            os << "{\"userId\":" << json::quote(logs[i].userId)
               << ",\"role\":" << json::quote(logs[i].role)
               << ",\"action\":" << json::quote(logs[i].action)
               << ",\"outcome\":" << json::quote(logs[i].outcome)
               << ",\"timestamp\":" << json::quote(logs[i].timestamp) << "}";
        }
        os << "]}";
        return HttpResponse::json(200, os.str());
    }

    if (req.method == "POST" && req.path == "/api/notifications/retry") {
        auto rbac = authService_->checkRole(user, {UserRole::ParkingAdmin}, "retry_notifications");
        if (!rbac.ok) {
            return HttpResponse::json(403, "{\"ok\":false,\"message\":" + json::quote(rbac.message) + "}");
        }
        int delivered = notificationService_->retryFailed();
        return HttpResponse::json(
            200, "{\"ok\":true,\"delivered\":" + std::to_string(delivered) +
                     ",\"message\":\"Retried queued notifications: " + std::to_string(delivered) +
                     " delivered.\"}");
    }

    return HttpResponse::json(404, "{\"ok\":false,\"message\":\"Endpoint not found.\"}");
}

}  // namespace cpms
