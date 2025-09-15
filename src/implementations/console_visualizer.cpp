#include "implementations/console_visualizer.h"
#include "core/key_types.h"
#include <iostream>
#include <format>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#include <conio.h>
#endif

namespace cs2::implementations {

ConsoleVisualizer::ConsoleVisualizer(const cs2::core::TelemetryConfig& config)
    : config_(config)
    , last_analysis_time_(std::chrono::steady_clock::now()) {

    // Initialize display states
    for (auto& state : key_display_states_) {
        state.is_pressed.store(false);
        state.last_update.store(std::chrono::steady_clock::time_point{});
    }
}

cs2::core::VoidResult ConsoleVisualizer::initialize() {
    clear_screen();

    std::cout << std::format(R"(
CS2 Counterstrafe Telemetry - Real-time Visualization
=====================================================

WASD Key States:
Press keys to see real-time feedback...

Analysis Results:
(Waiting for input...)

Press Ctrl+C to stop monitoring.

)");

    is_active_.store(true);
    render_display();

    return cs2::core::Ok();
}

void ConsoleVisualizer::update_display(
    cs2::core::WASDKey key,
    cs2::core::KeyState state,
    std::chrono::steady_clock::time_point timestamp) {

    if (!is_active_.load()) {
        return;
    }

    // Update key state
    auto& display_state = get_display_state(key);
    display_state.is_pressed.store(state == cs2::core::KeyState::PRESSED);
    display_state.last_update.store(timestamp);

    // Refresh display
    render_display();
}

void ConsoleVisualizer::update_analysis(const cs2::core::AnalysisResult& result) {
    if (!is_active_.load()) {
        return;
    }

    std::lock_guard<std::mutex> lock(analysis_mutex_);

    const auto key1_char = cs2::core::key_utils::key_to_char(result.first_key);
    const auto key2_char = cs2::core::key_utils::key_to_char(result.second_key);
    const auto rating = result.get_rating_description();

    if (result.is_overlap && result.overlap_duration) {
        last_analysis_message_ = std::format("OVERLAP {}+{}: {}ms [{}]",
                                           key1_char, key2_char,
                                           result.overlap_duration->count(), rating);
    } else if (result.is_counterstrafe && result.gap_duration) {
        last_analysis_message_ = std::format("COUNTERSTRAFE {}->{}: {}ms [{}]",
                                           key1_char, key2_char,
                                           result.gap_duration->count(), rating);
    } else {
        last_analysis_message_ = std::format("ANALYSIS {},{}: [{}]",
                                           key1_char, key2_char, rating);
    }

    last_analysis_time_ = std::chrono::steady_clock::now();

    // Refresh display
    render_display();
}

void ConsoleVisualizer::shutdown() noexcept {
    is_active_.store(false);

    std::cout << "\n\nVisualization stopped.\n";
}

bool ConsoleVisualizer::is_active() const noexcept {
    return is_active_.load();
}

void ConsoleVisualizer::render_display() {
    if (!is_active_.load()) {
        return;
    }

    move_cursor_to_start();

    // Render WASD key states
    std::cout << "\rWASD Key States:\n";
    std::cout << std::format("{}  {}    {}  {}\n",
                            format_key_indicator(cs2::core::WASDKey::W),
                            format_key_indicator(cs2::core::WASDKey::A),
                            format_key_indicator(cs2::core::WASDKey::S),
                            format_key_indicator(cs2::core::WASDKey::D));

    // Render analysis results
    std::cout << "\nLatest Analysis:\n";
    std::cout << format_analysis_display() << "\n";

    std::cout.flush();
}

void ConsoleVisualizer::clear_screen() {
#ifdef _WIN32
    COORD coordScreen = {0, 0};
    DWORD cCharsWritten;
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    DWORD dwConSize;
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);

    GetConsoleScreenBufferInfo(hConsole, &csbi);
    dwConSize = static_cast<DWORD>(csbi.dwSize.X) * static_cast<DWORD>(csbi.dwSize.Y);
    FillConsoleOutputCharacter(hConsole, TEXT(' '), dwConSize, coordScreen, &cCharsWritten);
    GetConsoleScreenBufferInfo(hConsole, &csbi);
    FillConsoleOutputAttribute(hConsole, csbi.wAttributes, dwConSize, coordScreen, &cCharsWritten);
    SetConsoleCursorPosition(hConsole, coordScreen);
#else
    std::cout << "\033[2J\033[1;1H";
#endif
}

void ConsoleVisualizer::move_cursor_to_start() {
#ifdef _WIN32
    COORD coord = {0, 7}; // Move to line after header
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), coord);
#else
    std::cout << "\033[8;1H"; // Move to line 8, column 1
#endif
}

std::string ConsoleVisualizer::format_key_indicator(cs2::core::WASDKey key) const {
    const auto& state = get_display_state(key);
    const bool is_pressed = state.is_pressed.load();
    const char key_char = cs2::core::key_utils::key_to_char(key);

    if (is_pressed) {
        return std::format("[{}]", key_char);
    } else {
        return std::format(" {} ", key_char);
    }
}

std::string ConsoleVisualizer::format_analysis_display() const {
    std::lock_guard<std::mutex> lock(analysis_mutex_);

    if (last_analysis_message_.empty()) {
        return "(Waiting for movement analysis...)";
    }

    const auto now = std::chrono::steady_clock::now();
    const auto age = std::chrono::duration_cast<std::chrono::seconds>(now - last_analysis_time_);

    return std::format("{} ({}s ago)", last_analysis_message_, age.count());
}

ConsoleVisualizer::DisplayKeyState& ConsoleVisualizer::get_display_state(cs2::core::WASDKey key) noexcept {
    const auto index = cs2::core::key_utils::get_key_index(key);
    return key_display_states_[static_cast<std::size_t>(index)];
}

const ConsoleVisualizer::DisplayKeyState& ConsoleVisualizer::get_display_state(cs2::core::WASDKey key) const noexcept {
    const auto index = cs2::core::key_utils::get_key_index(key);
    return key_display_states_[static_cast<std::size_t>(index)];
}

} // namespace cs2::implementations

// Factory function implementation
namespace cs2::interfaces {

std::shared_ptr<IVisualizer> create_console_visualizer(
    const cs2::core::TelemetryConfig& config) {

    return std::make_shared<cs2::implementations::ConsoleVisualizer>(config);
}

} // namespace cs2::interfaces