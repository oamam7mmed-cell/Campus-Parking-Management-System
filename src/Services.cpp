#include "Services.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

#include "Config.h"
#include "Security.h"

namespace cpms {

// ============================================================================
// AuthService
// ============================================================================

AuthService::AuthService(std::shared_ptr<IUserRepository> userRepo,
                         std::shared_ptr<IAuditRepository> auditRepo,
                         std::shared_ptr<IStudentDatabase> studentDb)
    : userRepo_(std::move(userRepo)),
      auditRepo_(std::move(auditRepo)),
      studentDb_(std::move(studentDb)) {}

std::pair<ServiceResult, std::shared_ptr<User>> AuthService::authenticate(
    const std::string& identifier, const std::string& password) {
    std::string id = utils::trim(identifier);
    if (id.empty() || password.empty()) {
        return {{false, "Please enter both your University ID/email and password."}, nullptr};
    }
    auto [verified, dbMsg] = studentDb_->verifyIdentity(id);
    if (!verified) {
        if (utils::toLower(dbMsg).find("unavailable") != std::string::npos) {
            return {{false, dbMsg}, nullptr};
        }
        return {{false, "Invalid credentials. Please check your ID/email and password."}, nullptr};
    }
    auto user = userRepo_->getByIdentifier(id);
    if (!user || !user->login(password)) {
        return {{false, "Invalid credentials. Please check your ID/email and password."}, nullptr};
    }
    return {{true, "Welcome back, " + user->getFullName() + "!"}, user};
}

std::shared_ptr<User> AuthService::getUser(const std::string& userId) const {
    return userRepo_->getById(userId);
}

ServiceResult AuthService::updateProfile(const std::string& userId,
                                         const std::string& fullName,
                                         const std::string& email,
                                         const std::string& newPassword) {
    auto user = userRepo_->getById(userId);
    if (!user) return {false, "User account not found."};
    try {
        user->updateProfile(fullName, email, newPassword);
        userRepo_->save(user);
        return {true, "Profile updated successfully."};
    } catch (const std::exception& ex) {
        return {false, ex.what()};
    }
}

ServiceResult AuthService::checkRole(const std::shared_ptr<User>& user,
                                     const std::set<UserRole>& allowedRoles,
                                     const std::string& action) {
    if (!user) return {false, "Authentication required. Please log in."};
    if (allowedRoles.count(user->getRole()) > 0) return {true, "Authorized"};
    logAccessDenied(user, action);
    return {false, "Access denied"};
}

void AuthService::logAccessDenied(const std::shared_ptr<User>& user, const std::string& action) {
    auditRepo_->logSecurityEvent(
        {user->getUserId(), toString(user->getRole()), action, "Access denied", utils::nowTimestamp()});
}

// ============================================================================
// VehicleService (FR1 / UC2)
// ============================================================================

VehicleService::VehicleService(std::shared_ptr<IVehicleRepository> vehicleRepo,
                               std::shared_ptr<IStudentDatabase> studentDb)
    : vehicleRepo_(std::move(vehicleRepo)), studentDb_(std::move(studentDb)) {}

std::pair<ServiceResult, std::optional<Vehicle>> VehicleService::registerVehicle(
    const std::string& userId,
    const std::string& plate,
    const std::string& model,
    const std::string& color,
    const std::string& make) {
    if (utils::trim(userId).empty()) {
        return {{false, "Missing required field: User ID. Please log in and try again."}, std::nullopt};
    }
    if (utils::trim(plate).empty()) {
        return {{false, "Missing required field: Plate. Please enter the vehicle license plate number and resubmit."}, std::nullopt};
    }
    if (utils::trim(model).empty()) {
        return {{false, "Missing required field: Model. Please enter the vehicle model and resubmit."}, std::nullopt};
    }
    if (utils::trim(color).empty()) {
        return {{false, "Missing required field: Color. Please enter the vehicle color and resubmit."}, std::nullopt};
    }

    auto [verified, dbMsg] = studentDb_->verifyIdentity(userId);
    if (!verified) {
        return {{false, "Identity verification failed: " + dbMsg}, std::nullopt};
    }

    std::string normPlate = utils::toUpper(utils::trim(plate));
    if (vehicleRepo_->getByPlate(normPlate).has_value()) {
        return {{false, "Error: duplicate plate (" + normPlate +
                        "). This license plate is already registered. "
                        "Next step: check the plate number for typos or contact the Parking Administrator."},
                std::nullopt};
    }

    std::string cleanModel = utils::trim(model);
    std::string cleanMake = utils::trim(make);
    if (cleanMake.empty()) {
        std::istringstream iss(cleanModel);
        iss >> cleanMake;
    }

    Vehicle vehicle(normPlate, cleanMake, cleanModel, utils::trim(color), utils::trim(userId));
    if (!vehicle.validateRegistration()) {
        return {{false, "Invalid field format: Plate must be 2-15 alphanumeric characters. Please correct and resubmit."}, std::nullopt};
    }

    try {
        vehicleRepo_->save(vehicle);  // NFR6: persist before confirmation
    } catch (const std::exception&) {
        return {{false, "Error: duplicate plate (" + normPlate +
                        "). This license plate is already registered. "
                        "Next step: check the plate number for typos or contact the Parking Administrator."},
                std::nullopt};
    }

    return {{true, "car is registered"}, vehicle};
}

std::vector<Vehicle> VehicleService::getUserVehicles(const std::string& userId) const {
    return vehicleRepo_->listByOwner(userId);
}

std::vector<Vehicle> VehicleService::getAllVehicles() const {
    return vehicleRepo_->listAll();
}

// ============================================================================
// PermitService (FR2, FR3, FR4, FR6, UC3–UC7, UC10)
// ============================================================================

PermitService::PermitService(std::shared_ptr<IPermitRepository> permitRepo,
                             std::shared_ptr<IVehicleRepository> vehicleRepo,
                             std::shared_ptr<IUserRepository> userRepo,
                             std::shared_ptr<INotificationService> notification,
                             std::shared_ptr<AuthService> auth)
    : permitRepo_(std::move(permitRepo)),
      vehicleRepo_(std::move(vehicleRepo)),
      userRepo_(std::move(userRepo)),
      notification_(std::move(notification)),
      auth_(std::move(auth)) {}

std::string PermitService::resolveRecipient(const std::shared_ptr<Permit>& permit) const {
    if (auto tp = std::dynamic_pointer_cast<TemporaryPermit>(permit)) {
        return tp->getVisitorName() + " (" + tp->getVisitorPhone() + ")";
    }
    if (!permit->getOwnerId().empty()) {
        if (auto u = userRepo_->getById(permit->getOwnerId())) return u->getEmail();
        return permit->getOwnerId();
    }
    return permit->getVehiclePlate();
}

std::pair<ServiceResult, std::shared_ptr<Permit>> PermitService::submitPermitRequest(
    const std::shared_ptr<User>& applicant,
    const std::string& plate,
    const std::string& model,
    const std::string& color,
    const std::string& zoneId,
    int durationDays,
    const std::string& semester,
    const std::string& department,
    bool reservedAccess) {
    if (!applicant) return {{false, "Authentication required."}, nullptr};
    if (utils::trim(plate).empty() || utils::trim(model).empty() || utils::trim(color).empty()) {
        return {{false, "This car isn't registered"}, nullptr};
    }

    auto vehicle = vehicleRepo_->getByPlate(plate);
    if (!vehicle.has_value() || !vehicle->matchesDetails(plate, model, color)) {
        return {{false, "This car isn't registered"}, nullptr};
    }

    // UC3 A2: Block duplicate active (Approved) or Pending permit
    for (const auto& existing : permitRepo_->listByPlate(vehicle->getPlateNumber())) {
        if (existing->getStatus() == PermitStatus::Pending ||
            existing->getStatus() == PermitStatus::Approved) {
            return {{false, "This vehicle already has a " + toString(existing->getStatus()) +
                            " permit (" + existing->getPermitId() + "). Duplicate requests are not allowed."},
                    nullptr};
        }
    }

    std::string pid = utils::generateId("PRM");
    std::string today = utils::todayDate();
    std::string expiry = utils::addDays(today, std::max(1, durationDays));

    std::shared_ptr<Permit> permit;
    if (applicant->getRole() == UserRole::FacultyStaff) {
        permit = std::make_shared<FacultyStaffPermit>(
            pid, today, expiry, vehicle->getPlateNumber(), applicant->getUserId(),
            zoneId.empty() ? "Z2" : zoneId, PermitStatus::Pending, department, reservedAccess);
    } else {
        permit = std::make_shared<StudentPermit>(
            pid, today, expiry, vehicle->getPlateNumber(), applicant->getUserId(),
            zoneId.empty() ? "Z1" : zoneId, PermitStatus::Pending, semester, "Student");
    }

    permitRepo_->save(permit);  // NFR6
    return {{true, "Permit pending"}, permit};
}

ServiceResult PermitService::approvePermit(const std::shared_ptr<User>& actor,
                                           const std::string& permitId) {
    auto authRes = auth_->checkRole(actor, {UserRole::ParkingAdmin}, "approve_permit:" + permitId);
    if (!authRes.ok) return authRes;

    auto permit = permitRepo_->getById(permitId);
    if (!permit) return {false, "Permit request not found."};

    try {
        if (auto admin = std::dynamic_pointer_cast<SystemAdmin>(actor)) {
            admin->reviewPermit(*permit, true);
        } else {
            permit->activate();
        }
    } catch (const std::exception& ex) {
        return {false, ex.what()};
    }

    permitRepo_->save(permit);  // NFR6: save BEFORE confirmation & notification
    bool delivered = notification_->send(
        resolveRecipient(permit), "Parking Permit Approved", "Permission granted",
        {{"permit_id", permit->getPermitId()}, {"plate", permit->getVehiclePlate()}});

    std::string msg = "Permission granted";
    if (!delivered) {
        msg += " (Notification queued for automatic retry due to service outage.)";
    }
    return {true, msg};
}

ServiceResult PermitService::rejectPermit(const std::shared_ptr<User>& actor,
                                          const std::string& permitId,
                                          const std::string& reason) {
    auto authRes = auth_->checkRole(actor, {UserRole::ParkingAdmin}, "reject_permit:" + permitId);
    if (!authRes.ok) return authRes;

    auto permit = permitRepo_->getById(permitId);
    if (!permit) return {false, "Permit request not found."};

    std::string cleanReason = utils::trim(reason);
    if (cleanReason.empty()) {
        // FR4 / AT-10: do nothing, keep Pending, send no notification
        return {false, "Please enter a rejection reason. Request remains Pending."};
    }

    try {
        if (auto admin = std::dynamic_pointer_cast<SystemAdmin>(actor)) {
            admin->reviewPermit(*permit, false, cleanReason);
        } else {
            permit->reject(cleanReason);
        }
    } catch (const std::exception& ex) {
        return {false, ex.what()};
    }

    permitRepo_->save(permit);  // NFR6
    notification_->send(
        resolveRecipient(permit), "Parking Permit Rejected",
        "Permission rejected: " + cleanReason,
        {{"permit_id", permit->getPermitId()}, {"plate", permit->getVehiclePlate()}, {"reason", cleanReason}});

    return {true, "Permission rejected: " + cleanReason};
}

std::pair<ServiceResult, std::shared_ptr<TemporaryPermit>> PermitService::requestTemporaryPermit(
    const std::string& visitorName,
    const std::string& phone,
    const std::string& plate,
    const std::string& model,
    const std::string& color,
    int visitDays) {
    std::vector<std::pair<std::string, std::string>> fields = {
        {"Visitor name", visitorName},
        {"Phone", phone},
        {"Plate", plate},
        {"Model", model},
        {"Color", color},
    };
    for (const auto& [label, val] : fields) {
        if (utils::trim(val).empty()) {
            return {{false, "Request rejected: " + label + " input was not provided. Please enter " +
                            label + " and try again."},
                    nullptr};
        }
    }

    std::string pid = utils::generateId("TMP");
    std::string today = utils::todayDate();
    std::string expiry = utils::addDays(today, std::max(1, visitDays));
    auto tempPermit = std::make_shared<TemporaryPermit>(
        pid, today, expiry, utils::toUpper(utils::trim(plate)),
        utils::trim(visitorName), utils::trim(phone),
        utils::trim(model), utils::trim(color), "Z3", PermitStatus::Pending);

    permitRepo_->save(tempPermit);
    return {{true, "Request sent"}, tempPermit};
}

ServiceResult PermitService::renewPermit(const std::shared_ptr<User>& actor,
                                         const std::string& permitId,
                                         int extendDays) {
    auto authRes = auth_->checkRole(actor, {UserRole::ParkingAdmin}, "renew_permit:" + permitId);
    if (!authRes.ok) return authRes;
    auto permit = permitRepo_->getById(permitId);
    if (!permit) return {false, "Permit not found."};
    try {
        permit->renew(extendDays);
    } catch (const std::exception& ex) {
        return {false, ex.what()};
    }
    permitRepo_->save(permit);
    notification_->send(resolveRecipient(permit), "Parking Permit Renewed",
                        "Permit " + permit->getPermitId() + " renewed until " + permit->getExpiryDate() + ".");
    return {true, "Permit renewed until " + permit->getExpiryDate() + "."};
}

ServiceResult PermitService::cancelPermit(const std::shared_ptr<User>& actor,
                                          const std::string& permitId) {
    auto authRes = auth_->checkRole(actor, {UserRole::ParkingAdmin}, "cancel_permit:" + permitId);
    if (!authRes.ok) return authRes;
    auto permit = permitRepo_->getById(permitId);
    if (!permit) return {false, "Permit not found."};
    try {
        permit->revoke();
    } catch (const std::exception& ex) {
        return {false, ex.what()};
    }
    permitRepo_->save(permit);
    notification_->send(resolveRecipient(permit), "Parking Permit Cancelled",
                        "Permit " + permit->getPermitId() + " has been cancelled.");
    return {true, "Permit " + permit->getPermitId() + " cancelled."};
}

std::vector<std::shared_ptr<Permit>> PermitService::listPending() const {
    return permitRepo_->listPending();
}

std::vector<std::shared_ptr<Permit>> PermitService::listAll() const {
    return permitRepo_->listAll();
}

std::vector<std::shared_ptr<Permit>> PermitService::listUserPermits(const std::string& userId) const {
    return permitRepo_->listByOwner(userId);
}

// ============================================================================
// ParkingService (FR5 / UC8 / UC9)
// ============================================================================

ParkingService::ParkingService(std::shared_ptr<IParkingRepository> parkingRepo,
                               std::shared_ptr<AuthService> auth)
    : parkingRepo_(std::move(parkingRepo)), auth_(std::move(auth)) {}

std::pair<std::vector<ParkingSpace>, std::string> ParkingService::getParkingStatus(
    const std::shared_ptr<User>& actor) const {
    if (!actor) return {{}, "Authentication required. Please log in."};
    auto spaces = parkingRepo_->listSpaces();
    if (spaces.empty()) return {{}, "No parking data available"};
    return {spaces, ""};
}

std::vector<ParkingZone> ParkingService::listZones() const {
    return parkingRepo_->listZones();
}

ServiceResult ParkingService::createZone(const std::shared_ptr<User>& actor,
                                         const std::string& zoneId,
                                         const std::string& zoneName,
                                         int totalCapacity) {
    auto authRes = auth_->checkRole(actor, {UserRole::ParkingAdmin}, "manage_zones:create_zone");
    if (!authRes.ok) return authRes;
    if (utils::trim(zoneId).empty() || utils::trim(zoneName).empty()) {
        return {false, "Zone ID and Zone Name are required."};
    }
    ParkingZone zone(utils::toUpper(utils::trim(zoneId)), utils::trim(zoneName), std::max(1, totalCapacity));
    parkingRepo_->saveZone(zone);
    return {true, "Zone " + zone.getZoneName() + " saved."};
}

ServiceResult ParkingService::createSpace(const std::shared_ptr<User>& actor,
                                          const std::string& zoneId,
                                          const std::string& spaceNumber,
                                          const std::string& spaceType) {
    auto authRes = auth_->checkRole(actor, {UserRole::ParkingAdmin}, "manage_zones:create_space");
    if (!authRes.ok) return authRes;
    if (utils::trim(spaceNumber).empty()) return {false, "Space number is required."};
    if (!parkingRepo_->getZone(zoneId).has_value()) {
        return {false, "Zone " + zoneId + " does not exist."};
    }
    ParkingSpace sp(utils::generateId("SP"), utils::toUpper(utils::trim(spaceNumber)),
                    spaceType.empty() ? "Standard" : spaceType, SpaceStatus::Available, zoneId, "");
    parkingRepo_->saveSpace(sp);
    return {true, "Parking space " + sp.getSpaceNumber() + " created."};
}

ServiceResult ParkingService::updateSpaceState(const std::shared_ptr<User>& actor,
                                               const std::string& spaceId,
                                               const std::string& action,
                                               const std::string& reservedFor) {
    auto authRes = auth_->checkRole(actor, {UserRole::ParkingAdmin}, "manage_zones:space_" + action);
    if (!authRes.ok) return authRes;
    auto spOpt = parkingRepo_->getSpace(spaceId);
    if (!spOpt.has_value()) return {false, "Parking space not found."};
    ParkingSpace sp = *spOpt;
    try {
        if (action == "occupy") sp.occupy();
        else if (action == "release") sp.release();
        else if (action == "reserve") sp.reserve(reservedFor.empty() ? "Faculty Priority" : reservedFor);
        else if (action == "cancel_reservation") sp.cancelReservation();
        else if (action == "delete") {
            if (sp.getStatus() == SpaceStatus::Occupied) {
                return {false, "Cannot remove an Occupied parking space."};
            }
            parkingRepo_->deleteSpace(spaceId);
            return {true, "Space " + sp.getSpaceNumber() + " removed."};
        } else {
            return {false, "Unsupported space action: " + action};
        }
    } catch (const std::exception& ex) {
        return {false, ex.what()};
    }
    parkingRepo_->saveSpace(sp);
    return {true, "Space " + sp.getSpaceNumber() + " updated to " + toString(sp.getStatus()) + "."};
}

// ============================================================================
// GateService (FR7 / UC11 / UC12)
// ============================================================================

GateService::GateService(std::shared_ptr<IPermitRepository> permitRepo,
                         std::shared_ptr<IAuditRepository> auditRepo,
                         std::shared_ptr<IGateController> gateController,
                         std::shared_ptr<AuthService> auth)
    : permitRepo_(std::move(permitRepo)),
      auditRepo_(std::move(auditRepo)),
      gateController_(std::move(gateController)),
      auth_(std::move(auth)) {}

ServiceResult GateService::decideGateEntry(const std::shared_ptr<User>& actor,
                                           const std::string& plateNumber,
                                           const std::string& direction) {
    auto authRes = auth_->checkRole(
        actor, {UserRole::SecurityOfficer, UserRole::ParkingAdmin},
        "decide_gate_entry:" + plateNumber);
    if (!authRes.ok) return authRes;

    std::string cleanPlate = utils::toUpper(utils::trim(plateNumber));
    if (cleanPlate.empty()) return {false, "Denied - Missing plate number"};

    auto permits = permitRepo_->listByPlate(cleanPlate);
    std::string nowIso = utils::nowTimestamp();

    // Table 8.3: Decide solely on permit status (NO free-space check)
    std::shared_ptr<Permit> activePermit = nullptr;
    for (const auto& p : permits) {
        if (p->isValid()) {
            activePermit = p;
            break;
        }
    }

    if (activePermit) {
        bool hwOk = gateController_->sendDecision(cleanPlate, "Allow", "Valid Approved permit");
        auditRepo_->logGateEvent(
            {cleanPlate, direction, "Allowed", "Permit " + activePermit->getPermitId() + " Approved",
             actor->getUserId(), nowIso});
        if (!hwOk) {
            return {true, "Allowed (Hardware alert: Gate Controller unresponsive - operate manually)"};
        }
        return {true, "Allowed"};
    }

    bool hasPending = false;
    for (const auto& p : permits) {
        if (p->getStatus() == PermitStatus::Pending) {
            hasPending = true;
            break;
        }
    }
    std::string reason = hasPending ? "permit not approved" : "No valid permit";
    bool hwOk = gateController_->sendDecision(cleanPlate, "Deny", reason);
    auditRepo_->logGateEvent({cleanPlate, direction, "Denied", reason, actor->getUserId(), nowIso});
    if (!hwOk) {
        return {false, "Denied (" + reason + ") - Hardware alert: Gate Controller unresponsive"};
    }
    return {false, "Denied - " + reason};
}

std::pair<ServiceResult, std::vector<GateLogEntry>> GateService::listEntryExitLogs(
    const std::shared_ptr<User>& actor) {
    auto authRes = auth_->checkRole(
        actor, {UserRole::SecurityOfficer, UserRole::ParkingAdmin}, "view_entry_exit_logs");
    if (!authRes.ok) return {authRes, {}};
    return {{true, ""}, auditRepo_->listGateEvents()};
}

// ============================================================================
// ViolationService (FR8 / UC13–UC16)
// ============================================================================

ViolationService::ViolationService(std::shared_ptr<IViolationRepository> violationRepo,
                                   std::shared_ptr<IVehicleRepository> vehicleRepo,
                                   std::shared_ptr<IUserRepository> userRepo,
                                   std::shared_ptr<IPaymentRepository> paymentRepo,
                                   std::shared_ptr<INotificationService> notification,
                                   std::shared_ptr<IPaymentGateway> paymentGateway,
                                   std::shared_ptr<AuthService> auth)
    : violationRepo_(std::move(violationRepo)),
      vehicleRepo_(std::move(vehicleRepo)),
      userRepo_(std::move(userRepo)),
      paymentRepo_(std::move(paymentRepo)),
      notification_(std::move(notification)),
      paymentGateway_(std::move(paymentGateway)),
      auth_(std::move(auth)) {}

std::pair<ServiceResult, std::optional<Violation>> ViolationService::recordViolation(
    const std::shared_ptr<User>& actor,
    const std::string& plate,
    const std::string& violationType,
    const std::string& violationDate,
    const std::string& violationTime,
    const std::string& zoneId,
    const std::string& evidencePhotoUrl) {
    auto authRes = auth_->checkRole(
        actor, {UserRole::SecurityOfficer, UserRole::ParkingAdmin}, "record_violation");
    if (!authRes.ok) return {authRes, std::nullopt};

    if (utils::trim(plate).empty() || utils::trim(violationType).empty() ||
        utils::trim(violationDate).empty() || utils::trim(violationTime).empty()) {
        return {{false, "Missing input"}, std::nullopt};
    }

    auto vehicle = vehicleRepo_->getByPlate(plate);
    if (!vehicle.has_value()) {
        return {{false, "Vehicle not registered"}, std::nullopt};
    }

    double fineAmt = Config::getFineAmount(utils::trim(violationType));
    std::string vid = utils::generateId("VIO");
    std::string ts = utils::trim(violationDate) + " " + utils::trim(violationTime);
    Violation vio(vid, ts, utils::trim(violationType), utils::trim(evidencePhotoUrl),
                  vehicle->getPlateNumber(), actor->getUserId(), utils::trim(zoneId), fineAmt);
    vio.recordViolation();

    violationRepo_->save(vio);  // NFR6: persist before confirmation

    std::string recipient = vehicle->getOwnerId();
    if (auto owner = userRepo_->getById(vehicle->getOwnerId())) {
        recipient = owner->getEmail();
    }
    std::ostringstream amtStream;
    amtStream << std::fixed << std::setprecision(2) << fineAmt;
    notification_->send(
        recipient, "Parking Violation Notice",
        "Violation: " + vio.getViolationType() + " | Time: " + ts + " | Fine: $" + amtStream.str(),
        {{"violation_type", vio.getViolationType()},
         {"time", ts},
         {"fine", amtStream.str()},
         {"plate", vehicle->getPlateNumber()}});

    return {{true, "Violation recorded"}, vio};
}

std::vector<Violation> ViolationService::listFinesForUser(const std::shared_ptr<User>& actor) const {
    if (!actor) return {};
    if (actor->getRole() == UserRole::FinanceOffice ||
        actor->getRole() == UserRole::ParkingAdmin ||
        actor->getRole() == UserRole::SecurityOfficer) {
        return violationRepo_->listAll();
    }
    return violationRepo_->listByOwner(actor->getUserId(), *vehicleRepo_);
}

std::pair<ServiceResult, std::optional<Payment>> ViolationService::payFine(
    const std::shared_ptr<User>& actor,
    const std::string& fineId,
    const std::string& paymentMethod,
    const std::string& simulationMode) {
    if (!actor) return {{false, "Authentication required."}, std::nullopt};
    auto vioOpt = violationRepo_->getByFineId(fineId);
    if (!vioOpt.has_value()) return {{false, "Fine record not found."}, std::nullopt};

    Fine fine = vioOpt->getFine();
    if (fine.getStatus() != FineStatus::Unpaid) {
        return {{false, "Fine cannot be paid while status is '" + toString(fine.getStatus()) + "'."},
                std::nullopt};
    }

    auto gw = paymentGateway_->processPayment(fine.getAmount(), paymentMethod, simulationMode);
    if (gw.status != "success") {
        return {{false, gw.message}, std::nullopt};
    }

    fine.markPaid();
    Payment payment(utils::generateId("PAY"), fine.getAmount(), utils::nowTimestamp(),
                    paymentMethod, gw.transactionRef, fine.getFineId(), "", actor->getUserId());
    payment.processTransaction(true);

    violationRepo_->updateFine(fine);
    paymentRepo_->save(payment);  // NFR6
    return {{true, payment.generateReceipt()}, payment};
}

ServiceResult ViolationService::submitAppeal(const std::shared_ptr<User>& actor,
                                             const std::string& fineId,
                                             const std::string& reason,
                                             const std::string& referenceDate) {
    if (!actor) return {false, "Authentication required."};
    auto vioOpt = violationRepo_->getByFineId(fineId);
    if (!vioOpt.has_value()) return {false, "Violation / fine not found."};

    Fine fine = vioOpt->getFine();
    std::string appealRef = utils::generateId("APL");
    try {
        fine.submitAppeal(reason, appealRef, vioOpt->getTimestamp().substr(0, 10), referenceDate);
    } catch (const std::exception& ex) {
        return {false, ex.what()};
    }
    violationRepo_->updateFine(fine);
    return {true, "Appeal submitted (Ref: " + appealRef + "). Fine status is now Under Appeal."};
}

ServiceResult ViolationService::reviewAppeal(const std::shared_ptr<User>& actor,
                                             const std::string& fineId,
                                             bool accept) {
    auto authRes = auth_->checkRole(actor, {UserRole::ParkingAdmin}, "review_appeal:" + fineId);
    if (!authRes.ok) return authRes;

    auto vioOpt = violationRepo_->getByFineId(fineId);
    if (!vioOpt.has_value()) return {false, "Fine record not found."};

    Fine fine = vioOpt->getFine();
    std::string msg;
    try {
        if (accept) {
            fine.waive();
            msg = "Appeal accepted. Fine " + fineId + " has been waived (Cancelled).";
        } else {
            fine.rejectAppeal();
            msg = "Appeal rejected. Fine " + fineId + " returned to Unpaid status.";
        }
    } catch (const std::exception& ex) {
        return {false, ex.what()};
    }

    violationRepo_->updateFine(fine);
    if (auto veh = vehicleRepo_->getByPlate(vioOpt->getPlateNumber())) {
        if (auto owner = userRepo_->getById(veh->getOwnerId())) {
            notification_->send(owner->getEmail(), "Violation Appeal Decision", msg);
        }
    }
    return {true, msg};
}

// ============================================================================
// ReportService (UC17, UC18, UC19)
// ============================================================================

ReportService::ReportService(std::shared_ptr<IUserRepository> userRepo,
                             std::shared_ptr<IVehicleRepository> vehicleRepo,
                             std::shared_ptr<IPermitRepository> permitRepo,
                             std::shared_ptr<IParkingRepository> parkingRepo,
                             std::shared_ptr<IViolationRepository> violationRepo,
                             std::shared_ptr<IPaymentRepository> paymentRepo,
                             std::shared_ptr<IAuditRepository> auditRepo,
                             std::shared_ptr<AuthService> auth)
    : userRepo_(std::move(userRepo)),
      vehicleRepo_(std::move(vehicleRepo)),
      permitRepo_(std::move(permitRepo)),
      parkingRepo_(std::move(parkingRepo)),
      violationRepo_(std::move(violationRepo)),
      paymentRepo_(std::move(paymentRepo)),
      auditRepo_(std::move(auditRepo)),
      auth_(std::move(auth)) {}

std::pair<ServiceResult, ReportSummary> ReportService::getReports(const std::shared_ptr<User>& actor) {
    auto authRes = auth_->checkRole(
        actor, {UserRole::ParkingAdmin, UserRole::FinanceOffice, UserRole::UniversityManagement},
        "view_reports");
    if (!authRes.ok) return {authRes, {}};

    ReportSummary s;
    auto vehicles = vehicleRepo_->listAll();
    auto permits = permitRepo_->listAll();
    auto spaces = parkingRepo_->listSpaces();
    auto violations = violationRepo_->listAll();
    auto payments = paymentRepo_->listAll();

    s.totalVehicles = static_cast<int>(vehicles.size());
    s.totalPermits = static_cast<int>(permits.size());
    for (const auto& p : permits) s.permitsByStatus[toString(p->getStatus())]++;

    s.totalSpaces = static_cast<int>(spaces.size());
    for (const auto& sp : spaces) {
        if (sp.getStatus() == SpaceStatus::Available) s.spacesAvailable++;
        else if (sp.getStatus() == SpaceStatus::Occupied) s.spacesOccupied++;
        else if (sp.getStatus() == SpaceStatus::Reserved) s.spacesReserved++;
    }
    s.occupancyRate = (s.totalSpaces > 0)
                          ? std::round((1000.0 * s.spacesOccupied) / s.totalSpaces) / 10.0
                          : 0.0;

    s.totalViolations = static_cast<int>(violations.size());
    for (const auto& v : violations) {
        const Fine& f = v.getFine();
        s.finesByStatus[toString(f.getStatus())]++;
        s.totalFinesAmount += f.getAmount();
        if (f.getStatus() == FineStatus::Paid) s.paidFinesAmount += f.getAmount();
        if (f.getStatus() == FineStatus::Unpaid) s.unpaidFinesAmount += f.getAmount();
    }
    s.totalPaymentsCount = static_cast<int>(payments.size());
    for (const auto& pay : payments) s.totalPaymentsAmount += pay.getAmount();
    s.securityEventsCount = static_cast<int>(auditRepo_->listSecurityEvents().size());

    return {{true, ""}, s};
}

std::pair<ServiceResult, std::vector<Payment>> ReportService::getPaymentLogs(
    const std::shared_ptr<User>& actor) {
    auto authRes = auth_->checkRole(
        actor, {UserRole::FinanceOffice, UserRole::ParkingAdmin}, "view_payment_logs");
    if (!authRes.ok) return {authRes, {}};
    return {{true, ""}, paymentRepo_->listAll()};
}

std::pair<ServiceResult, std::vector<std::shared_ptr<User>>> ReportService::listUsers(
    const std::shared_ptr<User>& actor) {
    auto authRes = auth_->checkRole(actor, {UserRole::ParkingAdmin}, "manage_accounts:list");
    if (!authRes.ok) return {authRes, {}};
    return {{true, ""}, userRepo_->listAll()};
}

ServiceResult ReportService::setAccountStatus(const std::shared_ptr<User>& actor,
                                              const std::string& targetUserId,
                                              const std::string& newStatus) {
    auto authRes = auth_->checkRole(actor, {UserRole::ParkingAdmin}, "manage_accounts:" + targetUserId);
    if (!authRes.ok) return authRes;
    if (newStatus != "Active" && newStatus != "Suspended" && newStatus != "Inactive") {
        return {false, "Invalid status value."};
    }
    if (targetUserId == actor->getUserId()) {
        return {false, "You cannot suspend your own administrator account."};
    }
    userRepo_->updateStatus(targetUserId, newStatus);
    return {true, "Account " + targetUserId + " updated to " + newStatus + "."};
}

std::pair<ServiceResult, std::vector<SecurityLogEntry>> ReportService::listSecurityLogs(
    const std::shared_ptr<User>& actor) {
    auto authRes = auth_->checkRole(actor, {UserRole::ParkingAdmin}, "view_security_logs");
    if (!authRes.ok) return {authRes, {}};
    return {{true, ""}, auditRepo_->listSecurityEvents()};
}

}  // namespace cpms
