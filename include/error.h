#pragma once
#include <string>
#include <system_error>

// ============================================================================
// ERROR HANDLING - Lightweight error reporting for production
// ============================================================================

enum class ErrorCode {
    SUCCESS = 0,
    HOOK_INSTALL_FAILED,
    TIMING_NOT_AVAILABLE,
    FILE_OPEN_FAILED,
    BUFFER_OVERFLOW,
    INVALID_CONFIGURATION,
    THREAD_START_FAILED,
    UNKNOWN_ERROR
};

class Error {
public:
    Error() = default;
    Error(ErrorCode code) : code_(code) {}
    Error(ErrorCode code, std::string message)
        : code_(code), message_(std::move(message)) {}

    // Conversion to bool for error checking
    explicit operator bool() const noexcept { return code_ != ErrorCode::SUCCESS; }

    // Accessors
    ErrorCode code() const noexcept { return code_; }
    const std::string& message() const noexcept { return message_; }

    // Static error creation for performance
    static Error success() { return Error(ErrorCode::SUCCESS); }
    static Error hook_install_failed(std::string details = "") {
        return Error(ErrorCode::HOOK_INSTALL_FAILED,
                    "Failed to install keyboard hook: " + details);
    }
    static Error timing_not_available() {
        return Error(ErrorCode::TIMING_NOT_AVAILABLE,
                    "High-resolution timing not available");
    }
    static Error file_open_failed(const std::string& filename) {
        return Error(ErrorCode::FILE_OPEN_FAILED,
                    "Failed to open file: " + filename);
    }
    static Error invalid_config(const std::string& details) {
        return Error(ErrorCode::INVALID_CONFIGURATION,
                    "Invalid configuration: " + details);
    }

    // Get human-readable error message
    std::string to_string() const;

private:
    ErrorCode code_ = ErrorCode::SUCCESS;
    std::string message_;
};

// Helper macros for performance-critical code (no overhead in success case)
#define RETURN_IF_ERROR(expr) \
    do { \
        auto result = (expr); \
        if (result) return result; \
    } while(0)

#define LOG_ERROR_IF(condition, error) \
    do { \
        if (condition) { \
            /* Error logging would go here */ \
            return error; \
        } \
    } while(0)
