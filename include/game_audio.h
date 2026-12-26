#pragma once
#include "lightfeather_audio.h"
#include "lightfeather_math.h"
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace lightfeather { class Engine; }

namespace game {

// Interface feedback sounds played on the dedicated Ui bus.
enum class UiSound : uint8_t { Move, Change, Accept, Back };

// Owns the game's sound bank, mix levels, ambience bed and voice playback.
// Every call is safe before a working audio endpoint exists: events are dropped
// and the game keeps running silently.
class GameAudio final {
public:
    GameAudio();
    ~GameAudio() = default;
    GameAudio(const GameAudio&) = delete;
    GameAudio& operator=(const GameAudio&) = delete;

    // Takes the engine-owned Audio subsystem lazily and loads assets/audio/*.wav.
    void Initialize(lightfeather::Engine& engine);
    // Advances the listener, delayed one-shots (shotgun pump) and throttling.
    void Update(float dt, const lightfeather::AudioListener& listener);
    // Volumes are percentages in [0, 100]; mute is the engine master mute.
    void ApplyVolumes(float masterPercent, float musicPercent, float sfxPercent,
                      float uiPercent, bool muted);
    void StartAmbience();
    // Drops delayed gameplay one-shots (for example the pump) on pause/reset.
    void CancelPending() { m_pending.clear(); }

    bool IsReady() const { return m_ready; }
    int LoadedSoundCount() const { return m_loaded; }
    const std::string& LastError() const { return m_lastError; }

    // --- Gameplay one-shots ------------------------------------------------
    void PlayShot();          // blast + delayed fore-end pump
    void PlayDryFire();
    void PlayReloadFinish();
    void PlayHit(const lightfeather::Vec3& position, bool golden);
    void PlayThud(const lightfeather::Vec3& position, float gain);
    void PlaySplash(const lightfeather::Vec3& position, float gain, bool fromShot);
    void PlayQuack(const lightfeather::Vec3& position, const lightfeather::Vec3& velocity,
                   float pitch, int duckType);

    // --- Music stingers ----------------------------------------------------
    void PlayWaveStart();
    void PlayWaveClear();
    void PlayVictory();
    void PlayGameOver();

    // --- Interface ---------------------------------------------------------
    void PlayUi(UiSound sound);

private:
    struct PendingSound {
        float delay = 0.0f;
        lightfeather::SoundId sound = 0;
        float gain = 1.0f;
        float pitch = 1.0f;
    };

    lightfeather::SoundId LoadSound(const char* fileName);
    void Play2D(lightfeather::SoundId sound, lightfeather::AudioBus bus, float gain,
                float pitch = 1.0f, float pan = 0.0f, int32_t priority = 0,
                float fadeInMs = 0.0f);
    void Play3D(lightfeather::SoundId sound, const lightfeather::Vec3& position,
                float gain, float pitch, float minDistance, float maxDistance,
                float rolloff, lightfeather::AudioBus bus, int32_t priority = 0,
                const lightfeather::Vec3* velocity = nullptr, float dopplerStrength = 1.0f);
    void Schedule(float delay, lightfeather::SoundId sound, float gain, float pitch);
    float Random(float minValue, float maxValue);

    lightfeather::Audio* m_audio = nullptr;
    bool m_ready = false;
    float m_masterPercent = 80.0f;
    float m_musicPercent = 70.0f;
    float m_sfxPercent = 90.0f;
    float m_uiPercent = 60.0f;
    std::string m_lastError;
    int m_loaded = 0;

    lightfeather::SoundId m_sShot = 0;
    lightfeather::SoundId m_sPump = 0;
    lightfeather::SoundId m_sDry = 0;
    lightfeather::SoundId m_sReload = 0;
    lightfeather::SoundId m_sHit = 0;
    lightfeather::SoundId m_sThud = 0;
    lightfeather::SoundId m_sSplash = 0;
    lightfeather::SoundId m_sGoldenHit = 0;
    lightfeather::SoundId m_sQuack[3] = {};
    lightfeather::SoundId m_sWaveStart = 0;
    lightfeather::SoundId m_sWaveClear = 0;
    lightfeather::SoundId m_sVictory = 0;
    lightfeather::SoundId m_sGameOver = 0;
    lightfeather::SoundId m_sUiMove = 0;
    lightfeather::SoundId m_sUiChange = 0;
    lightfeather::SoundId m_sUiAccept = 0;
    lightfeather::SoundId m_sUiBack = 0;
    lightfeather::SoundId m_sAmbience = 0;

    std::vector<PendingSound> m_pending;
    bool m_ambienceStarted = false;

    std::mt19937 m_rng;
    float m_clock = 0.0f;
    float m_lastUiMoveSound = -100.0f;
    float m_lastUiChangeSound = -100.0f;
    float m_lastUiAcceptSound = -100.0f;
    float m_lastUiBackSound = -100.0f;
    float m_lastQuackSound = -100.0f;
    float m_duckTypePitch[3] = { 1.0f, 1.08f, 1.0f };
};

} // namespace game
