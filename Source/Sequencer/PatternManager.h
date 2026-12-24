#pragma once
#include <array>
#include <atomic>
#include <algorithm>
#include <cstdint>

namespace strega
{
constexpr int kNumPatterns = 8, kMaxSteps = 32;

struct Step                                       // plain copy, used by presets and the GUI
{
    int note = 60, vel = 100, gate = 60, prob = 100, ratchet = 1;
    bool on = false, tie = false, slide = false, skip = false;
    float mod = 0;
    bool operator== (const Step&) const = default;
};
struct Pattern
{
    std::array<Step, kMaxSteps> steps {};
    std::array<std::array<float, kMaxSteps>, 4> lanes {};
    bool operator== (const Pattern&) const = default;
};
using PatternBank = std::array<Pattern, kNumPatterns>;

// Shared between the GUI and the audio thread. Every field is an independent relaxed atomic: no locks, no allocation.
class PatternStore
{
public:
    Step get (int p, int s) const
    {
        const uint64_t v = bits[(size_t) p][(size_t) s].load (std::memory_order_relaxed);
        Step r; r.note = (int) (v & 127); r.vel = (int) ((v >> 7) & 127); r.gate = (int) ((v >> 14) & 255); r.prob = (int) ((v >> 22) & 127); r.ratchet = (int) ((v >> 29) & 7);
        r.on = (v >> 32) & 1; r.tie = (v >> 33) & 1; r.slide = (v >> 34) & 1; r.skip = (v >> 35) & 1; r.mod = (float) ((int) ((v >> 36) & 255) - 100) * 0.01f;
        return r;
    }
    void set (int p, int s, const Step& r)
    {
        auto f = [] (int x, int lo, int hi) { return (uint64_t) std::clamp (x, lo, hi); };
        const uint64_t v = f (r.note, 0, 127) | f (r.vel, 1, 127) << 7 | f (r.gate, 5, 100) << 14 | f (r.prob, 0, 100) << 22 | f (r.ratchet, 1, 4) << 29
            | (uint64_t) r.on << 32 | (uint64_t) r.tie << 33 | (uint64_t) r.slide << 34 | (uint64_t) r.skip << 35 | f ((int) (r.mod * 100.0f + (r.mod < 0 ? -0.5f : 0.5f)) + 100, 0, 200) << 36;
        bits[(size_t) p][(size_t) s].store (v, std::memory_order_relaxed); revision.fetch_add (1, std::memory_order_relaxed);
    }
    float lane (int p, int l, int s) const { return lanes[(size_t) p][(size_t) l][(size_t) s].load (std::memory_order_relaxed); }
    void setLane (int p, int l, int s, float v) { lanes[(size_t) p][(size_t) l][(size_t) s].store (std::clamp (v, -1.0f, 1.0f), std::memory_order_relaxed); revision.fetch_add (1, std::memory_order_relaxed); }

    PatternBank snapshot() const
    {
        PatternBank b;
        for (int p = 0; p < kNumPatterns; ++p) for (int s = 0; s < kMaxSteps; ++s)
        { b[(size_t) p].steps[(size_t) s] = get (p, s); for (int l = 0; l < 4; ++l) b[(size_t) p].lanes[(size_t) l][(size_t) s] = lane (p, l, s); }
        return b;
    }
    void load (const PatternBank& b)
    {
        for (int p = 0; p < kNumPatterns; ++p) for (int s = 0; s < kMaxSteps; ++s)
        { set (p, s, b[(size_t) p].steps[(size_t) s]); for (int l = 0; l < 4; ++l) setLane (p, l, s, b[(size_t) p].lanes[(size_t) l][(size_t) s]); }
    }
    PatternStore() { load ({}); }
    std::atomic<uint32_t> revision { 0 };
private:
    std::atomic<uint64_t> bits[kNumPatterns][kMaxSteps];
    std::atomic<float> lanes[kNumPatterns][4][kMaxSteps];
};
}
