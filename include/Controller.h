#ifndef CPMS_CONTROLLER_H
#define CPMS_CONTROLLER_H

#include <chrono>
#include <memory>
#include <string>

#include "Services.h"
#include "View.h"

namespace cpms {

// MVC Controller layer: manages session timeout (15 min NFR2), RBAC routing, and UI orchestration
class AppController {
private:
    std::shared_ptr<AuthService> authService_;
    std::shared_ptr<VehicleService> vehicleService_;
    std::shared_ptr<PermitService> permitService_;
    std::shared_ptr<ParkingService> parkingService_;
    std::shared_ptr<GateService> gateService_;
    std::shared_ptr<ViolationService> violationService_;
    std::shared_ptr<ReportService> reportService_;
    std::shared_ptr<INotificationService> notificationService_;
    ConsoleView view_;

    std::shared_ptr<User> currentUser_{nullptr};
    std::chrono::steady_clock::time_point lastActivity_;

    void handleGuestMenu(bool& running);
    void handleApplicantMenu();
    void handleOfficerMenu();
    void handleAdminMenu();
    void handleFinanceMenu();
    void handleManagementMenu();

public:
    AppController(std::shared_ptr<AuthService> authService,
                  std::shared_ptr<VehicleService> vehicleService,
                  std::shared_ptr<PermitService> permitService,
                  std::shared_ptr<ParkingService> parkingService,
                  std::shared_ptr<GateService> gateService,
                  std::shared_ptr<ViolationService> violationService,
                  std::shared_ptr<ReportService> reportService,
                  std::shared_ptr<INotificationService> notificationService);

    // Session & NFR2 15-minute inactivity timeout management (also testable directly)
    bool loginSession(const std::string& identifier, const std::string& password);
    void logoutSession();
    bool checkSessionActive();
    void simulateIdleMinutes(int minutes);
    std::shared_ptr<User> getCurrentUser() const { return currentUser_; }

    // Start interactive desktop console loop
    void run();
};

}  // namespace cpms

#endif  // CPMS_CONTROLLER_H
