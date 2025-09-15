#pragma once
#include "interfaces/keyboard_hook_interface.h"
#include "core/result.h"
#include "core/key_types.h"
#include <windows.h>
#include <atomic>
#include <mutex>
#include <shared_mutex>
#include <memory>

namespace cs2::implementations {

// Thread-safe Windows keyboard hook implementation
class WindowsKeyboardHook final : public cs2::interfaces::IKeyboardHook,
                                 public std::enable_shared_from_this<WindowsKeyboardHook> {
public:
    WindowsKeyboardHook();
    ~WindowsKeyboardHook() override;

    // Friend function for factory access
    friend std::shared_ptr<cs2::interfaces::IKeyboardHook> cs2::interfaces::create_keyboard_hook();

    // Non-copyable, non-movable for safety
    WindowsKeyboardHook(const WindowsKeyboardHook&) = delete;
    WindowsKeyboardHook& operator=(const WindowsKeyboardHook&) = delete;
    WindowsKeyboardHook(WindowsKeyboardHook&&) = delete;
    WindowsKeyboardHook& operator=(WindowsKeyboardHook&&) = delete;

    // IKeyboardHook interface
    [[nodiscard]] cs2::core::VoidResult install() override;
    void uninstall() noexcept override;
    void set_callback(cs2::interfaces::KeyEventCallback callback) override;
    [[nodiscard]] cs2::core::VoidResult start_message_loop() override;
    void stop_message_loop() noexcept override;
    [[nodiscard]] bool is_installed() const noexcept override;

private:
    // Thread-safe singleton management
    static std::mutex instance_mutex_;
    static std::weak_ptr<WindowsKeyboardHook> instance_;

    // Hook state
    HHOOK hook_handle_{nullptr};
    std::atomic<bool> is_installed_{false};
    std::atomic<bool> should_stop_{false};

    // Callback management with thread safety
    mutable std::shared_mutex callback_mutex_;
    cs2::interfaces::KeyEventCallback callback_;

    // Static hook procedure
    static LRESULT CALLBACK low_level_keyboard_proc(INT code, WPARAM wparam, LPARAM lparam);

    // Safe key detection
    [[nodiscard]] static std::optional<cs2::core::WASDKey> extract_wasd_key(DWORD vk_code) noexcept;
    [[nodiscard]] static std::optional<cs2::core::KeyState> extract_key_state(WPARAM wparam) noexcept;

    // Instance management for singleton
    static std::shared_ptr<WindowsKeyboardHook> get_current_instance() noexcept;
    void set_as_current_instance() noexcept;
    void clear_current_instance() noexcept;

    // Thread-safe callback invocation
    void invoke_callback_safe(cs2::core::WASDKey key, cs2::core::KeyState state,
                             std::chrono::steady_clock::time_point timestamp) const noexcept;
};

} // namespace cs2::implementations