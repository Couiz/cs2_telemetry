#include "application.h"
#include <iostream>
#include <atomic>

// External declaration of shutdown flag from main.cpp
extern std::atomic<bool> g_shutdown_requested;

Application::Application(bool headless)
    : session_start_time_(GetTickCount()), headless_(headless) {
    hook_ = std::make_unique<KeyboardHook>();
    analyzer_ = std::make_unique<TelemetryAnalyzer>();
    logger_ = std::make_unique<BufferedLogger>(headless_);
}

Application::~Application() {
    Shutdown();
}

Error Application::Initialize() {
    if (!logger_ || !analyzer_ || !hook_) {
        return Error::invalid_config("Components not properly initialized");
    }

    logger_->Start();
    analyzer_->Start();

    SetupCallbacks();

    if (!hook_->Install()) {
        return Error::hook_install_failed("Keyboard hook installation failed");
    }

    return Error::success();
}

void Application::SetupCallbacks() {
    // Ultra-fast hook callback - just queue to ring buffer
    hook_->SetCallback([this](WASDKey key, KeyState state, uint64_t timestamp_ns) {
        if (analyzer_) {
            analyzer_->OnKeyEvent(key, state, timestamp_ns);
        }
    });

    // Set up logging callbacks from analyzer (with key repeat filtering)
    analyzer_->SetKeyLogCallback([this](WASDKey key, KeyState state, uint64_t timestamp_ns) {
        // Log filtered key events (no repeats)
        if (logger_) {
            logger_->LogKeyEvent(key, state, timestamp_ns);
        }
    });

    analyzer_->SetAnalysisLogCallback([this](const AnalysisResult& result) {
        // Log analysis results from analyzer thread
        if (logger_) {
            logger_->LogAnalysis(result);
        }
    });
}

void Application::Run() {
    if (!hook_) return;

    if (!headless_) {
        std::cout << "Hook installed successfully - monitoring WASD keys\n";
        std::cout << "Lock-free ring buffer active, async I/O running\n\n";
    }

    RunMessageLoop();
}

void Application::RunMessageLoop() {
    while (!g_shutdown_requested && hook_) {
        MSG msg{};
        if (GetMessageW(&msg, nullptr, 0, 0) <= 0) {
            break; // WM_QUIT or error
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

Error Application::Shutdown() {
    if (!headless_) {
        std::cout << "\nShutting down telemetry...\n";
    }

    // Stop in reverse order of initialization
    if (hook_) {
        hook_->Stop();
    }

    // Log session summary before stopping analyzer/logger
    if (analyzer_ && logger_) {
        DWORD session_duration = GetTickCount() - session_start_time_;
        auto stats = analyzer_->GetStats();
        logger_->LogSessionSummary(stats, session_duration);
    }

    if (analyzer_) {
        analyzer_->Stop();
    }
    if (logger_) {
        logger_->Stop();
    }

    return Error::success();
}
