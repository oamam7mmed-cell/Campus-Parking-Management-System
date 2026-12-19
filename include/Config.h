#ifndef CPMS_CONFIG_H
#define CPMS_CONFIG_H

#include <map>
#include <string>

namespace cpms {

struct Config {
    static constexpr int SESSION_TIMEOUT_MINUTES = 15;   // NFR2
    static constexpr int APPEAL_WINDOW_DAYS = 14;        // UC16

    // Permit fees (Polymorphism in Permit::calculateFee())
    static constexpr double STUDENT_PERMIT_BASE_FEE = 120.0;
    static constexpr double STUDENT_PRIORITY_SURCHARGE = 30.0;
    static constexpr double FACULTY_PERMIT_BASE_FEE = 80.0;
    static constexpr double FACULTY_RESERVED_SURCHARGE = 50.0;
    static constexpr double VISITOR_DAILY_FEE = 15.0;
    static constexpr double DEFAULT_VIOLATION_FINE = 75.0;

    // OCP-extensible violation fine rules (FR8 / UC13)
    static const std::map<std::string, double>& violationFineRules() {
        static const std::map<std::string, double> rules = {
            {"Parking in a reserved space", 100.0},
            {"No valid permit", 75.0},
            {"Expired permit", 50.0},
            {"Blocking driveway or fire lane", 150.0},
            {"Parking outside designated bay", 60.0},
            {"Unauthorized zone parking", 80.0},
        };
        return rules;
    }

    static double getFineAmount(const std::string& violationType) {
        const auto& rules = violationFineRules();
        auto it = rules.find(violationType);
        return (it != rules.end()) ? it->second : DEFAULT_VIOLATION_FINE;
    }
};

}  // namespace cpms

#endif  // CPMS_CONFIG_H
