#include "core/config.h"
#include "core/telemetry_analyzer.h"
#include "core/result.h"
#include "interfaces/keyboard_hook_interface.h"
#include "interfaces/logger_interface.h"
#include "interfaces/visualizer_interface.h"
#include <iostream>
#include <memory>
#include <atomic>
#include <csignal>
#include <thread>
#include <chrono>
#include <format>
#include <filesystem>
#include <future>

namespace cs2 {

// Thread-safe application state
class ApplicationState {
public:
    std::atomic<bool> should_shutdown{false};
    std::atomic<bool> is_running{false};

    void request_shutdown() noexcept {
        should_shutdown.store(true);
    }

    [[nodiscard]] bool shutdown_requested() const noexcept {
        return should_shutdown.load();
    }

    void set_running(bool running) noexcept {
        is_running.store(running);
    }

    [[nodiscard]] bool running() const noexcept {
        return is_running.load();
    }
};

// Global application state (thread-safe)
ApplicationState g_app_state;

// Thread-safe signal handler
void signal_handler(int signal) noexcept {
    // Only set atomic flag - no complex operations in signal handler
    g_app_state.request_shutdown();

    // Restore default handler for subsequent signals
    std::signal(signal, SIG_DFL);
}

// Modern telemetry application
class TelemetryApplication {
public:
    explicit TelemetryApplication(cs2::core::TelemetryConfig config)
        : config_(std::move(config))
        , analyzer_(config_)
        , session_id_(generate_session_id()) {

        // Initialize components
        keyboard_hook_ = cs2::interfaces::create_keyboard_hook();

        // Create logger
        if (config_.enable_file_logging) {
            const auto log_path = create_log_file_path();
            logger_ = cs2::interfaces::create_file_logger(log_path, config_.log_buffer_size);
        } else {
            logger_ = cs2::interfaces::create_console_logger();
        }

        // Create visualizer
        if (config_.enable_visualization) {
            visualizer_ = cs2::interfaces::create_console_visualizer(config_);
        } else {
            visualizer_ = cs2::interfaces::create_null_visualizer();
        }
    }

    [[nodiscard]] cs2::core::VoidResult initialize() {
        // Initialize visualizer
        if (auto result = visualizer_->initialize(); !result) {
            return result;
        }

        // Set up keyboard hook callback
        keyboard_hook_->set_callback([this](
            cs2::core::WASDKey key,
            cs2::core::KeyState state,
            std::chrono::steady_clock::time_point timestamp) {
                handle_key_event(key, state, timestamp);
            });

        // Install keyboard hook
        if (auto result = keyboard_hook_->install(); !result) {
            return result;
        }

        // Log session start
        if (auto result = logger_->log_info("Session started: {}", session_id_); !result) {
            return result;
        }

        return cs2::core::Ok();
    }

    [[nodiscard]] cs2::core::VoidResult run() {
        g_app_state.set_running(true);

        if (!config_.enable_visualization) {
            std::cout << std::format(R"(
CS2 Counterstrafe Telemetry - Modern Edition
===========================================
Session ID: {}
Headless mode enabled - monitoring WASD input
Press Ctrl+C to stop and view session summary...

)", session_id_);
        }

        // Start message loop in background thread
        auto message_loop_future = std::async(std::launch::async, [this]() {
            return keyboard_hook_->start_message_loop();
        });

        // Main application loop
        while (!g_app_state.shutdown_requested()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));

            // Check if message loop has ended
            if (message_loop_future.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
                break;
            }
        }

        // Signal shutdown and wait for message loop to end
        keyboard_hook_->stop_message_loop();
        if (auto result = message_loop_future.get(); !result) {
            (void)logger_->log_error("Message loop ended with error: {}", result.error().message());
        }

        g_app_state.set_running(false);
        return shutdown();
    }

    [[nodiscard]] cs2::core::VoidResult shutdown() {
        // Uninstall hook
        keyboard_hook_->uninstall();

        // Shutdown visualizer
        visualizer_->shutdown();

        // Log session summary
        const auto session_end = std::chrono::steady_clock::now();
        const auto statistics = analyzer_.get_session_statistics();

        cs2::core::SessionSummary summary;
        summary.statistics = statistics;
        summary.session_start = session_start_;
        summary.session_end = session_end;
        summary.session_id = session_id_;

        if (auto result = logger_->log_session_summary(summary); !result) {
            std::cerr << std::format("Failed to log session summary: {}\n", result.error().message());
        }

        // Flush logger
        logger_->flush();

        std::cout << "\nTelemetry session ended. Check log files for detailed analysis.\n";
        return cs2::core::Ok();
    }

private:
    cs2::core::TelemetryConfig config_;
    cs2::core::TelemetryAnalyzer analyzer_;
    std::shared_ptr<cs2::interfaces::IKeyboardHook> keyboard_hook_;
    std::shared_ptr<cs2::interfaces::ILogger> logger_;
    std::shared_ptr<cs2::interfaces::IVisualizer> visualizer_;

    std::string session_id_;
    std::chrono::steady_clock::time_point session_start_{std::chrono::steady_clock::now()};

    void handle_key_event(cs2::core::WASDKey key, cs2::core::KeyState state,
                         std::chrono::steady_clock::time_point timestamp) noexcept {
        try {
            cs2::core::KeyEvent event{key, state, timestamp};

            // Log the key event
            if (auto result = logger_->log_key_event(event); !result) {
                (void)logger_->log_error("Failed to log key event: {}", result.error().message());
            }

            // Update visualizer
            visualizer_->update_display(key, state, timestamp);

            // Analyze the event
            const auto analysis_results = analyzer_.process_key_event(event);
            for (const auto& result : analysis_results) {
                // Log analysis result
                if (auto log_result = logger_->log_analysis_result(result); !log_result) {
                    (void)logger_->log_error("Failed to log analysis result: {}", log_result.error().message());
                }

                // Update visualizer with analysis
                visualizer_->update_analysis(result);
            }
        } catch (const std::exception& e) {
            // Never let exceptions escape from callback
            (void)logger_->log_error("Exception in key event handler: {}", e.what());
        } catch (...) {
            (void)logger_->log_error("Unknown exception in key event handler");
        }
    }

    [[nodiscard]] std::string generate_session_id() const {
        const auto now = std::chrono::system_clock::now();
        const auto time_t = std::chrono::system_clock::to_time_t(now);
        const auto* tm = std::localtime(&time_t);

        return std::format("cs2_session_{:04d}{:02d}{:02d}_{:02d}{:02d}{:02d}",
                          tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
                          tm->tm_hour, tm->tm_min, tm->tm_sec);
    }

    [[nodiscard]] std::filesystem::path create_log_file_path() const {
        const auto now = std::chrono::system_clock::now();
        const auto time_t = std::chrono::system_clock::to_time_t(now);
        const auto* tm = std::localtime(&time_t);

        const auto filename = std::format("cs2_telemetry_{:04d}{:02d}{:02d}_{:02d}{:02d}{:02d}.log",
                                         tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
                                         tm->tm_hour, tm->tm_min, tm->tm_sec);
        return config_.log_directory / filename;
    }
};

} // namespace cs2

int main(int argc, char* argv[]) {
    try {
        // Install signal handlers
        std::signal(SIGINT, cs2::signal_handler);
        std::signal(SIGTERM, cs2::signal_handler);

        // Parse command line arguments
        bool headless_mode = false;
        bool competitive_mode = false;

        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--headless" || arg == "--quiet") {
                headless_mode = true;
            } else if (arg == "--competitive") {
                competitive_mode = true;
            } else if (arg == "--help") {
                std::cout << R"(
CS2 Counterstrafe Telemetry - Modern Edition

Usage: cs2_telemetry [OPTIONS]

Options:
  --headless, --quiet    Disable visualization
  --competitive          Use competitive preset (stricter thresholds)
  --help                 Show this help message

Examples:
  cs2_telemetry                    # Full featured mode
  cs2_telemetry --headless         # Background monitoring only
  cs2_telemetry --competitive      # Competitive gaming mode

)";
                return 0;
            }
        }

        // Create configuration
        cs2::core::TelemetryConfig config;
        if (competitive_mode) {
            config = cs2::core::presets::competitive();
        } else if (headless_mode) {
            config = cs2::core::presets::headless();
        } else {
            config = cs2::core::presets::practice();
        }

        // Validate configuration
        if (!config.is_valid()) {
            std::cerr << "Error: Invalid configuration\n";
            return 1;
        }

        // Create and run application
        cs2::TelemetryApplication app(std::move(config));

        if (auto result = app.initialize(); !result) {
            std::cerr << std::format("Failed to initialize application: {}\n", result.error().message());
            return 1;
        }

        if (auto result = app.run(); !result) {
            std::cerr << std::format("Application error: {}\n", result.error().message());
            return 1;
        }

        return 0;

    } catch (const std::exception& e) {
        std::cerr << std::format("Fatal error: {}\n", e.what());
        return 1;
    } catch (...) {
        std::cerr << "Unknown fatal error occurred\n";
        return 1;
    }
}