#pragma once
#include <vector>
#include <memory>
#include <string>
#include <cmath>
#include <sstream>
#include <iomanip>
#include <limits>
#include "../models/Emergency.h"
#include "../models/Resource.h"
#include "../models/Hospital.h"

struct AllocationResult {
    bool success = false;
    std::string resourceId = "None";
    std::string resourceName = "None";
    std::string hospitalId = "None";
    std::string hospitalName = "None";
    double distanceKm = 0.0;
    double hospitalDistanceKm = 0.0;
    std::string explanation;
};

class ResourceAllocator {
public:
    static double calculateDistanceKm(double lat1, double lng1, double lat2, double lng2) {
        const double R = 6371.0;
        const double PI = 3.14159265358979323846;
        double dLat = (lat2 - lat1) * PI / 180.0;
        double dLng = (lng2 - lng1) * PI / 180.0;
        double a = std::sin(dLat / 2.0) * std::sin(dLat / 2.0) +
                   std::cos(lat1 * PI / 180.0) * std::cos(lat2 * PI / 180.0) *
                   std::sin(dLng / 2.0) * std::sin(dLng / 2.0);
        double c = 2.0 * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));
        return R * c;
    }

    AllocationResult allocate(
        Emergency& emergency,
        std::vector<std::shared_ptr<Resource>>& resources,
        std::vector<Hospital>& hospitals
    ) {
        AllocationResult res;
        std::shared_ptr<Resource> bestResource = nullptr;
        double bestScore = -std::numeric_limits<double>::infinity();
        double bestDist = 0.0;

        for (auto& r : resources) {
            if (!r->isAvailable() || r->getAssignedIncidentId() != "None") {
                continue;
            }

            double dist = calculateDistanceKm(emergency.getLat(), emergency.getLng(), r->getLat(), r->getLng());
            int suitability = r->getSuitabilityBonus(emergency.getType());
            double severityWeight = emergency.getSeverityScore() * 15.0;
            double score = suitability + severityWeight - (dist * 4.5);

            if (score > bestScore) {
                bestScore = score;
                bestResource = r;
                bestDist = dist;
            }
        }

        if (!bestResource) {
            res.success = false;
            res.explanation = "No available resource found for incident " + emergency.getId() +
                              " (" + emergency.getType() + ", Severity: " +
                              Emergency::severityToString(emergency.getSeverity()) + "). Queued in high-priority buffer.";
            return res;
        }

        bestResource->deploy(emergency.getId());
        emergency.setAssignedResource(bestResource->getId());
        emergency.setStatus("Assigned");

        res.success = true;
        res.resourceId = bestResource->getId();
        res.resourceName = bestResource->getName();
        res.distanceKm = bestDist;

        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2);
        oss << "Allocated [" << bestResource->getName() << " (" << bestResource->getId() << ")] "
            << "for " << Emergency::severityToString(emergency.getSeverity()) << " " << emergency.getType()
            << " at " << emergency.getLocation() << " (Distance: " << bestDist << " km, "
            << bestResource->getSpecialization() << ").";

        if (emergency.getType() == "Medical Emergency" || emergency.getType() == "Road Accident" ||
            emergency.getSeverity() == Severity::CRITICAL) {
            bool needsICU = (emergency.getSeverity() == Severity::CRITICAL);
            Hospital* bestHosp = nullptr;
            double bestHospScore = -std::numeric_limits<double>::infinity();
            double bestHospDist = 0.0;

            for (auto& h : hospitals) {
                bool hasCap = needsICU ? (h.getIcuBeds() > 0) : (h.getAvailableBeds() > 0);
                if (!hasCap) continue;

                double hDist = calculateDistanceKm(emergency.getLat(), emergency.getLng(), h.getLat(), h.getLng());
                int bedBonus = needsICU ? (h.getIcuBeds() * 5) : (h.getAvailableBeds() * 2);
                double hScore = bedBonus - (hDist * 4.0);

                if (hScore > bestHospScore) {
                    bestHospScore = hScore;
                    bestHosp = &h;
                    bestHospDist = hDist;
                }
            }

            if (bestHosp && bestHosp->admitPatient(needsICU)) {
                emergency.setAssignedHospital(bestHosp->getId());
                res.hospitalId = bestHosp->getId();
                res.hospitalName = bestHosp->getName();
                res.hospitalDistanceKm = bestHospDist;
                oss << " Routed to " << bestHosp->getName() << " (" << bestHospDist << " km away, "
                    << (needsICU ? "ICU Bed reserved" : "General Bed reserved") << ").";
            }
        }

        res.explanation = oss.str();
        return res;
    }

    AllocationResult allocate(
        Emergency& emergency,
        std::vector<std::shared_ptr<Resource>>& resources,
        const std::string& manualResourceId
    ) {
        AllocationResult res;
        for (auto& r : resources) {
            if (r->getId() == manualResourceId) {
                if (!r->isAvailable()) {
                    res.success = false;
                    res.explanation = "Manual assignment failed: Resource " + r->getName() +
                                      " is currently assigned to incident " + r->getAssignedIncidentId() + ".";
                    return res;
                }
                double dist = calculateDistanceKm(emergency.getLat(), emergency.getLng(), r->getLat(), r->getLng());
                r->deploy(emergency.getId());
                emergency.setAssignedResource(r->getId());
                emergency.setStatus("Assigned");

                std::ostringstream oss;
                oss << std::fixed << std::setprecision(2);
                oss << "Manual override: Assigned [" << r->getName() << " (" << r->getId() << ")] "
                    << "to incident " << emergency.getId() << " (" << dist << " km away).";

                res.success = true;
                res.resourceId = r->getId();
                res.resourceName = r->getName();
                res.distanceKm = dist;
                res.explanation = oss.str();
                return res;
            }
        }
        res.success = false;
        res.explanation = "Resource ID not found: " + manualResourceId;
        return res;
    }
};