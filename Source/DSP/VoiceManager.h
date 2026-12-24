#pragma once
#include "Voice.h"

namespace strega
{
// Allocation of the 16 keyboard voices. Drones never come through here.
class VoiceManager
{
public:
    void prepare (double srOs) { for (int i = 0; i < kNumVoices; ++i) voices[(size_t) i].prepare (i, srOs); stackN = 0; clock = 1; lastPitch = -1; }
    void killAll() { for (auto& v : voices) v.kill(); stackN = 0; }

    void configure (const Values& p)
    {
        const int m = (int) p[P::VoiceMode];
        if (m != mode) { releaseAll(); mode = m; }
        uniVoices = (int) p[P::UniVoices] + 2; glide = p[P::Glide]; legatoGlide = p[P::GlideMode] > 0.5f; priority = (int) p[P::Priority];
    }

    void noteOn (int note, float vel, int64_t id, NoteOrigin origin)
    {
        const bool anyHeld = std::any_of (voices.begin(), voices.end(), [&] (const Voice& v) { return v.active() && v.held && v.origin == origin; });
        const float from = glide > 0.001f && lastPitch >= 0 && (! legatoGlide || anyHeld) ? lastPitch : -1.0f;
        lastPitch = (float) note; ++clock;

        if (mode == 1)                                        // mono: one voice for live playing, one for the sequencer
        {
            if (origin == NoteOrigin::Live) push (note, vel, id);
            Voice& v = voices[origin == NoteOrigin::Live ? 0 : 1];
            if (v.active() && v.held) v.change (note, vel, id, clock, ! legatoGlide);
            else v.start (note, vel, id, origin, from, 0, 1, clock);
            newest = &v; return;
        }
        const int n = mode == 2 ? uniVoices : 1;
        for (int i = 0; i < n; ++i)
        {
            Voice& v = allocate (origin);
            v.start (note, vel, id, origin, from, n > 1 ? 2.0f * (float) i / (float) (n - 1) - 1.0f : 0.0f, n, clock);
            newest = &v;
        }
    }
    void slide (int64_t fromId, int note, float vel, int64_t id, NoteOrigin origin)
    {
        bool found = false; ++clock;
        for (auto& v : voices) if (v.active() && v.id == fromId) { v.change (note, vel, id, clock, false); v.slideTime = 0.08f; found = true; }
        lastPitch = (float) note;
        if (! found) noteOn (note, vel, id, origin);
    }
    void noteOff (int64_t id, bool sustain)
    {
        if (mode == 1)
        {
            const bool top = stackN > 0 && stack[(size_t) (stackN - 1)].id == id;
            pop (id);
            Voice& v = voices[0];
            if (v.id == id && top && stackN > 0) { const auto& s = stack[(size_t) (stackN - 1)]; v.change (s.note, s.vel, s.id, ++clock, false); lastPitch = (float) s.note; return; }
        }
        for (auto& v : voices)
            if (v.active() && v.held && v.id == id) { if (sustain) v.pedal = true; else v.release(); }
    }
    void pedalUp() { for (auto& v : voices) if (v.pedal) v.release(); }
    void releaseAll() { for (auto& v : voices) if (v.active()) v.release(); stackN = 0; }
    void polyPressure (int note, float p) { for (auto& v : voices) if (v.active() && v.note == note) v.pressure = p; }

    int activeCount() const { int n = 0; for (auto& v : voices) n += v.active(); return n; }
    const Voice* newestVoice() const { return newest != nullptr && newest->active() ? newest : nullptr; }

    void render (const GlobalContext& c, float* l, float* r, const float* ext)
    {
        for (auto& v : voices)
            if (v.active())
            {
                v.update (c, v.slideTime > 0 ? v.slideTime : glide);
                v.render (l, r, ext, c.samples);
            }
    }

    struct SlidingVoice : Voice { float slideTime = 0; };
    std::array<SlidingVoice, kNumVoices> voices;

private:
    // free voice -> oldest releasing voice -> oldest held voice, respecting the live/sequencer priority
    Voice& allocate (NoteOrigin origin)
    {
        for (auto& v : voices) if (! v.active()) { v.slideTime = 0; return v; }
        SlidingVoice* best = nullptr; int64_t bestScore = INT64_MAX;
        for (auto& v : voices)
        {
            int64_t score = (int64_t) v.age;
            if (v.held) score += int64_t (1) << 40;
            const bool protectedVoice = (priority == 1 && v.origin == NoteOrigin::Live && origin != NoteOrigin::Live)
                                     || (priority == 2 && v.origin == NoteOrigin::Sequencer && origin != NoteOrigin::Sequencer);
            if (protectedVoice && v.held) score += int64_t (1) << 50;
            if (score < bestScore) { bestScore = score; best = &v; }
        }
        best->slideTime = 0;
        return *best;
    }
    struct Held { int note; float vel; int64_t id; };
    void push (int n, float v, int64_t id) { if (stackN == (int) stack.size()) { std::move (stack.begin() + 1, stack.end(), stack.begin()); --stackN; } stack[(size_t) stackN++] = { n, v, id }; }
    void pop (int64_t id) { for (int i = 0; i < stackN; ++i) if (stack[(size_t) i].id == id) { std::move (stack.begin() + i + 1, stack.begin() + stackN, stack.begin() + i); --stackN; return; } }

    std::array<Held, 32> stack {}; int stackN = 0;
    Voice* newest = nullptr;
    uint64_t clock = 1; int mode = 0, uniVoices = 4, priority = 0; float glide = 0, lastPitch = -1; bool legatoGlide = false;
};
}
