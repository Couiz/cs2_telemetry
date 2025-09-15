#include "telemetry_analyzer.h"
#include "key_types.h"
#include <chrono>
#include <cmath>

using namespace KeyUtils;
using namespace TimingUtils;
using namespace app_config;

TelemetryAnalyzer::TelemetryAnalyzer() = default;

TelemetryAnalyzer::~TelemetryAnalyzer() {
    Stop();
}

void TelemetryAnalyzer::Start() {
    running_ = true;
    analysis_thread_ = std::thread(&TelemetryAnalyzer::AnalysisThreadMain, this);
}

void TelemetryAnalyzer::Stop() {
    running_ = false;
    if (analysis_thread_.joinable()) {
        analysis_thread_.join();
    }
}

void TelemetryAnalyzer::SetAnalysisLogCallback(AnalysisLogCallback callback) {
    analysis_log_callback_ = callback;
}

void TelemetryAnalyzer::SetKeyLogCallback(KeyLogCallback callback) {
    key_log_callback_ = callback;
}

// Ultra-fast lock-free key event capture
void TelemetryAnalyzer::OnKeyEvent(WASDKey key, KeyState state, uint64_t timestamp_ns) {
    size_t current_write = write_pos_.load(std::memory_order_relaxed);
    size_t next_write = (current_write + 1) % RING_BUFFER_SIZE;

    // Check if buffer is full (rare case)
    if (next_write == read_pos_.load(std::memory_order_acquire)) {
        dropped_events_++; // Track dropped events for monitoring
        return; // Drop event if buffer full - prioritize performance
    }

    // Write event to buffer
    event_buffer_[current_write] = {key, state, timestamp_ns};

    // Publish the write
    write_pos_.store(next_write, std::memory_order_release);
}

TelemetryAnalyzer::Stats TelemetryAnalyzer::GetStats() const {
    return {
        total_counterstrafes_.load(),
        excellent_counterstrafes_.load(),
        good_counterstrafes_.load(),
        warning_counterstrafes_.load(),
        error_overlaps_.load(),
        dropped_events_.load()
    };
}

// Analysis thread - processes events at ~1ms intervals
void TelemetryAnalyzer::AnalysisThreadMain() {
    while (running_) {
        size_t current_read = read_pos_.load(std::memory_order_relaxed);
        size_t current_write = write_pos_.load(std::memory_order_acquire);

        // Process all available events
        while (current_read != current_write) {
            ProcessKeyEvent(event_buffer_[current_read]);
            current_read = (current_read + 1) % RING_BUFFER_SIZE;
        }

        // Update read position
        read_pos_.store(current_read, std::memory_order_release);

        // Small sleep to prevent busy waiting
        std::this_thread::sleep_for(std::chrono::microseconds(ANALYSIS_THREAD_SLEEP_US));
    }
}

void TelemetryAnalyzer::ProcessKeyEvent(const KeyEvent& event) {
    size_t idx = GetKeyIndex(event.key);
    // Bounds check - should never happen with WASD keys but be safe
    if (idx >= pressed_.size()) return;

    if (event.state == KeyState::PRESSED && !pressed_[idx]) {
        // First press of this key - process and log it
        pressed_[idx] = true;
        press_time_[idx] = event.timestamp_ns;
        AnalyzeKeyPress(event.key, event.timestamp_ns);

        // Log this key event (first press only)
        if (key_log_callback_) {
            key_log_callback_(event.key, event.state, event.timestamp_ns);
        }

    } else if (event.state == KeyState::PRESSED && pressed_[idx]) {
        // Key repeat - ignore completely (don't log or process)
        return;

    } else if (event.state == KeyState::RELEASED && pressed_[idx]) {
        // Key released - always process and log
        pressed_[idx] = false;
        release_time_[idx] = event.timestamp_ns;

        // Log this key event (always log releases)
        if (key_log_callback_) {
            key_log_callback_(event.key, event.state, event.timestamp_ns);
        }
    }
}

void TelemetryAnalyzer::AnalyzeKeyPress(WASDKey key, uint64_t timestamp_ns) {
    auto opposite = GetOppositeKey(key);
    if (!opposite) return;

    size_t opposite_idx = GetKeyIndex(*opposite);
    // Bounds check for safety
    if (opposite_idx >= pressed_.size()) return;

    // Check for key overlap first
    if (pressed_[opposite_idx]) {
        uint64_t overlap_duration = timestamp_ns - press_time_[opposite_idx];
        if (analysis_log_callback_) {
            AnalysisResult result = {
                AnalysisResult::OVERLAP,
                *opposite, key,
                overlap_duration,
                "[ERROR: Key overlap - conflicting inputs]"
            };
            analysis_log_callback_(result);
        }
        error_overlaps_++;

    } else if (release_time_[opposite_idx] > 0 && release_time_[opposite_idx] <= timestamp_ns) {
        // Check for counterstrafe gap
        uint64_t gap_ns = timestamp_ns - release_time_[opposite_idx];
        if (gap_ns <= MAX_ANALYSIS_GAP_NS) { // Only analyze gaps under 1 second
            const char* rating = GetGapRating(gap_ns);
            if (analysis_log_callback_) {
                AnalysisResult result = {
                    AnalysisResult::GAP,
                    *opposite, key,
                    gap_ns,
                    rating
                };
                analysis_log_callback_(result);
            }

            // Reset release time after use to prevent stale data
            release_time_[opposite_idx] = 0;

            // Update performance stats using centralized utilities
            total_counterstrafes_++;
            double gap_ms = static_cast<double>(NsToMs(gap_ns));
            auto ticks = static_cast<uint32_t>(std::round(MsToTicks(gap_ms)));
            if (ticks <= 1) excellent_counterstrafes_++;
            else if (ticks <= 2) good_counterstrafes_++;
            else warning_counterstrafes_++;
        }
    }
}

const char* TelemetryAnalyzer::GetGapRating(uint64_t gap_ns) const {
    double gap_ms = static_cast<double>(NsToMs(gap_ns));
    auto ticks = static_cast<uint32_t>(std::round(MsToTicks(gap_ms)));
    if (ticks == 0) return "[PERFECT: Instant counterstrafe - frame perfect!]";
    if (ticks == 1) return "[EXCELLENT: 1-tick counterstrafe - optimal timing!]";
    if (ticks <= 2) return "[GOOD: 2-tick counterstrafe - decent timing]";
    return "[WARNING: Slow reaction - momentum continues]";
}

std::optional<WASDKey> TelemetryAnalyzer::GetOppositeKey(WASDKey key) const {
    switch (key) {
        case WASDKey::A: return WASDKey::D;
        case WASDKey::D: return WASDKey::A;
        case WASDKey::W: return WASDKey::S;
        case WASDKey::S: return WASDKey::W;
        default: return std::nullopt;
    }
}

size_t TelemetryAnalyzer::GetKeyIndex(WASDKey key) const {
    switch (key) {
        case WASDKey::W: return 0;
        case WASDKey::A: return 1;
        case WASDKey::S: return 2;
        case WASDKey::D: return 3;
        default: return SIZE_MAX;
    }
}