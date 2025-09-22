#include "config.h"
#include <iostream>
#include <string>

bool ConfigManager::load_from_args(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];

        if (arg == "--quiet" || arg == "--headless") {
            m_config.headless = true;
        }
        else if (arg == "--log-dir" && i + 1 < argc) {
            m_config.log_directory = argv[++i];
        }
        else if (arg == "--log-prefix" && i + 1 < argc) {
            m_config.log_filename_prefix = argv[++i];
        }
        else if (arg == "--no-detailed-logging") {
            m_config.enable_detailed_logging = false;
        }
        else if (arg == "--no-performance-stats") {
            m_config.enable_performance_stats = false;
        }
        else if (arg == "--unix-timestamp") {
            m_config.use_unix_timestamp = true;
        }
        else if (arg == "--enable-ws-analysis") {
            m_config.enable_ws_analysis = true;
        }
        else if (arg == "--help" || arg == "-h") {
            std::cout << "CS2 Counterstrafe Telemetry - High Performance Edition\n";
            std::cout << "\nUsage: " << argv[0] << " [options]\n";
            std::cout << "\nOptions:\n";
            std::cout << "  --headless, --quiet     Run without console output\n";
            std::cout << "  --log-dir <path>        Set log directory (default: current)\n";
            std::cout << "  --log-prefix <prefix>   Set log filename prefix (default: cs2_telemetry)\n";
            std::cout << "  --no-detailed-logging   Disable detailed key event logging\n";
            std::cout << "  --no-performance-stats  Disable performance statistics\n";
            std::cout << "  --unix-timestamp        Use Unix microsecond timestamps instead of ISO 8601\n";
            std::cout << "  --enable-ws-analysis    Enable gap/overlap detection for W/S keys\n";
            std::cout << "  --help, -h              Show this help message\n";
            std::cout << "\nPress Ctrl+C to stop and view session summary\n";
            return false; // Don't continue execution when help is shown
        }
    }

    return m_config.validate();
}
