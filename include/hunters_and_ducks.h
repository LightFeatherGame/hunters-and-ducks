#pragma once
#include "game_config.h"
#include "asset_loader.h"
#include "lightfeather_math.h"
#include "lightfeather_data.h"
#include "lightfeather_ui.h"
#include "profiler.h"
#include "game_audio.h"
#include <memory>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

enum class ParticleShape : int {
    Feather = 0,
    Droplet = 1,
    Smoke = 2,
    Flash = 3
};

struct Particle {
    lightfeather::Vec3 pos;
    lightfeather::Vec3 vel;
    float life = 0.0f;
    float maxLife = 0.0f;
    lightfeather::Color color{ 1.0f, 1.0f, 1.0f, 1.0f };
    float size = 0.1f;
    float gravity = 0.0f;
    float drag = 0.0f;
    float rotation = 0.0f;
    float rotationSpeed = 0.0f;
    ParticleShape shape = ParticleShape::Droplet;
};

struct Duck {
    int type = 0;
    lightfeather::Vec3 spawn;
    lightfeather::Vec3 end;
    lightfeather::Vec3 pos;
    float t = 0.0f;           // flight progress 0..1
    float duration = 10.0f;
    float phase = 0.0f;
    float animTime = 0.0f;
    float flapPhase = 0.0f;
    float bankPhase = 0.0f;
    float wingAngle = 0.0f;
    float arc = 0.0f;
    float wobble = 0.0f;
    float scale = 1.0f;
    float bank = 0.0f;
    bool active = true;
    bool hit = false;
    bool landed = false;
    float landedTime = 0.0f;
    lightfeather::Vec3 fallVel;
    float spinAngle = 0.0f;
    float spinSpeed = 0.0f;
    float pitch = 0.0f;
    float glide = 0.0f;
    float flapAmp = 0.82f;
    float bankTarget = 0.0f;
    float quackTimer = 0.0f;   // seconds until the next call
    float quackPitch = 1.0f;   // per-bird voice
};

struct ScorePopup {
    lightfeather::Vec3 world;
    int score = 0;
    float life = 0.0f;
    float maxLife = 0.0f;
    bool golden = false;
};

namespace game {
// Defined in src/game_config.cpp, used by the Controls screen.
void SetupBindings(lightfeather::Input& input);
const char* BindingLabel(const lightfeather::Input::Binding& binding);
// True when both input contexts contain the actions required to play safely.
bool HasRequiredBindings(lightfeather::Input& input);
// Shared terrain queries (defined in src/game_scene.cpp).
float TerrainHeight(float x, float z);
bool IsOverWater(float x, float z);
} // namespace game

// Game layer built on top of LightFeather Engine (uses only the engine's public API).
// Implementation is split by responsibility:
//   src/hunters_and_ducks.cpp - lifecycle, frame orchestration, input contexts
//   src/game_config.cpp       - config/migration, bindings, key labels, UI setup
//   src/game_simulation.cpp   - waves, aiming, shotgun, duck flight, particles
//   src/game_scene.cpp        - procedural 3D meshes and 3D scene rendering
//   src/game_ui.cpp           - HUD, every screen and text helpers
class HuntersAndDucks : public lightfeather::IGame {
public:
    void Initialize(lightfeather::Engine& engine) override;
    void OnResize(int width, int height) override;
    void Update(float dt, lightfeather::Input& input) override;
    void Render(lightfeather::Renderer& renderer) override;
    bool WantsQuit() const override { return m_wantsQuit; }

private:
    // --- Configuration & input setup (game_config.cpp) ---
    void LoadConfig();
    void SaveConfig();
    void RequestConfigSave();
    void ApplyConfigValues();
    void ApplyPostFxSettings(bool resetTuning = false);
    void ApplyGraphicsPreset();
    void ApplyEffectsQuality(lightfeather::Renderer& renderer);
    void LoadArtAssets(lightfeather::Renderer& renderer);
    void ResetSettings(lightfeather::Input& input);
    void ApplyInputSettings(lightfeather::Input& input);
    void SetRelativeMouseMode(lightfeather::Input& input, bool enable);
    void ApplyRelativeMouse(lightfeather::Input& input);
    void SyncInputContext(lightfeather::Input& input);
    void StopVibration(lightfeather::Input& input);
    void ChangeScreen(Screen target);
    void EnsureUi(lightfeather::Renderer& renderer);
    void ApplyAudioSettings();
    void UpdateAudio(float dt);
    void UiSound(game::UiSound sound);
    void TrackUiFocus();

    // --- Simulation (game_simulation.cpp) ---
    void Reset();
    void StartWave(int wave);
    void SpawnDuck();
    void UpdatePlaying(float dt, lightfeather::Input& input);
    void UpdateAim(float dt, lightfeather::Input& input);
    void UpdateWeapon(float dt, lightfeather::Input& input);
    void FireShotgun(lightfeather::Input& input);
    void HitDuck(Duck& duck, const lightfeather::Vec3& shotDir);
    void UpdateDucks(float dt);
    void UpdateParticles(float dt);
    void UpdatePopups(float dt);
    lightfeather::Vec3 DuckFlightPos(const Duck& duck, float t) const;
    void SpawnFeathers(const lightfeather::Vec3& pos, const game::DuckType& type, int count);
    void SpawnSplash(const lightfeather::Vec3& pos, int count);
    void SpawnSmoke(const lightfeather::Vec3& pos, int count);
    void SpawnMuzzleFlash(const lightfeather::Vec3& pos);
    void AddParticle(const Particle& p);

    // --- 3D scene (game_scene.cpp) ---
    void BuildSceneMeshes(lightfeather::Renderer& renderer);
    int ParticleBudget() const;
    int ShadowResolution() const;
    void RenderScene3D(lightfeather::Renderer& renderer);
    void SceneCamera(lightfeather::Vec3& eye, lightfeather::Vec3& forward) const;
    lightfeather::Vec3 AimDirection() const;
    lightfeather::Mat4 CameraWorldMatrix() const;
    lightfeather::Mat4 GunLocalMatrix() const;
    lightfeather::Mat4 GunWorldMatrix() const;

    // --- Presentation (game_ui.cpp) ---
    void RenderScreen(lightfeather::Renderer& renderer, Screen screen);
    void RenderScreenTransition(lightfeather::Renderer& renderer);
    void RenderHUD(lightfeather::Renderer& renderer);
    void RenderCrosshair(lightfeather::Renderer& renderer);
    void RenderHitMarker(lightfeather::Renderer& renderer);
    void RenderWaveBanner(lightfeather::Renderer& renderer);
    void RenderScorePopups(lightfeather::Renderer& renderer);
    void RenderProfiler(lightfeather::Renderer& renderer);
    void RenderSplash(lightfeather::Renderer& renderer);
    void RenderMenu(lightfeather::Renderer& renderer);
    void RenderLoading(lightfeather::Renderer& renderer);
    void RenderSettings(lightfeather::Renderer& renderer);
    void RenderControls(lightfeather::Renderer& renderer);
    void RenderPause(lightfeather::Renderer& renderer);
    void RenderGameOver(lightfeather::Renderer& renderer);
    void RenderVictory(lightfeather::Renderer& renderer);
    void RenderEndScreen(lightfeather::Renderer& renderer, const char* title, float titleSize,
                         const lightfeather::Color& titleColor, const lightfeather::Color& scoreColor,
                         const lightfeather::Color& bestColor, const char* status,
                         const char* actionLabel);
    void DrawBigText(lightfeather::Renderer& renderer, const char* text, float cx, float cy,
                     float blockSize, const lightfeather::Color& color);
    void DrawTextAt(lightfeather::Renderer& renderer, const char* text, float x, float y,
                    int pixelHeight, const lightfeather::Color& color);
    void DrawNumber(lightfeather::Renderer& renderer, int value, float x, float y,
                    int pixelHeight, const lightfeather::Color& color);
    void DrawGlowText(lightfeather::Renderer& renderer, const char* text, float cx, float cy,
                      float blockSize, const lightfeather::Color& color);
    void DrawLine(lightfeather::Renderer& renderer, float x0, float y0, float x1, float y1,
                  float thickness, const lightfeather::Color& color);
    lightfeather::ui::Font& FontForHeight(int pixelHeight);
    lightfeather::ui::Font& DisplayFontForHeight(int pixelHeight);
    void DrawDisplayText(lightfeather::Renderer& renderer, const char* text, float x, float y,
                         int pixelHeight, const lightfeather::Color& color);
    void DrawArtTexture(lightfeather::Renderer& renderer, lightfeather::Renderer::TextureId texture,
                        float x, float y, float w, float h, const lightfeather::Color& tint) const;
    lightfeather::ui::NavState MakeNavState() const;
    void DrawCenteredUiText(const char* text, float cx, float y, const lightfeather::Color& color);

    int m_width = 960;
    int m_height = 720;
    enum class TransitionStyle : uint8_t { Curtain = 0, Soft = 1 };

    Screen m_screen = Screen::Splash;
    Screen m_transitionFrom = Screen::Splash;
    TransitionStyle m_transitionStyle = TransitionStyle::Curtain;
    float m_transitionTimer = 0.0f;
    float m_transitionDuration = game::Timing::kScreenTransitionSeconds;
    bool m_resetUiFocus = false;
    float m_loadingElapsed = 0.0f;

    // World / entities
    std::vector<Duck> m_ducks;
    std::vector<Particle> m_particles;
    std::vector<ScorePopup> m_popups;
    int m_particleCursor = 0;
    int m_popupCursor = 0;
    // Scratch batches for instanced rendering (reserved once at startup).
    std::vector<lightfeather::Mat4> m_instWorlds;
    std::vector<lightfeather::Color> m_instTints;

    // Aiming / weapon
    float m_yaw = game::World::kBaseYaw;
    float m_pitch = game::World::kBasePitch;
    float m_recoil = 0.0f;
    float m_gunRecoil = 0.0f;
    float m_pumpTimer = 0.0f;
    int m_shells = game::Rules::kMaxShells;
    float m_fireCooldown = 0.0f;
    float m_reloadTimer = 0.0f;
    bool m_reloading = false;
    float m_muzzleFlashTimer = 0.0f;
    float m_hitMarkerTimer = 0.0f;
    // Last-input-wins aim source to prevent mouse/gamepad from fighting.
    enum class AimSource { None, Mouse, Gamepad, Keyboard };
    AimSource m_aimSource = AimSource::None;
    int m_lastAimMouseX = 0;
    int m_lastAimMouseY = 0;
    bool m_aimMouseInitialized = false;

    // Hunt progression
    int m_wave = 1;
    int m_waveTotal = 0;
    int m_waveSpawned = 0;
    int m_waveBagged = 0;
    int m_quota = 0;
    float m_waveIntroTimer = 0.0f;
    float m_spawnTimer = 0.0f;
    float m_intermissionTimer = 0.0f;
    bool m_intermissionActive = false;
    int m_score = 0;
    int m_highScore = 0;
    bool m_wantsQuit = false;
    std::mt19937 m_rng{ std::random_device{}() };

    // Scene mesh handles (owned by the renderer until shutdown)
    lightfeather::Renderer::MeshId m_terrainMesh = lightfeather::Renderer::InvalidMesh;
    lightfeather::Renderer::MeshId m_waterMesh = lightfeather::Renderer::InvalidMesh;
    lightfeather::Renderer::MeshId m_plantsMesh = lightfeather::Renderer::InvalidMesh;
    lightfeather::Renderer::MeshId m_plantsMeshLight = lightfeather::Renderer::InvalidMesh;
    lightfeather::Renderer::MeshId m_plantsMeshUltra = lightfeather::Renderer::InvalidMesh;
    lightfeather::Renderer::MeshId m_lanternMesh = lightfeather::Renderer::InvalidMesh;
    lightfeather::Renderer::MeshId m_lanternGlassMesh = lightfeather::Renderer::InvalidMesh;
    lightfeather::Renderer::MeshId m_dockMesh = lightfeather::Renderer::InvalidMesh;
    lightfeather::Renderer::MeshId m_cloudsMesh = lightfeather::Renderer::InvalidMesh;
    lightfeather::Renderer::MeshId m_backdropMesh = lightfeather::Renderer::InvalidMesh;
    lightfeather::Renderer::MeshId m_rippleMesh = lightfeather::Renderer::InvalidMesh;
    lightfeather::Renderer::MeshId m_gunMesh = lightfeather::Renderer::InvalidMesh;
    lightfeather::Renderer::MeshId m_featherMesh = lightfeather::Renderer::InvalidMesh;
    lightfeather::Renderer::MeshId m_particleMesh = lightfeather::Renderer::InvalidMesh;
    lightfeather::Renderer::MeshId m_duckBodyMesh[game::kDuckTypeCount] = {};
    lightfeather::Renderer::MeshId m_duckWingMesh[game::kDuckTypeCount] = {};
    bool m_sceneBuilt = false;
    // Authored raster textures and model loading diagnostics (shown in the menu field card).
    lightfeather::Renderer::TextureId m_texPaper = lightfeather::Renderer::InvalidTexture;
    lightfeather::Renderer::TextureId m_texVignette = lightfeather::Renderer::InvalidTexture;
    lightfeather::Renderer::TextureId m_texEmblem = lightfeather::Renderer::InvalidTexture;
    lightfeather::Renderer::TextureId m_texCompass = lightfeather::Renderer::InvalidTexture;
    lightfeather::Renderer::TextureId m_texShell = lightfeather::Renderer::InvalidTexture;
    lightfeather::Renderer::TextureId m_texFeather = lightfeather::Renderer::InvalidTexture;
    int m_artTexturesLoaded = 0;
    int m_modelsLoaded = 0;
    lightfeather::Mat4 m_lastViewProj{};

    // Menu / settings state
    int m_settingsTab = 0; // index into game::kSettingsTabs
    lightfeather::Input::ActionId m_rebindAction = 0;
    bool m_capturingRebind = false;
    float m_rebindOpenTime = 0.0f;
    const char* m_controlsNotice = nullptr;
    float m_controlsNoticeTimer = 0.0f;
    Difficulty m_difficulty = game::kDefaultSettings.difficulty;
    float m_mouseSensitivity = game::kDefaultSettings.mouseSensitivity;
    float m_gamepadDeadZone = game::kDefaultSettings.gamepadDeadZone;
    float m_gamepadSensitivity = game::kDefaultSettings.gamepadSensitivity;
    bool m_invertMouseY = game::kDefaultSettings.invertMouseY;
    bool m_invertGamepadY = game::kDefaultSettings.invertGamepadY;
    bool m_lowLatency = game::kDefaultSettings.lowLatency;
    bool m_vsync = game::kDefaultSettings.vsync;
    PostFx m_postFx = game::kDefaultSettings.postFx;
    EffectsQuality m_effectsQuality = game::kDefaultSettings.effectsQuality;
    GraphicsPreset m_graphicsPreset = game::kDefaultSettings.graphicsPreset;
    ShadowQuality m_shadowQuality = game::kDefaultSettings.shadowQuality;
    ReflectionQuality m_reflectionQuality = game::kDefaultSettings.reflectionQuality;
    float m_fieldOfView = game::kDefaultSettings.fieldOfView;
    float m_exposure = game::kDefaultSettings.exposure;
    float m_bloomIntensity = game::kDefaultSettings.bloomIntensity;
    float m_vignette = game::kDefaultSettings.vignette;
    float m_filmGrain = game::kDefaultSettings.filmGrain;
    float m_chromaticAberration = game::kDefaultSettings.chromaticAberration;
    AntiAliasingMode m_antiAliasing = game::kDefaultSettings.antiAliasing;
    int m_msaaSamples = game::kDefaultSettings.msaaSamples;
    bool m_ssao = game::kDefaultSettings.ssao;
    bool m_tonemap = game::kDefaultSettings.tonemap;
    bool m_showHud = game::kDefaultSettings.showHud;
    int m_vibrationLevel = game::kDefaultSettings.vibrationLevel;
    bool m_relativeMouse = game::kDefaultSettings.relativeMouse;
    float m_masterVolume = game::kDefaultSettings.masterVolume;
    float m_musicVolume = game::kDefaultSettings.musicVolume;
    float m_sfxVolume = game::kDefaultSettings.sfxVolume;
    float m_uiVolume = game::kDefaultSettings.uiVolume;
    bool m_muted = game::kDefaultSettings.muted;
    int m_audioUiFocus = -1;
    std::unique_ptr<game::GameAudio> m_audio;
    float m_vibrationTimer = 0.0f;
    bool m_vibrationActive = false;
    float m_endScreenTimer = game::Timing::kEndScreenLockoutSeconds;
    bool m_gameplayContext = false;
    lightfeather::Engine* m_engine = nullptr;
    lightfeather::DataStore m_config;
    std::unordered_map<int, std::unique_ptr<lightfeather::ui::Font>> m_fonts;
    std::unordered_map<int, std::unique_ptr<lightfeather::ui::Font>> m_displayFonts;
    std::unique_ptr<lightfeather::ui::RendererCanvas> m_canvas;
    std::unique_ptr<lightfeather::ui::Ui> m_ui;
    bool m_navUp = false;
    bool m_navDown = false;
    bool m_navLeft = false;
    bool m_navRight = false;
    bool m_navAccept = false;
    bool m_navCancel = false;
    float m_configCheckTimer = 0.0f;
    // Debounced config persistence: rapid UI edits (slider drags) queue one
    // async save after the user pauses instead of writing every frame.
    bool m_configSavePending = false;
    float m_configSaveTimer = 0.0f;
    float m_splashTimer = 0.0f;
    float m_blinkTimer = 0.0f;
    float m_playHintTimer = 0.0f;
    float m_sceneTime = 0.0f;
    game::FrameProfiler m_profiler;
    uint32_t m_profUpdate = game::FrameProfiler::kInvalidSection;
    uint32_t m_profRender = game::FrameProfiler::kInvalidSection;
    uint32_t m_profScene3D = game::FrameProfiler::kInvalidSection;
    uint32_t m_profUI = game::FrameProfiler::kInvalidSection;
    uint32_t m_profSimDucks = game::FrameProfiler::kInvalidSection;
    uint32_t m_profSimFx = game::FrameProfiler::kInvalidSection;
    bool m_showProfiler = false;
    int m_profilerOverlayCounter = 0;
    char m_profilerLine1[160] = {};
    char m_profilerLine2[160] = {};
    char m_profilerLine3[192] = {};
    char m_profilerLine4[192] = {};
    char m_profilerLine5[192] = {};
};
