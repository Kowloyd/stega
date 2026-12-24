#include "TimeExperimentPanel.h"
namespace strega::ui
{
namespace
{
class DelayPage : public Panel
{
public:
    explicit DelayPage (StregaProcessor& pr) : Panel (pr, {}, false), mode (add<Segments> (pr, P::TimeMode)), sync (choice (P::DelaySync, "Sync to tempo")), taps (choice (P::Taps, "Taps"))
    { k = { &knob (P::DelayOffset, "Stereo offset"), &knob (P::TapSpread, "Tap spread"), &knob (P::CrossFb, "Cross feed"), &knob (P::LoopSat, "Loop drive"), &knob (P::Color, "Color"), &knob (P::Wobble, "Wobble"), &knob (P::Exciter, "Exciter") }; }
    void paint (juce::Graphics& g) override { g.setColour (col::dim); g.setFont (font (12)); g.drawText ("Mode", 0, 0, 100, 15, juce::Justification::centredLeft); }
    void resized() override
    {
        auto r = getLocalBounds(); r.removeFromTop (16); mode.setBounds (r.removeFromTop (28)); r.removeFromTop (12); auto a = r.removeFromTop (84); auto s = a.removeFromLeft (118); sync.setBounds (s.withTrimmedLeft (0).withSizeKeepingCentre (118, 40)); a.removeFromLeft (6); row (a, { k[0], k[2], k[3] });
        r.removeFromTop (8); auto b = r.removeFromTop (84); taps.setBounds (b.removeFromLeft (70).withSizeKeepingCentre (70, 40)); b.removeFromLeft (4); row (b, { k[1], k[4], k[5], k[6] });
    }
private:
    Segments& mode; Choice &sync, &taps; std::array<Knob*, 7> k;
};
class SpectrumPage : public Panel
{
public:
    explicit SpectrumPage (StregaProcessor& pr) : Panel (pr, {}, false), type (choice (P::TFiltType, "Loop filter"))
    { k = { &knob (P::TReso, "Resonance"), &knob (P::CombAmt, "Comb"), &knob (P::CombFreq, "Comb tune"), &knob (P::LoopPitch, "Loop pitch"), &knob (P::PitchMix, "Pitch mix"), &knob (P::FreqShift, "Freq shift") }; }
    void paint (juce::Graphics& g) override { g.setColour (col::dim); g.setFont (font (13)); g.drawFittedText ("Filter, comb, pitch and frequency shift sit inside the loop, so every repeat goes through them again.", getLocalBounds().removeFromBottom (44), juce::Justification::centredLeft, 2, 1.0f); }
    void resized() override { auto r = getLocalBounds(); auto a = r.removeFromTop (92); type.setBounds (a.removeFromLeft (118).withSizeKeepingCentre (118, 40)); a.removeFromLeft (6); row (a.reduced (0, 6), { k[0], k[1], k[2] }); auto b = r.removeFromTop (92); b.removeFromLeft (124); row (b.reduced (0, 6), { k[3], k[4], k[5] }); }
private:
    Choice& type; std::array<Knob*, 6> k;
};
class Diagram : public juce::Component                        // shows the routing that is really in use
{
public:
    explicit Diagram (StregaProcessor& pr) : p (pr) {}
    void paint (juce::Graphics& g) override
    {
        const int mode = juce::roundToInt (p.param (P::RouteMode).convertFrom0to1 (p.param (P::RouteMode).getValue())); const auto r = getLocalBounds().toFloat(); const float w = 74, h = 26, y1 = mode == 1 ? 6.0f : 20.0f, y2 = r.getHeight() - h - 4; const float x0 = 0, x1 = (r.getWidth() - w) * 0.4f, x2 = (r.getWidth() - w) * 0.8f;
        auto box = [&] (float x, float y, const char* t, bool on) { const juce::Rectangle<float> b (x, y, w, h); g.setColour (col::raised); g.fillRoundedRectangle (b, 3); g.setColour (on ? col::goldDim : col::line); g.drawRoundedRectangle (b.reduced (0.5f), 3, 1); g.setColour (on ? col::text : col::faint); g.setFont (font (12.5f)); g.drawText (t, b, juce::Justification::centred); };
        auto line = [&] (std::initializer_list<juce::Point<float>> pts, juce::Colour c) { juce::Path q; bool first = true; for (auto a : pts) { if (first) q.startNewSubPath (a); else q.lineTo (a); first = false; } g.setColour (c); g.strokePath (q, juce::PathStrokeType (1.4f)); const auto e = *(pts.end() - 1), b = *(pts.end() - 2); const auto d = (e - b) / std::max (1.0f, e.getDistanceFrom (b)); juce::Path t; t.addTriangle (e, e - d * 6.0f + juce::Point<float> (-d.y, d.x) * 3.2f, e - d * 6.0f - juce::Point<float> (-d.y, d.x) * 3.2f); g.fillPath (t); };
        const bool t = on (P::ToneOn), ti = on (P::TimeOn), a = on (P::AgitOn); const float end = r.getRight(); const auto c = col::dim;
        if (mode == 1) { line ({ { x0 + w, y1 + h / 2 }, { end, y1 + h / 2 } }, c); line ({ { x0 + w / 2, y1 + h }, { x0 + w / 2, y2 + h / 2 }, { x1, y2 + h / 2 } }, c); line ({ { x1 + w, y2 + h / 2 }, { x2, y2 + h / 2 } }, c); line ({ { x2 + w, y2 + h / 2 }, { end, y2 + h / 2 } }, c); box (x0, y1, "Tone", t); box (x1, y2, "Time", ti); box (x2, y2, "Agitation", a); return; }
        line ({ { x0 + w, y1 + h / 2 }, { x1, y1 + h / 2 } }, c); line ({ { x1 + w, y1 + h / 2 }, { x2, y1 + h / 2 } }, c); line ({ { x2 + w, y1 + h / 2 }, { end, y1 + h / 2 } }, c);
        if (mode == 2) { const float yb = y1 + h + 14; line ({ { x2 + w / 2, y1 + h }, { x2 + w / 2, yb }, { x1 + w / 2, yb }, { x1 + w / 2, y1 + h } }, col::terra); line ({ { x1 + w / 2, yb }, { x0 + w / 2, yb }, { x0 + w / 2, y1 + h } }, col::terra); }
        box (x0, y1, "Tone", t); box (x1, y1, "Time", ti); box (x2, y1, "Agitation", a);
    }
private:
    bool on (int i) const { return p.param (i).getValue() > 0.5f; }
    StregaProcessor& p;
};
class RoutingPage : public Panel, private juce::Timer
{
public:
    explicit RoutingPage (StregaProcessor& pr) : Panel (pr, {}, false), mode (add<Segments> (pr, P::RouteMode)), diagram (add<Diagram> (pr))
    {
        k = { &knob (P::TimeSend, "Tone send"), &knob (P::DroneSend, "Drone send"), &knob (P::TimeReturn, "Time return"), &knob (P::AgLevel, "Agit. level"), &knob (P::ParallelMix, "Parallel"), &knob (P::RouteFb, "Feedback"), &knob (P::RouteFbTone, "Back to tone"), &knob (P::RouteWidth, "Width") };
        startTimerHz (8);
    }
    void paint (juce::Graphics&) override {}
    void resized() override { auto r = getLocalBounds(); mode.setBounds (r.removeFromTop (28)); r.removeFromTop (6); diagram.setBounds (r.removeFromTop (72)); r.removeFromTop (6); row (r.removeFromTop (76).reduced (0, 3), { k[0], k[1], k[2], k[3] }); row (r.removeFromTop (76).reduced (0, 3), { k[4], k[5], k[6], k[7] }); }
private:
    void timerCallback() override { int s = 0; for (int i : { (int) P::RouteMode, (int) P::ToneOn, (int) P::TimeOn, (int) P::AgitOn }) s = s * 7 + juce::roundToInt (p.param (i).getValue() * 4); const bool fb = s % 1 == 0 && p.param (P::RouteMode).getValue() > 0.9f; if (s != state) { state = s; k[5]->setAlpha (fb ? 1.0f : 0.4f); k[6]->setAlpha (fb ? 1.0f : 0.4f); diagram.repaint(); } }
    Segments& mode; Diagram& diagram; std::array<Knob*, 8> k; int state = -1;
};
}
TimeExperimentPanel::TimeExperimentPanel (StregaProcessor& pr) : Panel (pr, "TIME EXPERIMENT"), power (add<Toggle> (pr, P::TimeOn, "On")), freeze (add<Toggle> (pr, P::Freeze, "Freeze", col::terra)), infinite (add<Toggle> (pr, P::Infinite, "Infinite", col::terra)), tabs ({ "Delay", "Spectrum", "Routing" })
{
    static const std::pair<int, const char*> k[] { { P::DelayTime, "Time" }, { P::Feedback, "Feedback" }, { P::TCutoff, "Loop cutoff" }, { P::Accum, "Accumulate" }, { P::TimeMix, "Mix" } }; for (size_t i = 0; i < 5; ++i) keys[i] = &knob (k[i].first, k[i].second, Knob::Size::Large);
    pages[0] = std::make_unique<DelayPage> (pr); pages[1] = std::make_unique<SpectrumPage> (pr); pages[2] = std::make_unique<RoutingPage> (pr); for (auto& x : pages) addChildComponent (*x);
    addAndMakeVisible (tabs); tabs.onChange = [this] (int i) { for (size_t q = 0; q < 3; ++q) pages[q]->setVisible ((int) q == i); }; tabs.select (0);
}
void TimeExperimentPanel::resized()
{
    auto r = getLocalBounds(); auto t = r.removeFromTop (kTitle); power.setBounds (t.removeFromRight (52).withTrimmedRight (8)); infinite.setBounds (t.removeFromRight (74)); freeze.setBounds (t.removeFromRight (70)); r = r.reduced (12, 0).withTrimmedBottom (8);
    row (r.removeFromTop (82), { keys[0], keys[1], keys[2], keys[3], keys[4] }); r.removeFromTop (6); tabs.setBounds (r.removeFromTop (26)); r.removeFromTop (6); for (auto& x : pages) x->setBounds (r);
}
}
