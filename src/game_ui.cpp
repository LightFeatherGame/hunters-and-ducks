// Presentation: golden-hour field-club interface, HUD, overlays and text.
// Palette, anchors and user-visible copy live in include/game_config.h.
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

Color Alpha(const Color& c, float a) { return { c.r, c.g, c.b, a }; }
Color Mix(const Color& a, const Color& b, float t) {
    return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
             a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t };
}

void DrawRectLine(Renderer& renderer, float x0, float y0, float x1, float y1,
                  float thickness, const Color& color) {
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0.001f) {
        renderer.DrawRectCentered(x0, y0, thickness, thickness, color);
        return;
    }
    if (std::fabs(dx) <= 0.5f) {
        renderer.DrawRect(x0 - thickness * 0.5f, (std::min)(y0, y1), thickness,
                          std::fabs(dy), color);
        return;
    }
    if (std::fabs(dy) <= 0.5f) {
        renderer.DrawRect((std::min)(x0, x1), y0 - thickness * 0.5f,
                          std::fabs(dx), thickness, color);
        return;
    }
    const int steps = (std::max)(2, (int)std::ceil(len / (thickness * 0.5f)));
    for (int i = 0; i <= steps; ++i) {
        const float t = (float)i / (float)steps;
        renderer.DrawRectCentered(x0 + dx * t, y0 + dy * t, thickness, thickness, color);
    }
}

void DrawHorizontalFade(Renderer& renderer, float x, float y, float width, float height,
                        const Color& left, const Color& right, int steps = 24) {
    if (steps < 1) steps = 1;
    const float sw = width / (float)steps;
    for (int i = 0; i < steps; ++i) {
        const float t = ((float)i + 0.5f) / (float)steps;
        renderer.DrawRect(x + sw * (float)i, y, sw + 0.6f, height, Mix(left, right, t));
    }
}

void DrawVerticalFade(Renderer& renderer, float x, float y, float width, float height,
                      const Color& top, const Color& bottom, int steps = 18) {
    if (steps < 1) steps = 1;
    const float sh = height / (float)steps;
    for (int i = 0; i < steps; ++i) {
        const float t = ((float)i + 0.5f) / (float)steps;
        renderer.DrawRect(x, y + sh * (float)i, width, sh + 0.6f, Mix(top, bottom, t));
    }
}

void DrawGlassCard(Renderer& renderer, float x, float y, float width, float height,
                   const Color& fill, const Color& edge) {
    renderer.DrawRect(x + 7.0f, y + 9.0f, width, height, { 0.0f, 0.0f, 0.0f, 0.30f });
    renderer.DrawRect(x - 3.0f, y - 3.0f, width + 6.0f, height + 6.0f, Alpha(edge, 0.16f));
    renderer.DrawRect(x, y, width, height, fill);
    renderer.DrawRect(x, y, width, 2.0f, edge);
    renderer.DrawRect(x, y + height - 2.0f, width, 2.0f, Alpha(edge, 0.72f));
    renderer.DrawRect(x, y, 2.0f, height, Alpha(edge, 0.72f));
    renderer.DrawRect(x + width - 2.0f, y, 2.0f, height, Alpha(edge, 0.72f));
    const Color corner = col::kTitleGold;
    const float arm = 19.0f;
    renderer.DrawRect(x, y, arm, 3.0f, corner);
    renderer.DrawRect(x, y, 3.0f, arm, corner);
    renderer.DrawRect(x + width - arm, y, arm, 3.0f, corner);
    renderer.DrawRect(x + width - 3.0f, y, 3.0f, arm, corner);
    renderer.DrawRect(x, y + height - 3.0f, arm, 3.0f, corner);
    renderer.DrawRect(x, y + height - arm, 3.0f, arm, corner);
    renderer.DrawRect(x + width - arm, y + height - 3.0f, arm, 3.0f, corner);
    renderer.DrawRect(x + width - 3.0f, y + height - arm, 3.0f, arm, corner);
}

void DrawPill(Renderer& renderer, float x, float y, float width, float height,
              const Color& fill, const Color& edge) {
    renderer.DrawRect(x, y + 2.0f, width, height - 2.0f, fill);
    renderer.DrawRect(x + 3.0f, y, width - 6.0f, height, fill);
    renderer.DrawRect(x + 3.0f, y, width - 6.0f, 1.0f, edge);
    renderer.DrawRect(x + 3.0f, y + height - 1.0f, width - 6.0f, 1.0f, Alpha(edge, 0.55f));
    renderer.DrawRect(x, y + 3.0f, 2.0f, height - 6.0f, Alpha(edge, 0.75f));
    renderer.DrawRect(x + width - 2.0f, y + 3.0f, 2.0f, height - 6.0f, Alpha(edge, 0.75f));
}

} // namespace

lightfeather::ui::NavState HuntersAndDucks::MakeNavState() const {
    return lightfeather::ui::NavState{ m_navUp, m_navDown, m_navLeft, m_navRight,
                                       m_navAccept, m_navCancel };
}

void HuntersAndDucks::DrawCenteredUiText(const char* text, float cx, float y, const Color& color) {
    if (!m_ui || !text) return;
    m_ui->DrawText(text, cx - m_ui->TextWidth(text) * 0.5f, y, color);
}

lightfeather::ui::Font& HuntersAndDucks::FontForHeight(int pixelHeight) {
    pixelHeight = (std::max)(lay::kFontMinHeight, (std::min)(pixelHeight, lay::kFontMaxHeight));
    auto it = m_fonts.find(pixelHeight);
    if (it == m_fonts.end()) {
        it = m_fonts.emplace(pixelHeight, std::make_unique<ui::Font>(pixelHeight)).first;
    }
    return *it->second;
}

lightfeather::ui::Font& HuntersAndDucks::DisplayFontForHeight(int pixelHeight) {
    pixelHeight = (std::max)(lay::kFontMinHeight, (std::min)(pixelHeight, lay::kFontMaxHeight + 12));
    auto it = m_displayFonts.find(pixelHeight);
    if (it == m_displayFonts.end()) {
        it = m_displayFonts.emplace(pixelHeight,
            std::make_unique<ui::Font>(pixelHeight, ui::kDefaultFontStrokeWidth, true)).first;
    }
    return *it->second;
}

void HuntersAndDucks::DrawTextAt(Renderer& renderer, const char* text, float x, float y,
                                 int pixelHeight, const Color& color) {
    if (!text || !*text) return;
    if (!m_canvas) m_canvas = std::make_unique<ui::RendererCanvas>(renderer);
    FontForHeight(pixelHeight).Draw(*m_canvas, text, x, y, color);
}

void HuntersAndDucks::DrawDisplayText(Renderer& renderer, const char* text, float x, float y,
                                      int pixelHeight, const Color& color) {
    if (!text || !*text) return;
    if (!m_canvas) m_canvas = std::make_unique<ui::RendererCanvas>(renderer);
    DisplayFontForHeight(pixelHeight).Draw(*m_canvas, text, x, y, color);
}

void HuntersAndDucks::DrawArtTexture(Renderer& renderer, Renderer::TextureId texture,
                                     float x, float y, float w, float h,
                                     const Color& tint) const {
    if (texture == Renderer::InvalidTexture) return;
    renderer.DrawTexturedRect(x, y, w, h, 0.0f, 0.0f, 1.0f, 1.0f, tint, texture);
}

void HuntersAndDucks::DrawBigText(Renderer& renderer, const char* text, float cx, float cy,
                                  float blockSize, const Color& color) {
    if (!text || !*text) return;
    if (!m_canvas) m_canvas = std::make_unique<ui::RendererCanvas>(renderer);
    // Kept as the display-text entry point for legacy layout constants.
    auto& font = DisplayFontForHeight((int)std::lround(blockSize * lay::kBlockToPixelRatio));
    const float width = font.Measure(text);
    font.Draw(*m_canvas, text, cx - width * 0.5f, cy - font.LineHeight() * 0.5f, color);
}

void HuntersAndDucks::DrawNumber(Renderer& renderer, int value, float x, float y,
                                 int pixelHeight, const Color& color) {
    if (value < 0) value = 0;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d", value);
    DrawDisplayText(renderer, buf, x, y, pixelHeight, color);
}

void HuntersAndDucks::DrawGlowText(Renderer& renderer, const char* text, float cx, float cy,
                                   float blockSize, const Color& color) {
    Color glow = color;
    glow.a = lay::kGlowAlpha * 1.35f;
    static constexpr float kOffsets[4][2] = { { -2.0f, 0.0f }, { 2.0f, 0.0f },
                                              { 0.0f, -2.0f }, { 0.0f, 2.0f } };
    for (const auto& o : kOffsets) {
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
    const float pulse = Clamp(m_fireCooldown / rul::kFireCooldown, 0.0f, 1.0f);
    const float radius = 20.0f + pulse * 8.0f;
    const Color line = col::kCrosshair;
    const Color edge = col::kCrosshairEdge;
    // Four fine arcs leave the duck silhouettes unobstructed.
    constexpr int kSegments = 4;
    for (int arc = 0; arc < kSegments; ++arc) {
        const float center = 0.25f * 6.2831853f + (float)arc * 1.5707963f;
        constexpr int kSteps = 7;
        for (int i = 0; i < kSteps; ++i) {
            const float a0 = center - 0.32f + 0.64f * (float)i / (float)kSteps;
            const float a1 = center - 0.32f + 0.64f * (float)(i + 1) / (float)kSteps;
            DrawRectLine(renderer, cx + std::cos(a0) * radius, cy + std::sin(a0) * radius,
                         cx + std::cos(a1) * radius, cy + std::sin(a1) * radius, 2.4f, edge);
            DrawRectLine(renderer, cx + std::cos(a0) * radius, cy + std::sin(a0) * radius,
                         cx + std::cos(a1) * radius, cy + std::sin(a1) * radius, 1.3f, line);
        }
    }
    // Cardinal ticks and a tiny ivory centre pin.
    const float inner = radius - 7.0f;
    const float outer = radius + 6.0f;
    for (int i = 0; i < 4; ++i) {
        const float a = (float)i * 1.5707963f;
        const float dx = std::cos(a), dy = std::sin(a);
        DrawRectLine(renderer, cx + dx * inner, cy + dy * inner,
                     cx + dx * outer, cy + dy * outer, 3.0f, edge);
        DrawRectLine(renderer, cx + dx * inner, cy + dy * inner,
                     cx + dx * outer, cy + dy * outer, 1.5f, line);
    }
    renderer.DrawRectCentered(cx, cy, 6.0f, 6.0f, edge);
    renderer.DrawRectCentered(cx, cy, 3.2f, 3.2f, col::kTitleGold);
}

void HuntersAndDucks::RenderHitMarker(Renderer& renderer) {
    if (m_hitMarkerTimer <= 0.0f) return;
    const float cx = m_width * 0.5f;
    const float cy = m_height * 0.5f;
    const float t = Clamp(m_hitMarkerTimer / rul::kHitMarkerSeconds, 0.0f, 1.0f);
    const float s = lay::kHitMarkerSize + (1.0f - t) * 7.0f;
    const float inner = 7.0f;
    Color c = col::kHitMarker;
    c.a = t;
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sy = -1; sy <= 1; sy += 2) {
            DrawRectLine(renderer, cx + sx * s, cy + sy * s,
                         cx + sx * inner, cy + sy * inner, 3.0f, c);
        }
    }
}

void HuntersAndDucks::RenderHUD(Renderer& renderer) {
    if (!m_showHud) return;
    if (!m_canvas) m_canvas = std::make_unique<ui::RendererCanvas>(renderer);

    // Soft edge shade keeps ivory type readable over bright sky and water.
    DrawVerticalFade(renderer, 0.0f, 0.0f, (float)m_width, 118.0f,
                     { 0.008f, 0.025f, 0.030f, 0.76f },
                     { 0.008f, 0.025f, 0.030f, 0.0f }, 12);

    const float scale = Clamp((float)m_height / 720.0f, 0.82f, 1.18f);
    const float pad = 18.0f * scale;
    const float moduleH = 66.0f * scale;

    auto module = [&](float x, float y, float w, float h) {
        renderer.DrawRect(x + 3.0f, y + 4.0f, w, h, { 0.0f, 0.0f, 0.0f, 0.25f });
        renderer.DrawRect(x, y, w, h, Alpha(col::kHudBar, 0.84f));
        renderer.DrawRect(x, y, w, 2.0f, Alpha(col::kTitleGold, 0.82f));
        renderer.DrawRect(x, y, 2.0f, h, Alpha(col::kTitleGold, 0.34f));
        renderer.DrawRect(x + w - 2.0f, y, 2.0f, h, Alpha(col::kTitleGold, 0.34f));
        DrawArtTexture(renderer, m_texPaper, x + 2.0f, y + 2.0f, w - 4.0f, h - 4.0f,
                       { 1.0f, 1.0f, 1.0f, 0.45f });
    };

    // Score module.
    const float scoreW = 218.0f * scale;
    module(pad, pad, scoreW, moduleH);
    renderer.DrawRect(pad + 13.0f * scale, pad + 13.0f * scale, 3.0f, moduleH - 26.0f * scale,
                      col::kTitleGold);
    DrawTextAt(renderer, txt::kScoreLabel, pad + 27.0f * scale, pad + 9.0f * scale,
               12, col::kHudDim);
    DrawNumber(renderer, m_score, pad + 26.0f * scale, pad + 21.0f * scale,
               35, col::kHudAccent);

    // Wave and bag modules.
    const float waveX = pad + scoreW + 12.0f * scale;
    const float smallW = 132.0f * scale;
    module(waveX, pad, smallW, moduleH);
    DrawTextAt(renderer, txt::kWaveLabel, waveX + 14.0f * scale, pad + 9.0f * scale,
               12, col::kHudDim);
    char waveBuf[32];
    std::snprintf(waveBuf, sizeof(waveBuf), txt::kWaveCounterFmt, m_wave, rul::kMaxWaves);
    DrawTextAt(renderer, waveBuf, waveX + 14.0f * scale, pad + 26.0f * scale,
               23, col::kHudText);

    const float bagX = waveX + smallW + 12.0f * scale;
    const float bagW = 176.0f * scale;
    module(bagX, pad, bagW, moduleH);
    DrawTextAt(renderer, txt::kBagLabel, bagX + 14.0f * scale, pad + 9.0f * scale,
               12, col::kHudDim);
    char bagBuf[32];
    std::snprintf(bagBuf, sizeof(bagBuf), txt::kBagCounterFmt, m_waveBagged, m_quota);
    const Color bagColor = (m_waveBagged >= m_quota) ? col::kVictoryBest : col::kHudText;
    DrawTextAt(renderer, bagBuf, bagX + 14.0f * scale, pad + 26.0f * scale, 23, bagColor);
    // Quota progress rail across the lower edge of the bag module.
    const float quotaT = (m_quota > 0) ? Clamp((float)m_waveBagged / (float)m_quota, 0.0f, 1.0f) : 0.0f;
    renderer.DrawRect(bagX + 14.0f * scale, pad + moduleH - 9.0f * scale,
                      (bagW - 28.0f * scale), 3.0f, { 0.20f, 0.27f, 0.26f, 0.8f });
    renderer.DrawRect(bagX + 14.0f * scale, pad + moduleH - 9.0f * scale,
                      (bagW - 28.0f * scale) * quotaT, 3.0f,
                      (quotaT >= 1.0f) ? col::kVictoryBest : col::kTitleGold);

    // Shells module at the right edge.
    const float shellsW = 154.0f * scale;
    const float shellX = (float)m_width - pad - shellsW;
    module(shellX, pad, shellsW, moduleH);
    DrawTextAt(renderer, "SHELLS", shellX + 14.0f * scale, pad + 9.0f * scale,
               12, col::kHudDim);
    const float shellIconW = 23.0f * scale;
    const float shellIconH = 46.0f * scale;
    for (int i = 0; i < rul::kMaxShells; ++i) {
        const bool loaded = (i < m_shells);
        const float sx = shellX + 22.0f * scale + (float)(rul::kMaxShells - 1 - i) * 40.0f * scale;
        const float sy = pad + 17.0f * scale;
        const Color tint = loaded ? Color{ 1, 1, 1, 1 }
                                  : Color{ 0.25f, 0.31f, 0.30f, 0.65f };
        if (m_texShell != Renderer::InvalidTexture) {
            DrawArtTexture(renderer, m_texShell, sx, sy, shellIconW, shellIconH, tint);
        } else {
            renderer.DrawRect(sx, sy + 9.0f, shellIconW, shellIconH - 9.0f,
                              loaded ? col::kShellHull : col::kShellEmpty);
            renderer.DrawRect(sx, sy, shellIconW, 10.0f,
                              loaded ? col::kShellBrass : col::kShellEmpty);
        }
    }
    DrawNumber(renderer, m_shells, shellX + shellsW - 28.0f * scale, pad + 29.0f * scale,
               20, m_shells > 0 ? col::kTitleGold : col::kHudWarn);

    // Club record, tucked under the shell module.
    char bestBuf[64];
    std::snprintf(bestBuf, sizeof(bestBuf), "%s  %d", txt::kBestLabel, m_highScore);
    DrawTextAt(renderer, bestBuf, shellX + shellsW - 125.0f * scale,
               pad + moduleH + 8.0f * scale, 12, Alpha(col::kHudDim, 0.86f));

    if (m_reloading) {
        const float progress = Clamp(1.0f - m_reloadTimer / rul::kShellReloadTime, 0.0f, 1.0f);
        const float barW = 230.0f;
        const float barX = m_width * 0.5f - barW * 0.5f;
        const float barY = (float)m_height - 86.0f;
        DrawPill(renderer, barX - 18.0f, barY - 29.0f, barW + 36.0f, 45.0f,
                 { 0.015f, 0.04f, 0.04f, 0.78f }, Alpha(col::kTitleGold, 0.55f));
        auto& font = FontForHeight(12);
        const float tw = font.Measure(txt::kReloading);
        font.Draw(*m_canvas, txt::kReloading, m_width * 0.5f - tw * 0.5f, barY - 21.0f,
                  col::kHudWarn);
        renderer.DrawRect(barX, barY, barW, 4.0f, { 0.20f, 0.26f, 0.25f, 0.86f });
        renderer.DrawRect(barX, barY, barW * progress, 4.0f, col::kTitleGold);
    }

    if (m_screen == Screen::Playing && m_playHintTimer > 0.0f) {
        const float alpha = Clamp(m_playHintTimer / 1.0f, 0.0f, 1.0f);
        const char* hint = txt::kControlsPlayHint;
        auto& font = FontForHeight(12);
        const float tw = font.Measure(hint);
        const float hx = m_width * 0.5f - tw * 0.5f - 18.0f;
        const float hy = (float)m_height - 40.0f;
        DrawPill(renderer, hx, hy, tw + 36.0f, 28.0f,
                 { 0.015f, 0.04f, 0.04f, 0.66f * alpha },
                 Alpha(col::kTitleGold, 0.34f * alpha));
        DrawTextAt(renderer, hint, hx + 18.0f, hy + 6.0f, 12, Alpha(col::kHintText, alpha));
    }
}

void HuntersAndDucks::RenderWaveBanner(Renderer& renderer) {
    if (m_screen != Screen::Playing) return;
    if (!m_intermissionActive && m_waveIntroTimer <= 0.0f) return;
    if (!m_canvas) m_canvas = std::make_unique<ui::RendererCanvas>(renderer);
    const float cx = m_width * 0.5f;
    const float cy = m_height * 0.34f;
    char title[64];
    std::snprintf(title, sizeof(title), txt::kWaveBanner, m_wave);
    float alpha = 1.0f;
    if (m_waveIntroTimer > 0.0f && m_waveIntroTimer < 0.45f) {
        alpha = Clamp(m_waveIntroTimer / 0.45f, 0.0f, 1.0f);
    } else if (m_intermissionActive && m_intermissionTimer < 0.35f) {
        alpha = Clamp(m_intermissionTimer / 0.35f, 0.0f, 1.0f);
    }
    DrawHorizontalFade(renderer, cx - 330.0f, cy - 54.0f, 660.0f, 126.0f,
                       { 0.01f, 0.04f, 0.045f, 0.0f },
                       { 0.01f, 0.04f, 0.045f, 0.0f }, 2);
    renderer.DrawRect(cx - 290.0f, cy - 52.0f, 580.0f, 122.0f,
                      { 0.012f, 0.038f, 0.042f, 0.74f * alpha });
    renderer.DrawRect(cx - 290.0f, cy - 52.0f, 580.0f, 2.0f, Alpha(col::kTitleGold, 0.80f * alpha));
    renderer.DrawRect(cx - 290.0f, cy + 68.0f, 580.0f, 2.0f, Alpha(col::kTitleGold, 0.42f * alpha));
    Color titleCol = col::kTitleGold; titleCol.a = alpha;
    DrawGlowText(renderer, title, cx, cy - 9.0f, 7.2f, titleCol);
    char sub[96];
    std::snprintf(sub, sizeof(sub), txt::kWaveBannerQuota, m_quota, m_waveTotal);
    auto& font = FontForHeight(14);
    const float tw = font.Measure(sub);
    font.Draw(*m_canvas, sub, cx - tw * 0.5f, cy + 35.0f, Alpha(col::kSubtitle, alpha));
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
        auto& font = DisplayFontForHeight(25);
        const float tw = font.Measure(buf);
        const float px = screen.x - tw * 0.5f;
        const float py = screen.y - rise - font.LineHeight() * 0.5f;
        font.Draw(*m_canvas, buf, px + 1.5f, py + 2.0f, { 0.0f, 0.0f, 0.0f, 0.65f * alpha });
        font.Draw(*m_canvas, buf, px, py, c);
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
            "WAIT %5.2f  INPUT %5.2f  SIM %5.2f  RENDER %5.2f  PRESENT %5.2f ms",
            l.waitMs, l.inputMs, l.simMs, l.renderMs, l.presentMs);
        const auto& rs = renderer.Stats();
        std::snprintf(m_profilerLine3, sizeof(m_profilerLine3),
            "DRAWS dc=%u mesh=%u shadow=%u tris=%u grow=%u split=%u  QUALITY=%d  TEX=%d  MODELS=%d",
            rs.drawCalls, rs.meshDraws, rs.shadowDraws, rs.triangles,
            rs.capacityGrowths, rs.batchOverflows,
            (int)m_effectsQuality, m_artTexturesLoaded, m_modelsLoaded);
        m_profilerLine4[0] = '\0';
        char* out = m_profilerLine4;
        size_t cap = sizeof(m_profilerLine4), pos = 0;
        int n = std::snprintf(out, cap, "SECTIONS ms: ");
        pos = (n > 0) ? (size_t)n : 0u;
        for (size_t i = 0; i < m_profiler.SectionCount(); ++i) {
            const auto& sec = m_profiler.GetSection(i);
            if (!sec.used || !sec.name) continue;
            n = std::snprintf(out + pos, (pos < cap) ? (cap - pos) : 0,
                              "%s%s %.2f/%.2f", pos ? "  " : "", sec.name,
                              sec.stats.avgMs, sec.stats.maxMs);
            if (n <= 0) break;
            pos += (size_t)n;
            if (pos >= cap - 1) { pos = cap - 1; break; }
        }
        std::snprintf(m_profilerLine5, sizeof(m_profilerLine5),
            "WINDOW %llu frames (%.1fs)   frame budget %.1f ms",
            static_cast<unsigned long long>(s.frameCount), s.windowSeconds,
            s.frame.avgMs > 0.0f ? 1000.0f / s.frame.avgMs : 0.0f);
        m_profilerOverlayCounter = 10;
    }
    --m_profilerOverlayCounter;
    const float x = 12.0f, lineH = 17.0f, boxH = 101.0f;
    const float y = m_height - boxH - 10.0f;
    renderer.DrawRect(x - 6.0f, y - 6.0f, (std::min)(1040.0f, (float)m_width - 12.0f), boxH,
                      { 0.005f, 0.02f, 0.025f, 0.78f });
    m_ui->DrawText(m_profilerLine1, x, y,
        m_profiler.LastWasSpike() ? Color{1.0f,0.48f,0.28f,1.0f} : Color{0.76f,0.95f,0.76f,1.0f});
    m_ui->DrawText(m_profilerLine2, x, y + lineH, Color{0.86f, 0.89f, 0.82f, 1.0f});
    m_ui->DrawText(m_profilerLine3, x, y + lineH * 2.0f, Color{0.80f, 0.85f, 0.78f, 1.0f});
    m_ui->DrawText(m_profilerLine4, x, y + lineH * 3.0f, Color{0.97f, 0.84f, 0.55f, 1.0f});
    m_ui->DrawText(m_profilerLine5, x, y + lineH * 4.0f, Color{0.65f, 0.73f, 0.68f, 1.0f});
}

void HuntersAndDucks::RenderSplash(Renderer& renderer) {
    const float W = (float)m_width, H = (float)m_height, cx = W * 0.5f;
    renderer.DrawRect(0.0f, 0.0f, W, H, { 0.008f, 0.03f, 0.04f, 0.33f });
    DrawVerticalFade(renderer, 0.0f, 0.0f, W, H * 0.34f,
                     { 0.008f, 0.028f, 0.036f, 0.70f }, { 0.008f, 0.028f, 0.036f, 0.0f }, 20);
    DrawVerticalFade(renderer, 0.0f, H * 0.62f, W, H * 0.38f,
                     { 0.008f, 0.028f, 0.036f, 0.0f }, { 0.008f, 0.028f, 0.036f, 0.78f }, 20);
    DrawArtTexture(renderer, m_texVignette, 0.0f, 0.0f, W, H, { 1, 1, 1, 0.86f });

    const float scale = Clamp((std::min)(W / 1280.0f, H / 720.0f), 0.72f, 1.25f);
    const float emblem = 178.0f * scale;
    const float emblemY = H * 0.10f;
    DrawArtTexture(renderer, m_texEmblem, cx - emblem * 0.5f, emblemY - 12.0f * scale,
                   emblem, emblem, { 1, 1, 1, 1 });
    if (m_texEmblem == Renderer::InvalidTexture) {
        renderer.DrawRectCentered(cx, emblemY + emblem * 0.5f, emblem * 0.7f, emblem * 0.7f,
                                  Alpha(col::kTitleGold, 0.30f));
    }

    auto& titleFont = DisplayFontForHeight((int)(80.0f * scale));
    const char* title = "Hunters & Ducks";
    const float tw = titleFont.Measure(title);
    const float titleY = emblemY + emblem + 2.0f * scale;
    titleFont.Draw(*m_canvas, title, cx - tw * 0.5f + 2.0f, titleY + 3.0f,
                   { 0.0f, 0.0f, 0.0f, 0.56f });
    titleFont.Draw(*m_canvas, title, cx - tw * 0.5f, titleY, col::kTitleGold);

    auto& tagFont = FontForHeight(15);
    const float tagW = tagFont.Measure(txt::kTagline);
    renderer.DrawRect(cx - tagW * 0.5f - 76.0f, titleY + 112.0f * scale, 55.0f, 1.0f,
                      Alpha(col::kTitleGold, 0.65f));
    renderer.DrawRect(cx + tagW * 0.5f + 21.0f, titleY + 112.0f * scale, 55.0f, 1.0f,
                      Alpha(col::kTitleGold, 0.65f));
    tagFont.Draw(*m_canvas, txt::kTagline, cx - tagW * 0.5f, titleY + 102.0f * scale,
                 col::kSubtitle);

    const bool visible = std::fmod(m_blinkTimer, tmg::kSplashPromptBlinkPeriod) <
                         tmg::kSplashPromptVisiblePart;
    const float promptW = 310.0f * scale;
    const float promptY = H * 0.69f;
    const float glow = 0.5f + 0.5f * std::sin(m_blinkTimer * 3.2f);
    DrawPill(renderer, cx - promptW * 0.5f, promptY, promptW, 46.0f * scale,
             { 0.018f, 0.05f, 0.052f, 0.84f },
             Alpha(col::kTitleGold, visible ? 0.56f + 0.34f * glow : 0.22f));
    auto& promptFont = FontForHeight(14);
    const float pw = promptFont.Measure(txt::kPressEnter);
    promptFont.Draw(*m_canvas, txt::kPressEnter, cx - pw * 0.5f,
                    promptY + 14.0f * scale, Alpha(col::kHudText, visible ? 1.0f : 0.38f));

    const float fadeIn = Clamp(m_splashTimer / 0.9f, 0.0f, 1.0f);
    DrawTextAt(renderer, txt::kSplashCornerLeft, 34.0f, H - 42.0f, 12,
               Alpha(col::kHintText, 0.78f * fadeIn));
    auto& foot = FontForHeight(12);
    const float rw = foot.Measure(txt::kSplashCornerRight);
    foot.Draw(*m_canvas, txt::kSplashCornerRight, W - 34.0f - rw, H - 42.0f,
              Alpha(col::kHintText, 0.78f * fadeIn));
    const char* credit = "LIGHTFEATHER ENGINE  /  DIRECTX 11";
    const float cw = foot.Measure(credit);
    foot.Draw(*m_canvas, credit, cx - cw * 0.5f, H - 30.0f,
              Alpha(col::kHintTextDim, 0.82f * fadeIn));
}

void HuntersAndDucks::RenderMenu(Renderer& renderer) {
    EnsureUi(renderer);
    if (!m_ui) return;
    const float W = (float)m_width, H = (float)m_height;
    const float scale = Clamp((std::min)(W / 1280.0f, H / 720.0f), 0.72f, 1.16f);

    // Cinema wash: dark at the type, transparent across the lake.
    DrawHorizontalFade(renderer, 0.0f, 0.0f, (std::min)(W * 0.68f, 860.0f), H,
                       { 0.008f, 0.027f, 0.035f, 0.86f },
                       { 0.008f, 0.027f, 0.035f, 0.0f }, 26);
    DrawVerticalFade(renderer, 0.0f, H * 0.74f, W, H * 0.26f,
                     { 0.008f, 0.027f, 0.035f, 0.0f },
                     { 0.008f, 0.027f, 0.035f, 0.82f }, 14);
    DrawArtTexture(renderer, m_texVignette, 0.0f, 0.0f, W, H, { 1, 1, 1, 0.78f });

    const float left = lay::kMenuLeftX * scale;
    const float yScale = H / 720.0f;

    // Eyebrow and compass.
    DrawTextAt(renderer, txt::kMenuEyebrow, left, 45.0f * yScale, 12, col::kTitleGold);
    renderer.DrawRect(left, 66.0f * yScale, 46.0f, 2.0f, col::kTitleGold);
    DrawArtTexture(renderer, m_texCompass, W - 136.0f * scale, 28.0f * yScale,
                   78.0f * scale, 78.0f * scale, { 1, 1, 1, 0.92f });

    // Oversized editorial title in Georgia, with a hand-drawn feather accent.
    auto& fTop = DisplayFontForHeight((int)(80.0f * scale));
    auto& fBottom = DisplayFontForHeight((int)(70.0f * scale));
    const float topY = 96.0f * yScale;
    fTop.Draw(*m_canvas, txt::kMenuTitleTop, left + 2.0f, topY + 3.0f, { 0,0,0,0.48f });
    fTop.Draw(*m_canvas, txt::kMenuTitleTop, left, topY, col::kTitleLight);
    const float bottomY = topY + fTop.LineHeight() * 0.83f;
    fBottom.Draw(*m_canvas, txt::kMenuTitleBottom, left + 2.0f, bottomY + 3.0f, { 0,0,0,0.48f });
    fBottom.Draw(*m_canvas, txt::kMenuTitleBottom, left, bottomY, col::kTitleGold);
    const float featherW = 148.0f * scale;
    DrawArtTexture(renderer, m_texFeather, left + fTop.Measure(txt::kMenuTitleTop) - 60.0f * scale,
                   topY - 4.0f, featherW, featherW * 0.5f, { 1, 1, 1, 0.82f });

    const float tagY = bottomY + fBottom.LineHeight() + 4.0f;
    DrawTextAt(renderer, txt::kTagline, left + 2.0f, tagY, 12, col::kSubtitle);
    renderer.DrawRect(left, tagY + 26.0f, 74.0f, 2.0f, Alpha(col::kTitleGold, 0.72f));

    // Large, quiet menu entries.
    const float buttonW = (std::min)(lay::kMenuButtonW * scale, W - left * 2.0f - 24.0f);
    const float buttonY = (std::max)(tagY + 48.0f, 310.0f * yScale);
    m_ui->SetItemHeight(lay::kMenuButtonH * scale);
    m_ui->SetSpacing(8.0f * scale);
    m_ui->SetPadding(18.0f * scale);
    m_ui->BeginColumn(left, buttonY, buttonW);
    m_ui->BeginFrame(MakeNavState());
    if (m_ui->Button(txt::kStartHunt, ui::Align::Left)) {
        Reset();
        m_screen = Screen::Playing;
    }
    if (m_ui->Button(txt::kSettings, ui::Align::Left)) m_screen = Screen::Settings;
    if (m_ui->Button(txt::kControls, ui::Align::Left)) m_screen = Screen::Controls;
    if (m_ui->Button(txt::kExit, ui::Align::Left)) m_wantsQuit = true;
    m_ui->EndFrame();

    // Expedition card floats over the right side on desktop-sized windows.
    const bool showCard = (W >= 1030.0f && H >= 610.0f);
    if (showCard) {
        const float cardW = lay::kMenuCardW, cardH = lay::kMenuCardH;
        const float cardX = W - lay::kMenuCardRight - cardW;
        const float cardY = (std::max)(92.0f, H * 0.13f);
        DrawGlassCard(renderer, cardX, cardY, cardW, cardH, col::kUiPanel, col::kSettingsFrameEdge);
        DrawArtTexture(renderer, m_texPaper, cardX + 2.0f, cardY + 2.0f, cardW - 4.0f,
                       cardH - 4.0f, { 1, 1, 1, 0.88f });
        const float ecx = cardX + cardW * 0.5f;
        const float emblemSize = 204.0f;
        DrawArtTexture(renderer, m_texEmblem, ecx - emblemSize * 0.5f, cardY + 10.0f,
                       emblemSize, emblemSize, { 1, 1, 1, 1 });
        DrawTextAt(renderer, txt::kMenuCardEyebrow, cardX + 26.0f, cardY + 220.0f,
                   12, col::kTitleGold);
        DrawDisplayText(renderer, txt::kMenuCardTitle, cardX + 24.0f, cardY + 241.0f,
                        27, col::kTitleLight);
        DrawTextAt(renderer, txt::kMenuCardBody, cardX + 26.0f, cardY + 282.0f,
                   12, col::kUiTextDim);
        renderer.DrawRect(cardX + 26.0f, cardY + 308.0f, cardW - 52.0f, 1.0f,
                          Alpha(col::kTitleGold, 0.40f));

        const int diffIdx = (std::max)(0, (std::min)((int)m_difficulty, 2));
        const char* diff = game::kDifficultyLabels[diffIdx];
        const char* mouseMode = m_relativeMouse ? game::kMouseModeLabels[0]
                                                : game::kMouseModeLabels[1];
        auto fieldRow = [&](float rowY, const char* label, const char* value) {
            DrawTextAt(renderer, label, cardX + 26.0f, rowY, 11, col::kUiTextDim);
            auto& vf = FontForHeight(15);
            const float vw = vf.Measure(value);
            vf.Draw(*m_canvas, value, cardX + cardW - 26.0f - vw, rowY - 2.0f, col::kHudText);
        };
        char highBuf[24]; std::snprintf(highBuf, sizeof(highBuf), "%d", m_highScore);
        fieldRow(cardY + 323.0f, txt::kMenuBestLabel, highBuf);
        fieldRow(cardY + 351.0f, txt::kMenuLevelLabel, diff);
        fieldRow(cardY + 379.0f, txt::kMenuModeLabel, mouseMode);
        const bool assetsReady = (m_modelsLoaded >= 7 && m_artTexturesLoaded >= 6);
        fieldRow(cardY + 407.0f, txt::kMenuAssetLabel,
                 assetsReady ? txt::kMenuAssetsReady : txt::kMenuAssetsFallback);
        DrawTextAt(renderer, txt::kMenuLoadout, cardX + 26.0f, cardY + 446.0f, 11,
                   Alpha(col::kTitleGold, 0.88f));
    }

    // Footer navigation and quiet issue marker.
    DrawTextAt(renderer, txt::kMenuHint, left, H - 43.0f, 12, col::kHintText);
    char ver[48]; std::snprintf(ver, sizeof(ver), "FIELD EDITION  /  V%s", game::kGameVersion);
    auto& foot = FontForHeight(11);
    const float vw = foot.Measure(ver);
    foot.Draw(*m_canvas, ver, W - 34.0f - vw, H - 42.0f, col::kHintTextDim);
}

void HuntersAndDucks::RenderSettings(Renderer& renderer) {
    EnsureUi(renderer);
    if (!m_ui || !m_engine) return;
    Input& input = m_engine->GetInput();
    const float W = (float)m_width, H = (float)m_height, cx = W * 0.5f;

    renderer.DrawRect(0.0f, 0.0f, W, H, { 0.008f, 0.026f, 0.034f, 0.71f });
    DrawArtTexture(renderer, m_texVignette, 0.0f, 0.0f, W, H, { 1, 1, 1, 0.90f });

    // Title block, left-aligned to the main frame for an editorial feel.
    const float outerW = (std::min)(1020.0f, W - 64.0f);
    const float outerH = (std::min)(516.0f, H - 168.0f);
    const float outerX = cx - outerW * 0.5f;
    const float outerY = (std::max)(126.0f, H - outerH - 76.0f);
    DrawDisplayText(renderer, "Settings", outerX + 4.0f, 45.0f, 48, col::kTitleLight);
    DrawTextAt(renderer, txt::kSettingsSubtitle, outerX + 8.0f, 101.0f, 12, col::kTitleGold);
    renderer.DrawRect(outerX + 8.0f, 119.0f, 58.0f, 2.0f, Alpha(col::kTitleGold, 0.72f));

    const float gap = 18.0f;
    const float infoW = 284.0f;
    const float formX = outerX + 28.0f;
    const float formTop = outerY + 25.0f;
    const float formW = outerW - infoW - gap - 56.0f;
    const float infoX = formX + formW + gap;
    const float infoY = outerY + 26.0f;
    const float infoH = outerH - 52.0f;

    // Main glass card.
    DrawGlassCard(renderer, outerX, outerY, outerW, outerH, col::kSettingsFrame,
                  col::kSettingsFrameEdge);
    DrawArtTexture(renderer, m_texPaper, outerX + 2.0f, outerY + 2.0f, outerW - 4.0f,
                   outerH - 4.0f, { 1, 1, 1, 0.76f });
    renderer.DrawRect(outerX + 22.0f, outerY + 16.0f, outerW - 44.0f, 1.0f,
                      Alpha(col::kTitleGold, 0.22f));
    const float pulse = 0.5f + 0.5f * std::sin(m_sceneTime * 1.6f);
    renderer.DrawRect(outerX + 24.0f + pulse * (outerW - 160.0f), outerY + 14.0f,
                      110.0f, 3.0f, Alpha(col::kSettingsAccent, 0.25f + 0.22f * pulse));

    // Current setup card.
    renderer.DrawRect(infoX, infoY, infoW, infoH, col::kSettingsCard);
    renderer.DrawRect(infoX, infoY, infoW, 2.0f, col::kSettingsAccentDim);
    renderer.DrawRect(infoX, infoY + infoH - 2.0f, infoW, 2.0f, Alpha(col::kSettingsAccent, 0.48f));
    renderer.DrawRect(infoX, infoY, 2.0f, infoH, col::kSettingsAccentDim);
    renderer.DrawRect(infoX + infoW - 2.0f, infoY, 2.0f, infoH, col::kSettingsAccentDim);
    DrawArtTexture(renderer, m_texEmblem, infoX + infoW - 93.0f, infoY + 10.0f, 78.0f, 78.0f,
                   { 1, 1, 1, 0.95f });
    DrawTextAt(renderer, txt::kCurrentSetup, infoX + 18.0f, infoY + 16.0f, 13,
               col::kSettingsAccent);
    renderer.DrawRect(infoX + 18.0f, infoY + 66.0f, infoW - 36.0f, 1.0f,
                      Alpha(col::kTitleGold, 0.34f));

    auto infoRow = [&](float rowY, const char* label, const char* value, const Color& valueColor) {
        DrawTextAt(renderer, label, infoX + 18.0f, rowY, 11, col::kUiTextDim);
        DrawTextAt(renderer, value, infoX + 18.0f, rowY + 16.0f, 19, valueColor);
    };
    const int diffIdx = (std::max)(0, (std::min)((int)m_difficulty, 2));
    const char* diff = game::kDifficultyLabels[diffIdx];
    const char* mouseMode = m_relativeMouse ? game::kMouseModeLabels[0]
                                            : game::kMouseModeLabels[1];
    char sensBuf[56];
    std::snprintf(sensBuf, sizeof(sensBuf), "MOUSE %.2f   PAD %.2f",
                  m_mouseSensitivity, m_gamepadSensitivity);
    const int fxIdx = Clamp((int)m_postFx, 0, txt::kPostFxLabelCount - 1);
    const int qualityIdx = Clamp((int)m_effectsQuality, 0, 2);
    infoRow(infoY + 78.0f,  txt::kMenuLevelLabel, diff, col::kSettingsValue);
    infoRow(infoY + 124.0f, txt::kMenuModeLabel, mouseMode, col::kSettingsValue);
    infoRow(infoY + 170.0f, txt::kQualityLabel, game::kEffectsQualityLabels[qualityIdx],
            col::kSettingsAccent);
    infoRow(infoY + 216.0f, txt::kPostFxLabel, txt::kPostFxLabels[fxIdx], col::kSettingsAccent);
    infoRow(infoY + 262.0f, "FRAME PACING", m_lowLatency ? "LOW LATENCY" : (m_vsync ? "VSYNC" : "FREERUN"),
            col::kSettingsValue);
    DrawTextAt(renderer, sensBuf, infoX + 18.0f, infoY + 309.0f, 11, col::kUiTextDim);
    renderer.DrawRect(infoX + 18.0f, infoY + 329.0f, infoW - 36.0f, 1.0f,
                      Alpha(col::kTitleGold, 0.24f));

    // Allocation bars make the two sensitivities readable at a glance.
    auto meter = [&](float my, const char* label, float value, float lo, float hi) {
        DrawTextAt(renderer, label, infoX + 18.0f, my, 10, col::kUiTextDim);
        renderer.DrawRect(infoX + 18.0f, my + 18.0f, infoW - 36.0f, 4.0f,
                          { 0.16f, 0.20f, 0.18f, 0.9f });
        const float t = Clamp((value - lo) / (hi - lo), 0.0f, 1.0f);
        renderer.DrawRect(infoX + 18.0f, my + 18.0f, (infoW - 36.0f) * t, 4.0f,
                          col::kSettingsAccent);
    };
    meter(infoY + 344.0f, "MOUSE SENSITIVITY", m_mouseSensitivity,
          game::ConfigLimit::kMouseSensitivityMin, game::ConfigLimit::kMouseSensitivityMax);
    meter(infoY + 375.0f, "STICK SENSITIVITY", m_gamepadSensitivity,
          game::ConfigLimit::kStickSensitivityMin, game::ConfigLimit::kStickSensitivityMax);

    // Form column.
    m_ui->SetItemHeight(35.0f);
    m_ui->SetSpacing(5.0f);
    m_ui->SetPadding(15.0f);
    m_ui->BeginColumn(formX, formTop, formW);
    m_ui->BeginFrame(MakeNavState());
    const char* descriptions[28] = {};
    int descCount = 0;
    auto addDesc = [&](const char* d) { if (descCount < 28) descriptions[descCount++] = d; };

    DrawTextAt(renderer, txt::kCategoryLabel, formX, formTop - 1.0f, 11, col::kSettingsAccent);
    addDesc(txt::kTabDescriptions[(m_settingsTab >= 0 && m_settingsTab < 3) ? m_settingsTab : 0]);
    m_ui->Tabs(game::kSettingsTabs,
               (int)(sizeof(game::kSettingsTabs) / sizeof(game::kSettingsTabs[0])), m_settingsTab);
    renderer.DrawRect(formX, formTop + 35.0f, formW, 1.0f, Alpha(col::kTitleGold, 0.24f));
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
        int quality = (int)m_effectsQuality;
        if (m_ui->Option(txt::kQualityLabel, quality, game::kEffectsQualityLabels, 3)) {
            m_effectsQuality = (EffectsQuality)Clamp(quality, 0, 2);
            RequestConfigSave();
        }
        addDesc(txt::kQualityHint);
        int postFx = (int)m_postFx;
        if (m_ui->Option(txt::kPostFxLabel, postFx, txt::kPostFxLabels, txt::kPostFxLabelCount)) {
            m_postFx = (PostFx)Clamp(postFx, 0, txt::kPostFxLabelCount - 1);
            ApplyPostFxSettings();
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
            ApplyInputSettings(input); RequestConfigSave();
        }
        addDesc(txt::kMouseSensHint);
        if (m_ui->Checkbox(txt::kInvertMouseLabel, m_invertMouseY)) {
            ApplyInputSettings(input); RequestConfigSave();
        }
        addDesc(txt::kInvertMouseHint);
        int mouseMode = m_relativeMouse ? 0 : 1;
        if (m_ui->Option(txt::kMouseModeLabel, mouseMode, game::kMouseModeLabels, 2)) {
            SetRelativeMouseMode(input, mouseMode == 0); RequestConfigSave();
        }
        addDesc(txt::kMouseModeHint);
    } else {
        if (m_ui->SliderFloat(txt::kDeadZoneLabel, m_gamepadDeadZone,
                              lim::kDeadZoneMin, lim::kDeadZoneMax)) {
            ApplyInputSettings(input); RequestConfigSave();
        }
        addDesc(txt::kDeadZoneHint);
        if (m_ui->SliderFloat(txt::kStickSensLabel, m_gamepadSensitivity,
                              lim::kStickSensitivityMin, lim::kStickSensitivityMax)) {
            ApplyInputSettings(input); RequestConfigSave();
        }
        addDesc(txt::kStickSensHint);
        if (m_ui->Checkbox(txt::kInvertStickLabel, m_invertGamepadY)) {
            ApplyInputSettings(input); RequestConfigSave();
        }
        addDesc(txt::kInvertStickHint);
        if (m_ui->Option(txt::kVibrationLabel, m_vibrationLevel, game::kVibrationLabels,
                         game::kVibrationLevelCount)) {
            if (m_vibrationLevel == 0) StopVibration(input);
            RequestConfigSave();
        }
        addDesc(txt::kVibrationHint);
    }

    m_ui->BeginRow(formX, outerY + outerH - 68.0f, formW, 2);
    if (m_ui->Button(txt::kResetDefaults)) ResetSettings(input);
    addDesc(txt::kResetDefaultsHint);
    if (m_ui->Button(txt::kBack)) m_screen = Screen::Menu;
    addDesc(txt::kBackHint);
    m_ui->EndFrame();

    const int focus = m_ui->FocusedIndex();
    const char* hint = (focus >= 0 && focus < descCount) ? descriptions[focus] : "";
    renderer.DrawRect(outerX + 22.0f, outerY + outerH - 32.0f, outerW - 44.0f, 1.0f,
                      Alpha(col::kTitleGold, 0.20f));
    m_ui->DrawText(hint, formX, outerY + outerH - 23.0f, col::kSettingsHint);
    DrawTextAt(renderer, txt::kSettingsHint, outerX + 8.0f, H - 39.0f, 12, col::kHintText);
    if (m_navCancel) m_screen = Screen::Menu;
}

void HuntersAndDucks::RenderControls(Renderer& renderer) {
    EnsureUi(renderer);
    if (!m_ui || !m_engine) return;
    Input& input = m_engine->GetInput();
    const float W = (float)m_width, H = (float)m_height, cx = W * 0.5f;
    renderer.DrawRect(0.0f, 0.0f, W, H, { 0.008f, 0.026f, 0.034f, 0.72f });
    DrawArtTexture(renderer, m_texVignette, 0.0f, 0.0f, W, H, { 1, 1, 1, 0.92f });

    const float panelW = (std::min)(640.0f, W - 72.0f);
    const float x = cx - panelW * 0.5f;
    DrawDisplayText(renderer, "Controls", x + 4.0f, 38.0f, 48, col::kTitleLight);
    DrawTextAt(renderer, "KEYBOARD  /  MOUSE  /  GAMEPAD", x + 8.0f, 94.0f, 12, col::kTitleGold);

    if (m_capturingRebind) {
        const float w = (std::min)(lay::kRebindPanelWidth, W - 64.0f);
        const float h = lay::kRebindPanelHeight;
        const float px = cx - w * 0.5f, py = H * 0.5f - h * 0.5f;
        DrawGlassCard(renderer, px, py, w, h, col::kUiPanel, col::kSettingsFrameEdge);
        DrawGlowText(renderer, "REBIND", cx, py + 42.0f, 4.2f, col::kTitleGold);
        DrawCenteredUiText(txt::kRebindPrompt1, cx, py + 78.0f, col::kTitleLight);
        DrawCenteredUiText(txt::kRebindPrompt2, cx, py + 105.0f, col::kStatsText);
        return;
    }

    const float top = 142.0f;
    const float height = (std::min)(474.0f, H - 202.0f);
    DrawGlassCard(renderer, x - 24.0f, top - 24.0f, panelW + 48.0f, height + 48.0f,
                  col::kSettingsFrame, col::kSettingsFrameEdge);
    DrawArtTexture(renderer, m_texPaper, x - 22.0f, top - 22.0f, panelW + 44.0f,
                   height + 44.0f, { 1, 1, 1, 0.78f });

    m_ui->SetItemHeight(35.0f);
    m_ui->SetSpacing(5.0f);
    m_ui->SetPadding(15.0f);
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
        std::snprintf(caption, sizeof(caption), "%s   /   %s", row.label, label);
        if (m_ui->Button(caption)) {
            m_rebindAction = game::Aid(row.action);
            m_capturingRebind = true;
            input.ClearEvents();
        }
    }
    m_ui->BeginRow(x, top + height - 47.0f, panelW, 2);
    if (m_ui->Button(txt::kResetKeys)) {
        game::SetupBindings(input);
        ApplyInputSettings(input);
        input.SaveBindings(game::Files::kBindings);
    }
    if (m_ui->Button(txt::kBack)) m_screen = Screen::Menu;
    m_ui->EndFrame();

    DrawTextAt(renderer, txt::kControlsHint, x - 20.0f, H - 58.0f, 12, col::kSettingsHint);
    DrawTextAt(renderer, "CTRL + M TOGGLES POINTER LOCK DURING A HUNT", x - 20.0f, H - 38.0f, 11,
               col::kHintTextDim);
    if (m_navCancel) m_screen = Screen::Menu;
}

void HuntersAndDucks::RenderPause(Renderer& renderer) {
    EnsureUi(renderer);
    if (!m_ui) return;
    const float W = (float)m_width, H = (float)m_height, cx = W * 0.5f, cy = H * 0.5f;
    const float panelW = (std::min)(468.0f, W - 56.0f), panelH = (std::min)(404.0f, H - 70.0f);
    const float px = cx - panelW * 0.5f, py = cy - panelH * 0.5f;
    renderer.DrawRect(0.0f, 0.0f, W, H, col::kPauseDim);
    DrawArtTexture(renderer, m_texVignette, 0.0f, 0.0f, W, H, { 1, 1, 1, 0.9f });
    DrawGlassCard(renderer, px, py, panelW, panelH, col::kUiPanel, col::kSettingsFrameEdge);
    DrawArtTexture(renderer, m_texPaper, px + 2.0f, py + 2.0f, panelW - 4.0f, panelH - 4.0f,
                   { 1, 1, 1, 0.82f });
    DrawTextAt(renderer, "EXPEDITION ON HOLD", px + 30.0f, py + 25.0f, 12, col::kTitleGold);
    DrawDisplayText(renderer, "Paused", px + 27.0f, py + 46.0f, 51, col::kTitleLight);
    renderer.DrawRect(px + 30.0f, py + 115.0f, panelW - 60.0f, 1.0f,
                      Alpha(col::kTitleGold, 0.36f));

    // Compact score and wave strip.
    char stats[96];
    std::snprintf(stats, sizeof(stats), "SCORE %d   /   WAVE %d   /   BEST %d",
                  m_score, m_wave, m_highScore);
    DrawTextAt(renderer, stats, px + 30.0f, py + 132.0f, 12, col::kStatsText);
    for (int i = 0; i < rul::kMaxWaves; ++i) {
        const Color pc = (i + 1 < m_wave) ? col::kVictoryBest
                       : (i + 1 == m_wave) ? col::kTitleGold : Alpha(col::kUiTextDim, 0.35f);
        renderer.DrawRect(px + 30.0f + (float)i * 28.0f, py + 159.0f, 20.0f, 4.0f, pc);
    }

    m_ui->SetItemHeight(43.0f);
    m_ui->SetSpacing(7.0f);
    m_ui->SetPadding(16.0f);
    m_ui->BeginColumn(px + 30.0f, py + 187.0f, panelW - 60.0f);
    m_ui->BeginFrame(MakeNavState());
    if (m_ui->Button(txt::kResume, ui::Align::Center)) m_screen = Screen::Playing;
    if (m_ui->Button(txt::kRestart, ui::Align::Center)) { Reset(); m_screen = Screen::Playing; }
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
    const float W = (float)m_width, H = (float)m_height, cx = W * 0.5f, cy = H * 0.5f;
    const float panelW = (std::min)(590.0f, W - 52.0f), panelH = (std::min)(438.0f, H - 58.0f);
    const float px = cx - panelW * 0.5f, py = cy - panelH * 0.5f;
    renderer.DrawRect(0.0f, 0.0f, W, H, { 0.008f, 0.025f, 0.032f, 0.75f });
    DrawArtTexture(renderer, m_texVignette, 0.0f, 0.0f, W, H, { 1, 1, 1, 0.95f });
    DrawGlassCard(renderer, px, py, panelW, panelH, col::kUiPanel, col::kSettingsFrameEdge);
    DrawArtTexture(renderer, m_texPaper, px + 2.0f, py + 2.0f, panelW - 4.0f, panelH - 4.0f,
                   { 1, 1, 1, 0.84f });

    DrawGlowText(renderer, title, cx, py + 56.0f, titleSize * 0.84f, titleColor);
    auto& statusFont = FontForHeight(13);
    statusFont.Draw(*m_canvas, status, cx - statusFont.Measure(status) * 0.5f, py + 102.0f,
                    col::kSubtitle);
    renderer.DrawRect(px + 46.0f, py + 130.0f, panelW - 92.0f, 1.0f,
                      Alpha(col::kTitleGold, 0.36f));

    // Two generous stat columns.
    char scoreBuf[32], bestBuf[32];
    std::snprintf(scoreBuf, sizeof(scoreBuf), "%d", m_score);
    std::snprintf(bestBuf, sizeof(bestBuf), "%d", m_highScore);
    const float colL = px + panelW * 0.29f, colR = px + panelW * 0.71f;
    DrawTextAt(renderer, "FINAL SCORE", px + 50.0f, py + 151.0f, 11, col::kUiTextDim);
    DrawTextAt(renderer, "CLUB RECORD", px + panelW * 0.5f + 34.0f, py + 151.0f, 11, col::kUiTextDim);
    auto& big = DisplayFontForHeight(47);
    big.Draw(*m_canvas, scoreBuf, colL - big.Measure(scoreBuf) * 0.5f, py + 168.0f, scoreColor);
    big.Draw(*m_canvas, bestBuf, colR - big.Measure(bestBuf) * 0.5f, py + 168.0f, bestColor);
    renderer.DrawRect(px + panelW * 0.5f - 30.0f, py + 157.0f, 2.0f, 63.0f,
                      Alpha(col::kTitleGold, 0.26f));

    m_ui->SetItemHeight(43.0f);
    m_ui->SetSpacing(7.0f);
    m_ui->SetPadding(16.0f);
    m_ui->BeginColumn(px + 42.0f, py + 250.0f, panelW - 84.0f);
    ui::NavState nav = MakeNavState();
    nav.accept = nav.accept && m_endScreenTimer <= 0.0f;
    m_ui->BeginFrame(nav);
    if (m_ui->Button(actionLabel, ui::Align::Center)) {
        StopVibration(input); Reset(); m_screen = Screen::Playing;
    }
    if (m_ui->Button(txt::kMainMenuButton, ui::Align::Center)) {
        StopVibration(input); m_screen = Screen::Menu;
    }
    m_ui->EndFrame();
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
    RenderEndScreen(renderer, txt::kVictory, 6.5f, col::kVictoryTitle,
                    col::kVictoryScore, col::kVictoryBest, status, txt::kPlayAgain);
}

void HuntersAndDucks::Render(Renderer& renderer) {
    EnsureUi(renderer);
    BuildSceneMeshes(renderer);

    m_profiler.Begin(m_profRender);
    renderer.BeginFrame(col::kSky);
    m_profiler.Begin(m_profScene3D);
    RenderScene3D(renderer);
    m_profiler.End(m_profScene3D);

    m_profiler.Begin(m_profUI);
    switch (m_screen) {
    case Screen::Splash:   RenderSplash(renderer);   break;
    case Screen::Menu:     RenderMenu(renderer);     break;
    case Screen::Settings: RenderSettings(renderer); break;
    case Screen::Controls: RenderControls(renderer); break;
    case Screen::Playing:
        RenderHUD(renderer); RenderWaveBanner(renderer); RenderScorePopups(renderer);
        RenderCrosshair(renderer); RenderHitMarker(renderer);
        break;
    case Screen::Paused:
        RenderHUD(renderer); RenderCrosshair(renderer); RenderPause(renderer);
        break;
    case Screen::GameOver:
        RenderHUD(renderer); RenderScorePopups(renderer); RenderGameOver(renderer);
        break;
    case Screen::Victory:
        RenderHUD(renderer); RenderScorePopups(renderer); RenderVictory(renderer);
        break;
    }
    m_profiler.End(m_profUI);

    RenderProfiler(renderer);
    renderer.EndFrame();
    m_profiler.End(m_profRender);
}
