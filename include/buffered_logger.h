#pragma once
#include "utils.h"
#include "key_types.h"
#include "telemetry_analyzer.h"
#include <string>
#include <fstream>
#include <thread>
#include <atomic>
#include <queue>
#include <mutex>
#include <condition_variable>

// Import config constants for cleaner code
using namespace app_config;

// Async buffered logger - zero impact on hook performance
class BufferedLogger {
public:
    BufferedLogger(bool headless = false);
    ~BufferedLogger();

    // Start the logging thread
    void Start();

    // Stop the logging thread
    void Stop();

    // Log a key event (called from analysis thread)
    void LogKeyEvent(WASDKey key, KeyState state, uint64_t timestamp_ns);

    // Log an analysis result (called from analysis thread)
    void LogAnalysis(const AnalysisResult& result);

    // Write session summary (called at shutdown)
    void LogSessionSummary(const TelemetryAnalyzer::Stats& stats, DWORD session_duration_ms);

private:
    struct LogEntry {
        enum Type { KEYPRESS, ANALYSIS, SESSION_SUMMARY };
        Type type;
        std::string data;
    };

    // RAII file wrapper for better resource management
    class LogFile {
    private:
        std::ofstream m_file;
        std::string m_filename;

    public:
        LogFile() = default;
        ~LogFile() noexcept {
            if (m_file.is_open()) {
                m_file.flush();
                m_file.close();
            }
        }

        // Move-only type
        LogFile(LogFile&& other) noexcept : m_file(std::move(other.m_file)), m_filename(std::move(other.m_filename)) {}
        LogFile& operator=(LogFile&& other) noexcept {
            if (this != &other) {
                if (m_file.is_open()) {
                    m_file.close();
                }
                m_file = std::move(other.m_file);
                m_filename = std::move(other.m_filename);
            }
            return *this;
        }

        // Disable copy
        LogFile(const LogFile&) = delete;
        LogFile& operator=(const LogFile&) = delete;

        bool open(const std::string& filename) {
            m_filename = filename;
            m_file.open(filename, std::ios::out | std::ios::trunc);
            return m_file.is_open();
        }

        bool is_open() const noexcept { return m_file.is_open(); }
        void flush() { if (m_file.is_open()) m_file.flush(); }
        void close() noexcept { if (m_file.is_open()) m_file.close(); }

        template<typename T>
        std::ofstream& operator<<(const T& data) {
            if (m_file.is_open()) {
                m_file << data;
            }
            return m_file;
        }

        std::ofstream& stream() { return m_file; }
        const std::string& filename() const noexcept { return m_filename; }
    };

    LogFile m_log_file;
    bool m_headless;
    DWORD m_session_start_time;

    // Async logging
    std::thread m_logging_thread;
    std::atomic<bool> m_running{false};
    std::queue<LogEntry> m_log_queue;
    std::mutex m_queue_mutex;
    std::condition_variable m_queue_condition;

    // Buffer management
    size_t m_pending_events{0};

    // Logging thread main loop
    void LoggingThreadMain();

    // Process a single log entry
    void ProcessLogEntry(const LogEntry& entry);

    // Create timestamped filename
    std::string CreateTimestampedFilename();

    // Format timestamp as ISO 8601 (YYYY-MM-DDTHH:MM:SS.ssssss)
    std::string FormatTimestamp(uint64_t timestamp_ns) const;

    // Add entry to queue (thread-safe)
    void QueueLogEntry(LogEntry::Type type, std::string data);
};