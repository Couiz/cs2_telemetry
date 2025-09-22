#pragma once
#include <windows.h>
#include <cstdint>
#include <optional>
#include <mutex>
#include <chrono>

// ============================================================================
// CONFIGURATION CONSTANTS - Centralized for maintainability
// ============================================================================

namespace app_config {

// Timing constants (nanoseconds)
constexpr uint64_t NS_PER_SECOND = 1000000000ULL;
constexpr uint64_t NS_PER_MILLISECOND = 1000000ULL;
constexpr uint64_t NS_PER_MICROSECOND = 1000ULL;
constexpr uint64_t MS_PER_SECOND = 1000ULL;
constexpr uint64_t US_PER_MILLISECOND = 1000ULL;

// CS2 game constants
constexpr int64_t TICK_RATE = 64;
constexpr double MS_PER_TICK = 1000.0 / 64.0; // ~15.625ms per tick

// Key handling constants
constexpr size_t WASD_KEY_COUNT = 4;

// Ring buffer constants (must be power of 2 for optimal performance)
constexpr size_t RING_BUFFER_SIZE = 1024;
static_assert(RING_BUFFER_SIZE > 0 && (RING_BUFFER_SIZE & (RING_BUFFER_SIZE - 1)) == 0,
              "RING_BUFFER_SIZE must be a power of 2 for optimal performance");

// Analysis constants
constexpr uint64_t MAX_ANALYSIS_GAP_NS = NS_PER_SECOND; // 1 second
constexpr uint32_t ANALYSIS_THREAD_SLEEP_US = 500;

// Logging constants
constexpr size_t LOG_FLUSH_THRESHOLD = 50;   // Events before forced flush
constexpr size_t LOG_FLUSH_INTERVAL_MS = 1000; // Max time before flush

} // namespace app_config

// High-resolution timing utilities for nanosecond precision
namespace TimingUtils {
    // Cached frequency for performance with error handling
    inline std::optional<uint64_t> GetPerformanceFrequency() {
        static std::optional<uint64_t> cached_frequency;
        static std::once_flag init_flag;

        std::call_once(init_flag, []() {
            LARGE_INTEGER frequency{};
            if (QueryPerformanceFrequency(&frequency) && frequency.QuadPart > 0) {
                cached_frequency = static_cast<uint64_t>(frequency.QuadPart);
            }
            // If QueryPerformanceFrequency fails, cached_frequency remains nullopt
        });

        return cached_frequency;
    }

    // Get high-resolution timestamp in nanoseconds with error handling
    inline std::optional<uint64_t> GetHighResolutionTimestamp() {
        auto freq_opt = GetPerformanceFrequency();
        if (!freq_opt) return std::nullopt;

        LARGE_INTEGER counter;
        if (!QueryPerformanceCounter(&counter)) return std::nullopt;

        uint64_t freq = *freq_opt;
        // Convert to nanoseconds: (counter * NS_PER_SECOND) / frequency
        return (static_cast<uint64_t>(counter.QuadPart) * app_config::NS_PER_SECOND) / freq;
    }

    // Simple, fast Unix timestamp with nanosecond precision
    inline uint64_t GetUnixTimestampNs() {
        auto now = std::chrono::high_resolution_clock::now();
        return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
            now.time_since_epoch()).count());
    }

    // Fallback timing function for when high-resolution fails
    inline uint64_t GetFallbackTimestamp() {
        // Use GetTickCount64 for millisecond precision fallback
        return GetTickCount64() * app_config::NS_PER_MILLISECOND;
    }

    // Timing conversion utilities - all in one place for DRY principle
    constexpr uint32_t NsToMs(uint64_t ns) {
        return static_cast<uint32_t>(ns / app_config::NS_PER_MILLISECOND);
    }

    constexpr uint32_t NsToUs(uint64_t ns) {
        return static_cast<uint32_t>(ns / app_config::NS_PER_MICROSECOND);
    }

    constexpr uint64_t MsToNs(uint32_t ms) {
        return static_cast<uint64_t>(ms) * app_config::NS_PER_MILLISECOND;
    }

    constexpr uint64_t UsToNs(uint32_t us) {
        return static_cast<uint64_t>(us) * app_config::NS_PER_MICROSECOND;
    }

    constexpr uint32_t MsToUs(uint32_t ms) {
        return ms * app_config::US_PER_MILLISECOND;
    }

    constexpr uint32_t UsToMs(uint32_t us) {
        return us / app_config::US_PER_MILLISECOND;
    }

    // Time component extraction from nanoseconds for display
    constexpr time_t NsToSeconds(uint64_t ns) {
        return static_cast<time_t>(ns / app_config::NS_PER_SECOND);
    }

    constexpr uint32_t NsToMillisecondComponent(uint64_t ns) {
        return static_cast<uint32_t>((ns / app_config::NS_PER_MILLISECOND) % app_config::MS_PER_SECOND);
    }

    constexpr uint32_t NsToMicrosecondComponent(uint64_t ns) {
        return static_cast<uint32_t>((ns / app_config::NS_PER_MICROSECOND) % app_config::US_PER_MILLISECOND);
    }
}

// Key-related types and utilities are now in key_types.h