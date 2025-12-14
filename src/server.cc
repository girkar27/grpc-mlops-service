#include <iostream>
#include <memory>
#include <string>
#include <unordered_map>
#include <shared_mutex>
#include <mutex>

#include <grpcpp/grpcpp.h>
#include "feature_store.grpc.pb.h"

using grpc::Server;
using grpc::ServerBuilder;
using grpc::ServerContext;
using grpc::Status;
using featurestore::FeatureService;
using featurestore::GetFeatureRequest;
using featurestore::GetFeatureResponse;
using featurestore::PutFeatureRequest;
using featurestore::PutFeatureResponse;

// Implementation of the Feature Store Service
class FeatureServiceImpl final : public FeatureService::Service {
public:
    Status GetFeature(ServerContext* context, const GetFeatureRequest* request,
                      GetFeatureResponse* reply) override {

        std::shared_lock<std::shared_mutex> lock(store_mutex_);
        
        auto it = feature_store_.find(request->key());
        reply->set_key(request->key());
        
        if (it != feature_store_.end()) {
            reply->set_value(it->second);
            reply->set_found(true);
        } else {
            reply->set_found(false);
        }
        
        return Status::OK;
    }

    Status PutFeature(ServerContext* context, const PutFeatureRequest* request,
                      PutFeatureResponse* reply) override {
        // UNIQUE LOCK: Excludes all other readers and writers
        std::unique_lock<std::shared_mutex> lock(store_mutex_);
        
        feature_store_[request->key()] = request->value();
        
        reply->set_success(true);
        reply->set_message("Stored successfully");
    
        std::cout << "[Server] Updated feature: " << request->key() << std::endl;
        
        return Status::OK;
    }

private:
    // In-memory High Performance Store (Represents Redis/RocksDB)
    std::unordered_map<std::string, std::string> feature_store_;
    
    std::shared_mutex store_mutex_;
};

void RunServer(const std::string& port) {
    std::string server_address("0.0.0.0:" + port);
    FeatureServiceImpl service;

    ServerBuilder builder;
    builder.AddListeningPort(server_address, grpc::InsecureServerCredentials());
    builder.RegisterService(&service);
    
    std::unique_ptr<Server> server(builder.BuildAndStart());
    std::cout << "Feature Store Server listening on " << server_address << std::endl;
    server->Wait();
}

int main(int argc, char** argv) {
    std::string port = "50051";
    if (argc > 1) port = argv[1];
    RunServer(port);
    return 0;
}