#ifndef CPMS_REPOSITORIES_H
#define CPMS_REPOSITORIES_H

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Models.h"

namespace cpms {

struct GateLogEntry {
    std::string plateNumber;
    std::string direction;
    std::string decision;
    std::string reason;
    std::string officerId;
    std::string timestamp;
};

struct SecurityLogEntry {
    std::string userId;
    std::string role;
    std::string action;
    std::string outcome;
    std::string timestamp;
};

// ============================================================================
// ISP & DIP Abstract Repository Interfaces
// ============================================================================

class IUserRepository {
public:
    virtual ~IUserRepository() = default;
    virtual std::shared_ptr<User> getById(const std::string& userId) const = 0;
    virtual std::shared_ptr<User> getByIdentifier(const std::string& identifier) const = 0;
    virtual std::vector<std::shared_ptr<User>> listAll() const = 0;
    virtual void save(const std::shared_ptr<User>& user) = 0;
    virtual void updateStatus(const std::string& userId, const std::string& accountStatus) = 0;
};

class IVehicleRepository {
public:
    virtual ~IVehicleRepository() = default;
    virtual std::optional<Vehicle> getByPlate(const std::string& plate) const = 0;
    virtual std::vector<Vehicle> listByOwner(const std::string& ownerId) const = 0;
    virtual std::vector<Vehicle> listAll() const = 0;
    virtual void save(const Vehicle& vehicle) = 0;  // Throws on duplicate plate (NFR6)
};

class IPermitRepository {
public:
    virtual ~IPermitRepository() = default;
    virtual std::shared_ptr<Permit> getById(const std::string& permitId) const = 0;
    virtual std::vector<std::shared_ptr<Permit>> listByPlate(const std::string& plate) const = 0;
    virtual std::vector<std::shared_ptr<Permit>> listByOwner(const std::string& ownerId) const = 0;
    virtual std::vector<std::shared_ptr<Permit>> listPending() const = 0;
    virtual std::vector<std::shared_ptr<Permit>> listAll() const = 0;
    virtual void save(const std::shared_ptr<Permit>& permit) = 0;
};

class IParkingRepository {
public:
    virtual ~IParkingRepository() = default;
    virtual std::vector<ParkingZone> listZones() const = 0;
    virtual std::optional<ParkingZone> getZone(const std::string& zoneId) const = 0;
    virtual void saveZone(const ParkingZone& zone) = 0;
    virtual std::vector<ParkingSpace> listSpaces() const = 0;
    virtual std::optional<ParkingSpace> getSpace(const std::string& spaceId) const = 0;
    virtual void saveSpace(const ParkingSpace& space) = 0;
    virtual void deleteSpace(const std::string& spaceId) = 0;
    virtual void clearAllSpaces() = 0;
};

class IViolationRepository {
public:
    virtual ~IViolationRepository() = default;
    virtual void save(const Violation& violation) = 0;
    virtual std::optional<Violation> getById(const std::string& violationId) const = 0;
    virtual std::optional<Violation> getByFineId(const std::string& fineId) const = 0;
    virtual std::vector<Violation> listByPlate(const std::string& plate) const = 0;
    virtual std::vector<Violation> listByOwner(const std::string& ownerId,
                                               const IVehicleRepository& vehicleRepo) const = 0;
    virtual std::vector<Violation> listAll() const = 0;
    virtual void updateFine(const Fine& fine) = 0;
};

class IPaymentRepository {
public:
    virtual ~IPaymentRepository() = default;
    virtual void save(const Payment& payment) = 0;
    virtual std::vector<Payment> listByUser(const std::string& userId) const = 0;
    virtual std::vector<Payment> listAll() const = 0;
};

class IAuditRepository {
public:
    virtual ~IAuditRepository() = default;
    virtual void logGateEvent(const GateLogEntry& entry) = 0;
    virtual std::vector<GateLogEntry> listGateEvents() const = 0;
    virtual void logSecurityEvent(const SecurityLogEntry& entry) = 0;
    virtual std::vector<SecurityLogEntry> listSecurityEvents() const = 0;
};

// ============================================================================
// Concrete CSV File-Backed Persistence Layer (Zero External Dependencies)
// ============================================================================

class FileDataStore {
private:
    std::string dataDir_;

public:
    explicit FileDataStore(const std::string& dataDir,
                           bool seedDefaults = true,
                           bool includeSpaces = true);

    const std::string& getDataDir() const { return dataDir_; }
    std::string filePath(const std::string& filename) const;
    void seedDefaultData(bool includeSpaces = true);
};

class FileUserRepository : public IUserRepository {
private:
    std::string path_;

public:
    explicit FileUserRepository(const FileDataStore& store);
    std::shared_ptr<User> getById(const std::string& userId) const override;
    std::shared_ptr<User> getByIdentifier(const std::string& identifier) const override;
    std::vector<std::shared_ptr<User>> listAll() const override;
    void save(const std::shared_ptr<User>& user) override;
    void updateStatus(const std::string& userId, const std::string& accountStatus) override;
};

class FileVehicleRepository : public IVehicleRepository {
private:
    std::string path_;

public:
    explicit FileVehicleRepository(const FileDataStore& store);
    std::optional<Vehicle> getByPlate(const std::string& plate) const override;
    std::vector<Vehicle> listByOwner(const std::string& ownerId) const override;
    std::vector<Vehicle> listAll() const override;
    void save(const Vehicle& vehicle) override;
};

class FilePermitRepository : public IPermitRepository {
private:
    std::string path_;

public:
    explicit FilePermitRepository(const FileDataStore& store);
    std::shared_ptr<Permit> getById(const std::string& permitId) const override;
    std::vector<std::shared_ptr<Permit>> listByPlate(const std::string& plate) const override;
    std::vector<std::shared_ptr<Permit>> listByOwner(const std::string& ownerId) const override;
    std::vector<std::shared_ptr<Permit>> listPending() const override;
    std::vector<std::shared_ptr<Permit>> listAll() const override;
    void save(const std::shared_ptr<Permit>& permit) override;
};

class FileParkingRepository : public IParkingRepository {
private:
    std::string zonesPath_;
    std::string spacesPath_;

public:
    explicit FileParkingRepository(const FileDataStore& store);
    std::vector<ParkingZone> listZones() const override;
    std::optional<ParkingZone> getZone(const std::string& zoneId) const override;
    void saveZone(const ParkingZone& zone) override;
    std::vector<ParkingSpace> listSpaces() const override;
    std::optional<ParkingSpace> getSpace(const std::string& spaceId) const override;
    void saveSpace(const ParkingSpace& space) override;
    void deleteSpace(const std::string& spaceId) override;
    void clearAllSpaces() override;
};

class FileViolationRepository : public IViolationRepository {
private:
    std::string path_;

public:
    explicit FileViolationRepository(const FileDataStore& store);
    void save(const Violation& violation) override;
    std::optional<Violation> getById(const std::string& violationId) const override;
    std::optional<Violation> getByFineId(const std::string& fineId) const override;
    std::vector<Violation> listByPlate(const std::string& plate) const override;
    std::vector<Violation> listByOwner(const std::string& ownerId,
                                       const IVehicleRepository& vehicleRepo) const override;
    std::vector<Violation> listAll() const override;
    void updateFine(const Fine& fine) override;
};

class FilePaymentRepository : public IPaymentRepository {
private:
    std::string path_;

public:
    explicit FilePaymentRepository(const FileDataStore& store);
    void save(const Payment& payment) override;
    std::vector<Payment> listByUser(const std::string& userId) const override;
    std::vector<Payment> listAll() const override;
};

class FileAuditRepository : public IAuditRepository {
private:
    std::string gatePath_;
    std::string secPath_;

public:
    explicit FileAuditRepository(const FileDataStore& store);
    void logGateEvent(const GateLogEntry& entry) override;
    std::vector<GateLogEntry> listGateEvents() const override;
    void logSecurityEvent(const SecurityLogEntry& entry) override;
    std::vector<SecurityLogEntry> listSecurityEvents() const override;
};

}  // namespace cpms

#endif  // CPMS_REPOSITORIES_H
