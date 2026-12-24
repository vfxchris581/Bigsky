#pragma once
#include "Browser.h"
#include "MidiPage.h"
namespace firm {

class Horizon : public juce::Component               // display window: engine, preset facts and the living tail
{
public:
    explicit Horizon (Processor& p) : proc (p) { setOpaque (true); } void push (float level, bool hold); void paint (juce::Graphics&) override;
private:
    Processor& proc; static constexpr int N = 140; float trace[N] {}; int w = 0; float smooth = 0;
};
class EngineKeys : public juce::Component { public: explicit EngineKeys (Processor& p) : proc (p) { setTitle ("Reverb type"); } void refresh() { if (const int e = proc.engineType(); e != shown) { shown = e; repaint(); } } void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; private: Processor& proc; int shown = -1; };
class Meter : public juce::Component { public: juce::String caption; void push (float l, float r); void paint (juce::Graphics&) override; private: float v[2] {}, hold[2] {}; int shown[4] {}; };

class ShapePage : public juce::Component
{
public:
    explicit ShapePage (Processor&); void refresh(); void resized() override; void paint (juce::Graphics&) override;
private:
    struct Group { juce::String title; std::vector<int> ids; juce::Rectangle<int> area; }; void rebuild();
    Processor& proc; int engine = -1; std::vector<Group> groups; std::vector<std::unique_ptr<ParamControl>> controls;
};

class Content : public juce::Component
{
public:
    explicit Content (Processor&); void refresh(); void resized() override; void paint (juce::Graphics&) override; void showPage (int); static constexpr int W = 1120, H = 680; Browser browser;
private:
    Processor& proc; int page = 0; juce::Image back; Horizon horizon; EngineKeys keys; Meter inMeter, outMeter; ShapePage shape; MidiPage midi; std::vector<std::unique_ptr<ParamControl>> main; Lamp freeze, infinite, tap, bypass;
    juce::TextButton prev { "<" }, next { ">" }, name, save { "Save" }, undo { "Undo" }, redo { "Redo" }, a { "A" }, b { "B" }, copy { "Copy" }, play { "Play" }, shapeB { "Shape" }, midiB { "MIDI" }, audio { "Audio setup" }; juce::String lastName;
};

class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor&); ~Editor() override; void resized() override; void paint (juce::Graphics& g) override { g.fillAll (Look::body); } Content& content() { return view; }
private:
    void timerCallback() override { view.refresh(); } Processor& proc; Theme theme; Content view; juce::TooltipWindow tips { this, 700 };
};
}
