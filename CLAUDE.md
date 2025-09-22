# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

CS2 Counterstrafe Telemetry is a high-performance Windows gaming telemetry application that monitors WASD key inputs in Counter-Strike 2 with **<10μs hook latency** requirement. This is a background application that must have zero impact on gaming performance while providing nanosecond-precision movement analysis.

## Build Commands

### Primary Build (Cross-compilation from WSL2/Linux)
```bash
cd build
cmake ..
make
```

### Clean Build
```bash
rm -rf build
mkdir build
cd build
cmake ..
make
```

### Build Output
- **Target**: `cs2_telemetry.exe` (Windows executable)
- **Size**: ~2.8MB (statically linked)
- **Requirements**: Must run as Administrator on Windows for keyboard hooks

### Build Configuration
- **Standard**: C++20 with `-std=c++20`
- **Warnings**: All warnings treated as errors (`-Werror`)
- **Optimization**: `-O3 -march=native -flto` for gaming performance
- **Cross-compilation**: MinGW-w64 for Windows from Linux

## Architecture Overview

### 3-Thread Lock-Free Pipeline
```
Hook Thread ──► Ring Buffer ──► Analysis Thread ──► Ring Buffer ──► I/O Thread
   (<10μs)        (1024 slots)       (0.5ms cycle)     (1024 slots)    (batched)
```

### Critical Performance Requirements
- **Hook Thread**: <10μs callback execution (CRITICAL)
- **Analysis Thread**: 0.5ms processing cycle
- **Memory Usage**: <2MB total footprint
- **CPU Overhead**: <0.1% while gaming
- **Timing Precision**: Nanosecond-level timestamps

### Core Components

#### 1. KeyboardHook (`src/keyboard_hook.cpp`)
- **Purpose**: Ultra-fast Windows low-level keyboard hook
- **Performance**: <5μs callback execution measured
- **Constraints**: NO memory allocation, NO synchronization, NO I/O in callback
- **Pattern**: Early exit for non-WASD keys, direct ring buffer push

#### 2. TelemetryAnalyzer (`src/telemetry_analyzer.cpp`)
- **Purpose**: CS2 counterstrafe timing analysis (15.625ms tick mechanics)
- **Thread**: Dedicated analysis thread with 0.5ms sleep cycles
- **Data Flow**: Consumes from hook ring buffer, produces to logger ring buffer
- **Metrics**: Gap detection, overlap detection, performance ratings

#### 3. BufferedLogger (`src/buffered_logger.cpp`)
- **Purpose**: Async file I/O with zero blocking
- **Pattern**: Batched writes (50 events OR 1000ms timeout)
- **Thread**: Dedicated I/O thread, lowest priority
- **Formats**: ISO 8601 timestamps or Unix microseconds (`--unix-timestamp`)

#### 4. Application (`src/application.cpp`)
- **Purpose**: Thread lifecycle management and component orchestration
- **Pattern**: RAII for Windows resources, clean shutdown coordination
- **Responsibilities**: Initialize components, handle signals, manage session

### Data Structures

#### Ring Buffer (Lock-Free)
- **Type**: Single-producer, single-consumer
- **Size**: 1024 slots (power of 2 for performance)
- **Synchronization**: Atomic indices with memory ordering
- **Pattern**: Drop events on overflow rather than block

#### KeyEvent (POD Struct)
```cpp
struct KeyEvent {
    uint64_t timestamp_ns;  // Nanosecond Unix timestamp
    WASDKey key;           // W, A, S, D enumeration
    KeyState state;        // PRESSED, RELEASED
};
```

## Command Line Interface

### Available Options
```bash
cs2_telemetry.exe                    # Standard mode
cs2_telemetry.exe --headless         # Silent mode
cs2_telemetry.exe --unix-timestamp   # Unix μs timestamps
cs2_telemetry.exe --log-dir <path>   # Custom log directory
cs2_telemetry.exe --help             # Show all options
```

### Configuration System
- **File**: `include/config.h` + `src/config.cpp`
- **Pattern**: Global ConfigManager singleton
- **Usage**: Thread-safe read access to immutable config after initialization

## Critical Performance Patterns

### ✅ REQUIRED in Hook Callback
```cpp
// Stack-only POD structs
struct KeyEvent { uint64_t timestamp; WASDKey key; KeyState state; };

// Atomic operations only
std::atomic<size_t> write_idx_;
size_t idx = write_idx_.fetch_add(1, std::memory_order_acq_rel);

// Early exit filtering
if (vk_code < 'A' || vk_code > 'Z') return;

// Direct array access
events_[idx % BUFFER_SIZE] = event;
```

### ❌ FORBIDDEN in Hook Callback
```cpp
// Memory allocation
auto event = std::make_unique<KeyEvent>();
std::string message = "key pressed";

// Synchronization primitives
std::mutex mutex_;
std::lock_guard<std::mutex> lock(mutex_);

// Virtual dispatch
strategy_->Process(event);

// I/O operations
printf("Key: %d\n", key);
WriteFile(handle, data, size, &written, nullptr);
```

## Code Quality Standards

### Modern C++20 Features Used
- `std::atomic` with explicit memory ordering
- `std::optional` for safe returns
- `std::array` for fixed-size collections
- `constexpr` for compile-time computation
- RAII for automatic resource management
- `std::format` for type-safe string formatting

### Error Handling Pattern
```cpp
struct Error {
    int code = 0;
    std::string_view message;
    explicit operator bool() const { return code != 0; }
};

// Usage
Error result = component.Initialize();
if (result) {
    return result; // Propagate error
}
```

### Memory Management
- **Pattern**: RAII everywhere, no raw pointers in public interfaces
- **Windows Resources**: Automatic cleanup via RAII wrappers
- **Thread Safety**: Lock-free data structures + atomic coordination
- **Allocation**: Fixed-size arrays, no dynamic allocation in hot paths

## Testing & Validation

### Performance Validation Required
- Hook callback latency measurement (<10μs)
- Memory usage monitoring (<2MB)
- Buffer overflow detection and metrics
- Gaming performance impact validation (no FPS impact)

### Quality Gates
- All warnings treated as errors (`-Werror`)
- Static analysis clean
- No memory leaks (RAII patterns)
- Thread-safe design verified
- Cross-platform compilation (Windows target from Linux)

## Timing System

### Current Implementation
- **Source**: `std::chrono::high_resolution_clock` for Unix timestamps
- **Precision**: Nanosecond-level, displayed as microseconds
- **Format Options**: ISO 8601 (`2025-09-22T18:19:58.859102`) or Unix microseconds (`1758560218464557`)
- **Performance**: Single direct call, no complex calibration

### CS2 Game Mechanics
- **Tick Rate**: 64Hz (15.625ms per tick)
- **Counterstrafe Analysis**: Gap between opposite key presses
- **Performance Ratings**:
  - Excellent: ≤15.625ms (1 tick)
  - Good: 15.626–31.25ms (2 ticks)
  - Warning: >31.25ms (momentum continues)

## Development Workflow

### File Organization
```
src/           # Implementation files
include/       # Header files with interfaces
build/         # CMake build directory
.cursor/rules/ # Cursor AI coding standards
```

### Key Files to Understand
- `include/utils.h` - Core timing utilities and configuration constants
- `include/key_types.h` - WASD key enumeration and utilities
- `src/main.cpp` - Application entry point and signal handling
- `CMakeLists.txt` - Cross-compilation and optimization settings

### Common Development Tasks
- **Add new key support**: Extend `WASDKey` enum in `key_types.h`
- **Modify analysis logic**: Update `telemetry_analyzer.cpp` timing calculations
- **Change log format**: Modify `buffered_logger.cpp` formatting functions
- **Add config options**: Extend `config.h` and argument parsing in `config.cpp`

### Critical Constraints
1. **Performance First**: Every change must maintain <10μs hook latency
2. **Background Operation**: Zero impact on gaming performance
3. **Lock-Free Design**: No synchronization in data flow paths
4. **Memory Bounded**: Fixed allocations, no dynamic growth
5. **Windows Compatibility**: Cross-compile for Windows target platform

## Cursor AI Integration

This project includes comprehensive Cursor AI rules in `.cursor/rules/` covering:
- Performance requirements and forbidden patterns
- C++20 coding standards for gaming applications
- Lock-free threading architecture patterns
- Project-specific gaming telemetry context

These rules enforce the critical <10μs latency requirement and gaming-optimized development patterns.