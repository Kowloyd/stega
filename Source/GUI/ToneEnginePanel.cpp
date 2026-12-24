#include "ToneEnginePanel.h"

namespace strega::ui
{
void Scope::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); drawWell (g, r, 4); float pk = 0.08f; for (float v : y) pk = std::max (pk, std::abs (v)); g.setColour (col::lineSoft); g.fillRect (r.reduced (6, 0).withSizeKeepingCentre (r.getWidth() - 12, 1));
    juce::Path w; const float sc = (r.getHeight() * 0.5f - 8) / pk; for (size_t i = 0; i < y.size(); ++i) { const juce::Point<float> q (r.getX() + 6 + (r.getWidth() - 12) * (float) i / (float) (y.size() - 1), r.getCentreY() - y[i] * sc); if (i) w.lineTo (q); else w.startNewSubPath (q); }
    g.setColour (col::gold); g.strokePath (w, juce::PathStrokeType (1.5f));
}
namespace
{
class OscPage : public Panel
{
public:
    explicit OscPage (StregaProcessor& pr) : Panel (pr, {}, false)
    {
        for (int o = 0; o < 3; ++o)
        {
            const int b = P::Osc1 + o * P::OscStride; auto& r = rows[(size_t) o];
            r = { &choice (b + P::OscWave, "Osc " + juce::String (o + 1)), &choice (b + P::OscRoute, "To"), &knob (b + P::OscOct, "Octave"), &knob (b + P::OscSemi, "Semi"), &knob (b + P::OscFine, "Fine"), &knob (b + P::OscShape, "Shape"), &knob (b + P::OscLevel, "Level") };
        }
        rows[3] = { &choice (P::SubWave, "Sub"), &choice (P::SubOct, "Octave"), &knob (P::SubLevel, "Sub"), &knob (P::NoiseLevel, "Noise"), &knob (P::NoiseColor, "Color"), &knob (P::Pitch, "Pitch"), &knob (P::VoicePan, "Pan") };
    }
    void paint (juce::Graphics& g) override { g.setColour (col::lineSoft); for (int i = 1; i < 4; ++i) g.fillRect (0, i * getHeight() / 4 - 1, getWidth(), 1); }
    void resized() override
    {
        for (int i = 0; i < 4; ++i) { auto r = juce::Rectangle<int> (0, i * getHeight() / 4, getWidth(), getHeight() / 4).reduced (0, 3); auto& c = rows[(size_t) i]; auto a = r.removeFromLeft (104).withSizeKeepingCentre (104, 40), b = r.withTrimmedLeft (6).removeFromLeft (74).withSizeKeepingCentre (74, 40); r.removeFromLeft (84); c[0]->setBounds (a); c[1]->setBounds (b); row (r, { c[2], c[3], c[4], c[5], c[6] }); }
    }
private:
    std::array<std::array<juce::Component*, 7>, 4> rows {};
};
class CharacterPage : public Panel
{
public:
    explicit CharacterPage (StregaProcessor& pr) : Panel (pr, {}, false), scope (add<Scope> (pr))
    {
        a = { &knob (P::Fm32, "FM 3>2"), &knob (P::CrossMod, "Cross mod"), &knob (P::RingMod, "Ring mod"), &knob (P::FiltFm, "Filter FM"), &knob (P::ToneFb, "Feedback"), &knob (P::ModDepth, "Mod depth") };
        b = { &knob (P::PhaseDist, "Phase dist"), &knob (P::WaveShape, "Shaper"), &knob (P::Drive, "Harmonics"), &knob (P::Interact, "Interaction"), &knob (P::Inharmonicity, "Inharmonic"), &knob (P::Drift, "Drift") };
    }
    void resized() override { auto r = getLocalBounds(); row (r.removeFromTop (78).reduced (0, 4), { a[0], a[1], a[2], a[3], a[4], a[5] }); row (r.removeFromTop (78).reduced (0, 4), { b[0], b[1], b[2], b[3], b[4], b[5] }); scope.setBounds (r.withTrimmedTop (6)); }
    Scope& scope;
private:
    std::array<Knob*, 6> a, b;
};
class FilterPage : public Panel
{
public:
    explicit FilterPage (StregaProcessor& pr) : Panel (pr, {}, false), type (choice (P::FiltType, "Filter")), env (knob (P::FiltEnv, "Env 2 amount")), key (knob (P::FiltKey, "Key track")), drive (knob (P::FiltDrive, "Drive"))
    { for (int e = 0; e < 4; ++e) for (int k = 0; k < 4; ++k) { static const char* n[] { "Attack", "Decay", "Sustain", "Release" }; adsr[(size_t) e][(size_t) k] = &knob (P::Env1 + e * P::EnvStride + k, n[k]); } }
    void resized() override
    {
        auto r = getLocalBounds(); auto t = r.removeFromTop (78).reduced (0, 5); type.setBounds (t.removeFromLeft (150).withSizeKeepingCentre (150, 40)); t.removeFromLeft (12); row (t, { &env, &key, &drive }); const int w = (r.getWidth() - 12) / 2, h = r.getHeight() / 2;
        for (int e = 0; e < 4; ++e) { auto c = juce::Rectangle<int> (r.getX() + (e & 1) * (w + 12), r.getY() + (e / 2) * h, w, h); c.removeFromTop (22); auto& a = adsr[(size_t) e]; row (c.withTrimmedBottom (4).withHeight (std::min (70, c.getHeight() - 4)), { a[0], a[1], a[2], a[3] }); }
    }
    void paint (juce::Graphics& g) override
    {
        const int top = 78, w = (getWidth() - 12) / 2, h = (getHeight() - top) / 2; static const char* n[] { "Env 1  Amplitude", "Env 2  Filter", "Env 3  Assignable", "Env 4  Assignable" };
        for (int e = 0; e < 4; ++e) { const int x = (e & 1) * (w + 12), y = top + (e / 2) * h; g.setColour (col::lineSoft); g.fillRect (x, y, w, 1); g.setColour (col::text); g.setFont (font (13, Weight::Medium)); g.drawText (n[e], x, y + 4, w, 18, juce::Justification::centredLeft); }
    }
private:
    Choice& type; Knob &env, &key, &drive; std::array<std::array<Knob*, 4>, 4> adsr {};
};
}
class ToneEnginePanel::DronePage : public Panel
{
public:
    explicit DronePage (StregaProcessor& pr) : Panel (pr, {}, false), pick (add<Tabs> (juce::StringArray { "Edit 1", "Edit 2", "Edit 3", "Edit 4" }, Tabs::Style::Box)), level (knob (P::DroneLevel, "All drones")), cut (knob (P::DroneCut, "Cutoff"))
    {
        for (int d = 0; d < 4; ++d) on[(size_t) d] = &add<Toggle> (p, P::Drone1 + d * P::DroneStride + P::DrOn, "Drone " + juce::String (d + 1), col::terra);
        const int b = P::Drone1; c = { &choice (b + P::DrWave, "Wave"), &choice (b + P::DrPitchMode, "Tuning"), &choice (b + P::DrRoute, "To"), &choice (b + P::DrModSrc, "Modulated by") };
        k = { &knob (b + P::DrNote, "Note"), &knob (b + P::DrFreq, "Frequency"), &knob (b + P::DrOct, "Octave"), &knob (b + P::DrFine, "Fine"), &knob (b + P::DrModAmt, "Mod amount"), &knob (b + P::DrShape, "Shape"), &knob (b + P::DrFm, "FM"), &knob (b + P::DrLevel, "Level"), &knob (b + P::DrPan, "Pan") };
        pick.onChange = [this] (int d) { const int delta = (d - current) * P::DroneStride; current = d; for (auto* x : c) x->rebind (x->index() + delta); for (auto* x : k) x->rebind (x->index() + delta); };
    }
    void paint (juce::Graphics&) override {}
    void resized() override
    {
        auto r = getLocalBounds(); auto t = r.removeFromTop (32); row (t.withTrimmedTop (4), { on[0], on[1], on[2], on[3] }); r.removeFromTop (4); pick.setBounds (r.removeFromTop (26)); r.removeFromTop (8);
        auto cr = r.removeFromTop (42); int i = 0; const int w = (cr.getWidth() - 18) / 4; for (auto* x : c) x->setBounds (cr.getX() + (w + 6) * i++, cr.getY(), w, 40); r.removeFromTop (4);
        row (r.removeFromTop (74).withTrimmedBottom (4), { k[0], k[1], k[2], k[3], k[4] }); auto b = r.removeFromTop (76); auto g = b.removeFromRight (b.getWidth() * 2 / 6); row (b, { k[5], k[6], k[7], k[8] }); row (g.withTrimmedLeft (10), { &level, &cut });
    }
private:
    Tabs& pick; Knob &level, &cut; std::array<Toggle*, 4> on {}; std::array<Choice*, 4> c {}; std::array<Knob*, 9> k {}; int current = 0;
};

ToneEnginePanel::ToneEnginePanel (StregaProcessor& pr) : Panel (pr, "TONE ENGINE"), power (add<Toggle> (pr, P::ToneOn, "On")), tabs ({ "Oscillators", "Character", "Filter & envelopes", "Drones" })
{
    static const std::pair<int, const char*> k[] { { P::Instability, "Instability" }, { P::Harmonicity, "Harmonicity" }, { P::Fm21, "FM 2>1" }, { P::Fold, "Fold" }, { P::Cutoff, "Cutoff" }, { P::Reso, "Resonance" }, { P::ToneLevel, "Level" } };
    for (size_t i = 0; i < keys.size(); ++i) keys[i] = &knob (k[i].first, k[i].second, Knob::Size::Large);
    auto ch = std::make_unique<CharacterPage> (pr); scope = &ch->scope; pages[0] = std::make_unique<OscPage> (pr); pages[1] = std::move (ch); pages[2] = std::make_unique<FilterPage> (pr); pages[3] = std::make_unique<DronePage> (pr);
    for (auto& x : pages) addChildComponent (*x); addAndMakeVisible (tabs); tabs.onChange = [this] (int i) { for (size_t q = 0; q < 4; ++q) pages[q]->setVisible ((int) q == i); }; tabs.select (0);
}
void ToneEnginePanel::resized()
{
    auto r = getLocalBounds(); auto t = r.removeFromTop (kTitle); power.setBounds (t.removeFromRight (52).withTrimmedRight (8)); r = r.reduced (12, 0).withTrimmedBottom (8); row (r.removeFromTop (82), { keys[0], keys[1], keys[2], keys[3], keys[4], keys[5], keys[6] });
    r.removeFromTop (6); tabs.setBounds (r.removeFromTop (26)); r.removeFromTop (6); for (auto& x : pages) x->setBounds (r);
}
}
