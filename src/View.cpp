#include "View.h"

#include <iomanip>
#include <iostream>

#include "Security.h"

namespace cpms {

void ConsoleView::showBanner() const {
    std::cout << "\n======================================================================\n"
              << "        CAMPUS PARKING MANAGEMENT SYSTEM (CPMS) - C++17 MVC           \n"
              << "======================================================================\n";
}

void ConsoleView::showMessage(const std::string& msg, bool isError) const {
    if (isError) {
        std::cout << "\n[ERROR] " << msg << "\n";
    } else {
        std::cout << "\n[OK] " << msg << "\n";
    }
}

void ConsoleView::showGuestMenu() const {
    std::cout << "\n--- Main Menu (Not Logged In) ---\n"
              << "1. Log In (UC1)\n"
              << "2. Visitor Temporary Permit Request (FR6 / UC10)\n"
              << "3. View Parking Space Status (FR5 - requires login)\n"
              << "0. Exit\n"
              << "\nDemo Accounts: 20240001/password123 (Student), F1001/password123 (Faculty),\n"
              << "               A001/admin123 (Admin), S001/officer123 (Officer),\n"
              << "               FIN01/finance123 (Finance), MGT01/manage123 (Management)\n";
}

void ConsoleView::showRoleMenu(const std::shared_ptr<User>& user) const {
    std::cout << "\n--- " << toString(user->getRole()) << " Menu ("
              << user->getFullName() << " | " << user->getUserId() << ") ---\n";
    switch (user->getRole()) {
        case UserRole::Student:
        case UserRole::FacultyStaff:
            std::cout << "1. Register Vehicle (FR1 / UC2)\n"
                      << "2. View My Vehicles\n"
                      << "3. Submit Permit Request (FR2 / UC3)\n"
                      << "4. View My Permits\n"
                      << "5. View Parking Space Status (FR5 / UC8)\n"
                      << "6. View My Fines (UC14)\n"
                      << "7. Pay Fine - Simulated (UC15)\n"
                      << "8. Appeal Violation (UC16)\n"
                      << "9. Update Profile\n"
                      << "0. Log Out\n";
            break;
        case UserRole::SecurityOfficer:
            std::cout << "1. Decide Gate Entry (FR7 / UC11)\n"
                      << "2. View Entry/Exit Logs (UC12)\n"
                      << "3. Record Violation & Generate Fine (FR8 / UC13)\n"
                      << "4. View Parking Space Status (FR5 / UC8)\n"
                      << "0. Log Out\n";
            break;
        case UserRole::ParkingAdmin:
            std::cout << "1. Review Pending Permits - Approve/Reject (FR3 / FR4 / UC4-UC6)\n"
                      << "2. View All Permits & Renew/Cancel (UC7)\n"
                      << "3. View Parking Space Status (FR5 / UC8)\n"
                      << "4. Manage Zones & Spaces (UC9)\n"
                      << "5. Review Violation Appeals (UC16)\n"
                      << "6. Manage User Accounts & Security Logs (UC17)\n"
                      << "7. View Reports (UC18)\n"
                      << "8. View Entry/Exit & Payment Logs (UC12 / UC19)\n"
                      << "9. View Notifications\n"
                      << "0. Log Out\n";
            break;
        case UserRole::FinanceOffice:
            std::cout << "1. View All Fines (UC14)\n"
                      << "2. View Payment Logs (UC19)\n"
                      << "3. View Reports (UC18)\n"
                      << "4. View Parking Space Status (FR5)\n"
                      << "0. Log Out\n";
            break;
        case UserRole::UniversityManagement:
            std::cout << "1. View Reports (UC18)\n"
                      << "2. View Parking Space Status (FR5)\n"
                      << "0. Log Out\n";
            break;
    }
}

std::string ConsoleView::prompt(const std::string& label) const {
    std::cout << label << ": ";
    std::string line;
    std::getline(std::cin, line);
    return line;
}

int ConsoleView::promptInt(const std::string& label, int defaultVal) const {
    std::string raw = utils::trim(prompt(label));
    if (raw.empty()) return defaultVal;
    try {
        return std::stoi(raw);
    } catch (...) {
        return defaultVal;
    }
}

void ConsoleView::showVehicles(const std::vector<Vehicle>& vehicles) const {
    std::cout << "\n--- Registered Vehicles ---\n";
    if (vehicles.empty()) {
        std::cout << "No vehicles registered.\n";
        return;
    }
    std::cout << std::left << std::setw(14) << "Plate" << std::setw(14) << "Make"
              << std::setw(20) << "Model" << std::setw(12) << "Color" << "Owner\n";
    for (const auto& v : vehicles) {
        std::cout << std::left << std::setw(14) << v.getPlateNumber()
                  << std::setw(14) << v.getMake()
                  << std::setw(20) << v.getModel()
                  << std::setw(12) << v.getColor()
                  << v.getOwnerId() << "\n";
    }
}

void ConsoleView::showPermits(const std::vector<std::shared_ptr<Permit>>& permits) const {
    std::cout << "\n--- Permits ---\n";
    if (permits.empty()) {
        std::cout << "No permits found.\n";
        return;
    }
    std::cout << std::left << std::setw(14) << "Permit ID" << std::setw(20) << "Type"
              << std::setw(12) << "Plate" << std::setw(8) << "Zone"
              << std::setw(12) << "Status" << std::setw(10) << "Fee" << "Expiry\n";
    std::cout << std::fixed << std::setprecision(2);
    for (const auto& p : permits) {
        std::cout << std::left << std::setw(14) << p->getPermitId()
                  << std::setw(20) << p->getPermitType()
                  << std::setw(12) << p->getVehiclePlate()
                  << std::setw(8) << p->getZoneId()
                  << std::setw(12) << toString(p->getStatus())
                  << "$" << std::setw(9) << p->calculateFee()
                  << p->getExpiryDate() << "\n";
        if (!p->getRejectionReason().empty()) {
            std::cout << "   -> Rejection Reason: " << p->getRejectionReason() << "\n";
        }
    }
}

void ConsoleView::showParkingSpaces(const std::vector<ParkingSpace>& spaces,
                                    const std::string& emptyMessage) const {
    std::cout << "\n--- Parking Space Status (FR5) ---\n";
    if (!emptyMessage.empty() || spaces.empty()) {
        std::cout << (emptyMessage.empty() ? "No parking data available" : emptyMessage) << "\n";
        return;
    }
    std::cout << std::left << std::setw(10) << "SpaceID" << std::setw(8) << "Slot"
              << std::setw(8) << "Zone" << std::setw(18) << "Type"
              << std::setw(12) << "Status" << "Reserved For\n";
    for (const auto& sp : spaces) {
        std::cout << std::left << std::setw(10) << sp.getSpaceId()
                  << std::setw(8) << sp.getSpaceNumber()
                  << std::setw(8) << sp.getZoneId()
                  << std::setw(18) << sp.getSpaceType()
                  << std::setw(12) << toString(sp.getStatus())
                  << (sp.getReservedFor().empty() ? "-" : sp.getReservedFor()) << "\n";
    }
}

void ConsoleView::showViolations(const std::vector<Violation>& violations) const {
    std::cout << "\n--- Violations & Fines ---\n";
    if (violations.empty()) {
        std::cout << "No violations or fines found.\n";
        return;
    }
    std::cout << std::fixed << std::setprecision(2);
    for (const auto& v : violations) {
        const Fine& f = v.getFine();
        std::cout << "Fine: " << f.getFineId()
                  << " | Plate: " << v.getPlateNumber()
                  << " | Type: " << v.getViolationType()
                  << " | Time: " << v.getTimestamp()
                  << " | Amount: $" << f.getAmount()
                  << " | Status: " << toString(f.getStatus()) << "\n";
        if (!f.getAppealReason().empty()) {
            std::cout << "   -> Appeal (" << f.getAppealRef() << "): " << f.getAppealReason() << "\n";
        }
    }
}

void ConsoleView::showGateLogs(const std::vector<GateLogEntry>& logs) const {
    std::cout << "\n--- Gate Entry/Exit Logs (UC12) ---\n";
    if (logs.empty()) {
        std::cout << "No gate events recorded.\n";
        return;
    }
    for (const auto& e : logs) {
        std::cout << e.timestamp << " | " << e.plateNumber << " | " << e.direction
                  << " | " << e.decision << " | " << e.reason << " | Officer: " << e.officerId << "\n";
    }
}

void ConsoleView::showPaymentLogs(const std::vector<Payment>& payments) const {
    std::cout << "\n--- Simulated Payment Logs (UC19) ---\n";
    if (payments.empty()) {
        std::cout << "No payments recorded.\n";
        return;
    }
    for (const auto& p : payments) {
        std::cout << p.generateReceipt() << "\n";
    }
}

void ConsoleView::showReport(const ReportSummary& s) const {
    std::cout << "\n--- CPMS Management & Financial Report (UC18) ---\n"
              << std::fixed << std::setprecision(2)
              << "Registered Vehicles : " << s.totalVehicles << "\n"
              << "Total Permits       : " << s.totalPermits << "\n"
              << "Parking Spaces      : " << s.totalSpaces
              << " (Available: " << s.spacesAvailable
              << ", Occupied: " << s.spacesOccupied
              << ", Reserved: " << s.spacesReserved
              << ", Occupancy: " << s.occupancyRate << "%)\n"
              << "Total Violations    : " << s.totalViolations << "\n"
              << "Fines Assessed      : $" << s.totalFinesAmount
              << " (Paid: $" << s.paidFinesAmount
              << ", Unpaid: $" << s.unpaidFinesAmount << ")\n"
              << "Simulated Payments  : " << s.totalPaymentsCount
              << " ($" << s.totalPaymentsAmount << ")\n"
              << "Security Audit Logs : " << s.securityEventsCount << "\n";
}

void ConsoleView::showUsers(const std::vector<std::shared_ptr<User>>& users) const {
    std::cout << "\n--- System Accounts (UC17) ---\n";
    for (const auto& u : users) {
        std::cout << u->getUserId() << " | " << u->getFullName() << " | "
                  << u->getEmail() << " | " << toString(u->getRole())
                  << " | Status: " << u->getAccountStatus() << "\n";
    }
}

void ConsoleView::showSecurityLogs(const std::vector<SecurityLogEntry>& logs) const {
    std::cout << "\n--- Security & RBAC Audit Logs (NFR2) ---\n";
    if (logs.empty()) {
        std::cout << "No unauthorized access attempts recorded.\n";
        return;
    }
    for (const auto& e : logs) {
        std::cout << e.timestamp << " | User: " << e.userId << " (" << e.role
                  << ") | Action: " << e.action << " | Outcome: " << e.outcome << "\n";
    }
}

void ConsoleView::showNotifications(const std::vector<NotificationRecord>& sent,
                                    size_t retryQueueSize) const {
    std::cout << "\n--- Simulated Notification Service ---\n"
              << "Queued for Retry (NFR4): " << retryQueueSize << "\n";
    for (const auto& n : sent) {
        std::cout << n.timestamp << " | To: " << n.recipient
                  << " | " << n.subject << " -> " << n.message << "\n";
    }
}

}  // namespace cpms
