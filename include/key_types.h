#pragma once
#include <windows.h>
#include "utils.h" // For app_config constants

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


    // Convert milliseconds to ticks for performance calculations (precise fractional)
    constexpr double MsToTicks(double ms) noexcept {
        return ms / app_config::MS_PER_TICK;
    }

    // Convert ticks to milliseconds (precise fractional)
    constexpr double TicksToMs(double ticks) noexcept {
        return ticks * app_config::MS_PER_TICK;
    }
}
