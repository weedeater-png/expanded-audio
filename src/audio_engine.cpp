#include "audio_engine.h"
#include "main.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

namespace expaudio {

Settings g_settings;

namespace {

// ---------------------------------------------------------------------------
// Verified GTA VI (Xbox Series 1.0.2.1, base 0x140000000) Audio RVAs
// ---------------------------------------------------------------------------
constexpr uint64_t kRvaCommitCategorySettings = 0x52710C0ULL; // audCategoryManager::CommitCategorySettings
constexpr uint64_t kRvaCategoryPoolPtr        = 0x9F148E0ULL; // audCategoryPool* sm_CategoryPool
constexpr uint64_t kRvaResolvedSettingsPtr    = 0x9F148E8ULL; // audResolvedCategorySettings* sm_ResolvedCategorySettings
constexpr uint64_t kRvaTotalCategoryCount     = 0xAA282E8ULL; // int32_t sm_TotalCategoryCount
constexpr uint64_t kRvaStaticCategoryCount    = 0xAA282ECULL; // int32_t sm_StaticCategoryCount
constexpr uint64_t kRvaSortedCategoryTablePtr = 0xAA282F8ULL; // SortedCategoryEntry* { audCategory*, uint32_t hash, uint32_t pad }

// Radio / Dialogue Ducking RVAs (verified in 0x1405DB70C..0x1405DC820)
constexpr uint64_t kRvaRadioDuckControllerPtr = 0x7594920ULL; // audCategoryController* bound to RADIO (0x6E24E5B7)
constexpr uint64_t kRvaSpeechSceneSlots[7] = {
    0x9E25F40ULL, // slot 0x30 (speech duck level 0)
    0x9E25F48ULL, // slot 0x31 (speech duck level 1)
    0x9E25F50ULL, // slot 0x32 (speech duck level 2)
    0x9E25F58ULL, // slot 0x33 (speech duck level 3)
    0x9E25F60ULL, // slot 0x34 (speech duck level 4)
    0x9E25E90ULL, // slot 0x1A (secondary speech duck)
    0x9E25E88ULL  // slot 0x19 (special speech/dialogue duck, var 0xCA9ED31D)
};
constexpr uint32_t kSceneVarApplyDefault = 0xE865CDE8u;
constexpr uint32_t kSceneVarApplySlot19  = 0xCA9ED31Du;

// Exact 17-byte prologue at 0x1452710C0 verified from game_scarlett_master.exe
constexpr uint8_t kExpectedCommitPrologue[17] = {
    0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0x0D,
    0x44, 0x72, 0x7B, 0x05, 0xE8, 0x6F, 0x3A, 0xD9, 0xFA
};

// audCategory struct offsets (stride 0x148)
constexpr size_t kCatDynamicVolDbOff = 0x070; // float dynamic volume (dB) -> resolved[+0x00]
constexpr size_t kCatNameHashOff     = 0x0D4; // uint32_t JOAAT hash
constexpr size_t kCatParentIdxOff    = 0x108; // int16_t parent index (-1 = root)
constexpr size_t kCatSelfIdxOff      = 0x10A; // int16_t category index
constexpr size_t kCatFlagsOff        = 0x13C; // uint8_t bit 0 = IgnoreParentVolume

// audCategoryPool struct offsets
constexpr size_t kPoolBasePtrOff   = 0x10; // uint8_t* elements
constexpr size_t kPoolCapacityOff  = 0x18; // int32_t capacity
constexpr size_t kPoolStrideOff    = 0x28; // uint64_t stride (0x148)
constexpr size_t kPoolBitmapPtrOff = 0x40; // uint32_t* active bitmap

// audResolvedCategorySettings struct offsets (stride 0x70)
constexpr size_t kResStride       = 0x70;
constexpr size_t kResVolDbOff     = 0x00; // float resolved VolumeDb
constexpr size_t kResCtrlVolDbOff = 0x48; // float resolved ControllerVolumeDb

// ---------------------------------------------------------------------------
// Verified static category JOAAT hashes (from live GTA VI 1.0.2.1 dump)
// ---------------------------------------------------------------------------
// Main categories
constexpr uint32_t kHashBase             = 0x44E21C90u; // BASE [0]
constexpr uint32_t kHashGameWorld        = 0x2729F75Du; // GAME_WORLD [2]
constexpr uint32_t kHashAmbience         = 0x8E7DD3E0u; // AMBIENCE [3]
constexpr uint32_t kHashWeapons          = 0x803E392Cu; // WEAPONS [19]
constexpr uint32_t kHashPeds             = 0x8DA12117u; // PEDS [44] (includes ANIMALS [54])
constexpr uint32_t kHashSpeech           = 0x09BBF7C4u; // SPEECH [62] (under GAME_WORLD)
constexpr uint32_t kHashVehicles         = 0x74B31BE3u; // VEHICLES [71] (under GAME_WORLD)
constexpr uint32_t kHashCollisions       = 0x9644F744u; // COLLISIONS [102] (under GAME_WORLD)
constexpr uint32_t kHashFrontendGame     = 0x01E27C7Eu; // FRONTEND_GAME [116] (under GAME_WORLD)
constexpr uint32_t kHashWeather          = 0x5E18DE2Bu; // WEATHER [118] (under GAME_WORLD)
constexpr uint32_t kHashCutscenes        = 0x7F01B626u; // CUTSCENES [130] (under SFX_SLIDER)
constexpr uint32_t kHashFrontendMenu     = 0xBF516EEEu; // FRONTEND_MENU [133] (under SFX_SLIDER)
constexpr uint32_t kHashInteractiveMusic = 0x5DB47EC6u; // INTERACTIVE_MUSIC [136] (under MUSIC_SLIDER)
constexpr uint32_t kHashMusicLoading     = 0x64D1225Cu; // MUSIC_LOADING [154] (under MUSIC)
constexpr uint32_t kHashRadio            = 0x6E24E5B7u; // RADIO [155] (under MUSIC)
constexpr uint32_t kHashScore            = 0x7F35E4F5u; // SCORE [163] (under MUSIC)
constexpr uint32_t kHashMusicOneshot     = 0x20230050u; // MUSIC_ONESHOT [164] (under MUSIC)

// Vehicle sub-categories
constexpr uint32_t kHashVehHelis         = 0xD48B614Du; // VEHICLES_HELIS [72]
constexpr uint32_t kHashVehWheels        = 0xBB43CB11u; // VEHICLES_WHEELS [74]
constexpr uint32_t kHashVehSirens        = 0xC578123Cu; // VEHICLES_SIRENS [77]
constexpr uint32_t kHashVehBrakes        = 0x4E6941ECu; // VEHICLES_BRAKES [78]
constexpr uint32_t kHashVehBoats         = 0x6F56A5DCu; // VEHICLES_BOATS [80]
constexpr uint32_t kHashVehBoatsHorns    = 0xD6B1C041u; // VEHICLES_BOATS_HORNS [82]
constexpr uint32_t kHashVehTrain         = 0xACE9031Au; // VEHICLES_TRAIN [83]
constexpr uint32_t kHashVehTrainHorns    = 0x048F3625u; // VEHICLES_TRAIN_HORNS [89]
constexpr uint32_t kHashVehPlanes        = 0x157D12F9u; // VEHICLES_PLANES [90]
constexpr uint32_t kHashVehAutosEngines  = 0x56988B46u; // VEHICLES_AUTOS_ENGINES [97]
constexpr uint32_t kHashVehAutosHorns    = 0xE8690029u; // VEHICLES_AUTOS_HORNS [99]
constexpr uint32_t kHashVehAutosDoors    = 0xC7A1B682u; // VEHICLES_AUTOS_DOORS [100]
constexpr uint32_t kHashVehCollisions    = 0xADB0965Eu; // COLLISIONS_VEHICLES [106]

// ---------------------------------------------------------------------------
// Runtime state (audio thread + lock-free handoff to script thread)
// ---------------------------------------------------------------------------
using CommitCategorySettingsFn = void (*)();

uintptr_t g_gameBase = 0;
int g_commitHookId = 0;
CommitCategorySettingsFn g_origCommitCategorySettings = nullptr;
std::atomic<bool> g_hookActive{false};

std::string g_iniPath;

struct ResolvedIndices {
    bool initialized = false;
    int totalCategories = 0;
    int resolvedCount = 0;
    int expectedCount = 30;

    // Main categories
    int16_t base = -1;
    int16_t gameWorld = -1;
    int16_t ambience = -1;
    int16_t weapons = -1;
    int16_t peds = -1;
    int16_t speech = -1;
    int16_t vehicles = -1;
    int16_t collisions = -1;
    int16_t frontendGame = -1;
    int16_t weather = -1;
    int16_t cutscenes = -1;
    int16_t frontendMenu = -1;
    int16_t interactiveMusic = -1;
    int16_t musicLoading = -1;
    int16_t radio = -1;
    int16_t score = -1;
    int16_t musicOneshot = -1;

    // Vehicle sub-categories
    int16_t vehHelis = -1;
    int16_t vehWheels = -1;
    int16_t vehSirens = -1;
    int16_t vehBrakes = -1;
    int16_t vehBoats = -1;
    int16_t vehBoatsHorns = -1;
    int16_t vehTrain = -1;
    int16_t vehTrainHorns = -1;
    int16_t vehPlanes = -1;
    int16_t vehAutosEngines = -1;
    int16_t vehAutosHorns = -1;
    int16_t vehAutosDoors = -1;
    int16_t vehCollisions = -1;

    // Ancestor flags for clean bus isolation
    bool speechUnderGameWorld = false;
    bool frontendGameUnderGameWorld = false;
    bool radioUnderVehicles = false;
};

ResolvedIndices g_idx;

// Radio dialogue ducking state (owned exclusively by the audio thread)
float g_baselineRadioCtrlDb = 0.0f;
bool g_hasBaselineRadioCtrlDb = false;
float g_prevRadioDuckCompDb = 0.0f;
int g_duckReleaseTicks = 0;
constexpr int kMaxDuckReleaseTicks = 240; // ~1.2-2.4s smooth release tail after speech ends

// Lock-free telemetry published from audio thread -> script thread via seqlock
struct TelemetryShared {
    std::atomic<uint64_t> seq{0};
    LiveTelemetry data{};
};
TelemetryShared g_telemetryShared;

// Script-thread diagnostic tracking for live ducking log
bool g_lastLoggedDuckActive = false;
uint32_t g_lastLoggedSceneMask = 0;
float g_peakDuckDropDb = 0.0f;
float g_peakDuckCompDb = 0.0f;
DWORD g_lastTelemetryLogTick = 0;

// ---------------------------------------------------------------------------
// Low-level safe memory helpers for audio pool access (audio thread only)
// ---------------------------------------------------------------------------
struct CategoryPoolView {
    uint8_t* elements = nullptr;
    int32_t capacity = 0;
    uint64_t stride = 0;
    uint32_t* bitmap = nullptr;
    uint8_t* resolvedBase = nullptr;
};

bool ReadCategoryPoolView(CategoryPoolView& out) {
    if (g_gameBase == 0) return false;
    auto* poolObj = *reinterpret_cast<uint8_t* const*>(g_gameBase + kRvaCategoryPoolPtr);
    auto* resolved = *reinterpret_cast<uint8_t* const*>(g_gameBase + kRvaResolvedSettingsPtr);
    if (!poolObj || !resolved) return false;

    out.elements = *reinterpret_cast<uint8_t* const*>(poolObj + kPoolBasePtrOff);
    out.capacity = *reinterpret_cast<const int32_t*>(poolObj + kPoolCapacityOff);
    out.stride = *reinterpret_cast<const uint64_t*>(poolObj + kPoolStrideOff);
    out.bitmap = *reinterpret_cast<uint32_t* const*>(poolObj + kPoolBitmapPtrOff);
    out.resolvedBase = resolved;

    if (!out.elements || !out.bitmap || out.capacity <= 0 || out.capacity > 4096) return false;
    if (out.stride < 0x140 || out.stride > 0x400) return false;
    return true;
}

inline bool IsCategorySlotActive(const CategoryPoolView& pv, int idx) {
    if (idx < 0 || idx >= pv.capacity) return false;
    const uint32_t word = pv.bitmap[static_cast<uint32_t>(idx) >> 5];
    return (word & (1u << (static_cast<uint32_t>(idx) & 31u))) != 0;
}

inline uint8_t* GetCategoryPtrByIndex(const CategoryPoolView& pv, int idx) {
    if (!IsCategorySlotActive(pv, idx)) return nullptr;
    return pv.elements + static_cast<size_t>(idx) * static_cast<size_t>(pv.stride);
}

inline uint8_t* GetResolvedPtrByIndex(const CategoryPoolView& pv, int idx) {
    if (idx < 0 || idx >= pv.capacity) return nullptr;
    return pv.resolvedBase + static_cast<size_t>(idx) * kResStride;
}

// Always resolves against the canonical static category table ([0..staticCount-1]),
// never picking up a transient dynamic mixgroup copy ([168..380]).
int16_t FindStaticCategoryIndexByHash(const CategoryPoolView& pv, uint32_t targetHash) {
    const int32_t staticCount = *reinterpret_cast<const int32_t*>(g_gameBase + kRvaStaticCategoryCount);
    const uint8_t* table = *reinterpret_cast<uint8_t* const*>(g_gameBase + kRvaSortedCategoryTablePtr);
    if (table && staticCount > 0 && staticCount <= 4096) {
        int lo = 0;
        int hi = staticCount - 1;
        while (lo <= hi) {
            const int mid = (lo + hi) >> 1;
            const uint8_t* entry = table + static_cast<size_t>(mid) * 16;
            const uint32_t h = *reinterpret_cast<const uint32_t*>(entry + 8);
            if (h == targetHash) {
                const uint8_t* cat = *reinterpret_cast<uint8_t* const*>(entry + 0);
                if (cat) {
                    return *reinterpret_cast<const int16_t*>(cat + kCatSelfIdxOff);
                }
                break;
            }
            if (h < targetHash) lo = mid + 1;
            else hi = mid - 1;
        }
    }

    const int limit = (staticCount > 0 && staticCount < pv.capacity) ? staticCount : pv.capacity;
    for (int i = 0; i < limit; ++i) {
        const uint8_t* cat = GetCategoryPtrByIndex(pv, i);
        if (!cat) continue;
        if (*reinterpret_cast<const uint32_t*>(cat + kCatNameHashOff) == targetHash) {
            return static_cast<int16_t>(i);
        }
    }
    return -1;
}

bool InheritsVolumeFrom(const CategoryPoolView& pv, int16_t childIdx, int16_t ancestorIdx) {
    if (childIdx < 0 || ancestorIdx < 0 || childIdx == ancestorIdx) return false;
    int16_t cur = childIdx;
    for (int hop = 0; hop < 32; ++hop) {
        const uint8_t* cat = GetCategoryPtrByIndex(pv, cur);
        if (!cat) return false;
        const uint8_t flags = *reinterpret_cast<const uint8_t*>(cat + kCatFlagsOff);
        if ((flags & 1u) != 0) return false;
        const int16_t parent = *reinterpret_cast<const int16_t*>(cat + kCatParentIdxOff);
        if (parent < 0) return false;
        if (parent == ancestorIdx) return true;
        cur = parent;
    }
    return false;
}

void ResolveCategoryIndicesIfNeeded(const CategoryPoolView& pv) {
    if (g_idx.initialized) return;

    const int32_t total = *reinterpret_cast<const int32_t*>(g_gameBase + kRvaTotalCategoryCount);
    if (total <= 0) return;

    g_idx.totalCategories = total;

    g_idx.base             = FindStaticCategoryIndexByHash(pv, kHashBase);
    g_idx.gameWorld        = FindStaticCategoryIndexByHash(pv, kHashGameWorld);
    g_idx.ambience         = FindStaticCategoryIndexByHash(pv, kHashAmbience);
    g_idx.weapons          = FindStaticCategoryIndexByHash(pv, kHashWeapons);
    g_idx.peds             = FindStaticCategoryIndexByHash(pv, kHashPeds);
    g_idx.speech           = FindStaticCategoryIndexByHash(pv, kHashSpeech);
    g_idx.vehicles         = FindStaticCategoryIndexByHash(pv, kHashVehicles);
    g_idx.collisions       = FindStaticCategoryIndexByHash(pv, kHashCollisions);
    g_idx.frontendGame     = FindStaticCategoryIndexByHash(pv, kHashFrontendGame);
    g_idx.weather          = FindStaticCategoryIndexByHash(pv, kHashWeather);
    g_idx.cutscenes        = FindStaticCategoryIndexByHash(pv, kHashCutscenes);
    g_idx.frontendMenu     = FindStaticCategoryIndexByHash(pv, kHashFrontendMenu);
    g_idx.interactiveMusic = FindStaticCategoryIndexByHash(pv, kHashInteractiveMusic);
    g_idx.musicLoading     = FindStaticCategoryIndexByHash(pv, kHashMusicLoading);
    g_idx.radio            = FindStaticCategoryIndexByHash(pv, kHashRadio);
    g_idx.score            = FindStaticCategoryIndexByHash(pv, kHashScore);
    g_idx.musicOneshot     = FindStaticCategoryIndexByHash(pv, kHashMusicOneshot);

    g_idx.vehHelis         = FindStaticCategoryIndexByHash(pv, kHashVehHelis);
    g_idx.vehWheels        = FindStaticCategoryIndexByHash(pv, kHashVehWheels);
    g_idx.vehSirens        = FindStaticCategoryIndexByHash(pv, kHashVehSirens);
    g_idx.vehBrakes        = FindStaticCategoryIndexByHash(pv, kHashVehBrakes);
    g_idx.vehBoats         = FindStaticCategoryIndexByHash(pv, kHashVehBoats);
    g_idx.vehBoatsHorns    = FindStaticCategoryIndexByHash(pv, kHashVehBoatsHorns);
    g_idx.vehTrain         = FindStaticCategoryIndexByHash(pv, kHashVehTrain);
    g_idx.vehTrainHorns    = FindStaticCategoryIndexByHash(pv, kHashVehTrainHorns);
    g_idx.vehPlanes        = FindStaticCategoryIndexByHash(pv, kHashVehPlanes);
    g_idx.vehAutosEngines  = FindStaticCategoryIndexByHash(pv, kHashVehAutosEngines);
    g_idx.vehAutosHorns    = FindStaticCategoryIndexByHash(pv, kHashVehAutosHorns);
    g_idx.vehAutosDoors    = FindStaticCategoryIndexByHash(pv, kHashVehAutosDoors);
    g_idx.vehCollisions    = FindStaticCategoryIndexByHash(pv, kHashVehCollisions);

    const int16_t all[] = {
        g_idx.base, g_idx.gameWorld, g_idx.ambience, g_idx.weapons, g_idx.peds,
        g_idx.speech, g_idx.vehicles, g_idx.collisions, g_idx.frontendGame, g_idx.weather,
        g_idx.cutscenes, g_idx.frontendMenu, g_idx.interactiveMusic, g_idx.musicLoading,
        g_idx.radio, g_idx.score, g_idx.musicOneshot,
        g_idx.vehHelis, g_idx.vehWheels, g_idx.vehSirens, g_idx.vehBrakes,
        g_idx.vehBoats, g_idx.vehBoatsHorns, g_idx.vehTrain, g_idx.vehTrainHorns,
        g_idx.vehPlanes, g_idx.vehAutosEngines, g_idx.vehAutosHorns, g_idx.vehAutosDoors,
        g_idx.vehCollisions
    };
    g_idx.expectedCount = static_cast<int>(sizeof(all) / sizeof(all[0]));
    int count = 0;
    for (int16_t id : all) {
        if (id >= 0) ++count;
    }
    g_idx.resolvedCount = count;

    g_idx.speechUnderGameWorld       = InheritsVolumeFrom(pv, g_idx.speech, g_idx.gameWorld);
    g_idx.frontendGameUnderGameWorld = InheritsVolumeFrom(pv, g_idx.frontendGame, g_idx.gameWorld);
    g_idx.radioUnderVehicles         = InheritsVolumeFrom(pv, g_idx.radio, g_idx.vehicles);

    if (count > 0) {
        g_idx.initialized = true;
    }
}

float ReadSceneApplyWeight(const uint8_t* scenePtr, uint32_t varHash) {
    if (!scenePtr) return 0.0f;
    const int32_t varCount = *reinterpret_cast<const int32_t*>(scenePtr + 0xD0);
    if (varCount <= 0 || varCount > 24) return 0.0f;
    const uint8_t* arr = scenePtr + 0x10;
    for (int i = 0; i < varCount; ++i) {
        const uint32_t h = *reinterpret_cast<const uint32_t*>(arr + static_cast<size_t>(i) * 8);
        if (h == varHash) {
            const float val = *reinterpret_cast<const float*>(arr + static_cast<size_t>(i) * 8 + 4);
            if (std::isfinite(val)) return val;
            return 0.0f;
        }
    }
    return 0.0f;
}

void ReadSpeechDuckingState(uint32_t& outMask, float& outMaxWeight, float& outRadioCtrlGain) {
    outMask = 0;
    outMaxWeight = 0.0f;
    outRadioCtrlGain = 1.0f;

    for (int i = 0; i < 7; ++i) {
        const uint8_t* scenePtr = *reinterpret_cast<uint8_t* const*>(g_gameBase + kRvaSpeechSceneSlots[i]);
        if (!scenePtr) continue;
        const uint32_t varHash = (i == 6) ? kSceneVarApplySlot19 : kSceneVarApplyDefault;
        const float w = ReadSceneApplyWeight(scenePtr, varHash);
        outMask |= (1u << static_cast<uint32_t>(i));
        if (w > outMaxWeight) outMaxWeight = w;
    }

    const uint8_t* radioDuckCtrl = *reinterpret_cast<uint8_t* const*>(g_gameBase + kRvaRadioDuckControllerPtr);
    if (radioDuckCtrl) {
        const float g = *reinterpret_cast<const float*>(radioDuckCtrl + 0x08);
        if (std::isfinite(g)) outRadioCtrlGain = g;
    }
}

// ---------------------------------------------------------------------------
// Audio-thread hook: audCategoryManager::CommitCategorySettings (0x1452710C0)
// Lock-free, zero heap allocation, restores every mutated audCategory field
// immediately after orig_CommitCategorySettings() finishes resolving.
// ---------------------------------------------------------------------------
struct SavedDelta {
    float* ptr;
    float origValue;
};

void AddPendingDelta(SavedDelta* list, int& count, int maxCount,
                     const CategoryPoolView& pv, int16_t catIdx, float deltaDb) {
    if (catIdx < 0 || std::fabs(deltaDb) < 0.0001f) return;
    uint8_t* cat = GetCategoryPtrByIndex(pv, catIdx);
    if (!cat) return;
    float* dynPtr = reinterpret_cast<float*>(cat + kCatDynamicVolDbOff);
    for (int i = 0; i < count; ++i) {
        if (list[i].ptr == dynPtr) {
            *dynPtr += deltaDb;
            return;
        }
    }
    if (count >= maxCount) return;
    list[count].ptr = dynPtr;
    list[count].origValue = *dynPtr;
    ++count;
    *dynPtr += deltaDb;
}

std::atomic<int> g_inFlight{0};

struct ScopedInFlight {
    ScopedInFlight() { g_inFlight.fetch_add(1, std::memory_order_acq_rel); }
    ~ScopedInFlight() { g_inFlight.fetch_sub(1, std::memory_order_acq_rel); }
};

void HookCommitCategorySettings() {
    ScopedInFlight guard;
    const CommitCategorySettingsFn orig = g_origCommitCategorySettings;
    if (!orig) return;

    if (!g_hookActive.load(std::memory_order_acquire)) {
        orig();
        return;
    }

    CategoryPoolView pv;
    const bool validPool = ReadCategoryPoolView(pv);
    if (validPool) {
        ResolveCategoryIndicesIfNeeded(pv);
    }

    constexpr int kMaxSavedDeltas = 48;
    SavedDelta saved[kMaxSavedDeltas];
    int savedCount = 0;

    const bool modEnabled = g_settings.enabled.load(std::memory_order_relaxed);

    if (validPool && g_idx.initialized && modEnabled) {
        // Main sliders
        const float masterDb     = PercentToDeltaDb(g_settings.masterPct.load(std::memory_order_relaxed));
        const float vehiclesDb   = PercentToDeltaDb(g_settings.vehiclesPct.load(std::memory_order_relaxed));
        const float gameWorldDb  = PercentToDeltaDb(g_settings.gameWorldPct.load(std::memory_order_relaxed));
        const float weaponsDb    = PercentToDeltaDb(g_settings.weaponsPct.load(std::memory_order_relaxed));
        const float speechDb     = PercentToDeltaDb(g_settings.speechPct.load(std::memory_order_relaxed));
        const float radioDb      = PercentToDeltaDb(g_settings.radioPct.load(std::memory_order_relaxed));
        const float musicDb      = PercentToDeltaDb(g_settings.musicPct.load(std::memory_order_relaxed));
        const float ambienceDb   = PercentToDeltaDb(g_settings.ambiencePct.load(std::memory_order_relaxed));
        const float weatherDb    = PercentToDeltaDb(g_settings.weatherPct.load(std::memory_order_relaxed));
        const float pedsDb       = PercentToDeltaDb(g_settings.pedsPct.load(std::memory_order_relaxed));
        const float collisionsDb = PercentToDeltaDb(g_settings.collisionsPct.load(std::memory_order_relaxed));
        const float cutscenesDb  = PercentToDeltaDb(g_settings.cutscenesPct.load(std::memory_order_relaxed));
        const float hudDb        = PercentToDeltaDb(g_settings.hudPct.load(std::memory_order_relaxed));

        // Vehicle sub-mix sliders
        const float vehEnginesDb    = PercentToDeltaDb(g_settings.vehEnginesPct.load(std::memory_order_relaxed));
        const float vehWheelsDb     = PercentToDeltaDb(g_settings.vehWheelsPct.load(std::memory_order_relaxed));
        const float vehSirensDb     = PercentToDeltaDb(g_settings.vehSirensPct.load(std::memory_order_relaxed));
        const float vehBrakesDb     = PercentToDeltaDb(g_settings.vehBrakesPct.load(std::memory_order_relaxed));
        const float vehHornsDb      = PercentToDeltaDb(g_settings.vehHornsPct.load(std::memory_order_relaxed));
        const float vehDoorsDb      = PercentToDeltaDb(g_settings.vehDoorsPct.load(std::memory_order_relaxed));
        const float vehAircraftDb   = PercentToDeltaDb(g_settings.vehAircraftPct.load(std::memory_order_relaxed));
        const float vehBoatsDb      = PercentToDeltaDb(g_settings.vehBoatsPct.load(std::memory_order_relaxed));
        const float vehTrainsDb     = PercentToDeltaDb(g_settings.vehTrainsPct.load(std::memory_order_relaxed));
        const float vehCollisionsDb = PercentToDeltaDb(g_settings.vehCollisionsPct.load(std::memory_order_relaxed));

        // 1. Master applies ONLY to static BASE [0] (never to dynamic mixgroup overlay roots)
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.base, masterDb);

        // 2. Game World / SFX bus (keep Speech & HUD independent of Game World scaling)
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.gameWorld, gameWorldDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.ambience, ambienceDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.weapons, weaponsDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.peds, pedsDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.weather, weatherDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.collisions, collisionsDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.cutscenes, cutscenesDb);

        const float effectiveSpeechDb = g_idx.speechUnderGameWorld ? (speechDb - gameWorldDb) : speechDb;
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.speech, effectiveSpeechDb);

        // HUD / UI: FRONTEND_MENU + FRONTEND_GAME (isolated from Game World)
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.frontendMenu, hudDb);
        const float effectiveFrontendGameDb = g_idx.frontendGameUnderGameWorld ? (hudDb - gameWorldDb) : hudDb;
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.frontendGame, effectiveFrontendGameDb);

        // 3. Music / Score (all non-radio music branches)
        if (std::fabs(musicDb) >= 0.0001f) {
            AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.interactiveMusic, musicDb);
            AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.score, musicDb);
            AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.musicOneshot, musicDb);
            AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.musicLoading, musicDb);
        }

        // 4. Radio + Radio Dialogue Ducking compensation
        float effectiveRadioDb = radioDb + g_prevRadioDuckCompDb;
        if (g_idx.radioUnderVehicles && std::fabs(vehiclesDb) >= 0.0001f) {
            effectiveRadioDb -= vehiclesDb;
        }
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.radio, effectiveRadioDb);

        // 5. Vehicles master bus + Vehicle Sub-Mix categories
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.vehicles, vehiclesDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.vehAutosEngines, vehEnginesDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.vehWheels, vehWheelsDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.vehSirens, vehSirensDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.vehBrakes, vehBrakesDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.vehAutosHorns, vehHornsDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.vehBoatsHorns, vehHornsDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.vehTrainHorns, vehHornsDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.vehAutosDoors, vehDoorsDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.vehHelis, vehAircraftDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.vehPlanes, vehAircraftDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.vehBoats, vehBoatsDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.vehTrain, vehTrainsDb);
        AddPendingDelta(saved, savedCount, kMaxSavedDeltas, pv, g_idx.vehCollisions, vehCollisionsDb);
    }

    // Resolve entire category tree with our temporary deltas active
    orig();

    // Immediately restore every modified audCategory::dynamicVolumeDb (+0x70)
    for (int i = savedCount - 1; i >= 0; --i) {
        *(saved[i].ptr) = saved[i].origValue;
    }

    if (!validPool || !g_idx.initialized) {
        return;
    }

    // 6. Inspect live speech-ducking state and update Radio Dialogue Ducking compensation
    uint32_t speechMask = 0;
    float maxSpeechWeight = 0.0f;
    float radioCtrlGain = 1.0f;
    ReadSpeechDuckingState(speechMask, maxSpeechWeight, radioCtrlGain);

    float curRadioCtrlDb = 0.0f;
    float curRadioResDb = 0.0f;
    if (g_idx.radio >= 0) {
        const uint8_t* rres = GetResolvedPtrByIndex(pv, g_idx.radio);
        if (rres) {
            curRadioResDb  = *reinterpret_cast<const float*>(rres + kResVolDbOff);
            curRadioCtrlDb = *reinterpret_cast<const float*>(rres + kResCtrlVolDbOff);
        }
    }

    const bool speechSceneActive = (speechMask != 0 && maxSpeechWeight > 0.001f);
    const bool directCtrlDucking = (radioCtrlGain > 0.0001f && radioCtrlGain < 0.995f);
    const bool speechActiveNow = speechSceneActive || directCtrlDucking;

    float duckDropDb = 0.0f;
    const int duckPct = std::clamp(g_settings.radioDialogueDuckPct.load(std::memory_order_relaxed), 0, 200);

    if (!modEnabled || duckPct == 100) {
        g_prevRadioDuckCompDb = 0.0f;
        g_duckReleaseTicks = 0;
        if (!speechActiveNow && curRadioCtrlDb > -45.0f) {
            g_baselineRadioCtrlDb = curRadioCtrlDb;
            g_hasBaselineRadioCtrlDb = true;
        }
    } else if (curRadioCtrlDb <= -50.0f) {
        // Hard-muted radio (pause menu, cutscene, radio off): never unmute!
        g_prevRadioDuckCompDb = 0.0f;
        g_duckReleaseTicks = 0;
    } else if (speechActiveNow) {
        g_duckReleaseTicks = kMaxDuckReleaseTicks;
        if (g_hasBaselineRadioCtrlDb) {
            duckDropDb = curRadioCtrlDb - g_baselineRadioCtrlDb;
            if (duckDropDb < -0.05f && duckDropDb > -40.0f) {
                const float scale = static_cast<float>(duckPct) * 0.01f;
                const float comp = (scale - 1.0f) * duckDropDb;
                g_prevRadioDuckCompDb = std::clamp(comp, -24.0f, 30.0f);
            } else {
                g_prevRadioDuckCompDb = 0.0f;
            }
        }
    } else if (g_duckReleaseTicks > 0 && g_hasBaselineRadioCtrlDb) {
        duckDropDb = curRadioCtrlDb - g_baselineRadioCtrlDb;
        if (duckDropDb < -0.15f && duckDropDb > -40.0f) {
            const float scale = static_cast<float>(duckPct) * 0.01f;
            const float comp = (scale - 1.0f) * duckDropDb;
            g_prevRadioDuckCompDb = std::clamp(comp, -24.0f, 30.0f);
            --g_duckReleaseTicks;
        } else {
            g_prevRadioDuckCompDb = 0.0f;
            g_duckReleaseTicks = 0;
            g_baselineRadioCtrlDb = curRadioCtrlDb;
        }
    } else {
        g_prevRadioDuckCompDb = 0.0f;
        if (curRadioCtrlDb > -45.0f) {
            g_baselineRadioCtrlDb = curRadioCtrlDb;
            g_hasBaselineRadioCtrlDb = true;
        }
    }

    // 7. Publish lock-free telemetry
    static uint64_t s_tickCounter = 0;
    ++s_tickCounter;

    if (speechActiveNow || (s_tickCounter & 7ULL) == 0ULL) {
        const uint64_t seq = g_telemetryShared.seq.load(std::memory_order_relaxed);
        g_telemetryShared.seq.store(seq + 1, std::memory_order_release);

        LiveTelemetry& t = g_telemetryShared.data;
        t.tickCount = s_tickCounter;
        t.hookInstalled = true;
        t.categoriesResolved = g_idx.initialized;
        t.resolvedCount = g_idx.resolvedCount;
        t.expectedCount = g_idx.expectedCount;
        t.totalCategories = g_idx.totalCategories;

        if (g_idx.base >= 0) {
            if (const uint8_t* r = GetResolvedPtrByIndex(pv, g_idx.base))
                t.baseResolvedDb = *reinterpret_cast<const float*>(r + kResVolDbOff);
        }
        if (g_idx.vehicles >= 0) {
            if (const uint8_t* r = GetResolvedPtrByIndex(pv, g_idx.vehicles))
                t.vehiclesResolvedDb = *reinterpret_cast<const float*>(r + kResVolDbOff);
        }
        if (g_idx.vehAutosEngines >= 0) {
            if (const uint8_t* r = GetResolvedPtrByIndex(pv, g_idx.vehAutosEngines))
                t.vehEnginesResolvedDb = *reinterpret_cast<const float*>(r + kResVolDbOff);
        }
        if (g_idx.speech >= 0) {
            if (const uint8_t* r = GetResolvedPtrByIndex(pv, g_idx.speech))
                t.speechResolvedDb = *reinterpret_cast<const float*>(r + kResVolDbOff);
        }
        t.radioResolvedDb = curRadioResDb;
        t.radioCtrlDb = curRadioCtrlDb;
        t.radioBaselineCtrlDb = g_baselineRadioCtrlDb;
        t.radioDuckDropDb = duckDropDb;
        t.radioDuckCompDb = g_prevRadioDuckCompDb;
        t.activeSpeechSceneMask = speechMask;
        t.maxSpeechSceneWeight = maxSpeechWeight;
        t.radioDuckCtrlGain = radioCtrlGain;
        t.speechDuckingActive = speechActiveNow;

        g_telemetryShared.seq.store(seq + 2, std::memory_order_release);
    }
}

std::string Trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

int ClampVolPct(int v) {
    return std::clamp(v, 0, 400);
}

int ClampDuckPct(int v) {
    return std::clamp(v, 0, 200);
}

} // namespace

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------
void LogInfo(const char* fmt, ...) {
    char body[768] = {};
    va_list args;
    va_start(args, fmt);
    vsnprintf(body, sizeof(body), fmt, args);
    va_end(args);

    char line[832] = {};
    snprintf(line, sizeof(line), "[ExpandedAudio] %s", body);
    logLine(line);
}

float PercentToDeltaDb(int pct) {
    if (pct <= 0) return -100.0f;
    if (pct == 100) return 0.0f;
    const float lin = static_cast<float>(pct) * 0.01f;
    return 20.0f * std::log10(lin);
}

void InitPaths(HMODULE mod) {
    char path[MAX_PATH] = {};
    if (GetModuleFileNameA(mod, path, MAX_PATH) == 0) {
        g_iniPath = "ExpandedAudio.ini";
        return;
    }
    std::string dir(path);
    const size_t slash = dir.find_last_of("\\/");
    if (slash != std::string::npos) {
        dir.resize(slash + 1);
    } else {
        dir.clear();
    }
    g_iniPath = dir + "ExpandedAudio.ini";
}

bool LoadConfig() {
    if (g_iniPath.empty()) return false;
    std::ifstream in(g_iniPath);
    if (!in.is_open()) {
        SaveConfig();
        return false;
    }

    std::string line;
    while (std::getline(in, line)) {
        const std::string t = Trim(line);
        if (t.empty() || t[0] == '#' || t[0] == ';' || t[0] == '[') continue;
        const size_t eq = t.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = Trim(t.substr(0, eq));
        const std::string valStr = Trim(t.substr(eq + 1));
        int v = 0;
        try {
            v = std::stoi(valStr);
        } catch (...) {
            continue;
        }

        if (key == "enabled") g_settings.enabled.store(v != 0, std::memory_order_relaxed);
        else if (key == "master_pct") g_settings.masterPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "vehicles_pct") g_settings.vehiclesPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "game_world_pct") g_settings.gameWorldPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "weapons_pct") g_settings.weaponsPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "speech_pct") g_settings.speechPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "radio_pct") g_settings.radioPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "music_pct") g_settings.musicPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "ambience_pct") g_settings.ambiencePct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "weather_pct") g_settings.weatherPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "peds_pct") g_settings.pedsPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "collisions_pct") g_settings.collisionsPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "cutscenes_pct") g_settings.cutscenesPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "hud_pct") g_settings.hudPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "veh_engines_pct") g_settings.vehEnginesPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "veh_wheels_pct") g_settings.vehWheelsPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "veh_sirens_pct") g_settings.vehSirensPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "veh_brakes_pct") g_settings.vehBrakesPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "veh_horns_pct") g_settings.vehHornsPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "veh_doors_pct") g_settings.vehDoorsPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "veh_aircraft_pct") g_settings.vehAircraftPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "veh_boats_pct") g_settings.vehBoatsPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "veh_trains_pct") g_settings.vehTrainsPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "veh_collisions_pct") g_settings.vehCollisionsPct.store(ClampVolPct(v), std::memory_order_relaxed);
        else if (key == "radio_dialogue_duck_pct") g_settings.radioDialogueDuckPct.store(ClampDuckPct(v), std::memory_order_relaxed);
        else if (key == "log_ducking_telemetry") g_settings.logDuckingTelemetry.store(v != 0, std::memory_order_relaxed);
    }

    LogInfo("Loaded config from %s (Master=%d%% Vehicles=%d%% Engines=%d%% Radio=%d%% Duck=%d%%)",
            g_iniPath.c_str(),
            g_settings.masterPct.load(std::memory_order_relaxed),
            g_settings.vehiclesPct.load(std::memory_order_relaxed),
            g_settings.vehEnginesPct.load(std::memory_order_relaxed),
            g_settings.radioPct.load(std::memory_order_relaxed),
            g_settings.radioDialogueDuckPct.load(std::memory_order_relaxed));
    return true;
}

bool SaveConfig() {
    if (g_iniPath.empty()) return false;
    std::ofstream out(g_iniPath, std::ios::trunc);
    if (!out.is_open()) return false;

    out << "# ExpandedAudio configuration (GTA VI 1.0.2.1)\n";
    out << "# Volume sliders are in percent: 0 = Mute (-100 dB), 100 = Vanilla (0 dB), 200 = +6.0 dB, 400 = +12.0 dB\n";
    out << "# radio_dialogue_duck_pct: 0 = No radio ducking during dialogue, 100 = Vanilla, 200 = 2x deeper ducking\n\n";
    out << "[Audio]\n";
    out << "enabled = " << (g_settings.enabled.load(std::memory_order_relaxed) ? 1 : 0) << "\n";
    out << "master_pct = " << g_settings.masterPct.load(std::memory_order_relaxed) << "\n";
    out << "vehicles_pct = " << g_settings.vehiclesPct.load(std::memory_order_relaxed) << "\n";
    out << "game_world_pct = " << g_settings.gameWorldPct.load(std::memory_order_relaxed) << "\n";
    out << "weapons_pct = " << g_settings.weaponsPct.load(std::memory_order_relaxed) << "\n";
    out << "speech_pct = " << g_settings.speechPct.load(std::memory_order_relaxed) << "\n";
    out << "radio_pct = " << g_settings.radioPct.load(std::memory_order_relaxed) << "\n";
    out << "music_pct = " << g_settings.musicPct.load(std::memory_order_relaxed) << "\n";
    out << "ambience_pct = " << g_settings.ambiencePct.load(std::memory_order_relaxed) << "\n";
    out << "weather_pct = " << g_settings.weatherPct.load(std::memory_order_relaxed) << "\n";
    out << "peds_pct = " << g_settings.pedsPct.load(std::memory_order_relaxed) << "\n";
    out << "collisions_pct = " << g_settings.collisionsPct.load(std::memory_order_relaxed) << "\n";
    out << "cutscenes_pct = " << g_settings.cutscenesPct.load(std::memory_order_relaxed) << "\n";
    out << "hud_pct = " << g_settings.hudPct.load(std::memory_order_relaxed) << "\n";
    out << "radio_dialogue_duck_pct = " << g_settings.radioDialogueDuckPct.load(std::memory_order_relaxed) << "\n";
    out << "log_ducking_telemetry = " << (g_settings.logDuckingTelemetry.load(std::memory_order_relaxed) ? 1 : 0) << "\n\n";
    out << "[VehicleSubMix]\n";
    out << "veh_engines_pct = " << g_settings.vehEnginesPct.load(std::memory_order_relaxed) << "\n";
    out << "veh_wheels_pct = " << g_settings.vehWheelsPct.load(std::memory_order_relaxed) << "\n";
    out << "veh_sirens_pct = " << g_settings.vehSirensPct.load(std::memory_order_relaxed) << "\n";
    out << "veh_brakes_pct = " << g_settings.vehBrakesPct.load(std::memory_order_relaxed) << "\n";
    out << "veh_horns_pct = " << g_settings.vehHornsPct.load(std::memory_order_relaxed) << "\n";
    out << "veh_doors_pct = " << g_settings.vehDoorsPct.load(std::memory_order_relaxed) << "\n";
    out << "veh_aircraft_pct = " << g_settings.vehAircraftPct.load(std::memory_order_relaxed) << "\n";
    out << "veh_boats_pct = " << g_settings.vehBoatsPct.load(std::memory_order_relaxed) << "\n";
    out << "veh_trains_pct = " << g_settings.vehTrainsPct.load(std::memory_order_relaxed) << "\n";
    out << "veh_collisions_pct = " << g_settings.vehCollisionsPct.load(std::memory_order_relaxed) << "\n";
    return out.good();
}

void ResetVehicleMixDefaults() {
    g_settings.vehiclesPct.store(100, std::memory_order_relaxed);
    g_settings.vehEnginesPct.store(100, std::memory_order_relaxed);
    g_settings.vehWheelsPct.store(100, std::memory_order_relaxed);
    g_settings.vehSirensPct.store(100, std::memory_order_relaxed);
    g_settings.vehBrakesPct.store(100, std::memory_order_relaxed);
    g_settings.vehHornsPct.store(100, std::memory_order_relaxed);
    g_settings.vehDoorsPct.store(100, std::memory_order_relaxed);
    g_settings.vehAircraftPct.store(100, std::memory_order_relaxed);
    g_settings.vehBoatsPct.store(100, std::memory_order_relaxed);
    g_settings.vehTrainsPct.store(100, std::memory_order_relaxed);
    g_settings.vehCollisionsPct.store(100, std::memory_order_relaxed);
    SaveConfig();
}

void ResetAllDefaults() {
    g_settings.masterPct.store(100, std::memory_order_relaxed);
    g_settings.gameWorldPct.store(100, std::memory_order_relaxed);
    g_settings.weaponsPct.store(100, std::memory_order_relaxed);
    g_settings.speechPct.store(100, std::memory_order_relaxed);
    g_settings.radioPct.store(100, std::memory_order_relaxed);
    g_settings.musicPct.store(100, std::memory_order_relaxed);
    g_settings.ambiencePct.store(100, std::memory_order_relaxed);
    g_settings.weatherPct.store(100, std::memory_order_relaxed);
    g_settings.pedsPct.store(100, std::memory_order_relaxed);
    g_settings.collisionsPct.store(100, std::memory_order_relaxed);
    g_settings.cutscenesPct.store(100, std::memory_order_relaxed);
    g_settings.hudPct.store(100, std::memory_order_relaxed);
    g_settings.radioDialogueDuckPct.store(100, std::memory_order_relaxed);
    ResetVehicleMixDefaults();
}

bool InstallAudioHooks(HMODULE mod) {
    if (g_hookActive.load(std::memory_order_acquire)) return true;

    void* basePtr = getGameBase();
    if (!basePtr) {
        LogInfo("ERROR: getGameBase() returned null");
        return false;
    }
    g_gameBase = reinterpret_cast<uintptr_t>(basePtr);

    void* target = reinterpret_cast<void*>(g_gameBase + kRvaCommitCategorySettings);
    g_origCommitCategorySettings = nullptr;
    const int id = hookInstall(mod, target,
                               reinterpret_cast<void*>(&HookCommitCategorySettings),
                               reinterpret_cast<void**>(&g_origCommitCategorySettings),
                               kExpectedCommitPrologue,
                               static_cast<int>(sizeof(kExpectedCommitPrologue)));
    if (id <= 0 || !g_origCommitCategorySettings) {
        LogInfo("ERROR: Failed to hook audCategoryManager::CommitCategorySettings at 0x%p (id=%d)",
                target, id);
        return false;
    }

    g_commitHookId = id;
    g_hookActive.store(true, std::memory_order_release);

    LogInfo("Hooked audCategoryManager::CommitCategorySettings at 0x%p (hookId=%d)", target, id);
    return true;
}

void RemoveAudioHooks() {
    if (!g_hookActive.exchange(false, std::memory_order_acq_rel)) return;
    if (g_commitHookId > 0) {
        hookRemove(g_commitHookId);
        g_commitHookId = 0;
    }
    for (int i = 0; i < 50 && g_inFlight.load(std::memory_order_acquire) > 0; ++i) {
        Sleep(1);
    }
    LogInfo("Removed audio hooks cleanly");
}

void GetLiveTelemetry(LiveTelemetry* out) {
    if (!out) return;
    for (int tries = 0; tries < 8; ++tries) {
        const uint64_t s1 = g_telemetryShared.seq.load(std::memory_order_acquire);
        if ((s1 & 1ULL) != 0ULL) continue;
        const LiveTelemetry copy = g_telemetryShared.data;
        const uint64_t s2 = g_telemetryShared.seq.load(std::memory_order_acquire);
        if (s1 == s2) {
            *out = copy;
            out->hookInstalled = g_hookActive.load(std::memory_order_relaxed);
            return;
        }
    }
    *out = LiveTelemetry{};
    out->hookInstalled = g_hookActive.load(std::memory_order_relaxed);
}

void PollDiagnostics() {
    static bool s_loggedResolvedOnce = false;
    LiveTelemetry t;
    GetLiveTelemetry(&t);

    if (t.categoriesResolved && !s_loggedResolvedOnce) {
        s_loggedResolvedOnce = true;
        LogInfo("Milestone 2 ready: resolved %d/%d audio categories (total pool=%d)",
                t.resolvedCount, t.expectedCount, t.totalCategories);
    }

    if (!g_settings.logDuckingTelemetry.load(std::memory_order_relaxed)) {
        g_lastLoggedDuckActive = false;
        return;
    }

    const DWORD now = GetTickCount();
    if (t.speechDuckingActive) {
        if (t.radioDuckDropDb < g_peakDuckDropDb) g_peakDuckDropDb = t.radioDuckDropDb;
        if (std::fabs(t.radioDuckCompDb) > std::fabs(g_peakDuckCompDb)) g_peakDuckCompDb = t.radioDuckCompDb;

        if (!g_lastLoggedDuckActive || t.activeSpeechSceneMask != g_lastLoggedSceneMask || (now - g_lastTelemetryLogTick) >= 1500u) {
            g_lastLoggedDuckActive = true;
            g_lastLoggedSceneMask = t.activeSpeechSceneMask;
            g_lastTelemetryLogTick = now;
            LogInfo("DuckTelemetry ACTIVE | sceneMask=0x%02X maxW=%.2f directGain=%.3f | radioCtrl=%.2f dB (base=%.2f drop=%.2f comp=%+.2f) res=%.2f dB",
                    t.activeSpeechSceneMask, t.maxSpeechSceneWeight, t.radioDuckCtrlGain,
                    t.radioCtrlDb, t.radioBaselineCtrlDb, t.radioDuckDropDb, t.radioDuckCompDb,
                    t.radioResolvedDb);
        }
    } else if (g_lastLoggedDuckActive) {
        g_lastLoggedDuckActive = false;
        LogInfo("DuckTelemetry ENDED  | peakDrop=%.2f dB peakComp=%+.2f dB | radioCtrl=%.2f dB res=%.2f dB",
                g_peakDuckDropDb, g_peakDuckCompDb, t.radioCtrlDb, t.radioResolvedDb);
        g_peakDuckDropDb = 0.0f;
        g_peakDuckCompDb = 0.0f;
        g_lastLoggedSceneMask = 0;
    }
}

} // namespace expaudio
