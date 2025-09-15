#include "telemetry.h"
#include <cstdio>
#include <csignal>

Telemetry* g_telemetry = nullptr;

void SignalHandler(int signal) {
    if (g_telemetry) {
        printf("\nShutting down telemetry...\n");
        delete g_telemetry;  // This will call Stop() and destructor with session summary
        g_telemetry = nullptr;
        exit(0);
    }
}

int main(int argc, char* argv[]) {
    std::signal(SIGINT, SignalHandler);
    
    // Check for headless mode
    bool headless = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--quiet" || std::string(argv[i]) == "--headless") {
            headless = true;
            break;
        }
    }
    
    if (!headless) {
        printf("CS2 Counterstrafe Telemetry - Optimized Build\n");
        printf("==============================================\n");
        printf("Ultra-low latency WASD monitoring for competitive play.\n");
        printf("Threaded visualization for minimal game interference.\n");
        printf("Use --quiet flag to disable visualization entirely.\n\n");
    }
    
    g_telemetry = new Telemetry(headless);
    g_telemetry->Start();
    
    // Clean up if we reach here (normal exit)
    delete g_telemetry;
    g_telemetry = nullptr;
    
    return 0;
}