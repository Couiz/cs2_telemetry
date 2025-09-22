#include "buffered_logger.h"
#include "key_types.h"
#include "config.h"
#include <format>
#include <chrono>
#include <ctime>
#include <iostream>

using namespace KeyUtils;
using namespace TimingUtils;
using namespace app_config;

BufferedLogger::BufferedLogger(bool headless)
    : m_headless(headless), m_session_start_time(GetTickCount()) {

    // Create timestamped log file with RAII management
    std::string filename = CreateTimestampedFilename();
    if (m_log_file.open(filename)) {
        const auto& config = ConfigManager::get_instance().get_config();

        m_log_file << "CS2 Counterstrafe Telemetry - High Performance Edition\n";
        if (config.use_unix_timestamp) {
            m_log_file << "Format: [unix_microseconds] KEY:STATE | ANALYSIS\n";
        } else {
            m_log_file << "Format: [timestamp_iso] KEY:STATE | ANALYSIS\n";
        }
        m_log_file << "=============================================\n\n";
        m_log_file.flush();
    } else if (!m_headless) {
        std::cerr << "Warning: Failed to create log file: " << filename << std::endl;
    }
}

BufferedLogger::~BufferedLogger() {
    Stop();
    // LogFile destructor will automatically clean up
}

void BufferedLogger::Start() {
    m_running = true;
    m_logging_thread = std::thread(&BufferedLogger::LoggingThreadMain, this);
}

void BufferedLogger::Stop() {
    m_running = false;
    m_queue_condition.notify_all();

    if (m_logging_thread.joinable()) {
        m_logging_thread.join();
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

    // Convert nanoseconds to milliseconds with 3 decimal places for readability
    double duration_ms = static_cast<double>(result.duration_ns) / app_config::NS_PER_MILLISECOND;

    std::string log_data;
    if (result.type == AnalysisResult::OVERLAP) {
        log_data = std::format("    -> OVERLAP {}+{}: {:.3f}ms {}\n",
            key1_char, key2_char, duration_ms, result.rating);
    } else {
        log_data = std::format("    -> GAP {}->{}: {:.3f}ms {}\n",
            key1_char, key2_char, duration_ms, result.rating);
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

    while (m_running) {
        std::unique_lock<std::mutex> lock(m_queue_mutex);

        // Wait for events or timeout
        m_queue_condition.wait_for(lock, std::chrono::milliseconds(LOG_FLUSH_INTERVAL_MS),
            [this] { return !m_log_queue.empty() || !m_running; });

        if (!m_running && m_log_queue.empty()) {
            break;
        }

        // Process all queued entries
        while (!m_log_queue.empty()) {
            LogEntry entry = std::move(m_log_queue.front());
            m_log_queue.pop();
            lock.unlock();

            ProcessLogEntry(entry);
            m_pending_events++;

            lock.lock();
        }

        lock.unlock();

        // Check if we need to flush
        auto now = std::chrono::steady_clock::now();
        auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_flush).count();
        bool should_flush = (m_pending_events >= LOG_FLUSH_THRESHOLD) ||
                           (static_cast<size_t>(elapsed_ms) >= LOG_FLUSH_INTERVAL_MS);

        if (should_flush && m_log_file.is_open()) {
            m_log_file.flush();
            m_pending_events = 0;
            last_flush = now;
        }
    }

    // Final flush
    if (m_log_file.is_open()) {
        m_log_file.flush();
    }
}

void BufferedLogger::ProcessLogEntry(const LogEntry& entry) {
    if (!m_log_file.is_open()) return;

    m_log_file << entry.data;

    // Also output to console if not headless
    if (!m_headless) {
        std::cout << entry.data;
    }
}

std::string BufferedLogger::CreateTimestampedFilename() {
    auto now = std::chrono::system_clock::now();
    auto time_val = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()).count() % 1000;
    // Thread-safe alternative to std::localtime
    struct tm local_tm{};
#ifdef _WIN32
    localtime_s(&local_tm, &time_val);
#else
    localtime_r(&time_val, &local_tm);
#endif

    return std::format("cs2_telemetry_{:04d}{:02d}{:02d}_{:02d}{:02d}{:02d}_{:03d}.log",
        local_tm.tm_year + 1900, local_tm.tm_mon + 1, local_tm.tm_mday,
        local_tm.tm_hour, local_tm.tm_min, local_tm.tm_sec,
        static_cast<int>(ms));
}

std::string BufferedLogger::FormatTimestamp(uint64_t timestamp_ns) const {
    const auto& config = ConfigManager::get_instance().get_config();

    if (config.use_unix_timestamp) {
        // Unix timestamp in microseconds (simple numeric format)
        uint64_t microseconds = timestamp_ns / 1000ULL;
        return std::format("{}", microseconds);
    } else {
        // Use centralized timing utilities for consistency
        time_t time_val = NsToSeconds(timestamp_ns);
        uint32_t milliseconds = NsToMillisecondComponent(timestamp_ns);
        uint32_t microseconds = NsToMicrosecondComponent(timestamp_ns);

        // Thread-safe alternative to std::localtime
        struct tm local_tm{};
#ifdef _WIN32
        localtime_s(&local_tm, &time_val);
#else
        localtime_r(&time_val, &local_tm);
#endif

        // Display with ISO 8601 format for better readability and tool compatibility
        return std::format("{:04d}-{:02d}-{:02d}T{:02d}:{:02d}:{:02d}.{:06d}",
            local_tm.tm_year + 1900, local_tm.tm_mon + 1, local_tm.tm_mday,
            local_tm.tm_hour, local_tm.tm_min, local_tm.tm_sec, milliseconds * 1000 + microseconds);
    }
}

void BufferedLogger::QueueLogEntry(LogEntry::Type type, std::string data) {
    std::lock_guard<std::mutex> lock(m_queue_mutex);
    m_log_queue.emplace(LogEntry{type, std::move(data)});
    m_queue_condition.notify_one();
}