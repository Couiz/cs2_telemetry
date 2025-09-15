#include "keyboard_hook.h"
#include <iostream>

KeyboardHook* KeyboardHook::instance_ = nullptr;

KeyboardHook::KeyboardHook() : hook_handle_(nullptr) {
    instance_ = this;
}

KeyboardHook::~KeyboardHook() {
    Uninstall();
    instance_ = nullptr;
}

void KeyboardHook::SetCallback(KeyCallback callback) {
    key_callback_ = callback;
}

bool KeyboardHook::Install() {
    // Get module handle with error checking
    HMODULE module_handle = GetModuleHandleW(nullptr);
    if (!module_handle) {
        return false;
    }

    hook_handle_ = SetWindowsHookExW(
        WH_KEYBOARD_LL,
        LowLevelKeyboardProc,
        module_handle,
        0
    );

    // Check if hook installation failed
    if (!hook_handle_) {
        // Common reasons for failure:
        // ERROR_ACCESS_DENIED (5) - Insufficient privileges
        // ERROR_INVALID_PARAMETER (87) - Invalid parameter
        // Note: We don't log here to maintain performance, but application can check return value
        DWORD error = GetLastError();
        // Print to stderr for diagnostics - safe since this is setup phase
        std::cerr << "Hook installation failed with error: " << error << std::endl;
        return false;
    }

    return true;
}

void KeyboardHook::Uninstall() {
    if (hook_handle_) {
        UnhookWindowsHookEx(hook_handle_);
        hook_handle_ = nullptr;
    }
}

void KeyboardHook::RunMessageLoop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

void KeyboardHook::Stop() {
    PostQuitMessage(0);
}

// Ultra-fast hook procedure - gaming performance critical
LRESULT CALLBACK KeyboardHook::LowLevelKeyboardProc(INT code, WPARAM wparam, LPARAM lparam) {
    // Fast path: early exit for non-action codes or no instance
    if (code != HC_ACTION || !instance_ || !instance_->key_callback_) {
        return CallNextHookEx(nullptr, code, wparam, lparam);
    }

    auto* kbd_struct = reinterpret_cast<KBDLLHOOKSTRUCT*>(lparam);

    // Quick WASD check with early exit
    WASDKey key;
    if (!IsWASDKey(kbd_struct->vkCode, key)) {
        return CallNextHookEx(instance_->hook_handle_, code, wparam, lparam);
    }

    // Fast state detection
    KeyState state;
    switch (wparam) {
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            state = KeyState::PRESSED;
            break;
        case WM_KEYUP:
        case WM_SYSKEYUP:
            state = KeyState::RELEASED;
            break;
        default:
            return CallNextHookEx(instance_->hook_handle_, code, wparam, lparam);
    }

    // Ultra-fast callback - must complete in <10μs - use nanosecond precision
    uint64_t timestamp_ns = TimingUtils::GetHighResolutionTimestamp();
    instance_->key_callback_(key, state, timestamp_ns);

    return CallNextHookEx(instance_->hook_handle_, code, wparam, lparam);
}

// Optimized WASD detection
bool KeyboardHook::IsWASDKey(DWORD vk_code, WASDKey& key) {
    switch (vk_code) {
        case 0x57: key = WASDKey::W; return true;
        case 0x41: key = WASDKey::A; return true;
        case 0x53: key = WASDKey::S; return true;
        case 0x44: key = WASDKey::D; return true;
        default: return false;
    }
}