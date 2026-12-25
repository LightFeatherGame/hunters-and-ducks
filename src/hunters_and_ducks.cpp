// Lifecycle and per-frame orchestration for Hunters and Ducks.
// See include/game_config.h for all tunable values and game::SetupBindings
// in src/game_config.cpp for the default input layout.
#include "hunters_and_ducks.h"
#include <chrono>

using namespace lightfeather;
namespace rul = game::Rules;
namespace tmg = game::Timing;

void HuntersAndDucks::Initialize(Engine& engine) {
    m_engine = &engine;
    m_gameplayContext = false;
    m_relativeMouse = false;
    const auto seed = static_cast<uint32_t>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count());
    m_rng.seed(seed);
    LoadConfig();
    game::SetupBindings(engine.GetInput());
    ApplyInputSettings(engine.GetInput());
    engine.GetInput().LoadBindings(game::Files::kBindings); // user rebinds override defaults
    engine.GetInput().UseRawMouse(true);                    // precise deltas for pointer lock
    ApplyRelativeMouse(engine.GetInput());
    engine.SetLowLatency(m_lowLatency); // 1 queued frame + waitable pacing
    engine.SetVSync(m_vsync);
    ApplyPostFxSettings();
    m_capturingRebind = false;
    m_width = engine.Width();
    m_height = engine.Height();
    m_screen = Screen::Splash;
    m_splashTimer = 0.0f;
    m_blinkTimer = 0.0f;
    m_sceneTime = 0.0f;
    m_playHintTimer = game::Timing::kPlayHintSeconds;
    m_yaw = game::World::kBaseYaw;
    m_pitch = game::World::kBasePitch;
    m_recoil = 0.0f;
    m_gunRecoil = 0.0f;
    m_pumpTimer = 0.0f;
    m_shells = rul::kMaxShells;
    m_fireCooldown = 0.0f;
    m_reloadTimer = 0.0f;
    m_reloading = false;
    m_muzzleFlashTimer = 0.0f;
    m_hitMarkerTimer = 0.0f;
    m_wave = 1;
    m_waveTotal = 0;
    m_waveSpawned = 0;
    m_waveBagged = 0;
    m_quota = 0;
    m_waveIntroTimer = 0.0f;
    m_spawnTimer = 0.0f;
    m_intermissionTimer = 0.0f;
    m_intermissionActive = false;
    m_score = 0;
    m_ducks.clear();
    m_ducks.reserve(rul::kMaxDucks);
    m_particles.clear();
    m_particles.reserve(rul::kMaxParticles);
    m_popups.clear();
    m_popups.reserve(rul::kMaxPopups);
    m_instWorlds.reserve((size_t)rul::kMaxParticles);
    m_instTints.reserve((size_t)rul::kMaxParticles);

    // Register profiler sections (stable ids, no per-frame allocation).
    m_profUpdate = m_profiler.Register("update");
    m_profRender = m_profiler.Register("render");
    m_profScene3D = m_profiler.Register("scene3d");
    m_profUI = m_profiler.Register("ui");
    m_profSimDucks = m_profiler.Register("sim.ducks");
    m_profSimFx = m_profiler.Register("sim.fx");

    LoadArtAssets(engine.GetRenderer());
    BuildSceneMeshes(engine.GetRenderer());
    // First-run rebuild of every saved artifact after defaults were migrated.
    SaveConfig();
}

void HuntersAndDucks::OnResize(int width, int height) {
    m_width = width;
    m_height = height;
}

void HuntersAndDucks::Update(float dt, Input& input) {
    if (dt > tmg::kMaxDeltaSeconds) dt = tmg::kMaxDeltaSeconds;
    SyncInputContext(input);

    if (input.WasPressed(0x72)) { // F3 toggles profiler overlay
        m_showProfiler = !m_showProfiler;
    }
    if (m_engine) {
        const auto& ls = m_engine->GetLatency().GetStats();
        if (ls.frameId > 0) {
            game::FrameSample s;
            s.dtMs = dt * 1000.0f;
            s.waitMs = ls.waitMs;
            s.inputMs = ls.inputPumpMs;
            s.simMs = ls.simulationMs;
            s.renderMs = ls.renderSubmitMs;
            s.presentMs = ls.presentMs;
            s.frameMs = ls.frameMs;
            m_profiler.RecordSample(s);
        }
    }
    m_profiler.Begin(m_profUpdate);

    // Short rumble feedback: always stops, even on the death screen.
    if (m_vibrationTimer > 0.0f) {
        m_vibrationTimer -= dt;
        if (m_vibrationTimer <= 0.0f && m_vibrationActive) {
            input.SetVibration(0, 0.0f, 0.0f);
            m_vibrationActive = false;
        }
    }
    // Kill any leftover rumble as soon as an end screen is shown: some DS3
    // drivers starve input reports while the motors are running.
    if ((m_screen == Screen::GameOver || m_screen == Screen::Victory) && m_vibrationTimer > 0.0f) {
        StopVibration(input);
    }

    if (m_screen == Screen::GameOver || m_screen == Screen::Victory) {
        if (m_endScreenTimer > 0.0f) m_endScreenTimer -= dt;
    } else {
        m_endScreenTimer = tmg::kEndScreenLockoutSeconds;
    }

    // lightfeather-data hot-reload: pick up edits made to the config file while running.
    m_configCheckTimer += dt;
    if (m_configCheckTimer >= tmg::kConfigPollSeconds) {
        m_configCheckTimer = 0.0f;
        if (m_config.ReloadIfChanged(game::Files::kConfigText)) {
            ApplyConfigValues();
            ApplyInputSettings(input);
            ApplyRelativeMouse(input);
            m_engine->SetVSync(m_vsync);
            m_engine->SetLowLatency(m_lowLatency);
            ApplyPostFxSettings();
        }
    }

    // Flush debounced settings saves once UI edits settle.
    if (m_configSavePending) {
        m_configSaveTimer -= dt;
        if (m_configSaveTimer <= 0.0f) SaveConfig();
    }

    m_sceneTime += dt;
    m_blinkTimer += dt;
    if (m_ui) m_ui->SetTime(m_blinkTimer); // drives focus pulse/animations

    const bool esc = input.ActionPressed(game::Aid(GameAction::Cancel));
    const bool enter = input.ActionPressed(game::Aid(GameAction::Confirm));
    // ActionRepeated: pressed once, then repeats while held (keys, D-Pad, stick).
    const auto aUp    = game::Aid(GameAction::MoveUp);
    const auto aDown  = game::Aid(GameAction::MoveDown);
    const auto aLeft  = game::Aid(GameAction::MoveLeft);
    const auto aRight = game::Aid(GameAction::MoveRight);
    m_navUp    = input.ActionPressed(aUp)    || input.ActionRepeated(aUp,    tmg::kVerticalRepeatDelay,   tmg::kVerticalRepeatPeriod);
    m_navDown  = input.ActionPressed(aDown)  || input.ActionRepeated(aDown,  tmg::kVerticalRepeatDelay,   tmg::kVerticalRepeatPeriod);
    m_navLeft  = input.ActionPressed(aLeft)  || input.ActionRepeated(aLeft,  tmg::kHorizontalRepeatDelay, tmg::kHorizontalRepeatPeriod);
    m_navRight = input.ActionPressed(aRight) || input.ActionRepeated(aRight, tmg::kHorizontalRepeatDelay, tmg::kHorizontalRepeatPeriod);
    m_navAccept = enter;
    m_navCancel = esc;

    const Screen screenBefore = m_screen;
    switch (m_screen) {
    case Screen::Splash:
        m_splashTimer += dt;
        if (enter || m_splashTimer > tmg::kSplashSeconds) {
            m_screen = Screen::Menu;
            // The same Enter press must not activate the first menu widget.
            m_navAccept = false;
            m_navUp = m_navDown = m_navLeft = m_navRight = false;
        }
        break;
    case Screen::Menu:
        // Widget navigation/activation lives in RenderMenu.
        if (esc) m_wantsQuit = true;
        break;
    case Screen::Settings:
        break;
    case Screen::Controls: {
        // Navigation/activation lives in the UI (RenderControls). Here we only
        // consume the rebind capture.
        if (m_capturingRebind) {
            if (esc) {
                m_capturingRebind = false;
                input.ClearEvents();
            } else {
                Input::Binding b;
                if (input.CaptureBinding(b)) {
                    const auto id = m_rebindAction;
                    if (auto* play = input.GetContext("gameplay")) play->SetBindings(id, { b });
                    // Keep menu navigation in sync for movement/cancel rebinds.
                    if (id != game::Aid(GameAction::Fire)) {
                        if (auto* menu = input.GetContext("menu")) menu->SetBindings(id, { b });
                    }
                    input.SaveBindings(game::Files::kBindings);
                    m_capturingRebind = false;
                }
            }
        }
        break;
    }
    case Screen::Playing:
        if (esc) {
            StopVibration(input);
            m_screen = Screen::Paused;
            break;
        }
        UpdatePlaying(dt, input);
        break;
    case Screen::Paused:
        if (esc) m_screen = Screen::Playing;
        break;
    case Screen::GameOver:
    case Screen::Victory:
        // Buttons live in RenderGameOver/RenderVictory; Esc still works here.
        UpdateDucks(dt);
        UpdateParticles(dt);
        UpdatePopups(dt);
        if (esc) {
            StopVibration(input);
            m_screen = Screen::Menu;
        }
        break;
    }

    // Never lose a pending settings change on quit.
    if (m_wantsQuit && m_configSavePending) SaveConfig();

    // One-time work on entering an end screen: no rumble, save the profile once.
    if (m_screen != screenBefore &&
        (m_screen == Screen::GameOver || m_screen == Screen::Victory)) {
        if (m_score > m_highScore) m_highScore = m_score;
        StopVibration(input);
        SaveConfig();
    }
    m_profiler.End(m_profUpdate);
}
