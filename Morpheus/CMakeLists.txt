# Morpheus: standalone build for the headless simulation, CLI and tests.
# The UE module will compile the same src/ files directly; this file is for Linux/Mac/Windows dev loops and CI.
cmake_minimum_required(VERSION 3.16)
project(Morpheus CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
if(MSVC)
  add_compile_options(/W4 /fp:precise)
else()
  # No -ffast-math: it would let the compiler reorder float maths and fork the world between builds.
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(morpheus STATIC
  src/Common.cpp src/Genesis.cpp src/Economy.cpp src/Society.cpp
  src/Factions.cpp src/Bounties.cpp src/Simulation.cpp src/Voice.cpp src/Story.cpp src/Wards.cpp)
target_include_directories(morpheus PUBLIC include)

add_executable(morpheus_cli tools/morpheus_cli.cpp)
target_link_libraries(morpheus_cli morpheus)

add_executable(morpheus_voice tools/morpheus_voice.cpp)
target_link_libraries(morpheus_voice morpheus)

add_executable(morpheus_tests tests/morpheus_tests.cpp)
target_link_libraries(morpheus_tests morpheus)
target_include_directories(morpheus_tests PRIVATE src)

enable_testing()
add_test(NAME morpheus_tests COMMAND morpheus_tests)

# The text test for wards and promotion (STREAMING.md build order step 2): a scripted season.
add_executable(morpheus_season tools/morpheus_season.cpp)
target_link_libraries(morpheus_season morpheus)
add_test(NAME morpheus_season COMMAND morpheus_season --quiet)
