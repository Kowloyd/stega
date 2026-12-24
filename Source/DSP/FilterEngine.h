#pragma once
#include "DspUtils.h"

namespace strega
{
// Topology-preserving state variable filter with a saturating band-pass state.
// The saturation is what makes self-oscillation settle at a musical level instead of growing.
class Svf
{
public:
    void reset() { s1 = s2 = 0; }
    static float gain (float hz, float sr) { return std::tan (kPi * std::clamp (hz, 10.0f, sr * 0.45f) / sr); }
    static float damping (float reso) { return 2.0f - 2.02f * reso; }

    void tick (float in, float g, float k)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2, v3 = in - s2;
        band = a1 * s1 + a2 * v3;
        low = s2 + a2 * s1 + a3 * v3;
        s1 = 4.0f * softClip ((2.0f * band - s1) * 0.25f);
        s2 = 2.0f * low - s2;
        high = in - k * band - low;
    }
    float low = 0, band = 0, high = 0;
private:
    float s1 = 0, s2 = 0;
};
}
