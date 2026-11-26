#pragma once
#include <string>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

class Hospital {
private:
    std::string id;
    std::string name;
    std::string location;
    int availableBeds;
    int icuBeds;
    std::string facilities;
    std::string contact;
    double lat;
    double lng;

public:
    Hospital(std::string id, std::string name, std::string loc, int beds, int icu,
             std::string fac, std::string contact, double lat, double lng)
        : id(id), name(name), location(loc), availableBeds(beds), icuBeds(icu),
          facilities(fac), contact(contact), lat(lat), lng(lng) {}

    std::string getId() const { return id; }
    std::string getName() const { return name; }
    std::string getLocation() const { return location; }
    int getAvailableBeds() const { return availableBeds; }
    int getIcuBeds() const { return icuBeds; }
    std::string getFacilities() const { return facilities; }
    std::string getContact() const { return contact; }
    double getLat() const { return lat; }
    double getLng() const { return lng; }

    bool admitPatient(bool needsICU) {
        if (needsICU && icuBeds > 0) {
            icuBeds--;
            return true;
        }
        if (availableBeds > 0) {
            availableBeds--;
            return true;
        }
        return false;
    }

    void dischargePatient(bool wasICU) {
        if (wasICU) icuBeds++;
        else availableBeds++;
    }

    json toJson() const {
        return {
            {"id", id},
            {"name", name},
            {"location", location},
            {"availableBeds", availableBeds},
            {"icuBeds", icuBeds},
            {"facilities", facilities},
            {"contact", contact},
            {"lat", lat},
            {"lng", lng}
        };
    }
};