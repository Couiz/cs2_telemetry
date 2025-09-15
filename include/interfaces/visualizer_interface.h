#pragma once
#include "core/result.h"
#include "core/key_types.h"
#include "core/telemetry_types.h"
#include "core/config.h"
#include <memory>

namespace cs2::interfaces {

// Interface for visualization implementations
class IVisualizer {
public:
    virtual ~IVisualizer() = default;

    // Initialize the visualizer
    [[nodiscard]] virtual cs2::core::VoidResult initialize() = 0;

    // Update display with new key event
    virtual void update_display(
        cs2::core::WASDKey key,
        cs2::core::KeyState state,
        std::chrono::steady_clock::time_point timestamp) = 0;

    // Update with analysis result (for showing gaps/overlaps)
    virtual void update_analysis(const cs2::core::AnalysisResult& result) = 0;

    // Clear and cleanup
    virtual void shutdown() noexcept = 0;

    // Check if visualization is active
    [[nodiscard]] virtual bool is_active() const noexcept = 0;
};

// Factory functions for different visualizer implementations
[[nodiscard]] std::shared_ptr<IVisualizer> create_console_visualizer(
    const cs2::core::TelemetryConfig& config);

[[nodiscard]] std::shared_ptr<IVisualizer> create_null_visualizer(); // No-op implementation

} // namespace cs2::interfaces