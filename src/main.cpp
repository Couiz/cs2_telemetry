#include "application.h"
#include "config.h"
#include "error.h"
#include <iostream>
#include <csignal>
#include <atomic>

// Thread-safe shutdown flag
std::atomic<bool> g_shutdown_requested{false};

// Clean shutdown signal handler
void SignalHandler(int) {
    g_shutdown_requested = true;
}

int main(int argc, char* argv[]) {
    // Load configuration from command line arguments
    ConfigManager& config_manager = ConfigManager::get_instance();
    if (!config_manager.load_from_args(argc, argv)) {
        // load_from_args returns false if help was shown, exit gracefully
        return 0;
    }

    const AppConfig& config = config_manager.get_config();

    // Display startup message (unless headless)
    if (!config.headless) {
        std::cout << "CS2 Counterstrafe Telemetry - High Performance Edition\n";
        std::cout << "======================================================\n";
        std::cout << "Ultra-low latency WASD monitoring for competitive play\n";
        std::cout << "Threaded architecture: <10us hook latency, async I/O\n";
        std::cout << "Press Ctrl+C to stop and view session summary\n\n";
    }

    // Set up signal handler for clean shutdown
    std::signal(SIGINT, SignalHandler);

    // Create and run application with configuration
    Application app(config.headless);

    Error init_error = app.Initialize();
    if (init_error) {
        std::cerr << "Failed to initialize application: " << init_error.to_string() << "\n";
        std::cerr << "Common causes:\n";
        std::cerr << "- Application not running as Administrator\n";
        std::cerr << "- Antivirus software blocking low-level hooks\n";
        std::cerr << "- Windows security settings preventing hooks\n";
        std::cerr << "\nTry running as Administrator and check antivirus settings.\n";
        return 1;
    }

    // Run the application (blocking until shutdown)
    app.Run();

    // Shutdown with error handling
    Error shutdown_error = app.Shutdown();
    if (shutdown_error) {
        std::cerr << "Warning: Error during shutdown: " << shutdown_error.to_string() << "\n";
        return 1;
    }

    return 0;
}