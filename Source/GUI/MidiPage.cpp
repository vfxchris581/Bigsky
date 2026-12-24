#include "MidiPage.h"
namespace firm {
using namespace juce;

struct MidiPage::Row : public Component
{
    struct Curve : Component { float c = 0, lo = 0, hi = 1; void paint (Graphics& g) override { auto r = getLocalBounds().toFloat().reduced (1); g.setColour (Look::glass); g.fillRoundedRectangle (r, 3); Path p; MidiMapping m; m.curve = c; m.min = lo; m.max = hi; for (int i = 0; i <= 24; ++i) { const float x = i / 24.0f, y = m.shape (x); const auto q = Point<float> (r.getX() + 3 + x * (r.getWidth() - 6), r.getBottom() - 3 - y * (r.getHeight() - 6)); i ? p.lineTo (q) : p.startNewSubPath (q); } g.setColour (Look::amber); g.strokePath (p, PathStrokeType (1.6f)); } };
    Row (MidiPage& o, const MidiMapping& mm) : owner (o), m (mm)
    {
        for (Component* c : std::initializer_list<Component*> { &target, &cc, &ch, &lo, &hi, &curve, &draw, &del }) addAndMakeVisible (c);
        target.setButtonText (MidiMap::targetName (m.target, o.proc.engineType())); target.onClick = [this, s = SafePointer<Row> (this)] { owner.targetMenu ([s] (int t) { if (s) { s->m.target = t; s->target.setButtonText (MidiMap::targetName (t, s->owner.proc.engineType())); s->sync(); s->owner.push(); } }).showMenuAsync (PopupMenu::Options().withTargetComponent (target)); };
        for (int i = 0; i < 128; ++i) cc.addItem ("CC " + String (i) + (i == 1 ? " Mod wheel" : i == 4 ? " Foot" : i == 7 ? " Volume" : i == 11 ? " Expression" : i == 64 ? " Sustain" : ""), i + 1); cc.setSelectedId (m.cc + 1, dontSendNotification); cc.onChange = [this] { m.cc = cc.getSelectedId() - 1; owner.push(); };
        ch.addItem ("Any channel", 1); for (int i = 1; i <= 16; ++i) ch.addItem ("Channel " + String (i), i + 1); ch.setSelectedId (m.channel + 1, dontSendNotification); ch.onChange = [this] { m.channel = ch.getSelectedId() - 1; owner.push(); };
        for (auto* s : { &lo, &hi, &curve }) { s->setSliderStyle (Slider::LinearHorizontal); s->setTextBoxStyle (Slider::TextBoxRight, false, 62, 24); s->onValueChange = [this] { m.min = (float) lo.getValue(); m.max = (float) hi.getValue(); m.curve = (float) curve.getValue(); sync(); owner.push(); }; }
        auto fmt = [this] (double v) -> String { if (m.target >= kPresetNext) return String (roundToInt (v * 127)); return String (formatParam (owner.proc.engineType(), m.target, owner.proc.param (m.target)->convertFrom0to1 ((float) v))); };
        lo.textFromValueFunction = hi.textFromValueFunction = fmt; auto parse = [this] (const String& t) -> double { float v; return m.target < kPresetNext && parseParam (owner.proc.engineType(), m.target, t.toStdString(), v) ? owner.proc.param (m.target)->convertTo0to1 (v) : t.getDoubleValue() / 127; }; lo.valueFromTextFunction = hi.valueFromTextFunction = parse;
        lo.setRange (0, 1); hi.setRange (0, 1); curve.setRange (-1, 1, 0.01); lo.setValue (m.min, dontSendNotification); hi.setValue (m.max, dontSendNotification); curve.setValue (m.curve, dontSendNotification); del.setButtonText ("Remove"); sync();
    }
    void sync() { draw.c = m.curve; draw.lo = m.min; draw.hi = m.max; draw.repaint(); lo.updateText(); hi.updateText(); }
    void resized() override { auto r = getLocalBounds().reduced (0, 4); auto put = [&r] (Component& c, int w) { c.setBounds (r.removeFromLeft (w)); r.removeFromLeft (8); }; put (target, 176); put (cc, 132); put (ch, 108); put (lo, 158); put (hi, 158); put (curve, 138); put (draw, 40); put (del, 66); }
    MidiPage& owner; MidiMapping m; TextButton target, del; ComboBox cc, ch; Slider lo, hi, curve; Curve draw;
};
MidiPage::MidiPage (Processor& p) : proc (p)
{
    for (Component* c : std::initializer_list<Component*> { &view, &add, &learn, &pc }) addAndMakeVisible (c); view.setViewedComponent (&holder, false); view.setScrollBarsShown (true, false); add.onClick = [this] { addMapping(); }; pc.setClickingTogglesState (true); pc.onClick = [this] { proc.midi.programChange = pc.getToggleState(); };
    learn.onClick = [this] { if (proc.midi.learningTarget() >= 0) { proc.midi.learnFor (-1); return; } targetMenu ([this] (int t) { proc.midi.learnFor (t); }).showMenuAsync (PopupMenu::Options().withTargetComponent (learn)); };
}
PopupMenu MidiPage::targetMenu (std::function<void (int)> cb)
{
    PopupMenu m; const int e = proc.engineType(); auto add1 = [&] (PopupMenu& q, int i) { q.addItem (String (paramName (e, i)), [cb, i] { cb (i); }); };
    m.addSectionHeader ("Performance"); for (int i : { (int) P::Freeze, (int) P::Infinite, (int) P::Bypass, (int) P::Tap }) add1 (m, i); m.addItem ("Next Preset", [cb] { cb (kPresetNext); }); m.addItem ("Previous Preset", [cb] { cb (kPresetPrev); }); m.addItem ("Select Preset By Value", [cb] { cb (kPresetSelect); });
    m.addSectionHeader ("Main controls"); for (int i = 0; i < kNumParams; ++i) if (paramDef (i).section == Section::Main) add1 (m, i); PopupMenu shape, others; for (int i = 0; i < kNumParams; ++i) { const auto s = paramDef (i).section; if (s == Section::Main || s == Section::Hidden || i == P::Freeze || i == P::Infinite) continue; add1 (relevant (e, i) ? shape : others, i); } m.addSubMenu ("Shape page, " + String (engineInfo (e).name), shape); m.addSubMenu ("Other engines", others); return m;
}
MidiPage::~MidiPage() = default;
void MidiPage::addMapping() { auto t = proc.midi.get(); t.push_back ({}); proc.midi.publish (t); }
void MidiPage::push() { MidiMap::Table t; for (auto& r : rows) t.push_back (r->m); proc.midi.publish (t); }
void MidiPage::rebuild()
{
    rows.clear(); auto t = proc.midi.get(); seen = t.size(); int y = 0; for (auto& m : t) { auto r = std::make_unique<Row> (*this, m); holder.addAndMakeVisible (*r); r->setBounds (0, y, view.getWidth() - 12, 38); y += 40; rows.push_back (std::move (r)); }
    for (size_t i = 0; i < rows.size(); ++i) rows[i]->del.onClick = [s = SafePointer<MidiPage> (this), i] { MessageManager::callAsync ([s, i] { if (s) { auto u = s->proc.midi.get(); if (i < u.size()) { u.erase (u.begin() + (long) i); s->proc.midi.publish (u); s->rebuild(); } } }); }; holder.setSize (view.getWidth() - 12, jmax (1, y)); repaint();
}
void MidiPage::refresh()
{
    if (! isVisible()) return; if (proc.midi.get().size() != seen) rebuild(); pc.setToggleState (proc.midi.programChange, dontSendNotification); const int l = proc.midi.learningTarget(); learn.setButtonText (l >= 0 ? "Waiting for " + MidiMap::targetName (l, proc.engineType()) + "... cancel" : String ("Learn a new mapping")); learn.setToggleState (l >= 0, dontSendNotification);
    const int a = proc.midiActivity; const auto now = Time::getMillisecondCounter(); if (a != activity) { activity = a; lit = now; repaint(); } else if (lit && now - lit > 200) { lit = 0; repaint(); }
}
void MidiPage::resized() { auto r = getLocalBounds().reduced (24, 16); auto t = r.removeFromTop (32); add.setBounds (t.removeFromLeft (120)); t.removeFromLeft (8); learn.setBounds (t.removeFromLeft (230)); t.removeFromLeft (8); pc.setBounds (t.removeFromLeft (220)); r.removeFromTop (34); view.setBounds (r); seen = 999; }
void MidiPage::paint (Graphics& g)
{
    auto r = getLocalBounds().reduced (24, 16); auto t = r.removeFromTop (32); g.setFont (Look::font (16)); g.setColour (Look::dim.brighter (0.2f)); g.drawText ("MIDI in", t.removeFromRight (70), Justification::centredLeft); g.setColour (lit ? Look::amber : Look::glass); g.fillEllipse (Rectangle<float> (11, 11).withCentre ({ (float) t.getRight() - 10, (float) t.getCentreY() }));
    r.removeFromTop (8); g.setFont (Look::font (15, true)); g.setColour (Look::dim.brighter (0.15f)); auto h = r.removeFromTop (24); int x = h.getX(); const std::pair<const char*, int> c[] = { { "Controls", 184 }, { "Controller", 140 }, { "Channel", 116 }, { "At heel", 166 }, { "At toe", 166 }, { "Curve", 146 } }; for (auto& q : c) { g.drawText (q.first, x, h.getY(), q.second, h.getHeight(), Justification::centredLeft); x += q.second; }
    if (rows.empty()) { g.setFont (Look::font (19)); g.setColour (Look::bone); g.drawFittedText ("No controllers mapped yet.\nChoose Learn, pick a control, then move your pedal. Map the same pedal to several controls to morph them together.", r.reduced (60, 40), Justification::centred, 4); }
}
}
