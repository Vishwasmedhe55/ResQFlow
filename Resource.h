#pragma once
#include <string>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

class Resource {
protected:
    std::string id;
    std::string name;
    std::string category;
    bool available;
    std::string assignedIncidentId;
    double lat;
    double lng;
    int missionsCompleted;

public:
    Resource(std::string id, std::string name, std::string cat, double lat, double lng,
             bool avail = true, std::string incId = "None", int missions = 0)
        : id(id), name(name), category(cat), available(avail),
          assignedIncidentId(incId), lat(lat), lng(lng), missionsCompleted(missions) {}

    virtual ~Resource() = default;

    virtual std::string getSpecialization() const = 0;
    virtual int getSuitabilityBonus(const std::string& emergencyType) const = 0;

    virtual void deploy(const std::string& incidentId) {
        available = false;
        assignedIncidentId = incidentId;
    }

    virtual void release() {
        available = true;
        assignedIncidentId = "None";
        missionsCompleted++;
    }

    std::string getId() const { return id; }
    std::string getName() const { return name; }
    std::string getCategory() const { return category; }
    bool isAvailable() const { return available; }
    std::string getAssignedIncidentId() const { return assignedIncidentId; }
    double getLat() const { return lat; }
    double getLng() const { return lng; }
    int getMissionsCompleted() const { return missionsCompleted; }

    void setName(const std::string& n) { name = n; }
    void setLocation(double newLat, double newLng) { lat = newLat; lng = newLng; }

    virtual json toJson() const {
        return {
            {"id", id},
            {"name", name},
            {"category", category},
            {"specialization", getSpecialization()},
            {"available", available},
            {"assignedIncidentId", assignedIncidentId},
            {"lat", lat},
            {"lng", lng},
            {"missionsCompleted", missionsCompleted}
        };
    }
};

class Ambulance : public Resource {
private:
    bool hasICU;
public:
    Ambulance(std::string id, std::string name, double lat, double lng, bool icu = true,
              bool avail = true, std::string incId = "None", int missions = 0)
        : Resource(id, name, "Ambulance", lat, lng, avail, incId, missions), hasICU(icu) {}

    std::string getSpecialization() const override {
        return hasICU ? "Advanced Life Support (ICU)" : "Basic Life Support";
    }

    int getSuitabilityBonus(const std::string& emergencyType) const override {
        if (emergencyType == "Medical Emergency" || emergencyType == "Road Accident") return 50;
        return 20;
    }
};

class RescueTeam : public Resource {
private:
    int squadSize;
public:
    RescueTeam(std::string id, std::string name, double lat, double lng, int size = 8,
               bool avail = true, std::string incId = "None", int missions = 0)
        : Resource(id, name, "RescueTeam", lat, lng, avail, incId, missions), squadSize(size) {}

    std::string getSpecialization() const override {
        return "NDRF/Urban Search & Rescue (" + std::to_string(squadSize) + " Personnel)";
    }

    int getSuitabilityBonus(const std::string& emergencyType) const override {
        if (emergencyType == "Flood" || emergencyType == "Earthquake" || emergencyType == "Building Collapse") return 60;
        if (emergencyType == "Road Accident") return 30;
        return 15;
    }
};

class FireTruck : public Resource {
public:
    FireTruck(std::string id, std::string name, double lat, double lng,
              bool avail = true, std::string incId = "None", int missions = 0)
        : Resource(id, name, "FireTruck", lat, lng, avail, incId, missions) {}

    std::string getSpecialization() const override {
        return "High-Pressure Water & Hazmat Unit";
    }

    int getSuitabilityBonus(const std::string& emergencyType) const override {
        if (emergencyType == "Fire") return 70;
        if (emergencyType == "Road Accident" || emergencyType == "Building Collapse") return 25;
        return 10;
    }
};