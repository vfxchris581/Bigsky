#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../AudioEngine/ReverbEngine.h"
#include "../MIDI/MidiMap.h"
#include "../Presets/PresetManager.h"

namespace firm {

struct Snapshot { Values v {}; juce::String presetId, presetName; };

class Processor : public juce::AudioProcessor, private juce::Timer
{
public:
    explicit Processor (const juce::File& presetRoot = {});
    ~Processor() override;

    // host interface
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return param (P::Bypass); }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Firmament"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return currentName; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // message-thread API used by the GUI
    juce::RangedAudioParameter* param (int id) const { return params[(size_t) id]; }
    float value (int id) const { return params[(size_t) id]->convertFrom0to1 (params[(size_t) id]->getValue()); }
    int engineType() const { return (int) std::lround (value (P::Engine)); }
    void loadPreset (int index);
    void stepPreset (int delta);
    juce::Result savePreset (const juce::String& name, const juce::String& category, const juce::String& folder);
    bool modified() const;
    Snapshot capture() const; void apply (const Snapshot&, bool recordUndo = true);
    void selectAB (int which); int abIndex() const { return ab; } void copyAB();
    bool canUndo() const { return pos > 0; } bool canRedo() const { return pos + 1 < (int) history.size(); }
    void undo(); void redo();
    void noteHistory();                              // called by the timer once edits have settled
    double currentBpm() const { return bpmShown; }
    PresetManager presets; MidiMap midi; ReverbEngine engine;
    juce::String currentId, currentName { "Init" }; bool lockMix = false; int editorWidth = 0;
    std::atomic<int> midiActivity { 0 };
    void pump() { timerCallback(); }                 // lets tests run without a message loop
private:
    void timerCallback() override;
    void handleMidi (const juce::MidiMessage&, juce::int64 time);
    void readTargets();
    std::array<juce::RangedAudioParameter*, kNumParams> params {};
    std::array<float, kNumParams> target {}, scratch {}; std::array<std::atomic<float>, kNumParams> over {}; std::array<std::atomic<juce::uint32>, kNumParams> seq {}, ack {};
    std::atomic<bool> loading { false }; std::atomic<juce::uint32> generation { 0 }; juce::uint32 seenGen = 0;
    std::atomic<int> wantPreset { -1 }, wantStep { 0 }; std::atomic<double> tapBpm { 120 }, bpmShown { 120 }; int bank = 0;
    juce::int64 clock = 0, lastTap = 0; bool tapDown = false; double sampleRate = 48000;
    Snapshot slotsAB[2], loaded; int ab = 0; std::vector<Snapshot> history; int pos = -1, settle = 0; Values lastSeen {}; juce::AudioBuffer<float> work;
};
} // namespace firm
