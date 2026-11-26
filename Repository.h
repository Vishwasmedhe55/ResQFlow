#pragma once
#include <map>
#include <vector>
#include <string>
#include <stdexcept>

template <typename T>
class Repository {
private:
    std::map<std::string, T> store;

public:
    void add(const std::string& id, const T& item) {
        store[id] = item;
    }

    bool exists(const std::string& id) const {
        return store.find(id) != store.end();
    }

    T& get(const std::string& id) {
        auto it = store.find(id);
        if (it == store.end()) {
            throw std::out_of_range("Item not found with ID: " + id);
        }
        return it->second;
    }

    const T& get(const std::string& id) const {
        auto it = store.find(id);
        if (it == store.end()) {
            throw std::out_of_range("Item not found with ID: " + id);
        }
        return it->second;
    }

    bool remove(const std::string& id) {
        return store.erase(id) > 0;
    }

    std::vector<T> getAll() const {
        std::vector<T> result;
        result.reserve(store.size());
        for (const auto& pair : store) {
            result.push_back(pair.second);
        }
        return result;
    }

    size_t count() const {
        return store.size();
    }

    void clear() {
        store.clear();
    }
};