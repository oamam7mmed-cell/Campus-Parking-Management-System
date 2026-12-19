#include "Repositories.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

#include "Security.h"

namespace fs = std::filesystem;

namespace cpms {

namespace {

std::vector<std::vector<std::string>> readCsvRows(const std::string& path) {
    std::vector<std::vector<std::string>> rows;
    std::ifstream ifs(path);
    if (!ifs.is_open()) return rows;
    std::string line;
    bool first = true;
    while (std::getline(ifs, line)) {
        if (first) {
            first = false;
            continue;  // skip header
        }
        if (utils::trim(line).empty()) continue;
        rows.push_back(utils::csvParseLine(line));
    }
    return rows;
}

void writeCsvFile(const std::string& path,
                  const std::string& header,
                  const std::vector<std::vector<std::string>>& rows) {
    std::ofstream ofs(path, std::ios::trunc);
    if (!ofs.is_open()) {
        throw std::runtime_error("Cannot open file for writing: " + path);
    }
    ofs << header << "\n";
    for (const auto& r : rows) {
        for (size_t i = 0; i < r.size(); ++i) {
            if (i > 0) ofs << ",";
            ofs << utils::csvEscape(r[i]);
        }
        ofs << "\n";
    }
    ofs.flush();  // NFR6: flush before returning confirmation
}

std::string dblToStr(double v) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << v;
    return oss.str();
}

}  // namespace

// ============================================================================
// FileDataStore & Seeding
// ============================================================================

FileDataStore::FileDataStore(const std::string& dataDir,
                             bool seedDefaults,
                             bool includeSpaces)
    : dataDir_(dataDir) {
    fs::create_directories(dataDir_);
    if (seedDefaults) {
        seedDefaultData(includeSpaces);
    }
}

std::string FileDataStore::filePath(const std::string& filename) const {
    return (fs::path(dataDir_) / filename).string();
}

void FileDataStore::seedDefaultData(bool includeSpaces) {
    // Seed users if users.csv does not exist yet
    std::string usersFile = filePath("users.csv");
    if (!fs::exists(usersFile)) {
        FileUserRepository userRepo(*this);
        userRepo.save(std::make_shared<Applicant>(
            "20240001", "Ahmed Hassan", "student@campus.edu",
            utils::hashPassword("password123"), "20240001", "Student", "Active"));
        userRepo.save(std::make_shared<Applicant>(
            "F1001", "Dr. Mona El-Sayed", "faculty@campus.edu",
            utils::hashPassword("password123"), "F1001", "Faculty Staff", "Active"));
        userRepo.save(std::make_shared<SystemAdmin>(
            "A001", "Karim Mansour", "admin@campus.edu",
            utils::hashPassword("admin123"), "A001", 5));
        userRepo.save(std::make_shared<ParkingOfficer>(
            "S001", "Tarek Ibrahim", "officer@campus.edu",
            utils::hashPassword("officer123"), "BADGE-S001", "Z1"));
        userRepo.save(std::make_shared<FinanceOfficer>(
            "FIN01", "Nadia Farouk", "finance@campus.edu",
            utils::hashPassword("finance123"), "Finance Office"));
        userRepo.save(std::make_shared<UniversityManager>(
            "MGT01", "Prof. Omar Sherif", "management@campus.edu",
            utils::hashPassword("manage123"), "University Management"));
    }

    // Seed zones if zones.csv does not exist yet
    std::string zonesFile = filePath("zones.csv");
    FileParkingRepository parkingRepo(*this);
    if (!fs::exists(zonesFile)) {
        parkingRepo.saveZone(ParkingZone("Z1", "Zone A - Student General", 10));
        parkingRepo.saveZone(ParkingZone("Z2", "Zone B - Faculty Priority", 6));
        parkingRepo.saveZone(ParkingZone("Z3", "Zone C - Visitor Short-Term", 4));
    }

    // Seed spaces (including S1 Available, S2 Occupied, S3 Reserved per Phase 2 AT-11)
    std::string spacesFile = filePath("spaces.csv");
    if (includeSpaces && !fs::exists(spacesFile)) {
        parkingRepo.saveSpace(ParkingSpace("SP-1", "S1", "Standard", SpaceStatus::Available, "Z1", ""));
        parkingRepo.saveSpace(ParkingSpace("SP-2", "S2", "Standard", SpaceStatus::Occupied, "Z1", ""));
        parkingRepo.saveSpace(ParkingSpace("SP-3", "S3", "Faculty Priority", SpaceStatus::Reserved, "Z2", "Faculty Staff"));
        parkingRepo.saveSpace(ParkingSpace("SP-4", "S4", "Standard", SpaceStatus::Available, "Z1", ""));
        parkingRepo.saveSpace(ParkingSpace("SP-5", "S5", "Faculty Priority", SpaceStatus::Available, "Z2", ""));
        parkingRepo.saveSpace(ParkingSpace("SP-6", "S6", "Visitor", SpaceStatus::Available, "Z3", ""));
    }
}

// ============================================================================
// FileUserRepository
// ============================================================================

static const char* kUsersHeader =
    "user_id,full_name,email,password_hash,role,university_id,applicant_type,"
    "account_status,badge_number,assigned_zone_id,admin_id,clearance_level,department";

FileUserRepository::FileUserRepository(const FileDataStore& store)
    : path_(store.filePath("users.csv")) {}

static std::shared_ptr<User> rowToUser(const std::vector<std::string>& r) {
    if (r.size() < 13) return nullptr;
    std::string role = r[4];
    if (role == "Student" || role == "Faculty Staff") {
        return std::make_shared<Applicant>(r[0], r[1], r[2], r[3],
                                           r[5].empty() ? r[0] : r[5],
                                           r[6].empty() ? role : r[6],
                                           r[7].empty() ? "Active" : r[7]);
    }
    if (role == "Security Officer") {
        return std::make_shared<ParkingOfficer>(r[0], r[1], r[2], r[3],
                                                r[8].empty() ? ("BADGE-" + r[0]) : r[8],
                                                r[9].empty() ? "Z1" : r[9]);
    }
    if (role == "Parking Administrator") {
        int lvl = r[11].empty() ? 3 : std::stoi(r[11]);
        return std::make_shared<SystemAdmin>(r[0], r[1], r[2], r[3],
                                             r[10].empty() ? r[0] : r[10], lvl);
    }
    if (role == "Finance Office") {
        return std::make_shared<FinanceOfficer>(r[0], r[1], r[2], r[3],
                                                r[12].empty() ? "Finance Office" : r[12]);
    }
    return std::make_shared<UniversityManager>(r[0], r[1], r[2], r[3],
                                               r[12].empty() ? "University Management" : r[12]);
}

static std::vector<std::string> userToRow(const std::shared_ptr<User>& u) {
    std::string univId, appType, accStatus = u->getAccountStatus();
    std::string badge, assignedZone, adminId, clearance = "1", dept;

    if (auto a = std::dynamic_pointer_cast<Applicant>(u)) {
        univId = a->getUniversityId();
        appType = a->getApplicantType();
    } else if (auto o = std::dynamic_pointer_cast<ParkingOfficer>(u)) {
        badge = o->getBadgeNumber();
        assignedZone = o->getAssignedZoneId();
    } else if (auto adm = std::dynamic_pointer_cast<SystemAdmin>(u)) {
        adminId = adm->getAdminId();
        clearance = std::to_string(adm->getClearanceLevel());
    } else if (auto fin = std::dynamic_pointer_cast<FinanceOfficer>(u)) {
        dept = fin->getDepartment();
    } else if (auto mgr = std::dynamic_pointer_cast<UniversityManager>(u)) {
        dept = mgr->getOffice();
    }

    return {u->getUserId(), u->getFullName(), u->getEmail(), u->getPasswordHash(),
            toString(u->getRole()), univId, appType, accStatus,
            badge, assignedZone, adminId, clearance, dept};
}

std::vector<std::shared_ptr<User>> FileUserRepository::listAll() const {
    std::vector<std::shared_ptr<User>> result;
    for (const auto& r : readCsvRows(path_)) {
        if (auto u = rowToUser(r)) result.push_back(u);
    }
    return result;
}

std::shared_ptr<User> FileUserRepository::getById(const std::string& userId) const {
    std::string target = utils::trim(userId);
    for (const auto& u : listAll()) {
        if (u->getUserId() == target) return u;
    }
    return nullptr;
}

std::shared_ptr<User> FileUserRepository::getByIdentifier(const std::string& identifier) const {
    std::string target = utils::toLower(utils::trim(identifier));
    for (const auto& u : listAll()) {
        if (utils::toLower(u->getUserId()) == target ||
            utils::toLower(u->getEmail()) == target) {
            return u;
        }
    }
    return nullptr;
}

void FileUserRepository::save(const std::shared_ptr<User>& user) {
    auto all = listAll();
    bool replaced = false;
    for (auto& existing : all) {
        if (existing->getUserId() == user->getUserId()) {
            existing = user;
            replaced = true;
            break;
        }
    }
    if (!replaced) all.push_back(user);

    std::vector<std::vector<std::string>> rows;
    for (const auto& u : all) rows.push_back(userToRow(u));
    writeCsvFile(path_, kUsersHeader, rows);
}

void FileUserRepository::updateStatus(const std::string& userId, const std::string& accountStatus) {
    auto all = listAll();
    for (auto& u : all) {
        if (u->getUserId() == userId) {
            if (auto a = std::dynamic_pointer_cast<Applicant>(u)) {
                a->setAccountStatus(accountStatus);
            }
        }
    }
    std::vector<std::vector<std::string>> rows;
    for (const auto& u : all) rows.push_back(userToRow(u));
    writeCsvFile(path_, kUsersHeader, rows);
}

// ============================================================================
// FileVehicleRepository (Enforces Unique Plate at Persistence Layer — NFR6)
// ============================================================================

static const char* kVehiclesHeader = "plate_number,make,model,color,owner_id";

FileVehicleRepository::FileVehicleRepository(const FileDataStore& store)
    : path_(store.filePath("vehicles.csv")) {}

std::vector<Vehicle> FileVehicleRepository::listAll() const {
    std::vector<Vehicle> res;
    for (const auto& r : readCsvRows(path_)) {
        if (r.size() >= 5) res.emplace_back(r[0], r[1], r[2], r[3], r[4]);
    }
    return res;
}

std::optional<Vehicle> FileVehicleRepository::getByPlate(const std::string& plate) const {
    std::string target = utils::toUpper(utils::trim(plate));
    for (const auto& v : listAll()) {
        if (v.getPlateNumber() == target) return v;
    }
    return std::nullopt;
}

std::vector<Vehicle> FileVehicleRepository::listByOwner(const std::string& ownerId) const {
    std::vector<Vehicle> res;
    for (const auto& v : listAll()) {
        if (v.getOwnerId() == ownerId) res.push_back(v);
    }
    return res;
}

void FileVehicleRepository::save(const Vehicle& vehicle) {
    auto all = listAll();
    for (const auto& existing : all) {
        if (existing.getPlateNumber() == vehicle.getPlateNumber()) {
            throw std::runtime_error("duplicate plate");
        }
    }
    all.push_back(vehicle);
    std::vector<std::vector<std::string>> rows;
    for (const auto& v : all) {
        rows.push_back({v.getPlateNumber(), v.getMake(), v.getModel(), v.getColor(), v.getOwnerId()});
    }
    writeCsvFile(path_, kVehiclesHeader, rows);
}

// ============================================================================
// FilePermitRepository
// ============================================================================

static const char* kPermitsHeader =
    "permit_id,permit_type,issue_date,expiry_date,status,vehicle_plate,owner_id,"
    "zone_id,rejection_reason,semester,allowed_zone_type,department,reserved_access,"
    "visitor_name,visitor_phone,vehicle_model,vehicle_color";

FilePermitRepository::FilePermitRepository(const FileDataStore& store)
    : path_(store.filePath("permits.csv")) {}

static std::shared_ptr<Permit> rowToPermit(const std::vector<std::string>& r) {
    if (r.size() < 17) return nullptr;
    PermitStatus st = permitStatusFromString(r[4]);
    if (r[1] == "FacultyStaffPermit") {
        return std::make_shared<FacultyStaffPermit>(
            r[0], r[2], r[3], r[5], r[6], r[7], st, r[11], r[12] == "1", r[8]);
    }
    if (r[1] == "TemporaryPermit") {
        return std::make_shared<TemporaryPermit>(
            r[0], r[2], r[3], r[5], r[13], r[14], r[15], r[16], r[7], st, r[8]);
    }
    return std::make_shared<StudentPermit>(
        r[0], r[2], r[3], r[5], r[6], r[7], st, r[9], r[10], r[8]);
}

static std::vector<std::string> permitToRow(const std::shared_ptr<Permit>& p) {
    std::string sem, zoneType, dept, reserved = "0", vName, vPhone, vModel, vColor;
    if (auto sp = std::dynamic_pointer_cast<StudentPermit>(p)) {
        sem = sp->getSemester();
        zoneType = sp->getAllowedZoneType();
    } else if (auto fp = std::dynamic_pointer_cast<FacultyStaffPermit>(p)) {
        dept = fp->getDepartment();
        reserved = fp->hasReservedAccess() ? "1" : "0";
    } else if (auto tp = std::dynamic_pointer_cast<TemporaryPermit>(p)) {
        vName = tp->getVisitorName();
        vPhone = tp->getVisitorPhone();
        vModel = tp->getVehicleModel();
        vColor = tp->getVehicleColor();
    }
    return {p->getPermitId(), p->getPermitType(), p->getIssueDate(), p->getExpiryDate(),
            toString(p->getStatus()), p->getVehiclePlate(), p->getOwnerId(), p->getZoneId(),
            p->getRejectionReason(), sem, zoneType, dept, reserved,
            vName, vPhone, vModel, vColor};
}

std::vector<std::shared_ptr<Permit>> FilePermitRepository::listAll() const {
    std::vector<std::shared_ptr<Permit>> res;
    for (const auto& r : readCsvRows(path_)) {
        if (auto p = rowToPermit(r)) res.push_back(p);
    }
    return res;
}

std::shared_ptr<Permit> FilePermitRepository::getById(const std::string& permitId) const {
    for (const auto& p : listAll()) {
        if (p->getPermitId() == permitId) return p;
    }
    return nullptr;
}

std::vector<std::shared_ptr<Permit>> FilePermitRepository::listByPlate(const std::string& plate) const {
    std::string target = utils::toUpper(utils::trim(plate));
    std::vector<std::shared_ptr<Permit>> res;
    for (const auto& p : listAll()) {
        if (p->getVehiclePlate() == target) res.push_back(p);
    }
    return res;
}

std::vector<std::shared_ptr<Permit>> FilePermitRepository::listByOwner(const std::string& ownerId) const {
    std::vector<std::shared_ptr<Permit>> res;
    for (const auto& p : listAll()) {
        if (p->getOwnerId() == ownerId) res.push_back(p);
    }
    return res;
}

std::vector<std::shared_ptr<Permit>> FilePermitRepository::listPending() const {
    std::vector<std::shared_ptr<Permit>> res;
    for (const auto& p : listAll()) {
        if (p->getStatus() == PermitStatus::Pending) res.push_back(p);
    }
    return res;
}

void FilePermitRepository::save(const std::shared_ptr<Permit>& permit) {
    auto all = listAll();
    bool replaced = false;
    for (auto& existing : all) {
        if (existing->getPermitId() == permit->getPermitId()) {
            existing = permit;
            replaced = true;
            break;
        }
    }
    if (!replaced) all.push_back(permit);
    std::vector<std::vector<std::string>> rows;
    for (const auto& p : all) rows.push_back(permitToRow(p));
    writeCsvFile(path_, kPermitsHeader, rows);
}

// ============================================================================
// FileParkingRepository
// ============================================================================

static const char* kZonesHeader = "zone_id,zone_name,total_capacity";
static const char* kSpacesHeader = "space_id,space_number,space_type,status,zone_id,reserved_for";

FileParkingRepository::FileParkingRepository(const FileDataStore& store)
    : zonesPath_(store.filePath("zones.csv")),
      spacesPath_(store.filePath("spaces.csv")) {}

std::vector<ParkingSpace> FileParkingRepository::listSpaces() const {
    std::vector<ParkingSpace> res;
    for (const auto& r : readCsvRows(spacesPath_)) {
        if (r.size() >= 6) {
            res.emplace_back(r[0], r[1], r[2], spaceStatusFromString(r[3]), r[4], r[5]);
        }
    }
    return res;
}

std::vector<ParkingZone> FileParkingRepository::listZones() const {
    auto spaces = listSpaces();
    std::vector<ParkingZone> res;
    for (const auto& r : readCsvRows(zonesPath_)) {
        if (r.size() >= 3) {
            std::vector<ParkingSpace> zoneSpaces;
            for (const auto& sp : spaces) {
                if (sp.getZoneId() == r[0]) zoneSpaces.push_back(sp);
            }
            res.emplace_back(r[0], r[1], std::stoi(r[2]), zoneSpaces);
        }
    }
    return res;
}

std::optional<ParkingZone> FileParkingRepository::getZone(const std::string& zoneId) const {
    for (const auto& z : listZones()) {
        if (z.getZoneId() == zoneId) return z;
    }
    return std::nullopt;
}

void FileParkingRepository::saveZone(const ParkingZone& zone) {
    auto all = listZones();
    bool replaced = false;
    for (auto& z : all) {
        if (z.getZoneId() == zone.getZoneId()) {
            z = zone;
            replaced = true;
            break;
        }
    }
    if (!replaced) all.push_back(zone);
    std::vector<std::vector<std::string>> rows;
    for (const auto& z : all) {
        rows.push_back({z.getZoneId(), z.getZoneName(), std::to_string(z.getTotalCapacity())});
    }
    writeCsvFile(zonesPath_, kZonesHeader, rows);
}

std::optional<ParkingSpace> FileParkingRepository::getSpace(const std::string& spaceId) const {
    for (const auto& sp : listSpaces()) {
        if (sp.getSpaceId() == spaceId) return sp;
    }
    return std::nullopt;
}

void FileParkingRepository::saveSpace(const ParkingSpace& space) {
    auto all = listSpaces();
    bool replaced = false;
    for (auto& sp : all) {
        if (sp.getSpaceId() == space.getSpaceId()) {
            sp = space;
            replaced = true;
            break;
        }
    }
    if (!replaced) all.push_back(space);
    std::vector<std::vector<std::string>> rows;
    for (const auto& sp : all) {
        rows.push_back({sp.getSpaceId(), sp.getSpaceNumber(), sp.getSpaceType(),
                        toString(sp.getStatus()), sp.getZoneId(), sp.getReservedFor()});
    }
    writeCsvFile(spacesPath_, kSpacesHeader, rows);
}

void FileParkingRepository::deleteSpace(const std::string& spaceId) {
    auto all = listSpaces();
    std::vector<std::vector<std::string>> rows;
    for (const auto& sp : all) {
        if (sp.getSpaceId() != spaceId) {
            rows.push_back({sp.getSpaceId(), sp.getSpaceNumber(), sp.getSpaceType(),
                            toString(sp.getStatus()), sp.getZoneId(), sp.getReservedFor()});
        }
    }
    writeCsvFile(spacesPath_, kSpacesHeader, rows);
}

void FileParkingRepository::clearAllSpaces() {
    writeCsvFile(spacesPath_, kSpacesHeader, {});
}

// ============================================================================
// FileViolationRepository (1:1 Violation + Composed Fine)
// ============================================================================

static const char* kViolationsHeader =
    "violation_id,timestamp,violation_type,evidence_photo_url,plate_number,officer_id,zone_id,"
    "fine_id,amount,due_date,status,appeal_reason,appeal_date,appeal_ref";

FileViolationRepository::FileViolationRepository(const FileDataStore& store)
    : path_(store.filePath("violations.csv")) {}

std::vector<Violation> FileViolationRepository::listAll() const {
    std::vector<Violation> res;
    for (const auto& r : readCsvRows(path_)) {
        if (r.size() >= 14) {
            Fine fine(r[7], std::stod(r[8]), r[9], fineStatusFromString(r[10]),
                      r[0], r[11], r[12], r[13]);
            res.emplace_back(r[0], r[1], r[2], r[3], r[4], r[5], r[6], fine);
        }
    }
    return res;
}

static std::vector<std::string> violationToRow(const Violation& v) {
    const Fine& f = v.getFine();
    return {v.getViolationId(), v.getTimestamp(), v.getViolationType(), v.getEvidencePhotoUrl(),
            v.getPlateNumber(), v.getOfficerId(), v.getZoneId(),
            f.getFineId(), dblToStr(f.getAmount()), f.getDueDate(), toString(f.getStatus()),
            f.getAppealReason(), f.getAppealDate(), f.getAppealRef()};
}

void FileViolationRepository::save(const Violation& violation) {
    auto all = listAll();
    bool replaced = false;
    for (auto& existing : all) {
        if (existing.getViolationId() == violation.getViolationId()) {
            existing = violation;
            replaced = true;
            break;
        }
    }
    if (!replaced) all.push_back(violation);
    std::vector<std::vector<std::string>> rows;
    for (const auto& v : all) rows.push_back(violationToRow(v));
    writeCsvFile(path_, kViolationsHeader, rows);
}

std::optional<Violation> FileViolationRepository::getById(const std::string& violationId) const {
    for (const auto& v : listAll()) {
        if (v.getViolationId() == violationId) return v;
    }
    return std::nullopt;
}

std::optional<Violation> FileViolationRepository::getByFineId(const std::string& fineId) const {
    for (const auto& v : listAll()) {
        if (v.getFine().getFineId() == fineId) return v;
    }
    return std::nullopt;
}

std::vector<Violation> FileViolationRepository::listByPlate(const std::string& plate) const {
    std::string target = utils::toUpper(utils::trim(plate));
    std::vector<Violation> res;
    for (const auto& v : listAll()) {
        if (v.getPlateNumber() == target) res.push_back(v);
    }
    return res;
}

std::vector<Violation> FileViolationRepository::listByOwner(
    const std::string& ownerId, const IVehicleRepository& vehicleRepo) const {
    auto vehicles = vehicleRepo.listByOwner(ownerId);
    std::set<std::string> plates;
    for (const auto& veh : vehicles) plates.insert(veh.getPlateNumber());
    std::vector<Violation> res;
    for (const auto& v : listAll()) {
        if (plates.count(v.getPlateNumber())) res.push_back(v);
    }
    return res;
}

void FileViolationRepository::updateFine(const Fine& fine) {
    auto all = listAll();
    for (auto& v : all) {
        if (v.getFine().getFineId() == fine.getFineId()) {
            v.getFineMutable() = fine;
            break;
        }
    }
    std::vector<std::vector<std::string>> rows;
    for (const auto& v : all) rows.push_back(violationToRow(v));
    writeCsvFile(path_, kViolationsHeader, rows);
}

// ============================================================================
// FilePaymentRepository & FileAuditRepository
// ============================================================================

static const char* kPaymentsHeader =
    "payment_id,amount,payment_date,payment_method,transaction_ref,fine_id,permit_id,user_id,status";

FilePaymentRepository::FilePaymentRepository(const FileDataStore& store)
    : path_(store.filePath("payments.csv")) {}

std::vector<Payment> FilePaymentRepository::listAll() const {
    std::vector<Payment> res;
    for (const auto& r : readCsvRows(path_)) {
        if (r.size() >= 9) {
            res.emplace_back(r[0], std::stod(r[1]), r[2], r[3], r[4], r[5], r[6], r[7], r[8]);
        }
    }
    return res;
}

std::vector<Payment> FilePaymentRepository::listByUser(const std::string& userId) const {
    std::vector<Payment> res;
    for (const auto& p : listAll()) {
        if (p.getUserId() == userId) res.push_back(p);
    }
    return res;
}

void FilePaymentRepository::save(const Payment& payment) {
    auto all = listAll();
    all.push_back(payment);
    std::vector<std::vector<std::string>> rows;
    for (const auto& p : all) {
        rows.push_back({p.getPaymentId(), dblToStr(p.getAmount()), p.getPaymentDate(),
                        p.getPaymentMethod(), p.getTransactionRef(), p.getFineId(),
                        p.getPermitId(), p.getUserId(), p.getStatus()});
    }
    writeCsvFile(path_, kPaymentsHeader, rows);
}

static const char* kGateHeader = "plate_number,direction,decision,reason,officer_id,timestamp";
static const char* kSecHeader = "user_id,role,action,outcome,timestamp";

FileAuditRepository::FileAuditRepository(const FileDataStore& store)
    : gatePath_(store.filePath("gate_logs.csv")),
      secPath_(store.filePath("security_logs.csv")) {}

void FileAuditRepository::logGateEvent(const GateLogEntry& entry) {
    auto all = listGateEvents();
    all.push_back(entry);
    std::vector<std::vector<std::string>> rows;
    for (const auto& e : all) {
        rows.push_back({e.plateNumber, e.direction, e.decision, e.reason, e.officerId, e.timestamp});
    }
    writeCsvFile(gatePath_, kGateHeader, rows);
}

std::vector<GateLogEntry> FileAuditRepository::listGateEvents() const {
    std::vector<GateLogEntry> res;
    for (const auto& r : readCsvRows(gatePath_)) {
        if (r.size() >= 6) res.push_back({r[0], r[1], r[2], r[3], r[4], r[5]});
    }
    return res;
}

void FileAuditRepository::logSecurityEvent(const SecurityLogEntry& entry) {
    auto all = listSecurityEvents();
    all.push_back(entry);
    std::vector<std::vector<std::string>> rows;
    for (const auto& e : all) {
        rows.push_back({e.userId, e.role, e.action, e.outcome, e.timestamp});
    }
    writeCsvFile(secPath_, kSecHeader, rows);
}

std::vector<SecurityLogEntry> FileAuditRepository::listSecurityEvents() const {
    std::vector<SecurityLogEntry> res;
    for (const auto& r : readCsvRows(secPath_)) {
        if (r.size() >= 5) res.push_back({r[0], r[1], r[2], r[3], r[4]});
    }
    return res;
}

}  // namespace cpms
