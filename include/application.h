#pragma once
#include "keyboard_hook.h"
#include "telemetry_analyzer.h"
#include "buffered_logger.h"
#include "key_types.h"
#include "error.h"
#include <memory>
#include <string>

// ============================================================================
// APPLICATION - Main application orchestrator
// ============================================================================

class Application {
private:
    std::unique_ptr<KeyboardHook> hook_;
    std::unique_ptr<TelemetryAnalyzer> analyzer_;
    std::unique_ptr<BufferedLogger> logger_;
    DWORD session_start_time_;
    bool headless_;

public:
    explicit Application(bool headless = false);
    ~Application();

    // Initialize all components
    Error Initialize();

    // Run the application main loop
    void Run();

    // Shutdown all components gracefully
    Error Shutdown();

private:
    // Setup component wiring
    void SetupCallbacks();

    // Message loop implementation
    void RunMessageLoop();
};
