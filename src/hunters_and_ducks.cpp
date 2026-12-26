// Lifecycle and per-frame orchestration for Hunters and Ducks.
// See include/game_config.h for all tunable values and game::SetupBindings
// in src/game_config.cpp for the default input layout.
#include "hunters_and_ducks.h"
#include <algorithm>
#include <chrono>

using namespace lightfeather;
namespace rul = game::Rules;
namespace tmg = game::Timing;
namespace txt = game::Text;

namespace {

// One physical input must not drive two actions in the same context: a Cancel
// bound to LMB would otherwise close the game on the click that starts a hunt.
bool BindingCollides(const Input::Binding& a, const Input::Binding& b) {
    if (a.source != b.source || a.code != b.code) return false;
    if (a.source == Input::Binding::Source::Axis) {
        return (a.direction > 0.0f) == (b.direction > 0.0f);
    }
    return true;
}

bool RebindConflicts(Input& input, Input::ActionId id, const Input::Binding& candidate) {
    // F3 is reserved by the runtime profiler outside the binding contexts.
    if (candidate.source == Input::Binding::Source::Key && candidate.code == 0x72) return true;
    auto conflictsIn = [&](const char* name) {
        InputContext* context = input.GetContext(name);
        if (!context) return false;
        const int first = (int)GameAction::MoveLeft;
        const int last = (int)GameAction::ToggleMouse;
        for (int raw = first; raw <= last; ++raw) {
            if ((Input::ActionId)raw == id) continue;
            for (const auto& existing : context->GetBindings((Input::ActionId)raw)) {
                if (BindingCollides(existing, candidate)) return true;
            }
        }
        return false;
    };
    // Fire exists only in gameplay. Every other rebindable action is mirrored
    // to the menu, so its candidates must be unique in both contexts.
    if (id == game::Aid(GameAction::Fire)) return conflictsIn("gameplay");
    return conflictsIn("menu") || conflictsIn("gameplay");
}

} // namespace

void HuntersAndDucks::Initialize(Engine& engine) {
    m_engine = &engine;
    m_gameplayContext = false;
    m_relativeMouse = false;
    const auto seed = static_cast<uint32_t>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count());
    m_rng.seed(seed);
    LoadConfig();
    Input& input = engine.GetInput();
    game::SetupBindings(input);
    ApplyInputSettings(input);
    if (input.LoadBindings(game::Files::kBindings) &&
        !game::HasRequiredBindings(input)) {
        // A truncated user file can load "successfully" while leaving actions
        // unbound. Restore usable defaults and repair the file on disk.
        game::SetupBindings(input);
        input.SaveBindings(game::Files::kBindings);
    }
    input.UseRawMouse(true);                    // precise deltas for pointer lock
    ApplyRelativeMouse(engine.GetInput());
    engine.SetLowLatency(m_lowLatency); // 1 queued frame + waitable pacing
    engine.SetVSync(m_vsync);
    ApplyPostFxSettings();
    m_capturingRebind = false;
    m_rebindOpenTime = 0.0f;
    m_controlsNotice = nullptr;
    m_controlsNoticeTimer = 0.0f;
    m_width = engine.Width();
    m_height = engine.Height();
    m_screen = Screen::Splash;
    m_transitionFrom = Screen::Splash;
    m_transitionStyle = TransitionStyle::Curtain;
    m_transitionTimer = 0.0f;
    m_loadingElapsed = 0.0f;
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

    // Audio is optional: a missing endpoint or asset pack leaves the game silent.
    m_audioUiFocus = -1;
    m_audio = std::make_unique<game::GameAudio>();
    m_audio->Initialize(engine);
    ApplyAudioSettings();
    m_audio->StartAmbience();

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
            ApplyAudioSettings();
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

    const bool transitionLock = m_transitionTimer > 0.0f;
    if (m_transitionTimer > 0.0f) {
        m_transitionTimer = (std::max)(0.0f, m_transitionTimer - dt);
    }
    if (m_controlsNoticeTimer > 0.0f) {
        m_controlsNoticeTimer = (std::max)(0.0f, m_controlsNoticeTimer - dt);
        if (m_controlsNoticeTimer <= 0.0f) m_controlsNotice = nullptr;
    }

    const bool esc = !transitionLock && input.ActionPressed(game::Aid(GameAction::Cancel));
    const bool enter = !transitionLock && input.ActionPressed(game::Aid(GameAction::Confirm));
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
    if (transitionLock) {
        m_navUp = m_navDown = m_navLeft = m_navRight = false;
        m_navAccept = m_navCancel = false;
    }

    const Screen screenBefore = m_screen;
    switch (m_screen) {
    case Screen::Splash:
        m_splashTimer += dt;
        if (enter || m_splashTimer > tmg::kSplashSeconds) {
            if (enter && m_audio) m_audio->PlayUi(game::UiSound::Accept);
            ChangeScreen(Screen::Menu);
            // The same Enter press must not activate the first menu widget.
            m_navAccept = false;
            m_navUp = m_navDown = m_navLeft = m_navRight = false;
        }
        break;
    case Screen::Menu:
        // Widget navigation/activation lives in RenderMenu.
        if (esc) {
            if (m_audio) m_audio->PlayUi(game::UiSound::Back);
            m_wantsQuit = true;
        }
        break;
    case Screen::Settings:
        break;
    case Screen::Controls: {
        // Navigation/activation lives in the UI (RenderControls). Here we only
        // consume the rebind capture.
        if (m_capturingRebind) {
            if (esc) {
                m_capturingRebind = false;
                if (m_audio) m_audio->PlayUi(game::UiSound::Back);
                m_controlsNotice = txt::kRebindCancelledNotice;
                m_controlsNoticeTimer = tmg::kControlsNoticeSeconds;
                input.ClearEvents();
                m_navUp = m_navDown = m_navLeft = m_navRight = false;
                m_navAccept = m_navCancel = false;
            } else {
                Input::Binding b;
                if (input.CaptureBinding(b)) {
                    const auto id = m_rebindAction;
                    if (RebindConflicts(input, id, b)) {
                        m_capturingRebind = false;
                        m_controlsNotice = txt::kRebindConflictNotice;
                        m_controlsNoticeTimer = tmg::kControlsNoticeSeconds;
                        if (m_audio) m_audio->PlayUi(game::UiSound::Back);
                        input.ClearEvents();
                        m_navUp = m_navDown = m_navLeft = m_navRight = false;
                        m_navAccept = m_navCancel = false;
                        break;
                    }
                    if (auto* play = input.GetContext("gameplay")) play->SetBindings(id, { b });
                    // Keep menu navigation in sync for movement/cancel rebinds.
                    if (id != game::Aid(GameAction::Fire)) {
                        if (auto* menu = input.GetContext("menu")) menu->SetBindings(id, { b });
                    }
                    input.SaveBindings(game::Files::kBindings);
                    if (m_audio) m_audio->PlayUi(game::UiSound::Accept);
                    m_capturingRebind = false;
                    m_controlsNotice = txt::kBindingSavedNotice;
                    m_controlsNoticeTimer = tmg::kControlsNoticeSeconds;
                    m_navUp = m_navDown = m_navLeft = m_navRight = false;
                    m_navAccept = m_navCancel = false;
                }
            }
        }
        break;
    }
    case Screen::Loading:
        // The briefing is a short, deterministic part of the launch sequence.
        // Gameplay only becomes interactive after the last curtain has opened.
        m_loadingElapsed = (std::min)(m_loadingElapsed + dt, tmg::kLoadingSeconds);
        if (m_loadingElapsed >= tmg::kLoadingSeconds) {
            ChangeScreen(Screen::Playing);
            // Reset/StartWave ran while the menu was still active. Announce the
            // first wave now, when the loading curtain hands over to gameplay.
            if (m_audio) m_audio->PlayWaveStart();
            m_navAccept = false;
        }
        break;
    case Screen::Playing:
        if (esc) {
            StopVibration(input);
            if (m_audio) m_audio->PlayUi(game::UiSound::Back);
            ChangeScreen(Screen::Paused);
            break;
        }
        if (!transitionLock) UpdatePlaying(dt, input);
        break;
    case Screen::Paused:
        if (esc) {
            if (m_audio) m_audio->PlayUi(game::UiSound::Accept);
            ChangeScreen(Screen::Playing);
        }
        break;
    case Screen::GameOver:
    case Screen::Victory:
        // Buttons live in RenderGameOver/RenderVictory; Esc still works here.
        UpdateDucks(dt);
        UpdateParticles(dt);
        UpdatePopups(dt);
        if (esc) {
            StopVibration(input);
            if (m_audio) m_audio->PlayUi(game::UiSound::Back);
            ChangeScreen(Screen::Menu);
        }
        break;
    }

    // Spatial listener follows the active camera; delayed one-shots advance here.
    UpdateAudio(dt);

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
