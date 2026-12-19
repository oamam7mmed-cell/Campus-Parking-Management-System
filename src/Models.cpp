#include "Models.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <regex>
#include <sstream>
#include <stdexcept>

#include "Security.h"

namespace cpms {

// ============================================================================
// User Hierarchy
// ============================================================================

User::User(const std::string& userId,
           const std::string& fullName,
           const std::string& email,
           const std::string& passwordHash) {
    setUserId(userId);
    setFullName(fullName);
    setEmail(email);
    setPasswordHash(passwordHash);
}

void User::setUserId(const std::string& value) {
    std::string t = utils::trim(value);
    if (t.empty()) throw std::invalid_argument("userId cannot be empty.");
    userId_ = t;
}

void User::setFullName(const std::string& value) {
    std::string t = utils::trim(value);
    if (t.empty()) throw std::invalid_argument("fullName cannot be empty.");
    fullName_ = t;
}

void User::setEmail(const std::string& value) {
    std::string t = utils::toLower(utils::trim(value));
    if (t.empty() || t.find('@') == std::string::npos) {
        throw std::invalid_argument("A valid email address is required.");
    }
    email_ = t;
}

void User::setPasswordHash(const std::string& value) {
    if (utils::trim(value).empty()) throw std::invalid_argument("passwordHash cannot be empty.");
    passwordHash_ = value;
}

bool User::login(const std::string& plainPassword) {
    if (utils::verifyPassword(passwordHash_, plainPassword)) {
        loggedIn_ = true;
        return true;
    }
    return false;
}

void User::logout() { loggedIn_ = false; }

void User::updateProfile(const std::string& fullName,
                         const std::string& email,
                         const std::string& newPassword) {
    if (!fullName.empty()) setFullName(fullName);
    if (!email.empty()) setEmail(email);
    if (!newPassword.empty()) {
        if (newPassword.size() < 4) {
            throw std::invalid_argument("Password must be at least 4 characters.");
        }
        setPasswordHash(utils::hashPassword(newPassword));
    }
}

// --- Applicant ---

Applicant::Applicant(const std::string& userId,
                     const std::string& fullName,
                     const std::string& email,
                     const std::string& passwordHash,
                     const std::string& universityId,
                     const std::string& applicantType,
                     const std::string& accountStatus)
    : User(userId, fullName, email, passwordHash) {
    setUniversityId(universityId);
    setApplicantType(applicantType);
    setAccountStatus(accountStatus);
}

void Applicant::setUniversityId(const std::string& value) {
    std::string t = utils::trim(value);
    if (t.empty()) throw std::invalid_argument("universityId cannot be empty.");
    universityId_ = t;
}

void Applicant::setApplicantType(const std::string& value) {
    std::string t = utils::trim(value);
    if (t != "Student" && t != "Faculty Staff") {
        throw std::invalid_argument("applicantType must be 'Student' or 'Faculty Staff'.");
    }
    applicantType_ = t;
}

void Applicant::setAccountStatus(const std::string& value) {
    if (value != "Active" && value != "Suspended" && value != "Inactive") {
        throw std::invalid_argument("Invalid accountStatus.");
    }
    accountStatus_ = value;
}

UserRole Applicant::getRole() const {
    return (applicantType_ == "Faculty Staff") ? UserRole::FacultyStaff : UserRole::Student;
}

std::set<std::string> Applicant::getPermissions() const {
    std::set<std::string> perms = {
        "register_vehicle", "submit_permit", "view_parking_status",
        "view_fines",       "pay_fine",      "appeal_violation"
    };
    if (applicantType_ == "Faculty Staff") {
        perms.insert("access_priority_zones");
    }
    return perms;
}

Vehicle Applicant::registerVehicle(const std::string& plate,
                                   const std::string& make,
                                   const std::string& model,
                                   const std::string& color) const {
    return Vehicle(plate, make, model, color, getUserId());
}

std::shared_ptr<Permit> Applicant::applyForPermit(const std::string& permitId,
                                                  const std::string& plate,
                                                  const std::string& zoneId,
                                                  int durationDays) const {
    std::string today = utils::todayDate();
    std::string expiry = utils::addDays(today, std::max(1, durationDays));
    if (getRole() == UserRole::FacultyStaff) {
        return std::make_shared<FacultyStaffPermit>(
            permitId, today, expiry, plate, getUserId(), zoneId);
    }
    return std::make_shared<StudentPermit>(
        permitId, today, expiry, plate, getUserId(), zoneId);
}

Payment Applicant::payFine(const std::string& fineId,
                           double amount,
                           const std::string& paymentMethod) const {
    return Payment(utils::generateId("PAY"),
                   amount,
                   utils::nowTimestamp(),
                   paymentMethod,
                   utils::generateId("TXN"),
                   fineId,
                   "",
                   getUserId());
}

// --- ParkingOfficer ---

ParkingOfficer::ParkingOfficer(const std::string& userId,
                               const std::string& fullName,
                               const std::string& email,
                               const std::string& passwordHash,
                               const std::string& badgeNumber,
                               const std::string& assignedZoneId)
    : User(userId, fullName, email, passwordHash), assignedZoneId_(assignedZoneId) {
    setBadgeNumber(badgeNumber);
}

void ParkingOfficer::setBadgeNumber(const std::string& value) {
    std::string t = utils::trim(value);
    if (t.empty()) throw std::invalid_argument("badgeNumber cannot be empty.");
    badgeNumber_ = t;
}

std::set<std::string> ParkingOfficer::getPermissions() const {
    return {"decide_gate_entry", "view_entry_exit_logs", "record_violation", "view_parking_status"};
}

std::string ParkingOfficer::scanPlate(const std::string& plate) const {
    std::string t = utils::toUpper(utils::trim(plate));
    if (t.empty()) throw std::invalid_argument("Plate number cannot be empty.");
    return t;
}

bool ParkingOfficer::verifyPermit(const std::shared_ptr<Permit>& permit) const {
    return permit != nullptr && permit->isValid();
}

Violation ParkingOfficer::issueViolation(const std::string& violationId,
                                         const std::string& plate,
                                         const std::string& violationType,
                                         const std::string& timestamp,
                                         double fineAmount,
                                         const std::string& evidencePhotoUrl,
                                         const std::string& zoneId) const {
    return Violation(violationId,
                     timestamp,
                     violationType,
                     evidencePhotoUrl,
                     plate,
                     getUserId(),
                     zoneId.empty() ? assignedZoneId_ : zoneId,
                     fineAmount);
}

// --- SystemAdmin ---

SystemAdmin::SystemAdmin(const std::string& userId,
                         const std::string& fullName,
                         const std::string& email,
                         const std::string& passwordHash,
                         const std::string& adminId,
                         int clearanceLevel)
    : User(userId, fullName, email, passwordHash) {
    setAdminId(adminId);
    setClearanceLevel(clearanceLevel);
}

void SystemAdmin::setAdminId(const std::string& value) {
    std::string t = utils::trim(value);
    if (t.empty()) throw std::invalid_argument("adminId cannot be empty.");
    adminId_ = t;
}

void SystemAdmin::setClearanceLevel(int value) {
    if (value < 1) throw std::invalid_argument("clearanceLevel must be >= 1.");
    clearanceLevel_ = value;
}

std::set<std::string> SystemAdmin::getPermissions() const {
    return {
        "review_permit", "approve_permit",     "reject_permit",
        "renew_cancel_permit", "manage_zones", "view_parking_status",
        "manage_accounts", "review_appeal",    "view_reports",
        "view_entry_exit_logs", "view_payment_logs"
    };
}

void SystemAdmin::reviewPermit(Permit& permit, bool approve, const std::string& reason) const {
    if (approve) {
        permit.activate();
    } else {
        permit.reject(reason);
    }
}

void SystemAdmin::manageZones(ParkingZone& zone, const ParkingSpace& space) const {
    zone.addSpace(space);
}

void SystemAdmin::reviewAppeal(Fine& fine, bool accept) const {
    if (accept) {
        fine.waive();
    } else {
        fine.rejectAppeal();
    }
}

// --- FinanceOfficer & UniversityManager ---

FinanceOfficer::FinanceOfficer(const std::string& userId,
                               const std::string& fullName,
                               const std::string& email,
                               const std::string& passwordHash,
                               const std::string& department)
    : User(userId, fullName, email, passwordHash), department_(department) {}

std::set<std::string> FinanceOfficer::getPermissions() const {
    return {"view_fines", "view_reports", "view_payment_logs", "view_parking_status"};
}

UniversityManager::UniversityManager(const std::string& userId,
                                     const std::string& fullName,
                                     const std::string& email,
                                     const std::string& passwordHash,
                                     const std::string& office)
    : User(userId, fullName, email, passwordHash), office_(office) {}

std::set<std::string> UniversityManager::getPermissions() const {
    return {"view_reports", "view_parking_status"};
}

// ============================================================================
// Permit Hierarchy (Figure 14.1)
// ============================================================================

Permit::Permit(const std::string& permitId,
               const std::string& issueDate,
               const std::string& expiryDate,
               const std::string& vehiclePlate,
               const std::string& ownerId,
               const std::string& zoneId,
               PermitStatus status,
               const std::string& rejectionReason)
    : permitId_(utils::trim(permitId)),
      issueDate_(issueDate),
      expiryDate_(expiryDate),
      status_(status),
      vehiclePlate_(utils::toUpper(utils::trim(vehiclePlate))),
      ownerId_(utils::trim(ownerId)),
      zoneId_(zoneId.empty() ? "Z1" : zoneId),
      rejectionReason_(rejectionReason) {
    if (permitId_.empty()) throw std::invalid_argument("permitId cannot be empty.");
    if (vehiclePlate_.empty()) throw std::invalid_argument("vehiclePlate cannot be empty.");
}

void Permit::activate() {
    if (status_ != PermitStatus::Pending) {
        throw std::logic_error("Cannot approve permit in status '" + toString(status_) + "'.");
    }
    status_ = PermitStatus::Approved;
    rejectionReason_.clear();
}

void Permit::reject(const std::string& reason) {
    if (status_ != PermitStatus::Pending) {
        throw std::logic_error("Cannot reject permit in status '" + toString(status_) + "'.");
    }
    std::string r = utils::trim(reason);
    if (r.empty()) {
        throw std::invalid_argument("A rejection reason is required.");
    }
    status_ = PermitStatus::Rejected;
    rejectionReason_ = r;
}

void Permit::renew(int extendDays) {
    if (status_ != PermitStatus::Approved) {
        throw std::logic_error("Cannot renew permit in status '" + toString(status_) + "'.");
    }
    if (extendDays <= 0) throw std::invalid_argument("extendDays must be positive.");
    std::string today = utils::todayDate();
    std::string base = (expiryDate_ > today) ? expiryDate_ : today;
    expiryDate_ = utils::addDays(base, extendDays);
}

void Permit::revoke() {
    if (status_ != PermitStatus::Approved) {
        throw std::logic_error("Cannot cancel/revoke permit in status '" + toString(status_) + "'.");
    }
    status_ = PermitStatus::Cancelled;
}

void Permit::markExpired(const std::string& referenceDate) {
    std::string ref = referenceDate.empty() ? utils::todayDate() : referenceDate;
    if (status_ == PermitStatus::Approved && ref > expiryDate_) {
        status_ = PermitStatus::Expired;
    }
}

bool Permit::isValid(const std::string& referenceDate) const {
    if (status_ != PermitStatus::Approved) return false;
    std::string ref = referenceDate.empty() ? utils::todayDate() : referenceDate;
    return ref <= expiryDate_;
}

StudentPermit::StudentPermit(const std::string& permitId,
                             const std::string& issueDate,
                             const std::string& expiryDate,
                             const std::string& vehiclePlate,
                             const std::string& ownerId,
                             const std::string& zoneId,
                             PermitStatus status,
                             const std::string& semester,
                             const std::string& allowedZoneType,
                             const std::string& rejectionReason)
    : Permit(permitId, issueDate, expiryDate, vehiclePlate, ownerId, zoneId, status, rejectionReason),
      semester_(semester.empty() ? "Fall 2026" : semester),
      allowedZoneType_(allowedZoneType.empty() ? "Student" : allowedZoneType) {}

double StudentPermit::calculateFee() const {
    double fee = Config::STUDENT_PERMIT_BASE_FEE;
    if (utils::toLower(allowedZoneType_) == "priority") {
        fee += Config::STUDENT_PRIORITY_SURCHARGE;
    }
    return fee;
}

FacultyStaffPermit::FacultyStaffPermit(const std::string& permitId,
                                       const std::string& issueDate,
                                       const std::string& expiryDate,
                                       const std::string& vehiclePlate,
                                       const std::string& ownerId,
                                       const std::string& zoneId,
                                       PermitStatus status,
                                       const std::string& department,
                                       bool reservedAccess,
                                       const std::string& rejectionReason)
    : Permit(permitId, issueDate, expiryDate, vehiclePlate, ownerId, zoneId, status, rejectionReason),
      department_(department.empty() ? "General" : department),
      reservedAccess_(reservedAccess) {}

double FacultyStaffPermit::calculateFee() const {
    double fee = Config::FACULTY_PERMIT_BASE_FEE;
    if (reservedAccess_) fee += Config::FACULTY_RESERVED_SURCHARGE;
    return fee;
}

TemporaryPermit::TemporaryPermit(const std::string& permitId,
                                 const std::string& issueDate,
                                 const std::string& expiryDate,
                                 const std::string& vehiclePlate,
                                 const std::string& visitorName,
                                 const std::string& visitorPhone,
                                 const std::string& vehicleModel,
                                 const std::string& vehicleColor,
                                 const std::string& zoneId,
                                 PermitStatus status,
                                 const std::string& rejectionReason)
    : Permit(permitId, issueDate, expiryDate, vehiclePlate, "", zoneId, status, rejectionReason),
      visitorName_(utils::trim(visitorName)),
      visitorPhone_(utils::trim(visitorPhone)),
      vehicleModel_(utils::trim(vehicleModel)),
      vehicleColor_(utils::trim(vehicleColor)) {
    if (visitorName_.empty()) throw std::invalid_argument("visitorName cannot be empty.");
    if (visitorPhone_.empty()) throw std::invalid_argument("visitorPhone cannot be empty.");
}

double TemporaryPermit::calculateFee() const {
    int days = std::max(1, utils::daysBetween(getIssueDate(), getExpiryDate()));
    return static_cast<double>(days) * Config::VISITOR_DAILY_FEE;
}

// ============================================================================
// Vehicle
// ============================================================================

Vehicle::Vehicle(const std::string& plateNumber,
                 const std::string& make,
                 const std::string& model,
                 const std::string& color,
                 const std::string& ownerId)
    : plateNumber_(utils::toUpper(utils::trim(plateNumber))),
      make_(utils::trim(make)),
      model_(utils::trim(model)),
      color_(utils::trim(color)),
      ownerId_(utils::trim(ownerId)) {}

bool Vehicle::validateRegistration() const {
    if (plateNumber_.empty() || model_.empty() || color_.empty()) return false;
    static const std::regex platePattern("^[A-Z0-9\\- ]{2,15}$");
    return std::regex_match(plateNumber_, platePattern);
}

bool Vehicle::matchesDetails(const std::string& plate,
                             const std::string& model,
                             const std::string& color) const {
    if (plateNumber_ != utils::toUpper(utils::trim(plate))) return false;
    std::string givenModel = utils::normalizeSpaces(model);
    std::string regModel = utils::normalizeSpaces(model_);
    std::string combined = utils::normalizeSpaces(make_ + " " + model_);
    if (givenModel != regModel && givenModel != combined) return false;
    return utils::toLower(color_) == utils::toLower(utils::trim(color));
}

// ============================================================================
// ParkingSpace & ParkingZone (Figure 14.3)
// ============================================================================

ParkingSpace::ParkingSpace(const std::string& spaceId,
                           const std::string& spaceNumber,
                           const std::string& spaceType,
                           SpaceStatus status,
                           const std::string& zoneId,
                           const std::string& reservedFor)
    : spaceId_(utils::trim(spaceId)),
      spaceNumber_(utils::trim(spaceNumber)),
      spaceType_(spaceType.empty() ? "Standard" : spaceType),
      status_(status),
      zoneId_(zoneId.empty() ? "Z1" : zoneId),
      reservedFor_(reservedFor) {
    if (spaceId_.empty()) throw std::invalid_argument("spaceId cannot be empty.");
    if (spaceNumber_.empty()) throw std::invalid_argument("spaceNumber cannot be empty.");
}

void ParkingSpace::occupy(const std::string& plate) {
    if (status_ == SpaceStatus::Occupied) {
        throw std::logic_error("Space " + spaceNumber_ + " is already Occupied.");
    }
    if (status_ == SpaceStatus::Reserved && !reservedFor_.empty() && !plate.empty() &&
        utils::toUpper(reservedFor_) != utils::toUpper(utils::trim(plate))) {
        throw std::logic_error("Space " + spaceNumber_ + " is reserved for " + reservedFor_ + ".");
    }
    status_ = SpaceStatus::Occupied;
}

void ParkingSpace::release() {
    if (status_ != SpaceStatus::Occupied) {
        throw std::logic_error("Space " + spaceNumber_ + " is not currently Occupied.");
    }
    status_ = reservedFor_.empty() ? SpaceStatus::Available : SpaceStatus::Reserved;
}

void ParkingSpace::reserve(const std::string& assignee) {
    if (status_ != SpaceStatus::Available) {
        throw std::logic_error("Cannot reserve space " + spaceNumber_ + " from status '" +
                               toString(status_) + "'.");
    }
    reservedFor_ = assignee.empty() ? "Reserved" : utils::trim(assignee);
    status_ = SpaceStatus::Reserved;
}

void ParkingSpace::cancelReservation() {
    if (status_ != SpaceStatus::Reserved) {
        throw std::logic_error("Space " + spaceNumber_ + " is not Reserved.");
    }
    reservedFor_.clear();
    status_ = SpaceStatus::Available;
}

ParkingZone::ParkingZone(const std::string& zoneId,
                         const std::string& zoneName,
                         int totalCapacity,
                         const std::vector<ParkingSpace>& spaces)
    : zoneId_(utils::trim(zoneId)),
      zoneName_(utils::trim(zoneName)),
      totalCapacity_(std::max(totalCapacity, static_cast<int>(spaces.size()))),
      spaces_(spaces) {
    if (zoneId_.empty()) throw std::invalid_argument("zoneId cannot be empty.");
    if (zoneName_.empty()) throw std::invalid_argument("zoneName cannot be empty.");
}

int ParkingZone::getTotalCapacity() const {
    return std::max(totalCapacity_, static_cast<int>(spaces_.size()));
}

void ParkingZone::addSpace(const ParkingSpace& space) {
    spaces_.push_back(space);
    if (static_cast<int>(spaces_.size()) > totalCapacity_) {
        totalCapacity_ = static_cast<int>(spaces_.size());
    }
}

int ParkingZone::getAvailableCount() const {
    int count = 0;
    for (const auto& sp : spaces_) {
        if (sp.getStatus() == SpaceStatus::Available) ++count;
    }
    return count;
}

ParkingSpace* ParkingZone::allocateSpace() {
    for (auto& sp : spaces_) {
        if (sp.getStatus() == SpaceStatus::Available) {
            sp.occupy();
            return &sp;
        }
    }
    return nullptr;
}

// ============================================================================
// Fine & Violation (Figure 14.2)
// ============================================================================

Fine::Fine(const std::string& fineId,
           double amount,
           const std::string& dueDate,
           FineStatus status,
           const std::string& violationId,
           const std::string& appealReason,
           const std::string& appealDate,
           const std::string& appealRef)
    : fineId_(utils::trim(fineId)),
      dueDate_(dueDate),
      status_(status),
      violationId_(violationId),
      appealReason_(appealReason),
      appealDate_(appealDate),
      appealRef_(appealRef) {
    if (fineId_.empty()) throw std::invalid_argument("fineId cannot be empty.");
    setAmount(amount);
}

void Fine::setAmount(double value) {
    if (value < 0.0) throw std::invalid_argument("Fine amount cannot be negative.");
    amount_ = std::round(value * 100.0) / 100.0;
}

void Fine::applyLatePenalty(double penaltyRate, const std::string& referenceDate) {
    std::string ref = referenceDate.empty() ? utils::todayDate() : referenceDate;
    if (status_ == FineStatus::Unpaid && ref > dueDate_) {
        setAmount(amount_ * (1.0 + penaltyRate));
    }
}

void Fine::markPaid() {
    if (status_ != FineStatus::Unpaid) {
        throw std::logic_error("Cannot mark fine Paid from status '" + toString(status_) + "'.");
    }
    status_ = FineStatus::Paid;
}

void Fine::submitAppeal(const std::string& reason,
                        const std::string& appealRef,
                        const std::string& violationDate,
                        const std::string& referenceDate) {
    if (status_ == FineStatus::UnderAppeal) {
        throw std::logic_error("An appeal for this violation is already pending review.");
    }
    if (status_ != FineStatus::Unpaid) {
        throw std::logic_error("Cannot appeal a fine in status '" + toString(status_) + "'.");
    }
    std::string r = utils::trim(reason);
    if (r.empty()) throw std::invalid_argument("Appeal reason cannot be empty.");

    std::string ref = referenceDate.empty() ? utils::todayDate() : referenceDate;
    if (utils::daysBetween(violationDate, ref) > Config::APPEAL_WINDOW_DAYS) {
        throw std::logic_error("Appeal deadline (14 days) has passed.");
    }
    status_ = FineStatus::UnderAppeal;
    appealReason_ = r;
    appealDate_ = ref;
    appealRef_ = appealRef;
}

void Fine::waive() {
    if (status_ != FineStatus::UnderAppeal && status_ != FineStatus::Unpaid) {
        throw std::logic_error("Cannot waive fine in status '" + toString(status_) + "'.");
    }
    status_ = FineStatus::Cancelled;
}

void Fine::rejectAppeal() {
    if (status_ != FineStatus::UnderAppeal) {
        throw std::logic_error("Cannot reject appeal for fine in status '" + toString(status_) + "'.");
    }
    status_ = FineStatus::Unpaid;
}

Violation::Violation(const std::string& violationId,
                     const std::string& timestamp,
                     const std::string& violationType,
                     const std::string& evidencePhotoUrl,
                     const std::string& plateNumber,
                     const std::string& officerId,
                     const std::string& zoneId,
                     double fineAmount)
    : violationId_(utils::trim(violationId)),
      timestamp_(utils::trim(timestamp)),
      violationType_(utils::trim(violationType)),
      evidencePhotoUrl_(utils::trim(evidencePhotoUrl)),
      plateNumber_(utils::toUpper(utils::trim(plateNumber))),
      officerId_(utils::trim(officerId)),
      zoneId_(utils::trim(zoneId)),
      fine_("FINE-" + utils::trim(violationId),
            fineAmount,
            utils::addDays(timestamp.substr(0, 10), 14),
            FineStatus::Unpaid,
            utils::trim(violationId)) {
    if (violationId_.empty()) throw std::invalid_argument("violationId cannot be empty.");
    if (violationType_.empty()) throw std::invalid_argument("violationType cannot be empty.");
}

Violation::Violation(const std::string& violationId,
                     const std::string& timestamp,
                     const std::string& violationType,
                     const std::string& evidencePhotoUrl,
                     const std::string& plateNumber,
                     const std::string& officerId,
                     const std::string& zoneId,
                     const Fine& fine)
    : violationId_(utils::trim(violationId)),
      timestamp_(utils::trim(timestamp)),
      violationType_(utils::trim(violationType)),
      evidencePhotoUrl_(utils::trim(evidencePhotoUrl)),
      plateNumber_(utils::toUpper(utils::trim(plateNumber))),
      officerId_(utils::trim(officerId)),
      zoneId_(utils::trim(zoneId)),
      fine_(fine) {}

void Violation::recordViolation() {
    if (plateNumber_.empty() || violationType_.empty() || timestamp_.empty()) {
        throw std::invalid_argument("Missing input");
    }
    recorded_ = true;
}

// ============================================================================
// Payment
// ============================================================================

Payment::Payment(const std::string& paymentId,
                 double amount,
                 const std::string& paymentDate,
                 const std::string& paymentMethod,
                 const std::string& transactionRef,
                 const std::string& fineId,
                 const std::string& permitId,
                 const std::string& userId,
                 const std::string& status)
    : paymentId_(utils::trim(paymentId)),
      paymentDate_(paymentDate),
      paymentMethod_(paymentMethod.empty() ? "Simulated Card" : paymentMethod),
      transactionRef_(transactionRef),
      fineId_(fineId),
      permitId_(permitId),
      userId_(userId),
      status_(status) {
    if (paymentId_.empty()) throw std::invalid_argument("paymentId cannot be empty.");
    if (amount <= 0.0) throw std::invalid_argument("Payment amount must be positive.");
    amount_ = std::round(amount * 100.0) / 100.0;
}

bool Payment::processTransaction(bool gatewayApproved) {
    if (gatewayApproved) {
        status_ = "Success";
        return true;
    }
    status_ = "Failed";
    return false;
}

std::string Payment::generateReceipt() const {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    std::string target = !fineId_.empty() ? ("Fine " + fineId_) : ("Permit " + permitId_);
    oss << "CPMS Payment Receipt | Ref: " << transactionRef_
        << " | ID: " << paymentId_
        << " | Target: " << target
        << " | Amount: $" << amount_
        << " | Method: " << paymentMethod_
        << " | Date: " << paymentDate_
        << " | Status: " << status_;
    return oss.str();
}

}  // namespace cpms
