#include "RandomizePanel.h"
namespace strega::ui
{
void BigButton::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1); g.setColour (juce::Colour (0xff0c0d0d)); g.fillRoundedRectangle (r, 6); r = r.reduced (3); if (down) r.translate (0, 1);
    const auto a = down ? col::terra.darker (0.35f) : (hover ? col::terra.brighter (0.12f) : col::terra); g.setGradientFill (juce::ColourGradient (a.brighter (0.10f), 0, r.getY(), a.darker (0.28f), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 4.5f); if (! down) { g.setColour (juce::Colours::white.withAlpha (0.16f)); g.fillRect (r.reduced (5, 0).removeFromTop (1)); }
    g.setColour (juce::Colour (0xff1a0d07)); g.setFont (font (21, Weight::SemiBold).withExtraKerningFactor (0.13f)); g.drawText (text, r, juce::Justification::centred);
}
void ModuleLock::paint (juce::Graphics& g)
{
    const bool on = p.locks.modules[(size_t) mods[0]]; const auto r = getLocalBounds().toFloat().reduced (1, 0); g.setColour (on ? col::terraDim : col::raised); g.fillRoundedRectangle (r, 3); g.setColour (on ? col::terra : col::line); g.drawRoundedRectangle (r.reduced (0.5f), 3, 1);
    const auto c = juce::Point<float> (r.getX() + 11, r.getCentreY()); g.setColour (on ? col::text : col::faint); g.fillRoundedRectangle (juce::Rectangle<float> (7, 5.5f).withCentre (c.translated (0, 2)), 1); juce::Path s; s.addCentredArc (c.x + (on ? 0.0f : 2.4f), c.y - 0.8f, 2.4f, 3.0f, 0, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true); g.strokePath (s, juce::PathStrokeType (1.2f));
    g.setColour (on ? col::text : col::dim); g.setFont (font (12.5f)); g.drawText (text, r.withTrimmedLeft (19), juce::Justification::centredLeft);
}
RandomizePanel::RandomizePanel (StregaProcessor& pr) : Panel (pr, "RANDOMIZE"), go (add<BigButton>()), mode (choice (P::RndMode)), amount (add<Segments> (pr, P::RndIntensity)), undo (add<TextButton> ("Undo")), again (add<TextButton> ("Recall")), seed (add<juce::TextEditor>())
{
    go.setTooltip ("Makes a new sound from the loaded preset. The preset itself is not changed."); undo.setTooltip ("Back to the sound before the last RANDOMIZE. Works up to 32 steps back."); again.setTooltip ("Rebuilds the sound with this seed. Same preset, mode, intensity and seed always give the same sound.");
    go.onClick = [this] { p.randomizeNow ((juce::uint32) (1 + juce::Random::getSystemRandom().nextInt (999999))); refresh(); }; undo.onClick = [this] { p.undoRandomize(); refresh(); }; again.onClick = [this] { p.randomizeNow ((juce::uint32) juce::jlimit (1, 999999, seed.getText().getIntValue())); refresh(); };
    seed.setInputRestrictions (6, "0123456789"); seed.setFont (font (14)); seed.setJustification (juce::Justification::centred); seed.setIndents (4, 3); seed.setTooltip ("Seed of the last random sound"); seed.onReturnKey = [this] { again.onClick(); unfocusAllComponents(); };
    locks = { &add<ModuleLock> (pr, "Tone", std::vector<Module> { Module::Tone }), &add<ModuleLock> (pr, "Time", std::vector<Module> { Module::Time, Module::Routing }), &add<ModuleLock> (pr, "Agit.", std::vector<Module> { Module::Agitation }), &add<ModuleLock> (pr, "Drone", std::vector<Module> { Module::Drone }) }; refresh();
}
void RandomizePanel::refresh() { undo.setEnabled (p.canUndoRandomize()); if (p.lastSeed != shown) { shown = p.lastSeed; seed.setText (shown ? juce::String (shown) : "", false); } }
void RandomizePanel::paint (juce::Graphics& g) { Panel::paint (g); g.setColour (col::dim); g.setFont (font (12.5f)); g.drawText ("Mode", 12, 98, 60, 28, juce::Justification::centredLeft); g.drawText ("Seed", 12, 164, 40, 28, juce::Justification::centredLeft); g.drawText ("Keep unchanged", 12, 200, 200, 16, juce::Justification::centredLeft); }
void RandomizePanel::resized()
{
    const int w = getWidth() - 24; go.setBounds (12, 32, w, 58); mode.setBounds (56, 98, w - 44, 28); amount.setBounds (12, 131, w, 28); seed.setBounds (48, 165, 70, 26); again.setBounds (124, 165, (w - 118) / 2 - 1, 26); undo.setBounds (again.getRight() + 6, 165, getWidth() - 12 - again.getRight() - 6, 26);
    row ({ 11, 220, w + 2, 26 }, { locks[0], locks[1], locks[2], locks[3] });
}
}
