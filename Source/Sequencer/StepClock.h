#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace strega
{
// Finds step boundaries on a beat grid, with swing. The engine splits its blocks exactly on them.
class StepClock
{
public:
    void set (double lengthBeats, float swingAmount) { if (lengthBeats != len) { len = lengthBeats; dirty = true; } swing = swingAmount; }
    void locate (double beat) { k = (int64_t) std::ceil ((beat - origin) / len - 1.0e-6); dirty = false; }
    void setOrigin (double b) { origin = b; locate (b); }
    double boundary (int64_t i) const { return origin + (double) i * len + ((i & 1) ? swing * 0.5 * len : 0.0); }
    double next() const { return boundary (k); }
    bool due (double beat, int64_t& index)
    {
        if (dirty) locate (beat);
        if (beat < boundary (k) - 1.0e-9) return false;
        index = k++; return true;
    }
    double length() const { return len; }
private:
    double len = 0.25, origin = 0; float swing = 0; int64_t k = 0; bool dirty = true;
};

struct NoteEvent { double beat = 0; int note = 0; float vel = 0; int64_t id = 0, slideFrom = 0; bool on = false; };

// Small fixed queue of future note events, in beats
class EventQueue
{
public:
    void add (const NoteEvent& e) { if (n < (int) q.size()) q[(size_t) n++] = e; }
    double next() const { double b = 1.0e18; for (int i = 0; i < n; ++i) b = std::min (b, q[(size_t) i].beat); return b; }
    template <typename Fn> void run (double beat, Fn&& fn)
    {
        for (;;)                                                  // offs before ons at the same instant
        {
            int best = -1;
            for (int i = 0; i < n; ++i)
                if (q[(size_t) i].beat <= beat + 1.0e-9 && (best < 0 || q[(size_t) i].beat < q[(size_t) best].beat - 1.0e-9 || (std::abs (q[(size_t) i].beat - q[(size_t) best].beat) <= 1.0e-9 && ! q[(size_t) i].on && q[(size_t) best].on))) best = i;
            if (best < 0) return;
            const NoteEvent e = q[(size_t) best]; q[(size_t) best] = q[(size_t) --n]; fn (e);
        }
    }
    template <typename Fn> void flush (Fn&& fn) { for (int i = 0; i < n; ++i) if (! q[(size_t) i].on) fn (q[(size_t) i]); n = 0; }
    int size() const { return n; }
    bool nearlyFull() const { return n > (int) q.size() - 80; }
private:
    std::array<NoteEvent, 320> q {}; int n = 0;
};
}
