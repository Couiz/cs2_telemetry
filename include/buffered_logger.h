#pragma once
#include "utils.h"
#include "telemetry_analyzer.h"
#include <string>
#include <fstream>
#include <thread>
#include <atomic>
#include <queue>
#include <mutex>
#include <condition_variable>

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

    std::ofstream log_file_;
    bool headless_;
    DWORD session_start_time_;

    // Async logging
    std::thread logging_thread_;
    std::atomic<bool> running_{false};
    std::queue<LogEntry> log_queue_;
    std::mutex queue_mutex_;
    std::condition_variable queue_condition_;

    // Buffer management
    static constexpr size_t FLUSH_THRESHOLD = 50; // Events before forced flush
    static constexpr size_t FLUSH_INTERVAL_MS = 1000; // Max time before flush
    size_t pending_events_{0};

    // Logging thread main loop
    void LoggingThreadMain();

    // Process a single log entry
    void ProcessLogEntry(const LogEntry& entry);

    // Create timestamped filename
    std::string CreateTimestampedFilename();

    // Format timestamp as HH:MM:SS.mmm
    std::string FormatTimestamp(uint64_t timestamp_ns) const;

    // Add entry to queue (thread-safe)
    void QueueLogEntry(LogEntry::Type type, std::string data);
};