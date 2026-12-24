#include "MidiMap.h"
namespace firm {

void MidiMap::publish (Table t)
{
    if (t.size() > 128) t.resize (128);
    auto next = std::make_unique<Table> (std::move (t)); live.store (next.get(), std::memory_order_release);
    const auto now = juce::Time::getMillisecondCounter();
    // Retired tables outlive any audio block that may still be reading them.
    old.erase (std::remove_if (old.begin(), old.end(), [now] (const Old& o) { return now - o.when > 5000; }), old.end());
    if (current) old.push_back ({ std::move (current), now });
    current = std::move (next);
}
bool MidiMap::pollLearned()
{
    const int v = learned.load(), target = learning.load(); if (v < 0 || target < 0) return false;
    auto t = get(); MidiMapping m; m.cc = v % 128; m.channel = v / 128; m.target = target;
    t.erase (std::remove_if (t.begin(), t.end(), [&] (const MidiMapping& x) { return x.target == target && x.cc == m.cc; }), t.end());
    t.push_back (m); publish (t); learning = -1; learned = -1; return true;
}
void MidiMap::clearTarget (int target) { auto t = get(); t.erase (std::remove_if (t.begin(), t.end(), [=] (const MidiMapping& x) { return x.target == target; }), t.end()); publish (t); }
int MidiMap::ccFor (int target) const { for (auto& m : *current) if (m.target == target) return m.cc; return -1; }
juce::String MidiMap::targetName (int t, int engine)
{
    if (t == kPresetNext) return "Next Preset"; if (t == kPresetPrev) return "Previous Preset"; if (t == kPresetSelect) return "Select Preset By Value";
    return juce::isPositiveAndBelow (t, kNumParams) ? juce::String (paramName (engine, t)) : juce::String ("?");
}
static juce::String targetKey (int t) { return t == kPresetNext ? "preset_next" : t == kPresetPrev ? "preset_prev" : t == kPresetSelect ? "preset_select" : paramDef (t).key; }
static int targetFromKey (const juce::String& k) { return k == "preset_next" ? kPresetNext : k == "preset_prev" ? kPresetPrev : k == "preset_select" ? kPresetSelect : paramIndex (k.toStdString()); }
juce::ValueTree MidiMap::toTree() const
{
    juce::ValueTree t ("MIDI"); t.setProperty ("pc", programChange.load(), nullptr);
    for (auto& m : *current) { juce::ValueTree c ("MAP"); c.setProperty ("cc", m.cc, nullptr); c.setProperty ("ch", m.channel, nullptr); c.setProperty ("target", targetKey (m.target), nullptr); c.setProperty ("min", m.min, nullptr); c.setProperty ("max", m.max, nullptr); c.setProperty ("curve", m.curve, nullptr); t.addChild (c, -1, nullptr); }
    return t;
}
void MidiMap::fromTree (const juce::ValueTree& t)
{
    if (! t.isValid()) return; programChange = (bool) t.getProperty ("pc", true); Table v;
    for (auto c : t) { MidiMapping m; m.cc = juce::jlimit (0, 127, (int) c["cc"]); m.channel = juce::jlimit (0, 16, (int) c["ch"]); m.target = targetFromKey (c["target"].toString()); m.min = juce::jlimit (0.0f, 1.0f, (float) c["min"]); m.max = juce::jlimit (0.0f, 1.0f, (float) c["max"]); m.curve = juce::jlimit (-1.0f, 1.0f, (float) c["curve"]); if (m.target >= 0) v.push_back (m); }
    publish (v);
}
} // namespace firm
