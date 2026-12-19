#ifndef CPMS_ENUMS_H
#define CPMS_ENUMS_H

#include <stdexcept>
#include <string>

namespace cpms {

// Phase 2 Figure 14.1: Permit Lifecycle
enum class PermitStatus { Pending, Approved, Rejected, Expired, Cancelled };

// Phase 2 Figure 14.2: Fine Lifecycle
enum class FineStatus { Unpaid, Paid, UnderAppeal, Cancelled };

// Phase 2 Figure 14.3 & FR5: Parking Space Status
enum class SpaceStatus { Available, Occupied, Reserved };

// Phase 1 Section 3 & Phase 2 Section 8.1: Stakeholder RBAC Roles
enum class UserRole {
    Student,
    FacultyStaff,
    ParkingAdmin,
    SecurityOfficer,
    FinanceOffice,
    UniversityManagement
};

inline std::string toString(PermitStatus s) {
    switch (s) {
        case PermitStatus::Pending:   return "Pending";
        case PermitStatus::Approved:  return "Approved";
        case PermitStatus::Rejected:  return "Rejected";
        case PermitStatus::Expired:   return "Expired";
        case PermitStatus::Cancelled: return "Cancelled";
    }
    return "Pending";
}

inline PermitStatus permitStatusFromString(const std::string& s) {
    if (s == "Pending")   return PermitStatus::Pending;
    if (s == "Approved")  return PermitStatus::Approved;
    if (s == "Rejected")  return PermitStatus::Rejected;
    if (s == "Expired")   return PermitStatus::Expired;
    if (s == "Cancelled") return PermitStatus::Cancelled;
    throw std::invalid_argument("Unknown PermitStatus: " + s);
}

inline std::string toString(FineStatus s) {
    switch (s) {
        case FineStatus::Unpaid:      return "Unpaid";
        case FineStatus::Paid:        return "Paid";
        case FineStatus::UnderAppeal: return "Under Appeal";
        case FineStatus::Cancelled:   return "Cancelled";
    }
    return "Unpaid";
}

inline FineStatus fineStatusFromString(const std::string& s) {
    if (s == "Unpaid")       return FineStatus::Unpaid;
    if (s == "Paid")         return FineStatus::Paid;
    if (s == "Under Appeal") return FineStatus::UnderAppeal;
    if (s == "Cancelled")    return FineStatus::Cancelled;
    throw std::invalid_argument("Unknown FineStatus: " + s);
}

inline std::string toString(SpaceStatus s) {
    switch (s) {
        case SpaceStatus::Available: return "Available";
        case SpaceStatus::Occupied:  return "Occupied";
        case SpaceStatus::Reserved:  return "Reserved";
    }
    return "Available";
}

inline SpaceStatus spaceStatusFromString(const std::string& s) {
    if (s == "Available") return SpaceStatus::Available;
    if (s == "Occupied")  return SpaceStatus::Occupied;
    if (s == "Reserved")  return SpaceStatus::Reserved;
    throw std::invalid_argument("Unknown SpaceStatus: " + s);
}

inline std::string toString(UserRole r) {
    switch (r) {
        case UserRole::Student:              return "Student";
        case UserRole::FacultyStaff:         return "Faculty Staff";
        case UserRole::ParkingAdmin:         return "Parking Administrator";
        case UserRole::SecurityOfficer:      return "Security Officer";
        case UserRole::FinanceOffice:        return "Finance Office";
        case UserRole::UniversityManagement: return "University Management";
    }
    return "Student";
}

inline UserRole userRoleFromString(const std::string& s) {
    if (s == "Student")               return UserRole::Student;
    if (s == "Faculty Staff")         return UserRole::FacultyStaff;
    if (s == "Parking Administrator") return UserRole::ParkingAdmin;
    if (s == "Security Officer")      return UserRole::SecurityOfficer;
    if (s == "Finance Office")        return UserRole::FinanceOffice;
    if (s == "University Management") return UserRole::UniversityManagement;
    throw std::invalid_argument("Unknown UserRole: " + s);
}

}  // namespace cpms

#endif  // CPMS_ENUMS_H
