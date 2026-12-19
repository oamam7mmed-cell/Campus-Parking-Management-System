#include "Controller.h"

#include "Config.h"
#include "Security.h"

namespace cpms {

AppController::AppController(std::shared_ptr<AuthService> authService,
                             std::shared_ptr<VehicleService> vehicleService,
                             std::shared_ptr<PermitService> permitService,
                             std::shared_ptr<ParkingService> parkingService,
                             std::shared_ptr<GateService> gateService,
                             std::shared_ptr<ViolationService> violationService,
                             std::shared_ptr<ReportService> reportService,
                             std::shared_ptr<INotificationService> notificationService)
    : authService_(std::move(authService)),
      vehicleService_(std::move(vehicleService)),
      permitService_(std::move(permitService)),
      parkingService_(std::move(parkingService)),
      gateService_(std::move(gateService)),
      violationService_(std::move(violationService)),
      reportService_(std::move(reportService)),
      notificationService_(std::move(notificationService)),
      lastActivity_(std::chrono::steady_clock::now()) {}

bool AppController::loginSession(const std::string& identifier, const std::string& password) {
    auto [res, user] = authService_->authenticate(identifier, password);
    if (res.ok && user) {
        currentUser_ = user;
        lastActivity_ = std::chrono::steady_clock::now();
        return true;
    }
    return false;
}

void AppController::logoutSession() {
    if (currentUser_) {
        currentUser_->logout();
        currentUser_.reset();
    }
}

bool AppController::checkSessionActive() {
    if (!currentUser_) return false;
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::minutes>(now - lastActivity_).count();
    if (elapsed >= Config::SESSION_TIMEOUT_MINUTES) {
        logoutSession();
        return false;
    }
    lastActivity_ = now;
    return true;
}

void AppController::simulateIdleMinutes(int minutes) {
    lastActivity_ = std::chrono::steady_clock::now() - std::chrono::minutes(minutes);
}

void AppController::run() {
    view_.showBanner();
    bool running = true;
    while (running) {
        if (!currentUser_) {
            handleGuestMenu(running);
        } else {
            if (!checkSessionActive()) {
                view_.showMessage(
                    "Session timed out after 15 minutes of inactivity. Redirecting to login.", true);
                continue;
            }
            switch (currentUser_->getRole()) {
                case UserRole::Student:
                case UserRole::FacultyStaff:
                    handleApplicantMenu();
                    break;
                case UserRole::SecurityOfficer:
                    handleOfficerMenu();
                    break;
                case UserRole::ParkingAdmin:
                    handleAdminMenu();
                    break;
                case UserRole::FinanceOffice:
                    handleFinanceMenu();
                    break;
                case UserRole::UniversityManagement:
                    handleManagementMenu();
                    break;
            }
        }
    }
}

void AppController::handleGuestMenu(bool& running) {
    view_.showGuestMenu();
    int choice = view_.promptInt("Select option", -1);
    if (choice == 1) {
        std::string id = view_.prompt("University ID or Email");
        std::string pw = view_.prompt("Password");
        auto [res, user] = authService_->authenticate(id, pw);
        if (res.ok && user) {
            currentUser_ = user;
            lastActivity_ = std::chrono::steady_clock::now();
        }
        view_.showMessage(res.message, !res.ok);
    } else if (choice == 2) {
        std::string name = view_.prompt("Visitor Full Name");
        std::string phone = view_.prompt("Phone Number");
        std::string plate = view_.prompt("Vehicle Plate");
        std::string model = view_.prompt("Vehicle Model");
        std::string color = view_.prompt("Vehicle Color");
        int days = view_.promptInt("Visit Duration (days, default 1)", 1);
        auto [res, tp] = permitService_->requestTemporaryPermit(name, phone, plate, model, color, days);
        view_.showMessage(res.message, !res.ok);
    } else if (choice == 3) {
        // AT-13 / NFR2: Unauthenticated request redirected to login
        view_.showMessage("Authentication required. Redirecting to Log In.", true);
    } else if (choice == 0) {
        running = false;
    }
}

void AppController::handleApplicantMenu() {
    view_.showRoleMenu(currentUser_);
    int choice = view_.promptInt("Select option", -1);
    if (choice == 1) {
        std::string plate = view_.prompt("Plate Number");
        std::string model = view_.prompt("Model (e.g. Toyota Corolla)");
        std::string color = view_.prompt("Color");
        auto [res, _] = vehicleService_->registerVehicle(currentUser_->getUserId(), plate, model, color);
        view_.showMessage(res.message, !res.ok);
    } else if (choice == 2) {
        view_.showVehicles(vehicleService_->getUserVehicles(currentUser_->getUserId()));
    } else if (choice == 3) {
        std::string plate = view_.prompt("Registered Plate Number");
        std::string model = view_.prompt("Model");
        std::string color = view_.prompt("Color");
        std::string zone = view_.prompt("Preferred Zone (Z1/Z2/Z3)");
        int days = view_.promptInt("Duration in days (default 120)", 120);
        auto [res, _] = permitService_->submitPermitRequest(
            currentUser_, plate, model, color, zone, days);
        view_.showMessage(res.message, !res.ok);
    } else if (choice == 4) {
        view_.showPermits(permitService_->listUserPermits(currentUser_->getUserId()));
    } else if (choice == 5) {
        auto [spaces, msg] = parkingService_->getParkingStatus(currentUser_);
        view_.showParkingSpaces(spaces, msg);
    } else if (choice == 6) {
        view_.showViolations(violationService_->listFinesForUser(currentUser_));
    } else if (choice == 7) {
        std::string fineId = view_.prompt("Fine ID to Pay");
        std::string method = view_.prompt("Payment Method (Simulated Card / University Wallet)");
        std::string mode = view_.prompt("Simulation Mode (success / failed / timeout)");
        auto [res, _] = violationService_->payFine(currentUser_, fineId, method, mode);
        view_.showMessage(res.message, !res.ok);
    } else if (choice == 8) {
        std::string fineId = view_.prompt("Fine ID to Appeal");
        std::string reason = view_.prompt("Appeal Reason");
        auto res = violationService_->submitAppeal(currentUser_, fineId, reason);
        view_.showMessage(res.message, !res.ok);
    } else if (choice == 9) {
        std::string name = view_.prompt("New Full Name (leave blank to keep)");
        std::string email = view_.prompt("New Email (leave blank to keep)");
        std::string pw = view_.prompt("New Password (leave blank to keep)");
        auto res = authService_->updateProfile(currentUser_->getUserId(), name, email, pw);
        if (res.ok) currentUser_ = authService_->getUser(currentUser_->getUserId());
        view_.showMessage(res.message, !res.ok);
    } else if (choice == 0) {
        logoutSession();
        view_.showMessage("Logged out.");
    }
}

void AppController::handleOfficerMenu() {
    view_.showRoleMenu(currentUser_);
    int choice = view_.promptInt("Select option", -1);
    if (choice == 1) {
        std::string plate = view_.prompt("Vehicle Plate Number");
        std::string dir = view_.prompt("Direction (Entry / Exit)");
        if (utils::trim(dir).empty()) dir = "Entry";
        auto res = gateService_->decideGateEntry(currentUser_, plate, dir);
        view_.showMessage(res.message, !res.ok);
    } else if (choice == 2) {
        auto [res, logs] = gateService_->listEntryExitLogs(currentUser_);
        if (!res.ok) view_.showMessage(res.message, true);
        else view_.showGateLogs(logs);
    } else if (choice == 3) {
        std::string plate = view_.prompt("Vehicle Plate Number");
        std::string vType = view_.prompt("Violation Type (e.g. Parking in a reserved space)");
        std::string vDate = view_.prompt("Date (YYYY-MM-DD)");
        std::string vTime = view_.prompt("Time (HH:MM)");
        auto [res, _] = violationService_->recordViolation(currentUser_, plate, vType, vDate, vTime);
        view_.showMessage(res.message, !res.ok);
    } else if (choice == 4) {
        auto [spaces, msg] = parkingService_->getParkingStatus(currentUser_);
        view_.showParkingSpaces(spaces, msg);
    } else if (choice == 0) {
        logoutSession();
        view_.showMessage("Logged out.");
    }
}

void AppController::handleAdminMenu() {
    view_.showRoleMenu(currentUser_);
    int choice = view_.promptInt("Select option", -1);
    if (choice == 1) {
        view_.showPermits(permitService_->listPending());
        std::string pid = view_.prompt("Permit ID to review (blank to cancel)");
        if (!utils::trim(pid).empty()) {
            std::string act = utils::toLower(utils::trim(view_.prompt("Action (approve / reject)")));
            if (act == "approve") {
                auto res = permitService_->approvePermit(currentUser_, pid);
                view_.showMessage(res.message, !res.ok);
            } else if (act == "reject") {
                std::string reason = view_.prompt("Rejection Reason (required)");
                auto res = permitService_->rejectPermit(currentUser_, pid, reason);
                view_.showMessage(res.message, !res.ok);
            }
        }
    } else if (choice == 2) {
        view_.showPermits(permitService_->listAll());
        std::string pid = view_.prompt("Permit ID to renew/cancel (blank to skip)");
        if (!utils::trim(pid).empty()) {
            std::string act = utils::toLower(utils::trim(view_.prompt("Action (renew / cancel)")));
            auto res = (act == "renew")
                           ? permitService_->renewPermit(currentUser_, pid, 120)
                           : permitService_->cancelPermit(currentUser_, pid);
            view_.showMessage(res.message, !res.ok);
        }
    } else if (choice == 3) {
        auto [spaces, msg] = parkingService_->getParkingStatus(currentUser_);
        view_.showParkingSpaces(spaces, msg);
    } else if (choice == 4) {
        auto [spaces, msg] = parkingService_->getParkingStatus(currentUser_);
        view_.showParkingSpaces(spaces, msg);
        std::string act = utils::toLower(utils::trim(view_.prompt("Action (add_space / occupy / release / reserve / cancel_reservation / delete)")));
        if (act == "add_space") {
            std::string zid = view_.prompt("Zone ID (Z1/Z2/Z3)");
            std::string num = view_.prompt("Space Number (e.g. S7)");
            auto res = parkingService_->createSpace(currentUser_, zid, num);
            view_.showMessage(res.message, !res.ok);
        } else if (!act.empty()) {
            std::string sid = view_.prompt("Space ID (e.g. SP-1)");
            auto res = parkingService_->updateSpaceState(currentUser_, sid, act);
            view_.showMessage(res.message, !res.ok);
        }
    } else if (choice == 5) {
        view_.showViolations(violationService_->listFinesForUser(currentUser_));
        std::string fid = view_.prompt("Fine ID under appeal (blank to skip)");
        if (!utils::trim(fid).empty()) {
            std::string dec = utils::toLower(utils::trim(view_.prompt("Decision (accept / reject)")));
            auto res = violationService_->reviewAppeal(currentUser_, fid, dec == "accept");
            view_.showMessage(res.message, !res.ok);
        }
    } else if (choice == 6) {
        auto [r1, users] = reportService_->listUsers(currentUser_);
        if (r1.ok) view_.showUsers(users);
        auto [r2, logs] = reportService_->listSecurityLogs(currentUser_);
        if (r2.ok) view_.showSecurityLogs(logs);
    } else if (choice == 7) {
        auto [res, summary] = reportService_->getReports(currentUser_);
        if (res.ok) view_.showReport(summary);
        else view_.showMessage(res.message, true);
    } else if (choice == 8) {
        auto [r1, gLogs] = gateService_->listEntryExitLogs(currentUser_);
        if (r1.ok) view_.showGateLogs(gLogs);
        auto [r2, pLogs] = reportService_->getPaymentLogs(currentUser_);
        if (r2.ok) view_.showPaymentLogs(pLogs);
    } else if (choice == 9) {
        view_.showNotifications(notificationService_->getSent(),
                                notificationService_->getRetryQueue().size());
    } else if (choice == 0) {
        logoutSession();
        view_.showMessage("Logged out.");
    }
}

void AppController::handleFinanceMenu() {
    view_.showRoleMenu(currentUser_);
    int choice = view_.promptInt("Select option", -1);
    if (choice == 1) {
        view_.showViolations(violationService_->listFinesForUser(currentUser_));
    } else if (choice == 2) {
        auto [res, logs] = reportService_->getPaymentLogs(currentUser_);
        if (res.ok) view_.showPaymentLogs(logs);
        else view_.showMessage(res.message, true);
    } else if (choice == 3) {
        auto [res, summary] = reportService_->getReports(currentUser_);
        if (res.ok) view_.showReport(summary);
    } else if (choice == 4) {
        auto [spaces, msg] = parkingService_->getParkingStatus(currentUser_);
        view_.showParkingSpaces(spaces, msg);
    } else if (choice == 0) {
        logoutSession();
        view_.showMessage("Logged out.");
    }
}

void AppController::handleManagementMenu() {
    view_.showRoleMenu(currentUser_);
    int choice = view_.promptInt("Select option", -1);
    if (choice == 1) {
        auto [res, summary] = reportService_->getReports(currentUser_);
        if (res.ok) view_.showReport(summary);
    } else if (choice == 2) {
        auto [spaces, msg] = parkingService_->getParkingStatus(currentUser_);
        view_.showParkingSpaces(spaces, msg);
    } else if (choice == 0) {
        logoutSession();
        view_.showMessage("Logged out.");
    }
}

}  // namespace cpms
