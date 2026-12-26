# Hunters and Ducks

3D first-person duck hunting game built in **C++ / DirectX 11** on top of **LightFeather Engine**.

## Features
- Golden-hour lakeside scene rendered by `lightfeather-renderer` with smooth indexed meshes, directional and local point lighting, fog, environment reflections and a directional shadow map. **Settings → Graphics** offers four presets (Low / Medium / High / Ultra, switching to Custom after manual edits), vertical field of view (55–90° in 1° steps), shadow quality, reflection quality, world detail, OFF / FXAA / TAA anti-aliasing, independent 2× / 4× / 8× MSAA, SSAO and a post-processing switch. Temporal anti-aliasing uses subpixel Halton jitter with camera reprojection and neighborhood history clamping; MSAA resolves color and nearest-sample depth before SSAO and TAA; SSAO runs at half resolution with a rotated 12-sample hemisphere and soft blur. Reflections respond on water, damp dock timber, polished gun metal and plumage.
- Authored hero models and art: three duck species use cached LMF1 body/wing meshes with smooth normals and vertex-painted plumage; the first-person shotgun, dock lantern, flora, terrain, water, sky and particles complete the scene. Missing assets fall back to in-code geometry.
- First-person hunter on a dock with mouse/gamepad/keyboard aiming, recoil, muzzle flash/smoke, and hit feedback.
- Animated duck flock: flapping wings, banking flight paths, hit/fall physics, feather bursts, splashes, and score popups.
- Full procedural soundscape powered by the engine's spatial audio mixer: twelve-gauge blast with a delayed pump-action rack, reload clunks, feathery impacts, a bright chime for golden ducks, duck calls with distance attenuation and Doppler, shot-miss splashes and landing thuds, a seamless 24-second pond ambience loop (breeze, water laps, distant birds), hunting-horn wave signals, bell arpeggios, victory/defeat fanfares and subtle interface ticks and chimes. **Settings → Audio** mixes master, music & ambience, sound effects and interface volumes live and can mute everything; levels persist in the config. Missing audio hardware or assets simply leave the game silent.
- Wave/quota progression (5 waves), difficulty presets, score/high score persistence.
- English UI (splash, menu, settings, controls, pause, hunt over, hunt complete) using `lightfeather-ui` + DirectWrite, with smooth hover/focus/press feedback, animated keycap rebinding cards, a polished capture dialog, cinematic curtain transitions with destination cards, a softer pause veil and an animated pre-hunt loading briefing with progress, checklist and rotating field notes.
- Configurable settings saved to `hunters_and_ducks.cfg/.dat/.json`; rebinds saved to `lightfeather_input.cfg`.
- Built-in frame profiler (`F3`) and optional low-latency present path.
- Engine-owned job system (`Engine::Jobs()`) with a lazily created worker pool, work stealing, `ParallelFor`, completion handles and safe nested waits.
- Per-frame `LinearArena` (`Engine::FrameArena()`) with on-demand virtual-memory commits, aligned allocation, rollback markers and zero-allocation reuse.
- Reusable DirectX 11 2D vertex batching with one-call growth for large text batches, live grow/split counters in the profiler and pixel-verified resize/device lifecycle tests.

## Controls
Default bindings can be changed from the card-based **Controls** screen by selecting an action and entering a new key, mouse button or gamepad input:
- `Mouse` / `W A S D` / `Arrow keys` / right stick / D-pad: aim
- `Left Mouse Button` / `Space` / gamepad `A` / right trigger: fire
- `Ctrl+M`: toggle pointer lock (relative mouse) during play
- `Esc` / gamepad `B`: pause / back
- `F3`: show/hide profiler overlay

Mouse mode (Settings → Input):
- **LOCKED**: pointer lock, mouse delta controls aim (recommended).
- **CURSOR**: cursor position maps to aim.

## Settings and saved data
Audio levels live in the **Audio** tab of Settings (`settings.masterVolume`, `settings.musicVolume`, `settings.sfxVolume`, `settings.uiVolume`, `settings.muted`) and apply immediately through the engine mixer buses.

Runtime-generated files (ignored by git):
- `hunters_and_ducks.cfg` - human-editable text config (settings, graphics tuning + profile)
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
- `include/game_audio.h`, `src/game_audio.cpp` - sound bank, mix settings, spatialized playback, delayed pump and game audio glue
- `assets/audio/` - 20 authored WAV assets (19 mono one-shots + stereo ambience loop) plus `manifest.json`, rebuilt deterministically with `node tools/generate_audio.mjs`
- `src/game_scene.cpp` - procedural 3D mesh building, materials and 3D rendering
- `src/game_ui.cpp` - HUD and all screens
- `assets/models/` - LMF1 shotgun and duck meshes, rebuilt with `node tools/generate_models.mjs`
- `assets/textures/` - high-resolution TGA interface art, rebuilt with `powershell -ExecutionPolicy Bypass -File tools/generate_textures.ps1`
- `src/main.cpp` - WinMain entry point
- `run.bat` - clang build/run script
- `deps/lightfeather-engine` - engine core, job system and frame arena (`include/lightfeather_jobs.h`, `src/lightfeather_jobs.cpp`, `include/lightfeather_memory.h`, `src/lightfeather_memory.cpp`), plus renderer/input/ui/data/math submodules
