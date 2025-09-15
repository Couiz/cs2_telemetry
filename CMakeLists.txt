cmake_minimum_required(VERSION 3.16)
project(cs2_telemetry)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Detect cross-compilation vs native Windows build
if(UNIX AND NOT APPLE)
    # Cross-compile for Windows from WSL2/Linux
    set(CMAKE_SYSTEM_NAME Windows)
    set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc)
    set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++)
endif()

# Single optimized executable
add_executable(cs2_telemetry
    src/main.cpp
    src/keyboard_hook.cpp
    src/telemetry.cpp
    src/visualizer.cpp)

# Windows-specific libraries and settings
if(WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Windows")
    target_link_libraries(cs2_telemetry user32)
    
    # Static linking for MinGW builds
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        set_target_properties(cs2_telemetry PROPERTIES
            LINK_FLAGS "-static -static-libgcc -static-libstdc++")
    endif()

    # Always optimize for competitive gaming
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        set_target_properties(cs2_telemetry PROPERTIES
            COMPILE_FLAGS "-O3 -march=native -flto")
        set_property(TARGET cs2_telemetry APPEND_STRING PROPERTY
            LINK_FLAGS " -O3 -flto")
    endif()
endif()

target_include_directories(cs2_telemetry PRIVATE include)