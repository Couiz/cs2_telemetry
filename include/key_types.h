#pragma once
#include <cstdint>
#include <windows.h>

// ============================================================================
// KEY TYPES AND UTILITIES - Performance-optimized for gaming
// ============================================================================

// Key state enumeration
enum class KeyState {
    PRESSED,
    RELEASED
};

// WASD key enumeration - optimized for fast lookup
enum class WASDKey : DWORD {
    W = 0x57,
    A = 0x41,
    S = 0x53,
    D = 0x44
};

enum class KeyIndex : int {
    W = 0,
    A = 1,
    S = 2,
    D = 3,
    INVALID = -1
};

// Note: Config constants are defined in utils.h in the app_config namespace

// Performance-optimized key utilities
namespace KeyUtils {
    // Fast key index lookup - critical for performance
    constexpr KeyIndex GetKeyIndex(WASDKey key) noexcept {
        switch (key) {
            case WASDKey::W: return KeyIndex::W;
            case WASDKey::A: return KeyIndex::A;
            case WASDKey::S: return KeyIndex::S;
            case WASDKey::D: return KeyIndex::D;
            default: return KeyIndex::INVALID;
        }
    }

    // Fast key to character conversion
    constexpr char KeyToChar(WASDKey key) noexcept {
        switch (key) {
            case WASDKey::W: return 'W';
            case WASDKey::A: return 'A';
            case WASDKey::S: return 'S';
            case WASDKey::D: return 'D';
            default: return '?';
        }
    }

    // Get opposite key for counterstrafe detection
    constexpr WASDKey GetOppositeKey(WASDKey key) noexcept {
        switch (key) {
            case WASDKey::A: return WASDKey::D;
            case WASDKey::D: return WASDKey::A;
            case WASDKey::W: return WASDKey::S;
            case WASDKey::S: return WASDKey::W;
            default: return WASDKey::W; // Invalid key - return something safe
        }
    }

    // Convert milliseconds to ticks for performance calculations
    constexpr int64_t MsToTicks(int64_t ms) noexcept {
        return ms / (1000 / 64); // MS_PER_TICK calculation
    }

    // Convert ticks to milliseconds
    constexpr int64_t TicksToMs(int64_t ticks) noexcept {
        return ticks * (1000 / 64); // MS_PER_TICK calculation
    }
}
