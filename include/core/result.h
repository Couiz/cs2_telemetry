#pragma once
#include <system_error>
#include <string>
#include <format>
#include <variant>
#include <utility>

namespace cs2::core {

// Modern error handling using C++23 std::expected pattern
enum class TelemetryError {
    SUCCESS = 0,
    HOOK_INSTALL_FAILED,
    HOOK_UNINSTALL_FAILED,
    FILE_OPEN_FAILED,
    FILE_WRITE_FAILED,
    INVALID_KEY_CODE,
    THREAD_START_FAILED,
    INVALID_CONFIGURATION,
    BUFFER_OVERFLOW_PREVENTED,
    INSUFFICIENT_PERMISSIONS
};

class TelemetryErrorCategory : public std::error_category {
public:
    [[nodiscard]] const char* name() const noexcept override {
        return "telemetry";
    }

    [[nodiscard]] std::string message(int ev) const override {
        switch (static_cast<TelemetryError>(ev)) {
            case TelemetryError::SUCCESS:
                return "Success";
            case TelemetryError::HOOK_INSTALL_FAILED:
                return "Failed to install keyboard hook";
            case TelemetryError::HOOK_UNINSTALL_FAILED:
                return "Failed to uninstall keyboard hook";
            case TelemetryError::FILE_OPEN_FAILED:
                return "Failed to open log file";
            case TelemetryError::FILE_WRITE_FAILED:
                return "Failed to write to log file";
            case TelemetryError::INVALID_KEY_CODE:
                return "Invalid key code received";
            case TelemetryError::THREAD_START_FAILED:
                return "Failed to start worker thread";
            case TelemetryError::INVALID_CONFIGURATION:
                return "Invalid configuration parameters";
            case TelemetryError::BUFFER_OVERFLOW_PREVENTED:
                return "Buffer overflow prevented";
            case TelemetryError::INSUFFICIENT_PERMISSIONS:
                return "Insufficient permissions (run as administrator)";
            default:
                return "Unknown telemetry error";
        }
    }
};

inline const TelemetryErrorCategory& telemetry_category() {
    static TelemetryErrorCategory category;
    return category;
}

inline std::error_code make_error_code(TelemetryError e) {
    return std::error_code{static_cast<int>(e), telemetry_category()};
}

// Modern result type using C++20 compatible implementation
template<typename T>
class Result {
private:
    std::variant<T, std::error_code> data_;

public:
    // Constructors
    Result(T&& value) : data_(std::forward<T>(value)) {}
    Result(const T& value) : data_(value) {}
    Result(std::error_code error) : data_(error) {}

    // Success/failure checking
    [[nodiscard]] bool has_value() const noexcept {
        return std::holds_alternative<T>(data_);
    }

    [[nodiscard]] explicit operator bool() const noexcept {
        return has_value();
    }

    // Value access
    [[nodiscard]] T& value() & {
        return std::get<T>(data_);
    }

    [[nodiscard]] const T& value() const & {
        return std::get<T>(data_);
    }

    [[nodiscard]] T&& value() && {
        return std::get<T>(std::move(data_));
    }

    [[nodiscard]] T& operator*() & {
        return value();
    }

    [[nodiscard]] const T& operator*() const & {
        return value();
    }

    [[nodiscard]] T&& operator*() && {
        return std::move(*this).value();
    }

    // Error access
    [[nodiscard]] const std::error_code& error() const {
        return std::get<std::error_code>(data_);
    }
};

// Specialization for void type
template<>
class Result<void> {
private:
    std::variant<std::monostate, std::error_code> data_;

public:
    // Constructors
    Result() : data_(std::monostate{}) {}
    Result(std::error_code error) : data_(error) {}

    // Success/failure checking
    [[nodiscard]] bool has_value() const noexcept {
        return std::holds_alternative<std::monostate>(data_);
    }

    [[nodiscard]] explicit operator bool() const noexcept {
        return has_value();
    }

    // Error access
    [[nodiscard]] const std::error_code& error() const {
        return std::get<std::error_code>(data_);
    }
};

// Void result type for operations that don't return values
using VoidResult = Result<void>;

// Helper function to create success result
template<typename T>
inline Result<T> Ok(T&& value) {
    return Result<T>(std::forward<T>(value));
}

// Helper function to create success result for void operations
inline VoidResult Ok() {
    return VoidResult{};
}

// Helper function to create error result
template<typename T>
inline Result<T> Err(TelemetryError error) {
    return Result<T>(make_error_code(error));
}

inline VoidResult Err(TelemetryError error) {
    return VoidResult(make_error_code(error));
}

template<typename T>
inline Result<T> Err(std::error_code error) {
    return Result<T>(error);
}

inline VoidResult Err(std::error_code error) {
    return VoidResult(error);
}

// Safe string formatting with bounds checking
template<typename... Args>
[[nodiscard]] Result<std::string> safe_format(std::string_view fmt, Args&&... args) {
    try {
        return Ok(std::vformat(fmt, std::make_format_args(args...)));
    } catch (const std::exception&) {
        return Err<std::string>(TelemetryError::BUFFER_OVERFLOW_PREVENTED);
    }
}

} // namespace cs2::core