#ifndef CPMS_SERVICES_H
#define CPMS_SERVICES_H

#include <chrono>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "ExternalServices.h"
#include "Models.h"
#include "Repositories.h"

namespace cpms {

struct ServiceResult {
    bool ok{false};
    std::string message;
};

struct ReportSummary {
    int totalVehicles{0};
    int totalPermits{0};
    std::map<std::string, int> permitsByStatus;
    int totalSpaces{0};
    int spacesAvailable{0};
    int spacesOccupied{0};
    int spacesReserved{0};
    double occupancyRate{0.0};
    int totalViolations{0};
    std::map<std::string, int> finesByStatus;
    double totalFinesAmount{0.0};
    double paidFinesAmount{0.0};
    double unpaidFinesAmount{0.0};
    int totalPaymentsCount{0};
    double totalPaymentsAmount{0.0};
    int securityEventsCount{0};
};

// ============================================================================
// AuthService (UC1 / NFR2 / NFR3)
// ============================================================================

class AuthService {
private:
    std::shared_ptr<IUserRepository> userRepo_;
    std::shared_ptr<IAuditRepository> auditRepo_;
    std::shared_ptr<IStudentDatabase> studentDb_;

public:
    AuthService(std::shared_ptr<IUserRepository> userRepo,
                std::shared_ptr<IAuditRepository> auditRepo,
                std::shared_ptr<IStudentDatabase> studentDb);

    std::pair<ServiceResult, std::shared_ptr<User>> authenticate(const std::string& identifier,
                                                                 const std::string& password);
    std::shared_ptr<User> getUser(const std::string& userId) const;
    ServiceResult updateProfile(const std::string& userId,
                                const std::string& fullName,
                                const std::string& email,
                                const std::string& newPassword = "");
    ServiceResult checkRole(const std::shared_ptr<User>& user,
                            const std::set<UserRole>& allowedRoles,
                            const std::string& action);
    void logAccessDenied(const std::shared_ptr<User>& user, const std::string& action);
};

// ============================================================================
// VehicleService (FR1 / UC2 / AT-01..AT-03)
// ============================================================================

class VehicleService {
private:
    std::shared_ptr<IVehicleRepository> vehicleRepo_;
    std::shared_ptr<IStudentDatabase> studentDb_;

public:
    VehicleService(std::shared_ptr<IVehicleRepository> vehicleRepo,
                   std::shared_ptr<IStudentDatabase> studentDb);

    std::pair<ServiceResult, std::optional<Vehicle>> registerVehicle(const std::string& userId,
                                                                     const std::string& plate,
                                                                     const std::string& model,
                                                                     const std::string& color,
                                                                     const std::string& make = "");
    std::vector<Vehicle> getUserVehicles(const std::string& userId) const;
    std::vector<Vehicle> getAllVehicles() const;
};

// ============================================================================
// PermitService (FR2, FR3, FR4, FR6, UC3–UC7, UC10, AT-04..AT-10, AT-14..AT-15)
// ============================================================================

class PermitService {
private:
    std::shared_ptr<IPermitRepository> permitRepo_;
    std::shared_ptr<IVehicleRepository> vehicleRepo_;
    std::shared_ptr<IUserRepository> userRepo_;
    std::shared_ptr<INotificationService> notification_;
    std::shared_ptr<AuthService> auth_;

    std::string resolveRecipient(const std::shared_ptr<Permit>& permit) const;

public:
    PermitService(std::shared_ptr<IPermitRepository> permitRepo,
                  std::shared_ptr<IVehicleRepository> vehicleRepo,
                  std::shared_ptr<IUserRepository> userRepo,
                  std::shared_ptr<INotificationService> notification,
                  std::shared_ptr<AuthService> auth);

    std::pair<ServiceResult, std::shared_ptr<Permit>> submitPermitRequest(
        const std::shared_ptr<User>& applicant,
        const std::string& plate,
        const std::string& model,
        const std::string& color,
        const std::string& zoneId = "Z1",
        int durationDays = 120,
        const std::string& semester = "Fall 2026",
        const std::string& department = "General",
        bool reservedAccess = false);

    ServiceResult approvePermit(const std::shared_ptr<User>& actor, const std::string& permitId);
    ServiceResult rejectPermit(const std::shared_ptr<User>& actor,
                               const std::string& permitId,
                               const std::string& reason);

    std::pair<ServiceResult, std::shared_ptr<TemporaryPermit>> requestTemporaryPermit(
        const std::string& visitorName,
        const std::string& phone,
        const std::string& plate,
        const std::string& model,
        const std::string& color,
        int visitDays = 1);

    ServiceResult renewPermit(const std::shared_ptr<User>& actor,
                              const std::string& permitId,
                              int extendDays = 120);
    ServiceResult cancelPermit(const std::shared_ptr<User>& actor, const std::string& permitId);

    std::vector<std::shared_ptr<Permit>> listPending() const;
    std::vector<std::shared_ptr<Permit>> listAll() const;
    std::vector<std::shared_ptr<Permit>> listUserPermits(const std::string& userId) const;
};

// ============================================================================
// ParkingService (FR5 / UC8 / UC9 / AT-11..AT-13)
// ============================================================================

class ParkingService {
private:
    std::shared_ptr<IParkingRepository> parkingRepo_;
    std::shared_ptr<AuthService> auth_;

public:
    ParkingService(std::shared_ptr<IParkingRepository> parkingRepo,
                   std::shared_ptr<AuthService> auth);

    std::pair<std::vector<ParkingSpace>, std::string> getParkingStatus(
        const std::shared_ptr<User>& actor) const;
    std::vector<ParkingZone> listZones() const;
    ServiceResult createZone(const std::shared_ptr<User>& actor,
                             const std::string& zoneId,
                             const std::string& zoneName,
                             int totalCapacity);
    ServiceResult createSpace(const std::shared_ptr<User>& actor,
                              const std::string& zoneId,
                              const std::string& spaceNumber,
                              const std::string& spaceType = "Standard");
    ServiceResult updateSpaceState(const std::shared_ptr<User>& actor,
                                   const std::string& spaceId,
                                   const std::string& action,
                                   const std::string& reservedFor = "");
};

// ============================================================================
// GateService (FR7 / UC11 / UC12 / AT-16..AT-18)
// ============================================================================

class GateService {
private:
    std::shared_ptr<IPermitRepository> permitRepo_;
    std::shared_ptr<IAuditRepository> auditRepo_;
    std::shared_ptr<IGateController> gateController_;
    std::shared_ptr<AuthService> auth_;

public:
    GateService(std::shared_ptr<IPermitRepository> permitRepo,
                std::shared_ptr<IAuditRepository> auditRepo,
                std::shared_ptr<IGateController> gateController,
                std::shared_ptr<AuthService> auth);

    // Returns {allowed, message} (decides solely on permit status per Table 8.3)
    ServiceResult decideGateEntry(const std::shared_ptr<User>& actor,
                                  const std::string& plateNumber,
                                  const std::string& direction = "Entry");
    std::pair<ServiceResult, std::vector<GateLogEntry>> listEntryExitLogs(
        const std::shared_ptr<User>& actor);
};

// ============================================================================
// ViolationService (FR8 / UC13–UC16 / AT-19..AT-21)
// ============================================================================

class ViolationService {
private:
    std::shared_ptr<IViolationRepository> violationRepo_;
    std::shared_ptr<IVehicleRepository> vehicleRepo_;
    std::shared_ptr<IUserRepository> userRepo_;
    std::shared_ptr<IPaymentRepository> paymentRepo_;
    std::shared_ptr<INotificationService> notification_;
    std::shared_ptr<IPaymentGateway> paymentGateway_;
    std::shared_ptr<AuthService> auth_;

public:
    ViolationService(std::shared_ptr<IViolationRepository> violationRepo,
                     std::shared_ptr<IVehicleRepository> vehicleRepo,
                     std::shared_ptr<IUserRepository> userRepo,
                     std::shared_ptr<IPaymentRepository> paymentRepo,
                     std::shared_ptr<INotificationService> notification,
                     std::shared_ptr<IPaymentGateway> paymentGateway,
                     std::shared_ptr<AuthService> auth);

    std::pair<ServiceResult, std::optional<Violation>> recordViolation(
        const std::shared_ptr<User>& actor,
        const std::string& plate,
        const std::string& violationType,
        const std::string& violationDate,
        const std::string& violationTime,
        const std::string& zoneId = "",
        const std::string& evidencePhotoUrl = "");

    std::vector<Violation> listFinesForUser(const std::shared_ptr<User>& actor) const;

    std::pair<ServiceResult, std::optional<Payment>> payFine(
        const std::shared_ptr<User>& actor,
        const std::string& fineId,
        const std::string& paymentMethod = "Simulated Card",
        const std::string& simulationMode = "success");

    ServiceResult submitAppeal(const std::shared_ptr<User>& actor,
                               const std::string& fineId,
                               const std::string& reason,
                               const std::string& referenceDate = "");

    ServiceResult reviewAppeal(const std::shared_ptr<User>& actor,
                               const std::string& fineId,
                               bool accept);
};

// ============================================================================
// ReportService (UC17, UC18, UC19)
// ============================================================================

class ReportService {
private:
    std::shared_ptr<IUserRepository> userRepo_;
    std::shared_ptr<IVehicleRepository> vehicleRepo_;
    std::shared_ptr<IPermitRepository> permitRepo_;
    std::shared_ptr<IParkingRepository> parkingRepo_;
    std::shared_ptr<IViolationRepository> violationRepo_;
    std::shared_ptr<IPaymentRepository> paymentRepo_;
    std::shared_ptr<IAuditRepository> auditRepo_;
    std::shared_ptr<AuthService> auth_;

public:
    ReportService(std::shared_ptr<IUserRepository> userRepo,
                  std::shared_ptr<IVehicleRepository> vehicleRepo,
                  std::shared_ptr<IPermitRepository> permitRepo,
                  std::shared_ptr<IParkingRepository> parkingRepo,
                  std::shared_ptr<IViolationRepository> violationRepo,
                  std::shared_ptr<IPaymentRepository> paymentRepo,
                  std::shared_ptr<IAuditRepository> auditRepo,
                  std::shared_ptr<AuthService> auth);

    std::pair<ServiceResult, ReportSummary> getReports(const std::shared_ptr<User>& actor);
    std::pair<ServiceResult, std::vector<Payment>> getPaymentLogs(const std::shared_ptr<User>& actor);
    std::pair<ServiceResult, std::vector<std::shared_ptr<User>>> listUsers(
        const std::shared_ptr<User>& actor);
    ServiceResult setAccountStatus(const std::shared_ptr<User>& actor,
                                   const std::string& targetUserId,
                                   const std::string& newStatus);
    std::pair<ServiceResult, std::vector<SecurityLogEntry>> listSecurityLogs(
        const std::shared_ptr<User>& actor);
};

}  // namespace cpms

#endif  // CPMS_SERVICES_H
