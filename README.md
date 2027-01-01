# ExpandedAudio

A [ViceHook](https://github.com/0x000NULL/vicehook) ASI plugin for **Grand Theft Auto VI (1.0.2.1)** that expands the game's audio mixer with uncapped volume sliders (up to **400% / +12.0 dB**), a dedicated **Vehicle Sub-Mix** page, and configurable **Radio Ducking during Dialogue**.

---

## Features

- **Uncapped Category Volume Sliders (`0%` – `400%`):** Boost or attenuate individual audio categories beyond vanilla limits (`0%` = Mute / `-100 dB`, `100%` = Vanilla / `0 dB`, `200%` = `+6.0 dB`, `400%` = `+12.0 dB`, in `5%` steps).
- **Clean Bus Isolation:** Scaling **Game World / SFX** leaves **Speech / Dialogue** and **HUD / UI** unaffected, and scaling **Vehicles** leaves **Radio** unaffected.
- **Dedicated Vehicle Sub-Mix:** Fine-tune overall vehicle volume alongside 10 individual vehicle buses — engines, wheels/tyres & skids, sirens, brakes, horns (cars, boats, and trains), doors, aircraft, boats, trains, and vehicle collisions.
- **Configurable Radio Ducking During Dialogue (`0%` – `200%`):** Control how much the game ducks the radio during spoken dialogue — `0%` disables dialogue ducking, `100%` preserves vanilla ducking, and `200%` doubles the ducking depth — without ever unmuting hard-muted radio states (pause menu, cutscenes, or radio off).
- **Live Diagnostics & Telemetry:** Built-in ViceMenu status readout and optional ducking telemetry logging for verifying live resolved dB levels and active speech-ducking scenes.
- **Hot-Reload Safe & Persistent:** Saves all settings automatically to `ExpandedAudio.ini` and cleanly removes its audio-thread hook on unload.

---

## Requirements

- **Game Build:** GTA VI Xbox Series `1.0.2.1`
- **Mod Loader:** [ViceHook](https://github.com/0x000NULL/vicehook) `0.31.0+` (uses `getGameBase`, `hookInstall`, `hookRemove`, `unloadHandlerRegister`, and ViceMenu)

---

## Installation

1. Copy `ExpandedAudio.asi` into your ViceHook `mods\` directory.
2. Launch the game (or **Hot Reload** plugins in ViceMenu).
3. Open ViceMenu (`F4` or `RB + D-pad Right`) → **Plugins** → **Expanded Audio**.

---

## Configuration

Settings are automatically created and saved next to the plugin in `ExpandedAudio.ini`:

```ini
[Audio]
enabled = 1
master_pct = 100
vehicles_pct = 100
game_world_pct = 100
weapons_pct = 100
speech_pct = 100
radio_pct = 100
music_pct = 100
ambience_pct = 100
weather_pct = 100
peds_pct = 100
collisions_pct = 100
cutscenes_pct = 100
hud_pct = 100
radio_dialogue_duck_pct = 100
log_ducking_telemetry = 0

[VehicleSubMix]
veh_engines_pct = 100
veh_wheels_pct = 100
veh_sirens_pct = 100
veh_brakes_pct = 100
veh_horns_pct = 100
veh_doors_pct = 100
veh_aircraft_pct = 100
veh_boats_pct = 100
veh_trains_pct = 100
veh_collisions_pct = 100
```

### ViceMenu Options — Expanded Audio

| Option | Default | Description |
| :--- | :--- | :--- |
| **Enable Expanded Audio** | `On` | Master toggle for all audio category offsets and radio ducking compensation. |
| **Master Volume (%)** | `100%` | Overall master gain (`0%–400%`) applied to the static `BASE` audio category. |
| **Vehicles Volume (%)** | `100%` | Overall vehicle sound volume (`0%–400%`), mirrored with the **Vehicle Sub-Mix** page. |
| **Vehicle Sub-Mix...** | Sub-page | Opens the dedicated **Expanded Audio: Vehicle Mix** page. |
| **Game World / SFX (%)** | `100%` | World sound effects (`0%–400%`), isolated from Speech and HUD/UI. |
| **Weapons Volume (%)** | `100%` | Gunfire, explosions, and weapon SFX (`0%–400%`). |
| **Speech / Dialogue (%)** | `100%` | Character dialogue and speech (`0%–400%`). |
| **Radio Volume (%)** | `100%` | In-game radio stations (`0%–400%`). |
| **Music / Score (%)** | `100%` | Interactive music, score, oneshots, and loading music (`0%–400%`). |
| **Ambience Volume (%)** | `100%` | World ambience (`0%–400%`). |
| **Weather Volume (%)** | `100%` | Rain, wind, and weather SFX (`0%–400%`). |
| **Peds & Animals (%)** | `100%` | Pedestrian and wildlife audio (`0%–400%`). |
| **Collisions Volume (%)** | `100%` | General world collision sounds (`0%–400%`). |
| **Cutscenes Volume (%)** | `100%` | Cutscene audio (`0%–400%`). |
| **HUD / UI Volume (%)** | `100%` | Menu and in-game HUD sound effects (`0%–400%`). |
| **Radio Ducking Depth (%)** | `100%` | Scales dialogue-driven radio ducking (`0%–200%`): `0%` = no ducking, `100%` = vanilla, `200%` = 2× deeper. |
| **Log Radio Ducking Telemetry** | `Off` | Writes live speech-ducking transitions and peak dB drop/compensation values to the ViceHook log. |
| **Inspect Live Audio Status** | Action | Displays a HUD toast and logs hook state, resolved categories, and live dB values. |
| **Reset All Sliders to 100%** | Action | Resets all main, vehicle sub-mix, and ducking sliders to `100%` and saves `ExpandedAudio.ini`. |

### ViceMenu Options — Expanded Audio: Vehicle Mix

| Option | Default | Description |
| :--- | :--- | :--- |
| **Vehicles Overall (%)** | `100%` | Overall vehicle bus volume (`0%–400%`), synced with **Vehicles Volume (%)** on the main page. |
| **Car & Bike Engines (%)** | `100%` | Automobile and motorcycle engine audio (`0%–400%`). |
| **Wheels / Tyres & Skids (%)** | `100%` | Tire roll, road noise, and skid sounds (`0%–400%`). |
| **Sirens (%)** | `100%` | Emergency vehicle sirens (`0%–400%`). |
| **Brakes (%)** | `100%` | Vehicle brake audio (`0%–400%`). |
| **Horns (%)** | `100%` | Car, boat, and train horns (`0%–400%`). |
| **Vehicle Doors (%)** | `100%` | Vehicle door open/close SFX (`0%–400%`). |
| **Aircraft (Helis & Planes)** | `100%` | Helicopter and airplane audio (`0%–400%`). |
| **Boats (%)** | `100%` | Watercraft audio (`0%–400%`). |
| **Trains (%)** | `100%` | Train audio (`0%–400%`). |
| **Vehicle Collisions (%)** | `100%` | Vehicle impact and crash sounds (`0%–400%`). |
| **Reset Vehicle Mix to 100%** | Action | Resets all vehicle sliders back to `100%` and saves `ExpandedAudio.ini`. |

---

## How It Works

`ExpandedAudio` installs a single lock-free, zero-allocation audio-thread hook in `game_scarlett_master.exe` (`1.0.2.1`):

1. **Category Resolution:** Binary-searches RAGE's sorted static audio category table (`sm_SortedCategoryTable`) to resolve 30 canonical static `audCategory` indices by hash, avoiding transient dynamic mixgroup copies.
2. **Non-Destructive Gain Injection (`audCategoryManager::CommitCategorySettings`):** Right before the original `CommitCategorySettings` resolves the category tree, temporarily adds the user's dB deltas (`20 * log10(percent / 100)`) to each targeted category's `dynamicVolumeDb` field, calls the original resolver, and immediately restores every modified field afterward so game state is never corrupted or accumulated.
3. **Tree Isolation:** Checks parent inheritance at initialization (`SPEECH` / `FRONTEND_GAME` under `GAME_WORLD`, `RADIO` under `VEHICLES`) and counter-offsets child buses automatically so main sliders stay independent.
4. **Radio Dialogue Ducking Compensation:** Monitors the game's 7 speech-ducking mix scene slots and the `RADIO` `audCategoryController` gain on every audio commit tick. When dialogue ducking is active (including a smooth release tail), measures the live ducking drop relative to the pre-dialogue baseline and applies `(scale - 1.0) * duckDropDb` to `RADIO` while ignoring hard-muted states (`<= -50 dB`).
5. **Lock-Free Telemetry:** Publishes live category dB readings and ducking state from the audio thread to the script/UI thread using a seqlock.

---

## Building from Source

### Prerequisites

- Windows x64
- Visual Studio 2022 (MSVC x64 C++17 toolset)
- CMake `3.21+`
- ViceHook `0.31.0+` SDK (`inc/` and `ViceHook.lib`)

### Build Commands

```powershell
cmake -S . -B build -A x64 `
  -DVICEHOOK_INC="C:/path/to/ViceHook/SDK/inc" `
  -DVICEHOOK_LIB="C:/path/to/ViceHook/SDK/lib/ViceHook.lib"

cmake --build build --config Release
```

The compiled plugin will be output to `build\Release\ExpandedAudio.asi`.

---

## License

Licensed under the GNU General Public License v3.0 — see [LICENSE.txt](LICENSE.txt) for details.
