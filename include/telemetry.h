#pragma once
#include "keyboard_hook.h"
#include "visualizer.h"
#include "key_utils.h"
#include <chrono>
#include <fstream>
#include <string>
#include <cstdint>

struct KeyEvent {
    WASDKey key;
    KeyState state;
    int64_t timestamp_ms;
};

struct AnalysisResult {
    int64_t overlap_duration_ms;
    int64_t gap_duration_ms;
    WASDKey first_key;
    WASDKey second_key;
    bool is_counterstrafe;
};

class Telemetry {
public:
    Telemetry(bool headless_mode = false);
    ~Telemetry();
    
    void Start();
    void Stop();
    void OnKeyEvent(WASDKey eKey, KeyState eState, DWORD dwTimestamp);

private:
    KeyboardHook hook;
    std::ofstream log_file;
    WASDVisualizer visualizer;
    bool headless_mode;
    
    bool pressed[4] = {false};
    int64_t press_time[4] = {0};
    int64_t release_time[4] = {0};
    int64_t session_start_relative_time = 0;  // For relative timestamp calculations

    int64_t session_start_time;
    int total_counterstrafes = 0;
    int excellent_counterstrafes = 0;
    int good_counterstrafes = 0;
    int warning_counterstrafes = 0;
    int error_overlaps = 0;
    const char* GetGapRating(int64_t gap_ms);
    const char* GetTickRating(int64_t ticks);

    void AnalyzeKeyPress(WASDKey eKey, int64_t timestamp);
    int64_t GetRelativeTime(int64_t absolute_timestamp);
    void LogEvent(const KeyEvent& event);
    void LogAnalysis(const AnalysisResult& result);
    void LogSessionSummary();
    void UpdateCounterstrafeStats(int64_t gap_ms);
    int64_t GetCurrentTimeMs();
};