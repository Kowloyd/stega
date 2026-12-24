#pragma once
#include "StepClock.h"
#include "../DSP/DspUtils.h"
#include "../Parameters/Parameters.h"

namespace strega
{
class Arpeggiator
{
public:
    void reset() { n = 0; physical = 0; counter = 0; rng.seed (21); }
    bool enabled = false;

    void configure (const Values& p)
    {
        enabled = p[P::ArpOn] > 0.5f; mode = (int) p[P::ArpMode]; reverse = p[P::ArpDir] > 0.5f; gate = p[P::ArpGate]; oct = (int) p[P::ArpOct] + 1;
        const bool h = p[P::ArpHold] > 0.5f, l = p[P::ArpLatch] > 0.5f;
        if ((hold || latch) && ! h && ! l) dropReleased();
        hold = h; latch = l;
        static constexpr float lens[] { 0.5f, 1, 2, 3, 4 }; len = lens[(int) p[P::ArpLen]]; velAmt = p[P::ArpVel]; prob = p[P::ArpProb];
        ratchet = (int) p[P::ArpRatchet] + 1; repeat = (int) p[P::ArpRepeat] + 1; random = p[P::ArpRandom]; pattern = (int) p[P::ArpPattern];
        clock.set (divisionBeats ((int) p[P::ArpRate]), p[P::ArpSwing]);
    }
    // returns true if this is the first key of a new phrase
    bool keyDown (int note, float vel)
    {
        const bool fresh = n == 0;
        if (latch && physical == 0) { n = 0; counter = 0; }                                       // latch: a new chord replaces the old one
        for (int i = 0; i < n; ++i) if (held[(size_t) i].note == note) { if (! held[(size_t) i].down) { held[(size_t) i].down = true; ++physical; } return false; }
        if (n < (int) held.size()) { held[(size_t) n++] = { note, vel, true }; ++physical; }
        if (fresh) counter = 0;
        return fresh;
    }
    void keyUp (int note, bool pedal)
    {
        for (int i = 0; i < n; ++i) if (held[(size_t) i].note == note && held[(size_t) i].down)
        {
            held[(size_t) i].down = false; physical = std::max (0, physical - 1);
            if (! hold && ! latch && ! pedal) remove (i);                                          // hold: keys pile up until switched off
            return;
        }
    }
    void dropReleased() { for (int i = n; --i >= 0;) if (! held[(size_t) i].down) remove (i); }
    void clearKeys() { n = 0; physical = 0; }
    int heldCount() const { return n; }

    // Schedules all events of one step. play: (note, velocity, startBeat, endBeat)
    template <typename Fn> void step (double beat, Fn&& play)
    {
        if (n == 0) return;
        const bool sounding = rng.uni() <= prob;
        std::array<Held, 32> s; for (int i = 0; i < n; ++i) s[(size_t) i] = held[(size_t) i];
        if (mode != 3) std::sort (s.begin(), s.begin() + n, [] (const Held& a, const Held& b) { return a.note < b.note; });
        const int total = mode == 5 ? oct : n * oct;
        const int64_t c = counter++ / repeat;
        auto wrap = [] (int64_t x, int m) { return (int) (((x % m) + m) % m); };
        const int64_t t = reverse ? -c - 1 : c;
        int note = 0; float vel = 0;
        auto pick = [&] (int i) { const auto& h = s[(size_t) (i % n)]; note = h.note + 12 * (i / n); vel = h.vel; };
        switch (mode)
        {
            case 0: case 3: pick (wrap (t, total)); break;
            case 1: pick (total - 1 - wrap (t, total)); break;
            case 2: { const int span = std::max (1, 2 * total - 2), q = wrap (t, span); pick (q < total ? q : span - q); break; }
            case 4: pick (rng.range (total)); break;
            case 5: break;
            case 6: { const int q = wrap (t, n * std::max (2, oct)), o = std::max (2, oct); const auto& h = s[(size_t) (q / o)]; note = h.note + 12 * (q % o); vel = h.vel; break; }
            default:
            {
                static constexpr int pat[8][8] { { 0,2,1,3,0,2,1,3 }, { 0,0,1,2,0,0,1,2 }, { 0,1,0,2,0,3,0,2 }, { 0,1,2,3,4,3,2,1 }, { 0,-1,0,1,2,-1,2,3 }, { 0,-1,-1,1,-1,-1,2,-1 }, { 0,2,1,3,2,4,3,5 }, { 0,3,2,1,3,2,4,1 } };
                const int q = pat[pattern][wrap (t, 8)];
                if (q < 0) return;
                pick (q % total);
            }
        }
        if (! sounding) return;
        if (random > 0 && mode != 5 && rng.uni() < random * 0.6f) { pick (rng.range (n)); if (rng.uni() < 0.4f) note += 12; }
        const double L = clock.length(), sub = L / ratchet;
        for (int r = 0; r < ratchet; ++r)
        {
            const double st = beat + r * sub, en = st + std::max (0.01, (double) (gate * (ratchet > 1 ? 1.0f : len)) * sub);
            auto v = [&] (float raw) { return std::clamp (lerp (0.75f, raw, velAmt) * (1.0f - random * 0.5f * rng.uni()) * (1.0f - 0.12f * (float) r), 0.05f, 1.0f); };
            if (mode == 5) for (int i = 0; i < n; ++i) play (std::min (127, s[(size_t) i].note + 12 * wrap (t, oct)), v (s[(size_t) i].vel), st, en);
            else play (std::min (127, note), v (vel), st, en);
        }
    }
    StepClock clock;
    int64_t position() const { return counter; }
private:
    struct Held { int note = 0; float vel = 0; bool down = false; };
    void remove (int i) { std::move (held.begin() + i + 1, held.begin() + n, held.begin() + i); --n; }
    std::array<Held, 32> held {}; int n = 0, physical = 0; int64_t counter = 0; Rng rng;
    int mode = 0, oct = 1, ratchet = 1, repeat = 1, pattern = 0; bool reverse = false, hold = false, latch = false; float gate = 0.5f, len = 1, velAmt = 1, prob = 1, random = 0;
};
}
