#pragma once
#include "core/result.h"
#include "core/key_types.h"
#include <functional>
#include <memory>

namespace cs2::interfaces {

// Modern callback type with strong typing
using KeyEventCallback = std::function<void(cs2::core::WASDKey, cs2::core::KeyState, std::chrono::steady_clock::time_point)>;

// Interface for keyboard hook implementations
class IKeyboardHook {
public:
    virtual ~IKeyboardHook() = default;

    // Install the keyboard hook
    [[nodiscard]] virtual cs2::core::VoidResult install() = 0;

    // Uninstall the keyboard hook
    virtual void uninstall() noexcept = 0;

    // Set the callback for key events
    virtual void set_callback(KeyEventCallback callback) = 0;

    // Start the message loop (blocking)
    [[nodiscard]] virtual cs2::core::VoidResult start_message_loop() = 0;

    // Stop the message loop
    virtual void stop_message_loop() noexcept = 0;

    // Check if hook is currently installed
    [[nodiscard]] virtual bool is_installed() const noexcept = 0;
};

// Factory function for creating platform-specific implementations
[[nodiscard]] std::shared_ptr<IKeyboardHook> create_keyboard_hook();

} // namespace cs2::interfaces