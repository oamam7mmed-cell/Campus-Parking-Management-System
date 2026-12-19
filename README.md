# Campus Parking Management System (CPMS) — Phase 3 C++17 Prototype (Web UI + CLI)

A zero-dependency **C++17** object-oriented **desktop web prototype** (plus optional console CLI mode) of the **Campus Parking Management System (CPMS)** implementing Phase 1 (`FR1–FR8`, `NFR1–NFR6`, Out-of-Scope boundaries) and Phase 2 (Table 8.3 conflict resolutions, `UC1–UC19`, Acceptance Tests `AT-01–AT-21`, Section 11 Class Diagram, and Section 14 State Transitions).

## Architecture (MVC + SOLID + 4 OOP Pillars)

The codebase demonstrates true **MVC decoupling**: both the **Desktop Web UI** (`web/` + `WebController`) and the **Console UI** (`ConsoleView` + `AppController`) share the exact same `Models`, `Repositories`, `ExternalServices`, and `Services` without duplicating any business logic.

| Folder / File | Layer & Responsibility |
| --- | --- |
| `include/Config.h`, `Enums.h`, `Security.h` | System rules (15-min timeout, 14-day appeal window, permit fees & fine schedule), enums, salted password hashing, CSV/date utilities. |
| `include/Models.h`, `src/Models.cpp` | All **14 domain classes** (`User`, `Applicant`, `ParkingOfficer`, `SystemAdmin`, `FinanceOfficer`, `UniversityManager`, `Permit`, `StudentPermit`, `FacultyStaffPermit`, `TemporaryPermit`, `Vehicle`, `ParkingSpace`, `ParkingZone` 1..* composition, `Fine`, `Violation` 1:1 composition, `Payment`) + Figures 14.1–14.3 state machines. |
| `include/Repositories.h`, `src/Repositories.cpp` | 7 ISP/DIP abstract repository interfaces + CSV file-backed `FileDataStore` and `File*Repository` implementations (unique `plateNumber`, NFR6 flush-before-confirm). |
| `include/ExternalServices.h`, `src/ExternalServices.cpp` | 4 abstract external interfaces + simulated implementations (`StudentDatabase`, `GateController`, `NotificationService` with NFR4 retry queue, `PaymentGateway` with success/failed/timeout modes). |
| `include/Services.h`, `src/Services.cpp` | Business logic & RBAC enforcement (`AuthService`, `VehicleService`, `PermitService`, `ParkingService`, `GateService`, `ViolationService`, `ReportService`). |
| `include/WebServer.h`, `src/WebServer.cpp` | Lightweight zero-dependency cross-platform HTTP/1.1 server (POSIX sockets on Linux/macOS, Winsock2 on Windows) + JSON helpers. |
| `include/WebController.h`, `src/WebController.cpp` | **Web MVC Controller**: REST API endpoints, `CPMS_SESSION` cookie auth with 15-minute inactivity timeout (NFR2), RBAC 403 enforcement, and static asset serving. |
| `web/index.html`, `web/styles.css`, `web/app.js` | **Web MVC View (Desktop UX/UI)**: role-filtered dashboard, quick-fill demo accounts, public Visitor Permit form (FR6), color-coded Parking Space grid (FR5), Gate Scanner banner (FR7), simulated Payment/Appeal modals (UC15/UC16), and toast alerts. |
| `include/View.h`, `src/View.cpp`, `include/Controller.h`, `src/Controller.cpp` | Optional **Console MVC View & Controller** (`./cpms --cli`). |
| `src/main.cpp` | Composition root wiring all layers via Dependency Injection (defaults to Desktop Web UI on `http://localhost:8080`). |
| `tests/test_cpms.cpp` | Self-contained automated test suite executing **35 tests** (all 21 Acceptance Tests `AT-01–AT-21` + 12 OOP/SOLID/State Machine/NFR/UC15–UC19 tests + 2 Web UI/HTTP Controller tests). |

## Build, Run & Test

Requires any **C++17** compiler (`g++`, `clang++`, or MSVC) — **zero external libraries required**.

### Option 1: Using `make` (Linux / macOS / MSYS2 / WSL)
```bash
make          # Compiles ./cpms and ./test_cpms
make test     # Runs all 35 automated acceptance, unit, and HTTP controller tests
make run      # Starts the Desktop Web UI at http://localhost:8080
make run-cli  # Starts the Console Terminal UI (--cli)
make clean    # Removes binaries and runtime data/
```

### Option 2: Direct `g++` command
- **Linux / macOS:**
```bash
g++ -std=c++17 -Wall -Wextra -Iinclude src/Models.cpp src/Repositories.cpp src/ExternalServices.cpp src/Services.cpp src/View.cpp src/Controller.cpp src/WebServer.cpp src/WebController.cpp src/main.cpp -o cpms
./cpms
```
- **Windows (MinGW / g++):**
```bash
g++ -std=c++17 -Wall -Wextra -Iinclude src/Models.cpp src/Repositories.cpp src/ExternalServices.cpp src/Services.cpp src/View.cpp src/Controller.cpp src/WebServer.cpp src/WebController.cpp src/main.cpp -o cpms.exe -lws2_32
cpms.exe
```
Then open **`http://localhost:8080`** in your desktop browser.

### Option 3: Using `CMake` (CLion / VS Code / Visual Studio)
```bash
cmake -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Pre-Seeded Demo Accounts

| Role | University / Staff ID | Email | Password |
| --- | --- | --- | --- |
| Student (`Applicant`) | `20240001` | `student@campus.edu` | `password123` |
| Faculty Staff (`Applicant`) | `F1001` | `faculty@campus.edu` | `password123` |
| Parking Administrator (`SystemAdmin`) | `A001` | `admin@campus.edu` | `admin123` |
| Security Officer (`ParkingOfficer`) | `S001` | `officer@campus.edu` | `officer123` |
| Finance Office (`FinanceOfficer`) | `FIN01` | `finance@campus.edu` | `finance123` |
| University Management (`UniversityManager`) | `MGT01` | `management@campus.edu` | `manage123` |
