#include "ExternalServices.h"

#include <iomanip>
#include <sstream>

#include "Security.h"

namespace cpms {

std::pair<bool, std::string> SimulatedStudentDatabase::verifyIdentity(
    const std::string& universityId) const {
    if (!available_) {
        return {false, "Student Database is currently unavailable. Please try again later."};
    }
    auto user = userRepo_->getByIdentifier(universityId);
    if (!user) {
        return {false, "University account not found."};
    }
    if (user->getAccountStatus() != "Active") {
        return {false, "Account is " + user->getAccountStatus() + "."};
    }
    return {true, "Verified"};
}

bool SimulatedGateController::sendDecision(const std::string& plate,
                                           const std::string& command,
                                           const std::string& reason) {
    if (!responsive_) return false;
    history_.push_back({utils::toUpper(plate), command, reason, utils::nowTimestamp()});
    return true;
}

std::optional<GateCommandRecord> SimulatedGateController::lastCommand() const {
    if (history_.empty()) return std::nullopt;
    return history_.back();
}

bool SimulatedNotificationService::send(const std::string& recipient,
                                        const std::string& subject,
                                        const std::string& message,
                                        const std::map<std::string, std::string>& payload) {
    NotificationRecord rec{recipient, subject, message, payload, utils::nowTimestamp()};
    if (!available_) {
        retryQueue_.push_back(rec);
        return false;
    }
    sent_.push_back(rec);
    return true;
}

int SimulatedNotificationService::retryFailed() {
    if (!available_) return 0;
    int count = static_cast<int>(retryQueue_.size());
    for (const auto& rec : retryQueue_) {
        sent_.push_back(rec);
    }
    retryQueue_.clear();
    return count;
}

PaymentGatewayResult SimulatedPaymentGateway::processPayment(double amount,
                                                             const std::string& paymentMethod,
                                                             const std::string& simulationMode) {
    std::string mode = utils::toLower(utils::trim(simulationMode.empty() ? defaultMode_ : simulationMode));
    if (mode == "timeout") {
        return {"timeout", "", "Payment Gateway timed out. Transaction canceled; please try again later."};
    }
    if (mode == "failure" || mode == "failed" || mode == "decline" || mode == "declined") {
        return {"failed", "", "Simulated payment declined. Fine remains Unpaid; please retry with another method."};
    }
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << "Simulated payment of $" << amount << " via " << paymentMethod << " authorized.";
    return {"success", utils::generateId("SIM"), oss.str()};
}

}  // namespace cpms
