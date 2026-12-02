cmake_minimum_required(VERSION 3.16)
project(StrikerMoments VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# Use system-installed raylib if available; otherwise fetch raylib 5.5 automatically
find_package(raylib 5.0 QUIET)
if(NOT raylib_FOUND)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG 5.5
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(raylib)
endif()

# Pure C++ core simulation library (no graphics dependency -> fast, portable unit tests)
add_library(soccer_core STATIC
    src/core/BallPhysics.cpp
    src/core/GoalkeeperAI.cpp
    src/core/MatchManager.cpp
    src/core/ScoreManager.cpp
    src/scenarios/PenaltyScenario.cpp
    src/scenarios/FreeKickScenario.cpp
    src/scenarios/CornerScenario.cpp
    src/scenarios/BreakawayScenario.cpp
    src/scenarios/VolleyScenario.cpp
)

target_include_directories(soccer_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(MSVC)
    target_compile_options(soccer_core PRIVATE /W4)
else()
    target_compile_options(soccer_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Main 2D graphical game executable
add_executable(striker_moments
    src/main.cpp
    src/game/Game.cpp
    src/render/ParticleSystem.cpp
    src/render/PitchRenderer.cpp
    src/render/ProceduralAudio.cpp
)

target_link_libraries(striker_moments PRIVATE
    soccer_core
    raylib
)

if(APPLE)
    target_link_libraries(striker_moments PRIVATE
        "-framework IOKit"
        "-framework Cocoa"
        "-framework OpenGL"
    )
endif()

if(WIN32 AND MINGW)
    target_link_libraries(striker_moments PRIVATE winmm gdi32 opengl32)
    target_link_options(striker_moments PRIVATE -static -static-libgcc -static-libstdc++ -mwindows)
endif()

if(MSVC)
    target_compile_options(striker_moments PRIVATE /W4)
else()
    target_compile_options(striker_moments PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Automated unit tests for physics, margin of error, goalkeeper AI, scenarios & file I/O
if(NOT CMAKE_CROSSCOMPILING)
    enable_testing()
    add_executable(soccer_tests
        tests/test_core.cpp
    )
    target_link_libraries(soccer_tests PRIVATE soccer_core)
    add_test(NAME core_simulation_tests COMMAND soccer_tests)
endif()
