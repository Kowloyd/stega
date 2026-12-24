// Renders every factory preset with a short standard performance, measures loudness and writes the level trims.
//   PresetLab <out-dir>            writes trims.txt and one mono 24 kHz raw file per preset
#include "../Source/DSP/Engine.h"
#include "../Source/Presets/FactoryPresets.h"
#include <cstdio>
#include <string>
#include <thread>
using namespace strega;

int main (int argc, char** argv)
{
    if (argc < 2) return 1;
    const std::string dir = argv[1]; std::array<float, kNumFactoryPresets> trims {};
    auto work = [&] (int offset)
    {
        for (int p = offset; p < kNumFactoryPresets; p += 2)
        {
            Engine e; e.prepare (48000, 256); Patch patch = buildFactoryPreset (p); auto v = patch.values; e.patterns.load (patch.patterns);
            const float old = v[P::PresetGain];
            v[P::PresetGain] = 0; v[P::MasterVol] = 0; v[P::FxLimitOn] = 0;
            const int cat = factoryPresets()[(size_t) p].category; const bool mono = cat == 4 || v[P::VoiceMode] == 1 || v[P::SeqTrig] == 1;
            std::vector<MidiEvent> on; const uint8_t notes[] { 48, 55, 63, 67 };
            if (mono) on.push_back ({ 0, 0x90, 60, 105 }); else for (auto n : notes) on.push_back ({ 0, 0x90, n, 95 });
            std::vector<float> l (256), r (256), mono24; std::vector<double> win; double acc = 0; int count = 0; float hpL = 0, hpR = 0;
            for (int b = 0; b < 1500; ++b)                                                        // 8 seconds
            {
                std::vector<MidiEvent> ev; if (b == 0) ev = on; if (b == 1120) { for (auto m : on) { m.status = 0x80; ev.push_back (m); } }
                e.process (v.data(), l.data(), r.data(), 256, ev.data(), (int) ev.size(), {});
                for (size_t i = 0; i < 256; ++i)
                {
                    hpL += 0.012f * (l[i] - hpL); hpR += 0.012f * (r[i] - hpR); const float a = l[i] - 0.75f * hpL, c = r[i] - 0.75f * hpR;   // the ear discounts deep bass
                    acc += 0.5 * (a * a + c * c); if (++count == 9600) { win.push_back (acc / count); acc = 0; count = 0; }
                    if (i & 1) mono24.push_back ((float) dbToGain (old) * 0.25f * (l[i] + r[i] + l[i - 1] + r[i - 1]));
                }
            }
            std::sort (win.begin(), win.end()); const double loud = std::max (std::sqrt (win[win.size() * 8 / 10]), 0.62 * std::sqrt (win.back()));   // short sounds are judged by their hit
            trims[(size_t) p] = (float) std::clamp (20.0 * std::log10 (0.11 / std::max (1.0e-6, loud)), -24.0, 24.0);
            if (FILE* f = std::fopen ((dir + "/" + std::to_string (p) + ".raw").c_str(), "wb")) { std::fwrite (mono24.data(), 4, mono24.size(), f); std::fclose (f); }
        }
    };
    std::thread a (work, 0), b (work, 1); a.join(); b.join();
    FILE* f = std::fopen ((dir + "/trims.txt").c_str(), "w");
    for (int i = 0; i < kNumFactoryPresets; ++i) std::fprintf (f, "%.1ff%s", (double) trims[(size_t) i], i + 1 < kNumFactoryPresets ? (i % 20 == 19 ? ",\n" : ", ") : "\n");
    std::fclose (f);
}
