#include "Processor.h"
#include "../GUI/Editor.h"

namespace firm {
using namespace juce;

// Decay, Parameter 1 and Parameter 2 report the name, unit and range of the active engine to the host.
struct MacroParameter : AudioParameterFloat
{
    MacroParameter (Processor& o, int i, const NormalisableRange<float>& r, float d, const AudioParameterFloatAttributes& a) : AudioParameterFloat (ParameterID (paramDef (i).key, 1), paramDef (i).name, r, d, a), owner (o), id (i) {}
    String getName (int n) const override { return (owner.param (P::Engine) == nullptr ? String (paramDef (id).name) : id == P::Decay ? String (paramName (owner.engineType(), id)) : String (paramDef (id).name) + ": " + paramName (owner.engineType(), id)).substring (0, n); }
    Processor& owner; int id;
};

static bool sameValues (const Values& a, const Values& b, bool presetOnly) { for (int i = 0; i < kNumParams; ++i) { if (i == P::Tap || (presetOnly && ! isPresetParam (i))) continue; auto& d = paramDef (i); if (std::abs (a[(size_t) i] - b[(size_t) i]) > 2e-4f * (d.max - d.min)) return false; } return true; }

Processor::Processor (const File& root)
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true).withOutput ("Output", AudioChannelSet::stereo(), true)), presets (root)
{
    for (int i = 0; i < kNumParams; ++i)
    {
        auto& d = paramDef (i); const ParameterID pid (d.key, 1);
        if (d.type == PType::Choice) { StringArray c; for (int k = 0; k < numChoices (i); ++k) c.add (choiceName (i, k)); params[(size_t) i] = new AudioParameterChoice (pid, d.name, c, (int) d.def); }
        else if (d.type == PType::Bool) params[(size_t) i] = new AudioParameterBool (pid, d.name, d.def > 0.5f);
        else
        {
            NormalisableRange<float> r (d.min, d.max); if (d.mid != 0 && d.mid > d.min && d.mid < d.max) r.setSkewForCentre (d.mid);
            auto a = AudioParameterFloatAttributes().withStringFromValueFunction ([this, i] (float v, int n) { return String (formatParam (params[P::Engine] ? engineType() : (int) Hall, i, v)).substring (0, n > 0 ? n : 100); })
                        .withValueFromStringFunction ([this, i] (const String& s) { float v = value (i); parseParam (engineType(), i, s.toStdString(), v); return v; });
            params[(size_t) i] = new MacroParameter (*this, i, r, d.def, a);
        }
        addParameter (params[(size_t) i]); target[(size_t) i] = d.def;
    }
    loaded = slotsAB[0] = slotsAB[1] = capture(); history.push_back (loaded); pos = 0; lastSeen = loaded.v; startTimerHz (60);
}
Processor::~Processor() { stopTimer(); }

bool Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto i = l.getMainInputChannelSet(), o = l.getMainOutputChannelSet(); return (i == AudioChannelSet::mono() || i == AudioChannelSet::stereo()) && (o == AudioChannelSet::stereo() || (o == AudioChannelSet::mono() && i == AudioChannelSet::mono()));
}
void Processor::prepareToPlay (double sr, int block) { sampleRate = sr; engine.prepare (sr); work.setSize (4, jmax (block, 64)); setLatencySamples (0); }
void Processor::reset() { engine.reset(); }
double Processor::getTailLengthSeconds() const
{
    if (value (P::Freeze) > 0.5f || value (P::Infinite) > 0.5f) return std::numeric_limits<double>::infinity(); const int e = engineType(); const float d = value (P::Decay), v = macroValue (engineInfo (e).decay, d);
    return value (P::PreDelay) * 0.001 + (e == Magneto ? 4 + 40 * d * d : e == Nonlinear ? v * 0.001 * 6 : v * 2.0);
}

void Processor::readTargets()
{
    if (loading.load (std::memory_order_acquire)) return;                    // a preset is being written: keep the last complete picture
    const auto g = generation.load (std::memory_order_acquire);
    for (int i = 0; i < kNumParams; ++i)
        scratch[(size_t) i] = seq[(size_t) i].load (std::memory_order_acquire) != ack[(size_t) i].load (std::memory_order_acquire) ? over[(size_t) i].load (std::memory_order_relaxed) : value (i);
    if (loading.load (std::memory_order_acquire) || g != generation.load (std::memory_order_acquire)) return;
    target = scratch; seenGen = g;
}
void Processor::handleMidi (const MidiMessage& m, int64 t)
{
    if (m.isProgramChange()) { if (midi.programChange) wantPreset = bank * 128 + m.getProgramChangeNumber(); ++midiActivity; return; }
    if (! m.isController()) return;
    const int cc = m.getControllerNumber(), v = m.getControllerValue(), ch = m.getChannel(); ++midiActivity; if (cc == 0) bank = v;
    if (midi.audioLearn (cc, ch)) return;
    for (auto& x : midi.audioTable())
    {
        if (x.cc != cc || (x.channel != 0 && x.channel != ch)) continue; const float s = x.shape ((float) v / 127.0f);
        if (x.target == kPresetSelect) { wantPreset = v + bank * 128; continue; } if (x.target >= kPresetNext) { if (v >= 64) wantStep += x.target == kPresetNext ? 1 : -1; continue; }
        const size_t i = (size_t) x.target; auto& d = paramDef (x.target); const float val = d.type == PType::Bool ? (s >= 0.5f ? 1.0f : 0.0f) : params[i]->convertFrom0to1 (s);
        over[i].store (val, std::memory_order_relaxed); seq[i].fetch_add (1, std::memory_order_release); (void) t;
    }
}
void Processor::processBlock (AudioBuffer<float>& b, MidiBuffer& midiIn)
{
    const int n = b.getNumSamples(); if (n == 0) return; const int ins = getMainBusNumInputChannels(), outs = getMainBusNumOutputChannels(); double bpm = tapBpm;
    if (auto* h = getPlayHead()) if (auto p = h->getPosition()) if (auto q = p->getBpm()) if (*q > 0) bpm = *q; bpmShown = bpm;
    if (work.getNumSamples() < n) { for (int c = 0; c < b.getNumChannels(); ++c) b.clear (c, 0, n); return; }          // host broke its block-size promise
    work.copyFrom (0, 0, b, 0, 0, n); work.copyFrom (1, 0, b, ins > 1 ? 1 : 0, 0, n);
    auto run = [&] (int from, int to)
    {
        if (to <= from) return; readTargets();
        const bool down = target[P::Tap] > 0.5f;
        if (down && ! tapDown)
        {
            const double s = (double) (clock + from - lastTap) / sampleRate; lastTap = clock + from;
            if (s > 0.15 && s < 2.5) { tapBpm = 60.0 / s; if (target[P::Engine] == (float) Magneto && target[P::TapeSync] < 0.5f) { over[P::Param1].store (macroNorm (engineInfo (Magneto).p1, (float) (s * 1000))); seq[P::Param1].fetch_add (1, std::memory_order_release); } }
        }
        tapDown = down; engine.process (work.getReadPointer (0, from), work.getReadPointer (1, from), work.getWritePointer (2, from), work.getWritePointer (3, from), to - from, target.data(), seenGen, bpm);
    };
    int at = 0; for (const auto meta : midiIn) { const auto m = meta.getMessage(); const int s = jlimit (at, n, meta.samplePosition); if (m.isController() || m.isProgramChange()) { run (at, s); at = s; handleMidi (m, clock + s); } }
    run (at, n); clock += n; midiIn.clear();
    if (outs > 1) { b.copyFrom (0, 0, work, 2, 0, n); b.copyFrom (1, 0, work, 3, 0, n); } else { b.copyFrom (0, 0, work, 2, 0, n); b.addFrom (0, 0, work, 3, 0, n); b.applyGain (0, 0, n, 0.5f); }
}

void Processor::timerCallback()
{
    midi.pollLearned();
    for (int i = 0; i < kNumParams; ++i)
    {   // hand controller moves to the host, then release the override
        const auto s = seq[(size_t) i].load (std::memory_order_acquire); if (s == ack[(size_t) i].load()) continue;
        params[(size_t) i]->setValueNotifyingHost (params[(size_t) i]->convertTo0to1 (over[(size_t) i].load())); ack[(size_t) i].store (s, std::memory_order_release);
    }
    if (const int p = wantPreset.exchange (-1); p >= 0) loadPreset (p); if (const int d = wantStep.exchange (0); d != 0) stepPreset (d);
    noteHistory();
}
Snapshot Processor::capture() const { Snapshot s; for (int i = 0; i < kNumParams; ++i) s.v[(size_t) i] = value (i); s.v[P::Tap] = 0; s.presetId = currentId; s.presetName = currentName; return s; }
void Processor::apply (const Snapshot& s, bool record)
{
    loading.store (true, std::memory_order_release);
    for (int i = 0; i < kNumParams; ++i) if (i != P::Tap) { ack[(size_t) i].store (seq[(size_t) i].load()); auto* q = params[(size_t) i]; const float v = q->convertTo0to1 (s.v[(size_t) i]); if (std::abs (v - q->getValue()) > 1e-7f) q->setValueNotifyingHost (v); }
    currentId = s.presetId; currentName = s.presetName; generation.fetch_add (1, std::memory_order_acq_rel); loading.store (false, std::memory_order_release); updateHostDisplay (ChangeDetails().withParameterInfoChanged (true));
    if (record) { settle = 1000; noteHistory(); } else { lastSeen = capture().v; settle = 0; }
}
void Processor::loadPreset (int i)
{
    if (! isPositiveAndBelow (i, (int) presets.all().size())) return; auto& p = presets.all()[(size_t) i]; auto s = capture(); for (int k = 0; k < kNumParams; ++k) if (isPresetParam (k) && ! (lockMix && k == P::Mix)) s.v[(size_t) k] = p.values[(size_t) k];
    s.presetId = p.id(); s.presetName = p.name; loaded = s; apply (s);
}
void Processor::stepPreset (int d) { const int n = (int) presets.all().size(); if (n == 0) return; const int c = presets.find (currentId); loadPreset (((c < 0 ? (d > 0 ? -1 : 0) : c) + d % n + n) % n); }
Result Processor::savePreset (const String& name, const String& cat, const String& folder) { String id; auto r = presets.save (name, cat, folder, capture().v, &id); if (r.wasOk()) { currentId = id; currentName = presets.all()[(size_t) jmax (0, presets.find (id))].name; loaded = capture(); } return r; }
bool Processor::modified() const { return ! sameValues (capture().v, loaded.v, true); }
void Processor::selectAB (int w) { if (w == ab) return; slotsAB[ab] = capture(); ab = w; apply (slotsAB[w]); }
void Processor::copyAB() { slotsAB[1 - ab] = capture(); }
void Processor::noteHistory()
{
    const auto now = capture(); if (! sameValues (now.v, lastSeen, false)) { lastSeen = now.v; settle = jmax (settle, 1); if (settle < 1000) { settle = 1; return; } }
    if (settle == 0 || ++settle < 25) return; settle = 0;         // about 0.4 s without movement closes one undo step
    if (pos >= 0 && sameValues (history[(size_t) pos].v, now.v, false)) return; history.resize ((size_t) (pos + 1)); history.push_back (now); if (history.size() > 100) history.erase (history.begin()); pos = (int) history.size() - 1;
}
void Processor::undo() { settle = settle > 0 ? 1000 : 0; noteHistory(); if (canUndo()) apply (history[(size_t) --pos], false); }
void Processor::redo() { if (canRedo()) apply (history[(size_t) ++pos], false); }

void Processor::getStateInformation (MemoryBlock& mb)
{
    ValueTree t ("FIRMAMENT"); t.setProperty ("version", 1, nullptr); t.setProperty ("ab", ab, nullptr); t.setProperty ("lockMix", lockMix, nullptr); t.setProperty ("width", editorWidth, nullptr);
    auto put = [&t] (const Snapshot& s, const char* n) { ValueTree c (n); c.setProperty ("id", s.presetId, nullptr); c.setProperty ("name", s.presetName, nullptr); for (int i = 0; i < kNumParams; ++i) if (i != P::Tap) c.setProperty (paramDef (i).key, s.v[(size_t) i], nullptr); t.addChild (c, -1, nullptr); };
    put (capture(), "CURRENT"); put (slotsAB[1 - ab], "OTHER"); put (loaded, "LOADED"); t.addChild (midi.toTree(), -1, nullptr); MemoryOutputStream o (mb, false); t.writeToStream (o);
}
void Processor::setStateInformation (const void* d, int n)
{
    auto t = ValueTree::readFromData (d, (size_t) n); if (! t.hasType ("FIRMAMENT")) return;
    auto get = [&t, this] (const char* nme) { auto c = t.getChildWithName (nme); auto s = capture(); if (! c.isValid()) return s; for (int i = 0; i < kNumParams; ++i) { auto& q = paramDef (i); const float v = (float) c.getProperty (q.key, q.def); s.v[(size_t) i] = std::isfinite (v) ? jlimit (q.min, q.max, v) : q.def; } s.presetId = c["id"].toString(); s.presetName = c["name"].toString(); return s; };
    ab = jlimit (0, 1, (int) t["ab"]); lockMix = t["lockMix"]; editorWidth = t["width"]; loaded = get ("LOADED"); slotsAB[1 - ab] = get ("OTHER"); midi.fromTree (t.getChildWithName ("MIDI")); apply (get ("CURRENT"), false); history = { capture() }; pos = 0;
}
AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
} // namespace firm
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new firm::Processor(); }
