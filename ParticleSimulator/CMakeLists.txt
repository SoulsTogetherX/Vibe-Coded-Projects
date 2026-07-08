cmake_minimum_required(VERSION 3.20)
project(ParticleSimulator LANGUAGES CXX)

# ---------------------------------------------------------------------------
# Global build settings
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Export compile_commands.json for tooling.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(PS_BUILD_TESTS "Build the test suite" ON)
option(PS_BUILD_APP   "Build the GPU/GUI application (needs GLFW)" OFF)
option(PS_STATIC      "Statically link into self-contained executables" OFF)

# Warnings: strict but not fatal, to keep incremental steps unblocked.
if(MSVC)
  add_compile_options(/W4 /permissive-)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# Core simulation library (headless, no GPU dependencies)
# ---------------------------------------------------------------------------
add_library(ps_core STATIC
  src/core/RuleMatrix.cpp
  src/core/SpatialGrid.cpp
  src/core/ThreadPool.cpp
  src/core/Simulation.cpp
  src/core/Config.cpp
  src/core/PresetIO.cpp
)
target_include_directories(ps_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_include_directories(ps_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/third_party/json)

find_package(Threads REQUIRED)
target_link_libraries(ps_core PUBLIC Threads::Threads)

# ---------------------------------------------------------------------------
# Headless demo / benchmark executable
# ---------------------------------------------------------------------------
add_executable(ps_headless src/app/headless_main.cpp)
target_link_libraries(ps_headless PRIVATE ps_core)

# When PS_STATIC is on, bundle the C/C++ runtime so the executables run without
# the MSYS2 DLLs on PATH. (opengl32 in the GUI is a Windows system DLL and stays
# dynamic, which is expected and fine for a single-file distribution.)
if(PS_STATIC)
  target_link_options(ps_headless PRIVATE -static)
endif()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
if(PS_BUILD_TESTS)
  enable_testing()
  add_executable(ps_tests
    tests/test_main.cpp
    tests/test_vec2.cpp
    tests/test_rules.cpp
    tests/test_boundary.cpp
    tests/test_spatialgrid.cpp
    tests/test_threadpool.cpp
    tests/test_config.cpp
    tests/test_simulation.cpp
    tests/test_presetio.cpp
  )
  target_link_libraries(ps_tests PRIVATE ps_core)
  add_test(NAME ps_tests COMMAND ps_tests)
endif()

# ---------------------------------------------------------------------------
# GPU/GUI application (added in a later milestone; opt-in)
# ---------------------------------------------------------------------------
if(PS_BUILD_APP)
  add_subdirectory(src/app_gui)
endif()
