#include "implementations/console_logger.h"
#include "core/key_types.h"
#include <iostream>
#include <format>

namespace cs2::implementations {

cs2::core::VoidResult ConsoleLogger::log_key_event(const cs2::core::KeyEvent& event) {
    const auto formatted = format_key_event(event);
    write_to_console(formatted);
    return cs2::core::Ok();
}

cs2::core::VoidResult ConsoleLogger::log_analysis_result(const cs2::core::AnalysisResult& result) {
    const auto formatted = format_analysis_result(result);
    write_to_console(formatted);
    return cs2::core::Ok();
}

cs2::core::VoidResult ConsoleLogger::log_session_summary(const cs2::core::SessionSummary& summary) {
    const auto formatted = format_session_summary(summary);
    write_to_console(formatted);
    return cs2::core::Ok();
}

cs2::core::VoidResult ConsoleLogger::log(cs2::interfaces::LogLevel level, std::string_view message) {
    const auto formatted = format_log_entry(level, message);
    write_to_console(formatted);
    return cs2::core::Ok();
}

void ConsoleLogger::flush() {
    std::lock_guard<std::mutex> lock(console_mutex_);
    std::cout.flush();
}

void ConsoleLogger::write_to_console(std::string_view content) {
    std::lock_guard<std::mutex> lock(console_mutex_);
    std::cout << content;
}

std::string ConsoleLogger::format_timestamp(cs2::core::TimePoint timestamp) const {
    const auto time_since_epoch = timestamp.time_since_epoch();
    const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(time_since_epoch);
    return std::format("[{:010d}]", milliseconds.count());
}

std::string ConsoleLogger::format_key_event(const cs2::core::KeyEvent& event) const {
    const auto timestamp_str = format_timestamp(event.timestamp);
    const auto key_char = cs2::core::key_utils::key_to_char(event.key);
    const auto state_str = cs2::core::key_utils::key_state_to_string(event.state);

    return std::format("{} {}:{}\n", timestamp_str, key_char, state_str);
}

std::string ConsoleLogger::format_analysis_result(const cs2::core::AnalysisResult& result) const {
    const auto key1_char = cs2::core::key_utils::key_to_char(result.first_key);
    const auto key2_char = cs2::core::key_utils::key_to_char(result.second_key);
    const auto rating = result.get_rating_description();

    if (result.is_overlap && result.overlap_duration) {
        return std::format("    -> OVERLAP {}+{}: {}ms [{}]\n",
                          key1_char, key2_char,
                          result.overlap_duration->count(), rating);
    } else if (result.is_counterstrafe && result.gap_duration) {
        return std::format("    -> COUNTERSTRAFE {}->{}: {}ms [{}]\n",
                          key1_char, key2_char,
                          result.gap_duration->count(), rating);
    }

    return std::format("    -> ANALYSIS {},{}: [{}]\n",
                      key1_char, key2_char, rating);
}

std::string ConsoleLogger::format_session_summary(const cs2::core::SessionSummary& summary) const {
    const auto duration = summary.get_session_duration();
    const auto minutes = std::chrono::duration_cast<std::chrono::minutes>(duration);
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(duration) % 60;

    const auto& stats = summary.statistics;

    return std::format(R"(

{}
SESSION SUMMARY
{}
Session Duration: {}m {}s
Total Counterstrafes: {}
Key Overlaps (Errors): {}

COUNTERSTRAFE PERFORMANCE:
Perfect (0ms): {} ({:.1f}%)
Excellent (≤1 tick): {} ({:.1f}%)
Good (≤2 ticks): {} ({:.1f}%)
Slow (>2 ticks): {} ({:.1f}%)

RATING: {}
{}

)",
        std::string(50, '='),
        std::string(50, '='),
        minutes.count(), seconds.count(),
        stats.total_counterstrafes,
        stats.total_overlaps,
        stats.perfect_counterstrafes,
        stats.total_counterstrafes > 0 ? (stats.perfect_counterstrafes * 100.0 / stats.total_counterstrafes) : 0.0,
        stats.excellent_counterstrafes,
        stats.total_counterstrafes > 0 ? (stats.excellent_counterstrafes * 100.0 / stats.total_counterstrafes) : 0.0,
        stats.good_counterstrafes,
        stats.total_counterstrafes > 0 ? (stats.good_counterstrafes * 100.0 / stats.total_counterstrafes) : 0.0,
        stats.warning_counterstrafes,
        stats.total_counterstrafes > 0 ? (stats.warning_counterstrafes * 100.0 / stats.total_counterstrafes) : 0.0,
        stats.get_overall_rating(),
        std::string(50, '='));
}

std::string ConsoleLogger::format_log_entry(cs2::interfaces::LogLevel level, std::string_view message) const {
    const auto timestamp = std::chrono::steady_clock::now();
    const auto timestamp_str = format_timestamp(timestamp);

    std::string_view level_str;
    switch (level) {
        case cs2::interfaces::LogLevel::TRACE: level_str = "TRACE"; break;
        case cs2::interfaces::LogLevel::DEBUG: level_str = "DEBUG"; break;
        case cs2::interfaces::LogLevel::INFO:  level_str = "INFO";  break;
        case cs2::interfaces::LogLevel::WARN:  level_str = "WARN";  break;
        case cs2::interfaces::LogLevel::LOG_ERROR: level_str = "ERROR"; break;
        case cs2::interfaces::LogLevel::FATAL: level_str = "FATAL"; break;
    }

    return std::format("{} [{}] {}\n", timestamp_str, level_str, message);
}

} // namespace cs2::implementations

// Factory function implementation
namespace cs2::interfaces {

std::shared_ptr<ILogger> create_console_logger() {
    return std::make_shared<cs2::implementations::ConsoleLogger>();
}

} // namespace cs2::interfaces