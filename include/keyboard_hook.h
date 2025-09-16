#pragma once
#include "utils.h"
#include "key_types.h"
#include <windows.h>
#include <functional>

// RAII wrapper for Windows hook handle
class HookHandle {
private:
    HHOOK m_handle;

public:
    HookHandle(HHOOK h = nullptr) noexcept : m_handle(h) {}
    ~HookHandle() noexcept {
        if (m_handle) {
            UnhookWindowsHookEx(m_handle);
        }
    }

    // Move-only type
    HookHandle(HookHandle&& other) noexcept : m_handle(other.m_handle) {
        other.m_handle = nullptr;
    }

    HookHandle& operator=(HookHandle&& other) noexcept {
        if (this != &other) {
            if (m_handle) {
                UnhookWindowsHookEx(m_handle);
            }
            m_handle = other.m_handle;
            other.m_handle = nullptr;
        }
        return *this;
    }

    // Disable copy
    HookHandle(const HookHandle&) = delete;
    HookHandle& operator=(const HookHandle&) = delete;

    // Accessors
    operator HHOOK() const noexcept { return m_handle; }
    HHOOK get() const noexcept { return m_handle; }
    bool valid() const noexcept { return m_handle != nullptr; }

    // Reset with new handle
    void reset(HHOOK h = nullptr) noexcept {
        if (m_handle) {
            UnhookWindowsHookEx(m_handle);
        }
        m_handle = h;
    }
};

// Ultra-fast keyboard hook for competitive gaming
// Design: Minimal latency, lock-free callback
class KeyboardHook {
public:
    using KeyCallback = std::function<void(WASDKey, KeyState, uint64_t)>;

    KeyboardHook();
    ~KeyboardHook();

    // Install the low-level keyboard hook
    bool Install();

    // Remove the keyboard hook
    void Uninstall();

    // Set the callback for key events (must be ultra-fast)
    void SetCallback(KeyCallback callback);

    // Run the Windows message loop (blocking)
    void RunMessageLoop();

    // Stop the message loop
    void Stop();

private:
    static KeyboardHook* s_instance;
    HookHandle m_hook_handle;
    KeyCallback m_key_callback;

    // Ultra-fast hook procedure - critical performance path
    static LRESULT CALLBACK LowLevelKeyboardProc(INT code, WPARAM wparam, LPARAM lparam);

    // Fast WASD key detection
    static bool IsWASDKey(DWORD vk_code, WASDKey& key);
};