#pragma once
#include "keyboard_hook.h"
#include "key_utils.h"
#include <windows.h>
#include <iostream>
#include <deque>
#include <string>
#include <queue>
#include <thread>
#include <atomic>
#include <mutex>
#include <cstdint>

struct KeyHistoryEntry {
    WASDKey key;
    KeyState state;
    int64_t relative_timestamp_ms;  // Relative to session start
};

class WASDVisualizer {
public:
    WASDVisualizer();
    ~WASDVisualizer();
    
    void Initialize(bool enable_visualization = true);
    void UpdateDisplay(WASDKey key, KeyState state, int64_t relative_timestamp);
    void Clear();
    void Stop();

private:
    HANDLE console_handle;
    COORD original_cursor_pos;
    bool w_active, a_active, s_active, d_active;
    std::deque<KeyHistoryEntry> key_history;
    static const int MAX_HISTORY = 10;
    
    // Threading
    std::atomic<bool> visualization_enabled;
    std::atomic<bool> should_stop;
    std::thread worker_thread;
    std::queue<KeyHistoryEntry> update_queue;
    std::mutex queue_mutex;
    
    void WorkerThreadMain();
    void ProcessQueuedUpdates();
    void UpdateDisplayInternal(WASDKey key, KeyState state, int64_t relative_timestamp);
    
    void SetCursorPosition(int x, int y);
    void SetColor(int color);
    void DrawKeyBox(int x, int y, char key_char, bool is_pressed);
    void DrawLayout();
    void DrawCounterstrafeIndicator();
    void DrawKeyHistory();
    
    // Console colors
    static const int COLOR_DEFAULT = 7;   // White
    static const int COLOR_PRESSED = 10;  // Bright Green
    static const int COLOR_ERROR = 12;    // Bright Red
    static const int COLOR_WARNING = 14;  // Yellow
    static const int COLOR_HISTORY = 8;   // Gray
};