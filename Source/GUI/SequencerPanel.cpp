#include "SequencerPanel.h"
namespace strega::ui
{
int StepGrid::pattern() const { return juce::roundToInt (p.param (P::SeqPattern).convertFrom0to1 (p.param (P::SeqPattern).getValue())); }
int StepGrid::length() const { return juce::roundToInt (p.param (P::SeqLength).convertFrom0to1 (p.param (P::SeqLength).getValue())) + 1; }
void StepGrid::refresh()
{
    auto& t = p.engine.telemetry; const int s = layer >= LaneA ? t.laneStep[(size_t) (layer - LaneA)].load() : t.seqStep.load(); const auto rev = p.engine.patterns.revision.load();
    if (s != playing || rev != seenRev || pattern() != seenPattern || length() != seenLength)
    {
        if (seenPattern != pattern() || (rev != seenRev && lastStep < 0)) { int lo = 127, hi = 0; for (int i = 0; i < 32; ++i) { const auto q = p.engine.patterns.get (pattern(), i); if (q.on) { lo = std::min (lo, q.note); hi = std::max (hi, q.note); } } if (hi >= lo && (lo < base || hi > base + 24)) base = juce::jlimit (0, 103, (lo + hi) / 2 - 12); }
        playing = s; seenRev = rev; seenPattern = pattern(); seenLength = length(); repaint();
    }
}
void StepGrid::paint (juce::Graphics& g)
{
    const auto b = bars(); drawWell (g, b.toFloat().expanded (1), 3); const int n = shown(), len = length(), pat = pattern(); const float w = (float) b.getWidth() / (float) n; static const char* nn[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; g.setFont (font (12));
    if (layer == Note) for (int k = 0; k <= 24; ++k) { const int note = base + k; if (note % 12) continue; const float y = (float) b.getBottom() - ((float) k + 0.5f) / 25.0f * (float) b.getHeight(); g.setColour (col::lineSoft); g.fillRect ((float) b.getX(), y, (float) b.getWidth(), 1.0f); g.setColour (col::dim); g.drawText ("C" + juce::String (note / 12 - 2), 0, (int) y - 8, 32, 16, juce::Justification::centredRight); }
    else { static const char* top[] { "", "127", "100", "100", "4", "+1", "+1", "+1", "+1", "+1" }; g.setColour (col::dim); g.drawText (top[layer], 0, b.getY(), 32, 14, juce::Justification::centredRight); g.drawText (layer >= Mod ? "-1" : (layer == Ratchet ? "1" : "0"), 0, b.getBottom() - 14, 32, 14, juce::Justification::centredRight); }
    for (int i = 0; i < n; ++i)
    {
        const auto s = p.engine.patterns.get (pat, i); const juce::Rectangle<float> c ((float) b.getX() + w * (float) i, (float) b.getY(), w, (float) b.getHeight()); const bool in = i < len && ! s.skip;
        if (i % 4 == 0 && i) { g.setColour (col::line); g.fillRect (c.getX(), c.getY(), 1.0f, c.getHeight()); } if (i == playing) { g.setColour (juce::Colour (0x18ffffff)); g.fillRect (c); }
        const auto main = (i == playing ? col::text : col::gold).withMultipliedAlpha (in ? 1.0f : 0.25f); const auto q = c.reduced (w * 0.14f, 2);
        if (layer == Note)
        {
            if (! s.on) continue; const float h = c.getHeight() / 25.0f, k = (float) (s.note - base); const bool off = k < 0 || k > 24; const float y = c.getBottom() - (juce::jlimit (0.0f, 24.0f, k) + 1) * h; g.setColour (s.tie ? main.withMultipliedAlpha (0.45f) : main);
            const auto bar = juce::Rectangle<float> (q.getX(), y, s.tie ? c.getWidth() : q.getWidth() * std::max (0.25f, (float) s.gate * 0.01f), std::max (5.0f, h)); if (off) g.drawRect (bar, 1); else g.fillRoundedRectangle (bar, 1.5f);
        }
        else
        {
            float v = 0; switch (layer) { case Velocity: v = (float) s.vel / 127.0f; break; case Gate: v = (float) s.gate * 0.01f; break; case Probability: v = (float) s.prob * 0.01f; break; case Ratchet: v = (float) s.ratchet * 0.25f; break; case Mod: v = s.mod; break; default: v = p.engine.patterns.lane (pat, layer - LaneA, i); }
            const bool bi = layer >= Mod; const auto cc = layer >= LaneA ? (i == playing ? col::text : col::terra).withMultipliedAlpha (i < len ? 1.0f : 0.25f) : (s.on || layer == Mod ? main : main.withMultipliedAlpha (0.35f)); g.setColour (cc);
            if (bi) { const float mid = q.getCentreY(), h = v * q.getHeight() * 0.5f; g.fillRect (juce::Rectangle<float> (q.getX(), std::min (mid, mid - h), q.getWidth(), std::max (2.0f, std::abs (h)))); } else g.fillRect (q.withTrimmedTop (q.getHeight() * (1.0f - v)));
        }
    }
    static const char* fn[] { "On", "Tie", "Slide", "Skip" };
    for (int f = 0; f < 4; ++f)
    {
        const int y = b.getBottom() + 4 + f * 15; g.setColour (col::dim); g.setFont (font (12)); g.drawText (fn[f], 0, y, 32, 14, juce::Justification::centredRight);
        for (int i = 0; i < n; ++i) { const auto s = p.engine.patterns.get (pat, i); const bool on = f == 0 ? s.on : (f == 1 ? s.tie : (f == 2 ? s.slide : s.skip)); const juce::Rectangle<float> c ((float) b.getX() + w * (float) i + 1.5f, (float) y + 1, w - 3, 12); g.setColour ((on ? (f == 3 ? col::terra : col::gold) : col::raised).withMultipliedAlpha (i < len ? 1.0f : 0.35f)); g.fillRoundedRectangle (c, 2); }
    }
}
void StepGrid::edit (const juce::MouseEvent& e, bool first)
{
    const auto b = bars(); const int n = shown(), i = juce::jlimit (0, n - 1, (e.x - b.getX()) * n / std::max (1, b.getWidth())), pat = pattern(); auto s = p.engine.patterns.get (pat, i); auto& store = p.engine.patterns; if (first && e.x < b.getX()) return;
    if (first) { const int f = (e.y - b.getBottom() - 4) / 15; flag = e.y >= b.getBottom() + 2 ? juce::jlimit (0, 3, f) : -1; }
    if (flag >= 0) { bool* t = flag == 0 ? &s.on : (flag == 1 ? &s.tie : (flag == 2 ? &s.slide : &s.skip)); if (first) flagValue = ! *t; *t = flagValue; if (flagValue && (flag == 1 || flag == 2)) { s.on = true; if (flag == 1) s.slide = false; else s.tie = false; } store.set (pat, i, s); return; }
    const float v = juce::jlimit (0.0f, 1.0f, 1.0f - (float) (e.y - b.getY()) / (float) std::max (1, b.getHeight()));
    if (layer >= LaneA) { store.setLane (pat, layer - LaneA, i, e.mods.isPopupMenu() ? 0.0f : v * 2 - 1); return; }
    switch (layer)
    {
        case Note: { if (e.mods.isPopupMenu()) { s.on = false; break; } const int note = base + juce::jlimit (0, 24, (int) (v * 25)); if (first && s.on && s.note == note) s.on = false; else { s.on = true; s.note = note; if (first) { p.sendNote (note, 0.6f); juce::Timer::callAfterDelay (160, [pp = &p, note, alive = juce::Component::SafePointer<StepGrid> (this)] { if (alive != nullptr) pp->sendNote (note, 0); }); } } break; }
        case Velocity: s.vel = std::max (1, juce::roundToInt (v * 127)); break; case Gate: s.gate = std::max (5, juce::roundToInt (v * 100)); break; case Probability: s.prob = juce::roundToInt (v * 100); break; case Ratchet: s.ratchet = juce::jlimit (1, 4, (int) (v * 4) + 1); break; case Mod: s.mod = e.mods.isPopupMenu() ? 0 : v * 2 - 1; break; default: break;
    }
    store.set (pat, i, s);
}
void StepGrid::mouseDown (const juce::MouseEvent& e) { lastStep = 0; edit (e, true); repaint(); }
void StepGrid::mouseDrag (const juce::MouseEvent& e) { edit (e, false); repaint(); }
void StepGrid::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) { if (layer == Note) { base = juce::jlimit (0, 103, base + (w.deltaY > 0 ? 1 : -1)); repaint(); } }

SequencerPanel::SequencerPanel (StregaProcessor& pr) : Panel (pr, "SEQUENCER"), on (add<Toggle> (pr, P::SeqOn, "On")), rec (add<Toggle> (pr, P::SeqRec, "Record", col::terra)), pattern (add<Segments> (pr, P::SeqPattern)), random (add<TextButton> ("Random")), clear (add<TextButton> ("Clear")),
    layers (add<Tabs> (juce::StringArray { "Note", "Velocity", "Gate", "Prob.", "Ratchet", "Mod", "Lane A", "Lane B", "Lane C", "Lane D" })), grid (add<StepGrid> (pr))
{
    main = { &choice (P::SeqLength, "Steps"), &choice (P::SeqRate, "Rate"), &choice (P::SeqDir, "Direction"), &choice (P::SeqTrig, "Trigger"), &choice (P::SeqTranspose, "Transpose"), &add<ValueBar> (pr, P::SeqSwing, "Swing"), &add<ValueBar> (pr, P::SeqGate, "Gate") };
    const int b = P::Lane1; lane = { &add<Toggle> (pr, b + P::LaOn, "Lane on", col::terra), &choice (b + P::LaDest, "Destination"), &add<ValueBar> (pr, b + P::LaDepth, "Depth"), &choice (b + P::LaRate, "Rate"), &choice (b + P::LaDir, "Direction"), &add<ValueBar> (pr, b + P::LaSmooth, "Smoothing"), &add<Toggle> (pr, b + P::LaRec, "Rec. wheel", col::terra) };
    layers.onChange = [this] (int i) { showLayer (i); }; grid.setTooltip ("Draw with the mouse. Right-click clears a step. The wheel moves the note range.");
    random.setTooltip ("Writes a new pattern and new lane shapes. Only the visible pattern changes."); rec.setTooltip ("Play notes on the keyboard: they land on the playing step, or one after another while the sequencer is stopped.");
    random.onClick = [this] { juce::Random r; const int pt = juce::roundToInt (p.param (P::SeqPattern).convertFrom0to1 (p.param (P::SeqPattern).getValue())), len = juce::roundToInt (p.param (P::SeqLength).convertFrom0to1 (p.param (P::SeqLength).getValue())) + 1; const auto np = makePattern ((uint32_t) r.nextInt (1 << 30), r.nextInt (8), 0.45f + 0.45f * r.nextFloat(), len, 48); for (int i = 0; i < kMaxSteps; ++i) { p.engine.patterns.set (pt, i, np.steps[(size_t) i]); for (int l = 0; l < 4; ++l) p.engine.patterns.setLane (pt, l, i, np.lanes[(size_t) l][(size_t) i]); } };
    clear.onClick = [this] { const int pt = juce::roundToInt (p.param (P::SeqPattern).convertFrom0to1 (p.param (P::SeqPattern).getValue())); for (int i = 0; i < kMaxSteps; ++i) { p.engine.patterns.set (pt, i, Step {}); for (int l = 0; l < 4; ++l) p.engine.patterns.setLane (pt, l, i, 0); } };
    showLayer (0);
}
void SequencerPanel::showLayer (int i)
{
    grid.setLayer (i); const bool isLane = i >= StepGrid::LaneA; for (auto* c : main) c->setVisible (! isLane); for (auto* c : lane) c->setVisible (isLane);
    if (isLane && i - StepGrid::LaneA != laneIndex) { const int d = (i - StepGrid::LaneA - laneIndex) * P::LaneStride; laneIndex = i - StepGrid::LaneA; for (auto* c : lane) { auto* q = static_cast<ParamControl*> (c); q->rebind (q->index() + d); } }
}
void SequencerPanel::resized()
{
    auto r = getLocalBounds(); auto t = r.removeFromTop (kTitle); on.setBounds (t.removeFromRight (52).withTrimmedRight (8)); rec.setBounds (t.removeFromRight (74)); clear.setBounds (t.removeFromRight (56).reduced (2, 4)); random.setBounds (t.removeFromRight (66).reduced (2, 4)); t.removeFromLeft (120); pattern.setBounds (t.reduced (8, 4)); r = r.reduced (12, 0).withTrimmedBottom (8);
    layers.setBounds (r.removeFromTop (24)); r.removeFromTop (5); auto b = r.removeFromBottom (40); r.removeFromBottom (5); grid.setBounds (r);
    static const int mw[] { 58, 72, 100, 118, 76, 0, 0 }; { auto a = b; const int rest = (a.getWidth() - 424 - 36) / 2; for (size_t i = 0; i < 7; ++i) { main[i]->setBounds (a.removeFromLeft (mw[i] ? mw[i] : rest)); a.removeFromLeft (6); } }
    { auto a = b; lane[0]->setBounds (a.removeFromLeft (80).withTrimmedTop (15)); lane[6]->setBounds (a.removeFromRight (86).withTrimmedTop (15)); a.removeFromRight (6); static const int lw[] { 150, 90, 72, 96 }; for (size_t i = 0; i < 4; ++i) { lane[i + 1]->setBounds (a.removeFromLeft (lw[i])); a.removeFromLeft (6); } lane[5]->setBounds (a); }
}
}
