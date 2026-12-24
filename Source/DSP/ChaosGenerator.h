#pragma once
#include "DspUtils.h"

namespace strega
{
// Three deterministic chaotic systems. Outputs are normalised to roughly -1..1 and always clamped.
class ChaosGenerator
{
public:
    void reset (float s = 0.1f) { x = s; y = 0.2f; z = 20.0f; l = 0.37f; lp = 0; phase = 0; }
    void advance (float seconds, int type, float hz)
    {
        if (type != lastType) { reset (0.1f); if (type == 1) z = 0.5f; lastType = type; }
        if (type == 2)
        {
            phase += seconds * hz * 2.0f;
            if (phase >= 1.0f) { phase -= std::floor (phase); lp = l; l = 3.93f * l * (1.0f - l); if (! (l > 0.001f && l < 0.999f)) l = 0.37f; }
            const float s = phase * phase * (3.0f - 2.0f * phase);
            outX = lerp (lp, l, s) * 2.0f - 1.0f;
            outY = l * 2.0f - 1.0f;
            return;
        }
        float t = std::min (seconds * hz * (type == 0 ? 1.2f : 6.0f), 0.6f);
        const float maxStep = type == 0 ? 0.01f : 0.03f;
        while (t > 0)
        {
            const float h = std::min (t, maxStep); t -= h;
            float dx, dy, dz;
            if (type == 0) { dx = 10.0f * (y - x); dy = x * (28.0f - z) - y; dz = x * y - 2.6667f * z; }
            else           { dx = -y - z; dy = x + 0.2f * y; dz = 0.2f + z * (x - 5.7f); }
            x += h * dx; y += h * dy; z += h * dz;
        }
        if (! std::isfinite (x + y + z) || std::abs (x) > 200) { reset(); if (type == 1) z = 0.5f; }
        outX = std::clamp (x * (type == 0 ? 0.052f : 0.09f), -1.0f, 1.0f);
        outY = std::clamp (type == 0 ? (z - 24.0f) * 0.045f : y * 0.09f, -1.0f, 1.0f);
    }
    float outX = 0, outY = 0;
private:
    float x = 0.1f, y = 0.2f, z = 20, l = 0.37f, lp = 0, phase = 0; int lastType = 0;
};
}
