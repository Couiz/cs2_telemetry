#include "windows_keyboard_hook.h"
#include <shared_mutex>
#include <chrono>

namespace cs2::implementations {

// Static member definitions
std::mutex WindowsKeyboardHook::instance_mutex_;
std::weak_ptr<WindowsKeyboardHook> WindowsKeyboardHook::instance_;

WindowsKeyboardHook::WindowsKeyboardHook() = default;

WindowsKeyboardHook::~WindowsKeyboardHook() {
    uninstall();
    clear_current_instance();
}

cs2::core::VoidResult WindowsKeyboardHook::install() {
    std::lock_guard<std::mutex> lock(instance_mutex_);

    if (is_installed_.load()) {
        return cs2::core::Ok();
    }

    set_as_current_instance();

    hook_handle_ = SetWindowsHookExW(
        WH_KEYBOARD_LL,
        low_level_keyboard_proc,
        GetModuleHandleW(nullptr),
        0
    );

    if (!hook_handle_) {
        clear_current_instance();
        return cs2::core::Err(cs2::core::TelemetryError::HOOK_INSTALL_FAILED);
    }

    is_installed_.store(true);
    should_stop_.store(false);
    return cs2::core::Ok();
}

void WindowsKeyboardHook::uninstall() noexcept {
    std::lock_guard<std::mutex> lock(instance_mutex_);

    if (!is_installed_.load()) {
        return;
    }

    should_stop_.store(true);

    if (hook_handle_) {
        UnhookWindowsHookEx(hook_handle_);
        hook_handle_ = nullptr;
    }

    is_installed_.store(false);
    clear_current_instance();
}

void WindowsKeyboardHook::set_callback(cs2::interfaces::KeyEventCallback callback) {
    std::unique_lock<std::shared_mutex> lock(callback_mutex_);
    callback_ = std::move(callback);
}

cs2::core::VoidResult WindowsKeyboardHook::start_message_loop() {
    if (!is_installed_.load()) {
        return cs2::core::Err(cs2::core::TelemetryError::HOOK_INSTALL_FAILED);
    }

    MSG msg{};
    while (!should_stop_.load() && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return cs2::core::Ok();
}

void WindowsKeyboardHook::stop_message_loop() noexcept {
    should_stop_.store(true);
    PostQuitMessage(0);
}

bool WindowsKeyboardHook::is_installed() const noexcept {
    return is_installed_.load();
}

LRESULT CALLBACK WindowsKeyboardHook::low_level_keyboard_proc(INT code, WPARAM wparam, LPARAM lparam) {
    // Fast path - early exit for non-action codes
    if (code != HC_ACTION) {
        return CallNextHookEx(nullptr, code, wparam, lparam);
    }

    auto instance = get_current_instance();
    if (!instance) {
        return CallNextHookEx(nullptr, code, wparam, lparam);
    }

    // Safe cast with bounds checking
    const auto* kbd_struct = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lparam);
    if (!kbd_struct) {
        return CallNextHookEx(nullptr, code, wparam, lparam);
    }

    // Extract and validate key information
    auto wasd_key = extract_wasd_key(kbd_struct->vkCode);
    if (!wasd_key) {
        return CallNextHookEx(nullptr, code, wparam, lparam);
    }

    auto key_state = extract_key_state(wparam);
    if (!key_state) {
        return CallNextHookEx(nullptr, code, wparam, lparam);
    }

    // Use high-resolution timestamp instead of Windows timestamp for consistency
    const auto timestamp = std::chrono::steady_clock::now();

    // Thread-safe callback invocation
    instance->invoke_callback_safe(*wasd_key, *key_state, timestamp);

    return CallNextHookEx(instance->hook_handle_, code, wparam, lparam);
}

std::optional<cs2::core::WASDKey> WindowsKeyboardHook::extract_wasd_key(DWORD vk_code) noexcept {
    return cs2::core::key_utils::dword_to_wasd_key(vk_code);
}

std::optional<cs2::core::KeyState> WindowsKeyboardHook::extract_key_state(WPARAM wparam) noexcept {
    switch (wparam) {
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            return cs2::core::KeyState::PRESSED;
        case WM_KEYUP:
        case WM_SYSKEYUP:
            return cs2::core::KeyState::RELEASED;
        default:
            return std::nullopt;
    }
}

std::shared_ptr<WindowsKeyboardHook> WindowsKeyboardHook::get_current_instance() noexcept {
    std::lock_guard<std::mutex> lock(instance_mutex_);
    return instance_.lock();
}

void WindowsKeyboardHook::set_as_current_instance() noexcept {
    // This method is called from within a locked context
    instance_ = std::static_pointer_cast<WindowsKeyboardHook>(shared_from_this());
}

void WindowsKeyboardHook::clear_current_instance() noexcept {
    // This method is called from within a locked context
    instance_.reset();
}

void WindowsKeyboardHook::invoke_callback_safe(
    cs2::core::WASDKey key,
    cs2::core::KeyState state,
    std::chrono::steady_clock::time_point timestamp) const noexcept {

    try {
        std::shared_lock<std::shared_mutex> lock(callback_mutex_);
        if (callback_) {
            callback_(key, state, timestamp);
        }
    } catch (...) {
        // Swallow all exceptions to prevent hook from crashing
        // In production, this could be logged to a crash reporter
    }
}

} // namespace cs2::implementations

// Factory function implementation
namespace cs2::interfaces {

std::shared_ptr<IKeyboardHook> create_keyboard_hook() {
    auto shared_hook = std::make_shared<cs2::implementations::WindowsKeyboardHook>();

    // Set as current instance for static callback access
    shared_hook->set_as_current_instance();

    return shared_hook;
}

} // namespace cs2::interfaces