# Hunters and Ducks

3D first-person duck hunting game built in **C++ / DirectX 11** on top of **LightFeather Engine**.

## Features
- 3D lakeside scene rendered by `lightfeather-renderer` (depth buffer, indexed meshes, directional light, fog, directional shadow map, Blinn-Phong materials) with post-processing: HDR bloom, FXAA, ACES tonemap, color grading, vignette, grain and chromatic aberration (configurable in **Settings → Video → POST FX**).
- Procedural geometry only: terrain, pond, dock, reeds, trees, clouds, ducks, shotgun, and particle sprites are generated at startup (no external assets).
- First-person hunter on a dock with mouse/gamepad/keyboard aiming, recoil, muzzle flash/smoke, and hit feedback.
- Animated duck flock: flapping wings, banking flight paths, hit/fall physics, feather bursts, splashes, and score popups.
- Wave/quota progression (5 waves), difficulty presets, score/high score persistence.
- English UI (splash, menu, settings, controls, pause, hunt over, hunt complete) using `lightfeather-ui` + DirectWrite.
- Configurable settings saved to `hunters_and_ducks.cfg/.dat/.json`; rebinds saved to `lightfeather_input.cfg`.
- Built-in frame profiler (`F3`) and optional low-latency present path.
- Engine-owned job system (`Engine::Jobs()`) with a lazily created worker pool, work stealing, `ParallelFor`, completion handles and safe nested waits.
- Per-frame `LinearArena` (`Engine::FrameArena()`) with on-demand virtual-memory commits, aligned allocation, rollback markers and zero-allocation reuse.
- Reusable DirectX 11 2D vertex batching with one-call growth for large text batches, live grow/split counters in the profiler and pixel-verified resize/device lifecycle tests.

## Controls
Default bindings (can be changed in **Controls**):
- `Mouse` / `W A S D` / `Arrow keys` / right stick / D-pad: aim
- `Left Mouse Button` / `Space` / gamepad `A` / right trigger: fire
- `Ctrl+M`: toggle pointer lock (relative mouse) during play
- `Esc` / gamepad `B`: pause / back
- `F3`: show/hide profiler overlay

Mouse mode (Settings → Input):
- **LOCKED**: pointer lock, mouse delta controls aim (recommended).
- **CURSOR**: cursor position maps to aim.

## Settings and saved data
Runtime-generated files (ignored by git):
- `hunters_and_ducks.cfg` - human-editable text config (settings + profile)
- `hunters_and_ducks.dat` - binary snapshot
- `hunters_and_ducks.json` - JSON export
- `lightfeather_input.cfg` - input bindings
- `profiler.csv` - frame profiler log

## Build (Windows)
Requirements: `clang++` (LLVM) on PATH, Windows SDK / D3D11 libraries (the script also picks up MSYS2 MinGW if present).

```bat
run.bat build
```

Or just:

```bat
run.bat
```

The script compiles with clang and launches `build\HuntersAndDucks.exe`.

## CMake (clang++)
```powershell
cmake -S . -B build-cmake -G Ninja -DCMAKE_CXX_COMPILER=clang++
cmake --build build-cmake
```

## Project structure
- `include/game_config.h` - single source of truth for balance, layout, strings, and config keys/defaults
- `include/hunters_and_ducks.h` - game state/types and method declarations
- `src/hunters_and_ducks.cpp` - lifecycle/frame orchestration/input contexts
- `src/game_config.cpp` - config load/save/migration, bindings, UI theme setup
- `src/game_simulation.cpp` - waves, aiming, shotgun, duck flight/fall, particles
- `src/game_scene.cpp` - procedural 3D mesh building and 3D rendering
- `src/game_ui.cpp` - HUD and all screens
- `src/main.cpp` - WinMain entry point
- `run.bat` - clang build/run script
- `deps/lightfeather-engine` - engine core, job system and frame arena (`include/lightfeather_jobs.h`, `src/lightfeather_jobs.cpp`, `include/lightfeather_memory.h`, `src/lightfeather_memory.cpp`), plus renderer/input/ui/data/math submodules
