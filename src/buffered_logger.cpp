#include "buffered_logger.h"
#include <format>
#include <chrono>
#include <ctime>
#include <iostream>

using namespace KeyUtils;
using namespace TimingUtils;

BufferedLogger::BufferedLogger(bool headless)
    : headless_(headless), session_start_time_(GetTickCount()) {

    // Create timestamped log file
    std::string filename = CreateTimestampedFilename();
    log_file_.open(filename, std::ios::out | std::ios::trunc);

    if (log_file_.is_open()) {
        log_file_ << "CS2 Counterstrafe Telemetry - High Performance Edition\n";
        log_file_ << "Format: [timestamp_ms] KEY:STATE | ANALYSIS\n";
        log_file_ << "=============================================\n\n";
        log_file_.flush();
    }
}

BufferedLogger::~BufferedLogger() {
    Stop();
    if (log_file_.is_open()) {
        log_file_.close();
    }
}

void BufferedLogger::Start() {
    running_ = true;
    logging_thread_ = std::thread(&BufferedLogger::LoggingThreadMain, this);
}

void BufferedLogger::Stop() {
    running_ = false;
    queue_condition_.notify_all();

    if (logging_thread_.joinable()) {
        logging_thread_.join();
    }
}

void BufferedLogger::LogKeyEvent(WASDKey key, KeyState state, uint64_t timestamp_ns) {
    char key_char = KeyToChar(key);
    const char* state_str = (state == KeyState::PRESSED) ? "PRESS" : "RELEASE";

    std::string time_str = FormatTimestamp(timestamp_ns);
    std::string log_data = std::format("{} {}:{}\n", time_str, key_char, state_str);
    QueueLogEntry(LogEntry::KEYPRESS, std::move(log_data));
}

void BufferedLogger::LogAnalysis(const AnalysisResult& result) {
    char key1_char = KeyToChar(result.first_key);
    char key2_char = KeyToChar(result.second_key);

    // Use centralized timing utilities for consistency
    uint32_t duration_us = NsToUs(result.duration_ns);

    std::string log_data;
    if (result.type == AnalysisResult::OVERLAP) {
        log_data = std::format("    -> OVERLAP {}+{}: {}μs {}\n",
            key1_char, key2_char, duration_us, result.rating);
    } else {
        log_data = std::format("    -> GAP {}->{}: {}μs {}\n",
            key1_char, key2_char, duration_us, result.rating);
    }

    QueueLogEntry(LogEntry::ANALYSIS, std::move(log_data));
}

void BufferedLogger::LogSessionSummary(const TelemetryAnalyzer::Stats& stats, DWORD session_duration_ms) {
    DWORD session_minutes = session_duration_ms / 60000;
    DWORD session_seconds = (session_duration_ms % 60000) / 1000;

    std::string summary = "\n\n=============================================\n";
    summary += "SESSION SUMMARY\n";
    summary += "=============================================\n";
    summary += std::format("Session Duration: {}m {}s\n", session_minutes, session_seconds);
    summary += std::format("Total Counterstrafes: {}\n", stats.total_counterstrafes);
    summary += std::format("Key Overlaps (Errors): {}\n", stats.error_overlaps);
    if (stats.dropped_events > 0) {
        summary += std::format("Dropped Events: {} (buffer full)\n", stats.dropped_events);
    }
    summary += "\n";

    if (stats.total_counterstrafes > 0) {
        double excellent_pct = (stats.excellent_counterstrafes * 100.0) / stats.total_counterstrafes;
        double good_pct = (stats.good_counterstrafes * 100.0) / stats.total_counterstrafes;
        double warning_pct = (stats.warning_counterstrafes * 100.0) / stats.total_counterstrafes;

        summary += "COUNTERSTRAFE PERFORMANCE:\n";
        summary += std::format("Excellent (≤1 tick): {} ({:.1f}%)\n",
            stats.excellent_counterstrafes, excellent_pct);
        summary += std::format("Good (1 tick): {} ({:.1f}%)\n",
            stats.good_counterstrafes, good_pct);
        summary += std::format("Slow (>2 ticks): {} ({:.1f}%)\n\n",
            stats.warning_counterstrafes, warning_pct);

        if (excellent_pct >= 70) {
            summary += "RATING: PRO LEVEL - Excellent counterstrafe consistency!\n";
        } else if (excellent_pct + good_pct >= 80) {
            summary += "RATING: ADVANCED - Good counterstrafe timing overall.\n";
        } else if (excellent_pct + good_pct >= 60) {
            summary += "RATING: INTERMEDIATE - Work on faster reactions.\n";
        } else {
            summary += "RATING: BEGINNER - Focus on counterstrafe fundamentals.\n";
        }
    } else {
        summary += "No counterstrafes detected in this session.\n";
    }

    summary += "=============================================\n";

    QueueLogEntry(LogEntry::SESSION_SUMMARY, std::move(summary));
}

void BufferedLogger::LoggingThreadMain() {
    auto last_flush = std::chrono::steady_clock::now();

    while (running_) {
        std::unique_lock<std::mutex> lock(queue_mutex_);

        // Wait for events or timeout
        queue_condition_.wait_for(lock, std::chrono::milliseconds(100),
            [this] { return !log_queue_.empty() || !running_; });

        if (!running_ && log_queue_.empty()) {
            break;
        }

        // Process all queued entries
        while (!log_queue_.empty()) {
            LogEntry entry = std::move(log_queue_.front());
            log_queue_.pop();
            lock.unlock();

            ProcessLogEntry(entry);
            pending_events_++;

            lock.lock();
        }

        lock.unlock();

        // Check if we need to flush
        auto now = std::chrono::steady_clock::now();
        auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_flush).count();
        bool should_flush = (pending_events_ >= FLUSH_THRESHOLD) ||
                           (static_cast<size_t>(elapsed_ms) >= FLUSH_INTERVAL_MS);

        if (should_flush && log_file_.is_open()) {
            log_file_.flush();
            pending_events_ = 0;
            last_flush = now;
        }
    }

    // Final flush
    if (log_file_.is_open()) {
        log_file_.flush();
    }
}

void BufferedLogger::ProcessLogEntry(const LogEntry& entry) {
    if (!log_file_.is_open()) return;

    log_file_ << entry.data;

    // Also output to console if not headless
    if (!headless_ && entry.type == LogEntry::KEYPRESS) {
        std::cout << entry.data;
    }
}

std::string BufferedLogger::CreateTimestampedFilename() {
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()).count() % 1000;
    // Thread-safe alternative to std::localtime
    struct tm local_tm{};
#ifdef _WIN32
    localtime_s(&local_tm, &time_t);
#else
    localtime_r(&time_t, &local_tm);
#endif

    return std::format("cs2_telemetry_{:04d}{:02d}{:02d}_{:02d}{:02d}{:02d}_{:03d}.log",
        local_tm.tm_year + 1900, local_tm.tm_mon + 1, local_tm.tm_mday,
        local_tm.tm_hour, local_tm.tm_min, local_tm.tm_sec,
        static_cast<int>(ms));
}

std::string BufferedLogger::FormatTimestamp(uint64_t timestamp_ns) const {
    // Use centralized timing utilities for consistency
    time_t time_seconds = NsToSeconds(timestamp_ns);
    uint32_t milliseconds = NsToMillisecondComponent(timestamp_ns);
    uint32_t microseconds = NsToMicrosecondComponent(timestamp_ns);

    // Thread-safe alternative to std::localtime
    struct tm local_tm{};
#ifdef _WIN32
    localtime_s(&local_tm, &time_seconds);
#else
    localtime_r(&time_seconds, &local_tm);
#endif

    // Display with microsecond precision for competitive gaming
    return std::format("{:02d}:{:02d}:{:02d}.{:03d}.{:03d}",
        local_tm.tm_hour, local_tm.tm_min, local_tm.tm_sec, milliseconds, microseconds);
}

void BufferedLogger::QueueLogEntry(LogEntry::Type type, std::string data) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    log_queue_.emplace(LogEntry{type, std::move(data)});
    queue_condition_.notify_one();
}