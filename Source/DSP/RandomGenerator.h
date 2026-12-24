#pragma once
#include "DspUtils.h"

namespace strega
{
class SteppedRandom
{
public:
    void seed (uint32_t s) { rng.seed (s); v = rng.bi(); }
    bool advance (float seconds, float hz) { phase += seconds * hz; if (phase < 1.0f) return false; phase -= std::floor (phase); v = rng.bi(); return true; }
    float value() const { return v; }
private:
    Rng rng; float phase = 0, v = 0;
};

class SmoothRandom                               // cubic interpolation between random points: no corners
{
public:
    void seed (uint32_t s) { rng.seed (s); for (auto& x : p) x = rng.bi(); phase = rng.uni(); }
    float advance (float seconds, float hz)
    {
        phase += seconds * hz;
        while (phase >= 1.0f) { phase -= 1.0f; p[0] = p[1]; p[1] = p[2]; p[2] = p[3]; p[3] = rng.bi(); if (phase > 8.0f) phase = 0; }
        const float t = phase;
        const float c1 = 0.5f * (p[2] - p[0]), c2 = p[0] - 2.5f * p[1] + 2.0f * p[2] - 0.5f * p[3], c3 = 0.5f * (p[3] - p[0]) + 1.5f * (p[1] - p[2]);
        return std::clamp (((c3 * t + c2) * t + c1) * t + p[1], -1.0f, 1.0f);
    }
private:
    Rng rng; float phase = 0; float p[4] {};
};
}
