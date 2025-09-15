#include "keyboard_hook.h"
#include "key_utils.h"

KeyboardHook* KeyboardHook::g_pInstance = nullptr;

KeyboardHook::KeyboardHook() : m_hHook(nullptr) {
    g_pInstance = this;
}

KeyboardHook::~KeyboardHook() {
    Uninstall();
    g_pInstance = nullptr;
}

void KeyboardHook::SetCallback(std::function<void(WASDKey, KeyState, DWORD)> pfnCallback) {
    m_pfnKeyCallback = pfnCallback;
}

bool KeyboardHook::Install() {
    m_hHook = SetWindowsHookEx(
        WH_KEYBOARD_LL,
        LowLevelKeyboardProc,
        GetModuleHandle(nullptr),
        0
    );
    return (m_hHook != nullptr);
}

void KeyboardHook::Uninstall() {
    if (m_hHook) {
        UnhookWindowsHookEx(m_hHook);
        m_hHook = nullptr;
    }
}

void KeyboardHook::MessageLoop() {
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
}

// Optimized hook procedure - minimal latency critical path
LRESULT CALLBACK KeyboardHook::LowLevelKeyboardProc(INT nCode, WPARAM wParam, LPARAM lParam) {
    // Fast path - early exit for non-HC_ACTION or non-WASD
    if (nCode != HC_ACTION || !g_pInstance || !g_pInstance->m_pfnKeyCallback) {
        return CallNextHookEx(g_pInstance ? g_pInstance->m_hHook : nullptr, nCode, wParam, lParam);
    }
    
    PKBDLLHOOKSTRUCT pKbdStruct = (PKBDLLHOOKSTRUCT)lParam;
    
    // Quick WASD check with early exit
    WASDKey eKey;
    if (!g_pInstance->IsWASDKey(pKbdStruct->vkCode, eKey)) {
        return CallNextHookEx(g_pInstance->m_hHook, nCode, wParam, lParam);
    }
    
    // Optimized state detection
    KeyState eState;
    switch (wParam) {
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            eState = KeyState::PRESSED;
            break;
        case WM_KEYUP:
        case WM_SYSKEYUP:
            eState = KeyState::RELEASED;
            break;
        default:
            return CallNextHookEx(g_pInstance->m_hHook, nCode, wParam, lParam);
    }
    
    // Use Windows timestamp instead of expensive std::chrono
    DWORD dwTimestamp = pKbdStruct->time;
    
    // Callback with minimal overhead
    g_pInstance->m_pfnKeyCallback(eKey, eState, dwTimestamp);
    
    return CallNextHookEx(g_pInstance->m_hHook, nCode, wParam, lParam);
}