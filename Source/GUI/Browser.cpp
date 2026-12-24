#include "Browser.h"
namespace firm {
using namespace juce;

Browser::Browser (Processor& p) : proc (p)
{
    setWantsKeyboardFocus (true); for (Component* c : std::initializer_list<Component*> { &catList, &list, &search, &engine, &favOnly, &saveB, &renameB, &deleteB, &folderB, &importB, &exportB, &backupB, &showB, &keepB, &cancelB, &mixB }) addAndMakeVisible (c);
    catList.setRowHeight (27); list.setRowHeight (30); search.setTextToShowWhenEmpty ("Search name, category or engine", Look::dim); search.setFont (Look::font (18)); search.setIndents (8, 5); search.onTextChange = [this] { refreshList(); }; search.onEscapeKey = [this] { close (true); };
    engine.addItem ("All engines", 1); for (int e = 0; e < kNumEngines; ++e) engine.addItem (engineInfo (e).name, e + 2); engine.setSelectedId (1, dontSendNotification); engine.onChange = [this] { refreshList(); };
    favOnly.setClickingTogglesState (true); favOnly.onClick = [this] { refreshList(); }; mixB.setClickingTogglesState (true); mixB.setTooltip ("Keep the current Mix while trying presets"); mixB.onClick = [this] { proc.lockMix = mixB.getToggleState(); };
    keepB.onClick = [this] { close (true); }; cancelB.setTooltip ("Go back to the sound you had before opening the browser"); cancelB.onClick = [this] { close (false); }; saveB.onClick = [this] { askSave(); };
    folderB.onClick = [this] { prompt ("New folder", "", [this] (String s) { report (proc.presets.createFolder (s), "Folder created"); open(); }); };
    renameB.onClick = [this] { if (const int i = selected(); i >= 0) prompt ("Rename preset", proc.presets.all()[(size_t) i].name, [this, i] (String s) { report (proc.presets.rename (i, s), "Renamed"); refreshList(); }); };
    deleteB.onClick = [this] { if (const int i = selected(); i >= 0) { report (proc.presets.remove (i), "Moved to the trash"); refreshList(); } };
    importB.onClick = [this] { choose (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems, "Import presets or a backup", File::getSpecialLocation (File::userDocumentsDirectory), "*.firmpreset;*.zip", [this] (FileChooser& c) { int n = 0; auto r = proc.presets.importFiles (c.getResults(), folder(), n); open(); report (r, String (n) + (n == 1 ? " preset imported" : " presets imported")); }); };
    exportB.onClick = [this] { if (const int i = selected(); i >= 0) choose (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, "Export preset", File::getSpecialLocation (File::userDocumentsDirectory).getChildFile (File::createLegalFileName (proc.presets.all()[(size_t) i].name) + PresetManager::extension), "*.firmpreset", [this, i] (FileChooser& c) { if (c.getResult() != File()) report (proc.presets.exportPreset (i, c.getResult()), "Exported"); }); };
    backupB.onClick = [this] { choose (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, "Back up all user presets", File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Firmament presets.zip"), "*.zip", [this] (FileChooser& c) { if (c.getResult() != File()) report (proc.presets.backup (c.getResult().withFileExtension ("zip")), "Backup written"); }); };
    showB.onClick = [this] { proc.presets.root().revealToUser(); };
}
Browser::~Browser() { catList.setModel (nullptr); list.setModel (nullptr); }
void Browser::open()
{
    if (! isVisible()) { before = proc.capture(); message.clear(); } mixB.setToggleState (proc.lockMix, dontSendNotification); const int row = jmax (0, catList.getSelectedRow()); cats = { "All presets", "User" }; for (auto& f : proc.presets.folders()) cats.add ("/" + f); cats.addArray (proc.presets.categories());
    quiet = true; catList.updateContent(); catList.selectRow (jmin (row, cats.size() - 1)); quiet = false; refreshList(); setVisible (true); toFront (true);
}
void Browser::refreshList()
{
    const int c = catList.getSelectedRow(); shown = proc.presets.search (search.getText(), c <= 0 ? String() : cats[c], engine.getSelectedId() - 2, favOnly.getToggleState()); quiet = true; list.updateContent(); list.deselectAllRows();
    const int cur = proc.presets.find (proc.currentId); for (int i = 0; i < (int) shown.size(); ++i) if (shown[(size_t) i] == cur) list.selectRow (i); quiet = false; list.repaint(); repaint();
}
int Browser::selected() const { const int r = list.getSelectedRow(); return isPositiveAndBelow (r, (int) shown.size()) ? shown[(size_t) r] : -1; }
String Browser::folder() const { const auto c = cats[catList.getSelectedRow()]; return c.startsWith ("/") ? c.substring (1) : String(); }
void Browser::selectedRowsChanged (int) { if (quiet) return; if (const int i = selected(); i >= 0 && proc.presets.all()[(size_t) i].id() != proc.currentId) proc.loadPreset (i); }
void Browser::listBoxItemClicked (int r, const MouseEvent& e) { if (e.x < 34 && isPositiveAndBelow (r, (int) shown.size())) { proc.presets.toggleFavourite (shown[(size_t) r]); list.repaintRow (r); } }
void Browser::close (bool keep) { if (! keep) proc.apply (before); setVisible (false); if (onClose) onClose(); }
void Browser::report (const Result& r, const String& ok) { bad = r.failed(); message = bad ? r.getErrorMessage() : ok; repaint(); }
void Browser::choose (int f, const String& t, const File& d, const String& pat, std::function<void (FileChooser&)> cb) { chooser = std::make_unique<FileChooser> (t, d, pat); chooser->launchAsync (f, [s = SafePointer<Browser> (this), cb] (const FileChooser& c) { if (s && ! c.getResults().isEmpty()) cb (const_cast<FileChooser&> (c)); }); }
void Browser::prompt (const String& t, const String& init, std::function<void (String)> cb)
{
    dialog = std::make_unique<AlertWindow> (t, "", MessageBoxIconType::NoIcon, this); dialog->setLookAndFeel (&getLookAndFeel()); dialog->addTextEditor ("t", init); dialog->addButton ("OK", 1, KeyPress (KeyPress::returnKey)); dialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    dialog->enterModalState (true, ModalCallbackFunction::create ([s = SafePointer<Browser> (this), cb] (int r) { if (s && s->dialog) { auto x = s->dialog->getTextEditorContents ("t"); s->dialog->setVisible (false); if (r) cb (x); } }));
}
void Browser::askSave()
{
    const auto n = proc.currentName; dialog = std::make_unique<AlertWindow> ("Save preset", "", MessageBoxIconType::NoIcon, getParentComponent()); dialog->setLookAndFeel (&getLookAndFeel()); dialog->addTextEditor ("n", n, "Name"); auto c = proc.presets.categories(); dialog->addComboBox ("c", c, "Category"); StringArray f { "(library root)" }; f.addArray (proc.presets.folders()); dialog->addComboBox ("f", f, "Folder"); if (folder().isNotEmpty()) dialog->getComboBoxComponent ("f")->setText (folder(), dontSendNotification);
    dialog->addButton ("Save", 1, KeyPress (KeyPress::returnKey)); dialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    dialog->enterModalState (true, ModalCallbackFunction::create ([s = SafePointer<Browser> (this)] (int r) { if (! s || ! s->dialog) return; auto& d = *s->dialog; d.setVisible (false); if (r) { const int fi = d.getComboBoxComponent ("f")->getSelectedItemIndex(); s->report (s->proc.savePreset (d.getTextEditorContents ("n"), d.getComboBoxComponent ("c")->getText(), fi > 0 ? d.getComboBoxComponent ("f")->getText() : String()), "Saved"); if (s->isVisible()) s->open(); } }));
}
bool Browser::keyPressed (const KeyPress& k) { if (k.isKeyCode (KeyPress::escapeKey)) { close (true); return true; } return false; }
void Browser::Cats::paintListBoxItem (int r, Graphics& g, int w, int h, bool sel) { if (sel) { g.setColour (Look::amber.withAlpha (0.16f)); g.fillRoundedRectangle (2, 1, w - 4.0f, h - 2.0f, 3); } g.setColour (sel ? Look::amber : r < 2 || b.cats[r].startsWith ("/") ? Look::bone : Look::dim.brighter (0.25f)); g.setFont (Look::font (17, sel)); g.drawText (b.cats[r], 12, 0, w - 16, h, Justification::centredLeft); }
void Browser::paintListBoxItem (int r, Graphics& g, int w, int h, bool sel)
{
    if (! isPositiveAndBelow (r, (int) shown.size())) return; auto& p = proc.presets.all()[(size_t) shown[(size_t) r]]; if (sel) { g.setColour (Look::amber.withAlpha (0.16f)); g.fillRoundedRectangle (2, 1, w - 4.0f, h - 2.0f, 3); }
    Path s; s.addStar ({ 18, h * 0.5f }, 5, 3.4f, 7.4f); g.setColour (p.favourite ? Look::amber : Look::line.brighter (0.15f)); p.favourite ? g.fillPath (s) : g.strokePath (s, PathStrokeType (1.1f));
    g.setColour (sel ? Look::amber : Look::bone); g.setFont (Look::font (18, sel)); g.drawText (p.name, 36, 0, w * 5 / 10 - 36, h, Justification::centredLeft); g.setFont (Look::font (15.5f)); g.setColour (Look::dim.brighter (0.15f)); g.drawText (p.factory ? p.category : p.folder.isEmpty() ? p.category : p.folder, w * 5 / 10, 0, w * 3 / 10, h, Justification::centredLeft);
    g.setColour (Look::tint (p.engine())); g.drawText (engineInfo (p.engine()).name, w * 8 / 10, 0, w * 2 / 10 - 14, h, Justification::centredRight);
}
void Browser::paint (Graphics& g)
{
    g.fillAll (Look::body); auto r = getLocalBounds(); g.setColour (Look::glass); g.fillRoundedRectangle (catList.getBounds().expanded (4).toFloat(), 4); g.fillRoundedRectangle (list.getBounds().expanded (4).toFloat(), 4);
    g.setFont (Look::font (17)); g.setColour (bad ? Look::red : Look::dim.brighter (0.2f)); g.drawFittedText (message.isNotEmpty() ? message : String (shown.size()) + (shown.size() == 1 ? " preset" : " presets") + ". Click to hear one, click the star to favorite it.", r.removeFromBottom (78).removeFromTop (28).reduced (20, 0), Justification::centredLeft, 1);
}
void Browser::resized()
{
    auto r = getLocalBounds().reduced (18, 14); auto top = r.removeFromTop (32); top.removeFromLeft (218); search.setBounds (top.removeFromLeft (380)); top.removeFromLeft (8); engine.setBounds (top.removeFromLeft (140)); top.removeFromLeft (8); favOnly.setBounds (top.removeFromLeft (92)); top.removeFromLeft (8); mixB.setBounds (top.removeFromLeft (88)); r.removeFromTop (14);
    auto bot = r.removeFromBottom (32); r.removeFromBottom (36); for (auto* b : { &saveB, &renameB, &deleteB, &folderB, &importB, &exportB, &backupB, &showB }) { b->setBounds (bot.removeFromLeft (96)); bot.removeFromLeft (7); } keepB.setBounds (bot.removeFromRight (88)); bot.removeFromRight (7); cancelB.setBounds (bot.removeFromRight (88)); catList.setBounds (r.removeFromLeft (200)); r.removeFromLeft (18); list.setBounds (r);
}
}
