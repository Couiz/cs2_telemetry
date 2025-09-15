#pragma once
#include <windows.h>
#include <cstdint>
#include <chrono>
#include <array>
#include <string_view>

namespace cs2::core {

// Strong type safety for key states
enum class KeyState : std::uint8_t {
    PRESSED = 0,
    RELEASED = 1
};

// Strong type safety for WASD keys
enum class WASDKey : DWORD {
    W = 0x57,
    A = 0x41,
    S = 0x53,
    D = 0x44
};

// Compile-time safe key index
enum class KeyIndex : std::uint8_t {
    W = 0,
    A = 1,
    S = 2,
    D = 3,
    INVALID = 255
};

// Utility functions with enhanced safety and constexpr
namespace key_utils {

    // Get array index from key (constexpr for compile-time optimization)
    [[nodiscard]] constexpr KeyIndex get_key_index(WASDKey key) noexcept {
        switch (key) {
            case WASDKey::W: return KeyIndex::W;
            case WASDKey::A: return KeyIndex::A;
            case WASDKey::S: return KeyIndex::S;
            case WASDKey::D: return KeyIndex::D;
        }
        return KeyIndex::INVALID;
    }

    // Convert key to character (bounds-safe)
    [[nodiscard]] constexpr char key_to_char(WASDKey key) noexcept {
        switch (key) {
            case WASDKey::W: return 'W';
            case WASDKey::A: return 'A';
            case WASDKey::S: return 'S';
            case WASDKey::D: return 'D';
        }
        return '?';
    }

    // Get opposite key for counterstrafe analysis
    [[nodiscard]] constexpr WASDKey get_opposite_key(WASDKey key) noexcept {
        switch (key) {
            case WASDKey::A: return WASDKey::D;
            case WASDKey::D: return WASDKey::A;
            case WASDKey::W: return WASDKey::S;
            case WASDKey::S: return WASDKey::W;
        }
        // This should never happen with valid input, but we return W as a safe default
        return WASDKey::W;
    }

    // Check if a DWORD is a valid WASD key
    [[nodiscard]] constexpr bool is_wasd_key(DWORD vk_code) noexcept {
        return vk_code == static_cast<DWORD>(WASDKey::W) ||
               vk_code == static_cast<DWORD>(WASDKey::A) ||
               vk_code == static_cast<DWORD>(WASDKey::S) ||
               vk_code == static_cast<DWORD>(WASDKey::D);
    }

    // Convert DWORD to WASDKey (with validation)
    [[nodiscard]] constexpr std::optional<WASDKey> dword_to_wasd_key(DWORD vk_code) noexcept {
        if (is_wasd_key(vk_code)) {
            return static_cast<WASDKey>(vk_code);
        }
        return std::nullopt;
    }

    // Convert key state to string (for logging)
    [[nodiscard]] constexpr std::string_view key_state_to_string(KeyState state) noexcept {
        switch (state) {
            case KeyState::PRESSED: return "PRESS";
            case KeyState::RELEASED: return "RELEASE";
        }
        return "UNKNOWN";
    }

    // All WASD keys as compile-time array
    constexpr std::array<WASDKey, 4> ALL_WASD_KEYS = {
        WASDKey::W, WASDKey::A, WASDKey::S, WASDKey::D
    };

    // Validate key index bounds
    [[nodiscard]] constexpr bool is_valid_key_index(KeyIndex index) noexcept {
        return index != KeyIndex::INVALID &&
               static_cast<std::uint8_t>(index) < 4;
    }

} // namespace key_utils

// Type aliases for better code readability
using TimePoint = std::chrono::steady_clock::time_point;
using Duration = std::chrono::steady_clock::duration;
using Milliseconds = std::chrono::milliseconds;

} // namespace cs2::core