#pragma once
#include "utils.h"
#include "key_types.h"
#include <array>
#include <atomic>
#include <thread>
#include <functional>
#include <optional>

// Import config constants for cleaner code
using namespace app_config;

// Lock-free key event for ring buffer - nanosecond precision
struct KeyEvent {
    WASDKey key;
    KeyState state;
    uint64_t timestamp_ns;
};

// Analysis results for logging
struct AnalysisResult {
    enum Type { GAP, OVERLAP };
    Type type;
    WASDKey first_key;
    WASDKey second_key;
    uint64_t duration_ns;
    const char* rating;
};

// High-performance telemetry analyzer with lock-free ring buffer
class TelemetryAnalyzer {
public:
    using AnalysisLogCallback = std::function<void(const AnalysisResult&)>;
    using KeyLogCallback = std::function<void(WASDKey, KeyState, uint64_t)>;

    TelemetryAnalyzer();
    ~TelemetryAnalyzer();

    // Start the analysis thread
    void Start();

    // Stop the analysis thread
    void Stop();

    // Set callback for analysis results (for logging)
    void SetAnalysisLogCallback(AnalysisLogCallback callback);

    // Set callback for key events (for logging filtered events)
    void SetKeyLogCallback(KeyLogCallback callback);

    // Ultra-fast key event capture (called from hook thread)
    void OnKeyEvent(WASDKey key, KeyState state, uint64_t timestamp_ns);

    // Get performance stats
    struct Stats {
        int total_counterstrafes = 0;
        int excellent_counterstrafes = 0;
        int good_counterstrafes = 0;
        int warning_counterstrafes = 0;
        int error_overlaps = 0;
        size_t dropped_events = 0;
    };
    Stats GetStats() const;

private:
    // Lock-free ring buffer for key events with compile-time size validation
    std::array<KeyEvent, RING_BUFFER_SIZE> m_event_buffer;
    std::atomic<size_t> m_write_pos{0};
    std::atomic<size_t> m_read_pos{0};

    // Key state tracking - nanosecond precision
    std::array<bool, WASD_KEY_COUNT> m_pressed{false, false, false, false};
    std::array<uint64_t, WASD_KEY_COUNT> m_press_time{0, 0, 0, 0};
    std::array<uint64_t, WASD_KEY_COUNT> m_release_time{0, 0, 0, 0};

    // Performance statistics
    std::atomic<int> m_total_counterstrafes{0};
    std::atomic<int> m_excellent_counterstrafes{0};
    std::atomic<int> m_good_counterstrafes{0};
    std::atomic<int> m_warning_counterstrafes{0};
    std::atomic<int> m_error_overlaps{0};
    std::atomic<size_t> m_dropped_events{0};

    // Analysis thread
    std::thread m_analysis_thread;
    std::atomic<bool> m_running{false};
    AnalysisLogCallback m_analysis_log_callback;
    KeyLogCallback m_key_log_callback;

    // Analysis thread main loop
    void AnalysisThreadMain();

    // Process a single key event
    void ProcessKeyEvent(const KeyEvent& event);

    // Analyze key press for counterstrafes and overlaps
    void AnalyzeKeyPress(WASDKey key, uint64_t timestamp_ns);

    // Get performance rating for gap timing
    const char* GetGapRating(uint64_t gap_ns) const;

    // Get opposite key for counterstrafe detection
    std::optional<WASDKey> GetOppositeKey(WASDKey key) const;

    // Convert key to array index
    size_t GetKeyIndex(WASDKey key) const;
};