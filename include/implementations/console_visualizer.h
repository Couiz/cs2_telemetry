#pragma once
#include "interfaces/visualizer_interface.h"
#include "core/config.h"
#include <atomic>
#include <mutex>
#include <chrono>
#include <array>

namespace cs2::implementations {

// Console-based real-time visualizer for WASD states and analysis
class ConsoleVisualizer : public cs2::interfaces::IVisualizer {
public:
    explicit ConsoleVisualizer(const cs2::core::TelemetryConfig& config);
    ~ConsoleVisualizer() override = default;

    // Non-copyable but movable
    ConsoleVisualizer(const ConsoleVisualizer&) = delete;
    ConsoleVisualizer& operator=(const ConsoleVisualizer&) = delete;
    ConsoleVisualizer(ConsoleVisualizer&&) = default;
    ConsoleVisualizer& operator=(ConsoleVisualizer&&) = default;

    // IVisualizer interface
    [[nodiscard]] cs2::core::VoidResult initialize() override;
    void update_display(
        cs2::core::WASDKey key,
        cs2::core::KeyState state,
        std::chrono::steady_clock::time_point timestamp) override;
    void update_analysis(const cs2::core::AnalysisResult& result) override;
    void shutdown() noexcept override;
    [[nodiscard]] bool is_active() const noexcept override;

private:
    cs2::core::TelemetryConfig config_;
    std::atomic<bool> is_active_{false};

    // Thread-safe key state tracking for display
    struct DisplayKeyState {
        std::atomic<bool> is_pressed{false};
        std::atomic<std::chrono::steady_clock::time_point> last_update{std::chrono::steady_clock::time_point{}};
    };

    std::array<DisplayKeyState, 4> key_display_states_;

    // Recent analysis results (protected by mutex)
    mutable std::mutex analysis_mutex_;
    std::string last_analysis_message_;
    std::chrono::steady_clock::time_point last_analysis_time_;

    // Display formatting
    void render_display();
    void clear_screen();
    void move_cursor_to_start();
    [[nodiscard]] std::string format_key_indicator(cs2::core::WASDKey key) const;
    [[nodiscard]] std::string format_analysis_display() const;

    // Utility methods
    [[nodiscard]] DisplayKeyState& get_display_state(cs2::core::WASDKey key) noexcept;
    [[nodiscard]] const DisplayKeyState& get_display_state(cs2::core::WASDKey key) const noexcept;
};

} // namespace cs2::implementations