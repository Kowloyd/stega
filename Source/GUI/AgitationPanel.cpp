#include "AgitationPanel.h"
namespace strega::ui
{
void Portrait::refresh() { auto& s = p.engine.telemetry.sources; pts[(size_t) w] = { s[SrcChaosX].load(), s[SrcChaosY].load() }; w = (w + 1) % (int) pts.size(); if (isShowing()) repaint(); }
void Portrait::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); drawWell (g, r, 4); const auto in = r.reduced (10); const int n = (int) pts.size();
    for (int i = 1; i < n; ++i) { auto at = [&] (int k) { const auto q = pts[(size_t) ((w + k) % n)]; return juce::Point<float> (in.getCentreX() + q.x * in.getWidth() * 0.5f, in.getCentreY() - q.y * in.getHeight() * 0.5f); }; g.setColour (col::terra.withAlpha (0.08f + 0.8f * (float) i / (float) n)); g.drawLine ({ at (i - 1), at (i) }, 1.3f); }
}
void LfoView::refresh() { for (size_t i = 0; i < 4; ++i) hist[i][(size_t) w] = p.engine.telemetry.sources[SrcLfo1 + i].load(); w = (w + 1) % 150; if (isShowing()) repaint(); }
void LfoView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); drawWell (g, r, 4); g.setColour (col::lineSoft); g.fillRect (r.getX() + 6, r.getCentreY(), r.getWidth() - 12, 1.0f); juce::Path q;
    for (int i = 0; i < 150; ++i) { const juce::Point<float> a (r.getX() + 6 + (r.getWidth() - 12) * (float) i / 149.0f, r.getCentreY() - hist[(size_t) lfo][(size_t) ((w + i) % 150)] * (r.getHeight() * 0.5f - 7)); if (i) q.lineTo (a); else q.startNewSubPath (a); }
    g.setColour (col::gold); g.strokePath (q, juce::PathStrokeType (1.5f));
}
namespace
{
class LfoPage : public Panel
{
public:
    explicit LfoPage (StregaProcessor& pr) : Panel (pr, {}, false), view (add<LfoView> (pr)), pick (add<Tabs> (juce::StringArray { "LFO 1", "LFO 2", "LFO 3", "LFO 4" }, Tabs::Style::Box))
    {
        const int b = P::Lfo1; c = { &choice (b + P::LfoWave, "Wave"), &choice (b + P::LfoSync, "Sync"), &choice (b + P::LfoUni, "Polarity"), &choice (b + P::LfoRetrig, "On new note") }; k = { &knob (b + P::LfoRate, "Rate"), &knob (b + P::LfoDepth, "Depth"), &knob (b + P::LfoPhase, "Phase"), &knob (b + P::LfoShape, "Shape"), &knob (b + P::LfoOffset, "Offset") };
        pick.onChange = [this] (int l) { const int d = (l - view.lfo) * P::LfoStride; view.lfo = l; for (auto* x : c) x->rebind (x->index() + d); for (auto* x : k) x->rebind (x->index() + d); view.repaint(); };
    }
    void paint (juce::Graphics&) override {}
    void resized() override { auto r = getLocalBounds(); pick.setBounds (r.removeFromTop (28)); r.removeFromTop (8); view.setBounds (r.removeFromTop (76)); r.removeFromTop (8); auto a = r.removeFromTop (42); const int w = (a.getWidth() - 18) / 4; int i = 0; for (auto* x : c) x->setBounds (a.getX() + (w + 6) * i++, a.getY(), w, 40); r.removeFromTop (10); row (r.removeFromTop (76), { k[0], k[1], k[2], k[3], k[4] }); }
    LfoView& view;
private:
    Tabs& pick; std::array<Choice*, 4> c; std::array<Knob*, 5> k;
};
class RandomPage : public Panel
{
public:
    explicit RandomPage (StregaProcessor& pr) : Panel (pr, {}, false), portrait (add<Portrait> (pr)), model (choice (P::ChaosType, "Chaos model")), source (choice (P::ShSource, "S&H listens to")) { k = { &knob (P::RandRate, "Random rate"), &knob (P::SmoothRate, "Smooth rate"), &knob (P::ShRate, "S&H rate") }; }
    void paint (juce::Graphics&) override {}
    void resized() override { auto r = getLocalBounds(); auto a = r.removeFromTop (186); auto l = a.removeFromLeft (130); model.setBounds (l.removeFromTop (40)); l.removeFromTop (12); source.setBounds (l.removeFromTop (40)); a.removeFromLeft (12); portrait.setBounds (a); r.removeFromTop (8); row (r.removeFromTop (76), { k[0], k[1], k[2] }); }
    Portrait& portrait;
private:
    Choice &model, &source; std::array<Knob*, 3> k;
};
class ProcessPage : public Panel
{
public:
    explicit ProcessPage (StregaProcessor& pr) : Panel (pr, {}, false) { k = { &knob (P::AgRing, "Ring"), &knob (P::AgRingFreq, "Ring freq"), &knob (P::FollowGain, "Gain"), &knob (P::FollowAtk, "Attack"), &knob (P::FollowRel, "Release") }; }
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::text); g.setFont (font (13, Weight::Medium)); g.drawText ("Audio-rate ring modulation", 0, 2, getWidth(), 18, juce::Justification::centredLeft); g.drawText ("Envelope follower", 0, 126, getWidth(), 18, juce::Justification::centredLeft); g.setColour (col::lineSoft); g.fillRect (0, 118, getWidth(), 1);
        g.setColour (col::dim); g.setFont (font (13)); g.drawFittedText ("Tremor, Turbulence, Ring and Pan motion process the sound after the Time module. The follower listens to the output and is a source in the matrix.", 0, 234, getWidth(), 50, juce::Justification::topLeft, 3);
    }
    void resized() override { const int w = getWidth() / 5; k[0]->setBounds (0, 28, w, 78); k[1]->setBounds (w, 28, w, 78); for (int i = 0; i < 3; ++i) k[(size_t) i + 2]->setBounds (w * i, 148, w, 74); }
private:
    std::array<Knob*, 5> k;
};
}
AgitationPanel::AgitationPanel (StregaProcessor& pr) : Panel (pr, "AGITATION ENGINE"), power (add<Toggle> (pr, P::AgitOn, "On")), tabs ({ "LFO", "Random & chaos", "Process & follow" })
{
    static const std::pair<int, const char*> k[] { { P::Agitate, "Agitate" }, { P::ChaosRate, "Chaos rate" }, { P::ChaosShape, "Chaos depth" }, { P::AgTremor, "Tremor" }, { P::AgFilter, "Turbulence" }, { P::AgPan, "Pan motion" } }; for (size_t i = 0; i < 6; ++i) keys[i] = &knob (k[i].first, k[i].second, Knob::Size::Large);
    auto a = std::make_unique<LfoPage> (pr); view = &a->view; auto b = std::make_unique<RandomPage> (pr); portrait = &b->portrait; pages[0] = std::move (a); pages[1] = std::move (b); pages[2] = std::make_unique<ProcessPage> (pr); for (auto& x : pages) addChildComponent (*x);
    addAndMakeVisible (tabs); tabs.onChange = [this] (int i) { for (size_t q = 0; q < 3; ++q) pages[q]->setVisible ((int) q == i); }; tabs.select (0);
}
void AgitationPanel::resized()
{
    auto r = getLocalBounds(); auto t = r.removeFromTop (kTitle); power.setBounds (t.removeFromRight (52).withTrimmedRight (8)); r = r.reduced (12, 0).withTrimmedBottom (8); row (r.removeFromTop (82), { keys[0], keys[1], keys[2], keys[3], keys[4], keys[5] });
    r.removeFromTop (6); tabs.setBounds (r.removeFromTop (26)); r.removeFromTop (6); for (auto& x : pages) x->setBounds (r);
}
}
