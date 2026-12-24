#include "Engine.h"
#if defined(__SSE__) || defined(_M_X64)
 #include <xmmintrin.h>
#endif

namespace strega
{
namespace
{
struct FlushDenormals
{
   #if defined(__SSE__) || defined(_M_X64)
    unsigned old = _mm_getcsr();
    FlushDenormals()  { _mm_setcsr (old | 0x8040); }
    ~FlushDenormals() { _mm_setcsr (old); }
   #elif defined(__aarch64__)
    uint64_t old = 0;
    FlushDenormals()  { asm volatile ("mrs %0, fpcr" : "=r" (old)); const uint64_t v = old | (1ull << 24); asm volatile ("msr fpcr, %0" : : "r" (v)); }
    ~FlushDenormals() { asm volatile ("msr fpcr, %0" : : "r" (old)); }
   #endif
};
}

Engine::Engine() { target = targetNorm = norm = smoothed = values = defaultValues(); for (int i = 0; i < P::Count; ++i) if (params()[(size_t) i].kind == Kind::Float) floats.push_back (i); modDests(); prepare (48000, 512); }

void Engine::prepare (double rate, int)
{
    sr = rate; os = rate < 80000 ? 2 : 1; tickSize = std::clamp ((int) std::lround (rate / 3000.0), 8, (int) kMaxTick);
    voices.prepare (sr * os); drones.prepare(); time.prepare (sr); agit.prepare (sr); routing.prepare (sr); fx.prepare (sr);
    for (auto& d : dc) d.setRate (sr);
    reset();
}
void Engine::reset()
{
    voices.killAll(); time.clear(); arp.reset(); seq.reset(); arpQ = {}; seqQ = {}; for (auto& d : dec) d.reset(); for (auto& d : dc) d.reset(); fbRing.fill (0); fbLast = 0;
    keyIsDown.fill (false); keysDown = 0; sustain = false; bend = pressure = 0; expression = 1; first = true; level = 0; beat = 0; seqWasRunning = false; sources.fill (0);
}
void Engine::allNotesOff() { voices.releaseAll(); arp.clearKeys(); arpQ = {}; seqQ = {}; keyIsDown.fill (false); keysDown = 0; sustain = false; }

void Engine::playNote (const NoteEvent& e)
{
    const bool isSeq = e.id & (int64_t (1) << 62); const auto o = isSeq ? NoteOrigin::Sequencer : NoteOrigin::Live;
    if (! e.on) { voices.noteOff (e.id, false); return; }
    if (e.slideFrom != 0) voices.slide (e.slideFrom, e.note, e.vel, e.id, o); else voices.noteOn (e.note, e.vel, e.id, o);
    agit.noteOn (values);
}
void Engine::keyDown (int note, float vel)
{
    lastKey = holdKey = note;
    if (! keyIsDown[(size_t) note]) { keyIsDown[(size_t) note] = true; ++keysDown; }
    seq.record (note, vel, seq.on && clockRunning);
    if (seq.on && seq.trig == 1) return;                                                  // the keyboard only transposes the sequence
    if (arp.enabled) { if (arp.keyDown (note, vel) && ! wasHostPlaying) arp.clock.setOrigin (beat); return; }
    if (liveId[(size_t) note] != 0) voices.noteOff (liveId[(size_t) note], false);        // same key again: let the old one ring out
    liveId[(size_t) note] = ++idCounter;
    playNote ({ beat, note, vel, idCounter, 0, true });
}
void Engine::keyUp (int note)
{
    if (keyIsDown[(size_t) note]) { keyIsDown[(size_t) note] = false; --keysDown; }
    arp.keyUp (note, sustain);
    if (liveId[(size_t) note] != 0) { voices.noteOff (liveId[(size_t) note], sustain); if (! sustain) liveId[(size_t) note] = 0; }
}
void Engine::handleMidi (const MidiEvent& m)
{
    const int type = m.status & 0xF0; const float v = (float) m.d2 / 127.0f;
    telemetry.midiCount.fetch_add (1, std::memory_order_relaxed);
    switch (type)
    {
        case 0x90: if (m.d2 > 0) { keyDown (m.d1 & 127, v); break; } [[fallthrough]];
        case 0x80: keyUp (m.d1 & 127); break;
        case 0xA0: voices.polyPressure (m.d1, v); break;
        case 0xD0: pressure = (float) m.d1 / 127.0f; break;
        case 0xE0: bend = ((float) (m.d1 | (m.d2 << 7)) - 8192.0f) / 8192.0f; break;
        case 0xB0:
            switch (m.d1)
            {
                case 1:  modWheel = v; wheelMoved = true; break;
                case 11: expression = v; break;
                case 64: { const bool s = m.d2 >= 64; if (sustain && ! s) { voices.pedalUp(); arp.dropReleased(); for (size_t i = 0; i < 128; ++i) if (! keyIsDown[i]) liveId[i] = 0; } sustain = s; break; }
                case 120: voices.killAll(); [[fallthrough]];
                case 123: allNotesOff(); break;
                default: break;
            }
            break;
        default: break;
    }
}

void Engine::process (const float* in, float* left, float* right, int num, const MidiEvent* ev, int numEv, const Transport& tr)
{
    const FlushDenormals guard;
    const auto& defs = params();
    for (int i = 0; i < P::Count; ++i)
        if (in[i] != target[(size_t) i] || first)
        {
            const float v = std::isfinite (in[i]) ? std::clamp (in[i], defs[(size_t) i].min, defs[(size_t) i].max) : defs[(size_t) i].def;
            target[(size_t) i] = v; targetNorm[(size_t) i] = defs[(size_t) i].toNorm (v);
            if (first || defs[(size_t) i].kind != Kind::Float) { norm[(size_t) i] = targetNorm[(size_t) i]; smoothed[(size_t) i] = values[(size_t) i] = v; }
        }
    first = false;
    matrix.compile (target); voices.configure (target); arp.configure (target); seq.configure (target);

    // ---- clock: host position when the host plays, otherwise a free-running beat counter
    const int source = (int) target[P::ClockSource];
    const bool host = source != 2 && tr.hasHost && tr.playing;
    bpm = std::clamp (source == 2 || ! tr.hasHost ? target[P::InternalBpm] : (float) tr.bpm, 20.0f, 400.0f);
    clockRunning = source == 1 && tr.hasHost ? tr.playing : true;
    auto stopScheduled = [&] { arpQ.flush ([&] (const NoteEvent& e) { playNote (e); }); seqQ.flush ([&] (const NoteEvent& e) { playNote (e); }); };
    if (host && (! wasHostPlaying || std::abs (tr.ppq - beat) > 0.02)) { stopScheduled(); beat = tr.ppq; arp.clock.setOrigin (0); arp.clock.locate (beat); if (seq.trig == 0) { seq.resetOrigin(); } seq.locate (beat); }
    else if (host) beat = tr.ppq;
    if (! clockRunning && wasHostPlaying) stopScheduled();
    wasHostPlaying = host;
    const double perSample = bpm / 60.0 / sr;

    peakL *= 0.9f; peakR *= 0.9f;
    int pos = 0, e = 0;
    while (pos < num)
    {
        while (e < numEv && ev[e].sample <= pos) handleMidi (ev[e++]);

        const bool gated = seq.trig != 0 && keysDown == 0 && ! sustain;
        const bool seqRuns = clockRunning && seq.on && ! gated;
        if (seqRuns && ! seqWasRunning) { if (host && seq.trig == 0) seq.locate (beat); else seq.restart (beat); }
        if (! seqRuns && seqWasRunning) { seqQ.flush ([&] (const NoteEvent& x) { playNote (x); }); seq.current = -1; if (! seq.on) seq.resetRecord(); }
        seqWasRunning = seqRuns;

        int n = std::min (num - pos, tickSize);
        if (e < numEv) n = std::min (n, ev[e].sample - pos);
        if (clockRunning)
        {
            auto offs = [&] (const NoteEvent& x) { playNote (x); };
            int64_t k;
            while (arp.clock.due (beat, k))
                if (arp.enabled && ! arpQ.nearlyFull())
                    arp.step (beat, [&] (int note, float vel, double st, double en) { const int64_t id = (++idCounter) | (int64_t (1) << 61); arpQ.add ({ st, note, vel, id, 0, true }); arpQ.add ({ en, note, 0, id, 0, false }); });
            while (seqRuns && seq.clock.due (beat, k))
                if (! seqQ.nearlyFull())
                    seq.step (k, beat, seq.trig != 0 ? holdKey - 60 : 0, idCounter, [&] (int note, float vel, double st, double en, int64_t id, int64_t from)
                    { const int64_t tag = int64_t (1) << 62; seqQ.add ({ st, note, vel, id | tag, from != 0 ? (from | tag) : 0, true }); seqQ.add ({ en, note, 0, id | tag, 0, false }); });
            seqQ.run (beat, offs); arpQ.run (beat, offs);
            const double next = std::min ({ arp.enabled ? arp.clock.next() : 1.0e18, seqRuns ? seq.nextBoundary() : 1.0e18, arpQ.next(), seqQ.next() });
            if (next < 1.0e17) n = std::clamp ((int) std::ceil ((next - beat) / perSample - 1.0e-6), 1, n);
        }
        n = std::max (1, n);
        tick (left + pos, right + pos, n);
        if (clockRunning) beat += n * perSample;
        pos += n;
    }
    while (e < numEv) handleMidi (ev[e++]);

    auto& t = telemetry; const auto rx = std::memory_order_relaxed;
    t.peakL.store (peakL, rx); t.peakR.store (peakR, rx); t.reduction.store (fx.gr, rx); t.voices.store (voices.activeCount(), rx); t.seqStep.store (seq.current, rx); t.bpm.store ((int) std::lround (bpm), rx);
    for (size_t i = 0; i < kNumLanes; ++i) t.laneStep[i].store (seq.lanes[i].on ? seq.lanes[i].current : -1, rx);
    for (size_t i = 0; i < kNumSources; ++i) t.sources[i].store (sources[i], rx);
    uint64_t mask[2] {}; for (auto& v : voices.voices) if (v.active() && (v.held || v.pedal) && v.note >= 0) mask[v.note >> 6] |= uint64_t (1) << (v.note & 63);
    t.notes[0].store (mask[0], rx); t.notes[1].store (mask[1], rx);
}

void Engine::tick (float* l, float* r, int n)
{
    const auto& defs = params(); const float seconds = (float) (n / sr);
    const float a = 1.0f - std::exp (-seconds / 0.012f);                                    // 12 ms parameter smoothing in the normalised domain
    for (int i : floats)
    {
        const auto u = (size_t) i; const float d = targetNorm[u] - norm[u];
        if (d == 0) { values[u] = smoothed[u]; continue; }
        if (std::abs (d) < 1.0e-5f) { norm[u] = targetNorm[u]; smoothed[u] = target[u]; }
        else { norm[u] += d * a; smoothed[u] = defs[u].fromNorm (norm[u]); }
        values[u] = smoothed[u];
    }

    // ---- modulation sources; per-voice sources reach global destinations from the newest voice
    matrix.runGlobal (sources, [&] (int p, float sum) { values[(size_t) p] = defs[(size_t) p].fromNorm (norm[(size_t) p] + sum); });
    seq.runLanes (beat, seconds, modWheel, wheelMoved); wheelMoved = false;
    if (const auto* v = voices.newestVoice()) for (int s : { SrcEnv1, SrcEnv2, SrcEnv3, SrcEnv4, SrcVelocity, SrcKey, SrcNoteRandom, SrcOsc3 }) sources[(size_t) s] = v->src[(size_t) s];
    else for (int s : { SrcEnv1, SrcEnv2, SrcEnv3, SrcEnv4, SrcOsc3 }) sources[(size_t) s] = 0;
    agit.updateSources (values, bpm, seconds, level, sample, sources);
    sources[SrcAftertouch] = pressure; sources[SrcModWheel] = modWheel; sources[SrcExpression] = expression; sources[SrcBend] = bend;
    for (size_t i = 0; i < kNumLanes; ++i) sources[(size_t) SrcLane1 + i] = seq.lanes[i].value;
    sources[SrcStepMod] = seq.current >= 0 ? seq.stepMod : 0.0f;

    // ---- keyboard voices and drones, oversampled
    const int m = n * os; const float srOs = (float) (sr * os);
    for (auto& b : bus) std::fill (b.begin(), b.begin() + m, 0.0f);
    for (int i = 0; i < n; ++i) { const float x = fbRing[(size_t) ((fbW + i - kFbDelay) & 255)]; for (int o = 0; o < os; ++o) ext[(size_t) (i * os + o)] = os == 1 ? x : (o == 0 ? 0.5f * (fbLast + x) : x); fbLast = x; }
    const GlobalContext ctx { &values, &norm, &matrix, &sources, seconds, m, srOs, bend * values[P::BendRange], values[P::MasterTune] };
    voices.render (ctx, bus[0].data(), bus[1].data(), ext.data());
    drones.render (values, sources, values[P::MasterTune], seconds, m, srOs, bus[2].data(), bus[3].data(), bus[4].data(), bus[5].data());

    // ---- module routing, effects, output
    time.update (values, bpm, seconds, n); agit.updateProcessor (values, seconds, n); routing.update (values, seconds, n); fx.update (values, bpm, seconds, n);
    master.to (dbToGain (values[P::MasterVol] + values[P::PresetGain]) * expression, 1.0f / (float) n);
    float acc = 0;
    for (int i = 0; i < n; ++i)
    {
        std::array<float, 6> x;
        for (size_t b = 0; b < 6; ++b) x[b] = os == 2 ? dec[b].process (bus[b][(size_t) (2 * i)], bus[b][(size_t) (2 * i + 1)]) : bus[b][(size_t) i];
        float yl, yr;
        fbRing[(size_t) (fbW & 255)] = routing.tick (x[0], x[1], x[2], x[3], x[4], x[5], time, agit, yl, yr); fbW = (fbW + 1) & 255;
        acc += std::abs (yl) + std::abs (yr); sample = yl;
        fx.tick (yl, yr);
        const float g = master.next();
        yl = dc[0] (yl) * g; yr = dc[1] (yr) * g;
        fx.limit (yl, yr);
        l[i] = yl; r[i] = yr;
        peakL = std::max (peakL, std::abs (yl)); peakR = std::max (peakR, std::abs (yr));
    }
    level = acc / (float) (2 * n);
}
}
