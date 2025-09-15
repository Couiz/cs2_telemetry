#include "core/telemetry_analyzer.h"
#include <chrono>

namespace cs2::core {

TelemetryAnalyzer::TelemetryAnalyzer(const TelemetryConfig& config)
    : config_(config)
    , session_start_time_(std::chrono::steady_clock::now()) {

    // Initialize key states
    for (auto& state : key_states_) {
        state.is_pressed.store(false);
        state.press_time.store(TimePoint{});
        state.release_time.store(TimePoint{});
    }
}

std::vector<AnalysisResult> TelemetryAnalyzer::process_key_event(const KeyEvent& event) {
    std::vector<AnalysisResult> results;

    // Update key state first
    update_key_state(event.key, event.state, event.timestamp);

    // Only analyze on key press events
    if (event.state == KeyState::PRESSED) {
        if (auto analysis = analyze_key_press(event.key, event.timestamp)) {
            results.push_back(*analysis);
            update_statistics(*analysis);
        }
    }

    return results;
}

SessionStatistics TelemetryAnalyzer::get_session_statistics() const {
    std::lock_guard<std::mutex> lock(statistics_mutex_);
    auto stats = session_statistics_;
    stats.total_session_duration = std::chrono::duration_cast<Milliseconds>(
        std::chrono::steady_clock::now() - session_start_time_);
    return stats;
}

void TelemetryAnalyzer::reset_session() {
    // Reset key states
    for (auto& state : key_states_) {
        state.is_pressed.store(false);
        state.press_time.store(TimePoint{});
        state.release_time.store(TimePoint{});
    }

    // Reset statistics
    {
        std::lock_guard<std::mutex> lock(statistics_mutex_);
        session_statistics_ = SessionStatistics{};
        session_start_time_ = std::chrono::steady_clock::now();
    }
}

std::optional<AnalysisResult> TelemetryAnalyzer::analyze_key_press(
    WASDKey key, TimePoint timestamp) {

    const auto opposite_key = key_utils::get_opposite_key(key);
    const auto& opposite_state = get_key_state_info(opposite_key);

    // Check for overlap first (opposite key is currently pressed)
    if (opposite_state.is_pressed.load()) {
        return analyze_overlap(key, opposite_key, timestamp);
    }

    // Check for gap analysis (opposite key was recently released)
    const auto opposite_release_time = opposite_state.release_time.load();
    if (opposite_release_time != TimePoint{} && opposite_release_time <= timestamp) {
        return analyze_gap(key, opposite_key, timestamp);
    }

    return std::nullopt;
}

std::optional<AnalysisResult> TelemetryAnalyzer::analyze_gap(
    WASDKey current_key, WASDKey opposite_key, TimePoint timestamp) {

    const auto& opposite_state = get_key_state_info(opposite_key);
    const auto opposite_release_time = opposite_state.release_time.load();

    const auto gap_duration = std::chrono::duration_cast<Milliseconds>(
        timestamp - opposite_release_time);

    // Validate gap is within analysis threshold
    if (!is_gap_within_threshold(gap_duration)) {
        return std::nullopt;
    }

    return AnalysisResult::create_gap_analysis(
        opposite_key, current_key, gap_duration, timestamp, config_.tick_rate);
}

std::optional<AnalysisResult> TelemetryAnalyzer::analyze_overlap(
    WASDKey current_key, WASDKey opposite_key, TimePoint timestamp) {

    const auto& opposite_state = get_key_state_info(opposite_key);
    const auto opposite_press_time = opposite_state.press_time.load();

    const auto overlap_duration = std::chrono::duration_cast<Milliseconds>(
        timestamp - opposite_press_time);

    return AnalysisResult::create_overlap_analysis(
        opposite_key, current_key, overlap_duration, timestamp);
}

void TelemetryAnalyzer::update_key_state(WASDKey key, KeyState state, TimePoint timestamp) {
    auto& key_state = get_key_state_info(key);

    switch (state) {
        case KeyState::PRESSED:
            if (!key_state.is_pressed.exchange(true)) {
                key_state.press_time.store(timestamp);
            }
            break;

        case KeyState::RELEASED:
            if (key_state.is_pressed.exchange(false)) {
                key_state.release_time.store(timestamp);
            }
            break;
    }
}

void TelemetryAnalyzer::update_statistics(const AnalysisResult& result) {
    std::lock_guard<std::mutex> lock(statistics_mutex_);
    session_statistics_.update(result);
}

bool TelemetryAnalyzer::is_gap_within_threshold(Milliseconds gap) const noexcept {
    return gap >= Milliseconds::zero() && gap <= config_.max_gap_threshold;
}

TelemetryAnalyzer::KeyStateInfo& TelemetryAnalyzer::get_key_state_info(WASDKey key) noexcept {
    const auto index = key_utils::get_key_index(key);
    return key_states_[static_cast<std::size_t>(index)];
}

const TelemetryAnalyzer::KeyStateInfo& TelemetryAnalyzer::get_key_state_info(WASDKey key) const noexcept {
    const auto index = key_utils::get_key_index(key);
    return key_states_[static_cast<std::size_t>(index)];
}

} // namespace cs2::core