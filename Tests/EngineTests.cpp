// Engine tests. No framework, no JUCE: every check prints one line and the exit code counts the failures.
#include "DSP/Engine.h"
#include "Presets/FactoryPresets.h"
#include "Presets/Randomizer.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <new>
#include <set>

static std::atomic<long> gAllocations { 0 }; static thread_local bool gWatch = false;
void* operator new (std::size_t n) { if (gWatch) ++gAllocations; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { if (gWatch) ++gAllocations; std::free (p); }
void operator delete (void* p, std::size_t) noexcept { if (gWatch) ++gAllocations; std::free (p); }

using namespace strega;
static constexpr double kPiD = 3.14159265358979323846;
static int failures = 0, checks = 0;
static void check (bool ok, const char* what, double got = 0) { ++checks; if (! ok) ++failures; std::printf ("%s  %s  (%g)\n", ok ? " ok " : "FAIL", what, got); }

struct Rig
{
    Engine e; Values v = defaultValues(); double sr; int block; Transport t; std::vector<float> l, r; std::vector<MidiEvent> queue; float peak = 0; bool finite = true; std::vector<float> rec;
    explicit Rig (double rate = 48000, int b = 256) : sr (rate), block (b) { e.prepare (rate, b); l.resize ((size_t) b); r.resize ((size_t) b); v[P::FxReverbOn] = 0; v[P::TimeOn] = 0; v[P::AgitOn] = 0; v[P::Drift] = 0; v[P::Instability] = 0; v[P::FxLimitOn] = 0; v[P::MasterVol] = 0; }
    void midi (int s, int d1, int d2, int at = 0) { queue.push_back ({ at, (uint8_t) s, (uint8_t) d1, (uint8_t) d2 }); }
    void on (int n, int vel = 100, int at = 0) { midi (0x90, n, vel, at); } void off (int n, int at = 0) { midi (0x80, n, 0, at); }
    void run (double seconds, const std::function<void (Rig&)>& each = {})
    {
        for (int left = (int) (seconds * sr); left > 0; left -= block)
        {
            const int n = std::min (block, left); e.process (v.data(), l.data(), r.data(), n, queue.data(), (int) queue.size(), t); queue.clear(); if (t.playing) t.ppq += n / sr * t.bpm / 60.0;
            for (int i = 0; i < n; ++i) { finite = finite && std::isfinite (l[(size_t) i]) && std::isfinite (r[(size_t) i]); peak = std::max ({ peak, std::abs (l[(size_t) i]), std::abs (r[(size_t) i]) }); rec.push_back (0.5f * (l[(size_t) i] + r[(size_t) i])); } if (each) each (*this);
        }
    }
    float rms (double from, double to) const { double a = 0; size_t x = (size_t) (from * sr), y = std::min (rec.size(), (size_t) (to * sr)); for (size_t i = x; i < y; ++i) a += rec[i] * rec[i]; return (float) std::sqrt (a / (double) std::max<size_t> (1, y - x)); }
};
static double toneAt (const std::vector<float>& x, size_t from, size_t n, double hz, double sr) { double a = 0, b = 0; for (size_t i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * kPiD * (double) i / (double) n), p = 2 * kPiD * hz * (double) i / sr; a += w * x[from + i] * std::cos (p); b += w * x[from + i] * std::sin (p); } return 4 * std::sqrt (a * a + b * b) / (double) n; }
static void single (Values& v, int wave) { v[P::Osc1 + (int) P::OscWave] = (float) wave; v[P::Osc1 + (int) P::OscLevel] = 1; v[P::Osc2 + (int) P::OscLevel] = 0; v[P::Osc3 + (int) P::OscLevel] = 0; v[P::SubLevel] = 0; v[P::Drive] = 0; v[P::Cutoff] = 20000; v[P::FiltEnv] = 0; v[P::FiltKey] = 0; v[P::Reso] = 0; v[P::FiltDrive] = 0; v[P::StereoSpread] = 0; }
static int active (const Engine& e) { return e.voiceManager().activeCount(); }
static int sounding (const Engine& e, int note) { int n = 0; for (auto& v : e.voiceManager().voices) n += v.active() && v.held && v.note == note; return n; }
static void slot (Values& v, int s, int src, int dst, float amt) { float* q = v.data() + P::Slot1 + s * P::SlotStride; q[P::SlSrc] = (float) src; q[P::SlDst] = (float) destFor (dst); q[P::SlAmt] = amt; }
static float& drone (Values& v, int d, int f) { return v[(size_t) (P::Drone1 + d * P::DroneStride + f)]; }

static void oscillators()
{
    std::puts ("\n-- oscillators");
    for (int note : { 33, 57, 69, 93 }) for (int w : { (int) WSine, (int) WTri, (int) WSaw, (int) WSquare })
    {
        Rig g; single (g.v, w); g.on (note); g.run (2.2); const double f = 440 * std::pow (2, (note - 69) / 12.0); double best = 0, bf = 0;
        for (double c = -30; c <= 30; c += 0.5) { const double h = f * std::pow (2, c / 1200), a = toneAt (g.rec, 48000, 48000, h, 48000); if (a > best) { best = a; bf = c; } }
        check (std::abs (bf) <= 1.0, "pitch error in cents, all waves from A0 to A5", bf);
    }
    { Rig g; single (g.v, WSaw); g.on (105); g.run (1.5); const double f = 440 * std::pow (2, 3.0), fund = toneAt (g.rec, 24000, 32768, f, 48000); double worst = 0; for (double h = 400; h < 20000; h += 7) { const double k = h / f; if (std::abs (k - std::round (k)) * f > 40) worst = std::max (worst, toneAt (g.rec, 24000, 8192, h, 48000)); } check (20 * std::log10 (worst / fund) < -60, "3.5 kHz saw: loudest alias, dB below the fundamental", 20 * std::log10 (worst / fund)); }
}
static void voices()
{
    std::puts ("\n-- voices, MIDI, envelopes");
    { Rig g; for (int i = 0; i < 16; ++i) g.on (40 + i * 2); g.run (0.3); int ok = 0; for (int i = 0; i < 16; ++i) ok += sounding (g.e, 40 + i * 2) == 1; check (ok == 16 && active (g.e) == 16, "16 notes use 16 different voices", ok); g.on (100); g.run (0.05); check (active (g.e) == 16 && sounding (g.e, 100) == 1 && sounding (g.e, 40) == 0, "17th note steals the oldest voice"); }
    { Rig g; single (g.v, WSine); g.on (48); g.on (55); g.on (64); g.run (1.4); int n = 0; for (int k : { 48, 55, 64 }) n += toneAt (g.rec, 24000, 32768, 440 * std::pow (2, (k - 69) / 12.0), 48000) > 0.02; check (n == 3, "a chord contains all of its notes in the audio", n); }
    { Rig g; g.on (60); g.run (0.2); g.off (60); g.run (0.1); check (sounding (g.e, 60) == 0 && active (g.e) == 1, "note off starts the release"); g.run (2); check (active (g.e) == 0, "voice is free after the release"); }
    { Rig g; g.midi (0xB0, 64, 127); g.on (60); g.run (0.1); g.off (60); g.run (1); check (sounding (g.e, 60) == 1, "sustain pedal holds the note"); g.midi (0xB0, 64, 0); g.run (0.1); check (sounding (g.e, 60) == 0, "pedal up releases it"); }
    { Rig g; single (g.v, WSine); g.v[P::BendRange] = 12; g.midi (0xE0, 127, 127); g.on (57); g.run (1.4); check (toneAt (g.rec, 24000, 32768, 440, 48000) > 0.05, "pitch bend +12 plays an octave higher", toneAt (g.rec, 24000, 32768, 440, 48000)); }
    { Rig a, b; single (a.v, WSine); single (b.v, WSine); a.on (60, 127); b.on (60, 30); a.run (0.5); b.run (0.5); check (a.rms (0.3, 0.5) > 1.8f * b.rms (0.3, 0.5), "velocity changes the level", a.rms (0.3, 0.5) / b.rms (0.3, 0.5)); }
    { Rig g; g.v[P::VoiceMode] = 1; g.v[P::Glide] = 0.4f; g.on (48); g.run (0.2); g.on (60); g.run (0.05); const float p = g.e.voiceManager().voices[0].pitch; check (active (g.e) == 1 && p > 48.2f && p < 59.5f, "mono mode: one voice, gliding", p); g.off (60); g.run (1.2); check (g.e.voiceManager().voices[0].note == 48, "mono mode returns to the held note"); }
    { Rig g; g.v[P::VoiceMode] = 2; g.v[P::UniVoices] = 2; g.on (60); g.run (0.1); check (sounding (g.e, 60) == 4, "unison stacks voices", sounding (g.e, 60)); }
    {
        Envelope e; e.gateOn(); double t = 0; while (e.value() < 0.999f && t < 2) { e.advance (0.001f, 0.25f, 0.5f, 0.5f, 0.3f); t += 0.001; } check (std::abs (t - 0.25) < 0.01, "attack time: asked 0.25 s", t);
        for (int i = 0; i < 600; ++i) e.advance (0.001f, 0.25f, 0.5f, 0.5f, 0.3f); check (std::abs (e.value() - 0.5f) < 0.01f, "decays to the sustain level", e.value()); e.gateOff(); for (int i = 0; i < 300; ++i) e.advance (0.001f, 0.25f, 0.5f, 0.5f, 0.3f); check (e.value() < 0.01f, "release reaches silence in the set time", e.value());
    }
    { Rig g; g.on (60); g.run (0.1); g.midi (0xB0, 123, 0); g.run (2); check (active (g.e) == 0, "all notes off"); }
}
static void drones()
{
    std::puts ("\n-- drones");
    Rig g; for (int d = 0; d < 4; ++d) { drone (g.v, d, P::DrOn) = 1; drone (g.v, d, P::DrWave) = WSine; drone (g.v, d, P::DrShape) = 0; drone (g.v, d, P::DrFine) = 0; drone (g.v, d, P::DrNote) = (float) (12 + 7 * d); drone (g.v, d, P::DrLevel) = 1; } g.v[P::ToneOn] = 0; g.run (2.5);
    int n = 0; for (int d = 0; d < 4; ++d) n += toneAt (g.rec, 60000, 48000, 440 * std::pow (2, (36 + 7 * d - 69) / 12.0), 48000) > 0.02; check (n == 4 && active (g.e) == 0, "four drones sound and use no keyboard voice", n);
    g.v[P::ToneOn] = 1; for (int i = 0; i < 16; ++i) g.on (60 + i); g.run (0.5); int on = 0; for (int d = 0; d < 4; ++d) on += g.e.droneEngine().isActive (d); check (active (g.e) == 16 && on == 4, "16-note chord with all four drones still running", on);
    for (int i = 0; i < 16; ++i) g.off (60 + i); g.run (3); g.rec.clear(); g.run (0.5); check (active (g.e) == 0 && g.rms (0, 0.5) > 0.02f, "drones go on after the chord", g.rms (0, 0.5));
}
static void arpAndSequencer()
{
    std::puts ("\n-- arpeggiator and sequencer");
    auto played = [] (Rig& g, double secs) { std::vector<std::pair<int, double>> out; std::set<uint64_t> seen; double t = 0; const double dt = 32 / g.sr; for (; t < secs; t += dt) { for (int i = 0; i < 32; i += 32) g.e.process (g.v.data(), g.l.data(), g.r.data(), 32, g.queue.data(), (int) g.queue.size(), g.t); g.queue.clear(); if (g.t.playing) g.t.ppq += dt * g.t.bpm / 60; for (auto& v : g.e.voiceManager().voices) if (v.active() && seen.insert (v.age).second) out.push_back ({ v.note, t }); } std::stable_sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.second < b.second; }); return out; };
    auto notes = [] (const std::vector<std::pair<int, double>>& p, size_t n) { std::vector<int> r; for (size_t i = 0; i < std::min (n, p.size()); ++i) r.push_back (p[i].first); return r; };
    using V = std::vector<int>; const std::pair<int, V> modes[] { { 0, { 60, 64, 67, 60, 64, 67 } }, { 1, { 67, 64, 60, 67, 64, 60 } }, { 2, { 60, 64, 67, 64, 60, 64 } }, { 3, { 64, 60, 67, 64, 60, 67 } }, { 6, { 60, 72, 64, 76, 67, 79 } }, { 7, { 60, 67, 64, 72, 60, 67 } } };
    for (auto& [m, want] : modes) { Rig g; g.v[P::ArpOn] = 1; g.v[P::ArpMode] = (float) m; g.v[P::ArpOct] = m == 7 ? 1 : 0; g.v[P::InternalBpm] = 120; g.on (64); g.on (60); g.on (67); const auto got = notes (played (g, 1.0), 6); check (got == want, "arp order in mode", m); }
    { Rig g; g.v[P::ArpOn] = 1; g.v[P::ArpMode] = 5; g.on (60); g.on (64); g.on (67); const auto p = played (g, 0.05); check (p.size() == 3, "arp chord mode plays all notes at once", (double) p.size()); }
    { Rig g; g.v[P::ArpOn] = 1; g.v[P::InternalBpm] = 120; g.on (60); auto p = played (g, 2.0); double worst = 0; for (size_t i = 1; i < p.size(); ++i) worst = std::max (worst, std::abs (p[i].second - p[i - 1].second - 0.125)); check (p.size() >= 15 && worst < 0.0011, "arp 1/16 at 120 BPM: worst step error in s", worst); }
    { Rig g; g.v[P::ArpOn] = 1; g.v[P::ArpLatch] = 1; g.on (60); played (g, 0.2); g.off (60); check (played (g, 1).size() > 5, "latch keeps playing after release"); }
    { Rig g; g.v[P::ArpOn] = 1; g.v[P::ArpRatchet] = 2; g.v[P::InternalBpm] = 120; g.on (60); check (std::abs ((int) played (g, 0.99).size() - 24) <= 1, "ratchet 3 gives three hits per step"); }
    auto pattern = [] (Rig& g) { for (int i = 0; i < 32; ++i) { Step s; s.on = true; s.note = 48 + i; g.e.patterns.set (0, i, s); } g.v[P::SeqOn] = 1; };
    { Rig g; pattern (g); g.v[P::InternalBpm] = 120; const auto p = played (g, 2.2); check (notes (p, 18) == V { 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 48, 49 }, "sequencer plays 16 steps and loops"); }
    { Rig g; pattern (g); g.v[P::SeqLength] = 31; const auto p = played (g, 6); check (p.size() > 33 && p[31].first == 79 && p[32].first == 48, "32 steps"); }
    { Rig g; pattern (g); g.v[P::SeqDir] = 1; check (notes (played (g, 0.5), 3) == V { 63, 62, 61 }, "reverse"); } { Rig g; pattern (g); g.v[P::SeqLength] = 2; g.v[P::SeqDir] = 2; check (notes (played (g, 1), 5) == V { 48, 49, 50, 49, 48 }, "ping-pong"); }
    { Rig g; pattern (g); g.t = { true, true, 120, 8.0 }; g.v[P::ClockSource] = 1; auto p = played (g, 1.0); check (p.size() >= 8 && p[0].first == 48 && std::abs (p[4].second - 0.5) < 0.0011, "locked to the host position", p.size() > 4 ? p[4].second : -1); g.t.ppq = 2.0; p = played (g, 0.1); check (std::any_of (p.begin(), p.end(), [] (auto& x) { return x.first == 56; }) && p.back().first <= 56, "follows a jump in the host timeline", p.empty() ? -1 : p.back().first); g.t.playing = false; played (g, 1); check (played (g, 1).empty(), "stops with the host in Host-only mode"); }
    { Rig g; Step a; a.on = true; a.note = 50; Step t = a; t.tie = true; Step k = a; k.skip = true; Step s = a; s.note = 57; s.slide = true; g.e.patterns.set (0, 0, a); g.e.patterns.set (0, 1, t); g.e.patterns.set (0, 2, k); g.e.patterns.set (0, 3, s); g.v[P::SeqOn] = 1; g.v[P::SeqLength] = 3; const auto p = played (g, 0.44); check (p.size() >= 2 && p[0].first == 50 && p[1].first == 57 && std::abs (p[1].second - 0.3) < 0.01, "tie extends, skip takes no time, slide reuses the voice", p.size() > 1 ? p[1].second : 0); }
    { Rig g; pattern (g); g.run (0.2); g.on (90); g.on (94); g.run (0.3); check (sounding (g.e, 90) == 1 && sounding (g.e, 94) == 1 && active (g.e) > 2, "live notes sound together with the running sequencer"); }
    { Rig g; pattern (g); g.v[P::Priority] = 1; for (int i = 0; i < 16; ++i) g.on (80 + i); g.run (2); int n = 0; for (int i = 0; i < 16; ++i) n += sounding (g.e, 80 + i); check (n >= 15, "live priority protects held keys from the sequencer", n); }
    { Rig g; pattern (g); g.v[P::SeqTrig] = 1; g.run (0.3); check (active (g.e) == 0, "key-triggered sequence waits for a key"); g.on (72); check (notes (played (g, 0.05), 1) == V { 60 }, "and is transposed by it"); }
    { Rig g; g.v[P::SeqRec] = 1; for (int n : { 50, 53, 57 }) { g.on (n); g.run (0.02); g.off (n); g.run (0.02); } check (g.e.patterns.get (0, 0).note == 50 && g.e.patterns.get (0, 2).note == 57 && g.e.patterns.get (0, 2).on, "step recording from the keyboard"); }
    { Rig g; g.v[P::AgitOn] = 1; for (int i = 0; i < 32; ++i) g.e.patterns.setLane (0, 1, i, i % 2 ? 1.0f : -1.0f); float* q = g.v.data() + P::Lane2; q[P::LaOn] = 1; q[P::LaDepth] = 0.5f; q[P::LaSmooth] = 0; q[P::LaDest] = (float) destFor (P::TimeMix); float lo = 9, hi = -9; g.run (1, [&] (Rig& x) { lo = std::min (lo, x.e.currentValues()[P::TimeMix]); hi = std::max (hi, x.e.currentValues()[P::TimeMix]); }); check (lo < 0.05f && hi > 0.75f, "a lane drives its destination without the note sequencer", hi - lo); }
}
static void modulation()
{
    std::puts ("\n-- modulation");
    { Rig g; g.v[P::AgitOn] = 1; slot (g.v, 0, SrcLfo1, P::DelayTime, 0.3f); g.v[P::Lfo1 + (int) P::LfoRate] = 3; float lo = 9, hi = 0; g.run (1, [&] (Rig& x) { lo = std::min (lo, x.e.currentValues()[P::DelayTime]); hi = std::max (hi, x.e.currentValues()[P::DelayTime]); }); check (hi > 4 * lo, "LFO moves the delay time", hi / lo); }
    { Rig g; g.v[P::AgitOn] = 1; slot (g.v, 0, SrcLfo1, P::Lfo2 + (int) P::LfoRate, 0.3f); g.v[P::Lfo1 + (int) P::LfoRate] = 3; float lo = 9, hi = 0; g.run (1, [&] (Rig& x) { const float r = x.e.currentValues()[P::Lfo2 + (int) P::LfoRate]; lo = std::min (lo, r); hi = std::max (hi, r); }); check (hi > 4 * lo, "one LFO modulates another LFO's rate", hi / lo); }
    { Rig a, b; for (auto* g : { &a, &b }) { single (g->v, WSaw); g->v[P::Cutoff] = 300; g->v[P::AgitOn] = 1; g->on (48, 127); } slot (b.v, 0, SrcVelocity, P::Cutoff, 0.5f); a.run (0.5); b.run (0.5); check (toneAt (b.rec, 12000, 8192, 130.81 * 12, 48000) > 5 * toneAt (a.rec, 12000, 8192, 130.81 * 12, 48000), "velocity opens the filter of its own voice"); }
    { Rig g; g.v[P::AgitOn] = 1; g.v[P::Agitate] = 0; slot (g.v, 0, SrcLfo1, P::DelayTime, 1); g.run (0.5); check (std::abs (g.e.currentValues()[P::DelayTime] - 0.38f) < 0.001f, "Agitate at zero stops the matrix"); }
    { ChaosGenerator c; bool ok = true; for (int type = 0; type < 3; ++type) { float lo = 1, hi = -1; for (int i = 0; i < 400000; ++i) { c.advance (0.00033f, type, 20); ok = ok && std::isfinite (c.outX); lo = std::min (lo, c.outX); hi = std::max (hi, c.outX); } ok = ok && hi - lo > 0.8f && hi <= 1 && lo >= -1; } check (ok, "three chaos models stay bounded and keep moving"); }
}
static void stability()
{
    std::puts ("\n-- feedback, sample rates, block sizes");
    for (int mode = 0; mode < 4; ++mode) { Rig g; g.v[P::TimeOn] = 1; g.v[P::TimeMode] = (float) mode; g.v[P::Feedback] = 1.1f; g.v[P::TReso] = 1; g.v[P::CombAmt] = 1; g.v[P::Accum] = 1; g.v[P::PitchMix] = 0.5f; g.v[P::LoopSat] = 1; g.v[P::DelayTime] = 0.03f; g.v[P::RouteMode] = 2; g.v[P::RouteFb] = 1; g.v[P::RouteFbTone] = 1; g.v[P::Exciter] = 1; g.v[P::AgitOn] = 1; g.v[P::Taps] = 5; for (int n : { 36, 48, 55, 60 }) g.on (n, 127); g.run (20); double dc = 0; for (size_t i = g.rec.size() - 48000; i < g.rec.size(); ++i) dc += g.rec[i] / 48000; check (g.finite && g.peak < 12 && std::abs (dc) < 0.02, "every feedback path at maximum for 20 s: peak", g.peak); }
    { Rig g; g.v[P::TimeOn] = 1; g.v[P::Infinite] = 1; g.v[P::TimeMix] = 1; g.v[P::TCutoff] = 18000; g.v[P::Color] = 0; g.on (60); g.run (0.5); g.off (60); g.run (4); const float a = g.rms (3, 4); g.run (20); const float b = g.rms (23, 24); check (b > 0.2f * a && b < 3 * a, "Infinite: level after 20 s against the start", b / a); }
    { Rig g; g.v[P::TimeOn] = 1; g.v[P::TimeMix] = 1; g.on (60); g.run (1); g.v[P::Freeze] = 1; g.off (60); g.run (3); const float a = g.rms (3, 4); g.run (30); const float b = g.rms (33, 34); check (std::abs (b / a - 1) < 0.1f && a > 0.005f, "Freeze holds its level for 30 s", b / a); }
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 }) { Rig g (sr, 512); single (g.v, WSaw); g.v[P::TimeOn] = 1; g.v[P::FxReverbOn] = 1; g.v[P::AgitOn] = 1; g.on (69); g.run (1.5); const size_t n = (size_t) (sr * 0.5); const double f = toneAt (g.rec, (size_t) sr * 9 / 10, n, 440, sr), o = std::max (toneAt (g.rec, (size_t) sr * 9 / 10, n, 452, sr), toneAt (g.rec, (size_t) sr * 9 / 10, n, 428, sr)); check (g.finite && f > 10 * o, "in tune and finite at sample rate", sr); }
    { std::vector<float> ref; bool same = true; float worst = 0; for (int b : { 1024, 16, 37, 441 }) { Rig g (48000, b); g.v[P::TimeOn] = 1; g.on (50); g.on (57); g.run (1.0); if (ref.empty()) ref = g.rec; else { const double a = toneAt (ref, 20000, 16384, 146.83, 48000), c = toneAt (g.rec, 20000, 16384, 146.83, 48000); worst = std::max (worst, (float) std::abs (c / a - 1)); same = same && worst < 0.03f; } } check (same, "same sound at block sizes 16, 37, 441 and 1024: largest difference", worst); }
    { Rig g; g.v[P::FxLimitOn] = 1; g.v[P::MasterVol] = 6; g.v[P::PresetGain] = 24; for (int i = 0; i < 16; ++i) g.on (36 + i * 3, 127); g.run (2); check (g.peak <= dbToGain (-0.5f) + 1.0e-4f, "limiter never lets the ceiling through", g.peak); }
    { Rig g; single (g.v, WSine); g.on (57); g.run (1); float base = 0; for (size_t i = 30000; i < 47000; ++i) base = std::max (base, std::abs (g.rec[i] - 2 * g.rec[i - 1] + g.rec[i - 2])); g.v[P::ToneLevel] = 0.2f; g.v[P::Cutoff] = 3000; g.run (0.3); float d = 0; for (size_t i = 47900; i < g.rec.size(); ++i) d = std::max (d, std::abs (g.rec[i] - 2 * g.rec[i - 1] + g.rec[i - 2])); check (d < 2.5f * base, "a parameter jump makes no click: curvature against the steady tone", d / base); }
    { Rig g; g.v = randomize (g.v, RandomMode::Extreme, 3, 5, {}); g.v[P::ArpOn] = 1; g.v[P::SeqOn] = 1; g.e.patterns.load (buildFactoryPreset (100).patterns); for (int n : { 48, 55, 60 }) g.on (n); g.run (0.2); gAllocations = 0; gWatch = true; for (int i = 0; i < 400; ++i) { g.v[P::Cutoff] = 200.0f + (float) i * 10; g.v[P::Slot1 + (int) P::SlDst] = (float) (1 + i % 60); const MidiEvent m { 0, (uint8_t) (i % 2 ? 0x80 : 0x90), (uint8_t) (60 + i % 24), 90 }; g.e.process (g.v.data(), g.l.data(), g.r.data(), 256, &m, 1, g.t); } gWatch = false; check (gAllocations == 0, "no memory allocation in the audio callback", (double) gAllocations.load()); }
}
static void presetsAndRandom()
{
    std::puts ("\n-- factory library");
    check (factoryPresets().size() == 200, "exactly 200 factory presets", (double) factoryPresets().size()); std::array<int, 11> c {}; std::set<std::string> names; std::string errors; std::vector<Patch> all;
    for (int i = 0; i < 200; ++i) { std::string e; all.push_back (buildFactoryPreset (i, &e)); errors += e; ++c[(size_t) factoryPresets()[(size_t) i].category]; names.insert (all.back().name); } check (c == std::array<int, 11> { 25, 20, 20, 20, 15, 20, 15, 20, 15, 15, 15 }, "category sizes as specified"); check (names.size() == 200 && errors.empty(), "unique names, every recipe is valid", (double) names.size());
    int least = 9999; for (size_t a = 0; a < 200; ++a) for (size_t b = 0; b < a; ++b) { int d = 0; for (int i = 0; i < P::Count; ++i) if (i != P::PresetGain) d += std::abs (params()[(size_t) i].toNorm (all[a].values[(size_t) i]) - params()[(size_t) i].toNorm (all[b].values[(size_t) i])) > 0.02f; if (d < 12) std::printf ("      %s / %s: %d\n", all[a].name.c_str(), all[b].name.c_str(), d); least = std::min (least, d); } check (least >= 12, "fewest audible settings that differ between any two presets", least);
    int modulated = 0, silent = 0, bad = 0; for (auto& p : all) { bool m = p.values[P::ArpOn] > 0 || p.values[P::SeqOn] > 0; for (int s = 0; s < kNumSlots; ++s) m = m || p.values[(size_t) (P::Slot1 + s * P::SlotStride + P::SlDst)] > 0; modulated += m; if (! m) std::printf ("      no modulation: %s\n", p.name.c_str()); Rig g; g.v = p.values; g.e.patterns.load (p.patterns); g.on (60); g.on (67); g.run (1.6); silent += g.peak < 0.03f; bad += ! g.finite || g.peak > 1.0f; } check (modulated == 200, "presets with working modulation", modulated); check (silent == 0 && bad == 0, "every preset sounds, none is broken", silent + bad);

    std::puts ("\n-- randomizer");
    const auto start = all[3].values; auto differs = [&] (const Values& a, Module m) { int n = 0; for (int i = 0; i < P::Count; ++i) n += params()[(size_t) i].module == m && a[(size_t) i] != start[(size_t) i]; return n; };
    const std::pair<RandomMode, Module> single_[] { { RandomMode::Tone, Module::Tone }, { RandomMode::Time, Module::Time }, { RandomMode::Agitation, Module::Agitation }, { RandomMode::Drone, Module::Drone } };
    for (auto& [mode, mod] : single_) { const auto r = randomize (start, mode, 2, 77, {}); int other = 0; for (int m = 0; m < 10; ++m) if ((Module) m != mod && ! (mode == RandomMode::Agitation && (Module) m == Module::Tone)) other += differs (r, (Module) m); check (differs (r, mod) > 8 && other == 0, "single-module mode changes its own module only", differs (r, mod)); }
    bool safe = true, repeat = true; int quiet = 0; for (auto mode : { RandomMode::Full, RandomMode::Subtle, RandomMode::Musical, RandomMode::Extreme }) for (uint32_t s = 1; s <= 25; ++s) { const auto r = randomize (start, mode, (int) (s % 4), s, {}); repeat = repeat && r == randomize (start, mode, (int) (s % 4), s, {}); for (int i = 0; i < P::Count; ++i) safe = safe && std::isfinite (r[(size_t) i]) && r[(size_t) i] >= params()[(size_t) i].min && r[(size_t) i] <= params()[(size_t) i].max; Rig g; g.v = r; g.on (48); g.on (60); g.run (2.5); safe = safe && g.finite && g.peak <= 1.0f; quiet += g.peak < 0.01f; }
    check (safe, "100 random sounds: valid, finite, below the ceiling"); check (repeat, "same seed gives the same sound"); check (quiet == 0, "no silent results", quiet);
    { RandomLocks k; k.modules[(size_t) Module::Time] = true; k.params.set (P::Cutoff); k.params.set (P::Feedback); bool ok = true; for (uint32_t s = 0; s < 40; ++s) for (int m = 0; m < 8; ++m) { const auto r = randomize (start, (RandomMode) m, 3, s, k); ok = ok && r[P::Cutoff] == start[P::Cutoff] && differs (r, Module::Time) == 0; } check (ok, "locked parameters and modules never move, in all eight modes"); }
}
static void endurance()
{
    std::puts ("\n-- long session");
    Rig g; g.v[P::FxLimitOn] = 1; g.v[P::ArpOn] = 1; g.v[P::SeqOn] = 1; g.e.patterns.load (buildFactoryPreset (100).patterns); Rng r; r.seed (4); const auto t0 = std::chrono::steady_clock::now();
    for (int k = 0; k < 60; ++k) { auto p = buildFactoryPreset (r.range (200)); g.v = p.values; g.e.patterns.load (p.patterns); if (k % 3 == 0) g.v = randomize (g.v, RandomMode::Extreme, 3, (uint32_t) k, {}); g.rec.clear(); for (int i = 0; i < 4; ++i) { const int n = 36 + r.range (48); g.on (n); g.run (1.2); if (r.uni() < 0.8f) g.off (n); g.run (0.2); } }
    const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); check (g.finite && g.peak <= 1.0f, "60 presets switched live over 5.6 minutes of audio: peak", g.peak); std::printf ("      average load on this machine: %.1f %% of one core\n", s / 336 * 100);
}
int main() { oscillators(); voices(); drones(); arpAndSequencer(); modulation(); stability(); presetsAndRandom(); endurance(); std::printf ("\n%d checks, %d failed\n", checks, failures); return failures; }
