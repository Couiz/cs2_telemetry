#pragma once
#include "interfaces/logger_interface.h"
#include <mutex>

namespace cs2::implementations {

// Thread-safe console logger implementation
class ConsoleLogger : public cs2::interfaces::ILogger {
public:
    ConsoleLogger() = default;
    ~ConsoleLogger() override = default;

    // Non-copyable but movable
    ConsoleLogger(const ConsoleLogger&) = delete;
    ConsoleLogger& operator=(const ConsoleLogger&) = delete;
    ConsoleLogger(ConsoleLogger&&) = default;
    ConsoleLogger& operator=(ConsoleLogger&&) = default;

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
    mutable std::mutex console_mutex_;

    // Formatting helpers
    [[nodiscard]] std::string format_timestamp(cs2::core::TimePoint timestamp) const;
    [[nodiscard]] std::string format_key_event(const cs2::core::KeyEvent& event) const;
    [[nodiscard]] std::string format_analysis_result(const cs2::core::AnalysisResult& result) const;
    [[nodiscard]] std::string format_session_summary(const cs2::core::SessionSummary& summary) const;
    [[nodiscard]] std::string format_log_entry(cs2::interfaces::LogLevel level, std::string_view message) const;

    // Thread-safe output
    void write_to_console(std::string_view content);
};

} // namespace cs2::implementations