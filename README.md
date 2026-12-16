# Miami Nights: Life in the Spotlight — Native PC Port

A native C++17 / SDL2 Windows 10/11 x64 port of *Miami Nights: Life in the Spotlight!* (Nintendo DSiWare `KMEV`).

## Project Structure

- `tools/extract_assets.py` — Extracts NitroFS files, 5-language string tables (`3.bar`), audio (`shutter_sound_32730.wav`, `MIAMI_NIGHTS_DSI.sdat`, `MIAMI_NIGHTS_DSI.sadl`), and `.bar` sub-entries from the original `.nds` ROM.
- `assets/` — Recovered game text, decoded room/catalog data, palettes, sprite atlases, music, and sound effects.
- `src/engine/` — Cross-platform SDL2 backend (`PlatformSDL`), configuration (`Config.hpp`), JSON parser (`JsonLite.hpp`), and 3-slot save/load (`SaveSystem`).
- `src/game/` — Core gameplay simulation (`GameData`, `GameState`): character creation, 16 Miami locations, interactive objects, NPCs & social actions, needs/stats, and story missions.
- `tests/test_engine.cpp` — Automated C++17 core subsystem test suite.

## Controls

| Action | Keyboard / Mouse | Xbox Gamepad |
|---|---|---|
| Move | `W A S D` or Left Click | Left Analog Stick |
| Interact / Confirm | `E` or `Enter` | `A` |
| Phone (Stats & Missions) | `Tab` | `Y` |
| Pause / Back | `Esc` / `Backspace` | `Start` / `B` |
| Quick Save (Slot 1) | `F5` | — |

## Building on Windows 10/11 (x64)

### Prerequisites
- CMake 3.16+
- Visual Studio 2022 (MSVC x64) or MinGW-w64
- SDL2 development libraries (e.g., via `vcpkg install sdl2:x64-windows`)

### Build Steps (PowerShell)
```powershell
cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The executable `MiamiNights.exe`, `SDL2.dll` (when available from the SDL2 package), and the `assets/` folder will be placed in `build/Release/`.
