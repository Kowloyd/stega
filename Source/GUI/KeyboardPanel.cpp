#include "KeyboardPanel.h"
namespace strega::ui
{
static bool isBlack (int n) { const int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
static int whitesBelow (int n) { static const int w[] { 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6 }; return n / 12 * 7 + w[n % 12]; }
juce::Rectangle<float> Keys::area (int n) const { const float w = (float) getWidth() / kWhites, x = (float) (whitesBelow (n) - whitesBelow (kLow)) * w; return isBlack (n) ? juce::Rectangle<float> (x - w * 0.3f, 0, w * 0.6f, (float) getHeight() * 0.62f) : juce::Rectangle<float> (x, 0, w, (float) getHeight()); }
int Keys::noteAt (juce::Point<float> q) const { for (int pass = 0; pass < 2; ++pass) for (int n = kLow; n <= kLow + 60; ++n) if (isBlack (n) == (pass == 0) && area (n).contains (q)) return n; return -1; }
void Keys::play (int n, float v) { if (n == down) return; if (down >= 0) p.sendNote (down, 0); down = n; if (n >= 0) p.sendNote (n, v); }
void Keys::hit (const juce::MouseEvent& e) { const int n = noteAt (e.position); if (n >= 0) play (n, juce::jlimit (0.25f, 1.0f, 0.3f + e.position.y / (area (n).getHeight() * 1.2f))); }
void Keys::refresh() { auto& t = p.engine.telemetry.notes; const auto a = t[0].load(), b = t[1].load(); if (a != lo || b != hi) { lo = a; hi = b; repaint(); } }
void Keys::paint (juce::Graphics& g)
{
    auto lit = [&] (int n) { return ((n < 64 ? lo >> n : hi >> (n - 64)) & 1) != 0; }; g.fillAll (juce::Colour (0xff0c0d0d));
    for (int n = kLow; n <= kLow + 60; ++n) if (! isBlack (n)) { auto r = area (n).reduced (0.6f, 0); g.setColour (lit (n) ? col::gold : juce::Colour (0xffb9b2a4)); g.fillRoundedRectangle (r.withTrimmedTop (-3), 2); if (n % 12 == 0) { g.setColour (juce::Colour (0xff4c473d)); g.setFont (font (11)); g.drawText ("C" + juce::String (n / 12 - 2), r.removeFromBottom (14), juce::Justification::centred); } }
    for (int n = kLow; n <= kLow + 60; ++n) if (isBlack (n)) { const auto r = area (n); g.setColour (juce::Colour (0xff0c0d0d)); g.fillRoundedRectangle (r.withTrimmedTop (-3), 2); g.setColour (lit (n) ? col::gold : juce::Colour (0xff26292b)); g.fillRoundedRectangle (r.reduced (1.4f, 0).withTrimmedBottom (3).withTrimmedTop (-3), 1.5f); }
}
void Status::refresh() { auto& t = p.engine.telemetry; const auto m = t.midiCount.load(); if (m != midi) { midi = m; glow = 5; repaint(); } else if (glow > 0 && --glow == 0) repaint(); if (t.voices.load() != voices || t.bpm.load() != bpm) { voices = t.voices.load(); bpm = t.bpm.load(); repaint(); } }
void Status::paint (juce::Graphics& g)
{
    auto r = getLocalBounds(); auto line = [&] (const juce::String& a, const juce::String& b) { auto q = r.removeFromTop (18); g.setFont (font (12.5f)); g.setColour (col::dim); g.drawText (a, q, juce::Justification::centredLeft); g.setColour (col::text); g.drawText (b, q, juce::Justification::centredRight); };
    line ("Voices", juce::String (std::max (0, voices)) + " / 16"); line ("Tempo", juce::String (bpm)); auto q = r.removeFromTop (18); g.setColour (col::dim); g.drawText ("MIDI", q, juce::Justification::centredLeft); g.setColour (glow > 0 ? col::terra : col::line); g.fillEllipse (juce::Rectangle<float> (8, 8).withCentre ({ (float) q.getRight() - 5, (float) q.getCentreY() }));
}
KeyboardPanel::KeyboardPanel (StregaProcessor& pr) : Panel (pr, {}), status (add<Status> (pr)), glideMode (choice (P::GlideMode)), priority (choice (P::Priority)), clock (choice (P::ClockSource)), bpm (add<ValueBar> (pr, P::InternalBpm)), keys (add<Keys> (pr))
{ k = { &knob (P::Glide, "Glide"), &knob (P::BendRange, "Bend"), &knob (P::VelSens, "Velocity"), &knob (P::StereoSpread, "Spread"), &knob (P::UniVoices, "Unison"), &knob (P::UniDetune, "Detune"), &knob (P::UniSpread, "Uni width"), nullptr }; }
void KeyboardPanel::resized()
{
    auto r = getLocalBounds().reduced (12, 7); status.setBounds (r.removeFromLeft (92).withSizeKeepingCentre (92, 54)); r.removeFromLeft (12); auto q = r.removeFromLeft (366); q.expand (0, 3); row (q, { k[0], k[1], k[2], k[3], k[4], k[5], k[6] }); r.removeFromLeft (10);
    auto a = r.removeFromLeft (132); glideMode.setBounds (a.removeFromTop (26)); priority.setBounds (a.removeFromBottom (26)); r.removeFromLeft (6); a = r.removeFromLeft (112); clock.setBounds (a.removeFromTop (26)); bpm.setBounds (a.removeFromBottom (26)); r.removeFromLeft (14); keys.setBounds (r); glideMode.prefix = "Glide: "; priority.prefix = "Voices: "; clock.prefix = "Clock: ";
}
}
