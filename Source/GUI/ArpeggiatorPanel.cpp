#include "ArpeggiatorPanel.h"
namespace strega::ui
{
ArpeggiatorPanel::ArpeggiatorPanel (StregaProcessor& pr) : Panel (pr, "ARPEGGIATOR"), on (add<Toggle> (pr, P::ArpOn, "On")), hold (add<Toggle> (pr, P::ArpHold, "Hold", col::terra)), latch (add<Toggle> (pr, P::ArpLatch, "Latch", col::terra)), mode (choice (P::ArpMode, "Mode")), rate (choice (P::ArpRate, "Rate")), pattern (choice (P::ArpPattern, "Pattern")), dir (choice (P::ArpDir, "Direction")), len (choice (P::ArpLen, "Note length")), oct (choice (P::ArpOct, "Octaves"))
{ k = { &knob (P::ArpGate, "Gate"), &knob (P::ArpSwing, "Swing"), &knob (P::ArpVel, "Velocity"), &knob (P::ArpRandom, "Random"), &knob (P::ArpProb, "Probability"), &knob (P::ArpRatchet, "Ratchet"), &knob (P::ArpRepeat, "Repeat"), nullptr }; }
void ArpeggiatorPanel::resized()
{
    auto r = getLocalBounds(); auto t = r.removeFromTop (kTitle); on.setBounds (t.removeFromRight (52).withTrimmedRight (8)); latch.setBounds (t.removeFromRight (62)); hold.setBounds (t.removeFromRight (58)); r = r.reduced (12, 0);
    auto line = [] (juce::Rectangle<int> a, std::initializer_list<juce::Component*> c) { const int n = (int) c.size(), w = (a.getWidth() - 6 * (n - 1)) / n; int i = 0; for (auto* x : c) x->setBounds (a.getX() + (w + 6) * i++, a.getY(), w, a.getHeight()); };
    r.removeFromTop (2); line (r.removeFromTop (40), { &mode, &rate, &pattern }); r.removeFromTop (6); line (r.removeFromTop (40), { &dir, &len, &oct }); r.removeFromTop (8); row (r.removeFromTop (72), { k[0], k[1], k[2], k[3] }); r.removeFromTop (4); row (r.removeFromTop (72), { k[4], k[5], k[6], nullptr });
}
}
