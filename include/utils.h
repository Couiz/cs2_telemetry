#pragma once
#include <windows.h>
#include <cstdint>

// High-resolution timing utilities for nanosecond precision
namespace TimingUtils {
    // Cached frequency for performance
    inline uint64_t GetPerformanceFrequency() {
        static LARGE_INTEGER frequency{};
        static bool initialized = false;
        if (!initialized) {
            QueryPerformanceFrequency(&frequency);
            initialized = true;
        }
        return static_cast<uint64_t>(frequency.QuadPart);
    }

    // Get high-resolution timestamp in nanoseconds
    inline uint64_t GetHighResolutionTimestamp() {
        LARGE_INTEGER counter;
        QueryPerformanceCounter(&counter);
        uint64_t freq = GetPerformanceFrequency();
        // Convert to nanoseconds: (counter * 1,000,000,000) / frequency
        // Use static_cast to handle sign conversion safely
        return (static_cast<uint64_t>(counter.QuadPart) * 1000000000ULL) / freq;
    }

    // Timing conversion utilities - all in one place for DRY principle
    constexpr uint32_t NsToMs(uint64_t ns) {
        return static_cast<uint32_t>(ns / 1000000ULL);
    }

    constexpr uint32_t NsToUs(uint64_t ns) {
        return static_cast<uint32_t>(ns / 1000ULL);
    }

    constexpr uint64_t MsToNs(uint32_t ms) {
        return static_cast<uint64_t>(ms) * 1000000ULL;
    }

    constexpr uint64_t UsToNs(uint32_t us) {
        return static_cast<uint64_t>(us) * 1000ULL;
    }

    constexpr uint32_t MsToUs(uint32_t ms) {
        return ms * 1000U;
    }

    constexpr uint32_t UsToMs(uint32_t us) {
        return us / 1000U;
    }

    // Time component extraction from nanoseconds for display
    constexpr time_t NsToSeconds(uint64_t ns) {
        return static_cast<time_t>(ns / 1000000000ULL);
    }

    constexpr uint32_t NsToMillisecondComponent(uint64_t ns) {
        return static_cast<uint32_t>((ns / 1000000ULL) % 1000ULL);
    }

    constexpr uint32_t NsToMicrosecondComponent(uint64_t ns) {
        return static_cast<uint32_t>((ns / 1000ULL) % 1000ULL);
    }
}

// Key state enumeration
enum class KeyState {
    PRESSED,
    RELEASED
};

// WASD key enumeration
enum class WASDKey : DWORD {
    W = 0x57,
    A = 0x41,
    S = 0x53,
    D = 0x44
};

// Tick rate constants (CS2 runs at 64 tick rate)
constexpr int64_t TICK_RATE = 64;
constexpr int64_t MS_PER_TICK = 1000 / TICK_RATE;  // ~15.625ms per tick

enum class KeyIndex : int {
    W = 0,
    A = 1,
    S = 2,
    D = 3,
    INVALID = -1
};

// Unified key utilities
namespace KeyUtils {
    constexpr KeyIndex GetKeyIndex(WASDKey key) {
        switch (key) {
            case WASDKey::W: return KeyIndex::W;
            case WASDKey::A: return KeyIndex::A;
            case WASDKey::S: return KeyIndex::S;
            case WASDKey::D: return KeyIndex::D;
            default: return KeyIndex::INVALID;
        }
    }

    constexpr char KeyToChar(WASDKey key) {
        switch (key) {
            case WASDKey::W: return 'W';
            case WASDKey::A: return 'A';
            case WASDKey::S: return 'S';
            case WASDKey::D: return 'D';
            default: return '?';
        }
    }

    constexpr WASDKey GetOppositeKey(WASDKey key) {
        switch (key) {
            case WASDKey::A: return WASDKey::D;
            case WASDKey::D: return WASDKey::A;
            case WASDKey::W: return WASDKey::S;
            case WASDKey::S: return WASDKey::W;
            default: return WASDKey::W; // Invalid key - return something safe
        }
    }

    // Convert milliseconds to ticks for performance calculations
    constexpr int64_t MsToTicks(int64_t ms) {
        return ms / MS_PER_TICK;
    }

    // Convert ticks to milliseconds
    constexpr int64_t TicksToMs(int64_t ticks) {
        return ticks * MS_PER_TICK;
    }
}