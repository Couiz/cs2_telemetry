#include "application.h"
#include <iostream>
#include <atomic>

// External declaration of shutdown flag from main.cpp
extern std::atomic<bool> g_shutdown_requested;

Application::Application(bool headless)
    : m_session_start_time(GetTickCount()), m_headless(headless) {
    m_hook = std::make_unique<KeyboardHook>();
    m_analyzer = std::make_unique<TelemetryAnalyzer>();
    m_logger = std::make_unique<BufferedLogger>(m_headless);
}

Application::~Application() {
    Shutdown();
}

Error Application::Initialize() {
    if (!m_logger || !m_analyzer || !m_hook) {
        return Error::invalid_config("Components not properly initialized");
    }

    m_logger->Start();
    m_analyzer->Start();

    SetupCallbacks();

    if (!m_hook->Install()) {
        return Error::hook_install_failed("Keyboard hook installation failed");
    }

    return Error::success();
}

void Application::SetupCallbacks() {
    // Ultra-fast hook callback - just queue to ring buffer
    m_hook->SetCallback([this](WASDKey key, KeyState state, uint64_t timestamp_ns) {
        if (m_analyzer) {
            m_analyzer->OnKeyEvent(key, state, timestamp_ns);
        }
    });

    // Set up logging callbacks from analyzer (with key repeat filtering)
    m_analyzer->SetKeyLogCallback([this](WASDKey key, KeyState state, uint64_t timestamp_ns) {
        // Log filtered key events (no repeats)
        if (m_logger) {
            m_logger->LogKeyEvent(key, state, timestamp_ns);
        }
    });

    m_analyzer->SetAnalysisLogCallback([this](const AnalysisResult& result) {
        // Log analysis results from analyzer thread
        if (m_logger) {
            m_logger->LogAnalysis(result);
        }
    });
}

void Application::Run() {
    if (!m_hook) return;

    if (!m_headless) {
        std::cout << "Hook installed successfully - monitoring WASD keys\n";
        std::cout << "Lock-free ring buffer active, async I/O running\n\n";
    }

    RunMessageLoop();
}

void Application::RunMessageLoop() {
    while (!g_shutdown_requested && m_hook) {
        MSG msg{};
        if (GetMessageW(&msg, nullptr, 0, 0) <= 0) {
            break; // WM_QUIT or error
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

Error Application::Shutdown() {
    if (!m_headless) {
        std::cout << "\nShutting down telemetry...\n";
    }

    // Stop in reverse order of initialization
    if (m_hook) {
        m_hook->Stop();
    }

    // Log session summary before stopping analyzer/logger
    if (m_analyzer && m_logger) {
        DWORD session_duration = GetTickCount() - m_session_start_time;
        auto stats = m_analyzer->GetStats();
        m_logger->LogSessionSummary(stats, session_duration);
    }

    if (m_analyzer) {
        m_analyzer->Stop();
    }
    if (m_logger) {
        m_logger->Stop();
    }

    return Error::success();
}
