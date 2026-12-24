#include "ModulationPanel.h"
namespace strega::ui
{
EffectsPanel::EffectsPanel (StregaProcessor& pr) : Panel (pr, "MASTER EFFECTS")
{
    const auto L = Knob::Size::Large; auto t = [&] (int i, const char* n) { return &add<Toggle> (p, i, n); };
    cards[0] = { t (P::FxSatOn, "Saturation"), { &knob (P::FxSat, "Warmth", L) } }; cards[1] = { t (P::FxDistOn, "Distortion"), { &knob (P::FxDist, "Drive", L), &knob (P::FxDistTone, "Tone", L) } };
    cards[2] = { t (P::FxChorusOn, "Chorus"), { &knob (P::FxChorusRate, "Rate", L), &knob (P::FxChorusDepth, "Depth", L), &knob (P::FxChorusMix, "Mix", L) } }; cards[3] = { t (P::FxDelayOn, "Delay"), { &choice (P::FxDelayDiv, "Time"), &knob (P::FxDelayFb, "Feedback", L), &knob (P::FxDelayMix, "Mix", L) } };
    cards[4] = { t (P::FxReverbOn, "Reverb"), { &knob (P::FxReverbSize, "Size", L), &knob (P::FxReverbDamp, "Damping", L), &knob (P::FxReverbMix, "Mix", L) } }; cards[5] = { t (P::FxWidthOn, "Widener"), { &knob (P::FxWidth, "Width", L) } }; cards[6] = { t (P::FxLimitOn, "Limiter"), { &knob (P::FxCeiling, "Ceiling", L), &knob (P::PresetGain, "Preset trim", L) } };
}
void EffectsPanel::paint (juce::Graphics& g)
{
    Panel::paint (g); const float w = (float) (getWidth() - 24) / 7.0f; g.setColour (col::line); for (int i = 1; i < 7; ++i) g.fillRect (12.0f + w * (float) i, (float) kTitle + 14, 1.0f, (float) getHeight() - kTitle - 34);
    g.setColour (col::dim); g.setFont (font (13)); g.drawText ("Signal runs from left to right", getWidth() - 260, 0, 246, kTitle, juce::Justification::centredRight);
}
void EffectsPanel::resized()
{
    const int w = (getWidth() - 24) / 7; for (int i = 0; i < 7; ++i) { auto r = juce::Rectangle<int> (12 + w * i, kTitle + 10, w, getHeight() - kTitle - 20); auto& c = cards[(size_t) i]; c.on->setBounds (r.removeFromTop (30).withTrimmedLeft (22)); r.removeFromTop (12); for (auto* x : c.items) { auto s = r.removeFromTop (104); x->setBounds (dynamic_cast<Choice*> (x) ? s.withSizeKeepingCentre (110, 40) : s.withSizeKeepingCentre (96, 88)); } }
}
}
