#ifndef CONSISTENT_HASH_H
#define CONSISTENT_HASH_H

#include <string>
#include <map>
#include <vector>
#include <functional>

class ConsistentHashRouter {
public:
    void AddNode(const std::string& node_address) {
        size_t hash = std::hash<std::string>{}(node_address);
        ring_[hash] = node_address;
    }

    std::string GetNode(const std::string& key) {
        if (ring_.empty()) return "";
        
        size_t hash = std::hash<std::string>{}(key);
        
        auto it = ring_.lower_bound(hash);
        
        
        if (it == ring_.end()) {
            it = ring_.begin();
        }
        
        return it->second;
    }

private:
    std::map<size_t, std::string> ring_;
};

#endif