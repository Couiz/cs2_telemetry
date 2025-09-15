#pragma once
#include "utils.h"
#include <windows.h>
#include <functional>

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
    static KeyboardHook* instance_;
    HHOOK hook_handle_;
    KeyCallback key_callback_;

    // Ultra-fast hook procedure - critical performance path
    static LRESULT CALLBACK LowLevelKeyboardProc(INT code, WPARAM wparam, LPARAM lparam);

    // Fast WASD key detection
    static bool IsWASDKey(DWORD vk_code, WASDKey& key);
};