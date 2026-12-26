#pragma once
#include "lightfeather_engine.h"
#include "lightfeather_math.h"
#include <cstdint>
#include <cstddef>

// ------------------------------------------------------------
// Hunters and Ducks - single source of truth for game data.
//
// Everything that is likely to be tuned (settings defaults, difficulty
// balance, world rules, timings, layout, palette, strings) lives here in
// named groups. Implementation files reference these names instead of
// scattering numeric or string literals through gameplay/UI code.
// ------------------------------------------------------------

enum class Screen {
    Splash,
    Menu,
    Settings,
    Controls,
    Loading,
    Playing,
    Paused,
    GameOver,
    Victory
};

enum class Difficulty {
    Easy = 0,
    Normal = 1,
    Hard = 2
};

enum class PostFx {
    Off = 0,
    Low = 1,
    Medium = 2,
    High = 3,
    Cinematic = 4
};

// World detail budget (flora density + particle budget). Shadows are tuned
// independently so players can match both the GPU and their taste.
enum class EffectsQuality {
    Performance = 0,
    Balanced = 1,
    High = 2,
    Ultra = 3
};

enum class ShadowQuality {
    Off = 0,
    Low = 1,
    Medium = 2,
    High = 3,
    Ultra = 4
};

enum class ReflectionQuality {
    Off = 0,
    Low = 1,
    Medium = 2,
    High = 3
};

// Overall graphics preset. Manual edits switch the preset to Custom.
enum class GraphicsPreset {
    Low = 0,
    Medium = 1,
    High = 2,
    Ultra = 3,
    Custom = 4
};

// Post-process anti-aliasing chain. Hardware MSAA is configured independently
// below, so TAA and MSAA can be combined for moving-edge and geometric coverage.
enum class AntiAliasingMode {
    Off = 0,
    Fxaa = 1,
    Taa = 2
};

enum class GameAction : lightfeather::Input::ActionId {
    MoveLeft = 1,
    MoveRight,
    MoveUp,
    MoveDown,
    Fire,
    Confirm,
    Cancel,
    ToggleMouse
};

namespace game {

// Release version of Hunters and Ducks (SemVer).
constexpr const char* kGameVersion = "1.10.0";

constexpr auto Aid(GameAction action) -> lightfeather::Input::ActionId {
    return (lightfeather::Input::ActionId)action;
}

// --- Files ----------------------------------------------------
namespace Files {
    constexpr const char* kConfigText   = "hunters_and_ducks.cfg";
    constexpr const char* kConfigBinary = "hunters_and_ducks.dat";
    constexpr const char* kConfigJson   = "hunters_and_ducks.json";
    constexpr const char* kBindings     = "lightfeather_input.cfg";
}

// --- Persistence keys & schema --------------------------------
namespace ConfigKey {
    constexpr const char* kDifficulty         = "settings.difficulty";
    constexpr const char* kMouseSensitivity   = "settings.mouseSensitivity";
    constexpr const char* kGamepadDeadZone    = "settings.gamepadDeadZone";
    constexpr const char* kGamepadSensitivity = "settings.gamepadSensitivity";
    constexpr const char* kInvertMouseY       = "settings.invertMouseY";
    constexpr const char* kInvertGamepadY     = "settings.invertGamepadY";
    constexpr const char* kLowLatency         = "settings.lowLatency";
    constexpr const char* kVSync              = "settings.vsync";
    constexpr const char* kShowHud            = "settings.showHud";
    constexpr const char* kRelativeMouse      = "settings.relativeMouse";
    constexpr const char* kVibrationLevel     = "settings.vibrationLevel";
    constexpr const char* kVibrationLegacy    = "settings.vibration";
    constexpr const char* kSensitivityLegacy  = "settings.sensitivityIndex";
    constexpr const char* kDeadZoneLegacy     = "settings.deadzoneIndex";
    constexpr const char* kHighScore          = "profile.highScore";
    constexpr const char* kLastWave           = "profile.lastWave";
    constexpr const char* kMetaGame           = "meta.game";
    constexpr const char* kMetaEngine         = "meta.engine";
    constexpr const char* kMetaVersion        = "meta.configVersion";
    constexpr const char* kPostFx             = "settings.postFx";
    constexpr const char* kEffectsQuality     = "settings.effectsQuality";
    constexpr const char* kGraphicsPreset     = "settings.graphicsPreset";
    constexpr const char* kShadowQuality      = "settings.shadowQuality";
    constexpr const char* kReflectionQuality  = "settings.reflectionQuality";
    constexpr const char* kFieldOfView        = "settings.fieldOfView";
    constexpr const char* kExposure           = "settings.exposure";
    constexpr const char* kBloomIntensity     = "settings.bloomIntensity";
    constexpr const char* kVignette           = "settings.vignette";
    constexpr const char* kFilmGrain          = "settings.filmGrain";
    constexpr const char* kChromaticAberration = "settings.chromaticAberration";
    constexpr const char* kAntiAliasing       = "settings.antiAliasing";
    constexpr const char* kMsaaSamples        = "settings.msaaSamples";
    constexpr const char* kSsao               = "settings.ssao";
    constexpr const char* kFxaa               = "settings.fxaa"; // legacy v6 mirror
    constexpr const char* kTonemap            = "settings.tonemap";
    constexpr const char* kMasterVolume       = "settings.masterVolume";
    constexpr const char* kMusicVolume        = "settings.musicVolume";
    constexpr const char* kSfxVolume          = "settings.sfxVolume";
    constexpr const char* kUiVolume           = "settings.uiVolume";
    constexpr const char* kMuted              = "settings.muted";
}

// Maps the persisted post-FX level to the renderer preset (single source of truth).
inline lightfeather::PostProcessPreset ToRendererPreset(PostFx fx) {
    switch (fx) {
    case PostFx::Off:       return lightfeather::PostProcessPreset::Off;
    case PostFx::Low:       return lightfeather::PostProcessPreset::Low;
    case PostFx::Medium:    return lightfeather::PostProcessPreset::Medium;
    case PostFx::High:      return lightfeather::PostProcessPreset::High;
    case PostFx::Cinematic: return lightfeather::PostProcessPreset::Cinematic;
    }
    return lightfeather::PostProcessPreset::High;
}

namespace ConfigLimit {
    constexpr float kMouseSensitivityMin = 0.2f;
    constexpr float kMouseSensitivityMax = 3.0f;
    constexpr float kDeadZoneMin         = 0.0f;
    constexpr float kDeadZoneMax         = 0.5f;
    constexpr float kStickSensitivityMin = 0.5f;
    constexpr float kStickSensitivityMax = 2.0f;
    constexpr float kFieldOfViewMin      = 55.0f;
    constexpr float kFieldOfViewMax      = 90.0f;
    constexpr float kFieldOfViewStep     = 1.0f;
    constexpr float kExposureMin         = 0.75f;
    constexpr float kExposureMax         = 1.45f;
    constexpr float kBloomMin            = 0.0f;
    constexpr float kBloomMax            = 1.0f;
    constexpr float kVignetteMin         = 0.0f;
    constexpr float kVignetteMax         = 0.70f;
    constexpr float kFilmGrainMin        = 0.0f;
    constexpr float kFilmGrainMax        = 0.060f;
    constexpr float kChromaticMin        = 0.0f;
    constexpr float kChromaticMax        = 0.006f;
    constexpr float kVolumeMin           = 0.0f;
    constexpr float kVolumeMax           = 100.0f;
    constexpr float kVolumeStep          = 5.0f;
    constexpr int32_t kConfigVersion     = 7;
}

// Defaults used both on first launch and by "RESET DEFAULTS".
struct SettingsDefaults {
    Difficulty difficulty         = Difficulty::Normal;
    float mouseSensitivity        = 1.0f;
    float gamepadDeadZone         = 0.18f;
    float gamepadSensitivity      = 1.0f;
    bool invertMouseY             = false;
    bool invertGamepadY           = false;
    bool lowLatency               = true;
    bool vsync                    = true;
    bool showHud                  = true;
    bool relativeMouse            = true; // pointer lock for first-person aiming
    PostFx postFx                 = PostFx::High;
    EffectsQuality effectsQuality = EffectsQuality::High;
    GraphicsPreset graphicsPreset = GraphicsPreset::High;
    ShadowQuality shadowQuality   = ShadowQuality::High;
    ReflectionQuality reflectionQuality = ReflectionQuality::High;
    float fieldOfView             = 60.0f;
    float exposure                = 1.09f;
    float bloomIntensity          = 0.40f;
    float vignette                = 0.28f;
    float filmGrain               = 0.009f;
    float chromaticAberration     = 0.0009f;
    AntiAliasingMode antiAliasing = AntiAliasingMode::Taa;
    int msaaSamples               = 4; // 1 (off), 2, 4 or 8
    bool ssao                     = true;
    bool tonemap                  = true;
    int vibrationLevel            = 2;    // see kVibrationLevels
    float masterVolume            = 80.0f; // percent, 0..100
    float musicVolume             = 70.0f; // ambience and stingers
    float sfxVolume               = 90.0f; // weapon, impacts, ducks
    float uiVolume                = 60.0f; // interface ticks and chimes
    bool muted                    = false;
};
constexpr SettingsDefaults kDefaultSettings{};

// Migration tables for old LOW/MID/HIGH index keys.
constexpr float kLegacySensitivity[] = { 0.6f, 1.0f, 1.6f };
constexpr float kLegacyDeadZone[]    = { 0.10f, 0.18f, 0.28f };
constexpr int kLegacyIndexCount      = 3;

struct RumbleStrength {
    float leftMotor;
    float rightMotor;
};
constexpr RumbleStrength kVibrationLevels[] = {
    { 0.00f, 0.00f }, // OFF
    { 0.25f, 0.15f }, // LOW
    { 0.45f, 0.25f }, // MED
    { 0.70f, 0.40f }  // HIGH
};
constexpr int kVibrationLevelCount = (int)(sizeof(kVibrationLevels) / sizeof(kVibrationLevels[0]));

// --- Difficulty & balance (table-driven) ----------------------
struct DifficultyPreset {
    float duckSpeedMul;  // scales every duck's flight speed
    float quotaRatio;    // fraction of the flock that must be bagged
    int extraDucks;      // added to every wave's flock size
    float goldenChance;  // probability a spawned duck is a golden duck
};
constexpr DifficultyPreset kDifficultyPresets[] = {
    { 0.82f, 0.42f, 0, 0.14f }, // Easy
    { 1.00f, 0.50f, 0, 0.10f }, // Normal
    { 1.18f, 0.58f, 1, 0.08f }  // Hard
};

inline const DifficultyPreset& Preset(Difficulty difficulty) {
    const int index = (int)difficulty;
    if (index < 0 || index >= (int)(sizeof(kDifficultyPresets) / sizeof(kDifficultyPresets[0]))) {
        return kDifficultyPresets[(int)Difficulty::Normal];
    }
    return kDifficultyPresets[index];
}

constexpr const char* kDifficultyLabels[] = { "EASY", "NORMAL", "HARD" };
constexpr const char* kMouseModeLabels[]  = { "LOCKED", "CURSOR" };
constexpr const char* kVibrationLabels[]  = { "OFF", "LOW", "MED", "HIGH" };
constexpr const char* kSettingsTabs[]     = { "DISPLAY", "GRAPHICS", "INPUT", "GAMEPAD", "AUDIO" };
constexpr const char* kEffectsQualityLabels[] = { "LOW", "MEDIUM", "HIGH", "ULTRA" };
constexpr const char* kShadowQualityLabels[] = { "OFF", "LOW", "MEDIUM", "HIGH", "ULTRA" };
constexpr const char* kReflectionQualityLabels[] = { "OFF", "LOW", "MEDIUM", "HIGH" };
constexpr const char* kGraphicsPresetLabels[] = { "LOW", "MEDIUM", "HIGH", "ULTRA", "CUSTOM" };
constexpr const char* kAntiAliasingLabels[] = { "OFF", "FXAA", "TAA" };
constexpr const char* kMsaaSamplesLabels[] = { "OFF", "2X", "4X", "8X" };
constexpr int kMsaaSamplesOptions[] = { 1, 2, 4, 8 };
constexpr int kMsaaSamplesOptionCount = 4;

// Preset recommendations shared by preset switching and v6 config migration.
inline AntiAliasingMode PresetAntiAliasing(GraphicsPreset preset) {
    switch (preset) {
    case GraphicsPreset::Medium: return AntiAliasingMode::Fxaa;
    case GraphicsPreset::High:
    case GraphicsPreset::Ultra:  return AntiAliasingMode::Taa;
    default:                     return AntiAliasingMode::Off;
    }
}
inline int PresetMsaaSamples(GraphicsPreset preset) {
    switch (preset) {
    case GraphicsPreset::Medium: return 2;
    case GraphicsPreset::High:   return 4;
    case GraphicsPreset::Ultra:  return 8;
    default:                     return 1;
    }
}
inline bool PresetSsao(GraphicsPreset preset) {
    return preset == GraphicsPreset::High || preset == GraphicsPreset::Ultra;
}

// --- Duck species (table-driven) ------------------------------
struct DuckType {
    const char* name;
    int score;
    lightfeather::Color body;
    lightfeather::Color breast;
    lightfeather::Color head;
    lightfeather::Color beak;
    lightfeather::Color wing;
    lightfeather::Color wingPatch;
    lightfeather::Color tail;
    lightfeather::Color featherHighlight;
    float scale;
    float speed;      // world units per second before difficulty scaling
    float flapSpeed;  // wing beats per second
};
constexpr int kDuckTypeMallard = 0;
constexpr int kDuckTypeTeal = 1;
constexpr int kDuckTypeGolden = 2;
constexpr DuckType kDuckTypes[] = {
    { "MALLARD", 100,
      { 0.43f, 0.30f, 0.18f, 1.0f }, { 0.66f, 0.48f, 0.31f, 1.0f },
      { 0.03f, 0.35f, 0.17f, 1.0f }, { 0.95f, 0.68f, 0.14f, 1.0f },
      { 0.34f, 0.25f, 0.17f, 1.0f }, { 0.10f, 0.30f, 0.78f, 1.0f },
      { 0.12f, 0.10f, 0.085f, 1.0f }, { 0.94f, 0.91f, 0.82f, 1.0f },
      1.45f, 7.3f, 11.5f },
    { "TEAL", 150,
      { 0.30f, 0.39f, 0.42f, 1.0f }, { 0.55f, 0.32f, 0.22f, 1.0f },
      { 0.48f, 0.13f, 0.10f, 1.0f }, { 0.08f, 0.10f, 0.11f, 1.0f },
      { 0.28f, 0.36f, 0.41f, 1.0f }, { 0.06f, 0.58f, 0.58f, 1.0f },
      { 0.10f, 0.12f, 0.14f, 1.0f }, { 0.86f, 0.82f, 0.73f, 1.0f },
      1.30f, 9.2f, 13.5f },
    { "GOLDEN", 300,
      { 0.86f, 0.56f, 0.11f, 1.0f }, { 0.98f, 0.78f, 0.28f, 1.0f },
      { 0.99f, 0.80f, 0.25f, 1.0f }, { 0.96f, 0.36f, 0.07f, 1.0f },
      { 0.72f, 0.39f, 0.06f, 1.0f }, { 1.00f, 0.93f, 0.55f, 1.0f },
      { 0.49f, 0.28f, 0.04f, 1.0f }, { 1.00f, 0.94f, 0.68f, 1.0f },
      1.32f, 8.8f, 12.5f }
};
constexpr int kDuckTypeCount = (int)(sizeof(kDuckTypes) / sizeof(kDuckTypes[0]));

// --- World & simulation rules ---------------------------------
namespace Rules {
    // Hunt structure
    constexpr int kMaxWaves                    = 5;
    constexpr int kBaseFlockSize               = 5;
    constexpr int kFlockGrowthPerWave          = 1;
    constexpr int kMaxDucks                    = 24;
    constexpr int kMaxParticles                = 256;
    constexpr int kMaxPopups                   = 16;
    constexpr float kWaveStartDelay            = 1.50f;
    constexpr float kWaveIntermission          = 1.35f;
    constexpr float kFirstSpawnDelay           = 0.35f;
    constexpr float kSpawnIntervalBase         = 0.58f;
    constexpr float kSpawnIntervalPerWave      = 0.05f;
    constexpr float kSpawnIntervalMin          = 0.30f;

    // Duck flight
    constexpr float kDuckSpawnXMin             = 30.0f;
    constexpr float kDuckSpawnXMax             = 38.0f;
    constexpr float kDuckSpawnYMin             = 5.0f;
    constexpr float kDuckSpawnYMax             = 10.5f;
    constexpr float kDuckSpawnZMin             = -14.0f;
    constexpr float kDuckSpawnZMax             = 4.0f;
    constexpr float kDuckEndYMin               = 4.5f;
    constexpr float kDuckEndYMax               = 11.5f;
    constexpr float kDuckEndZMin               = -15.0f;
    constexpr float kDuckEndZMax               = 5.0f;
    constexpr float kDuckCtrlPushMin           = 7.0f;
    constexpr float kDuckCtrlPushMax           = 13.0f;
    constexpr float kDuckCtrlYMix              = 2.2f;
    constexpr float kDuckCtrlZJitter           = 4.5f;
    constexpr int kDuckLengthSamples           = 16;
    constexpr float kDuckBobAmp                = 0.32f;
    constexpr float kDuckBobSpeed              = 3.2f;
    constexpr float kDuckBankMax               = 0.28f;
    constexpr float kDuckBankSpeed             = 2.6f;
    constexpr float kDuckFlapAmp               = 0.85f;
    constexpr float kDuckHitRadius             = 0.82f;  // multiplied by species scale
    constexpr float kDuckSpreadCone            = 0.020f;  // extra hit radius per unit distance
    constexpr float kDuckGroundY               = 0.16f;
    constexpr float kDuckLingerSeconds         = 0.85f;  // landed duck lingers, then is removed
    constexpr float kDuckFallGravity           = 18.0f;
    constexpr float kDuckFallLift              = 1.8f;
    constexpr float kDuckFallPush              = 1.5f;
    constexpr float kDuckFallSpinMax           = 7.0f;
    constexpr float kDuckWingHingeX            = 0.15f;
    constexpr float kDuckWingHingeY            = 0.075f;
    constexpr float kDuckWingHingeZ            = 0.02f;
    constexpr float kMallardChance             = 0.70f; // remaining chance after teal/golden roll

    // Shotgun
    constexpr int kMaxShells                   = 2;
    constexpr float kShellReloadTime           = 1.05f;
    constexpr float kFireCooldown              = 0.30f;
    constexpr float kFireBufferWindow          = 0.14f;
    constexpr float kRecoilDecay               = 9.0f;
    constexpr float kRecoilPitchKick           = 0.038f;
    constexpr float kRecoilGunKick             = 0.11f;
    constexpr float kRecoilGunTilt             = 0.20f;
    constexpr float kMuzzleFlashSeconds        = 0.07f;
    constexpr float kHitMarkerSeconds          = 0.16f;

    // Camera & aiming
    constexpr float kFovY                      = 1.04719755f; // 60 degrees
    constexpr float kNearPlane                 = 0.06f;
    constexpr float kFarPlane                  = 260.0f;
    constexpr float kYawRange                  = 1.30f;
    constexpr float kPitchMin                  = -0.50f;
    constexpr float kPitchMax                  = 1.05f;
    constexpr float kMouseAimRadians           = 0.0021f;
    constexpr float kGamepadAimSpeed           = 1.90f; // radians/s at full deflection
    constexpr float kKeyAimSpeed               = 1.25f;

    // Particles & feedback
    constexpr float kFeatherLifeMin            = 0.80f;
    constexpr float kFeatherLifeMax            = 1.55f;
    constexpr float kFeatherSpeedMin           = 0.8f;
    constexpr float kFeatherSpeedMax           = 3.0f;
    constexpr float kFeatherSizeMin            = 0.14f;
    constexpr float kFeatherSizeMax            = 0.24f;
    constexpr float kSplashLifeMin             = 0.45f;
    constexpr float kSplashLifeMax             = 0.85f;
    constexpr float kSplashSpeedMin            = 1.6f;
    constexpr float kSplashSpeedMax            = 4.6f;
    constexpr float kSplashSizeMin             = 0.07f;
    constexpr float kSplashSizeMax             = 0.15f;
    constexpr float kSmokeLifeMin              = 0.45f;
    constexpr float kSmokeLifeMax              = 0.85f;
    constexpr float kSmokeSizeMin              = 0.10f;
    constexpr float kSmokeSizeMax              = 0.22f;
    constexpr float kFlashLife                = 0.08f;
    constexpr float kFlashSize                = 0.09f;
    constexpr int kFeathersPerHit              = 16;
    constexpr int kFeathersPerSplash           = 5;
    constexpr int kSplashParticles             = 14;
    constexpr int kMuzzleFlashParticles        = 3;
    constexpr int kMuzzleSmokeParticles        = 3;
    constexpr float kHitPopupLife              = 0.90f;
    constexpr float kHitPopupRise              = 34.0f; // pixels over its lifetime
}

// --- Timings --------------------------------------------------
namespace Timing {
    constexpr float kMaxDeltaSeconds          = 0.05f;
    constexpr float kConfigPollSeconds        = 3.0f;
    constexpr float kConfigSaveDebounceSeconds = 0.25f;
    constexpr float kSplashSeconds            = 4.6f;
    constexpr float kEndScreenLockoutSeconds  = 0.4f;
    constexpr float kVibrationPulseSeconds    = 0.18f;
    constexpr float kPlayHintSeconds          = 5.0f;
    constexpr float kReloadBlinkPeriod        = 0.55f;

    // Navigation key repeat (initial hold delay, then repeat period).
    constexpr float kVerticalRepeatDelay      = 0.35f;
    constexpr float kVerticalRepeatPeriod     = 0.10f;
    constexpr float kHorizontalRepeatDelay    = 0.40f;
    constexpr float kHorizontalRepeatPeriod   = 0.16f;

    // Splash & HUD animation.
    constexpr float kSplashPromptBlinkPeriod  = 1.0f;
    constexpr float kSplashPromptVisiblePart  = 0.70f;
    constexpr float kTitlePulseSpeed          = 2.4f;

    // Interface transitions. The full-screen curtain closes over the
    // outgoing page, holds a destination card, then reveals the new page.
    constexpr float kScreenTransitionSeconds  = 0.88f;
    constexpr float kLoadingTransitionSeconds = 0.66f;
    constexpr float kPauseTransitionSeconds   = 0.44f;
    // Dedicated hunt briefing shown before gameplay becomes interactive.
    constexpr float kLoadingSeconds            = 3.20f;
    constexpr float kLoadingTipSwitch          = 1.05f;
    constexpr float kRebindOpenSeconds         = 0.20f;
    constexpr float kControlsNoticeSeconds     = 1.80f;
}

// --- Input thresholds & control rows --------------------------
namespace Bindings {
    constexpr float kMenuStickThreshold       = 0.55f;
    constexpr float kGamepadTriggerThreshold  = 0.35f;

    struct ControlRow {
        GameAction action;
        const char* label;
    };
    constexpr ControlRow kControlRows[] = {
        { GameAction::MoveLeft,  "AIM LEFT"  },
        { GameAction::MoveRight, "AIM RIGHT" },
        { GameAction::MoveUp,    "AIM UP"    },
        { GameAction::MoveDown,  "AIM DOWN"  },
        { GameAction::Fire,      "FIRE"      },
        { GameAction::Cancel,    "CANCEL"    }
    };
    constexpr int kControlRowCount = (int)(sizeof(kControlRows) / sizeof(kControlRows[0]));
}

// --- World layout & camera baseline ---------------------------
namespace World {
    inline const lightfeather::Vec3 kCameraPos{ 0.0f, 2.35f, 15.5f };
    constexpr float kBaseYaw                  = 3.14159265f; // look toward -Z over the pond
    constexpr float kBasePitch                = 0.075f;
    // Pond / water / dock layout (shared by terrain, scene and landing logic).
    constexpr float kWaterLevel               = 0.052f;
    constexpr float kPondCenterX              = 0.0f;
    constexpr float kPondCenterZ              = -12.0f;
    constexpr float kPondRadiusX              = 27.0f;
    constexpr float kPondRadiusZ              = 21.0f;
    constexpr float kDockHalfWidth            = 2.2f;
    constexpr float kDockTopY                 = 0.45f;
    constexpr float kDockNearZ                = 22.5f;
    constexpr float kDockFarZ                 = 5.2f;

    inline const lightfeather::Vec3 kLightDir{ 0.56f, 0.56f, -0.24f };
    constexpr float kFogStart                 = 42.0f;
    constexpr float kFogEnd                   = 150.0f;
    constexpr float kFogAmount                = 0.72f;

    // Directional shadow map (single cascade) covering the hunting area.
    constexpr int   kShadowMapSize            = 2048;
    constexpr float kShadowExtentX            = 58.0f;
    constexpr float kShadowExtentZ            = 38.0f;
    constexpr float kShadowNear               = 1.0f;
    constexpr float kShadowFar                = 190.0f;
    constexpr float kShadowDistance           = 90.0f;
    constexpr float kCinematicOrbitX          = 3.2f;
    constexpr float kCinematicOrbitSpeed      = 0.10f;
    constexpr float kCinematicY               = 3.0f;
    constexpr float kCinematicZ               = 17.0f;
    constexpr float kCinematicYawSway         = 0.30f;
    constexpr float kCinematicYawSpeed        = 0.085f;
}

// --- Palette --------------------------------------------------
namespace Colors {
    // Golden-hour sky and light
    constexpr lightfeather::Color kSky            { 0.19f, 0.38f, 0.57f, 1.00f };
    constexpr lightfeather::Color kFog            { 0.73f, 0.63f, 0.55f, 1.00f };
    constexpr lightfeather::Color kSunLight       { 1.00f, 0.84f, 0.63f, 1.00f };
    constexpr lightfeather::Color kAmbient        { 0.33f, 0.40f, 0.51f, 1.00f };
    constexpr lightfeather::Color kGrass          { 0.22f, 0.39f, 0.19f, 1.00f };
    constexpr lightfeather::Color kGrassDark      { 0.12f, 0.27f, 0.14f, 1.00f };
    constexpr lightfeather::Color kGrassLight     { 0.40f, 0.49f, 0.23f, 1.00f };
    constexpr lightfeather::Color kSand           { 0.64f, 0.51f, 0.34f, 1.00f };
    constexpr lightfeather::Color kWater          { 0.055f, 0.28f, 0.35f, 1.00f };
    constexpr lightfeather::Color kWaterDeep      { 0.025f, 0.15f, 0.23f, 1.00f };
    constexpr lightfeather::Color kWaterLight     { 0.15f, 0.43f, 0.46f, 1.00f };
    constexpr lightfeather::Color kWaterShimmer   { 0.98f, 0.78f, 0.47f, 1.00f };
    constexpr lightfeather::Color kLily           { 0.19f, 0.44f, 0.27f, 1.00f };
    constexpr lightfeather::Color kLilyFlower     { 0.98f, 0.76f, 0.76f, 1.00f };
    constexpr lightfeather::Color kTrunk          { 0.31f, 0.22f, 0.15f, 1.00f };
    constexpr lightfeather::Color kPineA          { 0.075f, 0.24f, 0.17f, 1.00f };
    constexpr lightfeather::Color kPineB          { 0.12f, 0.34f, 0.20f, 1.00f };
    constexpr lightfeather::Color kLeafA          { 0.17f, 0.36f, 0.16f, 1.00f };
    constexpr lightfeather::Color kLeafB          { 0.36f, 0.48f, 0.20f, 1.00f };
    constexpr lightfeather::Color kBush           { 0.12f, 0.30f, 0.16f, 1.00f };
    constexpr lightfeather::Color kRock           { 0.39f, 0.38f, 0.35f, 1.00f };
    constexpr lightfeather::Color kReed           { 0.34f, 0.42f, 0.19f, 1.00f };
    constexpr lightfeather::Color kReedTip        { 0.40f, 0.23f, 0.12f, 1.00f };
    constexpr lightfeather::Color kHillA          { 0.20f, 0.34f, 0.29f, 1.00f };
    constexpr lightfeather::Color kHillB          { 0.28f, 0.38f, 0.32f, 1.00f };
    constexpr lightfeather::Color kHillFar        { 0.43f, 0.47f, 0.48f, 1.00f };
    constexpr lightfeather::Color kMountainNear   { 0.22f, 0.31f, 0.36f, 1.00f };
    constexpr lightfeather::Color kMountainFar    { 0.39f, 0.43f, 0.49f, 1.00f };
    constexpr lightfeather::Color kCloud          { 1.00f, 0.86f, 0.74f, 1.00f };
    constexpr lightfeather::Color kSunDisc        { 1.00f, 0.82f, 0.48f, 1.00f };
    constexpr lightfeather::Color kDockWood       { 0.46f, 0.29f, 0.16f, 1.00f };
    constexpr lightfeather::Color kDockWoodDark   { 0.30f, 0.18f, 0.10f, 1.00f };
    constexpr lightfeather::Color kDockPost       { 0.24f, 0.15f, 0.09f, 1.00f };
    constexpr lightfeather::Color kGunMetal       { 0.18f, 0.22f, 0.25f, 1.00f };
    constexpr lightfeather::Color kGunMetalDark   { 0.075f, 0.085f, 0.10f, 1.00f };
    constexpr lightfeather::Color kGunWood        { 0.47f, 0.245f, 0.105f, 1.00f };
    constexpr lightfeather::Color kGunWoodDark    { 0.32f, 0.15f, 0.065f, 1.00f };
    constexpr lightfeather::Color kGunGold        { 0.98f, 0.74f, 0.27f, 1.00f };
    constexpr lightfeather::Color kFlashCore      { 1.00f, 0.97f, 0.76f, 1.00f };
    constexpr lightfeather::Color kFlashWarm      { 1.00f, 0.65f, 0.19f, 1.00f };
    constexpr lightfeather::Color kSmoke          { 0.80f, 0.78f, 0.74f, 1.00f };
    constexpr lightfeather::Color kFeatherWhite   { 0.98f, 0.94f, 0.84f, 1.00f };
    constexpr lightfeather::Color kSplashBlue     { 0.56f, 0.82f, 0.85f, 1.00f };
    constexpr lightfeather::Color kDust           { 0.62f, 0.53f, 0.37f, 1.00f };
    constexpr lightfeather::Color kWhite          { 1.00f, 1.00f, 1.00f, 1.00f };
    constexpr lightfeather::Color kHudBar         { 0.025f, 0.055f, 0.060f, 0.86f };
    constexpr lightfeather::Color kHudRule        { 0.95f, 0.69f, 0.31f, 0.88f };
    constexpr lightfeather::Color kHudAccent      { 1.00f, 0.80f, 0.42f, 1.00f };
    constexpr lightfeather::Color kHudText        { 0.97f, 0.93f, 0.84f, 1.00f };
    constexpr lightfeather::Color kHudDim         { 0.66f, 0.73f, 0.68f, 1.00f };
    constexpr lightfeather::Color kHudWarn        { 1.00f, 0.54f, 0.30f, 1.00f };
    constexpr lightfeather::Color kShellBrass     { 0.98f, 0.72f, 0.27f, 1.00f };
    constexpr lightfeather::Color kShellHull      { 0.76f, 0.16f, 0.11f, 1.00f };
    constexpr lightfeather::Color kShellEmpty     { 0.22f, 0.28f, 0.28f, 0.78f };
    constexpr lightfeather::Color kCrosshair      { 1.00f, 0.96f, 0.86f, 0.95f };
    constexpr lightfeather::Color kCrosshairEdge  { 0.00f, 0.03f, 0.03f, 0.68f };
    constexpr lightfeather::Color kHitMarker      { 1.00f, 0.55f, 0.25f, 1.00f };
    constexpr lightfeather::Color kTitleGold      { 1.00f, 0.83f, 0.47f, 1.00f };
    constexpr lightfeather::Color kTitleLight     { 0.98f, 0.94f, 0.84f, 1.00f };
    constexpr lightfeather::Color kSubtitle       { 0.82f, 0.86f, 0.78f, 1.00f };
    constexpr lightfeather::Color kDimText        { 0.57f, 0.64f, 0.60f, 1.00f };
    constexpr lightfeather::Color kHintText       { 0.69f, 0.74f, 0.67f, 1.00f };
    constexpr lightfeather::Color kHintTextDim    { 0.44f, 0.51f, 0.47f, 1.00f };
    constexpr lightfeather::Color kSettingsHint   { 0.81f, 0.83f, 0.75f, 1.00f };
    constexpr lightfeather::Color kStatsText      { 0.78f, 0.81f, 0.74f, 1.00f };
    constexpr lightfeather::Color kOverlayDim     { 0.01f, 0.035f, 0.04f, 0.38f };
    constexpr lightfeather::Color kPauseDim       { 0.01f, 0.025f, 0.03f, 0.66f };
    constexpr lightfeather::Color kDefeatTitle    { 1.00f, 0.45f, 0.32f, 1.00f };
    constexpr lightfeather::Color kDefeatScore    { 0.95f, 0.91f, 0.84f, 1.00f };
    constexpr lightfeather::Color kDefeatBest     { 0.68f, 0.85f, 0.68f, 1.00f };
    constexpr lightfeather::Color kVictoryTitle   { 0.74f, 0.96f, 0.62f, 1.00f };
    constexpr lightfeather::Color kVictoryScore   { 0.96f, 0.92f, 0.82f, 1.00f };
    constexpr lightfeather::Color kVictoryBest    { 0.78f, 0.94f, 0.68f, 1.00f };
    constexpr lightfeather::Color kUiAccent       { 0.91f, 0.60f, 0.25f, 1.00f };
    constexpr lightfeather::Color kUiFocus        { 1.00f, 0.81f, 0.43f, 1.00f };
    constexpr lightfeather::Color kUiPanel        { 0.025f, 0.055f, 0.060f, 0.92f };
    constexpr lightfeather::Color kUiPanelBorder  { 0.46f, 0.35f, 0.20f, 1.00f };
    constexpr lightfeather::Color kUiText         { 0.97f, 0.93f, 0.84f, 1.00f };
    constexpr lightfeather::Color kUiTextDim      { 0.63f, 0.69f, 0.63f, 1.00f };
    constexpr lightfeather::Color kUiItemFill     { 0.035f, 0.075f, 0.070f, 0.90f };
    constexpr lightfeather::Color kUiItemBorder   { 0.25f, 0.30f, 0.24f, 0.80f };
    constexpr lightfeather::Color kUiGlow         { 0.98f, 0.62f, 0.27f, 0.18f };
    constexpr lightfeather::Color kUiShadow       { 0.00f, 0.01f, 0.015f, 0.58f };
    constexpr lightfeather::Color kSettingsFrame      { 0.026f, 0.052f, 0.056f, 0.91f };
    constexpr lightfeather::Color kSettingsFrameEdge  { 0.77f, 0.55f, 0.27f, 0.88f };
    constexpr lightfeather::Color kSettingsFrameInner { 0.070f, 0.105f, 0.100f, 0.72f };
    constexpr lightfeather::Color kSettingsAccent     { 1.00f, 0.77f, 0.40f, 1.00f };
    constexpr lightfeather::Color kSettingsAccentDim  { 0.94f, 0.64f, 0.28f, 0.38f };
    constexpr lightfeather::Color kSettingsCard       { 0.020f, 0.043f, 0.046f, 0.78f };
    constexpr lightfeather::Color kSettingsCardEdge   { 0.38f, 0.42f, 0.35f, 0.50f };
    constexpr lightfeather::Color kSettingsValue      { 0.98f, 0.92f, 0.80f, 1.00f };
}

// --- Layout (design resolution 1280x720, anchored to the viewport) ---
namespace Layout {
    constexpr int kFontMinHeight             = 10;
    constexpr int kFontMaxHeight             = 96;
    constexpr float kBlockToPixelRatio       = 5.25f;
    constexpr float kGlowAlpha               = 0.24f;
    constexpr float kGlowOffset              = 2.0f;

    // HUD
    constexpr float kHudHeight               = 48.0f;
    constexpr float kHudRuleHeight           = 2.0f;
    constexpr float kHudPadX                 = 20.0f;
    constexpr float kHudTopY                 = 10.0f;
    constexpr float kHudLabelHeight          = 12.0f;
    constexpr float kHudValueHeight          = 22.0f;
    constexpr float kHudBlockWidth           = 190.0f;
    constexpr float kHudWaveBlockX           = 230.0f;
    constexpr float kHudBagBlockX            = 420.0f;
    constexpr float kHudReloadY              = 66.0f;
    constexpr float kShellW                  = 11.0f;
    constexpr float kShellH                  = 24.0f;
    constexpr float kShellCapH               = 7.0f;
    constexpr float kShellGap                = 8.0f;
    constexpr float kShellRightPad           = 26.0f;
    constexpr float kShellLabelOffsetX       = 84.0f;

    // Crosshair / hit marker
    constexpr float kCrossArmLen             = 10.0f;
    constexpr float kCrossGap                = 4.0f;
    constexpr float kCrossThick              = 2.0f;
    constexpr float kCrossDot                = 2.0f;
    constexpr float kHitMarkerSize           = 13.0f;
    constexpr float kHitMarkerThick          = 2.5f;

    // Wave banner
    constexpr float kWaveBannerY             = 220.0f;
    constexpr float kWaveBannerSubY          = 278.0f;
    constexpr float kWaveBannerSize          = 7.5f;
    constexpr float kWaveBannerSubSize       = 3.4f;

    // Splash
    constexpr float kSplashTitleY            = 238.0f;
    constexpr float kSplashSubtitleY         = 300.0f;
    constexpr float kSplashPromptY           = 466.0f;
    constexpr float kSplashFooterFromBottom  = 44.0f;
    constexpr float kSplashTitleSize         = 8.0f;
    constexpr float kSplashSubtitleSize      = 3.4f;
    constexpr float kSplashPromptSize        = 4.2f;
    constexpr float kSplashFooterSize        = 2.6f;

    // Main menu
    constexpr float kMenuTitleY              = 110.0f;
    constexpr float kMenuSubtitleY           = 168.0f;
    constexpr float kMenuPanelWidth          = 460.0f;
    constexpr float kMenuPanelSideMargin     = 100.0f;
    constexpr float kMenuPanelTop            = 250.0f;
    constexpr float kMenuPanelFramePadX      = 20.0f;
    constexpr float kMenuPanelFramePadY      = 24.0f;
    constexpr float kMenuPanelHeight         = 200.0f;
    constexpr float kMenuHintFromBottom      = 60.0f;
    constexpr float kMenuTitleSize           = 7.0f;
    constexpr float kMenuSubtitleSize        = 3.2f;

    // Settings & Controls
    constexpr float kScreenTitleY            = 85.0f;
    constexpr float kScreenTitleSize         = 6.0f;
    constexpr float kFormPanelWidth          = 560.0f;
    constexpr float kFormPanelSideMargin     = 80.0f;
    constexpr float kFormPanelTop            = 158.0f;
    constexpr float kFormPanelFramePadX      = 16.0f;
    constexpr float kFormPanelFramePadY      = 24.0f;
    constexpr float kFormPanelBottomMargin   = 72.0f;
    constexpr float kFormTabsToContent       = 46.0f;
    constexpr float kFormActionsFromBottom   = 172.0f;
    constexpr float kFormHintFromBottom      = 52.0f;
    constexpr float kFormFooterFromBottom    = 26.0f;
    constexpr float kRebindPanelWidth        = 560.0f;
    constexpr float kRebindPanelHeight       = 150.0f;
    constexpr float kRebindLine1OffsetY      = -34.0f;
    constexpr float kRebindLine2OffsetY      = 10.0f;

    // Pause
    constexpr float kPausePanelWidth         = 440.0f;
    constexpr float kPausePanelHeight        = 350.0f;
    constexpr float kPauseTitleOffsetY       = -128.0f;
    constexpr float kPauseStatsOffsetY       = -86.0f;
    constexpr float kPauseColumnOffsetY      = -44.0f;
    constexpr float kPauseColumnWidth        = 340.0f;

    // End-of-run overlays
    constexpr float kEndPanelWidth           = 560.0f;
    constexpr float kEndPanelHeight          = 350.0f;
    constexpr float kEndTitleOffsetY         = -118.0f;
    constexpr float kEndStatusOffsetY        = -78.0f;
    constexpr float kEndScoreOffsetY         = -48.0f;
    constexpr float kEndBestOffsetY          = -22.0f;
    constexpr float kEndButtonsSpacing       = 138.0f;

    // Field-journal menu composition
    constexpr float kMenuLeftX               = 72.0f;
    constexpr float kMenuHeaderY             = 62.0f;
    constexpr float kMenuTaglineY            = 258.0f;
    constexpr float kMenuButtonsY            = 342.0f;
    constexpr float kMenuButtonW             = 398.0f;
    constexpr float kMenuButtonH             = 48.0f;
    constexpr float kMenuCardW               = 342.0f;
    constexpr float kMenuCardH               = 482.0f;
    constexpr float kMenuCardRight           = 54.0f;

    // UI theme
    constexpr float kUiItemHeight            = 38.0f;
    constexpr float kUiSpacing               = 6.0f;
}

// --- User-visible strings (English) ---------------------------
namespace Text {
    constexpr const char* kGameTitle         = "HUNTERS AND DUCKS";
    constexpr const char* kTagline           = "A GOLDEN-HOUR WATERFOWL EXPEDITION";
    constexpr const char* kEngineCredit      = "LIGHTFEATHER ENGINE";
    constexpr const char* kDirectXCredit     = "DIRECTX 11  -  DIRECTWRITE TEXT";
    constexpr const char* kPressEnter        = "PRESS ENTER TO BEGIN";
    constexpr const char* kMainMenu          = "MAIN MENU";
    constexpr const char* kSettings          = "SETTINGS";
    constexpr const char* kSettingsSubtitle  = "TUNE YOUR EXPEDITION";
    constexpr const char* kCategoryLabel     = "CATEGORY";
    constexpr const char* kCurrentSetup     = "CURRENT SETUP";
    constexpr const char* kControls          = "CONTROLS";
    constexpr const char* kControlsSubtitle  = "KEYBOARD  /  MOUSE  /  GAMEPAD";
    constexpr const char* kControlsBlurb     = "SELECT AN ACTION, THEN PRESS THE INPUT YOU WANT TO USE";
    constexpr const char* kPaused            = "PAUSED";
    constexpr const char* kGameOver          = "HUNT OVER";
    constexpr const char* kVictory           = "HUNT COMPLETE";

    constexpr const char* kStartHunt         = "START HUNT";
    constexpr const char* kExit              = "EXIT";
    constexpr const char* kResetDefaults     = "RESET DEFAULTS";
    constexpr const char* kBack              = "BACK";
    constexpr const char* kResetKeys         = "RESET KEYS";
    constexpr const char* kRetry             = "RETRY";
    constexpr const char* kPlayAgain         = "HUNT AGAIN";
    constexpr const char* kMainMenuButton    = "MAIN MENU";
    constexpr const char* kResume            = "RESUME";
    constexpr const char* kRestart           = "RESTART";
    constexpr const char* kQuitToMenu        = "QUIT TO MENU";

    constexpr const char* kMenuHint          = "ARROWS / WASD NAVIGATE   ENTER SELECT   MOUSE CLICK";
    constexpr const char* kSettingsHint      = "ARROWS / WASD NAVIGATE   ENTER CHANGE   ESC BACK";
    constexpr const char* kControlsHint      = "ENTER TO REBIND   ESC BACK";
    constexpr const char* kBindingsSavedHint = "BINDINGS SAVED TO LIGHTFEATHER INPUT CFG";
    constexpr const char* kRebindTitle       = "REBIND INPUT";
    constexpr const char* kRebindPrompt1     = "PRESS A KEY, MOUSE BUTTON OR PAD";
    constexpr const char* kRebindPrompt2     = "ESC / B TO CANCEL";
    constexpr const char* kResetKeysNotice   = "DEFAULT KEYS RESTORED";
    constexpr const char* kBindingSavedNotice = "BINDING SAVED";
    constexpr const char* kRebindCancelledNotice = "REBIND CANCELLED";
    constexpr const char* kRebindConflictNotice = "INPUT ALREADY IN USE";
    constexpr const char* kNoBinding         = "NONE";

    // HUD
    constexpr const char* kScoreLabel        = "SCORE";
    constexpr const char* kBestLabel         = "BEST";
    constexpr const char* kWaveLabel         = "WAVE";
    constexpr const char* kBagLabel          = "BAG";
    constexpr const char* kReloading         = "RELOADING";
    constexpr const char* kWaveBanner        = "WAVE %d";
    constexpr const char* kWaveBannerQuota   = "BAG %d OF %d TO PASS";
    constexpr const char* kQuotaPrefix       = "BAG ";
    constexpr const char* kQuotaMiddle       = " OF ";
    constexpr const char* kQuotaSuffix       = " TO PASS";
    constexpr const char* kControlsPlayHint  = "MOUSE AIM   LMB / SPACE FIRE   ESC PAUSE";

    // Menu and field-journal copy
    constexpr const char* kMenuEyebrow       = "SILVER LAKE  /  FIELD CLUB  /  EST. 1987";
    constexpr const char* kMenuTitleTop      = "Hunters";
    constexpr const char* kMenuTitleBottom   = "& Ducks";
    constexpr const char* kMenuCardEyebrow   = "TODAY'S EXPEDITION";
    constexpr const char* kMenuCardTitle     = "The lake is calling.";
    constexpr const char* kMenuCardBody      = "Five waves. Three species. One clean shot.";
    constexpr const char* kMenuBestLabel     = "CLUB RECORD";
    constexpr const char* kMenuLevelLabel    = "DIFFICULTY";
    constexpr const char* kMenuModeLabel     = "AIM MODE";
    constexpr const char* kMenuAssetLabel    = "FIELD KIT";
    constexpr const char* kMenuAssetsReady   = "ART + MODELS LOADED";
    constexpr const char* kMenuAssetsFallback = "PROCEDURAL FALLBACK";
    constexpr const char* kMenuLoadout      = "MALLARD  100   /   TEAL  150   /   GOLDEN  300";
    constexpr const char* kSplashCornerLeft  = "NORTH SHORE  /  42.8 N";
    constexpr const char* kSplashCornerRight = "OPENING DAY  /  18:42";

    // Loading-briefing screen and cinematic curtain cards
    constexpr const char* kLoadingEyebrow    = "FIELD CLUB  /  DEPARTURE CHECK";
    constexpr const char* kLoadingTitle      = "Preparing the hunt.";
    constexpr const char* kLoadingReady      = "The dock is ready.";
    constexpr const char* kLoadingDetail     = "YOUR BOAT IS TIED. THE DECOYS ARE SET.";
    constexpr const char* kLoadingFooter     = "ESC RETURNS AFTER DEPARTURE   /   ENTER CONFIRMS";
    constexpr const char* kLoadingSteps[]    = {
        "PREPARING THE LAKE",
        "CALLING THE FLOCK",
        "CHECKING THE FIELD KIT"
    };
    constexpr const char* kLoadingTips[]     = {
        "Lead the bird. Aim ahead of its bill and let the pattern meet it.",
        "Teal turn faster than mallards. Let them cross before you fire.",
        "A golden drake is worth 300. Keep one shell for the highest bird."
    };
    constexpr int kLoadingTipCount           = 3;
    constexpr const char* kCurtainEyebrow    = "SILVER LAKE  /  FIELD CLUB";
    constexpr const char* kCurtainHint       = "PRIVATE WATERS  /  EST. 1987";
    constexpr const char* kCurtainSubMenu    = "YOUR PLACE ON THE DOCK IS WAITING";
    constexpr const char* kCurtainSubSettings = "SHAPE THE EVENING TO YOUR LIKING";
    constexpr const char* kCurtainSubControls = "ONE CLEAN INPUT. ONE CLEAN SHOT.";
    constexpr const char* kCurtainSubLoading = "THE LAKE IS CALLING";
    constexpr const char* kCurtainSubPlaying = "STEADY AIM. PATIENT TRIGGER.";
    constexpr const char* kCurtainSubPaused  = "THE WATER WILL WAIT";
    constexpr const char* kCurtainSubGameOver = "THE LAKE KEEPS THE SCORE";
    constexpr const char* kCurtainSubVictory = "ANOTHER PERFECT EVENING";
    constexpr const char* kWaveCounterFmt    = "%d / %d";
    constexpr const char* kBagCounterFmt     = "%d / %d";
    constexpr const char* kPopupScoreFmt     = "+%d";

    // Settings widget labels
    constexpr const char* kHudLabel          = "HUD";
    constexpr const char* kVSyncLabel        = "VSYNC";
    constexpr const char* kLowLatencyLabel   = "LOW LATENCY";
    constexpr const char* kDifficultyLabel   = "DIFFICULTY";
    constexpr const char* kMouseSensLabel    = "MOUSE SENSITIVITY";
    constexpr const char* kInvertMouseLabel  = "INVERT MOUSE Y";
    constexpr const char* kMouseModeLabel    = "MOUSE MODE";
    constexpr const char* kDeadZoneLabel     = "STICK DEADZONE";
    constexpr const char* kStickSensLabel    = "STICK SENSITIVITY";
    constexpr const char* kInvertStickLabel  = "INVERT STICK Y";
    constexpr const char* kVibrationLabel    = "VIBRATION";
    constexpr const char* kMasterVolumeLabel = "MASTER VOLUME";
    constexpr const char* kMusicVolumeLabel  = "MUSIC & AMBIENCE";
    constexpr const char* kSfxVolumeLabel    = "SOUND EFFECTS";
    constexpr const char* kUiVolumeLabel     = "INTERFACE";
    constexpr const char* kMuteLabel         = "MUTE ALL";
    constexpr const char* kPostFxLabel       = "POST FX";
    constexpr const char* kQualityLabel      = "WORLD DETAIL";
    constexpr const char* kGraphicsPresetLabel = "GRAPHICS PRESET";
    constexpr const char* kShadowQualityLabel = "SHADOWS";
    constexpr const char* kReflectionQualityLabel = "REFLECTIONS";
    constexpr const char* kAntiAliasingLabel = "ANTI-ALIASING";
    constexpr const char* kMsaaLabel         = "MSAA";
    constexpr const char* kSsaoLabel         = "SSAO";
    constexpr const char* kPostProcessingLabel = "POST-PROCESSING";
    constexpr const char* kFovLabel          = "FIELD OF VIEW";
    constexpr const char* kExposureLabel     = "EXPOSURE";
    constexpr const char* kBloomLabel        = "BLOOM";
    constexpr const char* kVignetteLabel     = "VIGNETTE";
    constexpr const char* kFilmGrainLabel    = "FILM GRAIN (x0.001)";
    constexpr const char* kChromaticLabel    = "CHROMATIC FRINGING (x0.001)";
    constexpr const char* kFxaaLabel         = "FXAA ANTIALIASING";
    constexpr const char* kTonemapLabel      = "ACES TONEMAP";
    constexpr const char* kPostFxLabels[]    = { "OFF", "LOW", "MEDIUM", "HIGH", "CINEMATIC" };
    constexpr int kPostFxLabelCount          = 5;

    // End-of-hunt status lines
    constexpr const char* kFailedStatus      = "WAVE %d FAILED   BAG %d OF %d";
    constexpr const char* kVictoryStatus     = "ALL %d WAVES CLEARED   SCORE %d";
    constexpr const char* kScoreLineFmt      = "SCORE %d";
    constexpr const char* kBestLineFmt       = "BEST %d";
    constexpr const char* kPauseStatsFmt     = "SCORE %d   WAVE %d   BEST %d";

    // Settings tab descriptions (index matches kSettingsTabs).
    constexpr const char* kTabDescriptions[] = {
        "HUD, V-SYNC, INPUT LATENCY AND DIFFICULTY",
        "PRESET, CAMERA, SHADOWS, REFLECTIONS, AA, MSAA AND SSAO",
        "MOUSE AIM, INVERT AND POINTER LOCK",
        "GAMEPAD STICK AIM, DEAD ZONE AND RUMBLE",
        "MASTER, AMBIENCE, EFFECTS AND INTERFACE VOLUME"
    };

    // Settings widget descriptions, in widget creation order.
    constexpr const char* kHudHint           = "SHOW SCORE, WAVE, BAG AND SHELL COUNTER";
    constexpr const char* kVSyncHint         = "SYNC PRESENT TO THE DISPLAY REFRESH";
    constexpr const char* kLowLatencyHint    = "ONE QUEUED FRAME AND SWAP CHAIN PACING";
    constexpr const char* kDifficultyHint    = "CHANGES DUCK SPEED, FLOCK SIZE AND BAG QUOTA";
    constexpr const char* kMouseSensHint     = "MOUSE AIM TURN RATE IN RELATIVE MODE";
    constexpr const char* kInvertMouseHint   = "FLIP THE VERTICAL MOUSE DIRECTION";
    constexpr const char* kMouseModeHint     = "LOCKED = POINTER LOCK   CURSOR = POINT AND SHOOT";
    constexpr const char* kDeadZoneHint      = "STICK DEAD ZONE: LOWER = MORE SENSITIVE";
    constexpr const char* kStickSensHint     = "GAMEPAD AIM RESPONSE SCALE";
    constexpr const char* kInvertStickHint   = "FLIP THE VERTICAL STICK DIRECTION";
    constexpr const char* kPostFxHint        = "CHOOSE A LOOK, THEN FINE-TUNE THE CONTROLS BELOW";
    constexpr const char* kVibrationHint     = "RUMBLE STRENGTH: TURN OFF IF YOUR PAD DISCONNECTS";
    constexpr const char* kMasterVolumeHint  = "OVERALL LOUDNESS OF EVERY SOUND IN THE GAME";
    constexpr const char* kMusicVolumeHint   = "LAKE AMBIENCE, HUNTING HORNS AND FANFARES";
    constexpr const char* kSfxVolumeHint     = "SHOTGUN, RELOAD, IMPACTS, SPLASHES AND DUCKS";
    constexpr const char* kUiVolumeHint      = "MENU TICKS, TOGGLE BLIPS AND CONFIRM CHIMES";
    constexpr const char* kMuteHint          = "SILENCE ALL AUDIO WHILE KEEPING YOUR VOLUME LEVELS";
    constexpr const char* kQualityHint       = "FLORA DENSITY AND PARTICLE BUDGET FOR THE WORLD";
    constexpr const char* kShadowHint        = "DIRECTIONAL SHADOW RESOLUTION: OFF, 1024 TO 3072";
    constexpr const char* kFovHint           = "VERTICAL FIELD OF VIEW: 55 TO 90 DEGREES IN 1-DEGREE STEPS";
    constexpr const char* kExposureHint      = "SCENE BRIGHTNESS BEFORE TONEMAPPING";
    constexpr const char* kBloomHint         = "STRENGTH OF THE WARM HDR GLOW AROUND HIGHLIGHTS";
    constexpr const char* kVignetteHint      = "DARKEN THE CORNERS TO DRAW THE EYE TO THE TARGET";
    constexpr const char* kFilmGrainHint     = "FINE ANALOG TEXTURE OVER THE 3D IMAGE";
    constexpr const char* kChromaticHint     = "SUBTLE COLOR FRINGING NEAR THE SCREEN EDGES";
    constexpr const char* kFxaaHint          = "SMOOTH JAGGED EDGES IN THE 3D SCENE";
    constexpr const char* kTonemapHint       = "FILMIC ACES HIGHLIGHT ROLLOFF AND COLOR RESPONSE";
    constexpr const char* kGraphicsPresetHint = "LOW, MEDIUM, HIGH OR ULTRA AUTOMATICALLY CONFIGURE GRAPHICS";
    constexpr const char* kReflectionHint    = "ENVIRONMENT REFLECTIONS ON WATER, WET WOOD AND POLISHED METAL";
    constexpr const char* kAntiAliasingHint  = "OFF, POST FXAA OR TEMPORAL TAA FOR MOVING EDGES";
    constexpr const char* kMsaaHint          = "HARDWARE MULTISAMPLE COVERAGE: 2X, 4X OR 8X";
    constexpr const char* kSsaoHint          = "SCREEN-SPACE CONTACT SHADOWS IN CREVICES AND UNDER OBJECTS";
    constexpr const char* kPostProcessingHint = "HDR BLOOM, COLOR GRADING, TONEMAP AND LENS EFFECTS";
    constexpr const char* kResetDefaultsHint = "RESTORE ALL SETTINGS TO THEIR DEFAULT VALUES";
    constexpr const char* kBackHint          = "RETURN TO THE MAIN MENU (OR PRESS ESC / B)";
}

} // namespace game
