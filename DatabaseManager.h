#pragma once
#include <string>
#include <vector>
#include <memory>
#include <iostream>
#include <stdexcept>
#include <mongocxx/client.hpp>
#include <mongocxx/instance.hpp>
#include <mongocxx/uri.hpp>
#include <mongocxx/exception/exception.hpp>
#include <bsoncxx/builder/stream/document.hpp>
#include <bsoncxx/json.hpp>
#include <nlohmann/json.hpp>
#include "../models/Emergency.h"
#include "../models/Resource.h"
#include "../models/Hospital.h"

using bsoncxx::builder::stream::document;
using bsoncxx::builder::stream::finalize;
using json = nlohmann::json;

class DatabaseManager {
private:
    mongocxx::instance inst;
    mongocxx::client client;
    mongocxx::database db;
    bool connected;

public:
    DatabaseManager(const std::string& uriStr = "mongodb://localhost:27017",
                    const std::string& dbName = "resqflow_db")
        : inst(), client(mongocxx::uri{uriStr}), connected(false) {
        try {
            db = client[dbName];
            auto admin = client["admin"];
            auto res = admin.run_command(document{} << "ping" << 1 << finalize);
            connected = true;
            std::cout << "[MongoDB] Connected successfully to '" << dbName << "' at " << uriStr << std::endl;
        } catch (const mongocxx::exception& e) {
            connected = false;
            std::cerr << "[MongoDB Error] Connection failed: " << e.what() << std::endl;
        }
    }

    ~DatabaseManager() {
        std::cout << "[MongoDB] DatabaseManager destroyed cleanly." << std::endl;
    }

    bool isConnected() const { return connected; }

    void upsertEmergency(const Emergency& e) {
        try {
            auto col = db["emergencies"];
            json j = e.toJson();
            auto filter = document{} << "id" << e.getId() << finalize;
            auto doc_val = bsoncxx::from_json(j.dump());

            mongocxx::options::update opts;
            opts.upsert(true);
            col.update_one(filter.view(), document{} << "$set" << doc_val.view() << finalize, opts);
        } catch (const mongocxx::exception& ex) {
            std::cerr << "[MongoDB upsertEmergency Error] " << ex.what() << std::endl;
        }
    }

    bool deleteEmergency(const std::string& id) {
        try {
            auto col = db["emergencies"];
            auto res = col.delete_one(document{} << "id" << id << finalize);
            return res && res->deleted_count() > 0;
        } catch (const mongocxx::exception& ex) {
            std::cerr << "[MongoDB deleteEmergency Error] " << ex.what() << std::endl;
            return false;
        }
    }

    std::vector<Emergency> loadEmergencies() {
        std::vector<Emergency> list;
        try {
            auto col = db["emergencies"];
            auto cursor = col.find({});
            int maxNum = 1000;
            for (auto&& doc : cursor) {
                std::string str = bsoncxx::to_json(doc);
                json j = json::parse(str);

                std::string id = j.value("id", "EMG-1001");
                if (id.rfind("EMG-", 0) == 0) {
                    try {
                        int n = std::stoi(id.substr(4));
                        if (n > maxNum) maxNum = n;
                    } catch (...) {}
                }

                Emergency em(
                    id,
                    j.value("type", "Medical Emergency"),
                    j.value("location", "Unknown"),
                    j.value("description", ""),
                    Emergency::stringToSeverity(j.value("severity", "Medium")),
                    j.value("status", "Active"),
                    j.value("lat", 19.0760),
                    j.value("lng", 72.8777),
                    j.value("assignedResourceId", "None"),
                    j.value("assignedHospitalId", "None"),
                    j.value("timestamp", Emergency::getCurrentTime())
                );
                list.push_back(em);
            }
            Emergency::syncCounter(maxNum);
        } catch (const std::exception& ex) {
            std::cerr << "[MongoDB loadEmergencies Error] " << ex.what() << std::endl;
        }
        return list;
    }

    void upsertResource(const Resource& r) {
        try {
            auto col = db["resources"];
            json j = r.toJson();
            auto filter = document{} << "id" << r.getId() << finalize;
            auto doc_val = bsoncxx::from_json(j.dump());

            mongocxx::options::update opts;
            opts.upsert(true);
            col.update_one(filter.view(), document{} << "$set" << doc_val.view() << finalize, opts);
        } catch (const mongocxx::exception& ex) {
            std::cerr << "[MongoDB upsertResource Error] " << ex.what() << std::endl;
        }
    }

    bool deleteResource(const std::string& id) {
        try {
            auto col = db["resources"];
            auto res = col.delete_one(document{} << "id" << id << finalize);
            return res && res->deleted_count() > 0;
        } catch (const mongocxx::exception& ex) {
            std::cerr << "[MongoDB deleteResource Error] " << ex.what() << std::endl;
            return false;
        }
    }

    std::vector<std::shared_ptr<Resource>> loadResources() {
        std::vector<std::shared_ptr<Resource>> list;
        try {
            auto col = db["resources"];
            auto cursor = col.find({});
            for (auto&& doc : cursor) {
                json j = json::parse(bsoncxx::to_json(doc));
                std::string id = j.value("id", "RES-01");
                std::string name = j.value("name", "Unit");
                std::string cat = j.value("category", "Ambulance");
                double lat = j.value("lat", 19.0760);
                double lng = j.value("lng", 72.8777);
                bool avail = j.value("available", true);
                std::string incId = j.value("assignedIncidentId", "None");
                int missions = j.value("missionsCompleted", 0);

                if (cat == "RescueTeam") {
                    list.push_back(std::make_shared<RescueTeam>(id, name, lat, lng, 8, avail, incId, missions));
                } else if (cat == "FireTruck") {
                    list.push_back(std::make_shared<FireTruck>(id, name, lat, lng, avail, incId, missions));
                } else {
                    list.push_back(std::make_shared<Ambulance>(id, name, lat, lng, true, avail, incId, missions));
                }
            }
        } catch (const std::exception& ex) {
            std::cerr << "[MongoDB loadResources Error] " << ex.what() << std::endl;
        }
        return list;
    }

    void upsertHospital(const Hospital& h) {
        try {
            auto col = db["hospitals"];
            json j = h.toJson();
            auto filter = document{} << "id" << h.getId() << finalize;
            auto doc_val = bsoncxx::from_json(j.dump());

            mongocxx::options::update opts;
            opts.upsert(true);
            col.update_one(filter.view(), document{} << "$set" << doc_val.view() << finalize, opts);
        } catch (const mongocxx::exception& ex) {
            std::cerr << "[MongoDB upsertHospital Error] " << ex.what() << std::endl;
        }
    }

    std::vector<Hospital> loadHospitals() {
        std::vector<Hospital> list;
        try {
            auto col = db["hospitals"];
            auto cursor = col.find({});
            for (auto&& doc : cursor) {
                json j = json::parse(bsoncxx::to_json(doc));
                list.emplace_back(
                    j.value("id", "HOSP-01"),
                    j.value("name", "City Hospital"),
                    j.value("location", "Mumbai"),
                    j.value("availableBeds", 20),
                    j.value("icuBeds", 5),
                    j.value("facilities", "24x7 Trauma & ICU"),
                    j.value("contact", "108"),
                    j.value("lat", 19.0760),
                    j.value("lng", 72.8777)
                );
            }
        } catch (const std::exception& ex) {
            std::cerr << "[MongoDB loadHospitals Error] " << ex.what() << std::endl;
        }
        return list;
    }

    void logAllocation(const json& logDoc) {
        try {
            auto col = db["allocations"];
            auto doc_val = bsoncxx::from_json(logDoc.dump());
            col.insert_one(doc_val.view());
        } catch (const mongocxx::exception& ex) {
            std::cerr << "[MongoDB logAllocation Error] " << ex.what() << std::endl;
        }
    }
};