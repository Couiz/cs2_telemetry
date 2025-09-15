#pragma once
#include <windows.h>
#include <cstdint>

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
            default: return static_cast<WASDKey>(-1);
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