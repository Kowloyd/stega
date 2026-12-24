// Plays a list of factory presets one after another and writes 32-bit float stereo at 48 kHz.  RenderDemo out.raw "Preset A" "Preset B" ...
#include "../Source/DSP/Engine.h"
#include "../Source/Presets/FactoryPresets.h"
#include <cstdio>
#include <string>
int main (int argc, char** argv)
{
    using namespace strega; if (argc < 3) return 1; FILE* f = std::fopen (argv[1], "wb"); if (f == nullptr) return 1; std::vector<float> l (256), r (256);
    for (int a = 2; a < argc; ++a)
    {
        int p = 0; while (p < kNumFactoryPresets && std::string (argv[a]) != factoryPresets()[(size_t) p].name) ++p; if (p == kNumFactoryPresets) { std::fprintf (stderr, "no preset %s\n", argv[a]); continue; }
        Engine e; e.prepare (48000, 256); const auto patch = buildFactoryPreset (p); e.patterns.load (patch.patterns); const bool mono = patch.values[P::VoiceMode] == 1, key = patch.values[P::SeqTrig] == 1;
        const int chords[3][4] { { 48, 55, 60, 63 }, { 44, 56, 60, 67 }, { 46, 53, 62, 65 } }; const int line[3] { 60, 67, 63 }, roots[3] { 60, 56, 58 };
        const int total = 48000 * 13 / 256; for (int b = 0; b < total; ++b)
        {
            std::vector<MidiEvent> ev; const int seg = total * 10 / 13 / 3; const int k = b / seg;
            auto each = [&] (int s, bool on) { const auto st = (uint8_t) (on ? 0x90 : 0x80); if (mono) ev.push_back ({ 0, st, (uint8_t) line[s], 100 }); else if (key) ev.push_back ({ 0, st, (uint8_t) roots[s], 100 }); else for (int n : chords[s]) ev.push_back ({ 0, st, (uint8_t) n, 92 }); };
            if (b % seg == 0) { if (k < 3) each (k, true); if (k > 0 && k <= 3) each (k - 1, false); }
            e.process (patch.values.data(), l.data(), r.data(), 256, ev.data(), (int) ev.size(), {}); const float fade = std::min (1.0f, (float) (total - b) / 90.0f);
            for (size_t i = 0; i < 256; ++i) { const float x[2] { l[i] * fade, r[i] * fade }; std::fwrite (x, 4, 2, f); }
        }
    }
    std::fclose (f);
}
