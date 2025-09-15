#pragma once
#include "core/result.h"
#include "core/telemetry_types.h"
#include <string_view>
#include <memory>
#include <filesystem>

namespace cs2::interfaces {

// Logging levels for structured logging
enum class LogLevel : std::uint8_t {
    TRACE = 0,
    DEBUG = 1,
    INFO = 2,
    WARN = 3,
    LOG_ERROR = 4,
    FATAL = 5
};

// Interface for logging implementations
class ILogger {
public:
    virtual ~ILogger() = default;

    // Log a key event
    [[nodiscard]] virtual cs2::core::VoidResult log_key_event(
        const cs2::core::KeyEvent& event) = 0;

    // Log an analysis result
    [[nodiscard]] virtual cs2::core::VoidResult log_analysis_result(
        const cs2::core::AnalysisResult& result) = 0;

    // Log session summary
    [[nodiscard]] virtual cs2::core::VoidResult log_session_summary(
        const cs2::core::SessionSummary& summary) = 0;

    // Structured logging with levels
    [[nodiscard]] virtual cs2::core::VoidResult log(
        LogLevel level,
        std::string_view message) = 0;

    // Template convenience methods
    template<typename... Args>
    [[nodiscard]] cs2::core::VoidResult log_info(std::string_view fmt, Args&&... args) {
        auto result = cs2::core::safe_format(fmt, std::forward<Args>(args)...);
        if (!result) {
            return cs2::core::Err(result.error());
        }
        return log(LogLevel::INFO, *result);
    }

    template<typename... Args>
    [[nodiscard]] cs2::core::VoidResult log_error(std::string_view fmt, Args&&... args) {
        auto result = cs2::core::safe_format(fmt, std::forward<Args>(args)...);
        if (!result) {
            return cs2::core::Err(result.error());
        }
        return log(LogLevel::LOG_ERROR, *result);
    }

    // Flush any buffered content
    virtual void flush() = 0;
};

// Factory function for creating logger implementations
[[nodiscard]] std::shared_ptr<ILogger> create_file_logger(
    const std::filesystem::path& log_file_path,
    std::size_t buffer_size = 8192);

[[nodiscard]] std::shared_ptr<ILogger> create_console_logger();

// Composite logger that writes to multiple destinations
[[nodiscard]] std::shared_ptr<ILogger> create_composite_logger(
    std::vector<std::shared_ptr<ILogger>> loggers);

} // namespace cs2::interfaces