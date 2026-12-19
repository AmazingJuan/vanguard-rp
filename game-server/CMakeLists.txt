cmake_minimum_required(VERSION 3.19)
project(omp_rp_core LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Pure domain & core library (testable without open.mp server)
add_library(rp_domain INTERFACE)
target_include_directories(rp_domain INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# The open.mp component needs the SDK submodule, gRPC and a 32-bit toolchain:
# see game-server/docker/Dockerfile.
option(BUILD_COMPONENT "Build the open.mp component" OFF)
if(BUILD_COMPONENT)
    set(PROTO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../proto CACHE PATH "Shared .proto files")
    set(PROTO_OUT ${CMAKE_CURRENT_BINARY_DIR}/proto)
    file(MAKE_DIRECTORY ${PROTO_OUT})
    find_program(PROTOC protoc REQUIRED)
    find_program(GRPC_CPP_PLUGIN grpc_cpp_plugin REQUIRED)

    # Every .proto is picked up on its own: adding a service needs no changes here.
    file(GLOB_RECURSE PROTO_FILES CONFIGURE_DEPENDS ${PROTO_DIR}/*.proto)
    set(PROTO_SOURCES)
    foreach(proto ${PROTO_FILES})
        file(RELATIVE_PATH name ${PROTO_DIR} ${proto})
        string(REGEX REPLACE "\\.proto$" "" base ${name})
        set(outputs ${PROTO_OUT}/${base}.pb.cc ${PROTO_OUT}/${base}.grpc.pb.cc
                    ${PROTO_OUT}/${base}.pb.h ${PROTO_OUT}/${base}.grpc.pb.h)
        add_custom_command(
            OUTPUT ${outputs}
            COMMAND ${PROTOC} -I${PROTO_DIR} --cpp_out=${PROTO_OUT} --grpc_out=${PROTO_OUT}
                    --plugin=protoc-gen-grpc=${GRPC_CPP_PLUGIN} ${name}
            DEPENDS ${PROTO_FILES})
        list(APPEND PROTO_SOURCES ${outputs})
    endforeach()

    add_subdirectory(sdk)
    include(cmake/sdk_headers.cmake)

    # What protoc writes only changes with the .proto files.
    add_library(rp_proto OBJECT ${PROTO_SOURCES})
    set_target_properties(rp_proto PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(rp_proto PUBLIC ${PROTO_OUT})

    # One .cpp per feature: touching one compiles that one.
    file(GLOB_RECURSE COMPONENT_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
    add_library(omp_rp_component SHARED ${COMPONENT_SOURCES})
    set_target_properties(omp_rp_component PROPERTIES PREFIX "")
    target_link_libraries(omp_rp_component PRIVATE rp_domain rp_proto OMP-SDK grpc++ protobuf pthread)
endif()

# Unit tests
option(BUILD_TESTS "Build domain unit tests" ON)
if(BUILD_TESTS)
    enable_testing()
    find_package(GTest CONFIG QUIET)
    if(NOT GTest_FOUND)
        find_package(GTest QUIET)
    endif()
    if(GTest_FOUND)
        find_package(Threads REQUIRED)
        file(GLOB TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*_test.cpp)
        add_executable(rp_tests ${TEST_SOURCES})
        target_link_libraries(rp_tests PRIVATE rp_domain GTest::gtest_main Threads::Threads)
        include(GoogleTest)
        gtest_discover_tests(rp_tests)
    endif()
endif()
