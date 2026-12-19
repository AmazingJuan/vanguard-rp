cmake_minimum_required(VERSION 3.24)
project(omp_rp_core LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Pure domain & core library (testable without open.mp server)
add_library(rp_domain INTERFACE)
target_include_directories(rp_domain INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Optional: build open.mp native component when OMP_SDK_DIR is set
set(OMP_SDK_DIR "" CACHE PATH "Path to open.mp-sdk")
if(OMP_SDK_DIR)
    find_package(gRPC CONFIG REQUIRED)
    find_package(Protobuf CONFIG REQUIRED)
    find_package(EnTT CONFIG REQUIRED)
    find_package(spdlog CONFIG REQUIRED)

    add_library(omp_rp_component SHARED
        src/main.cpp
    )
    target_link_libraries(omp_rp_component PRIVATE
        rp_domain
        EnTT::EnTT
        spdlog::spdlog
        gRPC::grpc++
        protobuf::libprotobuf
    )
    target_include_directories(omp_rp_component PRIVATE
        ${OMP_SDK_DIR}/include
    )
endif()

# Unit tests
option(BUILD_TESTS "Build domain unit tests" ON)
if(BUILD_TESTS)
    enable_testing()
    find_package(GTest CONFIG QUIET)
    if(GTest_FOUND)
        add_executable(rp_tests tests/session_and_chat_test.cpp)
        target_link_libraries(rp_tests PRIVATE rp_domain GTest::gtest_main)
        include(GoogleTest)
        gtest_discover_tests(rp_tests)
    endif()
endif()
