// Game audio: sound bank loading, mix settings, spatial playback and the
// delayed shotgun pump. All sounds are pre-generated WAV assets (see
// tools/generate_audio.mjs) loaded through the LightFeather audio mixer.
#include "game_audio.h"
#include "hunters_and_ducks.h"
#include "lightfeather_engine.h"
#include <algorithm>
#include <chrono>
#include <cmath>

using namespace lightfeather;

namespace game {
namespace {

constexpr float kAmbienceGain = 1.0f;
constexpr float kPumpDelaySeconds = 0.27f;
constexpr float kUiMoveMinInterval = 0.026f;
constexpr float kUiChangeMinInterval = 0.060f;
constexpr float kUiConfirmMinInterval = 0.045f;
constexpr float kQuackMinInterval = 0.22f;

inline AudioVec3 ToAudioVec(const Vec3& v) { return AudioVec3{ v.x, v.y, v.z }; }

} // namespace

GameAudio::GameAudio() {
    const auto seed = static_cast<uint32_t>(std::random_device{}() ^
        (uint32_t)std::chrono::high_resolution_clock::now().time_since_epoch().count());
    m_rng.seed(seed);
}

void GameAudio::Initialize(Engine& engine) {
    m_audio = &engine.GetAudio();
    if (!m_audio->IsReady()) {
        m_lastError = m_audio->LastError();
        m_ready = false;
        return;
    }

    m_sShot      = LoadSound("shot.wav");
    m_sPump      = LoadSound("pump.wav");
    m_sDry       = LoadSound("dry.wav");
    m_sReload    = LoadSound("reload.wav");
    m_sHit       = LoadSound("hit.wav");
    m_sThud      = LoadSound("thud.wav");
    m_sSplash    = LoadSound("splash.wav");
    m_sGoldenHit = LoadSound("golden_hit.wav");
    m_sQuack[0]  = LoadSound("quack_a.wav");
    m_sQuack[1]  = LoadSound("quack_b.wav");
    m_sQuack[2]  = LoadSound("quack_c.wav");
    m_sWaveStart = LoadSound("wave_start.wav");
    m_sWaveClear = LoadSound("wave_clear.wav");
    m_sVictory   = LoadSound("victory.wav");
    m_sGameOver  = LoadSound("game_over.wav");
    m_sUiMove    = LoadSound("ui_move.wav");
    m_sUiChange  = LoadSound("ui_change.wav");
    m_sUiAccept  = LoadSound("ui_accept.wav");
    m_sUiBack    = LoadSound("ui_back.wav");
    m_sAmbience  = LoadSound("ambience.wav");

    m_pending.reserve(8);
    m_ready = true;
}

SoundId GameAudio::LoadSound(const char* fileName) {
    if (!m_audio) return Audio::InvalidSound;
    const std::string path = std::string("assets/audio/") + fileName;
    const SoundId id = m_audio->LoadWav(path);
    if (id != Audio::InvalidSound) {
        ++m_loaded;
    } else if (m_lastError.empty()) {
        m_lastError = "Could not load " + path;
    }
    return id;
}

void GameAudio::ApplyVolumes(float masterPercent, float musicPercent, float sfxPercent,
                             float uiPercent, bool muted) {
    m_masterPercent = masterPercent;
    m_musicPercent = musicPercent;
    m_sfxPercent = sfxPercent;
    m_uiPercent = uiPercent;
    if (!m_ready || !m_audio) return;
    const auto pct = [](float value) { return std::clamp(value, 0.0f, 100.0f) * 0.01f; };
    m_audio->SetMasterGain(pct(masterPercent));
    m_audio->SetBusGain(AudioBus::Music, pct(musicPercent));
    m_audio->SetBusGain(AudioBus::Sfx, pct(sfxPercent));
    m_audio->SetBusGain(AudioBus::Ui, pct(uiPercent));
    m_audio->SetMasterMute(muted);
}

void GameAudio::StartAmbience() {
    if (!m_ready || !m_audio || m_ambienceStarted || m_sAmbience == Audio::InvalidSound) return;
    AudioPlaybackParams params;
    params.gain = kAmbienceGain;
    params.bus = AudioBus::Music;
    params.loop = true;
    params.priority = 100; // keep the bed alive when many voices compete
    params.fadeInMs = 1800.0f;
    m_ambienceStarted = m_audio->PlayVoice(m_sAmbience, params) != Audio::InvalidVoice;
}

void GameAudio::Update(float dt, const AudioListener& listener) {
    if (!m_ready || !m_audio) return;
    m_clock += dt;
    m_audio->SetListener(listener);

    for (size_t i = 0; i < m_pending.size();) {
        PendingSound& p = m_pending[i];
        p.delay -= dt;
        if (p.delay <= 0.0f) {
            Play2D(p.sound, AudioBus::Sfx, p.gain, p.pitch, 0.0f, 25);
            p = m_pending.back();
            m_pending.pop_back();
        } else {
            ++i;
        }
    }
}

void GameAudio::Play2D(SoundId sound, AudioBus bus, float gain, float pitch, float pan,
                       int32_t priority, float fadeInMs) {
    if (!m_ready || !m_audio || sound == Audio::InvalidSound) return;
    AudioPlaybackParams params;
    params.gain = gain;
    params.pitch = pitch;
    params.pan = pan;
    params.bus = bus;
    params.priority = priority;
    params.fadeInMs = fadeInMs;
    m_audio->PlayVoice(sound, params);
}

void GameAudio::Play3D(SoundId sound, const Vec3& position, float gain, float pitch,
                       float minDistance, float maxDistance, float rolloff, AudioBus bus,
                       int32_t priority, const Vec3* velocity, float dopplerStrength) {
    if (!m_ready || !m_audio || sound == Audio::InvalidSound) return;
    AudioPlaybackParams params;
    params.gain = gain;
    params.pitch = pitch;
    params.bus = bus;
    params.priority = priority;
    params.spatialBlend = 1.0f;
    params.position = ToAudioVec(position);
    if (velocity) params.velocity = ToAudioVec(*velocity);
    params.minDistance = minDistance;
    params.maxDistance = maxDistance;
    params.rolloff = rolloff;
    params.rolloffMode = AudioRolloff::InverseDistance;
    params.dopplerStrength = velocity ? dopplerStrength : 0.0f;
    m_audio->PlayVoice(sound, params);
}

void GameAudio::Schedule(float delay, SoundId sound, float gain, float pitch) {
    if (sound == Audio::InvalidSound) return;
    if (m_pending.size() >= 8) return;
    PendingSound p;
    p.delay = delay;
    p.sound = sound;
    p.gain = gain;
    p.pitch = pitch;
    m_pending.push_back(p);
}

float GameAudio::Random(float minValue, float maxValue) {
    return std::uniform_real_distribution<float>(minValue, maxValue)(m_rng);
}

// ------------------------------------------------------------ gameplay events
void GameAudio::PlayShot() {
    if (!m_ready) return;
    Play2D(m_sShot, AudioBus::Sfx, 0.92f, Random(0.95f, 1.05f), 0.0f, 60);
    // The fore-end is racked just before the next shell can be fired.
    Schedule(kPumpDelaySeconds, m_sPump, 0.70f, Random(0.95f, 1.05f));
}

void GameAudio::PlayDryFire() {
    Play2D(m_sDry, AudioBus::Sfx, 0.80f, Random(0.97f, 1.03f), 0.0f, 20);
}

void GameAudio::PlayReloadFinish() {
    Play2D(m_sReload, AudioBus::Sfx, 0.74f, Random(0.98f, 1.04f), 0.0f, 25);
}

void GameAudio::PlayHit(const Vec3& position, bool golden) {
    if (!m_ready) return;
    Play3D(m_sHit, position, 0.94f, Random(0.93f, 1.07f), 12.0f, 140.0f, 0.50f,
           AudioBus::Sfx, 30);
    if (golden) {
        Play2D(m_sGoldenHit, AudioBus::Sfx, 0.86f, 1.0f, 0.0f, 35);
    }
}

void GameAudio::PlayThud(const Vec3& position, float gain) {
    Play3D(m_sThud, position, gain * 0.90f, Random(0.90f, 1.08f), 8.0f, 110.0f, 0.60f,
           AudioBus::Sfx, 0);
}

void GameAudio::PlaySplash(const Vec3& position, float gain, bool fromShot) {
    if (!m_ready) return;
    if (fromShot) {
        Play3D(m_sSplash, position, gain, Random(0.90f, 1.06f), 12.0f, 160.0f, 0.55f,
               AudioBus::Sfx, 20);
    } else {
        Play3D(m_sSplash, position, gain * 0.85f, Random(0.92f, 1.12f), 8.0f, 120.0f, 0.65f,
               AudioBus::Sfx, 0);
    }
}

void GameAudio::PlayQuack(const Vec3& position, const Vec3& velocity, float pitch, int duckType) {
    if (!m_ready || !m_audio) return;
    if (m_clock - m_lastQuackSound < kQuackMinInterval) return;
    const int variant = std::clamp((int)Random(0.0f, 2.999f), 0, 2);
    const SoundId sound = m_sQuack[variant];
    if (sound == Audio::InvalidSound) return;
    m_lastQuackSound = m_clock;
    const int typeIndex = std::clamp(duckType, 0, 2);
    const float voicePitch = pitch * m_duckTypePitch[typeIndex] * Random(0.97f, 1.03f);
    Play3D(sound, position, 1.10f, voicePitch, 8.0f, 120.0f, 0.62f, AudioBus::Sfx, -5,
           &velocity, 0.7f);
}

// ------------------------------------------------------------ stingers
void GameAudio::PlayWaveStart() {
    Play2D(m_sWaveStart, AudioBus::Music, 0.55f, 1.0f, 0.0f, 30);
}

void GameAudio::PlayWaveClear() {
    Play2D(m_sWaveClear, AudioBus::Music, 0.78f, 1.0f, 0.0f, 30);
}

void GameAudio::PlayVictory() {
    Play2D(m_sVictory, AudioBus::Music, 0.92f, 1.0f, 0.0f, 70);
}

void GameAudio::PlayGameOver() {
    Play2D(m_sGameOver, AudioBus::Music, 0.80f, 1.0f, 0.0f, 70);
}

// ------------------------------------------------------------ interface
void GameAudio::PlayUi(UiSound sound) {
    if (!m_ready) return;
    switch (sound) {
    case UiSound::Move:
        if (m_clock - m_lastUiMoveSound < kUiMoveMinInterval) return;
        m_lastUiMoveSound = m_clock;
        Play2D(m_sUiMove, AudioBus::Ui, 0.75f, Random(0.97f, 1.04f), Random(-0.06f, 0.06f), 10);
        break;
    case UiSound::Change:
        if (m_clock - m_lastUiChangeSound < kUiChangeMinInterval) return;
        m_lastUiChangeSound = m_clock;
        Play2D(m_sUiChange, AudioBus::Ui, 0.80f, Random(0.98f, 1.04f), 0.0f, 12);
        break;
    case UiSound::Accept:
        if (m_clock - m_lastUiAcceptSound < kUiConfirmMinInterval) return;
        m_lastUiAcceptSound = m_clock;
        Play2D(m_sUiAccept, AudioBus::Ui, 0.85f, 1.0f, 0.0f, 20);
        break;
    case UiSound::Back:
        if (m_clock - m_lastUiBackSound < kUiConfirmMinInterval) return;
        m_lastUiBackSound = m_clock;
        Play2D(m_sUiBack, AudioBus::Ui, 0.85f, 1.0f, 0.0f, 20);
        break;
    }
}

} // namespace game

// ------------------------------------------------------------ game glue
// Implemented here so the simulation / UI code can stay focused on gameplay
// and simply call m_audio->Play...() at the relevant event.

void HuntersAndDucks::ApplyAudioSettings() {
    if (m_audio) {
        m_audio->ApplyVolumes(m_masterVolume, m_musicVolume, m_sfxVolume, m_uiVolume, m_muted);
    }
}

void HuntersAndDucks::UpdateAudio(float dt) {
    if (!m_audio) return;
    Vec3 eye, forward;
    SceneCamera(eye, forward);
    AudioListener listener;
    listener.position = { eye.x, eye.y, eye.z };
    listener.forward = { forward.x, forward.y, forward.z };
    listener.up = { 0.0f, 1.0f, 0.0f };
    listener.velocity = { 0.0f, 0.0f, 0.0f };
    listener.worldScale = 1.0f;
    m_audio->Update(dt, listener);
}
