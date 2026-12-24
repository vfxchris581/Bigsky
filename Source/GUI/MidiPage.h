#pragma once
#include "Controls.h"
namespace firm {
class MidiPage : public juce::Component
{
public:
    explicit MidiPage (Processor&); ~MidiPage() override; void resized() override; void paint (juce::Graphics&) override; void refresh();
private:
    struct Row; void rebuild(); void push(); void addMapping(); juce::PopupMenu targetMenu (std::function<void (int)>);
    Processor& proc; juce::Viewport view; juce::Component holder; std::vector<std::unique_ptr<Row>> rows; juce::TextButton add { "Add mapping" }, learn { "Learn a new mapping" }, pc { "Program change loads presets" }; size_t seen = 999; int activity = 0; juce::uint32 lit = 0;
};
}
