#include "profiler.h"
#include <algorithm>
#include <iomanip>

namespace game {
namespace {

float MsSince(double start, double end) {
    if (start <= 0.0 || end < start) return 0.0f;
    return static_cast<float>(end - start);
}

} // namespace

PhaseStats FrameProfiler::Compute(const std::array<float, kWindow>& values, size_t count, size_t index) {
    PhaseStats s;
    if (count == 0) return s;
    const size_t last = (index + kWindow - 1) % kWindow;
    s.lastMs = values[last];
    s.minMs = values[0];
    s.maxMs = values[0];
    double sum = 0.0;
    for (size_t i = 0; i < count; ++i) {
        const float v = values[i];
        sum += v;
        if (v < s.minMs) s.minMs = v;
        if (v > s.maxMs) s.maxMs = v;
    }
    s.avgMs = static_cast<float>(sum / static_cast<double>(count));
    return s;
}

void FrameProfiler::OpenLog() {
    if (m_opened || !m_writeCsvRows) return;
    m_opened = true;
    m_log.open("profiler.csv", std::ios::out | std::ios::trunc);
    if (m_log) {
        m_log << "frame,dt_ms,wait_ms,input_ms,sim_ms,render_ms,present_ms,frame_ms,spike\n";
        m_log.flush();
    }
}

void FrameProfiler::BeginFrame(double nowMs) {
    if (!m_enabled) return;
    if (m_writeCsvRows && !m_opened) OpenLog();
    m_frameStartMs = nowMs;
    m_waitEndMs = m_inputEndMs = m_simEndMs = m_renderEndMs = m_presentEndMs = nowMs;
    if (m_windowStartMs <= 0.0) m_windowStartMs = nowMs;
    if (m_lastSummaryMs <= 0.0) m_lastSummaryMs = nowMs;
}

void FrameProfiler::MarkWaitEnd(double nowMs)   { if (m_enabled) m_waitEndMs = nowMs; }
void FrameProfiler::MarkInputEnd(double nowMs)  { if (m_enabled) m_inputEndMs = nowMs; }
void FrameProfiler::MarkSimEnd(double nowMs)    { if (m_enabled) m_simEndMs = nowMs; }
void FrameProfiler::MarkRenderEnd(double nowMs) { if (m_enabled) m_renderEndMs = nowMs; }
void FrameProfiler::MarkPresentEnd(double nowMs){ if (m_enabled) m_presentEndMs = nowMs; }

void FrameProfiler::EndFrame(double nowMs, float dtSeconds) {
    if (!m_enabled || m_frameStartMs <= 0.0) return;

    FrameSample s;
    s.dtMs = dtSeconds * 1000.0f;
    s.waitMs = MsSince(m_frameStartMs, m_waitEndMs);
    s.inputMs = MsSince(m_waitEndMs, m_inputEndMs);
    s.simMs = MsSince(m_inputEndMs, m_simEndMs);
    s.renderMs = MsSince(m_simEndMs, m_renderEndMs);
    s.presentMs = MsSince(m_renderEndMs, m_presentEndMs);
    s.frameMs = MsSince(m_frameStartMs, nowMs > 0.0 ? nowMs : m_presentEndMs);
    RecordSample(s);
}

void FrameProfiler::RecordSample(const FrameSample& sample) {
    if (!m_enabled) return;
    if (!m_opened) OpenLog();

    const FrameSample s = sample;
    m_last = s;
    m_lastSpike = s.frameMs > kSpikeFrameMs || s.simMs > kSpikePhaseMs ||
                  s.renderMs > kSpikePhaseMs || s.presentMs > kSpikePhaseMs;

    m_samples[m_index] = s;
    m_wait[m_index] = s.waitMs;
    m_input[m_index] = s.inputMs;
    m_sim[m_index] = s.simMs;
    m_render[m_index] = s.renderMs;
    m_present[m_index] = s.presentMs;
    m_frame[m_index] = s.frameMs;
    m_index = (m_index + 1) % kWindow;
    if (m_count < kWindow) ++m_count;
    ++m_totalFrames;
    if (m_lastSpike) ++m_spikeCount;

    m_stats.wait = Compute(m_wait, m_count, m_index);
    m_stats.input = Compute(m_input, m_count, m_index);
    m_stats.sim = Compute(m_sim, m_count, m_index);
    m_stats.render = Compute(m_render, m_count, m_index);
    m_stats.present = Compute(m_present, m_count, m_index);
    m_stats.frame = Compute(m_frame, m_count, m_index);
    m_stats.frameCount = m_count;
    m_stats.totalFrames = m_totalFrames;
    m_stats.spikeCount = m_spikeCount;

    // FPS from average frame time over window (stable and cheap).
    m_stats.fps = (m_stats.frame.avgMs > 0.0f) ? (1000.0f / m_stats.frame.avgMs) : 0.0f;
    m_stats.windowSeconds = static_cast<float>(m_count) * (m_stats.frame.avgMs / 1000.0f);

    // File logging is opt-in (SetWriteCsvRows). It is off by default to avoid
    // periodic disk flush stalls on the game thread.
    if (m_log && m_writeCsvRows) {
        m_log << m_totalFrames << ','
              << std::fixed << std::setprecision(3)
              << s.dtMs << ',' << s.waitMs << ',' << s.inputMs << ','
              << s.simMs << ',' << s.renderMs << ',' << s.presentMs << ','
              << s.frameMs << ',' << (m_lastSpike ? 1 : 0) << '\n';
        if (m_lastSpike) {
            m_log << "# SPIKE frame=" << m_totalFrames
                  << " total=" << std::fixed << std::setprecision(3) << s.frameMs
                  << " wait=" << s.waitMs
                  << " input=" << s.inputMs
                  << " sim=" << s.simMs
                  << " render=" << s.renderMs
                  << " present=" << s.presentMs << " ms\n";
        }
        if (m_totalFrames % 300 == 0) {
            WriteSummary();
            m_log.flush();
        }
    }
}

void FrameProfiler::WriteSummary() {
    if (!m_log) return;
    m_log << "# SUMMARY frames=" << m_stats.totalFrames
          << " spikes=" << m_stats.spikeCount
          << " fps=" << std::fixed << std::setprecision(2) << m_stats.fps
          << " frame(avg/min/max)=" << m_stats.frame.avgMs << '/' << m_stats.frame.minMs << '/' << m_stats.frame.maxMs
          << " wait(avg/max)=" << m_stats.wait.avgMs << '/' << m_stats.wait.maxMs
          << " sim(avg/max)=" << m_stats.sim.avgMs << '/' << m_stats.sim.maxMs
          << " render(avg/max)=" << m_stats.render.avgMs << '/' << m_stats.render.maxMs
          << " present(avg/max)=" << m_stats.present.avgMs << '/' << m_stats.present.maxMs
          << " ms\n";
}

void FrameProfiler::Flush() {
    if (m_log) {
        WriteSummary();
        m_log.flush();
        m_log.close();
    }
    m_opened = false;
}

FrameProfiler::~FrameProfiler() {
    Flush();
}

} // namespace game
