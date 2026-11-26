#pragma once
#include <string>
#include <iostream>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

enum class Severity { LOW = 1, MEDIUM = 2, HIGH = 3, CRITICAL = 4 };

class Emergency {
private:
    std::string id;
    std::string type;
    std::string location;
    std::string description;
    Severity severity;
    std::string status; // "Active", "Assigned", "Resolved"
    double lat;
    double lng;
    std::string assignedResourceId;
    std::string assignedHospitalId;
    std::string timestamp;

    static int idCounter;

public:
    Emergency(std::string type, std::string location, std::string desc, Severity sev, double lat, double lng)
        : type(type), location(location), description(desc), severity(sev), status("Active"),
          lat(lat), lng(lng), assignedResourceId("None"), assignedHospitalId("None") {
        id = generateNextId();
        timestamp = getCurrentTime();
    }

    Emergency(std::string id, std::string type, std::string loc, std::string desc,
              Severity sev, std::string stat, double lat, double lng,
              std::string resId, std::string hospId, std::string time)
        : id(id), type(type), location(loc), description(desc), severity(sev), status(stat),
          lat(lat), lng(lng), assignedResourceId(resId), assignedHospitalId(hospId), timestamp(time) {}

    ~Emergency() = default;

    static std::string generateNextId() {
        idCounter++;
        std::ostringstream oss;
        oss << "EMG-" << std::setw(4) << std::setfill('0') << idCounter;
        return oss.str();
    }

    static void syncCounter(int maxVal) {
        if (maxVal > idCounter) idCounter = maxVal;
    }

    static std::string getCurrentTime() {
        auto now = std::chrono::system_clock::now();
        auto in_time_t = std::chrono::system_clock::to_time_t(now);
        std::stringstream ss;
        ss << std::put_time(std::localtime(&in_time_t), "%Y-%m-%d %H:%M:%S");
        return ss.str();
    }

    static std::string severityToString(Severity s) {
        switch (s) {
            case Severity::CRITICAL: return "Critical";
            case Severity::HIGH:     return "High";
            case Severity::MEDIUM:   return "Medium";
            default:                 return "Low";
        }
    }

    static Severity stringToSeverity(const std::string& s) {
        if (s == "Critical") return Severity::CRITICAL;
        if (s == "High")     return Severity::HIGH;
        if (s == "Medium")   return Severity::MEDIUM;
        return Severity::LOW;
    }

    std::string getId() const { return id; }
    std::string getType() const { return type; }
    std::string getLocation() const { return location; }
    std::string getDescription() const { return description; }
    Severity getSeverity() const { return severity; }
    int getSeverityScore() const { return static_cast<int>(severity); }
    std::string getStatus() const { return status; }
    double getLat() const { return lat; }
    double getLng() const { return lng; }
    std::string getAssignedResourceId() const { return assignedResourceId; }
    std::string getAssignedHospitalId() const { return assignedHospitalId; }
    std::string getTimestamp() const { return timestamp; }

    void setStatus(const std::string& s) { status = s; }
    void setAssignedResource(const std::string& resId) { assignedResourceId = resId; }
    void setAssignedHospital(const std::string& hospId) { assignedHospitalId = hospId; }

    bool operator<(const Emergency& other) const {
        return this->getSeverityScore() < other.getSeverityScore();
    }

    friend std::ostream& operator<<(std::ostream& os, const Emergency& e) {
        os << "[" << e.timestamp << "] ID: " << e.id
           << " | Type: " << e.type
           << " | Severity: " << Emergency::severityToString(e.severity)
           << " | Status: " << e.status
           << " | Assigned: " << e.assignedResourceId;
        return os;
    }

    json toJson() const {
        return {
            {"id", id},
            {"type", type},
            {"location", location},
            {"description", description},
            {"severity", severityToString(severity)},
            {"severityScore", getSeverityScore()},
            {"status", status},
            {"lat", lat},
            {"lng", lng},
            {"assignedResourceId", assignedResourceId},
            {"assignedHospitalId", assignedHospitalId},
            {"timestamp", timestamp}
        };
    }
};

int Emergency::idCounter = 1000;