#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>

namespace game {

struct FrameSample {
    float waitMs = 0.0f;
    float inputMs = 0.0f;
    float simMs = 0.0f;
    float renderMs = 0.0f;
    float presentMs = 0.0f;
    float frameMs = 0.0f;
    float dtMs = 0.0f;
};

struct PhaseStats {
    float avgMs = 0.0f;
    float minMs = 0.0f;
    float maxMs = 0.0f;
    float lastMs = 0.0f;
};

struct ProfilerStats {
    PhaseStats wait;
    PhaseStats input;
    PhaseStats sim;
    PhaseStats render;
    PhaseStats present;
    PhaseStats frame;
    float fps = 0.0f;
    float windowSeconds = 0.0f;
    uint64_t frameCount = 0;
    uint64_t spikeCount = 0;
    uint64_t totalFrames = 0;
};

// Strict frame profiler: fixed ring buffer, no per-frame heap allocations.
// Tracks per-phase avg/min/max over a rolling window and logs spikes/summary.
class FrameProfiler {
public:
    static constexpr size_t kWindow = 240;
    static constexpr float kSpikeFrameMs = 20.0f; // >20ms means below 50 FPS
    static constexpr float kSpikePhaseMs = 10.0f;
    static constexpr float kSummaryIntervalSec = 5.0f;

    void SetWriteCsvRows(bool enabled) { m_writeCsvRows = enabled; }

    ~FrameProfiler();

    void SetEnabled(bool enabled) { m_enabled = enabled; }
    bool Enabled() const { return m_enabled; }

    void BeginFrame(double nowMs);
    void MarkWaitEnd(double nowMs);
    void MarkInputEnd(double nowMs);
    void MarkSimEnd(double nowMs);
    void MarkRenderEnd(double nowMs);
    void MarkPresentEnd(double nowMs);
    void EndFrame(double nowMs, float dtSeconds);

    // Records an already-measured sample (e.g. from engine latency stats).
    void RecordSample(const FrameSample& sample);

    void Flush();

    const ProfilerStats& Stats() const { return m_stats; }
    const FrameSample& LastSample() const { return m_last; }
    bool LastWasSpike() const { return m_lastSpike; }

private:
    static PhaseStats Compute(const std::array<float, kWindow>& values, size_t count, size_t index);
    void OpenLog();
    void WriteSummary();

    std::array<FrameSample, kWindow> m_samples{};
    std::array<float, kWindow> m_wait{};
    std::array<float, kWindow> m_input{};
    std::array<float, kWindow> m_sim{};
    std::array<float, kWindow> m_render{};
    std::array<float, kWindow> m_present{};
    std::array<float, kWindow> m_frame{};

    bool m_enabled = true;
    bool m_opened = false;
    bool m_lastSpike = false;
    bool m_writeCsvRows = false; // off by default to avoid per-frame I/O overhead
    size_t m_count = 0;
    size_t m_index = 0;
    uint64_t m_totalFrames = 0;
    uint64_t m_spikeCount = 0;
    double m_frameStartMs = 0.0;
    double m_waitEndMs = 0.0;
    double m_inputEndMs = 0.0;
    double m_simEndMs = 0.0;
    double m_renderEndMs = 0.0;
    double m_presentEndMs = 0.0;
    double m_windowStartMs = 0.0;
    double m_lastSummaryMs = 0.0;
    FrameSample m_last{};
    ProfilerStats m_stats{};
    std::ofstream m_log;
};

} // namespace game
