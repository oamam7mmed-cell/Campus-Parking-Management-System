#include <iostream>
#include <memory>
#include <string>

#include "Controller.h"
#include "ExternalServices.h"
#include "Repositories.h"
#include "Services.h"
#include "WebController.h"
#include "WebServer.h"

int main(int argc, char* argv[]) {
    using namespace cpms;

    bool cliMode = false;
    int port = 8080;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--cli") {
            cliMode = true;
        } else if (arg == "--port" && i + 1 < argc) {
            try {
                port = std::stoi(argv[++i]);
            } catch (...) {
                port = 8080;
            }
        }
    }

    // 1. Persistence Layer (CSV files in ./data)
    FileDataStore store("data", true, true);
    auto userRepo = std::make_shared<FileUserRepository>(store);
    auto vehicleRepo = std::make_shared<FileVehicleRepository>(store);
    auto permitRepo = std::make_shared<FilePermitRepository>(store);
    auto parkingRepo = std::make_shared<FileParkingRepository>(store);
    auto violationRepo = std::make_shared<FileViolationRepository>(store);
    auto paymentRepo = std::make_shared<FilePaymentRepository>(store);
    auto auditRepo = std::make_shared<FileAuditRepository>(store);

    // 2. Simulated External Services (Phase 1 Section 2.2 Out-of-Scope compliance)
    auto studentDb = std::make_shared<SimulatedStudentDatabase>(userRepo);
    auto gateController = std::make_shared<SimulatedGateController>();
    auto notificationService = std::make_shared<SimulatedNotificationService>();
    auto paymentGateway = std::make_shared<SimulatedPaymentGateway>("success");

    // 3. Business Logic / Service Layer (Dependency Inversion Principle)
    auto authService = std::make_shared<AuthService>(userRepo, auditRepo, studentDb);
    auto vehicleService = std::make_shared<VehicleService>(vehicleRepo, studentDb);
    auto permitService = std::make_shared<PermitService>(
        permitRepo, vehicleRepo, userRepo, notificationService, authService);
    auto parkingService = std::make_shared<ParkingService>(parkingRepo, authService);
    auto gateService = std::make_shared<GateService>(
        permitRepo, auditRepo, gateController, authService);
    auto violationService = std::make_shared<ViolationService>(
        violationRepo, vehicleRepo, userRepo, paymentRepo,
        notificationService, paymentGateway, authService);
    auto reportService = std::make_shared<ReportService>(
        userRepo, vehicleRepo, permitRepo, parkingRepo,
        violationRepo, paymentRepo, auditRepo, authService);

    // 4. MVC View + Controller (Default: Desktop Web UI; Optional: --cli Console UI)
    if (cliMode) {
        AppController cliController(authService, vehicleService, permitService, parkingService,
                                    gateService, violationService, reportService, notificationService);
        cliController.run();
        return 0;
    }

    auto webController = std::make_shared<WebController>(
        authService, vehicleService, permitService, parkingService,
        gateService, violationService, reportService, notificationService, "web");

    SimpleHttpServer server(port, [webController](const HttpRequest& req) {
        return webController->handleRequest(req);
    });

    std::cout << "=================================================================\n";
    std::cout << "  Campus Parking Management System (CPMS) - C++17 Desktop Web UI\n";
    std::cout << "=================================================================\n";
    std::cout << "  Open in your browser: http://localhost:" << port << "\n";
    std::cout << "  (Tip: Run './cpms --cli' for the Console Terminal UI)\n";
    std::cout << "  Press Ctrl+C to stop the server.\n";
    std::cout << "=================================================================\n";

    return server.start() ? 0 : 1;
}
