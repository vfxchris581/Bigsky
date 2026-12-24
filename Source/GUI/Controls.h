#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Plugin/Processor.h"

namespace firm {

namespace Look {
    const juce::Colour body { 0xff2b2e2c }, bodyLo { 0xff1e201f }, plate { 0xff343835 }, line { 0xff474c48 }, bone { 0xffe9e2d0 }, dim { 0xff9d9b8d }, amber { 0xffffa53a }, glass { 0xff0f1312 }, ice { 0xff9fd0d6 }, red { 0xffe5604d };
    juce::Font font (float size, bool bold = false);
    juce::Colour tint (int engine);
}

class Theme : public juce::LookAndFeel_V4
{
public:
    Theme();
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    juce::Font getPopupMenuFont() override { return Look::font (17); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return Look::font (15.5f, true); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return Look::font (15.5f); }
    juce::Font getLabelFont (juce::Label&) override { return Look::font (16); }
    juce::Font getAlertWindowTitleFont() override { return Look::font (21, true); }
    juce::Font getAlertWindowMessageFont() override { return Look::font (17); }
    juce::Font getAlertWindowFont() override { return Look::font (16); }
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Typeface::Ptr medium, semi;
};

// Shared behaviour: right-click menu, MIDI learn, value entry and host context menu.
class ParamControl : public juce::Component, public juce::SettableTooltipClient
{
public:
    ParamControl (Processor&, int id);
    virtual void refresh();                          // called by the editor's timer
    int id() const { return pid; }
    std::function<juce::String()> title;             // optional override
protected:
    void showMenu(); void editValue(); void setFromText (const juce::String&); juce::String name() const, text() const; bool learning() const;
    void drawLabels (juce::Graphics&, juce::Rectangle<int> top, juce::Rectangle<int> bottom, bool large);
    Processor& proc; int pid; float shown = -1; int shownEngine = -1, shownCc = -2; bool shownLearn = false; std::unique_ptr<juce::TextEditor> entry; juce::Rectangle<int> valueArea;
};

class Knob : public ParamControl
{
public:
    enum Size { Small, Medium, Large };
    Knob (Processor&, int id, Size);
    void paint (juce::Graphics&) override; void resized() override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override; bool keyPressed (const juce::KeyPress&) override; void focusGained (FocusChangeType) override { repaint(); } void focusLost (FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
private:
    void nudge (float); Size size; juce::Rectangle<float> dial; float start = 0, dragPos = 0; bool dragging = false; int lastY = 0; juce::Image cap;
};

class Selector : public ParamControl                 // choice parameters
{
public:
    Selector (Processor&, int id); void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override;
};

class Lamp : public ParamControl                     // on/off parameters
{
public:
    Lamp (Processor&, int id, bool footswitch = false, bool momentary = false); void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
    juce::String caption;
private:
    bool foot, moment, held = false;
};

std::unique_ptr<ParamControl> makeControl (Processor&, int id);

} // namespace firm
