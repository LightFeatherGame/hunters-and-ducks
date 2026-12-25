# Hunters and Ducks — Performance Report

Date: 2026-12-25  
Build: `run.bat build` (clang++, `-O2`, Windows/D3D11)  
Version: game 1.4.0, engine 1.4.0, renderer 1.5.0

## How this report was captured

- Built-in frame profiler (`game::FrameProfiler`) with named sections.
- CSV capture enabled temporarily (`SetWriteCsvRows(true)`), game launched for ~12s (splash/menu idle), then closed.
- Source: `profiler.csv` (322 frames). Summary line from the same run:

```text
# SUMMARY frames=322 spikes=3 fps=113.29 frame(avg/min/max)=8.83/8.31/126.91 wait(avg/max)=0.00/0.00 sim(avg/max)=0.03/0.14 render(avg/max)=8.63/126.64 present(avg/max)=8.63/126.64 ms update(avg/max)=0.00/0.00 render(avg/max)=8.63/126.63 scene3d(avg/max)=0.01/0.04 ui(avg/max)=0.01/0.03 sim.ducks(avg/max)=0.00/0.00 sim.fx(avg/max)=0.00/0.00
```

CSV columns:
`frame,dt_ms,wait_ms,input_ms,sim_ms,render_ms,present_ms,frame_ms,spike,update_ms,render_ms,scene3d_ms,ui_ms,sim.ducks_ms,sim.fx_ms`

Note: `render_ms` appears twice (engine phase column and dynamic section with the same name). This is harmless but ambiguous in CSV; prefer the dynamic section names/values for game-instrumented timings. The first captured CSV was taken before the profiler timing fix, so its dynamic `update_ms` values are unreliable; the engine phase columns (`sim_ms`, `render_ms`, `present_ms`, `frame_ms`) are valid.

## Measured result (this run)

| Metric | Avg | Max | Notes |
|---|---:|---:|---|
| FPS / frame | 113.3 FPS / 8.83 ms | 126.91 ms | 3 spikes (>20 ms frame) |
| Wait (frame latency wait) | 0.00 ms | 0.00 ms | low-latency wait not active in this path |
| Input/pump | ~0.00 ms | 0.35 ms | negligible |
| Sim (game update) | 0.03 ms | 0.14 ms | CPU game logic is not a bottleneck |
| Render+Present | 8.63 ms | 126.64 ms | **main source of spikes** |
| `scene3d` CPU section | 0.01 ms | 0.04 ms | CPU-side scene submission is tiny |
| `ui` CPU section | 0.01 ms | 0.03 ms | CPU-side UI submission is tiny |
| `sim.ducks` / `sim.fx` | 0.00 ms | 0.00 ms | menu/splash only (no gameplay load) |

## Interpretation

1. **CPU game logic is healthy.** Update/simulation/UI submission are sub-millisecond.
2. **The observed stutters are present/GPU-side stalls**, not C++ gameplay spikes: `render_ms == present_ms` spikes to ~126 ms while `scene3d/ui` CPU sections stay ~0.01 ms.
3. This sample is menu/splash only; gameplay adds duck/particle simulation and more draw work, but CPU simulation still has large headroom based on code complexity.

## Bottleneck / stutter causes (code audit)

### High impact (stutter/hitch risk)

- **Present/vsync/GPU stall (confirmed by capture).** `Renderer::EndFrame()` calls `swapChain->Present(...)` (`deps/lightfeather-engine/deps/lightfeather-renderer/src/lightfeather_renderer.cpp`). Spikes align with present. Possible causes: vsync interval wait, driver/power-state transition, first-frame shader/resource warmup, windowed composition.
  - Check with profiler overlay: if `PRESENT` max spikes but `scene3d/ui` CPU stays low, it's GPU/present.
  - Mitigation already available: VSync OFF / Low Latency mode / PostFX OFF in settings.

- **Synchronous file I/O on config reload (fixed risk reduced, still present).** `DataStore::ReloadIfChanged()` reads/parses JSON on the main thread (`lightfeather_data.cpp`), polled every 3s (`Timing::kConfigPollSeconds`). During normal play it returns early when stamp unchanged, but when file changes it can hitch.
  - Current status: save path is now async+coalesced; reload path is still synchronous.

- **Shader compilation at startup.** `D3DCompile` runs during renderer init (`CreatePipeline`/`Create3DResources`/`CreatePostProcessResources`). This is startup-only cost (not frame stutter), but worth noting.

### Medium impact (GPU/CPU frame cost)

- **Shadow pass + main pass draw volume (improved).** Before: ducks were drawn as 3 meshes * 2 passes * duckCount (up to ~144 draws just for ducks) + particles individually (up to 256). Now ducks/particles are instanced (`DrawMeshInstanced`), reducing draw-call count substantially. Remaining cost is GPU vertex/pixel work and shadow map pass.
- **Post-process chain.** Up to 4 blur draws + bright + composite per frame; bloom uses half-res RTs. Cost scales with preset (`OFF/LOW/MEDIUM/HIGH/CINEMATIC`). Good fallback exists.
- **Particle update is O(max particles) linear scan** (`UpdateParticles` iterates whole pool). Max is 256, so cheap; not a stutter source.

### Low impact / already controlled

- **Config saves**: debounced (0.25s) and async worker serialization/write; coalesced by path. No per-frame disk hitch on slider drag.
- **Profiler overhead**: fixed ring buffers, no per-frame heap alloc; CSV logging disabled by default.
- **Text/UI**: DirectWrite glyph atlas cached; overlay formatting is throttled (~6 Hz).

## What was already optimized (this session)

- Instanced 3D rendering for ducks and particles (`DrawMeshInstanced`, renderer 1.5.0) — fewer draw calls in shadow and main passes.
- Debounced config saves; forced flush on exit.
- Async config write path moved fully off main thread (serialization + disk write in `lightfeather-data` worker, coalesced by path).
- Removed duplicated reserve block in game init.

## How to reproduce / capture a gameplay profile

1. In `src/hunters_and_ducks.cpp` (init), temporarily enable:
   ```cpp
   m_profiler.SetWriteCsvRows(true);
   ```
2. Build and run: `run.bat build`
3. Play through a wave (shoot ducks) for 20-30s, then exit.
4. Inspect `profiler.csv` (gitignored) and the final `# SUMMARY` line.
5. Disable CSV before committing (default is off to avoid I/O stalls).

Profiler overlay: **F3** toggles. Shows FPS/frame, engine phases, renderer draw stats, and custom sections (`last/avg/max ms`).

## Fix applied

- **Cause (confirmed):** with the flip-model waitable swap chain, frame-latency waiting was only enabled in "low latency" mode. In default mode the CPU could queue ahead up to the configured frame latency, causing intermittent `Present` stalls/jitter (profiler showed `render/present` spikes up to ~126 ms while CPU `update/scene3d/ui` stayed near 0).
- **Fix:** `Engine::TickFrame()` now waits on the DXGI waitable swap-chain object whenever available (`WaitForFrameLatency()`), not only in low-latency mode. Low-latency still controls the queue depth (`SetMaximumFrameLatency` 1 vs 2).
- **Profiler fix:** corrected a measurement bug where `RecordSample()` closed the active `update` section early; `update` timing is now measured across the full game update.

Post-fix sanity capture (menu/splash, 1200 frames, temporary CSV): `fps=114.94 frame(avg/min/max)=8.70/2.64/96.50 wait(avg/max)=0.00/0.00 sim(avg/max)=0.03/0.10 render(avg/max)=8.26/14.06 present(avg/max)=8.26/14.06`. Present max dropped from 126.64 ms to 14.06 ms in this run; remaining frame max needs a gameplay capture to attribute (not in render/present buckets).

## Suggested next checks

- Capture a gameplay CSV (not just menu) to measure `sim.ducks/sim.fx/scene3d` under real load.
- Compare PostFX presets (`OFF` vs `CINEMATIC`) and VSync on/off to separate present wait from GPU cost.
- If present spikes remain: test borderless fullscreen / flip-model present path behavior and GPU driver power settings.
- Consider making config reload parse async (or only parse on background thread, apply on main thread) to eliminate rare file-watch hitch.