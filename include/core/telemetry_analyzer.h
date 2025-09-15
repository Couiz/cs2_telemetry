#pragma once
#include "result.h"
#include "config.h"
#include "telemetry_types.h"
#include "key_types.h"
#include <array>
#include <optional>
#include <atomic>
#include <mutex>

namespace cs2::core {

// Thread-safe telemetry analyzer with modern C++20 features
class TelemetryAnalyzer {
public:
    explicit TelemetryAnalyzer(const TelemetryConfig& config);
    ~TelemetryAnalyzer() = default;

    // Non-copyable but movable
    TelemetryAnalyzer(const TelemetryAnalyzer&) = delete;
    TelemetryAnalyzer& operator=(const TelemetryAnalyzer&) = delete;
    TelemetryAnalyzer(TelemetryAnalyzer&&) = default;
    TelemetryAnalyzer& operator=(TelemetryAnalyzer&&) = default;

    // Process a key event and return analysis results
    [[nodiscard]] std::vector<AnalysisResult> process_key_event(const KeyEvent& event);

    // Get current session statistics (thread-safe)
    [[nodiscard]] SessionStatistics get_session_statistics() const;

    // Reset analyzer state
    void reset_session();

    // Configuration access
    [[nodiscard]] const TelemetryConfig& get_config() const noexcept { return config_; }

private:
    // Configuration
    TelemetryConfig config_;

    // Thread-safe key state tracking
    struct KeyStateInfo {
        std::atomic<bool> is_pressed{false};
        std::atomic<TimePoint> press_time{TimePoint{}};
        std::atomic<TimePoint> release_time{TimePoint{}};
    };

    std::array<KeyStateInfo, 4> key_states_;

    // Session statistics (protected by mutex)
    mutable std::mutex statistics_mutex_;
    SessionStatistics session_statistics_;
    TimePoint session_start_time_;

    // Analysis methods
    [[nodiscard]] std::optional<AnalysisResult> analyze_key_press(
        WASDKey key, TimePoint timestamp);

    [[nodiscard]] std::optional<AnalysisResult> analyze_gap(
        WASDKey current_key, WASDKey opposite_key, TimePoint timestamp);

    [[nodiscard]] std::optional<AnalysisResult> analyze_overlap(
        WASDKey current_key, WASDKey opposite_key, TimePoint timestamp);

    // State management
    void update_key_state(WASDKey key, KeyState state, TimePoint timestamp);
    void update_statistics(const AnalysisResult& result);

    // Utility methods
    [[nodiscard]] bool is_gap_within_threshold(Milliseconds gap) const noexcept;
    [[nodiscard]] KeyStateInfo& get_key_state_info(WASDKey key) noexcept;
    [[nodiscard]] const KeyStateInfo& get_key_state_info(WASDKey key) const noexcept;
};

} // namespace cs2::core