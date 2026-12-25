#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>
#include <windows.h>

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

// Flexible per-frame profiler:
// - fixed engine phase stats (wait/input/sim/render/present/frame)
// - dynamic named sections registered once (no per-frame heap alloc)
// - rolling window min/avg/max/last per section
// - optional CSV logging
class FrameProfiler {
public:
    static constexpr size_t kWindow = 240;
    static constexpr size_t kMaxSections = 24;
    static constexpr float kSpikeFrameMs = 20.0f; // >20ms means below 50 FPS
    static constexpr float kSpikePhaseMs = 10.0f;
    static constexpr float kSummaryIntervalSec = 5.0f;
    static constexpr uint32_t kInvalidSection = 0xFFFFFFFFu;

    struct Section {
        const char* name = nullptr;
        std::array<float, kWindow> samples{};
        PhaseStats stats{};
        double beginMs = 0.0;
        float lastMs = 0.0f;
        bool used = false;
        bool open = false;
    };

    class Scoped {
    public:
        Scoped(FrameProfiler* profiler, uint32_t id) : m_profiler(profiler), m_id(id) {
            if (m_profiler) m_profiler->Begin(m_id);
        }
        ~Scoped() { if (m_profiler) m_profiler->End(m_id); }
        Scoped(const Scoped&) = delete;
        Scoped& operator=(const Scoped&) = delete;
        Scoped(Scoped&& other) noexcept : m_profiler(other.m_profiler), m_id(other.m_id) {
            other.m_profiler = nullptr;
        }
        Scoped& operator=(Scoped&& other) noexcept {
            if (this != &other) {
                if (m_profiler) m_profiler->End(m_id);
                m_profiler = other.m_profiler;
                m_id = other.m_id;
                other.m_profiler = nullptr;
            }
            return *this;
        }
    private:
        FrameProfiler* m_profiler = nullptr;
        uint32_t m_id = kInvalidSection;
    };

    ~FrameProfiler();

    static double NowMs();

    // Register a named section once (stable id). Returns kInvalidSection if full.
    uint32_t Register(const char* name);
    Scoped Scope(uint32_t id) { return Scoped(this, id); }
    void Begin(uint32_t id);
    void End(uint32_t id);

    void SetEnabled(bool enabled) { m_enabled = enabled; }
    bool Enabled() const { return m_enabled; }
    void SetWriteCsvRows(bool enabled) { m_writeCsvRows = enabled; }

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

    size_t SectionCount() const { return m_sectionCount; }
    const Section& GetSection(size_t index) const { return m_sections[index]; }

private:
    static PhaseStats Compute(const std::array<float, kWindow>& values, size_t count, size_t index);
    void OpenLog();
    void WriteSummary();
    void CommitSectionSample(uint32_t id, float ms);

    std::array<FrameSample, kWindow> m_samples{};
    std::array<float, kWindow> m_wait{};
    std::array<float, kWindow> m_input{};
    std::array<float, kWindow> m_sim{};
    std::array<float, kWindow> m_render{};
    std::array<float, kWindow> m_present{};
    std::array<float, kWindow> m_frame{};

    std::array<Section, kMaxSections> m_sections{};
    size_t m_sectionCount = 0;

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
