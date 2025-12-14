cmake_minimum_required(VERSION 3.15)
project(DistributedFeatureStore)

set(CMAKE_CXX_STANDARD 17)

# Find Protobuf and gRPC via CMake
find_package(Protobuf REQUIRED)
find_package(gRPC CONFIG REQUIRED)

# Proto file generation
set(PROTO_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/protos")
set(PROTO_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY ${PROTO_BINARY_DIR})

# Helper to generate proto sources
get_filename_component(fs_proto "${PROTO_SRC_DIR}/feature_store.proto" ABSOLUTE)
get_filename_component(fs_proto_path "${fs_proto}" PATH)

# Generate Sources
set(fs_proto_srcs "${PROTO_BINARY_DIR}/feature_store.pb.cc" "${PROTO_BINARY_DIR}/feature_store.grpc.pb.cc")
set(fs_proto_hdrs "${PROTO_BINARY_DIR}/feature_store.pb.h" "${PROTO_BINARY_DIR}/feature_store.grpc.pb.h")

add_custom_command(
      OUTPUT ${fs_proto_srcs} ${fs_proto_hdrs}
      COMMAND $<TARGET_FILE:protobuf::protoc>
      ARGS --grpc_out "${PROTO_BINARY_DIR}"
           --cpp_out "${PROTO_BINARY_DIR}"
           -I "${fs_proto_path}"
           --plugin=protoc-gen-grpc=$<TARGET_FILE:gRPC::grpc_cpp_plugin>
           "${fs_proto}"
      DEPENDS "${fs_proto}")

# mark generated files so CMake treats them correctly
set_source_files_properties(${fs_proto_srcs} ${fs_proto_hdrs} PROPERTIES GENERATED TRUE)

# Build Server
add_executable(fs_server src/server.cc ${fs_proto_srcs})
target_include_directories(fs_server PRIVATE "${PROTO_BINARY_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(fs_server PRIVATE gRPC::grpc++_reflection gRPC::grpc++ protobuf::libprotobuf)

# Build Client
add_executable(fs_client src/client.cc ${fs_proto_srcs})
target_include_directories(fs_client PRIVATE "${PROTO_BINARY_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(fs_client PRIVATE gRPC::grpc++ protobuf::libprotobuf)