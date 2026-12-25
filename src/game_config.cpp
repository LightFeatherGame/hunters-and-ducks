// Settings, configuration persistence and input bindings.
// All default values, key names and limits come from include/game_config.h.
#include "hunters_and_ducks.h"
#include <windows.h>
#include <algorithm>

using namespace lightfeather;
namespace cfg = game::ConfigKey;
namespace lim = game::ConfigLimit;
namespace lay = game::Layout;
namespace col = game::Colors;

namespace game {
namespace {

// Human-readable names for special keys (printable letters are handled below).
struct SpecialKeyLabel {
    uint32_t code;
    const char* label;
};
constexpr SpecialKeyLabel kSpecialKeys[] = {
    { VK_LEFT,    "LEFT"  }, { VK_RIGHT,   "RIGHT" },
    { VK_UP,      "UP"    }, { VK_DOWN,    "DOWN"  },
    { VK_SPACE,   "SPACE" }, { VK_RETURN,  "ENTER" },
    { VK_ESCAPE,  "ESC"   }, { VK_SHIFT,   "SHIFT" },
    { VK_CONTROL, "CTRL"  }
};

const char* VkLabel(uint32_t vk) {
    for (const auto& entry : kSpecialKeys) {
        if (entry.code == vk) return entry.label;
    }
    if (vk >= 'A' && vk <= 'Z') {
        static const char kUppercase[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
        return &kUppercase[vk - 'A'];
    }
    return "KEY";
}

// Builds a store containing every default setting (the single source of truth
// for both first launch and the "RESET DEFAULTS" action).
DataStore MakeDefaultStore() {
    const auto& d = kDefaultSettings;
    DataStore store;
    store.Set(cfg::kDifficulty,         (int32_t)d.difficulty);
    store.Set(cfg::kMouseSensitivity,   d.mouseSensitivity);
    store.Set(cfg::kGamepadDeadZone,    d.gamepadDeadZone);
    store.Set(cfg::kGamepadSensitivity, d.gamepadSensitivity);
    store.Set(cfg::kInvertMouseY,       d.invertMouseY);
    store.Set(cfg::kInvertGamepadY,     d.invertGamepadY);
    store.Set(cfg::kLowLatency,         d.lowLatency);
    store.Set(cfg::kVSync,              d.vsync);
    store.Set(cfg::kShowHud,            d.showHud);
    store.Set(cfg::kRelativeMouse,      d.relativeMouse);
    store.Set(cfg::kPostFx,             (int32_t)d.postFx);
    store.Set(cfg::kEffectsQuality,     (int32_t)d.effectsQuality);
    store.Set(cfg::kVibrationLevel,     (int32_t)d.vibrationLevel);
    store.Set(cfg::kHighScore,          (int32_t)0);
    store.Set(cfg::kLastWave,           (int32_t)1);
    return store;
}

// Legacy LOW/MID/HIGH index keys migrate to the corresponding float value.
float ReadMigratedFloat(const DataStore& store, const char* key, const char* legacyKey,
                        const float* legacyTable, float fallback) {
    const float value = store.GetFloat(key, -1.0f);
    if (value >= 0.0f) return value;
    const int index = (int)store.GetInt32(legacyKey, 1);
    if (index < 0 || index >= kLegacyIndexCount) return fallback;
    return legacyTable[index];
}

} // namespace

// Default bindings for the two input contexts (menu navigation and gameplay).
// User rebinds saved in lightfeather_input.cfg override these on startup.
void SetupBindings(Input& input) {
    input.ClearContexts();

    auto& menu = input.AddContext("menu");
    menu.Bind(Aid(GameAction::MoveUp),    VK_UP);
    menu.Bind(Aid(GameAction::MoveUp),    'W');
    menu.Bind(Aid(GameAction::MoveUp),    GamepadButton::DPadUp);
    menu.BindAxis(Aid(GameAction::MoveUp),   GamepadAxis::LeftY, Bindings::kMenuStickThreshold, -1.0f);
    menu.Bind(Aid(GameAction::MoveDown),  VK_DOWN);
    menu.Bind(Aid(GameAction::MoveDown),  'S');
    menu.Bind(Aid(GameAction::MoveDown),  GamepadButton::DPadDown);
    menu.BindAxis(Aid(GameAction::MoveDown), GamepadAxis::LeftY, Bindings::kMenuStickThreshold,  1.0f);
    menu.Bind(Aid(GameAction::MoveLeft),  VK_LEFT);
    menu.Bind(Aid(GameAction::MoveLeft),  'A');
    menu.Bind(Aid(GameAction::MoveLeft),  GamepadButton::DPadLeft);
    menu.BindAxis(Aid(GameAction::MoveLeft),  GamepadAxis::LeftX, Bindings::kMenuStickThreshold, -1.0f);
    menu.Bind(Aid(GameAction::MoveRight), VK_RIGHT);
    menu.Bind(Aid(GameAction::MoveRight), 'D');
    menu.Bind(Aid(GameAction::MoveRight), GamepadButton::DPadRight);
    menu.BindAxis(Aid(GameAction::MoveRight), GamepadAxis::LeftX, Bindings::kMenuStickThreshold,  1.0f);
    menu.Bind(Aid(GameAction::Confirm),   VK_RETURN);
    menu.Bind(Aid(GameAction::Confirm),   VK_SPACE);
    menu.Bind(Aid(GameAction::Confirm),   GamepadButton::A);
    menu.Bind(Aid(GameAction::Cancel),    VK_ESCAPE);
    menu.Bind(Aid(GameAction::Cancel),    GamepadButton::B);

    auto& play = input.AddContext("gameplay");
    play.Bind(Aid(GameAction::MoveLeft),  VK_LEFT);
    play.Bind(Aid(GameAction::MoveLeft),  'A');
    play.Bind(Aid(GameAction::MoveLeft),  GamepadButton::DPadLeft);
    play.Bind(Aid(GameAction::MoveRight), VK_RIGHT);
    play.Bind(Aid(GameAction::MoveRight), 'D');
    play.Bind(Aid(GameAction::MoveRight), GamepadButton::DPadRight);
    play.Bind(Aid(GameAction::MoveUp),    VK_UP);
    play.Bind(Aid(GameAction::MoveUp),    'W');
    play.Bind(Aid(GameAction::MoveUp),    GamepadButton::DPadUp);
    play.Bind(Aid(GameAction::MoveDown),  VK_DOWN);
    play.Bind(Aid(GameAction::MoveDown),  'S');
    play.Bind(Aid(GameAction::MoveDown),  GamepadButton::DPadDown);
    play.Bind(Aid(GameAction::Fire),      VK_SPACE);
    play.Bind(Aid(GameAction::Fire),      MouseButton::Left);
    play.Bind(Aid(GameAction::Fire),      GamepadButton::A);
    play.Bind(Aid(GameAction::Fire),      GamepadTrigger::Right, Bindings::kGamepadTriggerThreshold);
    play.Bind(Aid(GameAction::Cancel),    VK_ESCAPE);
    play.Bind(Aid(GameAction::Cancel),    GamepadButton::B);
    play.BindChord(Aid(GameAction::ToggleMouse), { VK_CONTROL, 'M' });

    input.PushContext("menu");
}

const char* BindingLabel(const Input::Binding& b) {
    using B = Input::Binding;
    using namespace Text;
    switch (b.source) {
    case B::Source::Key:
        return VkLabel(b.code);
    case B::Source::Mouse:
        switch ((MouseButton)b.code) {
        case MouseButton::Left:   return "LMB";
        case MouseButton::Right:  return "RMB";
        case MouseButton::Middle: return "MMB";
        case MouseButton::X1:     return "X1";
        case MouseButton::X2:     return "X2";
        default: return "MOUSE";
        }
    case B::Source::Gamepad:
        switch ((GamepadButton)b.code) {
        case GamepadButton::A: return "GP A";
        case GamepadButton::B: return "GP B";
        case GamepadButton::X: return "GP X";
        case GamepadButton::Y: return "GP Y";
        case GamepadButton::DPadUp:    return "GP UP";
        case GamepadButton::DPadDown:  return "GP DOWN";
        case GamepadButton::DPadLeft:  return "GP LEFT";
        case GamepadButton::DPadRight: return "GP RIGHT";
        case GamepadButton::Start: return "GP START";
        case GamepadButton::Back:  return "GP BACK";
        case GamepadButton::LeftShoulder:  return "GP LB";
        case GamepadButton::RightShoulder: return "GP RB";
        default: return "GP BTN";
        }
    case B::Source::Axis:
        switch ((GamepadAxis)b.code) {
        case GamepadAxis::LeftX:        return "STICK X";
        case GamepadAxis::LeftY:        return "STICK Y";
        case GamepadAxis::RightX:       return "RIGHT X";
        case GamepadAxis::RightY:       return "RIGHT Y";
        case GamepadAxis::LeftTrigger:  return "LT";
        case GamepadAxis::RightTrigger: return "RT";
        default: return "AXIS";
        }
    }
    return kNoBinding;
}

} // namespace game

void HuntersAndDucks::LoadConfig() {
    const DataStore defaults = game::MakeDefaultStore();
    m_config = defaults;
    // Text config is human-editable; binary/JSON are fallbacks for migration.
    if (!m_config.LoadText(game::Files::kConfigText)) {
        m_config = defaults;
        if (!m_config.LoadBinary(game::Files::kConfigBinary)) {
            m_config = defaults;
            m_config.LoadJson(game::Files::kConfigJson);
        }
    }
    ApplyConfigValues();
}

void HuntersAndDucks::ApplyConfigValues() {
    const auto& d = game::kDefaultSettings;
    const int diff = (int)m_config.GetInt32(cfg::kDifficulty, (int32_t)d.difficulty);
    m_difficulty = (diff <= 0) ? Difficulty::Easy : (diff >= 2 ? Difficulty::Hard : Difficulty::Normal);

    m_mouseSensitivity = game::ReadMigratedFloat(m_config, cfg::kMouseSensitivity,
        cfg::kSensitivityLegacy, game::kLegacySensitivity, d.mouseSensitivity);
    m_gamepadDeadZone = game::ReadMigratedFloat(m_config, cfg::kGamepadDeadZone,
        cfg::kDeadZoneLegacy, game::kLegacyDeadZone, d.gamepadDeadZone);
    m_mouseSensitivity = Clamp(m_mouseSensitivity, lim::kMouseSensitivityMin, lim::kMouseSensitivityMax);
    m_gamepadDeadZone  = Clamp(m_gamepadDeadZone, lim::kDeadZoneMin, lim::kDeadZoneMax);
    m_gamepadSensitivity = Clamp(m_config.GetFloat(cfg::kGamepadSensitivity, d.gamepadSensitivity),
                                 lim::kStickSensitivityMin, lim::kStickSensitivityMax);

    m_invertMouseY   = m_config.GetBool(cfg::kInvertMouseY, d.invertMouseY);
    m_invertGamepadY = m_config.GetBool(cfg::kInvertGamepadY, d.invertGamepadY);
    m_lowLatency     = m_config.GetBool(cfg::kLowLatency, d.lowLatency);
    m_vsync          = m_config.GetBool(cfg::kVSync, d.vsync);
    m_showHud        = m_config.GetBool(cfg::kShowHud, d.showHud);
    m_relativeMouse  = m_config.GetBool(cfg::kRelativeMouse, d.relativeMouse);
    m_postFx = (PostFx)Clamp((int)m_config.GetInt32(cfg::kPostFx, (int32_t)d.postFx),
                             0, game::Text::kPostFxLabelCount - 1);
    m_effectsQuality = (EffectsQuality)Clamp((int)m_config.GetInt32(cfg::kEffectsQuality,
                                                  (int32_t)d.effectsQuality), 0, 2);

    // Migrates the legacy boolean vibration key to the 0..3 intensity level.
    m_vibrationLevel = (int)m_config.GetInt32(cfg::kVibrationLevel,
        m_config.GetBool(cfg::kVibrationLegacy, true) ? d.vibrationLevel : 0);
    m_vibrationLevel = Clamp(m_vibrationLevel, 0, game::kVibrationLevelCount - 1);
    m_highScore = (std::max)(0, (int)m_config.GetInt32(cfg::kHighScore, 0));
}

void HuntersAndDucks::RequestConfigSave() {
    m_configSavePending = true;
    m_configSaveTimer = game::Timing::kConfigSaveDebounceSeconds;
}

void HuntersAndDucks::SaveConfig() {
    m_configSavePending = false;
    m_configSaveTimer = 0.0f;
    m_config.Set(cfg::kDifficulty,         (int32_t)m_difficulty);
    m_config.Set(cfg::kMouseSensitivity,   m_mouseSensitivity);
    m_config.Set(cfg::kGamepadDeadZone,    m_gamepadDeadZone);
    m_config.Set(cfg::kGamepadSensitivity, m_gamepadSensitivity);
    m_config.Set(cfg::kInvertMouseY,       m_invertMouseY);
    m_config.Set(cfg::kVSync,              m_vsync);
    m_config.Set(cfg::kShowHud,            m_showHud);
    m_config.Set(cfg::kRelativeMouse,      m_relativeMouse);
    m_config.Set(cfg::kInvertGamepadY,     m_invertGamepadY);
    m_config.Set(cfg::kLowLatency,         m_lowLatency);
    m_config.Set(cfg::kPostFx,             (int32_t)m_postFx);
    m_config.Set(cfg::kEffectsQuality,     (int32_t)m_effectsQuality);
    m_config.Set(cfg::kVibrationLevel,     (int32_t)m_vibrationLevel);
    m_config.Set(cfg::kVibrationLegacy,    m_vibrationLevel > 0); // legacy key
    m_config.Set(cfg::kHighScore,          (int32_t)m_highScore);
    m_config.Set(cfg::kLastWave,           (int32_t)m_wave);
    m_config.Set(cfg::kMetaGame,           std::string("Hunters and Ducks"));
    m_config.Set(cfg::kMetaEngine,         std::string("LightFeather Engine"));
    m_config.Set(cfg::kMetaVersion,        (int32_t)lim::kConfigVersion);
    // Text for easy editing; binary snapshot for fast loads; JSON for tooling.
    // Writes happen asynchronously on a worker thread.
    m_config.SaveTextAsync(game::Files::kConfigText, true);
    m_config.SaveJsonAsync(game::Files::kConfigJson, true, true);
    m_config.SaveBinaryAsync(game::Files::kConfigBinary, true, true);
}

void HuntersAndDucks::ResetSettings(Input& input) {
    const auto& d = game::kDefaultSettings;
    m_difficulty = d.difficulty;
    m_showHud = d.showHud;
    m_vsync = d.vsync;
    m_mouseSensitivity = d.mouseSensitivity;
    m_gamepadDeadZone = d.gamepadDeadZone;
    m_gamepadSensitivity = d.gamepadSensitivity;
    m_invertMouseY = d.invertMouseY;
    m_invertGamepadY = d.invertGamepadY;
    m_lowLatency = d.lowLatency;
    m_postFx = d.postFx;
    m_effectsQuality = d.effectsQuality;
    m_vibrationLevel = d.vibrationLevel;
    ApplyInputSettings(input);
    SetRelativeMouseMode(input, d.relativeMouse);
    m_engine->SetLowLatency(d.lowLatency);
    m_engine->SetVSync(d.vsync);
    ApplyPostFxSettings();
    SaveConfig();
}

void HuntersAndDucks::ApplyInputSettings(Input& input) {
    InputSettings s;
    s.mouseSensitivity   = m_mouseSensitivity;
    s.gamepadDeadZone    = m_gamepadDeadZone;
    s.gamepadSensitivity = m_gamepadSensitivity;
    s.invertMouseY       = m_invertMouseY;
    s.invertGamepadY     = m_invertGamepadY;
    input.SetSettings(s);
}

void HuntersAndDucks::SetRelativeMouseMode(Input& input, bool enable) {
    m_relativeMouse = enable;
    ApplyRelativeMouse(input);
}

void HuntersAndDucks::ApplyRelativeMouse(Input& input) {
    input.EnableRelativeMouse(m_engine ? m_engine->Window() : nullptr,
                              m_relativeMouse && m_gameplayContext);
}

void HuntersAndDucks::SyncInputContext(Input& input) {
    const bool wantGameplay = (m_screen == Screen::Playing);
    if (wantGameplay != m_gameplayContext) {
        if (wantGameplay) input.PushContext("gameplay");
        else input.PopContext();
        m_gameplayContext = wantGameplay;
        ApplyRelativeMouse(input);
    }
}

void HuntersAndDucks::StopVibration(Input& input) {
    m_vibrationTimer = 0.0f;
    // Touch the pad only when motors were actually started: needless rumble
    // calls can make some DS3 drivers reset the device.
    if (m_vibrationActive) {
        input.SetVibration(0, 0.0f, 0.0f);
        m_vibrationActive = false;
    }
}

void HuntersAndDucks::EnsureUi(Renderer& renderer) {
    if (m_ui || !m_engine) return;
    ui::Theme theme;
    theme.panel       = col::kUiPanel;
    theme.panelBorder = col::kUiPanelBorder;
    theme.text        = col::kUiText;
    theme.textDim     = col::kUiTextDim;
    theme.accent      = col::kUiAccent;
    theme.focus       = col::kUiFocus;
    theme.itemFill    = col::kUiItemFill;
    theme.itemBorder  = col::kUiItemBorder;
    theme.glow        = col::kUiGlow;
    theme.shadow      = col::kUiShadow;
    theme.itemHeight = lay::kUiItemHeight;
    theme.spacing = lay::kUiSpacing;
    theme.padding = 16.0f;
    theme.fontHeight = 16;
    theme.pulseSpeed = 3.4f;
    m_canvas = std::make_unique<ui::RendererCanvas>(renderer);
    m_ui = std::make_unique<ui::Ui>(m_engine->GetInput(), *m_canvas, theme);
}

// Golden-hour grade layered over the renderer presets. Keeping this mapping in
// one method makes live config reloads and RESET DEFAULTS use the same path.
void HuntersAndDucks::ApplyPostFxSettings() {
    if (!m_engine) return;
    m_engine->SetPostProcessPreset(game::ToRendererPreset(m_postFx));
    auto p = m_engine->GetRenderer().PostProcess();
    switch (m_postFx) {
    case PostFx::Off:
        p.enabled = false;
        break;
    case PostFx::Low:
        p.exposure = 1.03f; p.bloomIntensity = 0.20f; p.bloomPasses = 1;
        p.vignette = 0.18f; p.saturation = 1.05f; p.contrast = 1.03f;
        break;
    case PostFx::Medium:
        p.exposure = 1.07f; p.bloomThreshold = 0.76f; p.bloomIntensity = 0.31f;
        p.bloomPasses = 1; p.vignette = 0.25f; p.saturation = 1.10f; p.contrast = 1.04f;
        break;
    case PostFx::High:
        p.exposure = 1.09f; p.bloomThreshold = 0.72f; p.bloomIntensity = 0.40f;
        p.bloomPasses = 2; p.vignette = 0.28f; p.saturation = 1.15f; p.contrast = 1.06f;
        p.grain = 0.009f; p.chromaticAberration = 0.0009f;
        break;
    case PostFx::Cinematic:
        p.exposure = 1.11f; p.bloomThreshold = 0.66f; p.bloomIntensity = 0.49f;
        p.bloomPasses = 2; p.vignette = 0.42f; p.saturation = 1.20f; p.contrast = 1.09f;
        p.grain = 0.019f; p.chromaticAberration = 0.0020f;
        break;
    }
    m_engine->SetPostProcess(p);
}

// Loads the authored raster art from assets/textures. Every slot has a graceful
// fallback in the UI, so a missing pack never prevents the game from starting.
void HuntersAndDucks::LoadArtAssets(Renderer& renderer) {
    struct Entry { Renderer::TextureId* slot; const char* file; };
    const Entry entries[] = {
        { &m_texPaper,    "assets/textures/ui_paper.tga" },
        { &m_texVignette, "assets/textures/ui_vignette.tga" },
        { &m_texEmblem,   "assets/textures/ui_emblem.tga" },
        { &m_texCompass,  "assets/textures/ui_compass.tga" },
        { &m_texShell,    "assets/textures/ui_shell.tga" },
        { &m_texFeather,  "assets/textures/ui_feather.tga" }
    };
    m_artTexturesLoaded = 0;
    for (const auto& entry : entries) {
        game::assets::TextureData tex;
        if (game::assets::LoadTga(entry.file, tex)) {
            const Renderer::TextureId id = renderer.CreateTexture(tex.rgba.data(), tex.width, tex.height);
            if (id != Renderer::InvalidTexture) {
                *entry.slot = id;
                ++m_artTexturesLoaded;
            }
        }
    }
}
