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
        std::ofstream file_;
        std::string filename_;

    public:
        LogFile() = default;
        ~LogFile() noexcept {
            if (file_.is_open()) {
                file_.flush();
                file_.close();
            }
        }

        // Move-only type
        LogFile(LogFile&& other) noexcept : file_(std::move(other.file_)), filename_(std::move(other.filename_)) {}
        LogFile& operator=(LogFile&& other) noexcept {
            if (this != &other) {
                if (file_.is_open()) {
                    file_.close();
                }
                file_ = std::move(other.file_);
                filename_ = std::move(other.filename_);
            }
            return *this;
        }

        // Disable copy
        LogFile(const LogFile&) = delete;
        LogFile& operator=(const LogFile&) = delete;

        bool open(const std::string& filename) {
            filename_ = filename;
            file_.open(filename, std::ios::out | std::ios::trunc);
            return file_.is_open();
        }

        bool is_open() const noexcept { return file_.is_open(); }
        void flush() { if (file_.is_open()) file_.flush(); }
        void close() noexcept { if (file_.is_open()) file_.close(); }

        template<typename T>
        std::ofstream& operator<<(const T& data) {
            if (file_.is_open()) {
                file_ << data;
            }
            return file_;
        }

        std::ofstream& stream() { return file_; }
        const std::string& filename() const noexcept { return filename_; }
    };

    LogFile log_file_;
    bool headless_;
    DWORD session_start_time_;

    // Async logging
    std::thread logging_thread_;
    std::atomic<bool> running_{false};
    std::queue<LogEntry> log_queue_;
    std::mutex queue_mutex_;
    std::condition_variable queue_condition_;

    // Buffer management
    size_t pending_events_{0};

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