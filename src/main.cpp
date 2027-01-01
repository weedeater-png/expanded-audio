// ExpandedAudio.asi (Milestone 2) - Uncapped Audio Sliders + Vehicle Sub-Mix + Radio Dialogue Ducking

#include "audio_engine.h"
#include "main.h"

#include <cstdio>

namespace {

HMODULE g_module = nullptr;
int g_mainPage = 0;
int g_vehPage = 0;
bool g_syncingMenu = false;

// Main page items
int g_itemEnabled = -1;
int g_itemMaster = -1;
int g_itemVehiclesMain = -1;
int g_itemGameWorld = -1;
int g_itemWeapons = -1;
int g_itemSpeech = -1;
int g_itemRadio = -1;
int g_itemMusic = -1;
int g_itemAmbience = -1;
int g_itemWeather = -1;
int g_itemPeds = -1;
int g_itemCollisions = -1;
int g_itemCutscenes = -1;
int g_itemHud = -1;
int g_itemRadioDuck = -1;
int g_itemLogDuck = -1;

// Vehicle Sub-Mix page items
int g_itemVehiclesSub = -1;
int g_itemVehEngines = -1;
int g_itemVehWheels = -1;
int g_itemVehSirens = -1;
int g_itemVehBrakes = -1;
int g_itemVehHorns = -1;
int g_itemVehDoors = -1;
int g_itemVehAircraft = -1;
int g_itemVehBoats = -1;
int g_itemVehTrains = -1;
int g_itemVehCollisions = -1;

void SyncMenuValues() {
    g_syncingMenu = true;
    if (g_mainPage > 0) {
        menuItemSet(g_mainPage, g_itemEnabled,      expaudio::g_settings.enabled.load(std::memory_order_relaxed) ? 1 : 0);
        menuItemSet(g_mainPage, g_itemMaster,       expaudio::g_settings.masterPct.load(std::memory_order_relaxed));
        menuItemSet(g_mainPage, g_itemVehiclesMain, expaudio::g_settings.vehiclesPct.load(std::memory_order_relaxed));
        menuItemSet(g_mainPage, g_itemGameWorld,    expaudio::g_settings.gameWorldPct.load(std::memory_order_relaxed));
        menuItemSet(g_mainPage, g_itemWeapons,      expaudio::g_settings.weaponsPct.load(std::memory_order_relaxed));
        menuItemSet(g_mainPage, g_itemSpeech,       expaudio::g_settings.speechPct.load(std::memory_order_relaxed));
        menuItemSet(g_mainPage, g_itemRadio,        expaudio::g_settings.radioPct.load(std::memory_order_relaxed));
        menuItemSet(g_mainPage, g_itemMusic,        expaudio::g_settings.musicPct.load(std::memory_order_relaxed));
        menuItemSet(g_mainPage, g_itemAmbience,     expaudio::g_settings.ambiencePct.load(std::memory_order_relaxed));
        menuItemSet(g_mainPage, g_itemWeather,      expaudio::g_settings.weatherPct.load(std::memory_order_relaxed));
        menuItemSet(g_mainPage, g_itemPeds,         expaudio::g_settings.pedsPct.load(std::memory_order_relaxed));
        menuItemSet(g_mainPage, g_itemCollisions,   expaudio::g_settings.collisionsPct.load(std::memory_order_relaxed));
        menuItemSet(g_mainPage, g_itemCutscenes,    expaudio::g_settings.cutscenesPct.load(std::memory_order_relaxed));
        menuItemSet(g_mainPage, g_itemHud,          expaudio::g_settings.hudPct.load(std::memory_order_relaxed));
        menuItemSet(g_mainPage, g_itemRadioDuck,    expaudio::g_settings.radioDialogueDuckPct.load(std::memory_order_relaxed));
        menuItemSet(g_mainPage, g_itemLogDuck,      expaudio::g_settings.logDuckingTelemetry.load(std::memory_order_relaxed) ? 1 : 0);
    }
    if (g_vehPage > 0) {
        menuItemSet(g_vehPage, g_itemVehiclesSub,   expaudio::g_settings.vehiclesPct.load(std::memory_order_relaxed));
        menuItemSet(g_vehPage, g_itemVehEngines,    expaudio::g_settings.vehEnginesPct.load(std::memory_order_relaxed));
        menuItemSet(g_vehPage, g_itemVehWheels,     expaudio::g_settings.vehWheelsPct.load(std::memory_order_relaxed));
        menuItemSet(g_vehPage, g_itemVehSirens,     expaudio::g_settings.vehSirensPct.load(std::memory_order_relaxed));
        menuItemSet(g_vehPage, g_itemVehBrakes,     expaudio::g_settings.vehBrakesPct.load(std::memory_order_relaxed));
        menuItemSet(g_vehPage, g_itemVehHorns,      expaudio::g_settings.vehHornsPct.load(std::memory_order_relaxed));
        menuItemSet(g_vehPage, g_itemVehDoors,      expaudio::g_settings.vehDoorsPct.load(std::memory_order_relaxed));
        menuItemSet(g_vehPage, g_itemVehAircraft,   expaudio::g_settings.vehAircraftPct.load(std::memory_order_relaxed));
        menuItemSet(g_vehPage, g_itemVehBoats,      expaudio::g_settings.vehBoatsPct.load(std::memory_order_relaxed));
        menuItemSet(g_vehPage, g_itemVehTrains,     expaudio::g_settings.vehTrainsPct.load(std::memory_order_relaxed));
        menuItemSet(g_vehPage, g_itemVehCollisions, expaudio::g_settings.vehCollisionsPct.load(std::memory_order_relaxed));
    }
    g_syncingMenu = false;
}

void OnToggleEnabled(int, int, int value, void*) {
    if (g_syncingMenu) return;
    expaudio::g_settings.enabled.store(value != 0, std::memory_order_relaxed);
    expaudio::SaveConfig();
}

void OnSliderAtomic(int page, int, int value, void* ctx) {
    if (g_syncingMenu || !ctx) return;
    auto* target = static_cast<std::atomic<int>*>(ctx);
    target->store(value, std::memory_order_relaxed);

    // Keep the mirrored "Vehicles Overall (%)" slider in sync between both pages
    if (target == &expaudio::g_settings.vehiclesPct) {
        g_syncingMenu = true;
        if (page == g_mainPage && g_vehPage > 0 && g_itemVehiclesSub >= 0) {
            menuItemSet(g_vehPage, g_itemVehiclesSub, value);
        } else if (page == g_vehPage && g_mainPage > 0 && g_itemVehiclesMain >= 0) {
            menuItemSet(g_mainPage, g_itemVehiclesMain, value);
        }
        g_syncingMenu = false;
    }

    expaudio::SaveConfig();
}

void OnToggleLogDuck(int, int, int value, void*) {
    if (g_syncingMenu) return;
    expaudio::g_settings.logDuckingTelemetry.store(value != 0, std::memory_order_relaxed);
    expaudio::SaveConfig();
    showNotification(value ? "ExpandedAudio: Live ducking telemetry ON (check ViceHook.log)"
                           : "ExpandedAudio: Live ducking telemetry OFF");
}

void OnActionInspectStatus(int, int, int, void*) {
    expaudio::LiveTelemetry t;
    expaudio::GetLiveTelemetry(&t);
    char msg[256] = {};
    snprintf(msg, sizeof(msg),
             "ExpandedAudio %s | Cats %d/%d | Veh %.1fdB Eng %.1fdB | Radio %.1fdB (duck %+.1f) | SpeechMask 0x%02X",
             t.hookInstalled ? "OK" : "NO HOOK",
             t.resolvedCount, t.expectedCount,
             t.vehiclesResolvedDb, t.vehEnginesResolvedDb,
             t.radioResolvedDb, t.radioDuckCompDb,
             t.activeSpeechSceneMask);
    showNotification(msg);
    expaudio::LogInfo("Status: %s", msg);
}

void OnActionResetVehicleMix(int, int, int, void*) {
    expaudio::ResetVehicleMixDefaults();
    SyncMenuValues();
    showNotification("ExpandedAudio: Reset Vehicle Sub-Mix to 100%");
}

void OnActionResetAll(int, int, int, void*) {
    expaudio::ResetAllDefaults();
    SyncMenuValues();
    showNotification("ExpandedAudio: Reset all audio sliders to 100%");
}

int AddSliderItem(int page, const char* label, std::atomic<int>* target, int minV, int maxV, int stepV) {
    VhMenuItem it = {};
    it.size = sizeof(VhMenuItem);
    it.kind = VH_ITEM_SLIDER;
    it.label = label;
    it.value = target->load(std::memory_order_relaxed);
    it.min = minV;
    it.max = maxV;
    it.step = stepV;
    it.callback = &OnSliderAtomic;
    it.ctx = target;
    return menuItemAdd(page, &it);
}

int AddToggleItem(int page, const char* label, bool initial, VhMenuCallback cb) {
    VhMenuItem it = {};
    it.size = sizeof(VhMenuItem);
    it.kind = VH_ITEM_TOGGLE;
    it.label = label;
    it.value = initial ? 1 : 0;
    it.callback = cb;
    return menuItemAdd(page, &it);
}

int AddActionItem(int page, const char* label, VhMenuCallback cb) {
    VhMenuItem it = {};
    it.size = sizeof(VhMenuItem);
    it.kind = VH_ITEM_ACTION;
    it.label = label;
    it.callback = cb;
    return menuItemAdd(page, &it);
}

int AddLinkItem(int page, const char* label, int targetPage) {
    VhMenuItem it = {};
    it.size = sizeof(VhMenuItem);
    it.kind = VH_ITEM_LINK;
    it.label = label;
    it.link = targetPage;
    return menuItemAdd(page, &it);
}

int AddInfoItem(int page, const char* label) {
    VhMenuItem it = {};
    it.size = sizeof(VhMenuItem);
    it.kind = VH_ITEM_INFO;
    it.label = label;
    return menuItemAdd(page, &it);
}

void BuildViceMenu() {
    // Create Vehicle Sub-Mix page first so VH_ITEM_LINK can target it
    g_vehPage = menuPageAdd(g_module, "Expanded Audio: Vehicle Mix");
    if (g_vehPage > 0) {
        AddInfoItem(g_vehPage, "--- Vehicle Sub-Mix (0%=Mute, 100%=Vanilla, 400%=+12dB) ---");
        g_itemVehiclesSub   = AddSliderItem(g_vehPage, "Vehicles Overall (%)",       &expaudio::g_settings.vehiclesPct,      0, 400, 5);
        g_itemVehEngines    = AddSliderItem(g_vehPage, "Car & Bike Engines (%)",     &expaudio::g_settings.vehEnginesPct,    0, 400, 5);
        g_itemVehWheels     = AddSliderItem(g_vehPage, "Wheels / Tyres & Skids (%)", &expaudio::g_settings.vehWheelsPct,     0, 400, 5);
        g_itemVehSirens     = AddSliderItem(g_vehPage, "Sirens (%)",                 &expaudio::g_settings.vehSirensPct,     0, 400, 5);
        g_itemVehBrakes     = AddSliderItem(g_vehPage, "Brakes (%)",                 &expaudio::g_settings.vehBrakesPct,     0, 400, 5);
        g_itemVehHorns      = AddSliderItem(g_vehPage, "Horns (%)",                  &expaudio::g_settings.vehHornsPct,      0, 400, 5);
        g_itemVehDoors      = AddSliderItem(g_vehPage, "Vehicle Doors (%)",          &expaudio::g_settings.vehDoorsPct,      0, 400, 5);
        g_itemVehAircraft   = AddSliderItem(g_vehPage, "Aircraft (Helis & Planes)",  &expaudio::g_settings.vehAircraftPct,   0, 400, 5);
        g_itemVehBoats      = AddSliderItem(g_vehPage, "Boats (%)",                  &expaudio::g_settings.vehBoatsPct,      0, 400, 5);
        g_itemVehTrains     = AddSliderItem(g_vehPage, "Trains (%)",                 &expaudio::g_settings.vehTrainsPct,     0, 400, 5);
        g_itemVehCollisions = AddSliderItem(g_vehPage, "Vehicle Collisions (%)",     &expaudio::g_settings.vehCollisionsPct, 0, 400, 5);
        AddActionItem(g_vehPage, "Reset Vehicle Mix to 100%", &OnActionResetVehicleMix);
    }

    g_mainPage = menuPageAdd(g_module, "Expanded Audio");
    if (g_mainPage <= 0) {
        expaudio::LogInfo("WARNING: menuPageAdd failed");
        return;
    }

    g_itemEnabled = AddToggleItem(g_mainPage, "Enable Expanded Audio",
                                  expaudio::g_settings.enabled.load(std::memory_order_relaxed),
                                  &OnToggleEnabled);

    AddInfoItem(g_mainPage, "--- Volume Boost (0%=Mute, 100%=Vanilla, 400%=+12dB) ---");
    g_itemMaster       = AddSliderItem(g_mainPage, "Master Volume (%)",      &expaudio::g_settings.masterPct,     0, 400, 5);
    g_itemVehiclesMain = AddSliderItem(g_mainPage, "Vehicles Volume (%)",    &expaudio::g_settings.vehiclesPct,   0, 400, 5);
    if (g_vehPage > 0) {
        AddLinkItem(g_mainPage, "Vehicle Sub-Mix...", g_vehPage);
    }
    g_itemGameWorld    = AddSliderItem(g_mainPage, "Game World / SFX (%)",   &expaudio::g_settings.gameWorldPct,  0, 400, 5);
    g_itemWeapons      = AddSliderItem(g_mainPage, "Weapons Volume (%)",     &expaudio::g_settings.weaponsPct,    0, 400, 5);
    g_itemSpeech       = AddSliderItem(g_mainPage, "Speech / Dialogue (%)",  &expaudio::g_settings.speechPct,     0, 400, 5);
    g_itemRadio        = AddSliderItem(g_mainPage, "Radio Volume (%)",       &expaudio::g_settings.radioPct,      0, 400, 5);
    g_itemMusic        = AddSliderItem(g_mainPage, "Music / Score (%)",      &expaudio::g_settings.musicPct,      0, 400, 5);
    g_itemAmbience     = AddSliderItem(g_mainPage, "Ambience Volume (%)",    &expaudio::g_settings.ambiencePct,   0, 400, 5);
    g_itemWeather      = AddSliderItem(g_mainPage, "Weather Volume (%)",     &expaudio::g_settings.weatherPct,    0, 400, 5);
    g_itemPeds         = AddSliderItem(g_mainPage, "Peds & Animals (%)",     &expaudio::g_settings.pedsPct,       0, 400, 5);
    g_itemCollisions   = AddSliderItem(g_mainPage, "Collisions Volume (%)",  &expaudio::g_settings.collisionsPct, 0, 400, 5);
    g_itemCutscenes    = AddSliderItem(g_mainPage, "Cutscenes Volume (%)",   &expaudio::g_settings.cutscenesPct,  0, 400, 5);
    g_itemHud          = AddSliderItem(g_mainPage, "HUD / UI Volume (%)",    &expaudio::g_settings.hudPct,        0, 400, 5);

    AddInfoItem(g_mainPage, "--- Radio Ducking During Dialogue ---");
    g_itemRadioDuck    = AddSliderItem(g_mainPage, "Radio Ducking Depth (%)", &expaudio::g_settings.radioDialogueDuckPct, 0, 200, 5);
    g_itemLogDuck      = AddToggleItem(g_mainPage, "Log Radio Ducking Telemetry",
                                       expaudio::g_settings.logDuckingTelemetry.load(std::memory_order_relaxed),
                                       &OnToggleLogDuck);

    AddInfoItem(g_mainPage, "--- Tools ---");
    AddActionItem(g_mainPage, "Inspect Live Audio Status", &OnActionInspectStatus);
    AddActionItem(g_mainPage, "Reset All Sliders to 100%", &OnActionResetAll);
}

void OnUnload() {
    expaudio::RemoveAudioHooks();
}

void ScriptMain() {
    expaudio::LogInfo("ScriptMain started (Milestone 2)");
    expaudio::InstallAudioHooks(g_module);
    BuildViceMenu();

    DWORD lastPollTick = 0;
    while (true) {
        const DWORD now = GetTickCount();
        if ((now - lastPollTick) >= 100u) {
            lastPollTick = now;
            expaudio::PollDiagnostics();
        }
        WAIT(0);
    }
}

} // namespace

extern "C" __declspec(dllexport) void ViceHookOnLoad() {
    expaudio::InitPaths(g_module);
    expaudio::LoadConfig();
    expaudio::InstallAudioHooks(g_module);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = hModule;
        DisableThreadLibraryCalls(hModule);
        expaudio::InitPaths(hModule);
        expaudio::LoadConfig();
        unloadHandlerRegister(hModule, &OnUnload);
        scriptRegister(hModule, &ScriptMain);
    } else if (reason == DLL_PROCESS_DETACH) {
        expaudio::RemoveAudioHooks();
        scriptUnregister(hModule);
    }
    return TRUE;
}
