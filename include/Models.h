#ifndef CPMS_MODELS_H
#define CPMS_MODELS_H

#include <memory>
#include <set>
#include <string>
#include <vector>

#include "Config.h"
#include "Enums.h"

namespace cpms {

class Vehicle;
class Permit;
class ParkingSpace;
class ParkingZone;
class Fine;
class Violation;
class Payment;

// ============================================================================
// 1. User Hierarchy (Abstract Base Class + 5 Concrete Subclasses)
//    Phase 2 Section 11, Tables 11.3 & 11.4
// ============================================================================

class User {
private:
    std::string userId_;
    std::string fullName_;
    std::string email_;
    std::string passwordHash_;
    bool loggedIn_{false};

public:
    User(const std::string& userId,
         const std::string& fullName,
         const std::string& email,
         const std::string& passwordHash);
    virtual ~User() = default;

    // Encapsulated getters & validating setters
    const std::string& getUserId() const { return userId_; }
    void setUserId(const std::string& value);

    const std::string& getFullName() const { return fullName_; }
    void setFullName(const std::string& value);

    const std::string& getEmail() const { return email_; }
    void setEmail(const std::string& value);

    const std::string& getPasswordHash() const { return passwordHash_; }
    void setPasswordHash(const std::string& value);

    bool isLoggedIn() const { return loggedIn_; }

    // UML Operations (Table 11.3)
    bool login(const std::string& plainPassword);
    void logout();
    void updateProfile(const std::string& fullName,
                       const std::string& email,
                       const std::string& newPassword = "");

    // Pure virtual polymorphic methods (Abstraction & Polymorphism)
    virtual UserRole getRole() const = 0;
    virtual std::set<std::string> getPermissions() const = 0;
    virtual std::string getAccountStatus() const { return "Active"; }
};

class Applicant : public User {
private:
    std::string universityId_;
    std::string applicantType_;  // "Student" or "Faculty Staff"
    std::string accountStatus_;  // "Active", "Suspended", "Inactive"

public:
    Applicant(const std::string& userId,
              const std::string& fullName,
              const std::string& email,
              const std::string& passwordHash,
              const std::string& universityId,
              const std::string& applicantType = "Student",
              const std::string& accountStatus = "Active");

    const std::string& getUniversityId() const { return universityId_; }
    void setUniversityId(const std::string& value);

    const std::string& getApplicantType() const { return applicantType_; }
    void setApplicantType(const std::string& value);

    std::string getAccountStatus() const override { return accountStatus_; }
    void setAccountStatus(const std::string& value);

    UserRole getRole() const override;
    std::set<std::string> getPermissions() const override;

    // UML Operations
    Vehicle registerVehicle(const std::string& plate,
                            const std::string& make,
                            const std::string& model,
                            const std::string& color) const;
    std::shared_ptr<Permit> applyForPermit(const std::string& permitId,
                                           const std::string& plate,
                                           const std::string& zoneId,
                                           int durationDays = 120) const;
    Payment payFine(const std::string& fineId,
                    double amount,
                    const std::string& paymentMethod = "Simulated Card") const;
};

class ParkingOfficer : public User {
private:
    std::string badgeNumber_;
    std::string assignedZoneId_;

public:
    ParkingOfficer(const std::string& userId,
                   const std::string& fullName,
                   const std::string& email,
                   const std::string& passwordHash,
                   const std::string& badgeNumber,
                   const std::string& assignedZoneId = "Z1");

    const std::string& getBadgeNumber() const { return badgeNumber_; }
    void setBadgeNumber(const std::string& value);

    const std::string& getAssignedZoneId() const { return assignedZoneId_; }
    void setAssignedZoneId(const std::string& value) { assignedZoneId_ = value; }

    UserRole getRole() const override { return UserRole::SecurityOfficer; }
    std::set<std::string> getPermissions() const override;

    // UML Operations
    std::string scanPlate(const std::string& plate) const;
    bool verifyPermit(const std::shared_ptr<Permit>& permit) const;
    Violation issueViolation(const std::string& violationId,
                             const std::string& plate,
                             const std::string& violationType,
                             const std::string& timestamp,
                             double fineAmount,
                             const std::string& evidencePhotoUrl = "",
                             const std::string& zoneId = "") const;
};

class SystemAdmin : public User {
private:
    std::string adminId_;
    int clearanceLevel_;

public:
    SystemAdmin(const std::string& userId,
                const std::string& fullName,
                const std::string& email,
                const std::string& passwordHash,
                const std::string& adminId,
                int clearanceLevel = 3);

    const std::string& getAdminId() const { return adminId_; }
    void setAdminId(const std::string& value);

    int getClearanceLevel() const { return clearanceLevel_; }
    void setClearanceLevel(int value);

    UserRole getRole() const override { return UserRole::ParkingAdmin; }
    std::set<std::string> getPermissions() const override;

    // UML Operations
    void reviewPermit(Permit& permit, bool approve, const std::string& reason = "") const;
    void manageZones(ParkingZone& zone, const ParkingSpace& space) const;
    void reviewAppeal(Fine& fine, bool accept) const;
};

class FinanceOfficer : public User {
private:
    std::string department_;

public:
    FinanceOfficer(const std::string& userId,
                   const std::string& fullName,
                   const std::string& email,
                   const std::string& passwordHash,
                   const std::string& department = "Finance Office");

    const std::string& getDepartment() const { return department_; }
    UserRole getRole() const override { return UserRole::FinanceOffice; }
    std::set<std::string> getPermissions() const override;
};

class UniversityManager : public User {
private:
    std::string office_;

public:
    UniversityManager(const std::string& userId,
                      const std::string& fullName,
                      const std::string& email,
                      const std::string& passwordHash,
                      const std::string& office = "University Management");

    const std::string& getOffice() const { return office_; }
    UserRole getRole() const override { return UserRole::UniversityManagement; }
    std::set<std::string> getPermissions() const override;
};

// ============================================================================
// 2. Permit Hierarchy (Abstract Base Class + 3 Subclasses, Figure 14.1)
// ============================================================================

class Permit {
private:
    std::string permitId_;
    std::string issueDate_;   // YYYY-MM-DD
    std::string expiryDate_;  // YYYY-MM-DD
    PermitStatus status_;
    std::string vehiclePlate_;
    std::string ownerId_;
    std::string zoneId_;
    std::string rejectionReason_;

public:
    Permit(const std::string& permitId,
           const std::string& issueDate,
           const std::string& expiryDate,
           const std::string& vehiclePlate,
           const std::string& ownerId = "",
           const std::string& zoneId = "Z1",
           PermitStatus status = PermitStatus::Pending,
           const std::string& rejectionReason = "");
    virtual ~Permit() = default;

    const std::string& getPermitId() const { return permitId_; }
    const std::string& getIssueDate() const { return issueDate_; }
    const std::string& getExpiryDate() const { return expiryDate_; }
    PermitStatus getStatus() const { return status_; }
    const std::string& getVehiclePlate() const { return vehiclePlate_; }
    const std::string& getOwnerId() const { return ownerId_; }
    const std::string& getZoneId() const { return zoneId_; }
    const std::string& getRejectionReason() const { return rejectionReason_; }

    // Figure 14.1 State Transitions
    void activate();
    void reject(const std::string& reason);
    void renew(int extendDays = 120);
    void revoke();
    void markExpired(const std::string& referenceDate = "");
    bool isValid(const std::string& referenceDate = "") const;

    virtual std::string getPermitType() const = 0;
    virtual double calculateFee() const = 0;
};

class StudentPermit : public Permit {
private:
    std::string semester_;
    std::string allowedZoneType_;

public:
    StudentPermit(const std::string& permitId,
                  const std::string& issueDate,
                  const std::string& expiryDate,
                  const std::string& vehiclePlate,
                  const std::string& ownerId = "",
                  const std::string& zoneId = "Z1",
                  PermitStatus status = PermitStatus::Pending,
                  const std::string& semester = "Fall 2026",
                  const std::string& allowedZoneType = "Student",
                  const std::string& rejectionReason = "");

    const std::string& getSemester() const { return semester_; }
    const std::string& getAllowedZoneType() const { return allowedZoneType_; }

    std::string getPermitType() const override { return "StudentPermit"; }
    double calculateFee() const override;
};

class FacultyStaffPermit : public Permit {
private:
    std::string department_;
    bool reservedAccess_;

public:
    FacultyStaffPermit(const std::string& permitId,
                       const std::string& issueDate,
                       const std::string& expiryDate,
                       const std::string& vehiclePlate,
                       const std::string& ownerId = "",
                       const std::string& zoneId = "Z2",
                       PermitStatus status = PermitStatus::Pending,
                       const std::string& department = "General",
                       bool reservedAccess = true,
                       const std::string& rejectionReason = "");

    const std::string& getDepartment() const { return department_; }
    bool hasReservedAccess() const { return reservedAccess_; }

    std::string getPermitType() const override { return "FacultyStaffPermit"; }
    double calculateFee() const override;
};

class TemporaryPermit : public Permit {
private:
    std::string visitorName_;
    std::string visitorPhone_;
    std::string vehicleModel_;
    std::string vehicleColor_;

public:
    TemporaryPermit(const std::string& permitId,
                    const std::string& issueDate,
                    const std::string& expiryDate,
                    const std::string& vehiclePlate,
                    const std::string& visitorName,
                    const std::string& visitorPhone,
                    const std::string& vehicleModel = "",
                    const std::string& vehicleColor = "",
                    const std::string& zoneId = "Z3",
                    PermitStatus status = PermitStatus::Pending,
                    const std::string& rejectionReason = "");

    const std::string& getVisitorName() const { return visitorName_; }
    const std::string& getVisitorPhone() const { return visitorPhone_; }
    const std::string& getVehicleModel() const { return vehicleModel_; }
    const std::string& getVehicleColor() const { return vehicleColor_; }

    std::string getPermitType() const override { return "TemporaryPermit"; }
    double calculateFee() const override;
};

// ============================================================================
// 3. Vehicle
// ============================================================================

class Vehicle {
private:
    std::string plateNumber_;
    std::string make_;
    std::string model_;
    std::string color_;
    std::string ownerId_;

public:
    Vehicle() = default;
    Vehicle(const std::string& plateNumber,
            const std::string& make,
            const std::string& model,
            const std::string& color,
            const std::string& ownerId = "");

    const std::string& getPlateNumber() const { return plateNumber_; }
    const std::string& getMake() const { return make_; }
    const std::string& getModel() const { return model_; }
    const std::string& getColor() const { return color_; }
    const std::string& getOwnerId() const { return ownerId_; }

    bool validateRegistration() const;
    bool matchesDetails(const std::string& plate,
                        const std::string& model,
                        const std::string& color) const;
};

// ============================================================================
// 4. ParkingZone (Composition 1 to 1..* ParkingSpace) & Figure 14.3
// ============================================================================

class ParkingSpace {
private:
    std::string spaceId_;
    std::string spaceNumber_;
    std::string spaceType_;
    SpaceStatus status_{SpaceStatus::Available};
    std::string zoneId_;
    std::string reservedFor_;

public:
    ParkingSpace() = default;
    ParkingSpace(const std::string& spaceId,
                 const std::string& spaceNumber,
                 const std::string& spaceType = "Standard",
                 SpaceStatus status = SpaceStatus::Available,
                 const std::string& zoneId = "Z1",
                 const std::string& reservedFor = "");

    const std::string& getSpaceId() const { return spaceId_; }
    const std::string& getSpaceNumber() const { return spaceNumber_; }
    const std::string& getSpaceType() const { return spaceType_; }
    SpaceStatus getStatus() const { return status_; }
    const std::string& getZoneId() const { return zoneId_; }
    const std::string& getReservedFor() const { return reservedFor_; }

    // Figure 14.3 State Transitions
    void occupy(const std::string& plate = "");
    void release();
    void reserve(const std::string& assignee = "Faculty Priority");
    void cancelReservation();
};

class ParkingZone {
private:
    std::string zoneId_;
    std::string zoneName_;
    int totalCapacity_{0};
    std::vector<ParkingSpace> spaces_;

public:
    ParkingZone() = default;
    ParkingZone(const std::string& zoneId,
                const std::string& zoneName,
                int totalCapacity = 0,
                const std::vector<ParkingSpace>& spaces = {});

    const std::string& getZoneId() const { return zoneId_; }
    const std::string& getZoneName() const { return zoneName_; }
    int getTotalCapacity() const;
    int getAvailableSpaces() const { return getAvailableCount(); }
    const std::vector<ParkingSpace>& getSpaces() const { return spaces_; }

    void addSpace(const ParkingSpace& space);
    int getAvailableCount() const;
    ParkingSpace* allocateSpace();
};

// ============================================================================
// 5. Violation (Composition 1 to 1 Fine) & Figure 14.2
// ============================================================================

class Fine {
private:
    std::string fineId_;
    double amount_{0.0};
    std::string dueDate_;
    FineStatus status_{FineStatus::Unpaid};
    std::string violationId_;
    std::string appealReason_;
    std::string appealDate_;
    std::string appealRef_;

public:
    Fine() = default;
    Fine(const std::string& fineId,
         double amount,
         const std::string& dueDate,
         FineStatus status = FineStatus::Unpaid,
         const std::string& violationId = "",
         const std::string& appealReason = "",
         const std::string& appealDate = "",
         const std::string& appealRef = "");

    const std::string& getFineId() const { return fineId_; }
    double getAmount() const { return amount_; }
    void setAmount(double value);
    const std::string& getDueDate() const { return dueDate_; }
    FineStatus getStatus() const { return status_; }
    const std::string& getViolationId() const { return violationId_; }
    const std::string& getAppealReason() const { return appealReason_; }
    const std::string& getAppealDate() const { return appealDate_; }
    const std::string& getAppealRef() const { return appealRef_; }

    // Figure 14.2 Operations & State Transitions
    void applyLatePenalty(double penaltyRate = 0.20, const std::string& referenceDate = "");
    void markPaid();
    void submitAppeal(const std::string& reason,
                      const std::string& appealRef,
                      const std::string& violationDate,
                      const std::string& referenceDate = "");
    void waive();
    void rejectAppeal();
};

class Violation {
private:
    std::string violationId_;
    std::string timestamp_;  // YYYY-MM-DD HH:MM
    std::string violationType_;
    std::string evidencePhotoUrl_;
    std::string plateNumber_;
    std::string officerId_;
    std::string zoneId_;
    Fine fine_;  // 1:1 Composition
    bool recorded_{false};

public:
    Violation() = default;
    Violation(const std::string& violationId,
              const std::string& timestamp,
              const std::string& violationType,
              const std::string& evidencePhotoUrl,
              const std::string& plateNumber,
              const std::string& officerId,
              const std::string& zoneId,
              double fineAmount);
    Violation(const std::string& violationId,
              const std::string& timestamp,
              const std::string& violationType,
              const std::string& evidencePhotoUrl,
              const std::string& plateNumber,
              const std::string& officerId,
              const std::string& zoneId,
              const Fine& fine);

    const std::string& getViolationId() const { return violationId_; }
    const std::string& getTimestamp() const { return timestamp_; }
    const std::string& getViolationType() const { return violationType_; }
    const std::string& getEvidencePhotoUrl() const { return evidencePhotoUrl_; }
    const std::string& getPlateNumber() const { return plateNumber_; }
    const std::string& getOfficerId() const { return officerId_; }
    const std::string& getZoneId() const { return zoneId_; }
    const Fine& getFine() const { return fine_; }
    Fine& getFineMutable() { return fine_; }

    void recordViolation();
};

// ============================================================================
// 6. Payment
// ============================================================================

class Payment {
private:
    std::string paymentId_;
    double amount_{0.0};
    std::string paymentDate_;
    std::string paymentMethod_;
    std::string transactionRef_;
    std::string fineId_;
    std::string permitId_;
    std::string userId_;
    std::string status_{"Pending"};

public:
    Payment() = default;
    Payment(const std::string& paymentId,
            double amount,
            const std::string& paymentDate,
            const std::string& paymentMethod,
            const std::string& transactionRef,
            const std::string& fineId = "",
            const std::string& permitId = "",
            const std::string& userId = "",
            const std::string& status = "Pending");

    const std::string& getPaymentId() const { return paymentId_; }
    double getAmount() const { return amount_; }
    const std::string& getPaymentDate() const { return paymentDate_; }
    const std::string& getPaymentMethod() const { return paymentMethod_; }
    const std::string& getTransactionRef() const { return transactionRef_; }
    const std::string& getFineId() const { return fineId_; }
    const std::string& getPermitId() const { return permitId_; }
    const std::string& getUserId() const { return userId_; }
    const std::string& getStatus() const { return status_; }

    bool processTransaction(bool gatewayApproved);
    std::string generateReceipt() const;
};

}  // namespace cpms

#endif  // CPMS_MODELS_H
