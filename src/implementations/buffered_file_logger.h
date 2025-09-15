#pragma once
#include "interfaces/logger_interface.h"
#include "core/config.h"
#include <fstream>
#include <memory>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <queue>
#include <atomic>
#include <string>
#include <filesystem>

namespace cs2::implementations {

// Thread-safe buffered file logger with automatic flushing
class BufferedFileLogger final : public cs2::interfaces::ILogger {
public:
    explicit BufferedFileLogger(
        std::filesystem::path log_file_path,
        std::size_t buffer_size = 8192,
        std::chrono::milliseconds flush_interval = std::chrono::milliseconds(100));

    ~BufferedFileLogger() override;

    // Non-copyable, non-movable for safety
    BufferedFileLogger(const BufferedFileLogger&) = delete;
    BufferedFileLogger& operator=(const BufferedFileLogger&) = delete;
    BufferedFileLogger(BufferedFileLogger&&) = delete;
    BufferedFileLogger& operator=(BufferedFileLogger&&) = delete;

    // ILogger interface
    [[nodiscard]] cs2::core::VoidResult log_key_event(
        const cs2::core::KeyEvent& event) override;

    [[nodiscard]] cs2::core::VoidResult log_analysis_result(
        const cs2::core::AnalysisResult& result) override;

    [[nodiscard]] cs2::core::VoidResult log_session_summary(
        const cs2::core::SessionSummary& summary) override;

    [[nodiscard]] cs2::core::VoidResult log(
        cs2::interfaces::LogLevel level,
        std::string_view message) override;

    void flush() override;

private:
    // File management
    std::filesystem::path log_file_path_;
    std::unique_ptr<std::ofstream> file_stream_;

    // Buffering
    std::size_t buffer_size_;
    std::string write_buffer_;
    mutable std::mutex buffer_mutex_;

    // Background flushing
    std::atomic<bool> should_stop_{false};
    std::thread flush_thread_;
    std::condition_variable flush_condition_;
    std::chrono::milliseconds flush_interval_;

    // Thread-safe writing
    [[nodiscard]] cs2::core::VoidResult write_to_buffer(std::string_view content);
    [[nodiscard]] cs2::core::VoidResult ensure_file_open();
    void flush_buffer_unsafe(); // Must be called with buffer_mutex_ held
    void background_flush_worker();

    // Safe formatting helpers
    [[nodiscard]] std::string format_timestamp(cs2::core::TimePoint timestamp) const;
    [[nodiscard]] std::string format_key_event(const cs2::core::KeyEvent& event) const;
    [[nodiscard]] std::string format_analysis_result(const cs2::core::AnalysisResult& result) const;
    [[nodiscard]] std::string format_session_summary(const cs2::core::SessionSummary& summary) const;
    [[nodiscard]] std::string format_log_entry(cs2::interfaces::LogLevel level, std::string_view message) const;
};

} // namespace cs2::implementations