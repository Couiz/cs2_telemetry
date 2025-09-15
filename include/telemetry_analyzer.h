#pragma once
#include "utils.h"
#include <array>
#include <atomic>
#include <thread>
#include <functional>
#include <optional>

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
    static constexpr size_t BUFFER_SIZE = 1024;
    static_assert(BUFFER_SIZE > 0 && (BUFFER_SIZE & (BUFFER_SIZE - 1)) == 0,
                  "BUFFER_SIZE must be a power of 2 for optimal performance");
    std::array<KeyEvent, BUFFER_SIZE> event_buffer_;
    std::atomic<size_t> write_pos_{0};
    std::atomic<size_t> read_pos_{0};

    // Key state tracking - nanosecond precision
    std::array<bool, 4> pressed_{false, false, false, false};
    std::array<uint64_t, 4> press_time_{0, 0, 0, 0};
    std::array<uint64_t, 4> release_time_{0, 0, 0, 0};

    // Performance statistics
    mutable std::atomic<int> total_counterstrafes_{0};
    mutable std::atomic<int> excellent_counterstrafes_{0};
    mutable std::atomic<int> good_counterstrafes_{0};
    mutable std::atomic<int> warning_counterstrafes_{0};
    mutable std::atomic<int> error_overlaps_{0};
    mutable std::atomic<size_t> dropped_events_{0};

    // Analysis thread
    std::thread analysis_thread_;
    std::atomic<bool> running_{false};
    AnalysisLogCallback analysis_log_callback_;
    KeyLogCallback key_log_callback_;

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