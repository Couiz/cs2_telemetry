#include "implementations/null_visualizer.h"

namespace cs2::implementations {

cs2::core::VoidResult NullVisualizer::initialize() {
    // No-op: always succeeds
    return cs2::core::Ok();
}

void NullVisualizer::update_display(
    cs2::core::WASDKey /*key*/,
    cs2::core::KeyState /*state*/,
    std::chrono::steady_clock::time_point /*timestamp*/) {
    // No-op: discard input
}

void NullVisualizer::update_analysis(const cs2::core::AnalysisResult& /*result*/) {
    // No-op: discard analysis results
}

void NullVisualizer::shutdown() noexcept {
    // No-op: nothing to clean up
}

bool NullVisualizer::is_active() const noexcept {
    // Always inactive since it does nothing
    return false;
}

} // namespace cs2::implementations

// Factory function implementation
namespace cs2::interfaces {

std::shared_ptr<IVisualizer> create_null_visualizer() {
    return std::make_shared<cs2::implementations::NullVisualizer>();
}

} // namespace cs2::interfaces