# Changelog

All notable changes to **Hunters and Ducks** are documented in this file.
Format based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
versioning follows [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.6.0] - 2026-12-25

### Changed
- Updated LightFeather Engine to 1.11.0 and renderer to 1.10.0.
- 2D UI batches now reuse pre-sized vertex storage, grow once for large text runs and expose capacity/split counters in the F3 profiler.
- Renderer resize restores its 2D pipeline immediately and shutdown clears reusable batch state.

## [1.5.0] - 2026-12-25

### Changed
- Updated lightfeather-engine to 1.5.0 (fully lazy 3D init in the renderer, enabling 2D-only and 3D games independently).

## [1.4.0] - 2026-12-25

### Added
- Flexible per-frame profiler: named sections (`Register/Begin/End/Scope`), rolling avg/min/max/last window, renderer draw stats in overlay, optional CSV logging with dynamic section columns.

### Changed
- Game instrumented with profiler sections (`update`, `render`, `scene3d`, `ui`, `sim.ducks`, `sim.fx`); overlay (F3) shows section timings.

## [1.3.0] - 2026-12-25

### Changed
- Ducks and particle sprites are now drawn with instanced rendering (`DrawMeshInstanced`), cutting 3D draw calls sharply in both the shadow and main passes.
- Settings edits are now debounced (0.25 s) and flushed on exit, so dragging sliders no longer queues repeated async config writes.
- Removed the duplicated gameplay vector reserve block in `Initialize`.
- Updated LightFeather Engine to 1.4.0 (renderer 1.5.0).

## [1.2.0] - 2026-12-25

### Added
- Material shading in renderer (specular/shininess/emissive) used for water, dock and shotgun.
- HUD renderer stats (draw calls / triangles / shadow draws).

## [1.1.0] - 2026-12-25

### Added
- Directional sun shadow mapping (depth shadow map + PCF filtering) via lightfeather-renderer shadow pass; ducks, dock, plants and terrain cast shadows.

## [1.0.0] - 2026-12-25

### Added
- 3D first-person duck hunting game in C++ / DirectX 11 on LightFeather Engine.
- Procedural lakeside world: terrain, pond, dock, reeds, trees, clouds, animated ducks (Mallard / Teal / Golden), shotgun, particles and ripples.
- 3D mesh rendering pipeline, depth buffer, directional lighting and fog via `lightfeather-renderer`; left-handed 3D math via `lightfeather-math`.
- Post-processing chain (HDR bloom, FXAA, ACES tonemap, grading, vignette, grain, chromatic aberration) with `OFF / LOW / MEDIUM / HIGH / CINEMATIC` presets under **Settings → Video → POST FX**.
- Mouse / keyboard / gamepad aiming with last-input-wins isolation, recoil, 2-shell shotgun, reload, muzzle flash, hit markers and score popups.
- 5-wave quota progression, difficulty presets and high score persistence.
- English UI (splash, menu, redesigned settings with live setup card, controls, pause, hunt over, hunt complete) on `lightfeather-ui` with DirectWrite text.
- Configurable settings (`hunters_and_ducks.cfg/.dat/.json`) and rebindable input (`lightfeather_input.cfg`).
- Frame profiler (`F3`, `profiler.csv`) and optional low-latency / VSync present modes.
- Clang build script (`run.bat`) and CMake build with GitHub Actions workflow.
