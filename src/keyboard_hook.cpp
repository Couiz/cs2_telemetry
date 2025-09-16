#include "keyboard_hook.h"
#include "key_types.h"
#include <iostream>

KeyboardHook* KeyboardHook::s_instance = nullptr;

KeyboardHook::KeyboardHook() {
    s_instance = this;
}

KeyboardHook::~KeyboardHook() {
    // HookHandle destructor will automatically clean up
    s_instance = nullptr;
}

void KeyboardHook::SetCallback(KeyCallback callback) {
    m_key_callback = callback;
}

bool KeyboardHook::Install() {
    // Get module handle with error checking
    HMODULE module_handle = GetModuleHandleW(nullptr);
    if (!module_handle) {
        return false;
    }

    HHOOK raw_handle = SetWindowsHookExW(
        WH_KEYBOARD_LL,
        LowLevelKeyboardProc,
        module_handle,
        0
    );

    // Check if hook installation failed
    if (!raw_handle) {
        // Common reasons for failure:
        // ERROR_ACCESS_DENIED (5) - Insufficient privileges
        // ERROR_INVALID_PARAMETER (87) - Invalid parameter
        DWORD error = GetLastError();
        std::cerr << "Hook installation failed with error: " << error << std::endl;
        return false;
    }

    // Transfer ownership to RAII wrapper
    m_hook_handle.reset(raw_handle);
    return true;
}

void KeyboardHook::Uninstall() {
    // RAII wrapper will automatically clean up when reset
    m_hook_handle.reset();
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
    if (code != HC_ACTION || !s_instance || !s_instance->m_key_callback) {
        return CallNextHookEx(nullptr, code, wparam, lparam);
    }

    auto* kbd_struct = reinterpret_cast<KBDLLHOOKSTRUCT*>(lparam);

    // Quick WASD check with early exit
    WASDKey key;
    if (!IsWASDKey(kbd_struct->vkCode, key)) {
        return CallNextHookEx(s_instance->m_hook_handle.get(), code, wparam, lparam);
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
            return CallNextHookEx(s_instance->m_hook_handle.get(), code, wparam, lparam);
    }

    // Ultra-fast callback - must complete in <10μs - use nanosecond precision
    auto timestamp_opt = TimingUtils::GetHighResolutionTimestamp();
    uint64_t timestamp_ns = timestamp_opt.value_or(TimingUtils::GetFallbackTimestamp());
    s_instance->m_key_callback(key, state, timestamp_ns);

    return CallNextHookEx(s_instance->m_hook_handle.get(), code, wparam, lparam);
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