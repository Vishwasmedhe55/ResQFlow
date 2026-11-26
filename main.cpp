#include <iostream>
#include <fstream>
#include <vector>
#include <queue>
#include <memory>
#include <mutex>
#include <algorithm>
#include <httplib.h>
#include <nlohmann/json.hpp>

#include "models/Emergency.h"
#include "models/Resource.h"
#include "models/Hospital.h"
#include "managers/Repository.h"
#include "managers/ResourceAllocator.h"
#include "database/DatabaseManager.h"

using json = nlohmann::json;

class AuditLogger {
private:
    std::string filePath;
public:
    explicit AuditLogger(const std::string& path = "logs/audit_trail.log") : filePath(path) {}

    void writeLine(const std::string& line) {
        std::ofstream out(filePath, std::ios::app);
        if (out.is_open()) {
            out << line << "\n";
            out.close();
        }
    }
};

void setCorsHeaders(httplib::Response& res) {
    res.set_header("Access-Control-Allow-Origin", "*");
    res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
    res.set_header("Access-Control-Allow-Headers", "Content-Type");
}

int main() {
    std::cout << "==============================================\n";
    std::cout << "  ResQFlow C++ Backend Server Starting...\n";
    std::cout << "==============================================\n";

    DatabaseManager db("mongodb://localhost:27017", "resqflow_db");
    AuditLogger logger("logs/audit_trail.log");
    ResourceAllocator allocator;
    std::mutex stateMutex;

    Repository<Emergency> emergencyRepo;
    std::vector<std::shared_ptr<Resource>> resources;
    std::vector<Hospital> hospitals;
    std::queue<std::string> alertQueue;
    std::priority_queue<Emergency> triageQueue;

    for (const auto& e : db.loadEmergencies()) {
        emergencyRepo.add(e.getId(), e);
        if (e.getStatus() != "Resolved") {
            triageQueue.push(e);
        }
    }
    resources = db.loadResources();
    hospitals = db.loadHospitals();

    if (resources.empty()) {
        resources.push_back(std::make_shared<Ambulance>("AMB-01", "LifeLine ALS Ambulance #1", 19.0760, 72.8777, true));
        resources.push_back(std::make_shared<Ambulance>("AMB-02", "RapidCare ICU Van #2", 19.1136, 72.8697, true));
        resources.push_back(std::make_shared<RescueTeam>("RSC-01", "Alpha Urban Rescue Squad", 19.0330, 73.0297, 10));
        resources.push_back(std::make_shared<RescueTeam>("RSC-02", "Bravo Disaster Response Team", 19.2183, 72.9781, 8));
        resources.push_back(std::make_shared<FireTruck>("FIR-01", "Metro Heavy Fire Tender #1", 19.0728, 72.8826));
        for (const auto& r : resources) db.upsertResource(*r);
    }

    if (hospitals.empty()) {
        hospitals.emplace_back("HOSP-01", "KEM Trauma & Specialty Hospital", "Parel, Mumbai", 45, 12, "24x7 Trauma, ICU, Burn Ward", "022-24107000", 19.0010, 72.8417);
        hospitals.emplace_back("HOSP-02", "Fortis Emergency & Critical Care", "Mulund / Thane Belt", 30, 8, "Cardiac ICU, Emergency Surgery", "022-67994444", 19.1726, 72.9425);
        hospitals.emplace_back("HOSP-03", "MGM Super Specialty Center", "Vashi, Navi Mumbai", 38, 10, "Trauma Center, ICU, Orthopedics", "022-61526666", 19.0771, 72.9986);
        for (const auto& h : hospitals) db.upsertHospital(h);
    }

    httplib::Server svr;

    svr.Options(R"(.*)", [](const httplib::Request&, httplib::Response& res) {
        setCorsHeaders(res);
        res.status = 204;
    });

    svr.Get("/api/health", [&](const httplib::Request&, httplib::Response& res) {
        setCorsHeaders(res);
        json out = {
            {"status", "ok"},
            {"mongodbConnected", db.isConnected()},
            {"emergenciesCount", emergencyRepo.count()},
            {"resourcesCount", resources.size()},
            {"hospitalsCount", hospitals.size()}
        };
        res.set_content(out.dump(2), "application/json");
    });

    svr.Get("/api/state", [&](const httplib::Request&, httplib::Response& res) {
        setCorsHeaders(res);
        std::lock_guard<std::mutex> lock(stateMutex);

        json emArr = json::array();
        for (const auto& e : emergencyRepo.getAll()) emArr.push_back(e.toJson());

        json resArr = json::array();
        for (const auto& r : resources) resArr.push_back(r->toJson());

        json hospArr = json::array();
        for (const auto& h : hospitals) hospArr.push_back(h.toJson());

        json alertArr = json::array();
        std::queue<std::string> tempAlerts = alertQueue;
        while (!tempAlerts.empty()) {
            alertArr.push_back(tempAlerts.front());
            tempAlerts.pop();
        }

        json out = {
            {"emergencies", emArr},
            {"resources", resArr},
            {"hospitals", hospArr},
            {"alerts", alertArr}
        };
        res.set_content(out.dump(), "application/json");
    });

    svr.Post("/api/emergencies", [&](const httplib::Request& req, httplib::Response& res) {
        setCorsHeaders(res);
        try {
            json body = json::parse(req.body);
            std::string type = body.value("type", "Medical Emergency");
            std::string location = body.value("location", "Mumbai");
            std::string desc = body.value("description", "Emergency reported");
            Severity sev = Emergency::stringToSeverity(body.value("severity", "High"));
            double lat = body.value("lat", 19.0760);
            double lng = body.value("lng", 72.8777);
            bool autoAllocate = body.value("autoAllocate", true);

            std::lock_guard<std::mutex> lock(stateMutex);
            Emergency em(type, location, desc, sev, lat, lng);
            AllocationResult allocRes;

            if (autoAllocate) {
                allocRes = allocator.allocate(em, resources, hospitals);
            }

            emergencyRepo.add(em.getId(), em);
            triageQueue.push(em);
            db.upsertEmergency(em);

            for (const auto& r : resources) db.upsertResource(*r);
            for (const auto& h : hospitals) db.upsertHospital(h);

            std::ostringstream logStream;
            logStream << em;
            if (autoAllocate) logStream << " | " << allocRes.explanation;
            logger.writeLine(logStream.str());

            std::string alertMsg = "[" + Emergency::severityToString(sev) + "] " + em.getId() +
                                   " (" + type + ") at " + location;
            if (allocRes.success) alertMsg += " -> Assigned " + allocRes.resourceName;
            alertQueue.push(alertMsg);

            json allocJson = {
                {"success", allocRes.success},
                {"resourceId", allocRes.resourceId},
                {"resourceName", allocRes.resourceName},
                {"hospitalId", allocRes.hospitalId},
                {"hospitalName", allocRes.hospitalName},
                {"distanceKm", allocRes.distanceKm},
                {"explanation", allocRes.explanation}
            };

            if (allocRes.success) {
                db.logAllocation({
                    {"emergencyId", em.getId()},
                    {"resourceId", allocRes.resourceId},
                    {"hospitalId", allocRes.hospitalId},
                    {"explanation", allocRes.explanation},
                    {"timestamp", Emergency::getCurrentTime()}
                });
            }

            json out = {
                {"emergency", em.toJson()},
                {"allocation", allocJson}
            };
            res.status = 201;
            res.set_content(out.dump(), "application/json");
        } catch (const std::exception& ex) {
            res.status = 400;
            res.set_content(json({{"error", ex.what()}}).dump(), "application/json");
        }
    });

    svr.Put(R"(/api/emergencies/([A-Za-z0-9\-]+))", [&](const httplib::Request& req, httplib::Response& res) {
        setCorsHeaders(res);
        std::string id = req.matches[1];
        try {
            json body = json::parse(req.body);
            std::string newStatus = body.value("status", "Active");

            std::lock_guard<std::mutex> lock(stateMutex);
            if (!emergencyRepo.exists(id)) {
                res.status = 404;
                res.set_content(json({{"error", "Emergency not found"}}).dump(), "application/json");
                return;
            }

            Emergency& em = emergencyRepo.get(id);
            em.setStatus(newStatus);

            if (newStatus == "Resolved") {
                std::string assignedResId = em.getAssignedResourceId();
                for (auto& r : resources) {
                    if (r->getId() == assignedResId || r->getAssignedIncidentId() == id) {
                        r->release();
                        db.upsertResource(*r);
                    }
                }
                em.setAssignedResource("None");
                alertQueue.push("[RESOLVED] Incident " + id + " resolved; resources released.");
            } else {
                alertQueue.push("[STATUS] Incident " + id + " updated to " + newStatus);
            }

            db.upsertEmergency(em);
            logger.writeLine("Status update -> " + id + " : " + newStatus);

            res.set_content(json({{"emergency", em.toJson()}}).dump(), "application/json");
        } catch (const std::exception& ex) {
            res.status = 400;
            res.set_content(json({{"error", ex.what()}}).dump(), "application/json");
        }
    });

    svr.Delete(R"(/api/emergencies/([A-Za-z0-9\-]+))", [&](const httplib::Request& req, httplib::Response& res) {
        setCorsHeaders(res);
        std::string id = req.matches[1];
        std::lock_guard<std::mutex> lock(stateMutex);

        if (emergencyRepo.exists(id)) {
            for (auto& r : resources) {
                if (r->getAssignedIncidentId() == id) {
                    r->release();
                    db.upsertResource(*r);
                }
            }
            emergencyRepo.remove(id);
        }
        db.deleteEmergency(id);
        res.set_content(json({{"deleted", id}}).dump(), "application/json");
    });

    svr.Post("/api/resources", [&](const httplib::Request& req, httplib::Response& res) {
        setCorsHeaders(res);
        try {
            json body = json::parse(req.body);
            std::string id = body.value("id", "RES-" + std::to_string(resources.size() + 10));
            std::string name = body.value("name", "Response Unit");
            std::string cat = body.value("category", "Ambulance");
            double lat = body.value("lat", 19.0760);
            double lng = body.value("lng", 72.8777);

            std::lock_guard<std::mutex> lock(stateMutex);
            std::shared_ptr<Resource> newRes;
            if (cat == "RescueTeam") newRes = std::make_shared<RescueTeam>(id, name, lat, lng, 8);
            else if (cat == "FireTruck") newRes = std::make_shared<FireTruck>(id, name, lat, lng);
            else newRes = std::make_shared<Ambulance>(id, name, lat, lng, true);

            resources.push_back(newRes);
            db.upsertResource(*newRes);
            res.status = 201;
            res.set_content(json({{"resource", newRes->toJson()}}).dump(), "application/json");
        } catch (const std::exception& ex) {
            res.status = 400;
            res.set_content(json({{"error", ex.what()}}).dump(), "application/json");
        }
    });

    svr.Delete(R"(/api/resources/([A-Za-z0-9\-]+))", [&](const httplib::Request& req, httplib::Response& res) {
        setCorsHeaders(res);
        std::string id = req.matches[1];
        std::lock_guard<std::mutex> lock(stateMutex);
        resources.erase(
            std::remove_if(resources.begin(), resources.end(),
                           [&](const std::shared_ptr<Resource>& r) { return r->getId() == id; }),
            resources.end()
        );
        db.deleteResource(id);
        res.set_content(json({{"deleted", id}}).dump(), "application/json");
    });

    std::cout << "Listening on http://localhost:8080\n";
    svr.listen("0.0.0.0", 8080);
    return 0;
}