#include <cmath>
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "Config.h"
#include "Controller.h"
#include "Enums.h"
#include "ExternalServices.h"
#include "Models.h"
#include "Repositories.h"
#include "Security.h"
#include "Services.h"
#include "WebController.h"

namespace fs = std::filesystem;
using namespace cpms;

// ============================================================================
// Lightweight Zero-Dependency Test Harness
// ============================================================================

struct TestFailure : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

#define ASSERT_TRUE(cond)                                                            \
    do {                                                                             \
        if (!(cond)) {                                                               \
            throw TestFailure(std::string("Assertion failed at line ") +             \
                              std::to_string(__LINE__) + ": " #cond);                \
        }                                                                            \
    } while (0)

#define ASSERT_FALSE(cond) ASSERT_TRUE(!(cond))

#define ASSERT_EQ(a, b)                                                              \
    do {                                                                             \
        if ((a) != (b)) {                                                            \
            throw TestFailure(std::string("ASSERT_EQ failed at line ") +             \
                              std::to_string(__LINE__) + ": " #a " != " #b);         \
        }                                                                            \
    } while (0)

#define ASSERT_CONTAINS(haystack, needle)                                            \
    do {                                                                             \
        std::string _h = (haystack);                                                 \
        std::string _n = (needle);                                                   \
        if (_h.find(_n) == std::string::npos) {                                      \
            throw TestFailure(std::string("ASSERT_CONTAINS failed at line ") +       \
                              std::to_string(__LINE__) + ": '" + _h +                \
                              "' does not contain '" + _n + "'");                    \
        }                                                                            \
    } while (0)

#define ASSERT_THROWS(expr)                                                          \
    do {                                                                             \
        bool _threw = false;                                                         \
        try {                                                                        \
            expr;                                                                    \
        } catch (const std::exception&) {                                            \
            _threw = true;                                                           \
        }                                                                            \
        if (!_threw) {                                                               \
            throw TestFailure(std::string("Expected exception at line ") +           \
                              std::to_string(__LINE__) + ": " #expr);                \
        }                                                                            \
    } while (0)

// ============================================================================
// Isolated Per-Test Environment Fixture
// ============================================================================

struct TestEnv {
    std::string dir;
    std::unique_ptr<FileDataStore> store;
    std::shared_ptr<FileUserRepository> userRepo;
    std::shared_ptr<FileVehicleRepository> vehicleRepo;
    std::shared_ptr<FilePermitRepository> permitRepo;
    std::shared_ptr<FileParkingRepository> parkingRepo;
    std::shared_ptr<FileViolationRepository> violationRepo;
    std::shared_ptr<FilePaymentRepository> paymentRepo;
    std::shared_ptr<FileAuditRepository> auditRepo;

    std::shared_ptr<SimulatedStudentDatabase> studentDb;
    std::shared_ptr<SimulatedGateController> gateController;
    std::shared_ptr<SimulatedNotificationService> notification;
    std::shared_ptr<SimulatedPaymentGateway> paymentGateway;

    std::shared_ptr<AuthService> auth;
    std::shared_ptr<VehicleService> vehicles;
    std::shared_ptr<PermitService> permits;
    std::shared_ptr<ParkingService> parking;
    std::shared_ptr<GateService> gate;
    std::shared_ptr<ViolationService> violations;
    std::shared_ptr<ReportService> reports;
    std::unique_ptr<AppController> controller;

    explicit TestEnv(const std::string& name, bool includeSpaces = true) {
        dir = "test_data_" + name;
        std::error_code ec;
        fs::remove_all(dir, ec);
        store = std::make_unique<FileDataStore>(dir, true, includeSpaces);

        userRepo = std::make_shared<FileUserRepository>(*store);
        vehicleRepo = std::make_shared<FileVehicleRepository>(*store);
        permitRepo = std::make_shared<FilePermitRepository>(*store);
        parkingRepo = std::make_shared<FileParkingRepository>(*store);
        violationRepo = std::make_shared<FileViolationRepository>(*store);
        paymentRepo = std::make_shared<FilePaymentRepository>(*store);
        auditRepo = std::make_shared<FileAuditRepository>(*store);

        studentDb = std::make_shared<SimulatedStudentDatabase>(userRepo);
        gateController = std::make_shared<SimulatedGateController>();
        notification = std::make_shared<SimulatedNotificationService>();
        paymentGateway = std::make_shared<SimulatedPaymentGateway>("success");

        auth = std::make_shared<AuthService>(userRepo, auditRepo, studentDb);
        vehicles = std::make_shared<VehicleService>(vehicleRepo, studentDb);
        permits = std::make_shared<PermitService>(permitRepo, vehicleRepo, userRepo, notification, auth);
        parking = std::make_shared<ParkingService>(parkingRepo, auth);
        gate = std::make_shared<GateService>(permitRepo, auditRepo, gateController, auth);
        violations = std::make_shared<ViolationService>(
            violationRepo, vehicleRepo, userRepo, paymentRepo, notification, paymentGateway, auth);
        reports = std::make_shared<ReportService>(
            userRepo, vehicleRepo, permitRepo, parkingRepo, violationRepo, paymentRepo, auditRepo, auth);

        controller = std::make_unique<AppController>(
            auth, vehicles, permits, parking, gate, violations, reports, notification);
    }

    ~TestEnv() {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }

    std::shared_ptr<User> student() const { return userRepo->getById("20240001"); }
    std::shared_ptr<User> faculty() const { return userRepo->getById("F1001"); }
    std::shared_ptr<User> admin() const { return userRepo->getById("A001"); }
    std::shared_ptr<User> officer() const { return userRepo->getById("S001"); }
    std::shared_ptr<User> finance() const { return userRepo->getById("FIN01"); }
    std::shared_ptr<User> management() const { return userRepo->getById("MGT01"); }
};

// ============================================================================
// PART A: All 21 Phase 2 Section 10 Acceptance Tests (AT-01 .. AT-21)
// ============================================================================

void test_AT01_register_vehicle_valid() {
    TestEnv env("at01");
    auto [res, veh] = env.vehicles->registerVehicle("20240001", "ABC123", "Corolla", "White", "Toyota");
    ASSERT_TRUE(res.ok);
    ASSERT_CONTAINS(res.message, "car is registered");
    ASSERT_TRUE(veh.has_value());
    auto saved = env.vehicleRepo->getByPlate("ABC123");
    ASSERT_TRUE(saved.has_value());
    ASSERT_EQ(saved->getOwnerId(), "20240001");
}

void test_AT02_register_vehicle_missing_plate() {
    TestEnv env("at02");
    auto [res, veh] = env.vehicles->registerVehicle("20240001", "", "Corolla", "White", "Toyota");
    ASSERT_FALSE(res.ok);
    ASSERT_FALSE(veh.has_value());
    ASSERT_CONTAINS(res.message, "Plate");
    ASSERT_EQ(env.vehicleRepo->listAll().size(), static_cast<size_t>(0));
}

void test_AT03_register_vehicle_duplicate_plate() {
    TestEnv env("at03");
    auto [r1, v1] = env.vehicles->registerVehicle("20240001", "ABC123", "Corolla", "White", "Toyota");
    ASSERT_TRUE(r1.ok);
    auto [r2, v2] = env.vehicles->registerVehicle("F1001", "ABC123", "Civic", "Black", "Honda");
    ASSERT_FALSE(r2.ok);
    ASSERT_FALSE(v2.has_value());
    ASSERT_CONTAINS(r2.message, "duplicate plate");
    auto original = env.vehicleRepo->getByPlate("ABC123");
    ASSERT_TRUE(original.has_value());
    ASSERT_EQ(original->getOwnerId(), "20240001");
}

void test_AT04_submit_permit_valid_registered_vehicle() {
    TestEnv env("at04");
    env.vehicles->registerVehicle("20240001", "ABC123", "Corolla", "White", "Toyota");
    auto [res, permit] = env.permits->submitPermitRequest(env.student(), "ABC123", "Corolla", "White");
    ASSERT_TRUE(res.ok);
    ASSERT_CONTAINS(res.message, "Permit pending");
    ASSERT_TRUE(permit != nullptr);
    ASSERT_EQ(permit->getStatus(), PermitStatus::Pending);
}

void test_AT05_submit_permit_unregistered_vehicle() {
    TestEnv env("at05");
    auto [res, permit] = env.permits->submitPermitRequest(env.student(), "XYZ999", "Civic", "Blue");
    ASSERT_FALSE(res.ok);
    ASSERT_TRUE(permit == nullptr);
    ASSERT_CONTAINS(res.message, "This car isn't registered");
    ASSERT_EQ(env.permitRepo->listAll().size(), static_cast<size_t>(0));
}

void test_AT06_submit_permit_mismatched_details_and_duplicate_block() {
    TestEnv env("at06");
    env.vehicles->registerVehicle("20240001", "ABC123", "Corolla", "White", "Toyota");
    auto [rMismatch, pMismatch] = env.permits->submitPermitRequest(env.student(), "ABC123", "Corolla", "Red");
    ASSERT_FALSE(rMismatch.ok);
    ASSERT_CONTAINS(rMismatch.message, "This car isn't registered");

    auto [rOk, pOk] = env.permits->submitPermitRequest(env.student(), "ABC123", "Corolla", "White");
    ASSERT_TRUE(rOk.ok);
    auto [rDup, pDup] = env.permits->submitPermitRequest(env.student(), "ABC123", "Corolla", "White");
    ASSERT_FALSE(rDup.ok);
    ASSERT_TRUE(pDup == nullptr);
}

void test_AT07_approve_pending_permit() {
    TestEnv env("at07");
    env.vehicles->registerVehicle("20240001", "ABC123", "Corolla", "White", "Toyota");
    auto [rSub, permit] = env.permits->submitPermitRequest(env.student(), "ABC123", "Corolla", "White");
    ASSERT_TRUE(rSub.ok);

    auto res = env.permits->approvePermit(env.admin(), permit->getPermitId());
    ASSERT_TRUE(res.ok);
    ASSERT_CONTAINS(res.message, "Permission granted");

    auto updated = env.permitRepo->getById(permit->getPermitId());
    ASSERT_EQ(updated->getStatus(), PermitStatus::Approved);
    ASSERT_EQ(env.permits->listPending().size(), static_cast<size_t>(0));
    ASSERT_FALSE(env.notification->getSent().empty());
    ASSERT_CONTAINS(env.notification->getSent().back().message, "Permission granted");
}

void test_AT08_approve_already_approved_or_non_admin_blocked() {
    TestEnv env("at08");
    env.vehicles->registerVehicle("20240001", "ABC123", "Corolla", "White", "Toyota");
    auto [rSub, permit] = env.permits->submitPermitRequest(env.student(), "ABC123", "Corolla", "White");
    ASSERT_TRUE(rSub.ok);

    auto rDenied = env.permits->approvePermit(env.student(), permit->getPermitId());
    ASSERT_FALSE(rDenied.ok);
    ASSERT_CONTAINS(rDenied.message, "Access denied");

    auto rFirst = env.permits->approvePermit(env.admin(), permit->getPermitId());
    ASSERT_TRUE(rFirst.ok);
    auto rSecond = env.permits->approvePermit(env.admin(), permit->getPermitId());
    ASSERT_FALSE(rSecond.ok);
}

void test_AT09_reject_pending_permit_with_reason() {
    TestEnv env("at09");
    env.vehicles->registerVehicle("20240001", "ABC123", "Corolla", "White", "Toyota");
    auto [rSub, permit] = env.permits->submitPermitRequest(env.student(), "ABC123", "Corolla", "White");
    ASSERT_TRUE(rSub.ok);

    auto res = env.permits->rejectPermit(env.admin(), permit->getPermitId(), "Incomplete registration");
    ASSERT_TRUE(res.ok);
    ASSERT_CONTAINS(res.message, "Permission rejected");
    ASSERT_CONTAINS(res.message, "Incomplete registration");

    auto updated = env.permitRepo->getById(permit->getPermitId());
    ASSERT_EQ(updated->getStatus(), PermitStatus::Rejected);
    ASSERT_FALSE(env.notification->getSent().empty());
    ASSERT_CONTAINS(env.notification->getSent().back().message, "Permission rejected");
}

void test_AT10_reject_pending_permit_without_reason_keeps_pending() {
    TestEnv env("at10");
    env.vehicles->registerVehicle("20240001", "ABC123", "Corolla", "White", "Toyota");
    auto [rSub, permit] = env.permits->submitPermitRequest(env.student(), "ABC123", "Corolla", "White");
    ASSERT_TRUE(rSub.ok);

    auto res = env.permits->rejectPermit(env.admin(), permit->getPermitId(), "   ");
    ASSERT_FALSE(res.ok);
    auto stillPending = env.permitRepo->getById(permit->getPermitId());
    ASSERT_EQ(stillPending->getStatus(), PermitStatus::Pending);
    ASSERT_TRUE(env.notification->getSent().empty());
}

void test_AT11_view_parking_status_authenticated() {
    TestEnv env("at11");
    auto [spaces, msg] = env.parking->getParkingStatus(env.student());
    ASSERT_TRUE(msg.empty());
    ASSERT_TRUE(spaces.size() >= 3);
    auto s1 = env.parkingRepo->getSpace("SP-1");
    auto s2 = env.parkingRepo->getSpace("SP-2");
    auto s3 = env.parkingRepo->getSpace("SP-3");
    ASSERT_TRUE(s1.has_value() && s2.has_value() && s3.has_value());
    ASSERT_EQ(s1->getSpaceNumber(), "S1");
    ASSERT_EQ(s1->getStatus(), SpaceStatus::Available);
    ASSERT_EQ(s2->getStatus(), SpaceStatus::Occupied);
    ASSERT_EQ(s3->getStatus(), SpaceStatus::Reserved);
}

void test_AT12_view_parking_status_unauthenticated_blocked() {
    TestEnv env("at12");
    auto [spaces, msg] = env.parking->getParkingStatus(nullptr);
    ASSERT_TRUE(spaces.empty());
    ASSERT_FALSE(msg.empty());
}

void test_AT13_view_parking_status_empty_data() {
    TestEnv env("at13", false);
    auto [spaces, msg] = env.parking->getParkingStatus(env.student());
    ASSERT_TRUE(spaces.empty());
    ASSERT_CONTAINS(msg, "No parking data available");
}

void test_AT14_visitor_temporary_permit_valid() {
    TestEnv env("at14");
    auto [res, permit] = env.permits->requestTemporaryPermit(
        "Sara Ali", "+201001234567", "VIS777", "Elantra", "Silver", 2);
    ASSERT_TRUE(res.ok);
    ASSERT_CONTAINS(res.message, "Request sent");
    ASSERT_TRUE(permit != nullptr);
    ASSERT_EQ(permit->getStatus(), PermitStatus::Pending);
    ASSERT_TRUE(std::abs(permit->calculateFee() - 30.0) < 0.001);
}

void test_AT15_visitor_temporary_permit_missing_input() {
    TestEnv env("at15");
    auto [res, permit] = env.permits->requestTemporaryPermit(
        "Sara Ali", "", "VIS777", "Elantra", "Silver", 1);
    ASSERT_FALSE(res.ok);
    ASSERT_TRUE(permit == nullptr);
    ASSERT_CONTAINS(res.message, "Phone");
    ASSERT_EQ(env.permitRepo->listAll().size(), static_cast<size_t>(0));
}

void test_AT16_gate_entry_allowed_even_when_all_spaces_occupied() {
    // Table 8.3: gate decision relies solely on permit status, NOT free spaces
    TestEnv env("at16");
    for (auto s : env.parkingRepo->listSpaces()) {
        if (s.getStatus() == SpaceStatus::Available) {
            s.occupy();
            env.parkingRepo->saveSpace(s);
        }
    }
    env.vehicles->registerVehicle("20240001", "ABC123", "Corolla", "White", "Toyota");
    auto [rSub, permit] = env.permits->submitPermitRequest(env.student(), "ABC123", "Corolla", "White");
    ASSERT_TRUE(rSub.ok);
    env.permits->approvePermit(env.admin(), permit->getPermitId());

    auto res = env.gate->decideGateEntry(env.officer(), "ABC123", "Entry");
    ASSERT_TRUE(res.ok);
    ASSERT_CONTAINS(res.message, "Allowed");
    auto cmd = env.gateController->lastCommand();
    ASSERT_TRUE(cmd.has_value());
    ASSERT_EQ(cmd->command, "Allow");
    ASSERT_EQ(env.auditRepo->listGateEvents().size(), static_cast<size_t>(1));
}

void test_AT17_gate_entry_denied_pending_permit() {
    TestEnv env("at17");
    env.vehicles->registerVehicle("20240001", "ABC123", "Corolla", "White", "Toyota");
    env.permits->submitPermitRequest(env.student(), "ABC123", "Corolla", "White");

    auto res = env.gate->decideGateEntry(env.officer(), "ABC123", "Entry");
    ASSERT_FALSE(res.ok);
    ASSERT_CONTAINS(res.message, "Denied");
    ASSERT_CONTAINS(res.message, "permit not approved");
    ASSERT_EQ(env.gateController->lastCommand()->command, "Deny");
}

void test_AT18_gate_entry_denied_no_permit() {
    TestEnv env("at18");
    auto res = env.gate->decideGateEntry(env.officer(), "NOPE99", "Entry");
    ASSERT_FALSE(res.ok);
    ASSERT_CONTAINS(res.message, "Denied");
    ASSERT_CONTAINS(res.message, "No valid permit");
    ASSERT_EQ(env.gateController->lastCommand()->command, "Deny");
}

void test_AT19_record_violation_valid() {
    TestEnv env("at19");
    env.vehicles->registerVehicle("20240001", "ABC123", "Corolla", "White", "Toyota");
    auto [res, vio] = env.violations->recordViolation(
        env.officer(), "ABC123", "Parking in a reserved space", "2026-12-19", "10:15", "Z2");
    ASSERT_TRUE(res.ok);
    ASSERT_CONTAINS(res.message, "Violation recorded");
    ASSERT_TRUE(vio.has_value());
    ASSERT_TRUE(std::abs(vio->getFine().getAmount() - 100.0) < 0.001);
    ASSERT_EQ(vio->getFine().getStatus(), FineStatus::Unpaid);
}

void test_AT20_record_violation_missing_input() {
    TestEnv env("at20");
    env.vehicles->registerVehicle("20240001", "ABC123", "Corolla", "White", "Toyota");
    auto [res, vio] = env.violations->recordViolation(
        env.officer(), "ABC123", "", "2026-12-19", "10:15", "Z2");
    ASSERT_FALSE(res.ok);
    ASSERT_FALSE(vio.has_value());
    ASSERT_CONTAINS(res.message, "Missing input");
    ASSERT_EQ(env.violationRepo->listAll().size(), static_cast<size_t>(0));
}

void test_AT21_record_violation_unregistered_vehicle() {
    TestEnv env("at21");
    auto [res, vio] = env.violations->recordViolation(
        env.officer(), "UNREG1", "No valid permit", "2026-12-19", "10:15", "Z1");
    ASSERT_FALSE(res.ok);
    ASSERT_FALSE(vio.has_value());
    ASSERT_CONTAINS(res.message, "Vehicle not registered");
    ASSERT_EQ(env.violationRepo->listAll().size(), static_cast<size_t>(0));
}

// ============================================================================
// PART B: 12 Additional OOP / SOLID / State Machines / NFR / UC15-UC19 Tests
// ============================================================================

void test_OOP_polymorphism_and_encapsulation() {
    std::vector<std::unique_ptr<Permit>> permits;
    permits.push_back(std::make_unique<StudentPermit>(
        "P1", "2026-09-01", "2026-12-31", "AAA111", "20240001", "Z1",
        PermitStatus::Pending, "Fall 2026", "Priority"));
    permits.push_back(std::make_unique<FacultyStaffPermit>(
        "P2", "2026-09-01", "2026-12-31", "BBB222", "F1001", "Z2",
        PermitStatus::Pending, "Computer Science", true));
    permits.push_back(std::make_unique<TemporaryPermit>(
        "P3", "2026-12-19", "2026-12-22", "CCC333", "Guest", "0100",
        "Elantra", "Silver", "Z3", PermitStatus::Pending));

    ASSERT_TRUE(std::abs(permits[0]->calculateFee() - 150.0) < 0.001);
    ASSERT_TRUE(std::abs(permits[1]->calculateFee() - 130.0) < 0.001);
    ASSERT_TRUE(std::abs(permits[2]->calculateFee() - 45.0) < 0.001);

    // Encapsulation validation rejects invalid negative fine amount
    Fine f("F99", 50.0, "2027-01-01");
    ASSERT_THROWS(f.setAmount(-10.0));
    Vehicle invalidVeh("", "Toyota", "Corolla", "White", "20240001");
    ASSERT_FALSE(invalidVeh.validateRegistration());
}

void test_composition_zone_and_violation() {
    ParkingZone z("Z9", "North Lot", 2);
    z.addSpace(ParkingSpace("S91", "N-01", "Standard", SpaceStatus::Available, "Z9"));
    z.addSpace(ParkingSpace("S92", "N-02", "Standard", SpaceStatus::Occupied, "Z9"));
    ASSERT_EQ(z.getAvailableCount(), 1);
    ParkingSpace* allocated = z.allocateSpace();
    ASSERT_TRUE(allocated != nullptr);
    ASSERT_EQ(z.getAvailableCount(), 0);
}

void test_state_machine_figure_14_1_permit() {
    StudentPermit p("P1", "2026-09-01", "2026-12-31", "AAA111", "20240001", "Z1");
    ASSERT_EQ(p.getStatus(), PermitStatus::Pending);
    p.activate();
    ASSERT_EQ(p.getStatus(), PermitStatus::Approved);
    ASSERT_THROWS(p.reject("Too late"));
    p.revoke();
    ASSERT_EQ(p.getStatus(), PermitStatus::Cancelled);
    ASSERT_THROWS(p.activate());
}

void test_state_machine_figure_14_2_fine() {
    Fine f("F1", 75.0, "2027-01-01", FineStatus::Unpaid, "V1");
    ASSERT_EQ(f.getStatus(), FineStatus::Unpaid);
    f.submitAppeal("Sign was missing", "APL-1", "2026-12-15", "2026-12-19");
    ASSERT_EQ(f.getStatus(), FineStatus::UnderAppeal);
    ASSERT_THROWS(f.markPaid());
    f.rejectAppeal();
    ASSERT_EQ(f.getStatus(), FineStatus::Unpaid);
    f.markPaid();
    ASSERT_EQ(f.getStatus(), FineStatus::Paid);
    ASSERT_THROWS(f.waive());
}

void test_state_machine_figure_14_3_space() {
    ParkingSpace s("S10", "A-10", "Standard", SpaceStatus::Available, "Z1");
    ASSERT_EQ(s.getStatus(), SpaceStatus::Available);
    s.reserve("F1001");
    ASSERT_EQ(s.getStatus(), SpaceStatus::Reserved);
    s.occupy();
    ASSERT_EQ(s.getStatus(), SpaceStatus::Occupied);
    ASSERT_THROWS(s.reserve("F1002"));
    s.release();
    ASSERT_EQ(s.getStatus(), SpaceStatus::Reserved);
    s.cancelReservation();
    ASSERT_EQ(s.getStatus(), SpaceStatus::Available);
}

void test_NFR2_password_hashing_and_15min_session_timeout() {
    TestEnv env("nfr2");
    auto stu = env.student();
    ASSERT_TRUE(stu->getPasswordHash().find("password123") == std::string::npos);
    ASSERT_TRUE(utils::verifyPassword(stu->getPasswordHash(), "password123"));
    ASSERT_FALSE(utils::verifyPassword(stu->getPasswordHash(), "wrongpass"));

    ASSERT_TRUE(env.controller->loginSession("20240001", "password123"));
    ASSERT_TRUE(env.controller->checkSessionActive());
    env.controller->simulateIdleMinutes(16);
    ASSERT_FALSE(env.controller->checkSessionActive());
    ASSERT_TRUE(env.controller->getCurrentUser() == nullptr);
}

void test_NFR3_rbac_access_denied_and_security_log() {
    TestEnv env("nfr3");
    auto [res, summary] = env.reports->getReports(env.student());
    ASSERT_FALSE(res.ok);
    ASSERT_CONTAINS(res.message, "Access denied");
    auto logs = env.auditRepo->listSecurityEvents();
    ASSERT_FALSE(logs.empty());
    ASSERT_EQ(logs.back().outcome, "Access denied");
}

void test_NFR4_notification_retry_queue() {
    TestEnv env("nfr4");
    env.vehicles->registerVehicle("20240001", "ABC123", "Corolla", "White", "Toyota");
    auto [rSub, permit] = env.permits->submitPermitRequest(env.student(), "ABC123", "Corolla", "White");
    ASSERT_TRUE(rSub.ok);

    env.notification->setAvailable(false);
    auto rApp = env.permits->approvePermit(env.admin(), permit->getPermitId());
    ASSERT_TRUE(rApp.ok);
    ASSERT_EQ(env.notification->getRetryQueue().size(), static_cast<size_t>(1));

    env.notification->setAvailable(true);
    int delivered = env.notification->retryFailed();
    ASSERT_EQ(delivered, 1);
    ASSERT_TRUE(env.notification->getRetryQueue().empty());
    ASSERT_EQ(env.notification->getSent().size(), static_cast<size_t>(1));
}

void test_NFR6_persistence_across_restart() {
    std::string dir = "test_data_nfr6_restart";
    std::error_code ec;
    fs::remove_all(dir, ec);
    {
        FileDataStore store(dir, true, true);
        auto vRepo = std::make_shared<FileVehicleRepository>(store);
        auto uRepo = std::make_shared<FileUserRepository>(store);
        auto sDb = std::make_shared<SimulatedStudentDatabase>(uRepo);
        VehicleService vs(vRepo, sDb);
        auto [res, veh] = vs.registerVehicle("20240001", "PERS99", "Camry", "Blue", "Toyota");
        ASSERT_TRUE(res.ok);
    }
    // Re-open completely fresh repositories from disk
    {
        FileDataStore store2(dir, true, true);
        FileVehicleRepository vRepo2(store2);
        auto loaded = vRepo2.getByPlate("PERS99");
        ASSERT_TRUE(loaded.has_value());
        ASSERT_EQ(loaded->getOwnerId(), "20240001");
        ASSERT_EQ(loaded->getModel(), "Camry");
    }
    fs::remove_all(dir, ec);
}

void test_UC15_simulated_payment_modes() {
    TestEnv env("uc15");
    env.vehicles->registerVehicle("20240001", "ABC123", "Corolla", "White", "Toyota");
    auto [rv, vio] = env.violations->recordViolation(
        env.officer(), "ABC123", "Expired permit", "2026-12-19", "11:00", "Z1");
    ASSERT_TRUE(rv.ok);
    std::string fineId = vio->getFine().getFineId();

    auto [rFail, pFail] = env.violations->payFine(env.student(), fineId, "Simulated Card", "failed");
    ASSERT_FALSE(rFail.ok);
    ASSERT_FALSE(pFail.has_value());

    auto [rTimeout, pTimeout] = env.violations->payFine(env.student(), fineId, "Simulated Card", "timeout");
    ASSERT_FALSE(rTimeout.ok);

    auto [rOk, pOk] = env.violations->payFine(env.student(), fineId, "Simulated Card", "success");
    ASSERT_TRUE(rOk.ok);
    ASSERT_TRUE(pOk.has_value());
    ASSERT_EQ(env.violationRepo->getByFineId(fineId)->getFine().getStatus(), FineStatus::Paid);
}

void test_UC16_appeal_window_and_admin_review() {
    TestEnv env("uc16");
    env.vehicles->registerVehicle("20240001", "ABC123", "Corolla", "White", "Toyota");
    auto [rv, vio] = env.violations->recordViolation(
        env.officer(), "ABC123", "No valid permit", "2026-12-01", "09:00", "Z1");
    ASSERT_TRUE(rv.ok);
    std::string fineId = vio->getFine().getFineId();

    // Outside 14-day window (2026-12-20 is 19 days after 2026-12-01)
    auto rLate = env.violations->submitAppeal(env.student(), fineId, "Late appeal", "2026-12-20");
    ASSERT_FALSE(rLate.ok);

    // Within 14-day window
    auto rOnTime = env.violations->submitAppeal(env.student(), fineId, "Permit was visible", "2026-12-05");
    ASSERT_TRUE(rOnTime.ok);
    ASSERT_EQ(env.violationRepo->getByFineId(fineId)->getFine().getStatus(), FineStatus::UnderAppeal);

    // Admin accepts appeal -> Cancelled
    auto rAccept = env.violations->reviewAppeal(env.admin(), fineId, true);
    ASSERT_TRUE(rAccept.ok);
    ASSERT_EQ(env.violationRepo->getByFineId(fineId)->getFine().getStatus(), FineStatus::Cancelled);
}

void test_UC18_UC19_finance_and_management_reports() {
    TestEnv env("uc18_19");
    auto [rFinRep, sFin] = env.reports->getReports(env.finance());
    ASSERT_TRUE(rFinRep.ok);
    auto [rMgtRep, sMgt] = env.reports->getReports(env.management());
    ASSERT_TRUE(rMgtRep.ok);
    auto [rFinPay, pays] = env.reports->getPaymentLogs(env.finance());
    ASSERT_TRUE(rFinPay.ok);
    auto [rMgtPay, paysDenied] = env.reports->getPaymentLogs(env.officer());
    ASSERT_FALSE(rMgtPay.ok);
    ASSERT_CONTAINS(rMgtPay.message, "Access denied");
}


void test_WebUI_static_assets_and_login_rbac() {
    TestEnv env("web_rbac");
    WebController web(env.auth, env.vehicles, env.permits, env.parking,
                      env.gate, env.violations, env.reports, env.notification, "web");

    // 1. Serves desktop HTML UI
    HttpRequest idxReq{"GET", "/", "", {}, {}, ""};
    auto idxRes = web.handleRequest(idxReq);
    ASSERT_EQ(idxRes.statusCode, 200);
    ASSERT_CONTAINS(idxRes.body, "Campus Parking Management System");

    // 2. Unauthenticated API call returns 401
    HttpRequest unauthReq{"GET", "/api/parking/status", "", {}, {}, ""};
    ASSERT_EQ(web.handleRequest(unauthReq).statusCode, 401);

    // 3. Login as Student -> receives session cookie
    HttpRequest loginReq{"POST", "/api/login", "", {}, {},
                         "{\"identifier\":\"20240001\",\"password\":\"password123\"}"};
    auto loginRes = web.handleRequest(loginReq);
    ASSERT_EQ(loginRes.statusCode, 200);
    auto ckIt = loginRes.extraHeaders.find("Set-Cookie");
    ASSERT_TRUE(ckIt != loginRes.extraHeaders.end());
    std::string cookieVal = ckIt->second.substr(13, ckIt->second.find(';') - 13);

    // 4. Authenticated student gets parking spaces
    HttpRequest parkReq{"GET", "/api/parking/status", "", {}, {{"CPMS_SESSION", cookieVal}}, ""};
    auto parkRes = web.handleRequest(parkReq);
    ASSERT_EQ(parkRes.statusCode, 200);
    ASSERT_CONTAINS(parkRes.body, "\"spaceNumber\":\"S1\"");

    // 5. Student trying to access Admin reports gets 403 Access denied
    HttpRequest repReq{"GET", "/api/reports", "", {}, {{"CPMS_SESSION", cookieVal}}, ""};
    auto repRes = web.handleRequest(repReq);
    ASSERT_EQ(repRes.statusCode, 403);
    ASSERT_CONTAINS(repRes.body, "Access denied");
}

void test_WebUI_session_15min_timeout() {
    TestEnv env("web_timeout");
    WebController web(env.auth, env.vehicles, env.permits, env.parking,
                      env.gate, env.violations, env.reports, env.notification, "web");

    HttpRequest loginReq{"POST", "/api/login", "", {}, {},
                         "{\"identifier\":\"A001\",\"password\":\"admin123\"}"};
    auto loginRes = web.handleRequest(loginReq);
    ASSERT_EQ(loginRes.statusCode, 200);
    std::string cookieVal = loginRes.extraHeaders["Set-Cookie"];
    cookieVal = cookieVal.substr(13, cookieVal.find(';') - 13);

    web.simulateSessionIdleMinutes(cookieVal, 16);
    HttpRequest req{"GET", "/api/reports", "", {}, {{"CPMS_SESSION", cookieVal}}, ""};
    auto res = web.handleRequest(req);
    ASSERT_EQ(res.statusCode, 401);
    ASSERT_CONTAINS(res.body, "\"expired\":true");
}

// ============================================================================
// Test Runner Entrypoint
// ============================================================================

int main() {
    std::vector<std::pair<std::string, std::function<void()>>> tests = {
        {"AT-01 Register vehicle (valid)", test_AT01_register_vehicle_valid},
        {"AT-02 Register vehicle (missing plate)", test_AT02_register_vehicle_missing_plate},
        {"AT-03 Register vehicle (duplicate plate)", test_AT03_register_vehicle_duplicate_plate},
        {"AT-04 Submit permit (valid registered car)", test_AT04_submit_permit_valid_registered_vehicle},
        {"AT-05 Submit permit (unregistered car)", test_AT05_submit_permit_unregistered_vehicle},
        {"AT-06 Submit permit (mismatched details & duplicate)", test_AT06_submit_permit_mismatched_details_and_duplicate_block},
        {"AT-07 Approve pending permit", test_AT07_approve_pending_permit},
        {"AT-08 Approve non-pending / non-admin blocked", test_AT08_approve_already_approved_or_non_admin_blocked},
        {"AT-09 Reject pending permit with reason", test_AT09_reject_pending_permit_with_reason},
        {"AT-10 Reject pending permit without reason", test_AT10_reject_pending_permit_without_reason_keeps_pending},
        {"AT-11 View parking status (authenticated)", test_AT11_view_parking_status_authenticated},
        {"AT-12 View parking status (unauthenticated blocked)", test_AT12_view_parking_status_unauthenticated_blocked},
        {"AT-13 View parking status (no parking data)", test_AT13_view_parking_status_empty_data},
        {"AT-14 Visitor temporary permit (valid)", test_AT14_visitor_temporary_permit_valid},
        {"AT-15 Visitor temporary permit (missing field)", test_AT15_visitor_temporary_permit_missing_input},
        {"AT-16 Gate entry allowed (permit only, Table 8.3)", test_AT16_gate_entry_allowed_even_when_all_spaces_occupied},
        {"AT-17 Gate entry denied (pending permit)", test_AT17_gate_entry_denied_pending_permit},
        {"AT-18 Gate entry denied (no permit)", test_AT18_gate_entry_denied_no_permit},
        {"AT-19 Record violation (valid)", test_AT19_record_violation_valid},
        {"AT-20 Record violation (missing input)", test_AT20_record_violation_missing_input},
        {"AT-21 Record violation (unregistered vehicle)", test_AT21_record_violation_unregistered_vehicle},
        {"OOP Polymorphism & Encapsulation", test_OOP_polymorphism_and_encapsulation},
        {"OOP Composition (ParkingZone 1..* ParkingSpace)", test_composition_zone_and_violation},
        {"State Machine Fig 14.1 (PermitStatus)", test_state_machine_figure_14_1_permit},
        {"State Machine Fig 14.2 (FineStatus)", test_state_machine_figure_14_2_fine},
        {"State Machine Fig 14.3 (SpaceStatus)", test_state_machine_figure_14_3_space},
        {"NFR2 Password Hashing & 15-min Session Timeout", test_NFR2_password_hashing_and_15min_session_timeout},
        {"NFR3 RBAC Access Denied & Security Audit Log", test_NFR3_rbac_access_denied_and_security_log},
        {"NFR4 Notification Service Failure Retry Queue", test_NFR4_notification_retry_queue},
        {"NFR6 Persistence Across Restart (CSV Reload)", test_NFR6_persistence_across_restart},
        {"UC15 Simulated Payment Modes (failed/timeout/success)", test_UC15_simulated_payment_modes},
        {"UC16 Appeal 14-Day Window & Admin Review", test_UC16_appeal_window_and_admin_review},
        {"UC18/UC19 Finance & Management Reports RBAC", test_UC18_UC19_finance_and_management_reports},
        {"WebUI Static Assets, Login Cookie & RBAC 403", test_WebUI_static_assets_and_login_rbac},
        {"WebUI 15-Minute Inactivity Session Timeout", test_WebUI_session_15min_timeout},
    };

    int passed = 0;
    int failed = 0;

    std::cout << "============================================================\n";
    std::cout << "  CPMS Phase 3 (C++17) Automated Acceptance & Unit Tests\n";
    std::cout << "============================================================\n";

    for (const auto& [name, fn] : tests) {
        try {
            fn();
            std::cout << "  [PASS] " << name << "\n";
            ++passed;
        } catch (const std::exception& ex) {
            std::cout << "  [FAIL] " << name << " -> " << ex.what() << "\n";
            ++failed;
        }
    }

    std::cout << "============================================================\n";
    std::cout << "  Result: " << passed << "/" << tests.size() << " passed";
    if (failed > 0) std::cout << " (" << failed << " failed)";
    std::cout << "\n============================================================\n";

    return failed == 0 ? 0 : 1;
}
