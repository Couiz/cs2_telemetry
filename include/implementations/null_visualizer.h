#pragma once
#include "interfaces/visualizer_interface.h"

namespace cs2::implementations {

// No-op visualizer implementation for headless mode
class NullVisualizer : public cs2::interfaces::IVisualizer {
public:
    NullVisualizer() = default;
    ~NullVisualizer() override = default;

    // Non-copyable but movable
    NullVisualizer(const NullVisualizer&) = delete;
    NullVisualizer& operator=(const NullVisualizer&) = delete;
    NullVisualizer(NullVisualizer&&) = default;
    NullVisualizer& operator=(NullVisualizer&&) = default;

    // IVisualizer interface - all no-op implementations
    [[nodiscard]] cs2::core::VoidResult initialize() override;
    void update_display(
        cs2::core::WASDKey key,
        cs2::core::KeyState state,
        std::chrono::steady_clock::time_point timestamp) override;
    void update_analysis(const cs2::core::AnalysisResult& result) override;
    void shutdown() noexcept override;
    [[nodiscard]] bool is_active() const noexcept override;
};

} // namespace cs2::implementations