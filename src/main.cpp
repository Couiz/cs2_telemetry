#include "keyboard_hook.h"
#include "telemetry_analyzer.h"
#include "buffered_logger.h"
#include <iostream>
#include <csignal>
#include <string>

// Global components for signal handling
KeyboardHook* g_hook = nullptr;
TelemetryAnalyzer* g_analyzer = nullptr;
BufferedLogger* g_logger = nullptr;
DWORD g_session_start_time = 0;

// Clean shutdown signal handler
void SignalHandler(int) {
    if (g_hook) {
        std::cout << "\nShutting down telemetry...\n";

        // Stop in reverse order of initialization
        g_hook->Stop();

        if (g_analyzer && g_logger) {
            // Log session summary before shutdown
            DWORD session_duration = GetTickCount() - g_session_start_time;
            auto stats = g_analyzer->GetStats();
            g_logger->LogSessionSummary(stats, session_duration);
        }

        if (g_analyzer) {
            g_analyzer->Stop();
        }
        if (g_logger) {
            g_logger->Stop();
        }

        exit(0);
    }
}

int main(int argc, char* argv[]) {
    // Parse command line arguments
    bool headless = false;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--quiet" || arg == "--headless") {
            headless = true;
            break;
        }
    }

    // Display startup message
    if (!headless) {
        std::cout << "CS2 Counterstrafe Telemetry - High Performance Edition\n";
        std::cout << "======================================================\n";
        std::cout << "Ultra-low latency WASD monitoring for competitive play\n";
        std::cout << "Threaded architecture: <10μs hook latency, async I/O\n";
        std::cout << "Press Ctrl+C to stop and view session summary\n\n";
    }

    // Set up signal handler
    std::signal(SIGINT, SignalHandler);
    g_session_start_time = GetTickCount();

    // Create components
    KeyboardHook hook;
    TelemetryAnalyzer analyzer;
    BufferedLogger logger(headless);

    // Set global pointers for signal handler
    g_hook = &hook;
    g_analyzer = &analyzer;
    g_logger = &logger;

    // Wire up the components
    hook.SetCallback([&analyzer](WASDKey key, KeyState state, uint64_t timestamp_ns) {
        // Ultra-fast hook callback - just queue to ring buffer
        analyzer.OnKeyEvent(key, state, timestamp_ns);
    });

    // Set up logging callbacks from analyzer (with key repeat filtering)
    analyzer.SetKeyLogCallback([&logger](WASDKey key, KeyState state, uint64_t timestamp_ns) {
        // Log filtered key events (no repeats)
        logger.LogKeyEvent(key, state, timestamp_ns);
    });

    analyzer.SetAnalysisLogCallback([&logger](const AnalysisResult& result) {
        // Log analysis results from analyzer thread
        logger.LogAnalysis(result);
    });

    // Start all components
    logger.Start();
    analyzer.Start();

    if (!hook.Install()) {
        std::cerr << "Failed to install keyboard hook!\n";
        std::cerr << "Common causes:\n";
        std::cerr << "- Application not running as Administrator\n";
        std::cerr << "- Antivirus software blocking low-level hooks\n";
        std::cerr << "- Windows security settings preventing hooks\n";
        std::cerr << "\nTry running as Administrator and check antivirus settings.\n";
        return 1;
    }

    if (!headless) {
        std::cout << "Hook installed successfully - monitoring WASD keys\n";
        std::cout << "Lock-free ring buffer active, async I/O running\n\n";
    }

    // Run the message loop (blocking)
    hook.RunMessageLoop();

    // Clean shutdown (reached on PostQuitMessage)
    DWORD session_duration = GetTickCount() - g_session_start_time;
    auto stats = analyzer.GetStats();
    logger.LogSessionSummary(stats, session_duration);

    analyzer.Stop();
    logger.Stop();

    // Clear global pointers
    g_hook = nullptr;
    g_analyzer = nullptr;
    g_logger = nullptr;

    return 0;
}