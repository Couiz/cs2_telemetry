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
    std::unique_ptr<KeyboardHook> m_hook;
    std::unique_ptr<TelemetryAnalyzer> m_analyzer;
    std::unique_ptr<BufferedLogger> m_logger;
    DWORD m_session_start_time;
    bool m_headless;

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
