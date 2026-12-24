// Loads the built plugin the way a DAW does: scan, instantiate, play, save the state, reload it, open the editor.
#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
static int failures = 0; static void check (bool ok, const juce::String& t) { if (! ok) ++failures; std::cout << (ok ? " ok   " : "FAIL  ") << t << std::endl; }
#if JUCE_LINUX
// JUCE's own X11 embedding (host side) asks for a property of a window that does not exist yet. Xlib's default reaction is to end the
// process; real hosts install a handler that carries on, so this one does too.
static int ignoreXError (void*, void*) { return 0; }
static void installXErrorHandler() { static juce::DynamicLibrary x ("libX11.so.6"); if (auto* f = x.getFunction ("XSetErrorHandler")) reinterpret_cast<void* (*) (int (*) (void*, void*))> (f) (ignoreXError); }
#else
static void installXErrorHandler() {}
#endif
struct Head : juce::AudioPlayHead { double ppq = 0; juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setIsPlaying (true); p.setBpm (120.0); p.setPpqPosition (ppq); p.setTimeInSamples ((juce::int64) (ppq * 24000)); return p; } };
static float play (juce::AudioPluginInstance& p, Head& h, std::vector<int> notes, double seconds)
{
    juce::AudioBuffer<float> b (2, 256); double e = 0; int n = 0; const int blocks = (int) (seconds * 48000 / 256);
    for (int i = 0; i < blocks; ++i) { juce::MidiBuffer m; if (i == 0) for (int k : notes) m.addEvent (juce::MidiMessage::noteOn (1, k, 0.8f), 3); if (i == blocks * 2 / 3) for (int k : notes) m.addEvent (juce::MidiMessage::noteOff (1, k), 0); b.clear(); p.processBlock (b, m); h.ppq += 256.0 / 24000; e += b.getRMSLevel (0, 0, 256); ++n; } return (float) (e / n);
}
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init; if (argc < 2) return 1; juce::AudioPluginFormatManager fm; fm.addDefaultFormats(); juce::OwnedArray<juce::PluginDescription> found; const juce::String path = juce::String::fromUTF8 (argv[1]);
    for (auto* f : fm.getFormats()) if (f->fileMightContainThisPluginType (path)) f->findAllTypesForFile (found, path);
    check (found.size() == 1, "the scanner finds one plugin"); if (found.isEmpty()) return 1; check (found[0]->isInstrument, "it is an instrument: " + found[0]->name + " " + found[0]->version + " (" + found[0]->pluginFormatName + ")");
    juce::String err; Head h; auto p = fm.createPluginInstance (*found[0], 48000, 256, err); check (p != nullptr, "it opens " + err); if (p == nullptr) return 1; p->setPlayHead (&h); p->enableAllBuses(); p->prepareToPlay (48000, 256);
    check (p->getParameters().size() >= 417, "parameters visible to the host: " + juce::String (p->getParameters().size())); check (play (*p, h, {}, 0.3) < 1.0e-4f, "silent without notes"); const float a = play (*p, h, { 48, 55, 60, 64 }, 2.0); check (a > 0.005f, "a chord sounds, level " + juce::String (a, 4));
    juce::AudioProcessorParameter* cut = nullptr; for (auto* x : p->getParameters()) if (x->getName (64) == "Cutoff") cut = x; check (cut != nullptr, "Cutoff can be automated"); if (cut) { cut->setValueNotifyingHost (0.123f); play (*p, h, { 48 }, 0.3); }
    juce::MemoryBlock s; p->getStateInformation (s); auto q = fm.createPluginInstance (*found[0], 48000, 256, err); q->prepareToPlay (48000, 256); q->setStateInformation (s.getData(), (int) s.getSize()); juce::MessageManager::getInstance()->runDispatchLoopUntil (200); int diff = 0; for (int i = 0; i < p->getParameters().size(); ++i) diff += std::abs (p->getParameters()[i]->getValue() - q->getParameters()[i]->getValue()) > 1.0e-5f; check (diff == 0 && s.getSize() > 1000, "a new instance restores the complete state, differences: " + juce::String (diff));
    for (double sr : { 44100.0, 96000.0, 192000.0 }) { p->releaseResources(); p->prepareToPlay (sr, 512); juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 50, 0.9f), 0); bool ok = true; float pk = 0; for (int i = 0; i < 200; ++i) { b.clear(); p->processBlock (b, m); m.clear(); pk = std::max (pk, b.getMagnitude (0, 512)); ok = ok && std::isfinite (pk); } check (ok && pk > 0.001f && pk <= 1.0f, "runs at " + juce::String (sr)); }
    if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr) { std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditorIfNeeded()); check (ed != nullptr && ed->getWidth() > 600, "the editor opens" + (ed ? " at " + juce::String (ed->getWidth()) + " x " + juce::String (ed->getHeight()) : juce::String())); if (ed) { installXErrorHandler(); juce::DocumentWindow w ("host", juce::Colours::black, 0); w.setUsingNativeTitleBar (true); w.setContentNonOwned (ed.get(), true); w.setTopLeftPosition (20, 20); w.setVisible (true); juce::MessageManager::getInstance()->runDispatchLoopUntil (1500); if (argc > 2) juce::Thread::sleep (juce::String (argv[2]).getIntValue()); w.clearContentComponent(); juce::MessageManager::getInstance()->runDispatchLoopUntil (100); } ed.reset(); check (true, "the editor closes cleanly"); } else std::cout << " --   no display, editor not tested" << std::endl;
    q.reset(); p.reset(); std::cout << failures << " failed" << std::endl; return failures;
}
