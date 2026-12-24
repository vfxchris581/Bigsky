#include "Editor.h"
#include "../Standalone/AudioSettings.h"
namespace firm {
using namespace juce;

// ------------------------------------------------------------- Horizon
void Horizon::push (float level, bool) { const float d = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (level, -72.0f) + 66) / 66); smooth += (d > smooth ? 0.7f : 0.16f) * (d - smooth); trace[w] = smooth; w = (w + 1) % N; repaint(); }
void Horizon::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); const int e = proc.engineType(); const auto tint = Look::tint (e); const bool hold = proc.value (P::Freeze) > 0.5f || proc.value (P::Infinite) > 0.5f, byp = proc.value (P::Bypass) > 0.5f; g.fillAll (Look::glass); const float base = r.getHeight() * 0.80f;
    g.setGradientFill (ColourGradient (tint.withAlpha (0.10f + 0.16f * smooth), 0, base, tint.withAlpha (0.0f), 0, r.getHeight() * 0.12f, false)); g.fillRect (0.0f, 0.0f, r.getWidth(), base);
    // three ridges of the same trace, delayed and softened with distance
    for (int layer = 2; layer >= 0; --layer)
    {
        Path p; p.startNewSubPath (0, base); float s = trace[(w + 1) % N]; for (int i = 0; i < N; ++i) { const float t = trace[(w + jmax (0, i - layer * 9)) % N]; s += (t - s) * (layer ? 0.28f : 0.6f); p.lineTo (r.getWidth() * i / (N - 1.0f), base - s * r.getHeight() * (0.56f - 0.02f * layer) * (1.0f + 0.10f * layer) - 1); } Path line = p; p.lineTo (r.getWidth(), base); p.closeSubPath();
        g.setColour (tint.withAlpha (layer == 0 ? 0.30f : 0.10f)); g.fillPath (p); if (layer == 0) { g.setColour (byp ? Look::dim : tint); g.strokePath (line, PathStrokeType (1.6f)); }
    }
    g.setColour (tint.withAlpha (0.35f)); g.fillRect (0.0f, base, r.getWidth(), 1.0f); auto t = getLocalBounds().reduced (18, 12);
    g.setColour (byp ? Look::dim : tint); g.setFont (Look::font (38, true)); g.drawText (engineInfo (e).name, t.removeFromTop (38), Justification::centredLeft); g.setFont (Look::font (16)); g.setColour (Look::bone.withAlpha (0.75f)); g.drawFittedText (engineInfo (e).blurb, t.removeFromTop (20), Justification::centredLeft, 1);
    auto top = getLocalBounds().reduced (18, 12); g.setFont (Look::font (38, true)); g.setColour (Look::bone); g.drawText (hold ? (proc.value (P::Freeze) > 0.5f ? "Frozen" : "Infinite") : String (formatParam (e, P::Decay, proc.value (P::Decay))), top.removeFromTop (38), Justification::centredRight); g.setFont (Look::font (16)); g.setColour (Look::bone.withAlpha (0.75f)); g.drawText (byp ? String ("bypassed") : hold ? "holding the tail" : String (engineInfo (e).decay.name).toLowerCase(), top.removeFromTop (20), Justification::centredRight);
    auto b = getLocalBounds().reduced (18, 7).removeFromBottom (18); g.setFont (Look::font (15)); g.setColour (Look::dim.brighter (0.2f)); auto f = [&] (int i) { return String (formatParam (e, i, proc.value (i))); };
    g.drawText ("pre " + (proc.value (P::PreSync) > 0 ? f (P::PreSync) : f (P::PreDelay)) + "     mix " + f (P::Mix) + "     " + String (engineInfo (e).p1.name).toLowerCase() + " " + f (P::Param1) + "     " + String (engineInfo (e).p2.name).toLowerCase() + " " + f (P::Param2), b, Justification::centredLeft); g.drawText (String (proc.currentBpm(), 1) + " bpm", b, Justification::centredRight);
}
// ------------------------------------------------------------- EngineKeys
void EngineKeys::paint (Graphics& g)
{
    const float w = getWidth() / (float) kNumEngines; for (int i = 0; i < kNumEngines; ++i)
    {
        auto r = Rectangle<float> (w * i, 0, w, (float) getHeight()).reduced (2.5f, 1); const bool on = i == proc.engineType(); const auto t = Look::tint (i); g.setGradientFill (ColourGradient (on ? Look::bodyLo : Look::plate.brighter (0.07f), 0, r.getY(), on ? Look::glass : Look::plate.darker (0.12f), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 3); g.setColour (on ? t : Look::line); g.drawRoundedRectangle (r, 3, on ? 1.4f : 1);
        auto led = Rectangle<float> (18, 3).withCentre ({ r.getCentreX(), r.getY() + 8 }); g.setColour (on ? t : Look::glass); g.fillRoundedRectangle (led, 1.5f); g.setFont (Look::font (16.5f, true)); g.setColour (on ? t.brighter (0.2f) : Look::bone.withAlpha (0.85f)); g.drawFittedText (engineInfo (i).name, r.withTrimmedTop (10).toNearestInt(), Justification::centred, 1, 0.8f);
    }
}
void EngineKeys::mouseDown (const MouseEvent& e)
{
    const int i = jlimit (0, (int) kNumEngines - 1, e.x * kNumEngines / jmax (1, getWidth())); auto* q = proc.param (P::Engine); if (e.mods.isPopupMenu()) { PopupMenu m; m.addItem ("MIDI learn reverb type", [this] { proc.midi.learnFor (P::Engine); }); m.showMenuAsync (PopupMenu::Options().withTargetComponent (this)); return; } q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) i)); q->endChangeGesture(); refresh();
}
// ------------------------------------------------------------- Meter
void Meter::push (float l, float r) { const float x[2] = { l, r }; bool ch = false; for (int c = 0; c < 2; ++c) { const float d = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (x[c], -60.0f) + 54) / 60); v[c] = jmax (d, v[c] - 0.022f); hold[c] = jmax (d, hold[c] - 0.006f); const int a = (int) (v[c] * 200), h = (int) (hold[c] * 200); ch |= a != shown[c] || h != shown[c + 2]; shown[c] = a; shown[c + 2] = h; } if (ch) repaint(); }
void Meter::paint (Graphics& g)
{
    auto r = getLocalBounds(); g.setFont (Look::font (14, true)); g.setColour (Look::dim.brighter (0.2f)); g.drawText (caption, r.removeFromBottom (18), Justification::centred); auto b = r.toFloat(); const float w = 7, gap = 4, x0 = b.getCentreX() - w - gap / 2;
    for (int c = 0; c < 2; ++c) { auto s = Rectangle<float> (x0 + c * (w + gap), b.getY(), w, b.getHeight()); g.setColour (Look::glass); g.fillRoundedRectangle (s, 2); const float h = s.getHeight() * v[c]; g.setGradientFill (ColourGradient (Look::red, 0, s.getY(), Look::amber, 0, s.getY() + s.getHeight() * 0.16f, false)); g.fillRoundedRectangle (s.withTop (s.getBottom() - h), 2); g.setColour (Look::bone); if (hold[c] > 0.01f) g.fillRect (s.getX(), s.getBottom() - s.getHeight() * hold[c], w, 1.5f); }
}
// ------------------------------------------------------------- ShapePage
ShapePage::ShapePage (Processor& p) : proc (p) {}
void ShapePage::rebuild()
{
    engine = proc.engineType(); controls.clear(); groups.clear(); auto collect = [&] (std::initializer_list<Section> ss) { std::vector<int> v; for (auto s : ss) for (int i = 0; i < kNumParams; ++i) if (paramDef (i).section == s && relevant (engine, i) && i != P::Freeze && i != P::Infinite) v.push_back (i); return v; };
    groups.push_back ({ engineInfo (engine).name, collect ({ Section::Engine }), {} }); groups.push_back ({ "Space", collect ({ Section::Space }), {} }); groups.push_back ({ "Decay by frequency", collect ({ Section::Tone }), {} }); groups.push_back ({ "Movement", collect ({ Section::Mod }), {} }); groups.push_back ({ "Dynamics", collect ({ Section::Dynamics, Section::Hold }), {} }); groups.push_back ({ "Guitar and filters", collect ({ Section::Filter }), {} }); groups.push_back ({ "Routing", collect ({ Section::Routing }), {} });
    groups.erase (std::remove_if (groups.begin(), groups.end(), [] (const Group& q) { return q.ids.empty(); }), groups.end()); for (auto& q : groups) for (int i : q.ids) { controls.push_back (makeControl (proc, i)); addAndMakeVisible (*controls.back()); } resized(); repaint();
}
void ShapePage::refresh() { if (! isVisible()) return; if (engine != proc.engineType()) rebuild(); for (auto& c : controls) c->refresh(); }
void ShapePage::resized()
{
    // Flow groups into rows of eleven cells; groups stay whole.
    const int cols = 11, rowsMax = 4; std::vector<std::vector<Group*>> rows (1); int used = 0; for (auto& q : groups) { const int n = (int) q.ids.size(); if (used + n > cols && used > 0) { rows.push_back ({}); used = 0; } rows.back().push_back (&q); used += n; }
    const int h = getHeight() / jmax (rowsMax, (int) rows.size()), cw = getWidth() / cols; size_t k = 0; int y = 0; for (auto& row : rows) { int x = 0; for (auto* q : row) { const int n = (int) q->ids.size(); q->area = { x, y, n * cw, h }; auto a = q->area.withTrimmedTop (25).withTrimmedBottom (5); for (int i = 0; i < n; ++i) if (k < controls.size()) controls[k++]->setBounds (a.removeFromLeft (cw).reduced (4, 0)); x += n * cw; } y += h; }
}
void ShapePage::paint (Graphics& g) { bool first = true; for (auto& q : groups) { auto r = q.area.toFloat().reduced (3); g.setColour (Look::plate.withAlpha (0.75f)); g.fillRoundedRectangle (r, 4); g.setColour (Look::line.withAlpha (0.7f)); g.drawRoundedRectangle (r, 4, 1); g.setFont (Look::font (15.5f, true)); g.setColour (first ? Look::tint (engine) : Look::dim.brighter (0.15f)); g.drawText (q.title, r.reduced (9, 2).removeFromTop (20), Justification::centredLeft); first = false; } }

// ------------------------------------------------------------- Content
Content::Content (Processor& p) : browser (p), proc (p), horizon (p), keys (p), shape (p), midi (p), freeze (p, P::Freeze, true), infinite (p, P::Infinite, true), tap (p, P::Tap, true, true), bypass (p, P::Bypass, true)
{
    for (int i : { (int) P::Decay, (int) P::PreDelay, (int) P::Mix, (int) P::Tone, (int) P::Mod, (int) P::Param1, (int) P::Param2 }) main.push_back (std::make_unique<Knob> (p, i, Knob::Large)); for (int i : { (int) P::InputLevel, (int) P::LowFreq, (int) P::HighFreq, (int) P::Width, (int) P::OutputLevel }) main.push_back (std::make_unique<Knob> (p, i, Knob::Medium)); for (auto& k : main) addAndMakeVisible (*k);
    main[7]->setTooltip ("Level sent into the reverb. The dry guitar is not touched."); tap.caption = "Tap tempo"; infinite.caption = "Infinite sustain"; inMeter.caption = "In"; outMeter.caption = "Out"; freeze.setTooltip ("Holds the reverb that is ringing now. New playing stays dry on top."); infinite.setTooltip ("The tail never fades and new notes keep adding to it.");
    for (Component* c : std::initializer_list<Component*> { &horizon, &keys, &inMeter, &outMeter, &shape, &midi, &freeze, &infinite, &tap, &bypass, &prev, &next, &name, &save, &undo, &redo, &a, &b, &copy, &play, &shapeB, &midiB }) addAndMakeVisible (c); addChildComponent (browser); if (isStandalone()) { addAndMakeVisible (audio); audio.onClick = [] { showAudioSettings(); }; }
    prev.onClick = [this] { proc.stepPreset (-1); }; next.onClick = [this] { proc.stepPreset (1); }; prev.setTitle ("Previous preset"); next.setTitle ("Next preset"); name.onClick = [this] { browser.isVisible() ? browser.setVisible (false) : browser.open(); }; save.onClick = [this] { browser.askSave(); }; undo.onClick = [this] { proc.undo(); }; redo.onClick = [this] { proc.redo(); }; a.onClick = [this] { proc.selectAB (0); }; b.onClick = [this] { proc.selectAB (1); }; copy.onClick = [this] { proc.copyAB(); }; copy.setTooltip ("Copy the current sound to the other A/B slot");
    play.onClick = [this] { showPage (0); }; shapeB.onClick = [this] { showPage (1); }; midiB.onClick = [this] { showPage (2); }; setSize (W, H); showPage (0);
}
void Content::showPage (int q) { page = q; browser.setVisible (false); horizon.setVisible (q == 0); for (auto& k : main) k->setVisible (q == 0); inMeter.setVisible (q == 0); outMeter.setVisible (q == 0); shape.setVisible (q == 1); midi.setVisible (q == 2); play.setToggleState (q == 0, dontSendNotification); shapeB.setToggleState (q == 1, dontSendNotification); midiB.setToggleState (q == 2, dontSendNotification); refresh(); }
void Content::refresh()
{
    const float w = proc.engine.wetLevel.exchange (0), i0 = proc.engine.inPeak[0].exchange (0), i1 = proc.engine.inPeak[1].exchange (0), o0 = proc.engine.outPeak[0].exchange (0), o1 = proc.engine.outPeak[1].exchange (0); if (page == 0 && ! browser.isVisible()) { horizon.push (w, false); inMeter.push (i0, i1); outMeter.push (o0, o1); for (auto& k : main) k->refresh(); }
    keys.refresh(); shape.refresh(); midi.refresh(); for (auto* l : { &freeze, &infinite, &tap, &bypass }) l->refresh(); const auto n = proc.currentName + (proc.modified() ? " *" : ""); if (n != lastName) { lastName = n; name.setButtonText (n); } undo.setEnabled (proc.canUndo()); redo.setEnabled (proc.canRedo()); undo.setAlpha (undo.isEnabled() ? 1.0f : 0.45f); redo.setAlpha (redo.isEnabled() ? 1.0f : 0.45f); a.setToggleState (proc.abIndex() == 0, dontSendNotification); b.setToggleState (proc.abIndex() == 1, dontSendNotification);
}
void Content::resized()
{
    auto r = getLocalBounds(); auto top = r.removeFromTop (58).reduced (18, 13); top.removeFromLeft (150); play.setBounds (top.removeFromLeft (58)); shapeB.setBounds (top.removeFromLeft (62).withTrimmedLeft (4)); midiB.setBounds (top.removeFromLeft (58).withTrimmedLeft (4)); top.removeFromLeft (22); prev.setBounds (top.removeFromLeft (30)); name.setBounds (top.removeFromLeft (290).reduced (4, 0)); next.setBounds (top.removeFromLeft (30)); top.removeFromLeft (4); save.setBounds (top.removeFromLeft (52)); if (audio.isVisible()) audio.setBounds (top.removeFromLeft (102).withTrimmedLeft (10));
    redo.setBounds (top.removeFromRight (52)); top.removeFromRight (4); undo.setBounds (top.removeFromRight (52)); top.removeFromRight (14); copy.setBounds (top.removeFromRight (50)); top.removeFromRight (4); b.setBounds (top.removeFromRight (30)); top.removeFromRight (4); a.setBounds (top.removeFromRight (30));
    keys.setBounds (r.removeFromTop (46).reduced (16, 0)); auto bot = r.removeFromBottom (70).reduced (18, 11); const int fw = (bot.getWidth() - 30) / 4; for (auto* l : { &freeze, &infinite, &tap, &bypass }) { l->setBounds (bot.removeFromLeft (fw)); bot.removeFromLeft (10); } r.removeFromTop (8); browser.setBounds (0, 58, getWidth(), getHeight() - 58); shape.setBounds (r.reduced (16, 0)); midi.setBounds (r);
    r = r.reduced (18, 0); inMeter.setBounds (r.removeFromLeft (30)); outMeter.setBounds (r.removeFromRight (30)); r = r.reduced (10, 0); horizon.setBounds (r.removeFromTop (196)); r.removeFromTop (10); auto big = r.removeFromTop (168); const int bw = big.getWidth() / 7; for (int i = 0; i < 7; ++i) main[(size_t) i]->setBounds (big.removeFromLeft (bw).reduced (5, 0)); auto sm = r.withTrimmedTop (4).withSizeKeepingCentre (jmin (r.getWidth(), 740), r.getHeight() - 4); const int sw = sm.getWidth() / 5; for (int i = 7; i < 12; ++i) main[(size_t) i]->setBounds (sm.removeFromLeft (sw).reduced (12, 0));
    // powder-coated panel, rendered once
    back = Image (Image::RGB, getWidth(), getHeight(), false); Graphics g (back); g.setGradientFill (ColourGradient (Look::body.brighter (0.05f), 0, 0, Look::bodyLo, 0, (float) getHeight(), false)); g.fillAll(); Random n (4); for (int i = 0; i < 26000; ++i) { g.setColour ((n.nextBool() ? Colours::white : Colours::black).withAlpha (0.022f)); g.fillRect (n.nextInt (getWidth()), n.nextInt (getHeight()), 1 + n.nextInt (2), 1); }
    g.setColour (Colours::black.withAlpha (0.35f)); g.fillRect (0, 57, getWidth(), 1); g.fillRect (0, getHeight() - 70, getWidth(), 1); g.setColour (Colours::white.withAlpha (0.05f)); g.fillRect (0, 58, getWidth(), 1); g.fillRect (0, getHeight() - 69, getWidth(), 1); g.setColour (Look::bone); g.setFont (Look::font (27, true)); g.drawText ("Firmament", 20, 14, 140, 30, Justification::centredLeft);
}
void Content::paint (Graphics& g) { g.drawImageAt (back, 0, 0); if (page == 0) { g.setColour (Look::line); g.drawRect (horizon.getBounds().expanded (1), 1); } }

// ------------------------------------------------------------- Editor
Editor::Editor (Processor& p) : AudioProcessorEditor (p), proc (p), view (p)
{
    setLookAndFeel (&theme); tips.setLookAndFeel (&theme); addAndMakeVisible (view); setResizable (true, true); setResizeLimits (Content::W * 6 / 10, Content::H * 6 / 10, Content::W * 2, Content::H * 2); getConstrainer()->setFixedAspectRatio (Content::W / (double) Content::H);
    int w = p.editorWidth; if (w < 400) { w = Content::W; if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay()) w = jmin (w, (int) (d->userBounds.getWidth() * 0.9), (int) (d->userBounds.getHeight() * 0.85 * Content::W / Content::H)); } setSize (w, roundToInt (w * Content::H / (double) Content::W)); startTimerHz (30);
}
Editor::~Editor() { stopTimer(); tips.setLookAndFeel (nullptr); setLookAndFeel (nullptr); }
void Editor::resized() { proc.editorWidth = getWidth(); view.setTransform (AffineTransform::scale (getWidth() / (float) Content::W)); view.setBounds (0, 0, Content::W, Content::H); }
}
