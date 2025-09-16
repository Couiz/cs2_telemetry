#include "error.h"

std::string Error::to_string() const {
    if (!m_message.empty()) {
        return m_message;
    }

    switch (m_code) {
        case ErrorCode::SUCCESS:
            return "Success";
        case ErrorCode::HOOK_INSTALL_FAILED:
            return "Failed to install keyboard hook";
        case ErrorCode::TIMING_NOT_AVAILABLE:
            return "High-resolution timing not available";
        case ErrorCode::FILE_OPEN_FAILED:
            return "Failed to open file";
        case ErrorCode::BUFFER_OVERFLOW:
            return "Ring buffer overflow";
        case ErrorCode::INVALID_CONFIGURATION:
            return "Invalid configuration";
        case ErrorCode::THREAD_START_FAILED:
            return "Failed to start thread";
        case ErrorCode::UNKNOWN_ERROR:
        default:
            return "Unknown error";
    }
}
