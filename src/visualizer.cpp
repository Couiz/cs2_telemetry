#include "visualizer.h"
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <cinttypes>

using namespace KeyUtils;

WASDVisualizer::WASDVisualizer() 
    : console_handle(nullptr), w_active(false), a_active(false), 
      s_active(false), d_active(false), visualization_enabled(false), should_stop(false) {
    console_handle = GetStdHandle(STD_OUTPUT_HANDLE);
}

WASDVisualizer::~WASDVisualizer() {
    Stop();
    Clear();
}

void WASDVisualizer::Initialize(bool enable_visualization) {
    visualization_enabled = enable_visualization;
    
    if (!visualization_enabled) {
        return; // Skip initialization if visualization is disabled
    }
    
    CONSOLE_CURSOR_INFO cursorInfo;
    GetConsoleCursorInfo(console_handle, &cursorInfo);
    cursorInfo.bVisible = false;
    SetConsoleCursorInfo(console_handle, &cursorInfo);
    
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    GetConsoleScreenBufferInfo(console_handle, &csbi);
    original_cursor_pos = csbi.dwCursorPosition;
    
    system("cls");
    DrawLayout();
    
    // Start worker thread
    should_stop = false;
    worker_thread = std::thread(&WASDVisualizer::WorkerThreadMain, this);
}

void WASDVisualizer::UpdateDisplay(WASDKey key, KeyState state, int64_t relative_timestamp) {
    if (!visualization_enabled) {
        return; // No-op if visualization disabled
    }
    
    // Thread-safe: Just queue the update, worker thread will handle it
    {
        std::lock_guard<std::mutex> lock(queue_mutex);
        update_queue.push({key, state, relative_timestamp});
    }
}

void WASDVisualizer::Clear() {
    if (console_handle) {
        SetColor(COLOR_DEFAULT);
        SetCursorPosition(original_cursor_pos.X, original_cursor_pos.Y);
        
        CONSOLE_CURSOR_INFO cursorInfo;
        GetConsoleCursorInfo(console_handle, &cursorInfo);
        cursorInfo.bVisible = true;
        SetConsoleCursorInfo(console_handle, &cursorInfo);
    }
}

void WASDVisualizer::SetCursorPosition(int x, int y) {
    COORD coord = {static_cast<SHORT>(x), static_cast<SHORT>(y)};
    SetConsoleCursorPosition(console_handle, coord);
}

void WASDVisualizer::SetColor(int color) {
    SetConsoleTextAttribute(console_handle, color);
}

void WASDVisualizer::DrawKeyBox(int x, int y, char key_char, bool is_pressed) {
    SetColor(is_pressed ? COLOR_PRESSED : COLOR_DEFAULT);

    SetCursorPosition(x, y);
    printf("+---+");
    SetCursorPosition(x, y + 1);
    printf("| %c |", key_char);
    SetCursorPosition(x, y + 2);
    printf("+---+");

    // Reset to default color after drawing
    SetColor(COLOR_DEFAULT);
}

void WASDVisualizer::DrawLayout() {
    SetColor(COLOR_DEFAULT);
    
    SetCursorPosition(0, 0);
    printf("CS2 Counterstrafe Telemetry - Real-time WASD Monitor");
    
    SetCursorPosition(0, 2);
    printf("Movement Keys:");
    
    DrawKeyBox(8, 4, 'W', w_active);
    DrawKeyBox(2, 7, 'A', a_active);
    DrawKeyBox(8, 7, 'S', s_active);
    DrawKeyBox(14, 7, 'D', d_active);
    
    SetCursorPosition(25, 4);
    printf("Key History (Last 10):");
    
    SetCursorPosition(0, 20);
    printf("Press Ctrl+C to stop and view session summary...");
}

void WASDVisualizer::DrawCounterstrafeIndicator() {
    SetCursorPosition(25, 6);
    SetColor(COLOR_DEFAULT);
    printf("Status: ");
    
    if ((a_active && d_active) || (w_active && s_active)) {
        SetColor(COLOR_ERROR);
        printf("KEY OVERLAP!     ");
    } else if (a_active || d_active || w_active || s_active) {
        SetColor(COLOR_WARNING);
        printf("MOVING          ");
    } else {
        SetColor(COLOR_PRESSED);
        printf("READY TO SHOOT  ");
    }
}

void WASDVisualizer::DrawKeyHistory() {
    SetColor(COLOR_HISTORY);

    int line = 8;
    for (size_t i = 0; i < key_history.size() && line < 18; ++i, ++line) {
        const auto& entry = key_history[i];
        SetCursorPosition(25, line);

        char key_char = KeyToChar(entry.key);
        const char* state_str = (entry.state == KeyState::PRESSED) ? "v" : "^";

        // Show relative timestamp from session start
        printf("%c%s +%4" PRId64 "ms      ", key_char, state_str, entry.relative_timestamp_ms);
    }
    
    for (int i = line; i < 18; ++i) {
        SetCursorPosition(25, i);
        printf("                    ");
    }
}


void WASDVisualizer::Stop() {
    if (visualization_enabled && worker_thread.joinable()) {
        should_stop = true;
        worker_thread.join();
    }
}

void WASDVisualizer::WorkerThreadMain() {
    while (!should_stop) {
        ProcessQueuedUpdates();
        std::this_thread::sleep_for(std::chrono::milliseconds(16)); // ~60 FPS
    }
}

void WASDVisualizer::ProcessQueuedUpdates() {
    std::queue<KeyHistoryEntry> local_queue;
    
    // Move all queued updates to local queue (minimize lock time)
    {
        std::lock_guard<std::mutex> lock(queue_mutex);
        local_queue.swap(update_queue);
    }
    
    // Process all updates
    while (!local_queue.empty()) {
        const auto& entry = local_queue.front();
        UpdateDisplayInternal(entry.key, entry.state, entry.relative_timestamp_ms);
        local_queue.pop();
    }
}

void WASDVisualizer::UpdateDisplayInternal(WASDKey key, KeyState state, int64_t relative_timestamp) {
    // This is the original UpdateDisplay logic, now running in worker thread
    switch (key) {
        case WASDKey::W: w_active = (state == KeyState::PRESSED); break;
        case WASDKey::A: a_active = (state == KeyState::PRESSED); break;
        case WASDKey::S: s_active = (state == KeyState::PRESSED); break;
        case WASDKey::D: d_active = (state == KeyState::PRESSED); break;
    }
    
    key_history.push_front({key, state, relative_timestamp});
    if (key_history.size() > MAX_HISTORY) {
        key_history.pop_back();
    }
    
    DrawLayout();
    DrawKeyHistory();
    DrawCounterstrafeIndicator();
}