// Game rules: waves, aiming, shotgun, duck flight, collisions and particles.
// Balance numbers come from include/game_config.h.
#include "hunters_and_ducks.h"
#include <algorithm>
#include <cmath>

using namespace lightfeather;
using game::Aid;
namespace rul = game::Rules;
namespace tmg = game::Timing;
namespace col = game::Colors;

namespace {

constexpr float kTwoPi = 6.28318530718f;

} // namespace

void HuntersAndDucks::Reset() {
    if (m_audio) m_audio->CancelPending();
    m_score = 0;
    m_wave = 1;
    m_ducks.clear();
    m_particles.clear();
    m_popups.clear();
    m_particleCursor = 0;
    m_popupCursor = 0;

    m_yaw = game::World::kBaseYaw;
    m_pitch = game::World::kBasePitch;
    m_aimSource = AimSource::None;
    m_aimMouseInitialized = false;
    m_lastAimMouseX = 0;
    m_lastAimMouseY = 0;
    m_recoil = 0.0f;
    m_gunRecoil = 0.0f;
    m_pumpTimer = 0.0f;
    m_shells = rul::kMaxShells;
    m_fireCooldown = 0.0f;
    m_reloadTimer = 0.0f;
    m_reloading = false;
    m_muzzleFlashTimer = 0.0f;
    m_hitMarkerTimer = 0.0f;
    m_playHintTimer = game::Timing::kPlayHintSeconds;
    m_intermissionActive = false;
    m_intermissionTimer = 0.0f;
    StartWave(1);
}

void HuntersAndDucks::StartWave(int wave) {
    m_wave = wave;
    m_intermissionActive = false;
    m_intermissionTimer = 0.0f;

    const auto& preset = game::Preset(m_difficulty);
    int total = rul::kBaseFlockSize + (wave - 1) * rul::kFlockGrowthPerWave + preset.extraDucks;
    total = (std::max)(1, (std::min)(total, rul::kMaxDucks));
    m_waveTotal = total;
    m_waveSpawned = 0;
    m_waveBagged = 0;
    m_quota = (std::max)(1, (int)std::ceil((float)total * preset.quotaRatio));
    m_quota = (std::min)(m_quota, m_waveTotal);

    m_ducks.clear();
    m_ducks.reserve(rul::kMaxDucks);
    if (m_particles.capacity() < (size_t)rul::kMaxParticles) {
        m_particles.reserve((size_t)rul::kMaxParticles);
    }
    if (m_popups.capacity() < (size_t)rul::kMaxPopups) {
        m_popups.reserve((size_t)rul::kMaxPopups);
    }
    m_waveIntroTimer = rul::kWaveStartDelay;
    m_spawnTimer = rul::kFirstSpawnDelay;
    // The initial wave is announced when Loading hands control to Playing.
    // Intermission starts for later waves while this screen is already active.
    if (m_screen == Screen::Playing && m_audio) m_audio->PlayWaveStart();
}

lightfeather::Vec3 HuntersAndDucks::DuckFlightPos(const Duck& duck, float t) const {
    t = Clamp(t, 0.0f, 1.0f);
    Vec3 p = Lerp(duck.spawn, duck.end, t);
    p.y += std::sin(t * 3.14159265f) * duck.arc;
    p.y += std::sin(duck.animTime * rul::kDuckBobSpeed + duck.phase) * rul::kDuckBobAmp;
    p.z += std::sin(t * kTwoPi + duck.phase) * duck.wobble;
    return p;
}

void HuntersAndDucks::SpawnDuck() {
    const auto& preset = game::Preset(m_difficulty);
    const float roll = RandFloat(m_rng, 0.0f, 1.0f);
    int type = game::kDuckTypeMallard;
    if (roll < preset.goldenChance) {
        type = game::kDuckTypeGolden;
    } else if (roll < preset.goldenChance +
                      (1.0f - preset.goldenChance) * (1.0f - rul::kMallardChance)) {
        type = game::kDuckTypeTeal;
    }
    const auto& species = game::kDuckTypes[type];

    Duck d;
    d.type = type;
    d.spawn.x = RandFloat(m_rng, rul::kDuckSpawnXMin, rul::kDuckSpawnXMax);
    d.spawn.y = RandFloat(m_rng, rul::kDuckSpawnYMin, rul::kDuckSpawnYMax);
    d.spawn.z = RandFloat(m_rng, rul::kDuckSpawnZMin, rul::kDuckSpawnZMax);
    d.end.x = -RandFloat(m_rng, rul::kDuckSpawnXMin, rul::kDuckSpawnXMax);
    d.end.y = RandFloat(m_rng, rul::kDuckEndYMin, rul::kDuckEndYMax);
    d.end.z = Clamp(d.spawn.z + RandFloat(m_rng, -rul::kDuckCtrlZJitter, rul::kDuckCtrlZJitter),
                    rul::kDuckEndZMin, rul::kDuckEndZMax);
    d.scale = species.scale;
    const float speed = (std::max)(1.0f, species.speed * preset.duckSpeedMul);
    const float dist = Length(d.end - d.spawn);
    d.duration = (std::max)(1.0f, dist / speed) * RandFloat(m_rng, 0.95f, 1.05f);
    d.arc = RandFloat(m_rng, -0.35f, 1.0f) * rul::kDuckCtrlYMix;
    d.wobble = RandFloat(m_rng, -1.0f, 1.0f) * rul::kDuckCtrlZJitter * 0.32f;
    d.phase = RandFloat(m_rng, 0.0f, kTwoPi);
    d.flapPhase = RandFloat(m_rng, 0.0f, kTwoPi);
    d.bankPhase = RandFloat(m_rng, 0.0f, kTwoPi);
    d.animTime = 0.0f;
    d.t = 0.0f;
    d.glide = 0.0f;
    d.flapAmp = rul::kDuckFlapAmp;
    d.pitch = 0.0f;
    d.bankTarget = 0.0f;
    d.wingAngle = std::sin(d.flapPhase) * rul::kDuckFlapAmp;
    d.pos = DuckFlightPos(d, 0.0f);
    d.quackTimer = RandFloat(m_rng, 0.45f, 2.30f);
    d.quackPitch = RandFloat(m_rng, 0.90f, 1.10f);
    m_ducks.push_back(d);
}

void HuntersAndDucks::UpdatePlaying(float dt, Input& input) {
    // Chord binding: Ctrl+M toggles pointer lock; re-lock if focus loss dropped it.
    if (input.ActionPressed(Aid(GameAction::ToggleMouse))) {
        SetRelativeMouseMode(input, !m_relativeMouse);
    } else if (m_relativeMouse && !input.IsRelativeMouse()) {
        ApplyRelativeMouse(input);
    }

    m_muzzleFlashTimer = (std::max)(0.0f, m_muzzleFlashTimer - dt);
    m_hitMarkerTimer = (std::max)(0.0f, m_hitMarkerTimer - dt);
    m_playHintTimer = (std::max)(0.0f, m_playHintTimer - dt);
    const float recoilDamp = Clamp(rul::kRecoilDecay * dt, 0.0f, 1.0f);
    m_recoil -= m_recoil * recoilDamp;
    m_gunRecoil -= m_gunRecoil * Clamp(rul::kRecoilDecay * 1.15f * dt, 0.0f, 1.0f);
    m_pumpTimer = (std::max)(0.0f, m_pumpTimer - dt);

    UpdateAim(dt, input);
    UpdateWeapon(dt, input);
    m_profiler.Begin(m_profSimDucks);
    UpdateDucks(dt);
    m_profiler.End(m_profSimDucks);
    m_profiler.Begin(m_profSimFx);
    UpdateParticles(dt);
    UpdatePopups(dt);
    m_profiler.End(m_profSimFx);

    if (m_intermissionActive) {
        m_intermissionTimer -= dt;
        if (m_intermissionTimer <= 0.0f) {
            m_intermissionActive = false;
            StartWave(m_wave + 1);
        }
        return;
    }

    if (m_waveIntroTimer > 0.0f) m_waveIntroTimer = (std::max)(0.0f, m_waveIntroTimer - dt);

    // Keep the flock off-stage while the introduction banner is on screen.
    // Previously m_waveIntroTimer was decremented but never consulted, so the
    // first duck arrived while the banner still announced the wave.
    if (m_waveSpawned < m_waveTotal && m_waveIntroTimer <= 0.0f) {
        m_spawnTimer -= dt;
        if (m_spawnTimer <= 0.0f) {
            SpawnDuck();
            ++m_waveSpawned;
            const float base = (std::max)(rul::kSpawnIntervalMin,
                rul::kSpawnIntervalBase - (m_wave - 1) * rul::kSpawnIntervalPerWave);
            m_spawnTimer = base * RandFloat(m_rng, 0.85f, 1.2f);
        }
    }

    if (m_waveBagged >= m_quota) {
        if (m_wave >= rul::kMaxWaves) {
            ChangeScreen(Screen::Victory);
            return;
        }
        m_intermissionActive = true;
        m_intermissionTimer = rul::kWaveIntermission;
        return;
    }

    if (m_waveSpawned >= m_waveTotal) {
        bool flying = false;
        for (const auto& d : m_ducks) {
            if (d.active && !d.hit) { flying = true; break; }
        }
        if (!flying) {
            ChangeScreen(Screen::GameOver);
        }
    }
}

void HuntersAndDucks::UpdateAim(float dt, Input& input) {
    namespace w = game::World;
    const auto& pad = input.GetGamepad();

    const bool mouseDeltaMoved = (input.MouseDX() != 0 || input.MouseDY() != 0);
    const int mx = input.MouseX();
    const int my = input.MouseY();
    if (!m_aimMouseInitialized) {
        m_lastAimMouseX = mx;
        m_lastAimMouseY = my;
        m_aimMouseInitialized = true;
    }
    const bool mouseCursorMoved = (mx != m_lastAimMouseX || my != m_lastAimMouseY);
    if (mouseCursorMoved) {
        m_lastAimMouseX = mx;
        m_lastAimMouseY = my;
    }

    const float padX = pad.connected ? pad.rightX : 0.0f;
    const float padY = pad.connected ? pad.rightY : 0.0f;
    // Small epsilon beyond deadzone to ignore residual stick noise.
    const bool padMoved = (std::fabs(padX) > 0.01f || std::fabs(padY) > 0.01f);

    const float keyX = input.ActionAxis(Aid(GameAction::MoveLeft), Aid(GameAction::MoveRight));
    const float keyY = input.ActionAxis(Aid(GameAction::MoveUp),   Aid(GameAction::MoveDown));
    const bool keyMoved = (std::fabs(keyX) > 0.0001f || std::fabs(keyY) > 0.0001f);

    // Last-input-wins: only the actively used device controls aim, so mouse
    // and gamepad do not fight each other.
    if (m_relativeMouse) {
        if (mouseDeltaMoved)      m_aimSource = AimSource::Mouse;
        else if (padMoved)        m_aimSource = AimSource::Gamepad;
        else if (keyMoved)        m_aimSource = AimSource::Keyboard;
    } else {
        if (mouseCursorMoved)     m_aimSource = AimSource::Mouse;
        else if (padMoved)        m_aimSource = AimSource::Gamepad;
        else if (keyMoved)        m_aimSource = AimSource::Keyboard;
        else if (m_aimSource == AimSource::None) m_aimSource = AimSource::Mouse; // initial cursor mode
    }

    if (m_relativeMouse) {
        if (m_aimSource == AimSource::Mouse && mouseDeltaMoved) {
            // MouseDX/DY are already scaled by mouse sensitivity and invertMouseY.
            m_yaw += (float)input.MouseDX() * rul::kMouseAimRadians;
            m_pitch -= (float)input.MouseDY() * rul::kMouseAimRadians;
        } else if (m_aimSource == AimSource::Gamepad && padMoved) {
            m_yaw += padX * rul::kGamepadAimSpeed * dt;
            m_pitch -= padY * rul::kGamepadAimSpeed * dt;
        } else if (m_aimSource == AimSource::Keyboard && keyMoved) {
            m_yaw += keyX * rul::kKeyAimSpeed * dt;
            m_pitch -= keyY * rul::kKeyAimSpeed * dt;
        }
    } else {
        if (m_aimSource == AimSource::Mouse) {
            // Cursor aim: cursor position maps directly to camera yaw/pitch.
            float nx = ((float)mx / (float)m_width - 0.5f) * 2.0f;
            float ny = (0.5f - (float)my / (float)m_height) * 2.0f;
            nx = Clamp(nx, -1.0f, 1.0f);
            ny = Clamp(ny, -1.0f, 1.0f);
            const float inv = m_invertMouseY ? -1.0f : 1.0f;
            const float targetYaw = Clamp(w::kBaseYaw + nx * rul::kYawRange,
                                          w::kBaseYaw - rul::kYawRange, w::kBaseYaw + rul::kYawRange);
            const float targetPitch = Clamp(w::kBasePitch + ny * inv * 0.75f,
                                            rul::kPitchMin, rul::kPitchMax);
            const float t = (std::min)(1.0f, dt * 14.0f);
            m_yaw += (targetYaw - m_yaw) * t;
            m_pitch += (targetPitch - m_pitch) * t;
        } else if (m_aimSource == AimSource::Gamepad && padMoved) {
            m_yaw += padX * rul::kGamepadAimSpeed * dt;
            m_pitch -= padY * rul::kGamepadAimSpeed * dt;
        } else if (m_aimSource == AimSource::Keyboard && keyMoved) {
            m_yaw += keyX * rul::kKeyAimSpeed * dt;
            m_pitch -= keyY * rul::kKeyAimSpeed * dt;
        }
    }

    m_yaw = Clamp(m_yaw, w::kBaseYaw - rul::kYawRange, w::kBaseYaw + rul::kYawRange);
    m_pitch = Clamp(m_pitch, rul::kPitchMin, rul::kPitchMax);
}

void HuntersAndDucks::UpdateWeapon(float dt, Input& input) {
    m_fireCooldown = (std::max)(0.0f, m_fireCooldown - dt);
    if (m_reloading) {
        m_reloadTimer -= dt;
        if (m_reloadTimer <= 0.0f) {
            m_reloadTimer = 0.0f;
            m_reloading = false;
            m_shells = rul::kMaxShells;
            if (m_audio) m_audio->PlayReloadFinish();
        }
    }

    const auto fireAction = Aid(GameAction::Fire);
    if (input.ActionPressed(fireAction)) input.BufferAction(fireAction, rul::kFireBufferWindow);
    const bool wantFire = input.IsActionDown(fireAction) || input.ConsumeAction(fireAction);
    if (!wantFire || m_fireCooldown > 0.0f || m_reloading) return;

    if (m_shells <= 0) {
        m_reloading = true;
        m_reloadTimer = rul::kShellReloadTime;
        if (m_audio) m_audio->PlayDryFire();
        return;
    }

    FireShotgun(input);
    m_fireCooldown = rul::kFireCooldown;
    if (m_shells <= 0) {
        m_reloading = true;
        m_reloadTimer = rul::kShellReloadTime;
    }
}

void HuntersAndDucks::FireShotgun(Input& input) {
    if (m_shells <= 0) {
        return;
    }
    const Vec3 eye = game::World::kCameraPos;
    const Vec3 dir = AimDirection(); // aim before recoil kick

    --m_shells;
    m_muzzleFlashTimer = rul::kMuzzleFlashSeconds;
    m_recoil += rul::kRecoilPitchKick;
    m_gunRecoil = 1.0f;
    m_pumpTimer = 0.27f;
    if (m_audio) m_audio->PlayShot();

    if (m_vibrationLevel > 0) {
        const auto& rumble = game::kVibrationLevels[m_vibrationLevel];
        input.SetVibration(0, rumble.leftMotor, rumble.rightMotor);
        m_vibrationTimer = tmg::kVibrationPulseSeconds;
        m_vibrationActive = true;
    }

    const Mat4 gunWorld = GunWorldMatrix();
    const Vec3 muzzle = TransformPoint(gunWorld, Vec3{ 0.0f, 0.055f, 0.95f });
    SpawnMuzzleFlash(muzzle);
    SpawnSmoke(muzzle, rul::kMuzzleSmokeParticles);

    int best = -1;
    float bestAlong = 1e9f;
    for (size_t i = 0; i < m_ducks.size(); ++i) {
        const Duck& d = m_ducks[i];
        if (!d.active || d.hit) {
            continue;
        }
        const Vec3 to = d.pos - eye;
        const float along = Dot(to, dir);
        if (along < 0.4f || along > 140.0f) {
            continue;
        }
        const Vec3 closest = eye + dir * along;
        const float dist = Length(d.pos - closest);
        const float radius = rul::kDuckHitRadius * d.scale + along * rul::kDuckSpreadCone;
        if (dist <= radius && along < bestAlong) {
            bestAlong = along;
            best = (int)i;
        }
    }

    if (best >= 0) {
        HitDuck(m_ducks[(size_t)best], dir);
        return;
    }

    // Missed: pellet splash if the ray lands on the pond.
    if (dir.y < -0.001f) {
        const float tWater = (game::World::kWaterLevel - eye.y) / dir.y;
        if (tWater > 0.5f && tWater < 110.0f) {
            const Vec3 hit = eye + dir * tWater;
            if (game::IsOverWater(hit.x, hit.z)) {
                SpawnSplash(hit, rul::kSplashParticles);
                if (m_audio) m_audio->PlaySplash(hit, 0.92f, true);
            }
        }
    }
}

void HuntersAndDucks::HitDuck(Duck& duck, const Vec3& shotDir) {
    const auto& species = game::kDuckTypes[duck.type];
    duck.hit = true;
    const Vec3 flightVel = (duck.end - duck.spawn) * (1.0f / (std::max)(0.5f, duck.duration));
    duck.fallVel = flightVel * 0.30f + shotDir * rul::kDuckFallPush +
                   Vec3{ 0.0f, rul::kDuckFallLift, 0.0f };
    duck.fallVel.x += RandFloat(m_rng, -0.6f, 0.6f);
    duck.fallVel.z += RandFloat(m_rng, -0.6f, 0.6f);
    duck.spinSpeed = RandFloat(m_rng, 1.5f, rul::kDuckFallSpinMax) *
                     (RandInt(m_rng, 0, 1) == 0 ? 1.0f : -1.0f);
    duck.spinAngle = 0.0f;
    duck.wingAngle = 0.55f;

    m_score += species.score;
    if (m_score > m_highScore) {
        m_highScore = m_score;
        // Persist a record even if the player later abandons the hunt.
        RequestConfigSave();
    }
    ++m_waveBagged;
    m_hitMarkerTimer = rul::kHitMarkerSeconds;

    SpawnFeathers(duck.pos, species, rul::kFeathersPerHit);
    if (m_audio) m_audio->PlayHit(duck.pos, duck.type == game::kDuckTypeGolden);
    if (m_waveBagged == m_quota && m_wave < rul::kMaxWaves && m_audio) {
        m_audio->PlayWaveClear();
    }

    ScorePopup popup;
    popup.world = duck.pos + Vec3{ 0.0f, 0.35f, 0.0f };
    popup.score = species.score;
    popup.maxLife = rul::kHitPopupLife;
    popup.life = popup.maxLife;
    popup.golden = (duck.type == game::kDuckTypeGolden);
    if (m_popups.size() < (size_t)rul::kMaxPopups) {
        m_popups.push_back(popup);
    } else {
        m_popups[(size_t)m_popupCursor] = popup;
        m_popupCursor = (m_popupCursor + 1) % rul::kMaxPopups;
    }

    // Vibration already triggered by FireShotgun(); avoid a duplicate XInput call.
}

void HuntersAndDucks::UpdateDucks(float dt) {
    for (auto& d : m_ducks) {
        if (!d.active) {
            continue;
        }
        const auto& species = game::kDuckTypes[d.type];
        d.animTime += dt;

        if (!d.hit) {
            d.quackTimer -= dt;
            if (d.quackTimer <= 0.0f) {
                const Vec3 velocity = (d.end - d.spawn) * (1.0f / (std::max)(0.5f, d.duration));
                if (m_audio) m_audio->PlayQuack(d.pos, velocity, d.quackPitch, d.type);
                d.quackTimer = RandFloat(m_rng, 1.9f, 4.8f);
            }
            d.t += dt / (std::max)(0.1f, d.duration);
            if (d.t >= 1.0f) {
                d.active = false; // escaped past the hunter
                continue;
            }
            d.pos = DuckFlightPos(d, d.t);
            // Alternate powered wing beats with short glides. The body pitches
            // with the climb/dive slope and banks into every wobble turn.
            const float glideWave = 0.5f + 0.5f * std::sin(d.animTime * 1.15f + d.phase * 1.7f);
            const float wantGlide = (glideWave > 0.64f) ? 1.0f : 0.0f;
            d.glide += (wantGlide - d.glide) * (std::min)(1.0f, dt * 3.2f);
            d.flapPhase += dt * species.flapSpeed * kTwoPi * (1.0f - 0.38f * d.glide);
            d.bankPhase += dt * rul::kDuckBankSpeed;
            d.flapAmp = rul::kDuckFlapAmp * (1.0f - 0.56f * d.glide);
            d.wingAngle = std::sin(d.flapPhase) * d.flapAmp + d.glide * 0.11f;
            const float bankWave = std::sin(d.bankPhase + d.phase);
            d.bankTarget = bankWave * rul::kDuckBankMax * (1.0f + 0.28f * d.glide);
            d.bank += (d.bankTarget - d.bank) * (std::min)(1.0f, dt * 5.0f);
            const float verticalSlope = std::cos(d.t * 3.14159265f) * d.arc * 3.14159265f;
            const float wantPitch = std::atan2(verticalSlope, (std::max)(1.0f, Length(d.end - d.spawn)));
            d.pitch += (wantPitch - d.pitch) * (std::min)(1.0f, dt * 4.5f);
            continue;
        }

        if (!d.landed) {
            d.fallVel.y -= rul::kDuckFallGravity * dt;
            d.pos += d.fallVel * dt;
            d.spinAngle += d.spinSpeed * dt;

            const bool overWater = game::IsOverWater(d.pos.x, d.pos.z);
            const float surface = overWater ? game::World::kWaterLevel
                                            : (std::max)(game::TerrainHeight(d.pos.x, d.pos.z), 0.0f);
            const float groundY = surface + rul::kDuckGroundY;
            if (d.pos.y <= groundY) {
                d.pos.y = groundY;
                d.landed = true;
                d.landedTime = 0.0f;
                d.wingAngle = 0.10f;
                d.bank = 0.0f;
                d.glide = 1.0f;
                if (overWater) {
                    SpawnSplash(d.pos, rul::kSplashParticles);
                } else {
                    for (int i = 0; i < rul::kSplashParticles; ++i) {
                        Particle p;
                        const float ang = RandFloat(m_rng, 0.0f, kTwoPi);
                        const float spd = RandFloat(m_rng, 0.5f, 2.0f);
                        p.pos = d.pos + Vec3{ 0.0f, 0.05f, 0.0f };
                        p.vel = Vec3{ std::cos(ang) * spd, RandFloat(m_rng, 0.7f, 2.2f),
                                      std::sin(ang) * spd };
                        p.maxLife = RandFloat(m_rng, 0.35f, 0.7f);
                        p.life = p.maxLife;
                        p.size = RandFloat(m_rng, 0.08f, 0.16f);
                        p.color = col::kDust;
                        p.gravity = -6.0f;
                        p.drag = 1.0f;
                        p.shape = ParticleShape::Smoke;
                        AddParticle(p);
                    }
                }
                if (m_audio) {
                    if (overWater) m_audio->PlaySplash(d.pos, 0.80f, false);
                    else m_audio->PlayThud(d.pos, 0.85f);
                }
            }
        } else {
            d.landedTime += dt;
            if (d.landedTime >= rul::kDuckLingerSeconds) {
                d.active = false;
            }
        }
    }

    for (size_t i = 0; i < m_ducks.size();) {
        if (!m_ducks[i].active) {
            m_ducks[i] = m_ducks.back();
            m_ducks.pop_back();
        } else {
            ++i;
        }
    }
}

void HuntersAndDucks::UpdateParticles(float dt) {
    // Single-pass update + compaction (swap-pop) to avoid a second scan.
    for (size_t i = 0; i < m_particles.size();) {
        Particle& p = m_particles[i];
        p.life -= dt;
        if (p.life <= 0.0f) {
            p = m_particles.back();
            m_particles.pop_back();
            continue;
        }
        p.vel.y += p.gravity * dt;
        const float damp = 1.0f - Clamp(p.drag * dt, 0.0f, 1.0f);
        p.vel = p.vel * damp;
        p.pos += p.vel * dt;
        p.rotation += p.rotationSpeed * dt;
        ++i;
    }
}

void HuntersAndDucks::UpdatePopups(float dt) {
    for (size_t i = 0; i < m_popups.size();) {
        ScorePopup& p = m_popups[i];
        p.life -= dt;
        if (p.life <= 0.0f) {
            p = m_popups.back();
            m_popups.pop_back();
            continue;
        }
        ++i;
    }
    if (m_popups.empty()) m_popupCursor = 0;
}

int HuntersAndDucks::ParticleBudget() const {
    switch (m_effectsQuality) {
    case EffectsQuality::Performance: return (std::max)(48, rul::kMaxParticles / 2);
    case EffectsQuality::Balanced:    return (std::max)(48, (rul::kMaxParticles * 3) / 4);
    case EffectsQuality::High:        return rul::kMaxParticles;
    case EffectsQuality::Ultra:
    default:                          return (rul::kMaxParticles * 5) / 4;
    }
}

int HuntersAndDucks::ShadowResolution() const {
    switch (m_shadowQuality) {
    case ShadowQuality::Off:    return 0;
    case ShadowQuality::Low:    return 1024;
    case ShadowQuality::Medium: return 1536;
    case ShadowQuality::High:   return 2048;
    case ShadowQuality::Ultra:
    default:                    return 3072;
    }
}

void HuntersAndDucks::AddParticle(const Particle& p) {
    const size_t budget = (size_t)ParticleBudget();
    if (m_particles.size() < budget) {
        m_particles.push_back(p);
        return;
    }
    if (budget == 0) return;
    // While sliding quality down, allow the vector to drain naturally back to
    // the smaller budget instead of releasing and reallocating storage.
    const size_t activeBudget = budget;
    m_particles[(size_t)(m_particleCursor % activeBudget)] = p;
    m_particleCursor = (m_particleCursor + 1) % (int)activeBudget;
}

void HuntersAndDucks::SpawnFeathers(const Vec3& pos, const game::DuckType& type, int count) {
    for (int i = 0; i < count; ++i) {
        const float ang = RandFloat(m_rng, 0.0f, kTwoPi);
        const float up = RandFloat(m_rng, -0.2f, 1.0f);
        const float horiz = std::sqrt((std::max)(0.0f, 1.0f - up * up));
        const Vec3 dir{ std::cos(ang) * horiz, up, std::sin(ang) * horiz };

        Particle p;
        p.pos = pos + dir * RandFloat(m_rng, 0.10f, 0.55f);
        p.vel = dir * RandFloat(m_rng, rul::kFeatherSpeedMin, rul::kFeatherSpeedMax) +
                Vec3{ 0.0f, 0.55f, 0.0f };
        p.maxLife = RandFloat(m_rng, rul::kFeatherLifeMin, rul::kFeatherLifeMax);
        p.life = p.maxLife;
        p.size = RandFloat(m_rng, rul::kFeatherSizeMin, rul::kFeatherSizeMax);
        const int pick = i % 3;
        p.color = (pick == 0) ? col::kFeatherWhite
                : (pick == 1) ? type.featherHighlight : type.wing;
        p.gravity = -2.2f;
        p.drag = 1.4f;
        p.rotation = RandFloat(m_rng, 0.0f, kTwoPi);
        p.rotationSpeed = RandFloat(m_rng, -5.0f, 5.0f);
        p.shape = ParticleShape::Feather;
        AddParticle(p);
    }
}

void HuntersAndDucks::SpawnSplash(const Vec3& pos, int count) {
    for (int i = 0; i < count; ++i) {
        const float ang = RandFloat(m_rng, 0.0f, kTwoPi);
        const float horiz = RandFloat(m_rng, 0.35f, 2.1f);
        Particle p;
        p.pos = Vec3{ pos.x + RandFloat(m_rng, -0.15f, 0.15f),
                      (std::max)(pos.y, game::World::kWaterLevel) + 0.04f,
                      pos.z + RandFloat(m_rng, -0.15f, 0.15f) };
        p.vel = Vec3{ std::cos(ang) * horiz,
                      RandFloat(m_rng, rul::kSplashSpeedMin, rul::kSplashSpeedMax),
                      std::sin(ang) * horiz };
        p.maxLife = RandFloat(m_rng, rul::kSplashLifeMin, rul::kSplashLifeMax);
        p.life = p.maxLife;
        p.size = RandFloat(m_rng, rul::kSplashSizeMin, rul::kSplashSizeMax);
        p.color = (i % 3 == 0) ? col::kFeatherWhite : col::kSplashBlue;
        p.gravity = -9.8f;
        p.drag = 0.35f;
        p.shape = ParticleShape::Droplet;
        AddParticle(p);
    }
}

void HuntersAndDucks::SpawnSmoke(const Vec3& pos, int count) {
    for (int i = 0; i < count; ++i) {
        Particle p;
        p.pos = pos + Vec3{ RandFloat(m_rng, -0.05f, 0.05f),
                            RandFloat(m_rng, -0.05f, 0.05f),
                            RandFloat(m_rng, -0.05f, 0.05f) };
        p.vel = Vec3{ RandFloat(m_rng, -0.35f, 0.35f),
                      RandFloat(m_rng, 0.30f, 0.80f),
                      RandFloat(m_rng, -0.35f, 0.35f) };
        p.maxLife = RandFloat(m_rng, rul::kSmokeLifeMin, rul::kSmokeLifeMax);
        p.life = p.maxLife;
        p.size = RandFloat(m_rng, rul::kSmokeSizeMin, rul::kSmokeSizeMax);
        p.color = col::kSmoke;
        p.gravity = 0.45f;
        p.drag = 1.5f;
        p.rotation = RandFloat(m_rng, 0.0f, kTwoPi);
        p.rotationSpeed = RandFloat(m_rng, -1.5f, 1.5f);
        p.shape = ParticleShape::Smoke;
        AddParticle(p);
    }
}

void HuntersAndDucks::SpawnMuzzleFlash(const Vec3& pos) {
    for (int i = 0; i < rul::kMuzzleFlashParticles; ++i) {
        const float ang = RandFloat(m_rng, 0.0f, kTwoPi);
        const float elev = RandFloat(m_rng, -0.6f, 0.9f);
        Particle p;
        p.pos = pos;
        p.vel = Vec3{ std::cos(ang) * RandFloat(m_rng, 0.8f, 2.0f),
                      elev * RandFloat(m_rng, 1.0f, 2.2f),
                      std::sin(ang) * RandFloat(m_rng, 0.8f, 2.0f) };
        p.maxLife = rul::kFlashLife;
        p.life = p.maxLife;
        p.size = rul::kFlashSize * RandFloat(m_rng, 0.7f, 1.4f);
        p.color = (i % 2 == 0) ? col::kFlashCore : col::kFlashWarm;
        p.gravity = 0.0f;
        p.drag = 2.0f;
        p.shape = ParticleShape::Flash;
        AddParticle(p);
    }
}
