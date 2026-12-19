#ifndef CPMS_EXTERNAL_SERVICES_H
#define CPMS_EXTERNAL_SERVICES_H

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Repositories.h"

namespace cpms {

struct PaymentGatewayResult {
    std::string status;  // "success", "failed", "timeout"
    std::string transactionRef;
    std::string message;
};

struct GateCommandRecord {
    std::string plate;
    std::string command;  // "Allow" or "Deny"
    std::string reason;
    std::string timestamp;
};

struct NotificationRecord {
    std::string recipient;
    std::string subject;
    std::string message;
    std::map<std::string, std::string> payload;
    std::string timestamp;
};

// ============================================================================
// Abstract External System Interfaces (ISP & DIP — Phase 1 Section 2.2 & 6.8)
// ============================================================================

class IStudentDatabase {
public:
    virtual ~IStudentDatabase() = default;
    virtual std::pair<bool, std::string> verifyIdentity(const std::string& universityId) const = 0;
};

class IGateController {
public:
    virtual ~IGateController() = default;
    virtual bool sendDecision(const std::string& plate,
                              const std::string& command,
                              const std::string& reason = "") = 0;
    virtual std::vector<GateCommandRecord> getHistory() const = 0;
    virtual std::optional<GateCommandRecord> lastCommand() const = 0;
};

class INotificationService {
public:
    virtual ~INotificationService() = default;
    virtual bool send(const std::string& recipient,
                      const std::string& subject,
                      const std::string& message,
                      const std::map<std::string, std::string>& payload = {}) = 0;
    virtual int retryFailed() = 0;
    virtual std::vector<NotificationRecord> getSent() const = 0;
    virtual std::vector<NotificationRecord> getRetryQueue() const = 0;
};

class IPaymentGateway {
public:
    virtual ~IPaymentGateway() = default;
    virtual PaymentGatewayResult processPayment(double amount,
                                                const std::string& paymentMethod,
                                                const std::string& simulationMode = "success") = 0;
};

// ============================================================================
// Simulated Implementations (No real hardware, card gateway, or external DB)
// ============================================================================

class SimulatedStudentDatabase : public IStudentDatabase {
private:
    std::shared_ptr<IUserRepository> userRepo_;
    bool available_{true};

public:
    explicit SimulatedStudentDatabase(std::shared_ptr<IUserRepository> userRepo)
        : userRepo_(std::move(userRepo)) {}

    void setAvailable(bool v) { available_ = v; }
    bool isAvailable() const { return available_; }

    std::pair<bool, std::string> verifyIdentity(const std::string& universityId) const override;
};

class SimulatedGateController : public IGateController {
private:
    bool responsive_{true};
    std::vector<GateCommandRecord> history_;

public:
    void setResponsive(bool v) { responsive_ = v; }
    bool isResponsive() const { return responsive_; }

    bool sendDecision(const std::string& plate,
                      const std::string& command,
                      const std::string& reason = "") override;
    std::vector<GateCommandRecord> getHistory() const override { return history_; }
    std::optional<GateCommandRecord> lastCommand() const override;
};

class SimulatedNotificationService : public INotificationService {
private:
    bool available_{true};
    std::vector<NotificationRecord> sent_;
    std::vector<NotificationRecord> retryQueue_;

public:
    void setAvailable(bool v) { available_ = v; }
    bool isAvailable() const { return available_; }

    bool send(const std::string& recipient,
              const std::string& subject,
              const std::string& message,
              const std::map<std::string, std::string>& payload = {}) override;
    int retryFailed() override;
    std::vector<NotificationRecord> getSent() const override { return sent_; }
    std::vector<NotificationRecord> getRetryQueue() const override { return retryQueue_; }
};

class SimulatedPaymentGateway : public IPaymentGateway {
private:
    std::string defaultMode_;

public:
    explicit SimulatedPaymentGateway(const std::string& defaultMode = "success")
        : defaultMode_(defaultMode) {}

    PaymentGatewayResult processPayment(double amount,
                                        const std::string& paymentMethod,
                                        const std::string& simulationMode = "") override;
};

}  // namespace cpms

#endif  // CPMS_EXTERNAL_SERVICES_H
