#include "Controls.h"
#include "BinaryData.h"

namespace firm {
using namespace juce;

// Embedded fonts, shared by every open editor and released with the last one.
struct Fonts { Typeface::Ptr medium = Typeface::createSystemTypefaceFor (BinaryData::BarlowCondensedMedium_ttf, BinaryData::BarlowCondensedMedium_ttfSize), semi = Typeface::createSystemTypefaceFor (BinaryData::BarlowCondensedSemiBold_ttf, BinaryData::BarlowCondensedSemiBold_ttfSize); };
Font Look::font (float s, bool bold) { SharedResourcePointer<Fonts> f; return Font (FontOptions (bold ? f->semi : f->medium).withHeight (s * 1.12f)); }
Colour Look::tint (int e)
{
    static const uint32 c[kNumEngines] = { 0xffd9b98a, 0xff9fd0d6, 0xffc9cdd2, 0xff8fd19e, 0xffe8a08a, 0xffe7a3c4, 0xffb7c4ea, 0xffd8b4e8, 0xfff0dc8a, 0xffe08d5c, 0xffe5604d, 0xff86c9b8 }; return Colour (c[jlimit (0, (int) kNumEngines - 1, e)]);
}
Theme::Theme()
{
    SharedResourcePointer<Fonts> f; medium = f->medium; semi = f->semi;
    using namespace Look; setColour (PopupMenu::backgroundColourId, bodyLo); setColour (PopupMenu::textColourId, bone); setColour (PopupMenu::highlightedBackgroundColourId, amber); setColour (PopupMenu::highlightedTextColourId, Colours::black); setColour (PopupMenu::headerTextColourId, dim);
    setColour (TextButton::textColourOffId, bone); setColour (TextButton::textColourOnId, amber); setColour (TextEditor::backgroundColourId, glass); setColour (TextEditor::textColourId, bone); setColour (TextEditor::outlineColourId, line); setColour (TextEditor::focusedOutlineColourId, amber); setColour (TextEditor::highlightColourId, amber.withAlpha (0.45f)); setColour (CaretComponent::caretColourId, amber);
    setColour (ComboBox::textColourId, bone); setColour (ComboBox::arrowColourId, dim); setColour (ComboBox::backgroundColourId, glass); setColour (ComboBox::outlineColourId, line); setColour (AlertWindow::backgroundColourId, body); setColour (AlertWindow::textColourId, bone); setColour (AlertWindow::outlineColourId, line); setColour (ListBox::backgroundColourId, Colours::transparentBlack);
    setColour (ScrollBar::thumbColourId, line.brighter (0.2f)); setColour (Label::textColourId, bone); setColour (TooltipWindow::backgroundColourId, glass); setColour (TooltipWindow::textColourId, bone); setColour (TooltipWindow::outlineColourId, line); setColour (Slider::textBoxTextColourId, bone); setColour (Slider::textBoxOutlineColourId, line); setColour (Slider::textBoxBackgroundColourId, glass);
    setColour (ResizableWindow::backgroundColourId, body); setColour (DocumentWindow::textColourId, bone); setColour (Slider::trackColourId, amber.withAlpha (0.6f)); setColour (Slider::thumbColourId, bone); setColour (Slider::backgroundColourId, glass);
}
Typeface::Ptr Theme::getTypefaceForFont (const Font& f) { return f.getTypefaceName() == Font::getDefaultSansSerifFontName() ? (f.isBold() ? semi : medium) : LookAndFeel_V4::getTypefaceForFont (f); }
void Theme::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f); const bool on = b.getToggleState(); g.setColour (down ? Look::bodyLo : on ? Look::amber.withAlpha (0.13f) : over ? Look::plate.brighter (0.08f) : Look::plate); g.fillRoundedRectangle (r, 3); g.setColour (on ? Look::amber.withAlpha (0.8f) : Look::line); g.drawRoundedRectangle (r, 3, 1);
    if (b.hasKeyboardFocus (false)) { g.setColour (Look::amber); g.drawRoundedRectangle (r.reduced (1.5f), 2, 1); }
}
void Theme::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& c)
{
    auto r = Rectangle<float> (0.5f, 0.5f, w - 1.0f, h - 1.0f); g.setColour (Look::glass); g.fillRoundedRectangle (r, 3); g.setColour (c.hasKeyboardFocus (true) ? Look::amber : Look::line); g.drawRoundedRectangle (r, 3, 1);
    Path p; const float x = w - 13.0f, y = h * 0.5f; p.addTriangle (x - 4, y - 2, x + 4, y - 2, x, y + 3); g.setColour (Look::dim); g.fillPath (p);
}

// ------------------------------------------------------------- ParamControl
ParamControl::ParamControl (Processor& p, int i) : proc (p), pid (i) { setWantsKeyboardFocus (true); setTitle (paramName (p.engineType(), i)); }
String ParamControl::name() const { return title ? title() : String (paramName (proc.engineType(), pid)); }
String ParamControl::text() const { return String (formatParam (proc.engineType(), pid, proc.value (pid))); }
bool ParamControl::learning() const { return proc.midi.learningTarget() == pid; }
void ParamControl::refresh()
{
    const float v = proc.param (pid)->getValue(); const int e = proc.engineType(), c = proc.midi.ccFor (pid); const bool l = learning();
    if (v != shown || e != shownEngine || c != shownCc || l != shownLearn) { if (e != shownEngine) setTitle (name()); shown = v; shownEngine = e; shownCc = c; shownLearn = l; repaint(); }
}
void ParamControl::setFromText (const String& t) { float v; if (parseParam (proc.engineType(), pid, t.toStdString(), v)) { auto* q = proc.param (pid); q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (v)); q->endChangeGesture(); } }
void ParamControl::editValue()
{
    entry = std::make_unique<TextEditor>(); addAndMakeVisible (*entry); entry->setBounds (valueArea.withSizeKeepingCentre (jmin (getWidth(), 86), 24)); entry->setFont (Look::font (17)); entry->setJustification (Justification::centred); entry->setText (text(), false); entry->selectAll(); entry->grabKeyboardFocus();
    auto close = [this, s = SafePointer<ParamControl> (this)] (bool keep) { if (! entry) return; if (keep) setFromText (entry->getText()); MessageManager::callAsync ([s] { if (s) { s->entry.reset(); s->repaint(); } }); };
    entry->onReturnKey = [close] { close (true); }; entry->onEscapeKey = [close] { close (false); }; entry->onFocusLost = [close] { close (true); };
}
void ParamControl::showMenu()
{
    PopupMenu m; m.addSectionHeader (name()); auto* q = proc.param (pid); const int cc = proc.midi.ccFor (pid);
    m.addItem ("Reset to default", [q] { q->beginChangeGesture(); q->setValueNotifyingHost (q->getDefaultValue()); q->endChangeGesture(); });
    if (paramDef (pid).type == PType::Float) m.addItem ("Enter a value...", [s = SafePointer<ParamControl> (this)] { if (s) s->editValue(); });
    m.addItem ("Copy value", [t = text()] { SystemClipboard::copyTextToClipboard (t); }); if (paramDef (pid).type == PType::Float) m.addItem ("Paste value", [s = SafePointer<ParamControl> (this)] { if (s) s->setFromText (SystemClipboard::getTextFromClipboard()); }); m.addSeparator();
    m.addItem (learning() ? "Stop MIDI learn" : "MIDI learn: move a controller", [this, on = learning()] { proc.midi.learnFor (on ? -1 : pid); }); if (cc >= 0) m.addItem ("Remove MIDI mapping (CC " + String (cc) + ")", [this] { proc.midi.clearTarget (pid); });
    if (auto* ed = findParentComponentOfClass<AudioProcessorEditor>()) if (auto* h = ed->getHostContext()) if (auto c = h->getContextMenuForParameter (q)) { auto hm = c->getEquivalentPopupMenu(); if (hm.getNumItems() > 0) { m.addSeparator(); m.addSubMenu ("Host", hm); } }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this));
}
void ParamControl::drawLabels (Graphics& g, Rectangle<int> top, Rectangle<int> bottom, bool large)
{
    g.setFont (Look::font (large ? 17.0f : 15.0f, true)); g.setColour (Look::bone); g.drawFittedText (name(), top, Justification::centred, 1, 0.75f);
    if (entry) return; g.setFont (Look::font (large ? 17.0f : 15.0f)); g.setColour (learning() ? Look::amber : Look::dim.brighter (0.15f)); g.drawFittedText (learning() ? String ("move a controller") : text(), bottom, Justification::centred, 1, 0.7f);
    if (const int cc = proc.midi.ccFor (pid); cc >= 0 && ! learning()) { g.setColour (Look::ice); g.setFont (Look::font (12)); g.drawText ("CC" + String (cc), getLocalBounds().removeFromTop (30).removeFromBottom (13), Justification::topRight); }
}

// ------------------------------------------------------------- Knob
Knob::Knob (Processor& p, int i, Size s) : ParamControl (p, i), size (s) { setMouseCursor (MouseCursor::UpDownResizeCursor); }
void Knob::resized()
{
    auto r = getLocalBounds(); r.removeFromTop (size == Large ? 22 : 19); valueArea = r.removeFromBottom (size == Large ? 22 : 19); const float d = (float) jmin (r.getWidth(), r.getHeight()); dial = r.toFloat().withSizeKeepingCentre (d, d);
    // The knob body never changes, so it is drawn once at high resolution. This keeps older Macs cool.
    const int px = jmax (8, (int) (d * 2)); cap = Image (Image::ARGB, px, px, true); Graphics g (cap); const float S = (float) px, c = S / 2, R = S * 0.335f;
    { Path sh; sh.addEllipse (c - R, c - R + S * 0.03f, 2 * R, 2 * R); DropShadow (Colours::black.withAlpha (0.65f), (int) (S * 0.07f), { 0, (int) (S * 0.03f) }).drawForPath (g, sh); }
    g.setGradientFill (ColourGradient (Colour (0xff565b57), c, c - R, Colour (0xff141615), c, c + R, false)); g.fillEllipse (c - R, c - R, 2 * R, 2 * R);
    g.setColour (Colour (0xff101211)); const int teeth = size == Large ? 56 : 40; for (int k = 0; k < teeth; ++k) { const float a = MathConstants<float>::twoPi * k / teeth; g.drawLine (c + std::sin (a) * R * 0.90f, c - std::cos (a) * R * 0.90f, c + std::sin (a) * R * 0.99f, c - std::cos (a) * R * 0.99f, S * 0.008f); }
    const float r2 = R * 0.82f; g.setGradientFill (ColourGradient (Colour (0xff3b3f3c), c - r2 * 0.5f, c - r2, Colour (0xff222523), c + r2 * 0.4f, c + r2, false)); g.fillEllipse (c - r2, c - r2, 2 * r2, 2 * r2); g.setColour (Colours::white.withAlpha (0.10f)); g.drawEllipse (c - r2, c - r2, 2 * r2, 2 * r2, S * 0.006f);
}
void Knob::paint (Graphics& g)
{
    auto r = getLocalBounds(); drawLabels (g, r.removeFromTop (size == Large ? 22 : 19), valueArea, size != Small);
    const float v = proc.param (pid)->getValue(), c0 = dial.getCentreX(), c1 = dial.getCentreY(), R = dial.getWidth() * 0.44f, a0 = -2.36f, a1 = 2.36f, a = a0 + v * (a1 - a0), w = jmax (2.0f, dial.getWidth() * 0.035f); auto& d = paramDef (pid); const float zero = d.min < 0 && d.max > 0 ? proc.param (pid)->convertTo0to1 (0) : 0, az = a0 + zero * (a1 - a0);
    Path track; track.addCentredArc (c0, c1, R, R, 0, a0, a1, true); g.setColour (Look::glass); g.strokePath (track, PathStrokeType (w + 1.5f, PathStrokeType::curved, PathStrokeType::rounded));
    Path arc; arc.addCentredArc (c0, c1, R, R, 0, jmin (a, az), jmax (a, az) + 0.001f, true); g.setColour (learning() ? Look::ice : Look::amber); g.strokePath (arc, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded));
    g.drawImage (cap, dial); const float r1 = dial.getWidth() * 0.12f, r2 = dial.getWidth() * 0.262f; g.setColour (Look::bone); g.drawLine (c0 + std::sin (a) * r1, c1 - std::cos (a) * r1, c0 + std::sin (a) * r2, c1 - std::cos (a) * r2, jmax (2.0f, dial.getWidth() * 0.035f));
    if (hasKeyboardFocus (false)) { g.setColour (Look::amber.withAlpha (0.5f)); g.drawEllipse (dial.reduced (dial.getWidth() * 0.155f), 1.2f); }
}
void Knob::nudge (float d) { auto* q = proc.param (pid); q->beginChangeGesture(); q->setValueNotifyingHost (jlimit (0.0f, 1.0f, q->getValue() + d)); q->endChangeGesture(); }
void Knob::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showMenu(); return; } if (e.mods.isAltDown()) { auto* q = proc.param (pid); q->beginChangeGesture(); q->setValueNotifyingHost (q->getDefaultValue()); q->endChangeGesture(); return; }
    grabKeyboardFocus(); dragging = true; lastY = e.y - e.x; dragPos = proc.param (pid)->getValue(); proc.param (pid)->beginChangeGesture();
}
void Knob::mouseDrag (const MouseEvent& e) { if (! dragging) return; const int y = e.y - e.x; dragPos = jlimit (0.0f, 1.0f, dragPos + (lastY - y) * (e.mods.isShiftDown() || e.mods.isCommandDown() ? 0.0006f : 0.0048f)); lastY = y; proc.param (pid)->setValueNotifyingHost (dragPos); }
void Knob::mouseUp (const MouseEvent&) { if (dragging) { dragging = false; proc.param (pid)->endChangeGesture(); } }
void Knob::mouseDoubleClick (const MouseEvent& e) { if (! e.mods.isPopupMenu()) editValue(); }
void Knob::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) { if (! e.mods.isAnyMouseButtonDown()) nudge ((w.isReversed ? -w.deltaY : w.deltaY) * (e.mods.isShiftDown() ? 0.02f : 0.12f)); }
bool Knob::keyPressed (const KeyPress& k)
{
    const float s = k.getModifiers().isShiftDown() ? 0.002f : 0.01f; if (k.isKeyCode (KeyPress::upKey) || k.isKeyCode (KeyPress::rightKey)) { nudge (s); return true; } if (k.isKeyCode (KeyPress::downKey) || k.isKeyCode (KeyPress::leftKey)) { nudge (-s); return true; } if (k.isKeyCode (KeyPress::returnKey)) { editValue(); return true; } return false;
}
std::unique_ptr<AccessibilityHandler> Knob::createAccessibilityHandler()
{
    struct V : AccessibilityValueInterface { Knob& k; explicit V (Knob& x) : k (x) {} bool isReadOnly() const override { return false; } double getCurrentValue() const override { return k.proc.param (k.pid)->getValue(); } String getCurrentValueAsString() const override { return k.text(); } void setValue (double v) override { k.proc.param (k.pid)->setValueNotifyingHost ((float) v); } void setValueAsString (const String& s) override { k.setFromText (s); } AccessibleValueRange getRange() const override { return { { 0, 1 }, 0.01 }; } };
    return std::make_unique<AccessibilityHandler> (*this, AccessibilityRole::slider, AccessibilityActions(), AccessibilityHandler::Interfaces { std::make_unique<V> (*this) });
}

// ------------------------------------------------------------- Selector
Selector::Selector (Processor& p, int i) : ParamControl (p, i) { setMouseCursor (MouseCursor::PointingHandCursor); }
void Selector::paint (Graphics& g)
{
    auto r = getLocalBounds(); g.setFont (Look::font (15, true)); g.setColour (Look::bone); g.drawFittedText (name(), r.removeFromTop (19), Justification::centred, 1, 0.75f); auto b = r.withSizeKeepingCentre (jmin (r.getWidth() - 4, 108), 28).toFloat();
    g.setColour (Look::glass); g.fillRoundedRectangle (b, 3); g.setColour (learning() || hasKeyboardFocus (false) ? Look::amber : Look::line); g.drawRoundedRectangle (b, 3, 1); g.setFont (Look::font (15.5f)); g.setColour (Look::tint (proc.engineType())); g.drawFittedText (text(), b.toNearestInt().reduced (6, 0).withTrimmedRight (10), Justification::centred, 1, 0.7f);
    Path p; const float x = b.getRight() - 9, y = b.getCentreY(); p.addTriangle (x - 3.5f, y - 2, x + 3.5f, y - 2, x, y + 2.5f); g.setColour (Look::dim); g.fillPath (p);
}
void Selector::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showMenu(); return; } PopupMenu m; const int cur = (int) proc.value (pid); auto* q = proc.param (pid);
    for (int k = 0; k < numChoices (pid); ++k) m.addItem (String (choiceName (pid, k)), true, k == cur, [q, k] { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) k)); q->endChangeGesture(); }); m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()));
}

// ------------------------------------------------------------- Lamp
Lamp::Lamp (Processor& p, int i, bool f, bool m) : ParamControl (p, i), foot (f), moment (m) { setMouseCursor (MouseCursor::PointingHandCursor); }
void Lamp::paint (Graphics& g)
{
    const bool on = proc.value (pid) > 0.5f; auto r = getLocalBounds(); const auto lit = pid == P::Bypass ? Look::red : pid == P::Freeze ? Look::ice : Look::amber; const String t = learning() ? String ("move a controller") : caption.isNotEmpty() ? caption : name();
    if (foot)
    {
        auto b = r.toFloat().reduced (1); g.setGradientFill (ColourGradient (on ? lit.withAlpha (0.22f) : Look::plate.brighter (0.05f), 0, b.getY(), on ? lit.withAlpha (0.08f) : Look::bodyLo, 0, b.getBottom(), false)); g.fillRoundedRectangle (b, 5); g.setColour (on ? lit : Look::line); g.drawRoundedRectangle (b, 5, on ? 1.6f : 1);
        auto led = Rectangle<float> (10, 10).withCentre ({ b.getX() + 20, b.getCentreY() }); if (on) { g.setGradientFill (ColourGradient (lit.withAlpha (0.55f), led.getCentre(), lit.withAlpha (0.0f), led.getCentre().translated (15, 0), true)); g.fillEllipse (led.expanded (10)); } g.setColour (on ? lit.brighter (0.4f) : Look::glass); g.fillEllipse (led); g.setColour (Colours::black.withAlpha (0.5f)); g.drawEllipse (led, 1);
        g.setColour (Look::bone); g.setFont (Look::font (18, true)); g.drawFittedText (t, r.withTrimmedLeft (36).withTrimmedRight (8), Justification::centredLeft, 1, 0.8f);
        if (const int cc = proc.midi.ccFor (pid); cc >= 0) { g.setColour (Look::ice); g.setFont (Look::font (12)); g.drawText ("CC" + String (cc), r.reduced (7, 4), Justification::topRight); } return;
    }
    g.setFont (Look::font (15, true)); g.setColour (Look::bone); g.drawFittedText (t, r.removeFromTop (19), Justification::centred, 1, 0.75f); auto b = r.withSizeKeepingCentre (46, 24).toFloat(); g.setColour (on ? lit.withAlpha (0.35f) : Look::glass); g.fillRoundedRectangle (b, 12); g.setColour (on ? lit : Look::line); g.drawRoundedRectangle (b, 12, 1); g.setColour (on ? lit : Look::dim); g.fillEllipse (Rectangle<float> (16, 16).withCentre ({ on ? b.getRight() - 12 : b.getX() + 12, b.getCentreY() }));
}
void Lamp::mouseDown (const MouseEvent& e) { if (e.mods.isPopupMenu()) { showMenu(); return; } auto* q = proc.param (pid); q->beginChangeGesture(); q->setValueNotifyingHost (moment ? 1.0f : q->getValue() > 0.5f ? 0.0f : 1.0f); if (moment) held = true; else q->endChangeGesture(); refresh(); }
void Lamp::mouseUp (const MouseEvent&) { if (held) { held = false; auto* q = proc.param (pid); q->setValueNotifyingHost (0); q->endChangeGesture(); refresh(); } }

std::unique_ptr<ParamControl> makeControl (Processor& p, int i)
{
    switch (paramDef (i).type) { case PType::Choice: return std::make_unique<Selector> (p, i); case PType::Bool: return std::make_unique<Lamp> (p, i); default: return std::make_unique<Knob> (p, i, Knob::Small); }
}
} // namespace firm
