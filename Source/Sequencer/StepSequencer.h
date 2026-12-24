#pragma once
#include "StepClock.h"
#include "PatternManager.h"
#include "../DSP/DspUtils.h"
#include "../Parameters/Parameters.h"

namespace strega
{
// Turns a running step counter into a position inside a pattern.
class PlayHead
{
public:
    void reset() { drunk = 0; }
    int position (int64_t k, int length, int dir, Rng& rng)
    {
        const int n = std::max (1, length); const int m = (int) (((k % n) + n) % n);
        switch (dir)
        {
            case 1: return n - 1 - m;
            case 2: { if (n < 2) return 0; const int s = 2 * n - 2, q = (int) (((k % s) + s) % s); return q < n ? q : s - q; }
            case 3: return rng.range (n);
            case 4: drunk = (drunk + rng.range (3) - 1 + n) % n; return drunk;
            default: return m;
        }
    }
private:
    int drunk = 0;
};

class StepSequencer
{
public:
    explicit StepSequencer (PatternStore& s) : store (s) {}
    void reset() { rng.seed (17); head.reset(); lastId = 0; base = 0; current = -1; for (auto& l : lanes) { l.head.reset(); l.value = l.target = 0; l.current = -1; } }

    void configure (const Values& p)
    {
        on = p[P::SeqOn] > 0.5f; pattern = (int) p[P::SeqPattern]; length = (int) p[P::SeqLength] + 1; dir = (int) p[P::SeqDir]; gate = p[P::SeqGate];
        transpose = (int) p[P::SeqTranspose] - 24; trig = (int) p[P::SeqTrig]; rec = p[P::SeqRec] > 0.5f;
        clock.set (divisionBeats ((int) p[P::SeqRate]), p[P::SeqSwing]);
        for (int i = 0; i < kNumLanes; ++i)
        {
            const float* q = p.data() + P::Lane1 + i * P::LaneStride; auto& l = lanes[(size_t) i];
            l.on = q[P::LaOn] > 0.5f; l.depth = q[P::LaDepth]; l.dir = (int) q[P::LaDir]; l.smooth = q[P::LaSmooth]; l.rec = q[P::LaRec] > 0.5f; l.clock.set (divisionBeats ((int) q[P::LaRate]), 0);
        }
    }
    void restart (double beat) { base = 0; clock.setOrigin (beat); head.reset(); for (auto& l : lanes) l.clock.setOrigin (beat); }
    void locate (double beat) { clock.locate (beat); for (auto& l : lanes) l.clock.locate (beat); }
    void resetOrigin() { clock.setOrigin (0); for (auto& l : lanes) l.clock.setOrigin (0); }

    // play: (note, velocity, startBeat, endBeat, id, slideFromId)
    template <typename Fn> void step (int64_t k, double beat, int keyOffset, int64_t& idCounter, Fn&& play)
    {
        std::array<int, kMaxSteps> order; int n = 0;                       // skipped steps take no time at all
        for (int i = 0; i < length; ++i) if (! store.get (pattern, i).skip) order[(size_t) n++] = i;
        if (n == 0) { current = -1; return; }
        const int idx = order[(size_t) head.position (k, n, dir, rng)];
        current = idx;
        const Step s = store.get (pattern, idx);
        stepMod = s.mod;
        if (! s.on || s.tie) { if (! s.tie) lastId = 0; return; }
        if (rng.uni() * 100.0f > (float) s.prob) { lastId = 0; return; }

        const double L = clock.length();
        double dur = std::min (1.0, s.gate * 0.01 * gate) * L; bool intoSlide = false;
        if (dir <= 2)
            for (int a = 1; a < n; ++a)                                     // look ahead: ties extend, a following slide needs an overlap
            {
                const Step q = store.get (pattern, order[(size_t) head.position (k + a, n, dir, rng)]);
                if (q.on && q.tie) { dur = (a + std::min (1.0, q.gate * 0.01 * gate)) * L; continue; }
                if (q.on && q.slide) { dur = (a + 0.05) * L; intoSlide = true; }
                break;
            }
        const int note = std::clamp (s.note + transpose + keyOffset, 0, 127);
        const float vel = (float) s.vel / 127.0f;
        const int r = std::max (1, s.ratchet);
        if (r > 1)
        {
            const double sub = L / r;
            for (int i = 0; i < r; ++i) play (note, vel * (1.0f - 0.1f * (float) i), beat + i * sub, beat + (i + std::min (0.9, (double) (s.gate * 0.01f * gate))) * sub, ++idCounter, (int64_t) 0);
            lastId = 0;
        }
        else { const int64_t id = ++idCounter; play (note, vel, beat, beat + std::max (0.01, dur), id, s.slide ? lastId : (int64_t) 0); lastId = intoSlide ? id : 0; }
    }

    void runLanes (double beat, float seconds, float modWheel, bool wheelMoved)
    {
        for (int i = 0; i < kNumLanes; ++i)
        {
            auto& l = lanes[(size_t) i]; int64_t k;
            while (l.on && l.clock.due (beat, k)) { l.current = l.head.position (k, length, l.dir, rng); }
            if (l.on && l.current >= 0)
            {
                if (l.rec && wheelMoved) store.setLane (pattern, i, l.current, modWheel * 2.0f - 1.0f);
                l.target = store.lane (pattern, i, l.current) * l.depth;
            }
            else l.target = 0;
            const float tau = l.smooth * l.smooth * 0.5f;
            l.value = tau < 0.0005f ? l.target : l.value + (l.target - l.value) * (1.0f - std::exp (-seconds / tau));
        }
    }
    double nextBoundary() const { double b = on ? clock.next() : 1.0e18; for (auto& l : lanes) if (l.on) b = std::min (b, l.clock.next()); return b; }

    // step entry: while running, notes land on the playing step; while stopped, they fill the pattern one after another
    void record (int note, float vel, bool running)
    {
        if (! rec) return;
        const int i = running && current >= 0 ? current : recCursor;
        Step s = store.get (pattern, i); s.on = true; s.tie = false; s.note = std::clamp (note - transpose, 0, 127); s.vel = (int) (vel * 127.0f); store.set (pattern, i, s);
        if (! running) recCursor = (recCursor + 1) % length;
    }
    void resetRecord() { recCursor = 0; }

    struct Lane { bool on = false, rec = false; float depth = 0, smooth = 0, value = 0, target = 0; int dir = 0, current = -1; StepClock clock; PlayHead head; };
    std::array<Lane, kNumLanes> lanes; StepClock clock;
    bool on = false, rec = false; int trig = 0, current = -1, length = 16, pattern = 0; float stepMod = 0;
private:
    PatternStore& store; PlayHead head; Rng rng; int dir = 0, transpose = 0, recCursor = 0; float gate = 1; int64_t lastId = 0, base = 0;
};
}
