#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace strega
{
constexpr float kPi = 3.14159265358979f, kTwoPi = 6.28318530717959f;

// inline floor: std::floor is a library call on baseline x86-64 and dominates an oscillator loop
inline float fastFloor (float x) { const float t = (float) (int) x; return t - (x < t ? 1.0f : 0.0f); }
inline float frac (float x) { return x - fastFloor (x); }
inline float lerp (float a, float b, float t) { return a + (b - a) * t; }
inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }

// sin(2*pi*x) for any x, max error about 2e-6
inline float sin2pi (float x)
{
    x -= fastFloor (x + 0.5f);                 // -0.5 .. 0.5
    if (x > 0.25f) x = 0.5f - x; else if (x < -0.25f) x = -0.5f - x;
    const float y = x * kTwoPi, y2 = y * y;
    return y * (1.0f + y2 * (-1.6666667e-1f + y2 * (8.3333310e-3f + y2 * (-1.9840874e-4f + y2 * 2.7525562e-6f))));
}
inline float cos2pi (float x) { return sin2pi (x + 0.25f); }

// tanh-like saturator, strictly bounded to +-1
inline float softClip (float x)
{
    x = std::clamp (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

struct Rng                                       // xorshift, deterministic and allocation free
{
    uint32_t s = 0x9E3779B9u;
    void seed (uint32_t v) { s = v * 2654435761u ^ 0x5bd1e995u; if (s == 0) s = 1; for (int i = 0; i < 4; ++i) next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }     // 0..1
    float bi()  { return uni() * 2.0f - 1.0f; }
    int range (int n) { return n > 0 ? (int) (next() % (uint32_t) n) : 0; }
};

struct Ramp                                      // linear interpolation across one control tick
{
    float v = 0, d = 0;
    void to (float target, float invN) { d = (target - v) * invN; }
    float next() { return v += d; }
    void snap (float t) { v = t; d = 0; }
};

struct DcBlock
{
    float x1 = 0, y1 = 0, r = 0.9987f;
    void setRate (double sr) { r = 1.0f - (float) (2.0 * 3.14159265 * 8.0 / sr); }
    float operator() (float x) { y1 = x - x1 + r * y1; x1 = x; return y1; }
    void reset() { x1 = y1 = 0; }
};

struct OnePole
{
    float z = 0, a = 1;
    void setCutoff (float hz, float sr) { a = 1.0f - std::exp (-kTwoPi * std::min (hz, sr * 0.49f) / sr); }
    float lp (float x) { return z += a * (x - z); }
    void reset() { z = 0; }
};

// 47-tap linear-phase half-band decimator (2x -> 1x), about 80 dB stop band
class HalfbandDecimator
{
public:
    static constexpr int kTaps = 47, kLatency = 12;
    HalfbandDecimator()
    {
        const int c = kTaps / 2;
        double sum = 0;
        for (int i = 0; i < kTaps; ++i)
        {
            const int n = i - c;
            const double sinc = n == 0 ? 0.5 : std::sin (3.14159265358979 * n * 0.5) / (3.14159265358979 * n);
            const double t = (double) i / (kTaps - 1), w = 2 * 3.14159265358979 * t;
            h[(size_t) i] = (float) (sinc * (0.35875 - 0.48829 * std::cos (w) + 0.14128 * std::cos (2 * w) - 0.01168 * std::cos (3 * w)));
            sum += h[(size_t) i];
        }
        for (auto& x : h) x /= (float) sum;
        reset();
    }
    void reset() { z.fill (0); pos = 0; }
    float process (float a, float b)
    {
        push (a); push (b);
        const float* p = z.data() + pos;         // doubled buffer: p[0..kTaps-1] is oldest..newest
        const int c = kTaps / 2;
        float acc = h[(size_t) c] * p[c];
        for (int i = 0; i < c; i += 2) acc += h[(size_t) i] * (p[i] + p[kTaps - 1 - i]);   // every other tap is zero
        return acc;
    }
private:
    void push (float x) { z[(size_t) pos] = z[(size_t) (pos + kTaps)] = x; if (++pos == kTaps) pos = 0; }
    std::array<float, kTaps> h {};
    std::array<float, 2 * kTaps> z {};
    int pos = 0;
};
}
