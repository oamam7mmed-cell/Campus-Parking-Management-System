#ifndef CPMS_VIEW_H
#define CPMS_VIEW_H

#include <memory>
#include <string>
#include <vector>

#include "Models.h"
#include "Repositories.h"
#include "Services.h"

namespace cpms {

// MVC View layer: strictly handles console formatting and user input prompts
class ConsoleView {
public:
    void showBanner() const;
    void showMessage(const std::string& msg, bool isError = false) const;
    void showGuestMenu() const;
    void showRoleMenu(const std::shared_ptr<User>& user) const;

    std::string prompt(const std::string& label) const;
    int promptInt(const std::string& label, int defaultVal) const;

    void showVehicles(const std::vector<Vehicle>& vehicles) const;
    void showPermits(const std::vector<std::shared_ptr<Permit>>& permits) const;
    void showParkingSpaces(const std::vector<ParkingSpace>& spaces,
                           const std::string& emptyMessage) const;
    void showViolations(const std::vector<Violation>& violations) const;
    void showGateLogs(const std::vector<GateLogEntry>& logs) const;
    void showPaymentLogs(const std::vector<Payment>& payments) const;
    void showReport(const ReportSummary& summary) const;
    void showUsers(const std::vector<std::shared_ptr<User>>& users) const;
    void showSecurityLogs(const std::vector<SecurityLogEntry>& logs) const;
    void showNotifications(const std::vector<NotificationRecord>& sent,
                           size_t retryQueueSize) const;
};

}  // namespace cpms

#endif  // CPMS_VIEW_H
