#include "buffered_file_logger.h"
#include <format>
#include <iomanip>
#include <sstream>

namespace cs2::implementations {

BufferedFileLogger::BufferedFileLogger(
    std::filesystem::path log_file_path,
    std::size_t buffer_size,
    std::chrono::milliseconds flush_interval)
    : log_file_path_(std::move(log_file_path))
    , buffer_size_(buffer_size)
    , flush_interval_(flush_interval) {

    write_buffer_.reserve(buffer_size_);

    // Start background flush thread
    flush_thread_ = std::thread(&BufferedFileLogger::background_flush_worker, this);
}

BufferedFileLogger::~BufferedFileLogger() {
    should_stop_.store(true);
    flush_condition_.notify_all();

    if (flush_thread_.joinable()) {
        flush_thread_.join();
    }

    // Final flush
    flush();
}

cs2::core::VoidResult BufferedFileLogger::log_key_event(const cs2::core::KeyEvent& event) {
    const auto formatted = format_key_event(event);
    return write_to_buffer(formatted);
}

cs2::core::VoidResult BufferedFileLogger::log_analysis_result(const cs2::core::AnalysisResult& result) {
    const auto formatted = format_analysis_result(result);
    return write_to_buffer(formatted);
}

cs2::core::VoidResult BufferedFileLogger::log_session_summary(const cs2::core::SessionSummary& summary) {
    const auto formatted = format_session_summary(summary);
    return write_to_buffer(formatted);
}

cs2::core::VoidResult BufferedFileLogger::log(cs2::interfaces::LogLevel level, std::string_view message) {
    const auto formatted = format_log_entry(level, message);
    return write_to_buffer(formatted);
}

void BufferedFileLogger::flush() {
    std::lock_guard<std::mutex> lock(buffer_mutex_);
    flush_buffer_unsafe();
}

cs2::core::VoidResult BufferedFileLogger::write_to_buffer(std::string_view content) {
    std::lock_guard<std::mutex> lock(buffer_mutex_);

    // Prevent buffer overflow
    if (write_buffer_.size() + content.size() > buffer_size_) {
        flush_buffer_unsafe();
    }

    // Double-check after flush
    if (write_buffer_.size() + content.size() > buffer_size_) {
        return cs2::core::Err(cs2::core::TelemetryError::BUFFER_OVERFLOW_PREVENTED);
    }

    write_buffer_.append(content);
    return cs2::core::Ok();
}

cs2::core::VoidResult BufferedFileLogger::ensure_file_open() {
    if (file_stream_ && file_stream_->is_open()) {
        return cs2::core::Ok();
    }

    // Create directory if it doesn't exist
    std::error_code ec;
    std::filesystem::create_directories(log_file_path_.parent_path(), ec);
    if (ec) {
        return cs2::core::Err(cs2::core::TelemetryError::FILE_OPEN_FAILED);
    }

    file_stream_ = std::make_unique<std::ofstream>(
        log_file_path_,
        std::ios::out | std::ios::app
    );

    if (!file_stream_->is_open()) {
        return cs2::core::Err(cs2::core::TelemetryError::FILE_OPEN_FAILED);
    }

    // Write header if file is new
    if (std::filesystem::file_size(log_file_path_, ec) == 0 && !ec) {
        *file_stream_ << "CS2 Counterstrafe Telemetry Log\n";
        *file_stream_ << "Format: [timestamp] EVENT | ANALYSIS\n";
        *file_stream_ << std::string(50, '=') << "\n\n";
    }

    return cs2::core::Ok();
}

void BufferedFileLogger::flush_buffer_unsafe() {
    if (write_buffer_.empty()) {
        return;
    }

    auto result = ensure_file_open();
    if (!result) {
        // Log error but don't throw - we don't want to crash the application
        return;
    }

    *file_stream_ << write_buffer_;
    file_stream_->flush();
    write_buffer_.clear();
}

void BufferedFileLogger::background_flush_worker() {
    std::unique_lock<std::mutex> lock(buffer_mutex_);

    while (!should_stop_.load()) {
        // Wait for flush interval or stop signal
        flush_condition_.wait_for(lock, flush_interval_, [this] {
            return should_stop_.load();
        });

        if (!write_buffer_.empty()) {
            flush_buffer_unsafe();
        }
    }

    // Final flush
    flush_buffer_unsafe();
}

std::string BufferedFileLogger::format_timestamp(cs2::core::TimePoint timestamp) const {
    const auto time_since_epoch = timestamp.time_since_epoch();
    const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(time_since_epoch);
    return std::format("[{:010d}]", milliseconds.count());
}

std::string BufferedFileLogger::format_key_event(const cs2::core::KeyEvent& event) const {
    const auto timestamp_str = format_timestamp(event.timestamp);
    const auto key_char = cs2::core::key_utils::key_to_char(event.key);
    const auto state_str = cs2::core::key_utils::key_state_to_string(event.state);

    return std::format("{} {}:{}\n", timestamp_str, key_char, state_str);
}

std::string BufferedFileLogger::format_analysis_result(const cs2::core::AnalysisResult& result) const {
    const auto key1_char = cs2::core::key_utils::key_to_char(result.first_key);
    const auto key2_char = cs2::core::key_utils::key_to_char(result.second_key);
    const auto rating = result.get_rating_description();

    if (result.is_overlap && result.overlap_duration) {
        return std::format("    -> OVERLAP {}+{}: {}ms [{}]\n",
                          key1_char, key2_char,
                          result.overlap_duration->count(), rating);
    } else if (result.is_counterstrafe && result.gap_duration) {
        return std::format("    -> GAP {}->{}: {}ms [{}]\n",
                          key1_char, key2_char,
                          result.gap_duration->count(), rating);
    }

    return std::format("    -> ANALYSIS {},{}: [{}]\n",
                      key1_char, key2_char, rating);
}

std::string BufferedFileLogger::format_session_summary(const cs2::core::SessionSummary& summary) const {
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

std::string BufferedFileLogger::format_log_entry(cs2::interfaces::LogLevel level, std::string_view message) const {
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

std::shared_ptr<ILogger> create_file_logger(
    const std::filesystem::path& log_file_path,
    std::size_t buffer_size) {

    return std::make_shared<cs2::implementations::BufferedFileLogger>(
        log_file_path, buffer_size);
}

} // namespace cs2::interfaces