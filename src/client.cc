#include <iostream>
#include <fstream>
#include <sstream>
#include <memory>
#include <string>
#include <vector>
#include <map>
#include <grpcpp/grpcpp.h>
#include "feature_store.grpc.pb.h"
#include "consistent_hash.h"

using grpc::Channel;
using grpc::ClientContext;
using grpc::Status;
using featurestore::FeatureService;
using featurestore::GetFeatureRequest;
using featurestore::GetFeatureResponse;
using featurestore::PutFeatureRequest;
using featurestore::PutFeatureResponse;

// ---------------------------------------------------------
// 1. gRPC Client Wrapper
// ---------------------------------------------------------
class FeatureStoreClient {
public:
    FeatureStoreClient(std::shared_ptr<Channel> channel)
        : stub_(FeatureService::NewStub(channel)) {}

    std::string PutFeature(const std::string& key, const std::string& value) {
        PutFeatureRequest request;
        request.set_key(key);
        request.set_value(value);

        PutFeatureResponse reply;
        ClientContext context;

        Status status = stub_->PutFeature(&context, request, &reply);

        if (status.ok()) {
            return reply.message();
        } else {
            std::cerr << "RPC Error: " << status.error_message() << std::endl;
            return "RPC Failed";
        }
    }

    std::string GetFeature(const std::string& key) {
        GetFeatureRequest request;
        request.set_key(key);

        GetFeatureResponse reply;
        ClientContext context;

        Status status = stub_->GetFeature(&context, request, &reply);

        if (status.ok()) {
            return reply.found() ? reply.value() : "NOT_FOUND";
        } else {
            return "RPC Failed";
        }
    }

private:
    std::unique_ptr<FeatureService::Stub> stub_;
};

// ---------------------------------------------------------
// 2. Helper Functions
// ---------------------------------------------------------

// Step A: Load server addresses from a configuration file
std::vector<std::string> LoadConfig(const std::string& filename) {
    std::vector<std::string> nodes;
    std::ifstream file(filename);
    std::string line;
    
    if (!file.is_open()) {
        std::cerr << "Error: Could not open config file " << filename << std::endl;
        exit(1);
    }

    while (std::getline(file, line)) {
        if (!line.empty() && line[0] != '#') { 
            nodes.push_back(line);
        }
    }
    return nodes;
}

// Step B: Initialize the consistent hash ring and gRPC connection pool
void InitializeCluster(const std::vector<std::string>& nodes,
                       ConsistentHashRouter& router,
                       std::map<std::string, std::shared_ptr<FeatureStoreClient>>& clients) {
    
    std::cout << "--- Initializing Cluster ---" << std::endl;
    for (const auto& node : nodes) {
        // 1. Add to Hash Ring
        router.AddNode(node); //

        // 2. Create gRPC Stub
        auto channel = grpc::CreateChannel(node, grpc::InsecureChannelCredentials());
        clients[node] = std::make_shared<FeatureStoreClient>(channel); //
        
        std::cout << "[Cluster] Node added: " << node << std::endl;
    }
}

// Step C: Read data file and distribute writes across the cluster
std::vector<std::string> IngestData(const std::string& data_file,
                                    ConsistentHashRouter& router,
                                    std::map<std::string, std::shared_ptr<FeatureStoreClient>>& clients) {
    
    std::cout << "\n--- Ingesting Data from " << data_file << " ---" << std::endl;
    std::vector<std::string> processed_keys;
    std::ifstream feature_stream(data_file);

    if (!feature_stream.is_open()) {
        std::cerr << "Error: Could not open data file." << std::endl;
        return processed_keys;
    }

    std::string line;
    while (std::getline(feature_stream, line)) {
        if (line.empty() || line[0] == '#') continue;

        std::stringstream ss(line);
        std::string key, value;
        
        ss >> key;
        std::getline(ss, value); // Reads rest of line
        if (!value.empty() && value[0] == ' ') value.erase(0, 1); e

        // Core Logic: Hash Key -> Get Node -> Get Client -> RPC
        std::string target_node = router.GetNode(key);
        clients[target_node]->PutFeature(key, value); 
        
        processed_keys.push_back(key);
        std::cout << "Write: " << key << " -> " << target_node << std::endl;
    }
    return processed_keys;
}

// Step D: Verify data retrieval to ensure consistency
void VerifyData(const std::vector<std::string>& keys,
                ConsistentHashRouter& router,
                std::map<std::string, std::shared_ptr<FeatureStoreClient>>& clients) {
    
    std::cout << "\n--- Verifying Data Integrity ---" << std::endl;
    int success_count = 0;

    for (const auto& key : keys) {
        std::string target_node = router.GetNode(key);
        std::string value = clients[target_node]->GetFeature(key); //

        if (value != "NOT_FOUND" && value != "RPC Failed") {
            success_count++;
        } else {
            std::cerr << "Failed to retrieve key: " << key << std::endl;
        }
    }
    std::cout << "Verification Complete: " << success_count << "/" << keys.size() << " keys retrieved successfully." << std::endl;
}

// ---------------------------------------------------------
// 3. Main Execution
// ---------------------------------------------------------
int main(int argc, char** argv) {
    // Files
    std::string config_file = (argc > 1) ? argv[1] : "config.nodes";
    std::string data_file   = (argc > 2) ? argv[2] : "ecommerce_features.csv";

    // Core Structures
    ConsistentHashRouter router;
    std::map<std::string, std::shared_ptr<FeatureStoreClient>> clients;

    // Execution Pipeline
    std::vector<std::string> nodes = LoadConfig(config_file);
    
    InitializeCluster(nodes, router, clients);
    
    std::vector<std::string> keys = IngestData(data_file, router, clients);
    
    VerifyData(keys, router, clients);

    return 0;
} 