#pragma once
#include "DspUtils.h"

namespace strega
{
class DelayLine
{
public:
    void prepare (int maxSamples) { size_t n = 16; while (n < (size_t) maxSamples + 8) n <<= 1; buf.assign (n, 0.0f); mask = (int) n - 1; w = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    void write (float x) { w = (w + 1) & mask; buf[(size_t) w] = x; }
    float readInt (int d) const { return buf[(size_t) ((w - d) & mask)]; }
    float read (float d) const                                   // 4-point Hermite
    {
        d = std::clamp (d, 1.0f, (float) (mask - 4));
        const int i = (int) d; const float t = d - (float) i;
        const float a = readInt (i - 1), b = readInt (i), c = readInt (i + 1), e = readInt (i + 2);
        const float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2.0f * c - 0.5f * e, c3 = 0.5f * (e - a) + 1.5f * (b - c);
        return ((c3 * t + c2) * t + c1) * t + b;
    }
    int maxDelay() const { return mask - 4; }
private:
    std::vector<float> buf; int mask = 0, w = 0;
};

class PitchShifter                                               // two cross-faded reading heads
{
public:
    void prepare (double sr) { window = (float) (0.075 * sr); line.prepare ((int) window + 16); phase = 0; }
    void clear() { line.clear(); }
    float tick (float x, float ratio)
    {
        line.write (x);
        phase = frac (phase + (1.0f - ratio) / window);
        const float p2 = frac (phase + 0.5f), g = sin2pi (phase * 0.5f);
        return line.read (2.0f + phase * window) * g * g + line.read (2.0f + p2 * window) * (1.0f - g * g);
    }
private:
    DelayLine line; float phase = 0, window = 1;
};

class FrequencyShifter                                           // single side-band shift through a 90 degree phase network
{
public:
    void reset() { a = {}; b = {}; d = 0; }
    float tick (float x, float cosv, float sinv)
    {
        static constexpr float ca[] { 0.4794008750f, 0.8762184935f, 0.9765975895f, 0.9974992559f };
        static constexpr float cb[] { 0.1617584983f, 0.7330289323f, 0.9453497003f, 0.9905991570f };
        float i = x, q = x;
        for (int n = 0; n < 4; ++n) { i = a[(size_t) n].tick (i, ca[n]); q = b[(size_t) n].tick (q, cb[n]); }
        const float id = d; d = i;
        return id * cosv + q * sinv;
    }
private:
    struct Ap { float x1 = 0, x2 = 0, y1 = 0, y2 = 0; float tick (float x, float c) { const float y = c * (x + y2) - x2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; } };
    std::array<Ap, 4> a {}, b {}; float d = 0;
};

class Allpass
{
public:
    void prepare (int n) { line.prepare (n + 64); len = (float) n; }
    void clear() { line.clear(); }
    float tick (float x, float g, float mod = 0) { const float z = line.read (len + mod); const float v = x + g * z; line.write (v); return z - g * v; }
private:
    DelayLine line; float len = 1;
};
}
