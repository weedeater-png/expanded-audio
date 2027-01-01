#pragma once

#include <windows.h>
#include <atomic>
#include <cstdint>

namespace expaudio {

struct Settings {
    std::atomic<bool> enabled{true};

    // Main volume sliders in percent: 0 = mute (-100 dB), 100 = vanilla (0 dB), 400 = +12.04 dB
    std::atomic<int> masterPct{100};
    std::atomic<int> vehiclesPct{100};
    std::atomic<int> gameWorldPct{100};
    std::atomic<int> weaponsPct{100};
    std::atomic<int> speechPct{100};
    std::atomic<int> radioPct{100};
    std::atomic<int> musicPct{100};
    std::atomic<int> ambiencePct{100};
    std::atomic<int> weatherPct{100};
    std::atomic<int> pedsPct{100};
    std::atomic<int> collisionsPct{100};
    std::atomic<int> cutscenesPct{100};
    std::atomic<int> hudPct{100};

    // Vehicle sub-mix sliders in percent (0..400, default 100)
    std::atomic<int> vehEnginesPct{100};
    std::atomic<int> vehWheelsPct{100};
    std::atomic<int> vehSirensPct{100};
    std::atomic<int> vehBrakesPct{100};
    std::atomic<int> vehHornsPct{100};
    std::atomic<int> vehDoorsPct{100};
    std::atomic<int> vehAircraftPct{100};
    std::atomic<int> vehBoatsPct{100};
    std::atomic<int> vehTrainsPct{100};
    std::atomic<int> vehCollisionsPct{100};

    // Radio dialogue ducking depth in percent: 0 = never duck, 100 = vanilla, 200 = 2x deeper duck
    std::atomic<int> radioDialogueDuckPct{100};

    // Diagnostic telemetry logger for live radio ducking during conversations
    std::atomic<bool> logDuckingTelemetry{false};
};

struct LiveTelemetry {
    uint64_t tickCount = 0;
    bool hookInstalled = false;
    bool categoriesResolved = false;
    int resolvedCount = 0;
    int expectedCount = 0;
    int totalCategories = 0;

    float baseResolvedDb = 0.0f;
    float vehiclesResolvedDb = 0.0f;
    float vehEnginesResolvedDb = 0.0f;
    float radioResolvedDb = 0.0f;
    float radioCtrlDb = 0.0f;
    float radioBaselineCtrlDb = 0.0f;
    float radioDuckDropDb = 0.0f;
    float radioDuckCompDb = 0.0f;
    float speechResolvedDb = 0.0f;

    uint32_t activeSpeechSceneMask = 0;
    float maxSpeechSceneWeight = 0.0f;
    float radioDuckCtrlGain = 1.0f;
    bool speechDuckingActive = false;
};

extern Settings g_settings;

void LogInfo(const char* fmt, ...);

void InitPaths(HMODULE mod);
bool LoadConfig();
bool SaveConfig();
void ResetAllDefaults();
void ResetVehicleMixDefaults();

bool InstallAudioHooks(HMODULE mod);
void RemoveAudioHooks();

// Called periodically on the script thread (every ~100 ms)
void PollDiagnostics();

void GetLiveTelemetry(LiveTelemetry* out);

float PercentToDeltaDb(int pct);

} // namespace expaudio
