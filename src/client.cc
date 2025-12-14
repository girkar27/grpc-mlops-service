#include <iostream>
#include <memory>
#include <string>
#include <vector>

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
            std::cerr << status.error_code() << ": " << status.error_message() << std::endl;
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
            if (reply.found()) {
                return reply.value();
            } else {
                return "NOT_FOUND";
            }
        } else {
            std::cerr << status.error_code() << ": " << status.error_message() << std::endl;
            return "RPC Failed";
        }
    }

private:
    std::unique_ptr<FeatureService::Stub> stub_;
};

int main(int argc, char** argv) {
    ConsistentHashRouter router;
    
    std::vector<std::string> nodes = {"localhost:50051", "localhost:50052"};
    for (const auto& node : nodes) {
        router.AddNode(node);
        std::cout << "[Client] Added node to ring: " << node << std::endl;
    }

    // 2. Initialize connection pool (Map of Address -> Client Stub)
    std::map<std::string, std::shared_ptr<FeatureStoreClient>> clients;
    for (const auto& node : nodes) {
        auto channel = grpc::CreateChannel(node, grpc::InsecureChannelCredentials());
        clients[node] = std::make_shared<FeatureStoreClient>(channel);
    }

    // 3. Simulate Operations
    std::vector<std::pair<std::string, std::string>> data = {
        {"user:101:avg_clicks", "0.45"},
        {"user:102:avg_clicks", "0.88"},
        {"user:103:avg_clicks", "0.12"},
        {"item:55:popularity", "999"}
    };

    std::cout << "\n--- Writing Data (Partitioned) ---" << std::endl;
    for (const auto& kv : data) {

        std::string target_node = router.GetNode(kv.first);
        
        std::cout << "Key '" << kv.first << "' -> Hashed to Node: " << target_node << std::endl;
        
        clients[target_node]->PutFeature(kv.first, kv.second);
    }

    std::cout << "\n--- Reading Data (Real-time serving) ---" << std::endl;
    for (const auto& kv : data) {
        std::string target_node = router.GetNode(kv.first);
        std::string value = clients[target_node]->GetFeature(kv.first);
        std::cout << "Get '" << kv.first << "' from " << target_node << ": " << value << std::endl;
    }

    return 0;
}