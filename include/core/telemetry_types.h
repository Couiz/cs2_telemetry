#pragma once
#include "key_types.h"
#include <optional>
#include <chrono>
#include <string>

namespace cs2::core {

// Enhanced key event with stronger typing and safety
struct KeyEvent {
    WASDKey key;
    KeyState state;
    TimePoint timestamp;

    // Default construction
    KeyEvent() = default;

    // Constructor with validation
    constexpr KeyEvent(WASDKey k, KeyState s, TimePoint t) noexcept
        : key(k), state(s), timestamp(t) {}

    // Equality comparison
    [[nodiscard]] bool operator==(const KeyEvent& other) const noexcept = default;
};

// Enhanced analysis result with comprehensive information
struct AnalysisResult {
    // Timing information
    std::optional<Milliseconds> overlap_duration;
    std::optional<Milliseconds> gap_duration;

    // Keys involved
    WASDKey first_key;
    WASDKey second_key;

    // Analysis type
    bool is_counterstrafe;
    bool is_overlap;

    // Performance classification
    enum class PerformanceRating : std::uint8_t {
        PERFECT = 0,    // 0ms gap
        EXCELLENT = 1,  // ≤1 tick
        GOOD = 2,       // ≤2 ticks
        WARNING = 3,    // >2 ticks
        OVERLAP_ERROR = 4 // Overlap
    } rating;

    // Timestamps for correlation
    TimePoint analysis_timestamp;

    // Default construction
    AnalysisResult() = default;

    // Constructor for gap analysis
    static AnalysisResult create_gap_analysis(
        WASDKey first, WASDKey second,
        Milliseconds gap, TimePoint timestamp,
        std::int64_t tick_rate = 64) {

        AnalysisResult result;
        result.first_key = first;
        result.second_key = second;
        result.gap_duration = gap;
        result.is_counterstrafe = true;
        result.is_overlap = false;
        result.analysis_timestamp = timestamp;

        // Calculate performance rating based on ticks
        const auto ms_per_tick = std::chrono::duration<double, std::milli>(1000.0 / static_cast<double>(tick_rate));
        const auto ticks = gap / ms_per_tick;

        if (gap == Milliseconds::zero()) {
            result.rating = PerformanceRating::PERFECT;
        } else if (ticks <= 1.0) {
            result.rating = PerformanceRating::EXCELLENT;
        } else if (ticks <= 2.0) {
            result.rating = PerformanceRating::GOOD;
        } else {
            result.rating = PerformanceRating::WARNING;
        }

        return result;
    }

    // Constructor for overlap analysis
    static AnalysisResult create_overlap_analysis(
        WASDKey first, WASDKey second,
        Milliseconds overlap, TimePoint timestamp) {

        AnalysisResult result;
        result.first_key = first;
        result.second_key = second;
        result.overlap_duration = overlap;
        result.is_counterstrafe = false;
        result.is_overlap = true;
        result.rating = PerformanceRating::OVERLAP_ERROR;
        result.analysis_timestamp = timestamp;

        return result;
    }

    // Get human-readable rating description
    [[nodiscard]] std::string_view get_rating_description() const noexcept {
        switch (rating) {
            case PerformanceRating::PERFECT:
                return "PERFECT: Instant counterstrafe - frame perfect!";
            case PerformanceRating::EXCELLENT:
                return "EXCELLENT: 1-tick counterstrafe - optimal timing!";
            case PerformanceRating::GOOD:
                return "GOOD: 2-tick counterstrafe - decent timing";
            case PerformanceRating::WARNING:
                return "WARNING: Slow reaction - momentum continues";
            case PerformanceRating::OVERLAP_ERROR:
                return "ERROR: Key overlap - conflicting inputs";
        }
        return "UNKNOWN";
    }
};

// Session statistics with enhanced metrics
struct SessionStatistics {
    // Basic counts
    std::uint32_t total_counterstrafes{0};
    std::uint32_t total_overlaps{0};

    // Performance breakdown
    std::uint32_t perfect_counterstrafes{0};
    std::uint32_t excellent_counterstrafes{0};
    std::uint32_t good_counterstrafes{0};
    std::uint32_t warning_counterstrafes{0};

    // Timing statistics
    Milliseconds total_session_duration{0};
    std::optional<Milliseconds> best_gap;
    std::optional<Milliseconds> worst_gap;
    std::optional<Milliseconds> average_gap;

    // Update statistics with new analysis result
    void update(const AnalysisResult& result) {
        if (result.is_counterstrafe && result.gap_duration) {
            ++total_counterstrafes;

            const auto gap = *result.gap_duration;

            // Update best/worst gaps
            if (!best_gap || gap < *best_gap) {
                best_gap = gap;
            }
            if (!worst_gap || gap > *worst_gap) {
                worst_gap = gap;
            }

            // Update performance counters
            switch (result.rating) {
                case AnalysisResult::PerformanceRating::PERFECT:
                    ++perfect_counterstrafes;
                    break;
                case AnalysisResult::PerformanceRating::EXCELLENT:
                    ++excellent_counterstrafes;
                    break;
                case AnalysisResult::PerformanceRating::GOOD:
                    ++good_counterstrafes;
                    break;
                case AnalysisResult::PerformanceRating::WARNING:
                    ++warning_counterstrafes;
                    break;
                default:
                    break;
            }
        } else if (result.is_overlap) {
            ++total_overlaps;
        }
    }

    // Calculate performance percentages
    [[nodiscard]] double get_excellent_percentage() const noexcept {
        if (total_counterstrafes == 0) return 0.0;
        return (static_cast<double>(perfect_counterstrafes + excellent_counterstrafes) * 100.0)
               / total_counterstrafes;
    }

    [[nodiscard]] double get_good_percentage() const noexcept {
        if (total_counterstrafes == 0) return 0.0;
        return (static_cast<double>(good_counterstrafes) * 100.0) / total_counterstrafes;
    }

    // Get overall performance rating
    [[nodiscard]] std::string_view get_overall_rating() const noexcept {
        const auto excellent_pct = get_excellent_percentage();
        const auto good_pct = get_good_percentage();

        if (excellent_pct >= 70.0) {
            return "PRO LEVEL - Excellent counterstrafe consistency!";
        } else if (excellent_pct + good_pct >= 80.0) {
            return "ADVANCED - Good counterstrafe timing overall.";
        } else if (excellent_pct + good_pct >= 60.0) {
            return "INTERMEDIATE - Work on faster reactions.";
        } else {
            return "BEGINNER - Focus on counterstrafe fundamentals.";
        }
    }
};

// Session summary for logging
struct SessionSummary {
    SessionStatistics statistics;
    TimePoint session_start;
    TimePoint session_end;
    std::string session_id;

    [[nodiscard]] Milliseconds get_session_duration() const noexcept {
        return std::chrono::duration_cast<Milliseconds>(session_end - session_start);
    }
};

} // namespace cs2::core