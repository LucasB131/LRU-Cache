cmake_minimum_required(VERSION 3.14)
project(concurrent_lru_cache CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)

include_directories(include)

# ---- Benchmark executable ----
add_executable(benchmark benchmark/benchmark.cpp)
target_link_libraries(benchmark PRIVATE Threads::Threads)

# ---- Tests (GoogleTest) ----
option(BUILD_TESTS "Build unit tests" ON)
if(BUILD_TESTS)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
    )
    # Prevent overriding the parent project's compiler/linker settings on Windows
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    enable_testing()
    add_executable(lru_cache_tests tests/lru_cache_tests.cpp)
    target_link_libraries(lru_cache_tests PRIVATE gtest gtest_main Threads::Threads)

    include(GoogleTest)
    gtest_discover_tests(lru_cache_tests)
endif()
