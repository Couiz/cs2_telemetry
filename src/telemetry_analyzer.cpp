#include "telemetry_analyzer.h"
#include "key_types.h"
#include "config.h"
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
    m_running = true;
    m_analysis_thread = std::thread(&TelemetryAnalyzer::AnalysisThreadMain, this);
}

void TelemetryAnalyzer::Stop() {
    m_running = false;
    if (m_analysis_thread.joinable()) {
        m_analysis_thread.join();
    }
}

void TelemetryAnalyzer::SetAnalysisLogCallback(AnalysisLogCallback callback) {
    m_analysis_log_callback = callback;
}

void TelemetryAnalyzer::SetKeyLogCallback(KeyLogCallback callback) {
    m_key_log_callback = callback;
}

// Ultra-fast lock-free key event capture
void TelemetryAnalyzer::OnKeyEvent(WASDKey key, KeyState state, uint64_t timestamp_ns) {
    size_t current_write = m_write_pos.load(std::memory_order_relaxed);
    size_t next_write = (current_write + 1) % RING_BUFFER_SIZE;

    // Check if buffer is full (rare case)
    if (next_write == m_read_pos.load(std::memory_order_acquire)) {
        m_dropped_events++; // Track dropped events for monitoring
        return; // Drop event if buffer full - prioritize performance
    }

    // Write event to buffer
    m_event_buffer[current_write] = {key, state, timestamp_ns};

    // Publish the write
    m_write_pos.store(next_write, std::memory_order_release);
}

TelemetryAnalyzer::Stats TelemetryAnalyzer::GetStats() const {
    return {
        m_total_counterstrafes.load(),
        m_excellent_counterstrafes.load(),
        m_good_counterstrafes.load(),
        m_warning_counterstrafes.load(),
        m_error_overlaps.load(),
        m_dropped_events.load()
    };
}

// Analysis thread - processes events at ~1ms intervals
void TelemetryAnalyzer::AnalysisThreadMain() {
    while (m_running) {
        size_t current_read = m_read_pos.load(std::memory_order_relaxed);
        size_t current_write = m_write_pos.load(std::memory_order_acquire);

        // Process all available events
        while (current_read != current_write) {
            ProcessKeyEvent(m_event_buffer[current_read]);
            current_read = (current_read + 1) % RING_BUFFER_SIZE;
        }

        // Update read position
        m_read_pos.store(current_read, std::memory_order_release);

        // Small sleep to prevent busy waiting
        std::this_thread::sleep_for(std::chrono::microseconds(ANALYSIS_THREAD_SLEEP_US));
    }
}

void TelemetryAnalyzer::ProcessKeyEvent(const KeyEvent& event) {
    size_t idx = GetKeyIndex(event.key);
    // Bounds check - should never happen with WASD keys but be safe
    if (idx >= m_pressed.size()) return;

    if (event.state == KeyState::PRESSED && !m_pressed[idx]) {
        // First press of this key - process and log it
        m_pressed[idx] = true;
        m_press_time[idx] = event.timestamp_ns;
        AnalyzeKeyPress(event.key, event.timestamp_ns);

        // Log this key event (first press only)
        if (m_key_log_callback) {
            m_key_log_callback(event.key, event.state, event.timestamp_ns);
        }

    } else if (event.state == KeyState::PRESSED && m_pressed[idx]) {
        // Key repeat - ignore completely (don't log or process)
        return;

    } else if (event.state == KeyState::RELEASED && m_pressed[idx]) {
        // Key released - always process and log
        m_pressed[idx] = false;
        m_release_time[idx] = event.timestamp_ns;

        // Log this key event (always log releases)
        if (m_key_log_callback) {
            m_key_log_callback(event.key, event.state, event.timestamp_ns);
        }
    }
}

void TelemetryAnalyzer::AnalyzeKeyPress(WASDKey key, uint64_t timestamp_ns) {
    auto opposite = GetOppositeKey(key);
    if (!opposite) return;

    // Check if WS analysis is disabled and this is a W/S key pair
    const auto& config = ConfigManager::get_instance().get_config();
    if (!config.enable_ws_analysis &&
        ((key == WASDKey::W && *opposite == WASDKey::S) ||
         (key == WASDKey::S && *opposite == WASDKey::W))) {
        return; // Skip analysis for W/S keys when disabled
    }

    size_t opposite_idx = GetKeyIndex(*opposite);
    // Bounds check for safety
    if (opposite_idx >= m_pressed.size()) return;

    // Check for key overlap first
    if (m_pressed[opposite_idx]) {
        uint64_t overlap_duration = timestamp_ns - m_press_time[opposite_idx];
        if (m_analysis_log_callback) {
            AnalysisResult result = {
                AnalysisResult::OVERLAP,
                *opposite, key,
                overlap_duration,
                "[ERROR: Key overlap - conflicting inputs]"
            };
            m_analysis_log_callback(result);
        }
        m_error_overlaps++;

    } else if (m_release_time[opposite_idx] > 0 && m_release_time[opposite_idx] <= timestamp_ns) {
        // Check for counterstrafe gap
        uint64_t gap_ns = timestamp_ns - m_release_time[opposite_idx];
        if (gap_ns <= MAX_ANALYSIS_GAP_NS) { // Only analyze gaps under 1 second
            const char* rating = GetGapRating(gap_ns);
            if (m_analysis_log_callback) {
                AnalysisResult result = {
                    AnalysisResult::GAP,
                    *opposite, key,
                    gap_ns,
                    rating
                };
                m_analysis_log_callback(result);
            }

            // Reset release time after use to prevent stale data
            m_release_time[opposite_idx] = 0;

            // Update performance stats using centralized utilities
            m_total_counterstrafes++;
            double gap_ms = static_cast<double>(NsToMs(gap_ns));
            auto ticks = static_cast<uint32_t>(std::round(MsToTicks(gap_ms)));
            if (ticks <= 1) m_excellent_counterstrafes++;
            else if (ticks <= 2) m_good_counterstrafes++;
            else m_warning_counterstrafes++;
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