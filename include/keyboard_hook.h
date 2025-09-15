#pragma once
#include <windows.h>
#include <functional>
#include "key_utils.h"

class KeyboardHook {
public:
    KeyboardHook();
    ~KeyboardHook();
    
    void SetCallback(std::function<void(WASDKey, KeyState, DWORD)> pfnCallback);
    bool Install();
    void Uninstall();
    void MessageLoop();

private:
    static LRESULT CALLBACK LowLevelKeyboardProc(INT nCode, WPARAM wParam, LPARAM lParam);
    static KeyboardHook* g_pInstance;
    
    HHOOK m_hHook;
    std::function<void(WASDKey, KeyState, DWORD)> m_pfnKeyCallback;
    
    // Optimized inline WASD detection
    inline BOOL IsWASDKey(DWORD dwVkCode, WASDKey& eKey) const {
        switch (dwVkCode) {
            case 0x57: eKey = WASDKey::W; return TRUE;
            case 0x41: eKey = WASDKey::A; return TRUE;
            case 0x53: eKey = WASDKey::S; return TRUE;
            case 0x44: eKey = WASDKey::D; return TRUE;
            default: return FALSE;
        }
    }
};