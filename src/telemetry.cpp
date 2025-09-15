#include "telemetry.h"
#include <cstdio>
#include <chrono>
#include <ctime>
#include <cstdint>
#include <cinttypes>

using namespace KeyUtils;

Telemetry::Telemetry(bool headless_mode) : headless_mode(headless_mode) {
    session_start_time = GetCurrentTimeMs();
    session_start_relative_time = 0;
    
    auto now = std::chrono::system_clock::now();
    std::time_t time_t = std::chrono::system_clock::to_time_t(now);
    int64_t ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
    
    std::tm* local_tm = std::localtime(&time_t);
    
    char timestamp_filename[128];  // Increased size for safety
    int result = snprintf(timestamp_filename, sizeof(timestamp_filename),
                         "cs2_telemetry_%04d%02d%02d_%02d%02d%02d_%03lld.log",
                         local_tm->tm_year + 1900, local_tm->tm_mon + 1, local_tm->tm_mday,
                         local_tm->tm_hour, local_tm->tm_min, local_tm->tm_sec, ms);

    if (result < 0 || result >= static_cast<int>(sizeof(timestamp_filename))) {
        // Fallback to simple filename if formatting fails
        strncpy(timestamp_filename, "cs2_telemetry_error.log", sizeof(timestamp_filename) - 1);
        timestamp_filename[sizeof(timestamp_filename) - 1] = '\0';
    }
    
    log_file.open(timestamp_filename, std::ios::out | std::ios::trunc);
    if (log_file.is_open()) {
        log_file << "CS2 Counterstrafe Telemetry Log\n";
        log_file << "Format: [timestamp_ms] KEY:STATE | ANALYSIS\n";
        log_file << "========================================\n\n";
    }
    
    hook.SetCallback([this](WASDKey eKey, KeyState eState, DWORD dwTimestamp) {
        OnKeyEvent(eKey, eState, dwTimestamp);
    });
}

Telemetry::~Telemetry() {
    Stop();
    if (log_file.is_open()) {
        LogSessionSummary();
        log_file.close();
    }
}

void Telemetry::Start() {
    visualizer.Initialize(!headless_mode);
    if (!hook.Install()) {
        printf("Failed to install keyboard hook!\n");
        return;
    }
    hook.MessageLoop();
}

void Telemetry::Stop() {
    hook.Uninstall();
    visualizer.Clear();
}


void Telemetry::OnKeyEvent(WASDKey eKey, KeyState eState, DWORD dwTimestamp) {
    int64_t timestamp = static_cast<int64_t>(dwTimestamp);

    // Set session start relative time on first event
    if (session_start_relative_time == 0) {
        session_start_relative_time = timestamp;
    }

    KeyIndex key_idx = GetKeyIndex(eKey);
    if (key_idx == KeyIndex::INVALID) return;

    int idx = static_cast<int>(key_idx);
    
    if (eState == KeyState::PRESSED && !pressed[idx]) {
        pressed[idx] = true;
        press_time[idx] = timestamp;

        AnalyzeKeyPress(eKey, timestamp);

        KeyEvent event = {eKey, eState, timestamp};
        LogEvent(event);
        visualizer.UpdateDisplay(eKey, eState, GetRelativeTime(timestamp));
    } else if (eState == KeyState::RELEASED && pressed[idx]) {
        pressed[idx] = false;
        release_time[idx] = timestamp;

        KeyEvent event = {eKey, eState, timestamp};
        LogEvent(event);
        visualizer.UpdateDisplay(eKey, eState, GetRelativeTime(timestamp));
    }
}


void Telemetry::AnalyzeKeyPress(WASDKey eKey, int64_t timestamp) {
    WASDKey opposite = GetOppositeKey(eKey);
    if (opposite == static_cast<WASDKey>(-1)) return;

    KeyIndex opposite_key_idx = GetKeyIndex(opposite);
    if (opposite_key_idx == KeyIndex::INVALID) return;

    int opposite_idx = static_cast<int>(opposite_key_idx);

    // Check for overlap first
    if (pressed[opposite_idx]) {
        // Keys are overlapping - calculate overlap duration
        int64_t overlap_duration = timestamp - press_time[opposite_idx];
        AnalysisResult result = { overlap_duration, -1, opposite, eKey, false };
        LogAnalysis(result);
    } else if (release_time[opposite_idx] > 0 && release_time[opposite_idx] <= timestamp) {
        // No overlap - check counterstrafe gap
        int64_t gap = timestamp - release_time[opposite_idx];
        if (gap >= 0 && gap <= 1000) {
            AnalysisResult result = { 0, gap, opposite, eKey, true };
            LogAnalysis(result);
        }
    }
}




void Telemetry::LogEvent(const KeyEvent& event) {
    if (!log_file.is_open()) return;
    
    char key_char = KeyToChar(event.key);
    const char* state_str = (event.state == KeyState::PRESSED) ? "PRESS" : "RELEASE";
    
    char buffer[128];  // Increased size for safety
    int result = snprintf(buffer, sizeof(buffer), "[%10lld] %c:%s\n",
                         event.timestamp_ms, key_char, state_str);

    if (result > 0 && result < static_cast<int>(sizeof(buffer))) {
        log_file << buffer;
    } else {
        // Fallback logging on format error
        log_file << "[ERROR] Failed to format log entry\n";
    }
    log_file.flush();
}

const char* Telemetry::GetGapRating(int64_t gap_ms) {
    int64_t ticks = MsToTicks(gap_ms);
    return GetTickRating(ticks);
}

const char* Telemetry::GetTickRating(int64_t ticks) {
    if (ticks == 0) return "[PERFECT: Instant counterstrafe - frame perfect!]";
    if (ticks == 1) return "[EXCELLENT: 1-tick counterstrafe - optimal timing!]";
    if (ticks <= 2) return "[GOOD: 2-tick counterstrafe - decent timing]";
    return "[WARNING: Slow reaction - momentum continues]";
}

void Telemetry::UpdateCounterstrafeStats(int64_t gap_ms) {
    int64_t ticks = MsToTicks(gap_ms);
    if (ticks <= 1) excellent_counterstrafes++;
    else if (ticks <= 2) good_counterstrafes++;
    else warning_counterstrafes++;
}

void Telemetry::LogAnalysis(const AnalysisResult& result) {
    if (!log_file.is_open()) return;

    char key1_char = KeyToChar(result.first_key);
    char key2_char = KeyToChar(result.second_key);
    char buffer[256];

    if (result.overlap_duration_ms > 0) {
        sprintf(buffer, "    -> OVERLAP %c+%c: %" PRId64 "ms [ERROR: Key overlap - conflicting inputs]\n",
                key1_char, key2_char, result.overlap_duration_ms);
        log_file << buffer;
        error_overlaps++;
    } else if (result.gap_duration_ms >= 0) {
        const char* rating = GetGapRating(result.gap_duration_ms);
        sprintf(buffer, "    -> GAP %c->%c: %" PRId64 "ms %s\n",
                key1_char, key2_char, result.gap_duration_ms, rating);
        log_file << buffer;

        total_counterstrafes++;
        UpdateCounterstrafeStats(result.gap_duration_ms);
    }

    log_file.flush();
}


void Telemetry::LogSessionSummary() {
    if (!log_file.is_open()) return;
    
    int64_t session_duration = GetCurrentTimeMs() - session_start_time;
    int64_t session_minutes = session_duration / 60000;
    int64_t session_seconds = (session_duration % 60000) / 1000;
    
    log_file << "\n\n========================================\n";
    log_file << "SESSION SUMMARY\n";
    log_file << "========================================\n";
    log_file << "Session Duration: " << session_minutes << "m " << session_seconds << "s\n";
    log_file << "Total Counterstrafes: " << total_counterstrafes << "\n";
    log_file << "Key Overlaps (Errors): " << error_overlaps << "\n\n";
    
    if (total_counterstrafes > 0) {
        double excellent_pct = (excellent_counterstrafes * 100.0) / total_counterstrafes;
        double good_pct = (good_counterstrafes * 100.0) / total_counterstrafes;
        double warning_pct = (warning_counterstrafes * 100.0) / total_counterstrafes;
        
        log_file << "COUNTERSTRAFE PERFORMANCE:\n";
        char perf_buffer[512];
        sprintf(perf_buffer, "Excellent (≤1 tick): %d (%.1f%%)\nGood (2 ticks): %d (%.1f%%)\nSlow (>2 ticks): %d (%.1f%%)\n\n",
                excellent_counterstrafes, excellent_pct,
                good_counterstrafes, good_pct,
                warning_counterstrafes, warning_pct);
        log_file << perf_buffer;
        
        if (excellent_pct >= 70) {
            log_file << "RATING: PRO LEVEL - Excellent counterstrafe consistency!\n";
        } else if (excellent_pct + good_pct >= 80) {
            log_file << "RATING: ADVANCED - Good counterstrafe timing overall.\n";
        } else if (excellent_pct + good_pct >= 60) {
            log_file << "RATING: INTERMEDIATE - Work on faster reactions.\n";
        } else {
            log_file << "RATING: BEGINNER - Focus on counterstrafe fundamentals.\n";
        }
    } else {
        log_file << "No counterstrafes detected in this session.\n";
    }
    
    if (error_overlaps > 0) {
        log_file << "NOTE: " << error_overlaps << " key overlaps detected. Avoid pressing opposite keys simultaneously.\n";
    }
    
    log_file << "========================================\n";
}

int64_t Telemetry::GetCurrentTimeMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::high_resolution_clock::now().time_since_epoch()).count();
}

int64_t Telemetry::GetRelativeTime(int64_t absolute_timestamp) {
    return absolute_timestamp - session_start_relative_time;
}