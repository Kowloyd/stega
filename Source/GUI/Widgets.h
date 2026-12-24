#pragma once
#include "Theme.h"
#include "../PluginProcessor.h"

namespace strega::ui
{
// Every visible control is one of these and is bound to a real parameter through an attachment.
class ParamControl : public juce::Component, public juce::SettableTooltipClient
{
public:
    ParamControl (StregaProcessor&, int param, juce::String label);
    int index() const { return idx; }
    virtual void rebind (int newParam);                       // used by the drone, LFO and lane selectors
    float value() const { return p.param (idx).convertFrom0to1 (p.param (idx).getValue()); }
protected:
    void contextMenu();
    void typeValue();
    void step (int delta);
    virtual void changed() { repaint(); }
    void drawLock (juce::Graphics&, juce::Point<float>);
    StregaProcessor& p; int idx; juce::String label; std::unique_ptr<juce::ParameterAttachment> att; std::unique_ptr<juce::TextEditor> editor;
};

class Knob : public ParamControl                              // drag, wheel, double-click = default, right-click = menu
{
public:
    enum class Size { Small, Large };
    Knob (StregaProcessor&, int param, juce::String label, Size = Size::Small);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); } void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
private:
    Size size; bool hover = false, dragging = false; float start = 0, lastY = 0;
};

class ValueBar : public ParamControl                          // compact horizontal value with its number inside
{
public:
    ValueBar (StregaProcessor&, int param, juce::String label = {});
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override;
private:
    float start = 0; bool dragging = false;
};

class Choice : public ParamControl                            // drop-down; the wheel steps through the options
{
public:
    Choice (StregaProcessor&, int param, juce::String label = {});
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); } void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    juce::String prefix;                                      // inline caption where there is no room above
private:
    bool hover = false; float wheel = 0;
};

class Toggle : public ParamControl                            // small lamp plus text
{
public:
    Toggle (StregaProcessor&, int param, juce::String label, juce::Colour lamp = col::gold);
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override;
    std::function<void()> onChange;
private:
    void changed() override { repaint(); if (onChange) onChange(); }
    juce::Colour lamp;
};

class Segments : public ParamControl                          // all options of a short choice, visible at once
{
public:
    Segments (StregaProcessor&, int param, juce::StringArray names = {});
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override;
    std::function<void()> onChange;
private:
    void changed() override { repaint(); if (onChange) onChange(); }
    juce::StringArray names;
};

class Tabs : public juce::Component                           // page selector, not a parameter
{
public:
    enum class Style { Underline, Box };
    Tabs (juce::StringArray n, Style s = Style::Underline) : names (std::move (n)), style (s) {}
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override;
    void select (int i, bool notify = true) { current = i; repaint(); if (notify && onChange) onChange (i); }
    int current = 0; std::function<void (int)> onChange;
private:
    juce::Rectangle<float> cell (int) const;
    juce::StringArray names; Style style;
};

class TextButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit TextButton (juce::String t, juce::Colour c = col::text) : text (std::move (t)), colour (c) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); } void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override { down = isEnabled(); repaint(); } void mouseUp (const juce::MouseEvent& e) override { const bool hit = down && contains (e.getPosition()); down = false; repaint(); if (hit && onClick) onClick(); }
    void enablementChanged() override { repaint(); }
    void setText (const juce::String& t) { if (t != text) { text = t; repaint(); } }
    std::function<void()> onClick;
protected:
    juce::String text; juce::Colour colour; bool hover = false, down = false;
};

// A titled surface that owns its controls and lays them out on simple rows
class Panel : public juce::Component
{
public:
    Panel (StregaProcessor& pr, juce::String t, bool frame = true) : p (pr), title (std::move (t)), framed (frame) {}
    void paint (juce::Graphics&) override;
    static constexpr int kTitle = 30;
protected:
    template <typename T, typename... A> T& add (A&&... a) { auto c = std::make_unique<T> (std::forward<A> (a)...); auto& r = *c; addAndMakeVisible (r); owned.push_back (std::move (c)); return r; }
    Knob& knob (int param, juce::String l, Knob::Size s = Knob::Size::Small) { return add<Knob> (p, param, std::move (l), s); }
    Choice& choice (int param, juce::String l = {}) { return add<Choice> (p, param, std::move (l)); }
    static void row (juce::Rectangle<int> area, std::initializer_list<juce::Component*> c) { const int n = (int) c.size(); int i = 0; for (auto* x : c) { if (x != nullptr) x->setBounds (area.getX() + area.getWidth() * i / n, area.getY(), area.getWidth() * (i + 1) / n - area.getWidth() * i / n, area.getHeight()); ++i; } }
    StregaProcessor& p; juce::String title; bool framed;
private:
    std::vector<std::unique_ptr<juce::Component>> owned;
};
juce::String tipFor (int param);
}
