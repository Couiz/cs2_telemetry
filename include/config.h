#pragma once
#include <string>
#include <filesystem>

// ============================================================================
// CONFIGURATION SYSTEM - Compile-time and runtime configuration
// ============================================================================

// Runtime configuration structure
struct AppConfig {
    // Output configuration
    bool headless = false;
    std::string log_directory = ".";
    std::string log_filename_prefix = "cs2_telemetry";

    // Performance tuning (compile-time constants are in app_config namespace)
    bool enable_detailed_logging = true;
    bool enable_performance_stats = true;

    // Timestamp format configuration
    bool use_unix_timestamp = false; // false = ISO 8601, true = Unix microseconds

    // Analysis configuration
    bool enable_ws_analysis = false; // true = enable gap/overlap detection for W/S keys

    // Validation
    bool validate() const {
        // For help command, we don't need to validate directory existence
        return !log_filename_prefix.empty();
    }

    // Get full log path
    std::string get_log_path() const {
        namespace fs = std::filesystem;
        return (fs::path(log_directory) / (log_filename_prefix + ".log")).string();
    }
};

// Global configuration instance
class ConfigManager {
public:
    static ConfigManager& get_instance() {
        static ConfigManager instance;
        return instance;
    }

    const AppConfig& get_config() const { return m_config; }
    void set_config(const AppConfig& config) { m_config = config; }

    // Load config from command line arguments
    bool load_from_args(int argc, char* argv[]);

private:
    ConfigManager() = default;
    AppConfig m_config;
};
