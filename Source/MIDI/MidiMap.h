// MIDI controller mapping. The audio thread reads an immutable table through one atomic pointer; edits publish a new one.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters/ParameterTable.h"

namespace firm {

enum MidiTarget { kPresetNext = 1000, kPresetPrev, kPresetSelect };

struct MidiMapping
{
    int cc = 11, channel = 0;                       // channel 0 = any
    int target = P::Mix;                            // parameter index or MidiTarget
    float min = 0, max = 1, curve = 0;              // normalised range (min > max inverts); curve -1 fast .. +1 slow
    float shape (float x) const { return min + (max - min) * std::pow (juce::jlimit (0.0f, 1.0f, x), std::pow (4.0f, curve)); }
};

class MidiMap
{
public:
    using Table = std::vector<MidiMapping>;
    MidiMap() { publish ({}); }
    const Table& audioTable() const { return *live.load (std::memory_order_acquire); }
    Table get() const { return *live.load(); }
    void publish (Table);                           // message thread
    void learnFor (int target) { learned = -1; learning = target; }
    int learningTarget() const { return learning; }
    bool audioLearn (int cc, int channel) { if (learning.load() < 0 || learned.load() >= 0) return false; learned = cc + 128 * channel; return true; }
    bool pollLearned();                             // message thread; true when a mapping was added
    void clearTarget (int target);
    int ccFor (int target) const;
    juce::ValueTree toTree() const;
    void fromTree (const juce::ValueTree&);
    static juce::String targetName (int target, int engine);
    std::atomic<bool> programChange { true };
private:
    struct Old { std::unique_ptr<Table> t; juce::uint32 when; };
    std::atomic<const Table*> live { nullptr }; std::unique_ptr<Table> current; std::vector<Old> old;
    std::atomic<int> learning { -1 }, learned { -1 };
};
} // namespace firm
