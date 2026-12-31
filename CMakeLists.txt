# To run: 
# cmake -B build-debug -DCMAKE_BUILD_TYPE=Debug && cmake --build build-debug
# cmake -B build-release -DCMAKE_BUILD_TYPE=Release && cmake --build build-release
cmake_minimum_required(VERSION 3.16)
set(CMAKE_CXX_COMPILER clang++)
project(lpx LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(BUILD_TESTING OFF CACHE BOOL "" FORCE)

include(FetchContent)

FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/4267679b6887f349f17b01ccd70c9e3483689b25.zip
)
FetchContent_MakeAvailable(googletest)

FetchContent_Declare(
  benchmark
  URL https://github.com/google/benchmark/archive/refs/tags/v1.10.0.zip
)
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(benchmark)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/*.cpp")
file(GLOB_RECURSE TESTS CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/tests/*.cpp")

add_library(${PROJECT_NAME}_lib INTERFACE)
target_include_directories(${PROJECT_NAME}_lib INTERFACE ${CMAKE_SOURCE_DIR}/include)
target_compile_options(${PROJECT_NAME}_lib INTERFACE
  $<$<CONFIG:Debug>:-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
                    -O0 -fsanitize=address,undefined -fno-omit-frame-pointer>
)
target_link_options(${PROJECT_NAME}_lib INTERFACE
  $<$<CONFIG:Debug>:-fsanitize=address,undefined>
)

add_executable(${PROJECT_NAME} ${SOURCES})
add_executable(${PROJECT_NAME}_tests ${TESTS})

target_link_libraries(${PROJECT_NAME} PRIVATE ${PROJECT_NAME}_lib)
target_link_libraries(${PROJECT_NAME}_tests PRIVATE ${PROJECT_NAME}_lib GTest::gtest_main)

enable_testing()
include(GoogleTest)
gtest_discover_tests(${PROJECT_NAME}_tests)

# Baselines
# --- Abseil ---
set(ABSL_BUILD_TESTING OFF CACHE BOOL "" FORCE)
add_subdirectory(baselines/abseil)

# --- ankerl, two isolated INTERFACE targets ---
add_library(ankerl_v4 INTERFACE)
target_include_directories(ankerl_v4 INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/baselines/ankerl_v4/include)

add_library(ankerl_v5 INTERFACE)
target_include_directories(ankerl_v5 INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/baselines/ankerl_v5/include)

# --- one executable per library ---
# add_executable(bench_absl benchmarks/bench_absl.cpp)
# target_link_libraries(bench_absl PRIVATE absl::flat_hash_map benchmark::benchmark)

add_executable(bench_ankerl_v4 benchmarks/bench_ankerl.cpp)
target_link_libraries(bench_ankerl_v4 PRIVATE ankerl_v4 benchmark::benchmark)

add_executable(bench_ankerl_v5 benchmarks/bench_ankerl.cpp)
target_link_libraries(bench_ankerl_v5 PRIVATE ankerl_v5 benchmark::benchmark)

