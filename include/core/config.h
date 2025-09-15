#pragma once
#include <cstdint>
#include <chrono>
#include <filesystem>
#include <string>
#include <memory>

namespace cs2::core {

using namespace std::chrono_literals;

// Modern configuration system with type safety
struct TelemetryConfig {
    // CS2 Game Settings
    std::int64_t tick_rate{64};
    std::chrono::milliseconds max_gap_threshold{1000ms};

    // Performance Thresholds (in CS2 ticks)
    std::int64_t excellent_threshold_ticks{1};
    std::int64_t good_threshold_ticks{2};

    // File Settings
    std::filesystem::path log_directory{"."};
    std::string log_filename_pattern{"cs2_telemetry_{:%Y%m%d_%H%M%S}.log"};
    bool enable_file_logging{true};
    std::size_t log_buffer_size{8192};

    // Visualization Settings
    bool enable_visualization{true};
    std::chrono::milliseconds visualization_update_rate{16ms}; // 60 FPS
    std::size_t key_history_size{10};

    // Threading Settings
    bool enable_background_logging{true};
    std::size_t worker_thread_count{1};

    // Safety Settings
    std::size_t max_buffer_size{4096};
    std::chrono::seconds session_timeout{3600s}; // 1 hour max session

    // Validation
    [[nodiscard]] bool is_valid() const noexcept {
        return tick_rate > 0
            && max_gap_threshold > 0ms
            && excellent_threshold_ticks >= 0
            && good_threshold_ticks >= excellent_threshold_ticks
            && log_buffer_size > 0
            && key_history_size > 0
            && max_buffer_size >= 256
            && session_timeout > 0s;
    }

    // Computed properties
    [[nodiscard]] std::chrono::duration<double, std::milli> ms_per_tick() const noexcept {
        return std::chrono::duration<double, std::milli>(1000.0 / static_cast<double>(tick_rate));
    }

    [[nodiscard]] std::chrono::milliseconds excellent_threshold_ms() const noexcept {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            excellent_threshold_ticks * ms_per_tick());
    }

    [[nodiscard]] std::chrono::milliseconds good_threshold_ms() const noexcept {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            good_threshold_ticks * ms_per_tick());
    }
};

// Configuration builder with fluent interface
class ConfigBuilder {
public:
    ConfigBuilder() = default;

    ConfigBuilder& tick_rate(std::int64_t rate) {
        config_.tick_rate = rate;
        return *this;
    }

    ConfigBuilder& max_gap_threshold(std::chrono::milliseconds threshold) {
        config_.max_gap_threshold = threshold;
        return *this;
    }

    ConfigBuilder& enable_visualization(bool enable) {
        config_.enable_visualization = enable;
        return *this;
    }

    ConfigBuilder& log_directory(std::filesystem::path directory) {
        config_.log_directory = std::move(directory);
        return *this;
    }

    ConfigBuilder& key_history_size(std::size_t size) {
        config_.key_history_size = size;
        return *this;
    }

    [[nodiscard]] TelemetryConfig build() const {
        return config_;
    }

private:
    TelemetryConfig config_;
};

// Default configurations for different use cases
namespace presets {

[[nodiscard]] inline TelemetryConfig competitive() {
    return ConfigBuilder()
        .tick_rate(64)
        .max_gap_threshold(500ms)
        .enable_visualization(true)
        .key_history_size(10)
        .build();
}

[[nodiscard]] inline TelemetryConfig practice() {
    return ConfigBuilder()
        .tick_rate(64)
        .max_gap_threshold(1000ms)
        .enable_visualization(true)
        .key_history_size(20)
        .build();
}

[[nodiscard]] inline TelemetryConfig headless() {
    return ConfigBuilder()
        .tick_rate(64)
        .max_gap_threshold(1000ms)
        .enable_visualization(false)
        .key_history_size(5)
        .build();
}

} // namespace presets

} // namespace cs2::core