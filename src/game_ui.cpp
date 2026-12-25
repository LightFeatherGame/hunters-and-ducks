// Presentation: 3D scene + HUD + all screens and text helpers.
// Layout anchors, palette and strings come from include/game_config.h.
#include "hunters_and_ducks.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace lightfeather;
namespace rul = game::Rules;
namespace tmg = game::Timing;
namespace col = game::Colors;
namespace lay = game::Layout;
namespace txt = game::Text;
namespace w   = game::World;

namespace {

const float kGlowOffsets[4][2] = {
    { -1.0f,  0.0f }, { 1.0f, 0.0f },
    {  0.0f, -1.0f }, { 0.0f, 1.0f }
};

void DrawRectLine(Renderer& renderer, float x0, float y0, float x1, float y1,
                  float thickness, const Color& color) {
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0.001f) {
        renderer.DrawRectCentered(x0, y0, thickness, thickness, color);
        return;
    }
    // Axis-aligned fast path (covers crosshair/hit marker segments).
    if (std::fabs(dx) <= 0.5f) {
        const float y = (std::min)(y0, y1);
        renderer.DrawRect(x0 - thickness * 0.5f, y, thickness, std::fabs(dy), color);
        return;
    }
    if (std::fabs(dy) <= 0.5f) {
        const float x = (std::min)(x0, x1);
        renderer.DrawRect(x, y0 - thickness * 0.5f, std::fabs(dx), thickness, color);
        return;
    }
    // Diagonal/general: stamp small rects along the line.
    const int steps = (std::max)(2, (int)std::ceil(len / (thickness * 0.5f)));
    for (int i = 0; i <= steps; ++i) {
        const float t = (float)i / (float)steps;
        renderer.DrawRectCentered(x0 + dx * t, y0 + dy * t, thickness, thickness, color);
    }
}

} // namespace

lightfeather::ui::NavState HuntersAndDucks::MakeNavState() const {
    return lightfeather::ui::NavState{
        m_navUp, m_navDown, m_navLeft, m_navRight, m_navAccept, m_navCancel
    };
}

void HuntersAndDucks::DrawCenteredUiText(const char* text, float cx, float y, const Color& color) {
    if (!m_ui || !text) return;
    m_ui->DrawText(text, cx - m_ui->TextWidth(text) * 0.5f, y, color);
}

lightfeather::ui::Font& HuntersAndDucks::FontForHeight(int pixelHeight) {
    pixelHeight = (std::max)(lay::kFontMinHeight, (std::min)(pixelHeight, lay::kFontMaxHeight));
    auto it = m_fonts.find(pixelHeight);
    if (it == m_fonts.end()) {
        it = m_fonts.emplace(pixelHeight,
                             std::make_unique<ui::Font>(pixelHeight)).first;
    }
    return *it->second;
}

void HuntersAndDucks::DrawTextAt(Renderer& renderer, const char* text, float x, float y,
                                 int pixelHeight, const Color& color) {
    if (!text || !*text) return;
    if (!m_canvas) m_canvas = std::make_unique<ui::RendererCanvas>(renderer);
    auto& font = FontForHeight(pixelHeight);
    font.Draw(*m_canvas, text, x, y, color);
}

void HuntersAndDucks::DrawBigText(Renderer& renderer, const char* text, float cx, float cy,
                                  float blockSize, const Color& color) {
    if (!text || !*text) return;
    if (!m_canvas) m_canvas = std::make_unique<ui::RendererCanvas>(renderer);
    // Cap height matches old 7-row glyph height (line box is 4/3 of the cap).
    auto& font = FontForHeight((int)std::lround(blockSize * lay::kBlockToPixelRatio));
    const float width = font.Measure(text);
    font.Draw(*m_canvas, text, cx - width * 0.5f, cy - font.LineHeight() * 0.5f, color);
}

void HuntersAndDucks::DrawNumber(Renderer& renderer, int value, float x, float y,
                                 int pixelHeight, const Color& color) {
    if (value < 0) value = 0;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d", value);
    DrawTextAt(renderer, buf, x, y, pixelHeight, color);
}

void HuntersAndDucks::DrawGlowText(Renderer& renderer, const char* text, float cx, float cy,
                                   float blockSize, const Color& color) {
    Color glow = color;
    glow.a = lay::kGlowAlpha;
    for (const auto& o : kGlowOffsets) {
        DrawBigText(renderer, text, cx + o[0] * lay::kGlowOffset,
                    cy + o[1] * lay::kGlowOffset, blockSize, glow);
    }
    DrawBigText(renderer, text, cx, cy, blockSize, color);
}

void HuntersAndDucks::DrawLine(Renderer& renderer, float x0, float y0, float x1, float y1,
                               float thickness, const Color& color) {
    DrawRectLine(renderer, x0, y0, x1, y1, thickness, color);
}

void HuntersAndDucks::RenderCrosshair(Renderer& renderer) {
    const float cx = m_width * 0.5f;
    const float cy = m_height * 0.5f;
    const float gap = lay::kCrossGap;
    const float arm = lay::kCrossArmLen;
    const float t = lay::kCrossThick;
    const Color edge = col::kCrosshairEdge;
    const Color line = col::kCrosshair;

    auto armRect = [&](float x, float y, float w, float h) {
        renderer.DrawRect(x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, edge);
        renderer.DrawRect(x, y, w, h, line);
    };
    // Up
    armRect(cx - t * 0.5f, cy - gap - arm, t, arm);
    // Down
    armRect(cx - t * 0.5f, cy + gap, t, arm);
    // Left
    armRect(cx - gap - arm, cy - t * 0.5f, arm, t);
    // Right
    armRect(cx + gap, cy - t * 0.5f, arm, t);
    // Center dot
    renderer.DrawRectCentered(cx, cy, lay::kCrossDot + 2.0f, lay::kCrossDot + 2.0f, edge);
    renderer.DrawRectCentered(cx, cy, lay::kCrossDot, lay::kCrossDot, line);
}

void HuntersAndDucks::RenderHitMarker(Renderer& renderer) {
    if (m_hitMarkerTimer <= 0.0f) return;
    const float cx = m_width * 0.5f;
    const float cy = m_height * 0.5f;
    const float s = lay::kHitMarkerSize;
    const float inner = 4.0f;
    const float t = lay::kHitMarkerThick;
    Color c = col::kHitMarker;
    c.a = Clamp(m_hitMarkerTimer / rul::kHitMarkerSeconds, 0.0f, 1.0f);
    DrawRectLine(renderer, cx - s, cy - s, cx - inner, cy - inner, t, c);
    DrawRectLine(renderer, cx + s, cy - s, cx + inner, cy - inner, t, c);
    DrawRectLine(renderer, cx - s, cy + s, cx - inner, cy + inner, t, c);
    DrawRectLine(renderer, cx + s, cy + s, cx + inner, cy + inner, t, c);
}

void HuntersAndDucks::RenderHUD(Renderer& renderer) {
    if (!m_showHud) return;
    if (!m_canvas) m_canvas = std::make_unique<ui::RendererCanvas>(renderer);

    renderer.DrawRect(0.0f, 0.0f, (float)m_width, lay::kHudHeight, col::kHudBar);
    renderer.DrawRect(0.0f, lay::kHudHeight - lay::kHudRuleHeight,
                      (float)m_width, lay::kHudRuleHeight, col::kHudRule);

    // Score
    DrawTextAt(renderer, txt::kScoreLabel, lay::kHudPadX, lay::kHudTopY,
               (int)lay::kHudLabelHeight, col::kHudDim);
    DrawNumber(renderer, m_score, lay::kHudPadX, lay::kHudTopY + 13.0f,
               (int)lay::kHudValueHeight, col::kHudAccent);

    // Wave
    DrawTextAt(renderer, txt::kWaveLabel, lay::kHudWaveBlockX, lay::kHudTopY,
               (int)lay::kHudLabelHeight, col::kHudDim);
    char waveBuf[32];
    std::snprintf(waveBuf, sizeof(waveBuf), txt::kWaveCounterFmt, m_wave, rul::kMaxWaves);
    DrawTextAt(renderer, waveBuf, lay::kHudWaveBlockX, lay::kHudTopY + 13.0f,
               (int)lay::kHudValueHeight, col::kHudText);

    // Bag / quota
    DrawTextAt(renderer, txt::kBagLabel, lay::kHudBagBlockX, lay::kHudTopY,
               (int)lay::kHudLabelHeight, col::kHudDim);
    char bagBuf[32];
    std::snprintf(bagBuf, sizeof(bagBuf), txt::kBagCounterFmt, m_waveBagged, m_quota);
    const Color bagColor = (m_waveBagged >= m_quota) ? col::kVictoryBest : col::kHudText;
    DrawTextAt(renderer, bagBuf, lay::kHudBagBlockX, lay::kHudTopY + 13.0f,
               (int)lay::kHudValueHeight, bagColor);

    // Best (right side label)
    char bestBuf[64];
    std::snprintf(bestBuf, sizeof(bestBuf), "%s %d", txt::kBestLabel, m_highScore);
    const float bestX = m_width * 0.5f + 10.0f;
    DrawTextAt(renderer, bestBuf, bestX, lay::kHudTopY + 13.0f,
               (int)lay::kHudLabelHeight, col::kHudDim);

    // Renderer stats (engine debug info)
    const auto& rs = renderer.Stats();
    char rsBuf[96];
    std::snprintf(rsBuf, sizeof(rsBuf), txt::kHudStatsFmt,
                  rs.drawCalls, rs.triangles, rs.shadowDraws);
    DrawTextAt(renderer, rsBuf, bestX, lay::kHudTopY + 30.0f, 13, col::kHudDim);

    // Shell icons (right edge)
    const float shellBaseX = (float)m_width - lay::kShellRightPad;
    const float shellY = lay::kHudTopY + 6.0f;
    for (int i = rul::kMaxShells - 1; i >= 0; --i) {
        const float sx = shellBaseX - (float)(rul::kMaxShells - 1 - i) * (lay::kShellW + lay::kShellGap);
        const bool loaded = (i < m_shells);
        const Color hull = loaded ? col::kShellHull : col::kShellEmpty;
        const Color cap = loaded ? col::kShellBrass : col::kShellEmpty;
        renderer.DrawRect(sx, shellY + lay::kShellCapH, lay::kShellW,
                          lay::kShellH - lay::kShellCapH, hull);
        renderer.DrawRect(sx, shellY, lay::kShellW, lay::kShellCapH, cap);
    }
    DrawTextAt(renderer, "SHELLS", shellBaseX - lay::kShellLabelOffsetX, lay::kHudTopY,
               (int)lay::kHudLabelHeight, col::kHudDim);

    // Reloading indicator
    if (m_reloading) {
        const bool blinkOn = std::fmod(m_sceneTime, tmg::kReloadBlinkPeriod) <
                             (tmg::kReloadBlinkPeriod * 0.5f);
        if (blinkOn) {
            const char* msg = txt::kReloading;
            const int h = 18;
            auto& font = FontForHeight(h);
            const float tw = font.Measure(msg);
            const float tx = m_width * 0.5f - tw * 0.5f;
            DrawTextAt(renderer, msg, tx, lay::kHudReloadY, h, col::kHudWarn);
        }
    }

    // Controls hint (first seconds of play)
    if (m_screen == Screen::Playing && m_playHintTimer > 0.0f) {
        const float alpha = Clamp(m_playHintTimer / 1.0f, 0.0f, 1.0f) * 0.85f;
        Color hc = col::kHintText;
        hc.a = alpha;
        const char* hint = txt::kControlsPlayHint;
        auto& font = FontForHeight(14);
        const float tw = font.Measure(hint);
        DrawTextAt(renderer, hint, m_width * 0.5f - tw * 0.5f,
                   (float)m_height - 28.0f, 14, hc);
    }
}

void HuntersAndDucks::RenderWaveBanner(Renderer& renderer) {
    if (m_screen != Screen::Playing) return;
    if (!m_intermissionActive && m_waveIntroTimer <= 0.0f) return;
    if (!m_canvas) m_canvas = std::make_unique<ui::RendererCanvas>(renderer);

    const float cx = m_width * 0.5f;
    char title[64];
    std::snprintf(title, sizeof(title), txt::kWaveBanner, m_wave);

    float alpha = 1.0f;
    if (m_waveIntroTimer > 0.0f && m_waveIntroTimer < 0.45f) {
        alpha = Clamp(m_waveIntroTimer / 0.45f, 0.0f, 1.0f);
    } else if (m_intermissionActive && m_intermissionTimer < 0.35f) {
        alpha = Clamp(m_intermissionTimer / 0.35f, 0.0f, 1.0f);
    }
    Color titleCol = col::kTitleGold;
    titleCol.a = alpha;
    Color subCol = col::kSubtitle;
    subCol.a = alpha;

    // Backplate for readability.
    renderer.DrawRectCentered(cx, lay::kWaveBannerY + 32.0f, 520.0f, 120.0f,
                              { 0.0f, 0.0f, 0.0f, 0.25f * alpha });
    DrawGlowText(renderer, title, cx, lay::kWaveBannerY, lay::kWaveBannerSize, titleCol);

    char sub[96];
    std::snprintf(sub, sizeof(sub), txt::kWaveBannerQuota, m_quota, m_waveTotal);
    auto& font = FontForHeight((int)std::lround(lay::kWaveBannerSubSize * lay::kBlockToPixelRatio));
    const float tw = font.Measure(sub);
    font.Draw(*m_canvas, sub, cx - tw * 0.5f,
              lay::kWaveBannerSubY - font.LineHeight() * 0.5f, subCol);
}

void HuntersAndDucks::RenderScorePopups(Renderer& renderer) {
    if (m_popups.empty()) return;
    if (!m_canvas) m_canvas = std::make_unique<ui::RendererCanvas>(renderer);

    for (const auto& p : m_popups) {
        if (p.life <= 0.0f) continue;
        Vec2 ndc;
        const Vec2 screen = ProjectToScreen(m_lastViewProj, p.world,
                                            (float)m_width, (float)m_height, ndc);
        if (ndc.x < -1.2f || ndc.x > 1.2f || ndc.y < -1.2f || ndc.y > 1.2f) continue;
        const float t = 1.0f - Clamp(p.life / (std::max)(0.001f, p.maxLife), 0.0f, 1.0f);
        const float rise = t * rul::kHitPopupRise;
        const float alpha = Clamp(p.life / 0.25f, 0.0f, 1.0f);

        char buf[32];
        std::snprintf(buf, sizeof(buf), txt::kPopupScoreFmt, p.score);
        Color c = p.golden ? col::kTitleGold : col::kHudAccent;
        c.a = alpha;
        auto& font = FontForHeight(20);
        const float tw = font.Measure(buf);
        font.Draw(*m_canvas, buf, screen.x - tw * 0.5f, screen.y - rise - font.LineHeight() * 0.5f, c);
    }
}

void HuntersAndDucks::RenderProfiler(Renderer& renderer) {
    if (!m_showProfiler) return;
    EnsureUi(renderer);
    if (!m_ui) return;

    if (m_profilerOverlayCounter <= 0) {
        const auto& s = m_profiler.Stats();
        const auto& l = m_profiler.LastSample();
        std::snprintf(m_profilerLine1, sizeof(m_profilerLine1),
            "FPS %5.1f  FRAME %6.2fms (avg %5.2f / max %5.2f)  SPIKES %llu   [F3 hide]",
            s.fps, l.frameMs, s.frame.avgMs, s.frame.maxMs,
            static_cast<unsigned long long>(s.spikeCount));
        std::snprintf(m_profilerLine2, sizeof(m_profilerLine2),
            "WAIT %5.2f  INPUT %5.2f  SIM %5.2f  RENDER %5.2f  PRESENT %5.2f ms   (avg %.2f/%.2f/%.2f/%.2f/%.2f)",
            l.waitMs, l.inputMs, l.simMs, l.renderMs, l.presentMs,
            s.wait.avgMs, s.input.avgMs, s.sim.avgMs, s.render.avgMs, s.present.avgMs);
        const auto& rs = renderer.Stats();
        std::snprintf(m_profilerLine3, sizeof(m_profilerLine3),
            "GPU/DRAWS dc=%u mesh=%u shadow=%u tris=%u   MAX frame %.2f sim %.2f render %.2f present %.2f",
            rs.drawCalls, rs.meshDraws, rs.shadowDraws, rs.triangles,
            s.frame.maxMs, s.sim.maxMs, s.render.maxMs, s.present.maxMs);

        // Dynamic sections (game instrumentation), last/avg/max ms.
        m_profilerLine4[0] = '\0';
        m_profilerLine5[0] = '\0';
        {
            char* out = m_profilerLine4;
            size_t cap = sizeof(m_profilerLine4);
            size_t pos = 0;
            int n = std::snprintf(out, cap, "SECTIONS (last/avg/max ms): ");
            pos = (n > 0) ? (size_t)n : 0;
            size_t shown = 0;
            for (size_t i = 0; i < m_profiler.SectionCount(); ++i) {
                const auto& sec = m_profiler.GetSection(i);
                if (!sec.used || !sec.name) continue;
                n = std::snprintf(out + pos, (pos < cap) ? (cap - pos) : 0,
                                  "%s%s %.2f/%.2f/%.2f", (shown ? "  " : ""),
                                  sec.name, sec.stats.lastMs, sec.stats.avgMs, sec.stats.maxMs);
                if (n <= 0) break;
                pos += (size_t)n;
                if (pos >= cap - 1) { pos = cap - 1; break; }
                ++shown;
            }
            if (shown == 0) std::snprintf(out, cap, "SECTIONS (last/avg/max ms): (register sections to profile)");
        }
        std::snprintf(m_profilerLine5, sizeof(m_profilerLine5),
            "WINDOW %llu frames (%.1fs)   CSV logging: %s",
            static_cast<unsigned long long>(s.frameCount), s.windowSeconds,
            "off (SetWriteCsvRows)");
        m_profilerOverlayCounter = 10; // refresh ~6 times/sec at 60 FPS
    }
    --m_profilerOverlayCounter;

    const float x = 10.0f;
    const float lineH = 16.0f;
    const float pad = 6.0f;
    const float boxH = pad * 2.0f + lineH * 5.0f;
    const float y = m_height - boxH - 4.0f;
    renderer.DrawRect(x - pad, y - pad, 980.0f, boxH, { 0.0f, 0.0f, 0.0f, 0.58f });
    m_ui->DrawText(m_profilerLine1, x, y,
        m_profiler.LastWasSpike() ? lightfeather::Color{1.0f,0.45f,0.25f,1.0f}
                                  : lightfeather::Color{0.75f,0.95f,0.80f,1.0f});
    m_ui->DrawText(m_profilerLine2, x, y + lineH, lightfeather::Color{0.85f, 0.90f, 0.95f, 1.0f});
    m_ui->DrawText(m_profilerLine3, x, y + lineH * 2.0f, lightfeather::Color{0.80f, 0.86f, 0.92f, 1.0f});
    m_ui->DrawText(m_profilerLine4, x, y + lineH * 3.0f, lightfeather::Color{0.95f, 0.88f, 0.68f, 1.0f});
    m_ui->DrawText(m_profilerLine5, x, y + lineH * 4.0f, lightfeather::Color{0.68f, 0.74f, 0.82f, 1.0f});
}

void HuntersAndDucks::RenderSplash(Renderer& renderer) {
    const float cx = m_width * 0.5f;
    // Gentle darken so the title reads over the 3D lake.
    renderer.DrawRect(0.0f, 0.0f, (float)m_width, (float)m_height,
                      { 0.0f, 0.02f, 0.05f, 0.18f });

    DrawGlowText(renderer, txt::kGameTitle, cx, lay::kSplashTitleY,
                 lay::kSplashTitleSize, col::kTitleGold);
    DrawBigText(renderer, txt::kTagline, cx, lay::kSplashSubtitleY,
                lay::kSplashSubtitleSize, col::kSubtitle);

    if (std::fmod(m_blinkTimer, tmg::kSplashPromptBlinkPeriod) < tmg::kSplashPromptVisiblePart) {
        DrawBigText(renderer, txt::kPressEnter, cx, lay::kSplashPromptY,
                    lay::kSplashPromptSize, col::kHintText);
    }
    DrawBigText(renderer, txt::kEngineCredit, cx, m_height - lay::kSplashFooterFromBottom,
                lay::kSplashFooterSize, col::kDimText);
    DrawBigText(renderer, txt::kDirectXCredit, cx, m_height - lay::kSplashFooterFromBottom + 26.0f,
                2.2f, col::kDimText);
}

void HuntersAndDucks::RenderMenu(Renderer& renderer) {
    EnsureUi(renderer);
    if (!m_ui) return;
    const float cx = m_width * 0.5f;

    renderer.DrawRect(0.0f, 0.0f, (float)m_width, (float)m_height, col::kOverlayDim);
    DrawGlowText(renderer, txt::kGameTitle, cx, lay::kMenuTitleY, lay::kMenuTitleSize, col::kTitleGold);
    DrawBigText(renderer, txt::kMainMenu, cx, lay::kMenuSubtitleY, lay::kMenuSubtitleSize, col::kSubtitle);

    const float panelW = (std::min)(lay::kMenuPanelWidth, (float)m_width - lay::kMenuPanelSideMargin);
    const float x = cx - panelW * 0.5f;
    const float top = lay::kMenuPanelTop;
    m_ui->Panel(x - lay::kMenuPanelFramePadX, top - lay::kMenuPanelFramePadY,
                panelW + lay::kMenuPanelFramePadX * 2.0f, lay::kMenuPanelHeight);
    m_ui->BeginColumn(x, top, panelW);
    m_ui->BeginFrame(MakeNavState());

    if (m_ui->Button(txt::kStartHunt, ui::Align::Center)) {
        Reset();
        m_screen = Screen::Playing;
    }
    if (m_ui->Button(txt::kSettings, ui::Align::Center)) m_screen = Screen::Settings;
    if (m_ui->Button(txt::kControls, ui::Align::Center)) m_screen = Screen::Controls;
    if (m_ui->Button(txt::kExit, ui::Align::Center)) m_wantsQuit = true;
    m_ui->EndFrame();

    m_ui->DrawText(txt::kMenuHint, x, (float)m_height - lay::kMenuHintFromBottom, col::kHintText);
}

void HuntersAndDucks::RenderSettings(Renderer& renderer) {
    EnsureUi(renderer);
    if (!m_ui || !m_engine) return;
    Input& input = m_engine->GetInput();

    // Backdrop: darken the 3D scene + cinematic vignette bars.
    renderer.DrawRect(0.0f, 0.0f, (float)m_width, (float)m_height, { 0.01f, 0.02f, 0.04f, 0.52f });
    renderer.DrawRect(0.0f, 0.0f, (float)m_width, 96.0f, { 0.0f, 0.0f, 0.0f, 0.28f });
    renderer.DrawRect(0.0f, (float)m_height - 90.0f, (float)m_width, 90.0f, { 0.0f, 0.0f, 0.0f, 0.34f });

    const float cx = m_width * 0.5f;
    DrawGlowText(renderer, txt::kSettings, cx, lay::kScreenTitleY, lay::kScreenTitleSize, col::kTitleGold);
    DrawBigText(renderer, txt::kSettingsSubtitle, cx, lay::kScreenTitleY + 48.0f, 2.6f, col::kSubtitle);

    // Main layout: form panel (left) + live status card (right).
    const float outerW = (std::min)(980.0f, (float)m_width - 72.0f);
    const float outerH = (std::min)(500.0f, (float)m_height - 170.0f);
    const float outerX = cx - outerW * 0.5f;
    const float outerY = 132.0f;
    const float gap = 18.0f;
    const float infoW = 280.0f;
    const float formX = outerX + 26.0f;
    const float formTop = outerY + 28.0f;
    const float formW = outerW - infoW - gap - 52.0f;
    const float infoX = formX + formW + gap;
    const float infoY = outerY + 28.0f;
    const float infoH = outerH - 56.0f;

    // Frame: shadow, fill, double border, animated accent rails.
    renderer.DrawRect(outerX + 6.0f, outerY + 8.0f, outerW, outerH, { 0.0f, 0.0f, 0.0f, 0.35f });
    renderer.DrawRect(outerX, outerY, outerW, outerH, col::kSettingsFrame);
    renderer.DrawRect(outerX, outerY, outerW, 3.0f, col::kSettingsFrameEdge);
    renderer.DrawRect(outerX, outerY + outerH - 3.0f, outerW, 3.0f, col::kSettingsFrameEdge);
    renderer.DrawRect(outerX, outerY, 3.0f, outerH, col::kSettingsFrameEdge);
    renderer.DrawRect(outerX + outerW - 3.0f, outerY, 3.0f, outerH, col::kSettingsFrameEdge);
    renderer.DrawRect(outerX + 10.0f, outerY + 10.0f, outerW - 20.0f, outerH - 20.0f, col::kSettingsFrameInner);
    // Corner brackets.
    const auto corner = [&](float x, float y, float sx, float sy) {
        const Color c = col::kSettingsAccent;
        renderer.DrawRect(x, y, 26.0f * sx, 2.0f * sy, c);
        renderer.DrawRect(x, y, 2.0f * sx, 26.0f * sy, c);
    };
    corner(outerX + 10.0f, outerY + 10.0f, 1.0f, 1.0f);
    corner(outerX + outerW - 10.0f, outerY + 10.0f, -1.0f, 1.0f);
    corner(outerX + 10.0f, outerY + outerH - 10.0f, 1.0f, -1.0f);
    corner(outerX + outerW - 10.0f, outerY + outerH - 10.0f, -1.0f, -1.0f);
    // Animated scan accent.
    const float pulse = 0.5f + 0.5f * std::sin(m_sceneTime * 1.8f);
    const float scanX = outerX + 24.0f + pulse * (outerW - 180.0f);
    renderer.DrawRect(outerX + 24.0f, outerY + 18.0f, outerW - 48.0f, 1.0f, { 0.85f, 0.62f, 0.26f, 0.20f });
    renderer.DrawRect(scanX, outerY + 16.0f, 120.0f, 4.0f, { 1.0f, 0.82f, 0.38f, 0.18f + 0.18f * pulse });
    renderer.DrawRect(scanX + 18.0f, outerY + 16.0f, 44.0f, 4.0f, { 1.0f, 0.90f, 0.62f, 0.35f });

    // Right status card.
    renderer.DrawRect(infoX, infoY, infoW, infoH, col::kSettingsCard);
    renderer.DrawRect(infoX, infoY, infoW, 2.0f, col::kSettingsAccentDim);
    renderer.DrawRect(infoX, infoY + infoH - 2.0f, infoW, 2.0f, col::kSettingsAccentDim);
    renderer.DrawRect(infoX, infoY, 2.0f, infoH, col::kSettingsAccentDim);
    renderer.DrawRect(infoX + infoW - 2.0f, infoY, 2.0f, infoH, col::kSettingsAccentDim);
    DrawTextAt(renderer, txt::kCurrentSetup, infoX + 18.0f, infoY + 16.0f, 16, col::kSettingsAccent);
    renderer.DrawRect(infoX + 18.0f, infoY + 40.0f, infoW - 36.0f, 1.0f, { 0.85f, 0.62f, 0.26f, 0.35f });

    auto infoRow = [&](float rowY, const char* label, const char* value, const Color& valueColor) {
        DrawTextAt(renderer, label, infoX + 18.0f, rowY, 14, col::kUiTextDim);
        DrawTextAt(renderer, value, infoX + 18.0f, rowY + 18.0f, 20, valueColor);
    };
    const int diffIdx = (std::max)(0, (std::min)((int)m_difficulty, 2));
    const char* diff = game::kDifficultyLabels[diffIdx];
    const char* mouseMode = m_relativeMouse ? game::kMouseModeLabels[0] : game::kMouseModeLabels[1];
    const char* vib = (m_vibrationLevel >= 0 && m_vibrationLevel < game::kVibrationLevelCount)
        ? game::kVibrationLabels[m_vibrationLevel] : game::kVibrationLabels[0];
    char sensBuf[48];
    std::snprintf(sensBuf, sizeof(sensBuf), "MOUSE %.2f  STICK %.2f", m_mouseSensitivity, m_gamepadSensitivity);
    const int fxIdx = Clamp((int)m_postFx, 0, txt::kPostFxLabelCount - 1);
    infoRow(infoY + 58.0f,  "DIFFICULTY", diff, col::kSettingsValue);
    infoRow(infoY + 108.0f, "MOUSE MODE", mouseMode, col::kSettingsValue);
    infoRow(infoY + 158.0f, "VIBRATION", vib, col::kSettingsValue);
    infoRow(infoY + 208.0f, "DISPLAY", (m_vsync ? "VSYNC ON" : "VSYNC OFF"), col::kSettingsValue);
    infoRow(infoY + 258.0f, txt::kPostFxLabel, txt::kPostFxLabels[fxIdx], col::kSettingsAccent);
    DrawTextAt(renderer, (m_lowLatency ? "LOW LATENCY ON" : "LOW LATENCY OFF"),
               infoX + 18.0f, infoY + 300.0f, 16, m_lowLatency ? col::kVictoryBest : col::kUiTextDim);
    DrawTextAt(renderer, (m_showHud ? "HUD ON" : "HUD OFF"),
               infoX + 18.0f, infoY + 322.0f, 16, m_showHud ? col::kVictoryBest : col::kUiTextDim);
    DrawTextAt(renderer, sensBuf, infoX + 18.0f, infoY + 348.0f, 13, col::kUiTextDim);

    // Decorative meter for mouse sensitivity.
    const float meterX = infoX + 18.0f;
    const float meterY = infoY + 372.0f;
    const float meterW = infoW - 36.0f;
    renderer.DrawRect(meterX, meterY, meterW, 8.0f, { 0.10f, 0.12f, 0.15f, 1.0f });
    const float sensT = Clamp((m_mouseSensitivity - game::ConfigLimit::kMouseSensitivityMin) /
        (game::ConfigLimit::kMouseSensitivityMax - game::ConfigLimit::kMouseSensitivityMin), 0.0f, 1.0f);
    renderer.DrawRect(meterX, meterY, meterW * sensT, 8.0f, col::kSettingsAccent);
    renderer.DrawRect(meterX, meterY + 14.0f, meterW, 1.0f, { 0.85f, 0.62f, 0.26f, 0.22f });
    DrawTextAt(renderer, "MOUSE SENSITIVITY", meterX, meterY + 20.0f, 12, col::kUiTextDim);

    // Form area.
    m_ui->BeginColumn(formX, formTop, formW);
    m_ui->BeginFrame(MakeNavState());

    // One description per widget, pushed in creation order, so the hint under
    // the list always matches the focused/hovered widget.
    const char* descriptions[24] = {};
    int descCount = 0;
    auto addDesc = [&](const char* d) { if (descCount < 24) descriptions[descCount++] = d; };

    DrawTextAt(renderer, txt::kCategoryLabel, formX, formTop - 2.0f, 13, col::kSettingsAccent);
    addDesc(txt::kTabDescriptions[(m_settingsTab >= 0 && m_settingsTab < 3) ? m_settingsTab : 0]);
    m_ui->Tabs(game::kSettingsTabs, (int)(sizeof(game::kSettingsTabs) / sizeof(game::kSettingsTabs[0])),
               m_settingsTab);
    renderer.DrawRect(formX, formTop + 38.0f, formW, 1.0f, { 0.90f, 0.68f, 0.30f, 0.25f });
    m_ui->BeginColumn(formX, formTop + lay::kFormTabsToContent, formW);

    namespace lim = game::ConfigLimit;
    if (m_settingsTab == 0) {
        if (m_ui->Checkbox(txt::kHudLabel, m_showHud)) RequestConfigSave();
        addDesc(txt::kHudHint);
        if (m_ui->Checkbox(txt::kVSyncLabel, m_vsync)) {
            m_engine->SetVSync(m_vsync);
            RequestConfigSave();
        }
        addDesc(txt::kVSyncHint);
        if (m_ui->Checkbox(txt::kLowLatencyLabel, m_lowLatency)) {
            m_engine->SetLowLatency(m_lowLatency);
            RequestConfigSave();
        }
        addDesc(txt::kLowLatencyHint);
        int postFx = (int)m_postFx;
        if (m_ui->Option(txt::kPostFxLabel, postFx, txt::kPostFxLabels, txt::kPostFxLabelCount)) {
            m_postFx = (PostFx)Clamp(postFx, 0, txt::kPostFxLabelCount - 1);
            m_engine->SetPostProcessPreset(game::ToRendererPreset(m_postFx));
            RequestConfigSave();
        }
        addDesc(txt::kPostFxHint);
        int difficulty = (int)m_difficulty;
        if (m_ui->Option(txt::kDifficultyLabel, difficulty, game::kDifficultyLabels,
                         (int)(sizeof(game::kDifficultyLabels) / sizeof(game::kDifficultyLabels[0])))) {
            m_difficulty = (Difficulty)difficulty;
            RequestConfigSave();
        }
        addDesc(txt::kDifficultyHint);
    } else if (m_settingsTab == 1) {
        if (m_ui->SliderFloat(txt::kMouseSensLabel, m_mouseSensitivity,
                              lim::kMouseSensitivityMin, lim::kMouseSensitivityMax)) {
            ApplyInputSettings(input);
            RequestConfigSave();
        }
        addDesc(txt::kMouseSensHint);
        if (m_ui->Checkbox(txt::kInvertMouseLabel, m_invertMouseY)) {
            ApplyInputSettings(input);
            RequestConfigSave();
        }
        addDesc(txt::kInvertMouseHint);
        int mouseMode = m_relativeMouse ? 0 : 1; // LOCKED=0, CURSOR=1 (matches labels)
        if (m_ui->Option(txt::kMouseModeLabel, mouseMode, game::kMouseModeLabels,
                         (int)(sizeof(game::kMouseModeLabels) / sizeof(game::kMouseModeLabels[0])))) {
            SetRelativeMouseMode(input, mouseMode == 0);
            RequestConfigSave();
        }
        addDesc(txt::kMouseModeHint);
    } else {
        if (m_ui->SliderFloat(txt::kDeadZoneLabel, m_gamepadDeadZone,
                              lim::kDeadZoneMin, lim::kDeadZoneMax)) {
            ApplyInputSettings(input);
            RequestConfigSave();
        }
        addDesc(txt::kDeadZoneHint);
        if (m_ui->SliderFloat(txt::kStickSensLabel, m_gamepadSensitivity,
                              lim::kStickSensitivityMin, lim::kStickSensitivityMax)) {
            ApplyInputSettings(input);
            RequestConfigSave();
        }
        addDesc(txt::kStickSensHint);
        if (m_ui->Checkbox(txt::kInvertStickLabel, m_invertGamepadY)) {
            ApplyInputSettings(input);
            RequestConfigSave();
        }
        addDesc(txt::kInvertStickHint);
        if (m_ui->Option(txt::kVibrationLabel, m_vibrationLevel, game::kVibrationLabels,
                         game::kVibrationLevelCount)) {
            if (m_vibrationLevel == 0) StopVibration(input);
            RequestConfigSave();
        }
        addDesc(txt::kVibrationHint);
    }

    m_ui->BeginRow(formX, outerY + outerH - 72.0f, formW, 2);
    if (m_ui->Button(txt::kResetDefaults)) {
        ResetSettings(input);
    }
    addDesc(txt::kResetDefaultsHint);
    if (m_ui->Button(txt::kBack)) m_screen = Screen::Menu;
    addDesc(txt::kBackHint);
    m_ui->EndFrame();

    const int focus = m_ui->FocusedIndex();
    const char* hint = (focus >= 0 && focus < descCount) ? descriptions[focus] : "";
    // Hint strip.
    renderer.DrawRect(outerX + 18.0f, outerY + outerH - 34.0f, outerW - infoW - 56.0f, 1.0f,
                      { 0.85f, 0.62f, 0.26f, 0.18f });
    m_ui->DrawText(hint, formX, outerY + outerH - 24.0f, col::kSettingsHint);
    m_ui->DrawText(txt::kSettingsHint, outerX + 24.0f, (float)m_height - 34.0f, col::kHintTextDim);

    if (m_navCancel) m_screen = Screen::Menu;
}

void HuntersAndDucks::RenderControls(Renderer& renderer) {
    EnsureUi(renderer);
    if (!m_ui || !m_engine) return;
    Input& input = m_engine->GetInput();
    const float cx = m_width * 0.5f;

    renderer.DrawRect(0.0f, 0.0f, (float)m_width, (float)m_height, col::kOverlayDim);
    DrawGlowText(renderer, txt::kControls, cx, lay::kScreenTitleY, lay::kScreenTitleSize, col::kTitleGold);

    if (m_capturingRebind) {
        const float w = lay::kRebindPanelWidth;
        const float h = lay::kRebindPanelHeight;
        m_ui->Panel(cx - w * 0.5f, m_height * 0.5f - h * 0.5f, w, h);
        DrawCenteredUiText(txt::kRebindPrompt1, cx, m_height * 0.5f + lay::kRebindLine1OffsetY,
                           { 1.0f, 1.0f, 1.0f, 1.0f });
        DrawCenteredUiText(txt::kRebindPrompt2, cx, m_height * 0.5f + lay::kRebindLine2OffsetY,
                           col::kStatsText);
        return;
    }

    const float panelW = (std::min)(lay::kFormPanelWidth, (float)m_width - lay::kFormPanelSideMargin);
    const float x = cx - panelW * 0.5f;
    const float top = lay::kFormPanelTop;
    const float frameTop = top - lay::kFormPanelFramePadY;
    m_ui->Panel(x - lay::kFormPanelFramePadX, frameTop,
                panelW + lay::kFormPanelFramePadX * 2.0f,
                (float)m_height - lay::kFormPanelBottomMargin - frameTop);
    m_ui->BeginColumn(x, top, panelW);
    m_ui->BeginFrame(MakeNavState());

    const auto* play = input.GetContext("gameplay");
    for (int i = 0; i < game::Bindings::kControlRowCount; ++i) {
        const auto& row = game::Bindings::kControlRows[i];
        const char* label = txt::kNoBinding;
        if (play) {
            const auto& bs = play->GetBindings(game::Aid(row.action));
            if (!bs.empty()) label = game::BindingLabel(bs[0]);
        }
        char caption[96];
        std::snprintf(caption, sizeof(caption), "%s   %s", row.label, label);
        if (m_ui->Button(caption)) {
            m_rebindAction = game::Aid(row.action);
            m_capturingRebind = true;
            input.ClearEvents(); // don't capture the activating press itself
        }
    }
    if (m_ui->Button(txt::kResetKeys)) {
        game::SetupBindings(input);
        ApplyInputSettings(input);
        input.SaveBindings(game::Files::kBindings);
    }
    if (m_ui->Button(txt::kBack)) m_screen = Screen::Menu;
    m_ui->EndFrame();

    m_ui->DrawText(txt::kControlsHint, x, (float)m_height - lay::kFormHintFromBottom,
                   col::kSettingsHint);
    m_ui->DrawText(txt::kBindingsSavedHint, x, (float)m_height - lay::kFormFooterFromBottom,
                   col::kHintTextDim);

    if (m_navCancel) m_screen = Screen::Menu;
}

void HuntersAndDucks::RenderPause(Renderer& renderer) {
    EnsureUi(renderer);
    if (!m_ui) return;
    const float cx = m_width * 0.5f;
    const float cy = m_height * 0.5f;

    renderer.DrawRect(0.0f, 0.0f, (float)m_width, (float)m_height, col::kPauseDim);

    m_ui->Panel(cx - lay::kPausePanelWidth * 0.5f, cy - lay::kPausePanelHeight * 0.5f,
                lay::kPausePanelWidth, lay::kPausePanelHeight);
    DrawGlowText(renderer, txt::kPaused, cx, cy + lay::kPauseTitleOffsetY, 5.0f, col::kTitleGold);

    char stats[96];
    std::snprintf(stats, sizeof(stats), txt::kPauseStatsFmt, m_score, m_wave, m_highScore);
    DrawCenteredUiText(stats, cx, cy + lay::kPauseStatsOffsetY, col::kStatsText);

    m_ui->BeginColumn(cx - lay::kPauseColumnWidth * 0.5f, cy + lay::kPauseColumnOffsetY,
                      lay::kPauseColumnWidth);
    m_ui->BeginFrame(MakeNavState());
    if (m_ui->Button(txt::kResume, ui::Align::Center)) m_screen = Screen::Playing;
    if (m_ui->Button(txt::kRestart, ui::Align::Center)) {
        Reset();
        m_screen = Screen::Playing;
    }
    if (m_ui->Button(txt::kQuitToMenu, ui::Align::Center)) m_screen = Screen::Menu;
    m_ui->EndFrame();
}

void HuntersAndDucks::RenderEndScreen(Renderer& renderer, const char* title, float titleSize,
                                      const Color& titleColor, const Color& scoreColor,
                                      const Color& bestColor, const char* status,
                                      const char* actionLabel) {
    EnsureUi(renderer);
    if (!m_ui || !m_engine) return;
    Input& input = m_engine->GetInput();
    const float cx = m_width * 0.5f;
    const float cy = m_height * 0.5f;

    renderer.DrawRect(0.0f, 0.0f, (float)m_width, (float)m_height, col::kPauseDim);

    m_ui->BeginModal(lay::kEndPanelWidth, lay::kEndPanelHeight);
    ui::NavState nav = MakeNavState();
    nav.accept = nav.accept && m_endScreenTimer <= 0.0f;
    m_ui->BeginFrame(nav);

    DrawGlowText(renderer, title, cx, cy + lay::kEndTitleOffsetY, titleSize, titleColor);
    DrawCenteredUiText(status, cx, cy + lay::kEndStatusOffsetY, col::kSubtitle);
    char score[64];
    char best[64];
    std::snprintf(score, sizeof(score), txt::kScoreLineFmt, m_score);
    std::snprintf(best, sizeof(best), txt::kBestLineFmt, m_highScore);
    DrawCenteredUiText(score, cx, cy + lay::kEndScoreOffsetY, scoreColor);
    DrawCenteredUiText(best, cx, cy + lay::kEndBestOffsetY, bestColor);

    m_ui->Spacing(lay::kEndButtonsSpacing); // leave room for the title and stats
    if (m_ui->Button(actionLabel, ui::Align::Center)) {
        StopVibration(input);
        Reset();
        m_screen = Screen::Playing;
    }
    if (m_ui->Button(txt::kMainMenuButton, ui::Align::Center)) {
        StopVibration(input);
        m_screen = Screen::Menu;
    }
    m_ui->EndFrame();
    m_ui->EndModal();
}

void HuntersAndDucks::RenderGameOver(Renderer& renderer) {
    char status[96];
    std::snprintf(status, sizeof(status), txt::kFailedStatus, m_wave, m_waveBagged, m_quota);
    RenderEndScreen(renderer, txt::kGameOver, 6.5f, col::kDefeatTitle,
                    col::kDefeatScore, col::kDefeatBest, status, txt::kRetry);
}

void HuntersAndDucks::RenderVictory(Renderer& renderer) {
    char status[96];
    std::snprintf(status, sizeof(status), txt::kVictoryStatus, rul::kMaxWaves, m_score);
    RenderEndScreen(renderer, txt::kVictory, 7.0f, col::kVictoryTitle,
                    col::kVictoryScore, col::kVictoryBest, status, txt::kPlayAgain);
}

void HuntersAndDucks::Render(Renderer& renderer) {
    EnsureUi(renderer);
    BuildSceneMeshes(renderer);

    // 3D world first (Begin3D clears depth). End3D restores the 2D pipeline.
    m_profiler.Begin(m_profRender);
    renderer.BeginFrame(col::kSky);

    m_profiler.Begin(m_profScene3D);
    RenderScene3D(renderer);
    m_profiler.End(m_profScene3D);

    // 2D overlays on top of the 3D frame.
    m_profiler.Begin(m_profUI);
    switch (m_screen) {
    case Screen::Splash:   RenderSplash(renderer);   break;
    case Screen::Menu:     RenderMenu(renderer);     break;
    case Screen::Settings: RenderSettings(renderer); break;
    case Screen::Controls: RenderControls(renderer); break;
    case Screen::Playing:
        RenderHUD(renderer);
        RenderWaveBanner(renderer);
        RenderScorePopups(renderer);
        RenderCrosshair(renderer);
        RenderHitMarker(renderer);
        break;
    case Screen::Paused:
        RenderHUD(renderer);
        RenderCrosshair(renderer);
        RenderPause(renderer);
        break;
    case Screen::GameOver:
        RenderHUD(renderer);
        RenderScorePopups(renderer);
        RenderGameOver(renderer);
        break;
    case Screen::Victory:
        RenderHUD(renderer);
        RenderScorePopups(renderer);
        RenderVictory(renderer);
        break;
    }
    m_profiler.End(m_profUI);

    RenderProfiler(renderer);
    renderer.EndFrame();
    m_profiler.End(m_profRender);
}

