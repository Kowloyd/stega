#include "Widgets.h"

namespace strega::ui
{
ParamControl::ParamControl (StregaProcessor& pr, int i, juce::String l) : p (pr), idx (i), label (std::move (l)) { rebind (i); setRepaintsOnMouseActivity (false); }
void ParamControl::rebind (int i)
{
    idx = i; editor.reset(); att = std::make_unique<juce::ParameterAttachment> (p.param (i), [this] (float) { changed(); }); setTooltip (tipFor (i)); changed();
}
void ParamControl::step (int d) { const float m = params()[(size_t) idx].max; att->setValueAsCompleteGesture (std::clamp (std::round (value()) + (float) d, 0.0f, m)); }
void ParamControl::drawLock (juce::Graphics& g, juce::Point<float> c)
{
    if (p.locks.params[(size_t) idx]) { g.setColour (col::terra); g.fillRoundedRectangle (juce::Rectangle<float> (6, 5).withCentre (c.translated (0, 1.5f)), 1); g.drawEllipse (juce::Rectangle<float> (3.6f, 4.4f).withCentre (c.translated (0, -1.4f)), 1.1f); }
    if (p.midiLearnTarget() == idx) { g.setColour (col::terra); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1), 4, 1.5f); }
}
void ParamControl::contextMenu()
{
    juce::PopupMenu m; const bool locked = p.locks.params[(size_t) idx]; const int cc = p.ccFor (idx);
    m.addSectionHeader (juce::String (params()[(size_t) idx].name)); m.addItem (1, "Type a value"); m.addItem (2, "Reset to default"); m.addSeparator(); m.addItem (3, "Lock against RANDOMIZE", true, locked); m.addSeparator();
    m.addItem (4, p.midiLearnTarget() == idx ? "Waiting for a controller..." : (cc >= 0 ? "Learn another MIDI controller (now CC " + juce::String (cc) + ")" : "Learn MIDI controller")); if (cc >= 0 || p.midiLearnTarget() == idx) m.addItem (5, "Forget MIDI controller");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe = juce::Component::SafePointer<ParamControl> (this)] (int r)
    {
        if (safe == nullptr) return; auto& s = *safe;
        switch (r) { case 1: s.typeValue(); break; case 2: s.att->setValueAsCompleteGesture (params()[(size_t) s.idx].def); break; case 3: s.p.locks.params.flip ((size_t) s.idx); s.repaint(); break; case 4: s.p.startMidiLearn (s.idx); s.repaint(); break; case 5: s.p.clearMidiLearn (s.idx); s.repaint(); break; default: break; }
    });
}
void ParamControl::typeValue()
{
    editor = std::make_unique<juce::TextEditor>(); addAndMakeVisible (*editor); editor->setFont (font (13)); editor->setJustification (juce::Justification::centred); editor->setBounds (getLocalBounds().removeFromBottom (20).reduced (1, 0)); editor->setText (formatValue (idx, value()), false); editor->selectAll(); editor->grabKeyboardFocus();
    auto close = [safe = juce::Component::SafePointer<ParamControl> (this)] (bool use) { juce::MessageManager::callAsync ([safe, use] { if (safe == nullptr || safe->editor == nullptr) return; if (use) safe->att->setValueAsCompleteGesture (parseValue (safe->idx, safe->editor->getText())); safe->editor.reset(); safe->repaint(); }); };
    editor->onReturnKey = [close] { close (true); }; editor->onEscapeKey = [close] { close (false); }; editor->onFocusLost = [close] { close (true); };
}

// ---------------------------------------------------------------- Knob
Knob::Knob (StregaProcessor& pr, int i, juce::String l, Size s) : ParamControl (pr, i, std::move (l)), size (s) {}
void Knob::paint (juce::Graphics& g)
{
    const auto& d = params()[(size_t) idx]; auto r = getLocalBounds().toFloat(); const float textH = size == Size::Large ? 17.0f : 15.0f; auto t = r.removeFromBottom (textH);
    const float dia = std::min (std::min (r.getWidth(), r.getHeight()) - 6.0f, size == Size::Large ? 56.0f : 40.0f); const auto c = r.getCentre().translated (0, 1); const float rad = dia * 0.5f;
    const float a0 = -2.36f, a1 = 2.36f, n = p.param (idx).getValue(), a = a0 + (a1 - a0) * n; const bool bi = (d.min < 0 && d.max == -d.min) || (d.kind == Kind::Choice && d.choices[0][0] == '-' && idx != P::SubOct); const float from = bi ? 0.0f : a0;
    juce::Path track, arc; track.addCentredArc (c.x, c.y, rad, rad, 0, a0, a1, true); g.setColour (col::line); g.strokePath (track, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (std::abs (a - from) > 0.01f) { arc.addCentredArc (c.x, c.y, rad, rad, 0, std::min (from, a), std::max (from, a), true); g.setColour (isEnabled() ? col::gold : col::goldDim); g.strokePath (arc, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
    const float k = rad - (size == Size::Large ? 6.0f : 4.8f);                                           // the cap: dark anodised metal
    g.setGradientFill (juce::ColourGradient (juce::Colour (hover || dragging ? 0xff45494c : 0xff3a3e41), c.x, c.y - k, juce::Colour (0xff1e2022), c.x, c.y + k, false)); g.fillEllipse (juce::Rectangle<float> (2 * k, 2 * k).withCentre (c));
    g.setColour (juce::Colour (0xff0b0c0c)); g.drawEllipse (juce::Rectangle<float> (2 * k, 2 * k).withCentre (c), 1.0f);
    const auto tip = c.getPointOnCircumference (k - 2.5f, a), in = c.getPointOnCircumference (k * 0.42f, a); g.setColour (col::text); g.drawLine ({ in, tip }, size == Size::Large ? 2.4f : 2.0f);
    drawLock (g, { c.x + rad + 1.0f, c.y - rad + 4.0f });
    if (editor == nullptr) { const bool show = hover || dragging; g.setFont (font (size == Size::Large ? 13.5f : 12.5f)); g.setColour (show ? col::gold : col::dim); g.drawFittedText (show ? formatValue (idx, value()) : label, t.toNearestInt().expanded (3, 0), juce::Justification::centred, 1, 0.8f); }
}
void Knob::mouseDown (const juce::MouseEvent& e) { if (e.mods.isPopupMenu()) { contextMenu(); return; } dragging = true; start = p.param (idx).getValue(); lastY = 0; att->beginGesture(); e.source.enableUnboundedMouseMovement (true); }
void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return; const float d = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()); start += (d - lastY) / (e.mods.isShiftDown() || e.mods.isCommandDown() ? 1600.0f : 190.0f); lastY = d;
    att->setValueAsPartOfGesture (p.param (idx).convertFrom0to1 (juce::jlimit (0.0f, 1.0f, start)));
}
void Knob::mouseUp (const juce::MouseEvent&) { if (dragging) { dragging = false; att->endGesture(); repaint(); } }
void Knob::mouseDoubleClick (const juce::MouseEvent&) { att->setValueAsCompleteGesture (params()[(size_t) idx].def); }
void Knob::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (dragging) return; const float s = (w.isReversed ? -w.deltaY : w.deltaY); if (params()[(size_t) idx].kind == Kind::Choice) { step (s > 0 ? 1 : -1); return; }
    att->setValueAsCompleteGesture (p.param (idx).convertFrom0to1 (juce::jlimit (0.0f, 1.0f, p.param (idx).getValue() + s * 0.12f)));
}

// ---------------------------------------------------------------- ValueBar
static juce::Rectangle<int> withCaption (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& label)
{
    if (label.isNotEmpty()) { g.setFont (font (12)); g.setColour (col::dim); g.drawFittedText (label, r.removeFromTop (15), juce::Justification::centredLeft, 1, 0.8f); }
    return r;
}
ValueBar::ValueBar (StregaProcessor& pr, int i, juce::String l) : ParamControl (pr, i, std::move (l)) { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); }
void ValueBar::paint (juce::Graphics& g)
{
    const auto r = withCaption (g, getLocalBounds(), label).toFloat(); drawWell (g, r); const auto& d = params()[(size_t) idx]; const float n = p.param (idx).getValue(); auto in = r.reduced (2);
    const float x0 = d.min < 0 ? in.getX() + in.getWidth() * d.toNorm (0) : in.getX(), x1 = in.getX() + in.getWidth() * n; g.setColour (col::goldDim.withAlpha (isEnabled() ? 0.85f : 0.4f)); g.fillRect (juce::Rectangle<float>::leftTopRightBottom (std::min (x0, x1), in.getY(), std::max (x0, x1), in.getBottom()));
    if (d.min < 0) { g.setColour (col::faint); g.fillRect (x0 - 0.5f, in.getY(), 1.0f, 3.0f); g.fillRect (x0 - 0.5f, in.getBottom() - 3.0f, 1.0f, 3.0f); }
    if (editor == nullptr) { g.setColour (isEnabled() ? col::text : col::faint); g.setFont (font (12.5f)); g.drawText (formatValue (idx, value()), r, juce::Justification::centred); } drawLock (g, { r.getRight() - 6, r.getY() + 5 });
}
void ValueBar::mouseDown (const juce::MouseEvent& e) { if (e.mods.isPopupMenu()) { contextMenu(); return; } dragging = true; start = p.param (idx).getValue(); att->beginGesture(); }
void ValueBar::mouseDrag (const juce::MouseEvent& e) { if (dragging) att->setValueAsPartOfGesture (p.param (idx).convertFrom0to1 (juce::jlimit (0.0f, 1.0f, start + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / (e.mods.isShiftDown() ? 1200.0f : 160.0f)))); }
void ValueBar::mouseUp (const juce::MouseEvent&) { if (dragging) { dragging = false; att->endGesture(); } }
void ValueBar::mouseDoubleClick (const juce::MouseEvent&) { att->setValueAsCompleteGesture (params()[(size_t) idx].def); }

// ---------------------------------------------------------------- Choice
Choice::Choice (StregaProcessor& pr, int i, juce::String l) : ParamControl (pr, i, std::move (l)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
void Choice::paint (juce::Graphics& g)
{
    const auto r = withCaption (g, getLocalBounds(), label).toFloat(); g.setColour (hover ? juce::Colour (0xff2e3234) : col::raised); g.fillRoundedRectangle (r, 3); g.setColour (col::line); g.drawRoundedRectangle (r.reduced (0.5f), 3, 1);
    const bool none = formatValue (idx, value()) == "None"; const auto shownText = prefix + formatValue (idx, value()); if (editor == nullptr) { g.setColour (! isEnabled() || none ? col::faint : col::text); g.setFont (font (13)); g.drawFittedText (shownText, r.toNearestInt().withTrimmedLeft (8).withTrimmedRight (17), juce::Justification::centredLeft, 1, 0.75f); }
    juce::Path t; const float x = r.getRight() - 10, y = r.getCentreY(); t.startNewSubPath (x - 3.5f, y - 1.8f); t.lineTo (x, y + 1.8f); t.lineTo (x + 3.5f, y - 1.8f); g.setColour (col::dim); g.strokePath (t, juce::PathStrokeType (1.3f)); drawLock (g, { r.getRight() - 6, r.getY() + 4 });
}
void Choice::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { contextMenu(); return; }
    const auto& d = params()[(size_t) idx]; juce::PopupMenu m; const int cur = juce::roundToInt (value()), n = (int) d.choices.size();
    if (n == (int) modDests().size())                                                                    // modulation destinations: grouped by module and by oscillator/drone/LFO
    {
        m.addItem (1, "None", true, cur == 0); std::vector<std::pair<juce::String, juce::PopupMenu>> groups;
        for (int i = 1; i < n; ++i)
        {
            const auto& t = params()[(size_t) modDests()[(size_t) i]]; juce::String grp = juce::String (moduleNames()[(size_t) t.module]); const juce::String nm (t.name); const auto w = nm.upToFirstOccurrenceOf (" ", false, false);
            if ((w == "Osc" || w == "Drone" || w == "LFO") && juce::CharacterFunctions::isDigit (nm.fromFirstOccurrenceOf (" ", false, false)[0])) grp = w + " " + nm.fromFirstOccurrenceOf (" ", false, false).substring (0, 1);
            auto it = std::find_if (groups.begin(), groups.end(), [&] (auto& x) { return x.first == grp; }); if (it == groups.end()) { groups.push_back ({ grp, {} }); it = groups.end() - 1; } it->second.addItem (i + 1, nm, true, i == cur);
        }
        for (auto& [name, sub] : groups) m.addSubMenu (name, sub);
    }
    else for (int i = 0; i < n; ++i) m.addItem (i + 1, d.choices[(size_t) i], true, i == cur);
    auto o = juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()); if (n > 24 && n < 100) o = o.withMinimumNumColumns (n > 40 ? 3 : 2); if (n < 25) o = o.withItemThatMustBeVisible (cur + 1);
    m.showMenuAsync (o, [safe = juce::Component::SafePointer<Choice> (this)] (int r) { if (safe != nullptr && r > 0) safe->att->setValueAsCompleteGesture ((float) (r - 1)); });
}
void Choice::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) { wheel += w.deltaY; if (std::abs (wheel) > 0.12f) { step (wheel > 0 ? -1 : 1); wheel = 0; } }

// ---------------------------------------------------------------- Toggle, Segments
Toggle::Toggle (StregaProcessor& pr, int i, juce::String l, juce::Colour c) : ParamControl (pr, i, std::move (l)), lamp (c) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
void Toggle::paint (juce::Graphics& g)
{
    const bool on = value() > 0.5f; auto r = getLocalBounds().toFloat(); const auto c = juce::Point<float> (r.getX() + 8, r.getCentreY());
    if (on) { g.setGradientFill (juce::ColourGradient (lamp.withAlpha (0.45f), c.x, c.y, lamp.withAlpha (0.0f), c.x + 9, c.y, true)); g.fillEllipse (juce::Rectangle<float> (18, 18).withCentre (c)); }
    g.setColour (on ? lamp : col::well); g.fillEllipse (juce::Rectangle<float> (9, 9).withCentre (c)); g.setColour (on ? lamp.brighter (0.4f) : col::faint); g.drawEllipse (juce::Rectangle<float> (9, 9).withCentre (c), 1);
    g.setColour (on ? col::text : col::dim); g.setFont (font (13)); g.drawFittedText (label, r.withTrimmedLeft (18).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f); drawLock (g, { r.getRight() - 5, r.getY() + 6 });
}
void Toggle::mouseDown (const juce::MouseEvent& e) { if (e.mods.isPopupMenu()) contextMenu(); else att->setValueAsCompleteGesture (value() > 0.5f ? 0.0f : 1.0f); }

Segments::Segments (StregaProcessor& pr, int i, juce::StringArray n) : ParamControl (pr, i, {}), names (std::move (n)) { if (names.isEmpty()) for (auto& c : params()[(size_t) i].choices) names.add (c); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
static void drawSegments (juce::Graphics& g, juce::Rectangle<float> r, const juce::StringArray& names, int cur)
{
    drawWell (g, r); const float w = r.getWidth() / (float) names.size();
    for (int i = 0; i < names.size(); ++i)
    {
        const juce::Rectangle<float> c (r.getX() + w * (float) i, r.getY(), w, r.getHeight()); if (i == cur) { g.setColour (juce::Colour (0xff34383b)); g.fillRoundedRectangle (c.reduced (2), 2.5f); }
        g.setColour (i == cur ? col::gold : col::dim); g.setFont (font (13, i == cur ? Weight::Medium : Weight::Regular)); g.drawFittedText (names[i], c.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 0.75f);
    }
}
void Segments::paint (juce::Graphics& g) { drawSegments (g, getLocalBounds().toFloat(), names, juce::roundToInt (value())); }
void Segments::mouseDown (const juce::MouseEvent& e) { if (e.mods.isPopupMenu()) contextMenu(); else att->setValueAsCompleteGesture ((float) juce::jlimit (0, names.size() - 1, e.x * names.size() / std::max (1, getWidth()))); }

// ---------------------------------------------------------------- Tabs, TextButton, Panel
juce::Rectangle<float> Tabs::cell (int i) const { const float w = (float) getWidth() / (float) names.size(); return { w * (float) i, 0, w, (float) getHeight() }; }
void Tabs::paint (juce::Graphics& g)
{
    if (style == Style::Box) { drawSegments (g, getLocalBounds().toFloat(), names, current); return; }
    g.setColour (col::line); g.fillRect (0, getHeight() - 1, getWidth(), 1);
    for (int i = 0; i < names.size(); ++i) { const auto c = cell (i); g.setColour (i == current ? col::text : col::dim); g.setFont (font (13.5f, i == current ? Weight::Medium : Weight::Regular)); g.drawText (names[i], c, juce::Justification::centred); if (i == current) { g.setColour (col::gold); g.fillRect (c.reduced (6, 0).removeFromBottom (2)); } }
}
void Tabs::mouseDown (const juce::MouseEvent& e) { select (juce::jlimit (0, names.size() - 1, e.x * names.size() / std::max (1, getWidth()))); }
void TextButton::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); g.setColour (down ? col::well : (hover && isEnabled() ? juce::Colour (0xff33373a) : col::raised)); g.fillRoundedRectangle (r, 3); g.setColour (col::line); g.drawRoundedRectangle (r.reduced (0.5f), 3, 1);
    g.setColour (isEnabled() ? colour : col::faint); g.setFont (font (13, Weight::Medium)); g.drawFittedText (text, getLocalBounds().reduced (3, 0), juce::Justification::centred, 1, 0.8f);
}
void Panel::paint (juce::Graphics& g)
{
    if (framed) drawPanel (g, getLocalBounds().toFloat());
    if (title.isNotEmpty()) { g.setColour (col::text); g.setFont (caps (14.0f)); g.drawText (title, 14, 0, 260, kTitle, juce::Justification::centredLeft); }
}

juce::String tipFor (int i)
{
    static const std::map<int, const char*> t {
        { P::Instability, "From a stable note to an unpredictable organic texture: pitch, level, fold and filter of every voice begin to wander on their own." }, { P::Drift, "Slow analogue detuning, different for every oscillator of every voice." },
        { P::Harmonicity, "Pulls oscillators 2 and 3 towards whole-number ratios of oscillator 1." }, { P::Inharmonicity, "Stretches oscillators 2 and 3 away from whole-number ratios: bells and metal." }, { P::Interact, "Lets oscillators 1 and 2 bend each other's shape." },
        { P::Fold, "Folds the wave back on itself. More fold, more harmonics." }, { P::ModDepth, "Overall depth of FM, cross modulation, ring modulation and filter FM." }, { P::ToneFb, "Feeds each voice back into its own first oscillator." },
        { P::Accum, "Smears every repeat into the next until echoes become texture." }, { P::Freeze, "Holds what is in the delay line and stops listening to the input." }, { P::Infinite, "Repeats never fade, and new sound still enters." }, { P::Exciter, "Internal noise bursts that make the Time module sound without any input." },
        { P::TimeMode, "Insert: cross-fade. Parallel: added to the dry sound. Network: denser, cross-coupled feedback. Texture: the module plays itself, input is ignored." }, { P::RouteMode, "Serial: Tone, Time, Agitation in a row. Parallel: Tone goes straight out next to Time. Feedback: the output returns to Time and Tone." },
        { P::ParallelMix, "Adds the untouched Tone Engine next to the serial or feedback path." }, { P::RouteFb, "How much of the output returns to the Time module. Works in Feedback routing." }, { P::RouteFbTone, "How much of the returned signal also reaches the oscillators. Works in Feedback routing." },
        { P::Agitate, "Depth of the whole modulation matrix at once." }, { P::AgFilter, "A restless low-pass filter moved by the module's own randomness." }, { P::AgTremor, "Irregular tremolo that follows Chaos Rate." }, { P::Priority, "Which notes may be stolen first when all 16 voices are in use." },
        { P::ClockSource, "Auto: follows the DAW while it plays, runs freely at its tempo otherwise. Host only: silent when the DAW is stopped. Internal: uses the BPM next to it." }, { P::SeqTrig, "Free run: plays by itself. Key transpose: plays while a key is held, from that key. Key + live: the same, and your notes sound too." },
        { P::ArpHold, "Keys keep playing after release, new keys are added." }, { P::ArpLatch, "Keys keep playing after release, a new chord replaces the old one." }, { P::RndIntensity, "How far the result may move away from the loaded preset." } };
    const auto it = t.find (i); return it == t.end() ? juce::String() : juce::String (it->second);
}
}
