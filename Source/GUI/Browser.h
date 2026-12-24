#pragma once
#include "Controls.h"
namespace firm {
class Browser : public juce::Component, private juce::ListBoxModel
{
public:
    explicit Browser (Processor&); ~Browser() override;
    void open(); void resized() override; void paint (juce::Graphics&) override; bool keyPressed (const juce::KeyPress&) override;
    void askSave(); std::function<void()> onClose; void refreshList();
private:
    int getNumRows() override { return (int) shown.size(); } void paintListBoxItem (int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked (int, const juce::MouseEvent&) override; void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { close (true); } void selectedRowsChanged (int) override;
    void close (bool keep); void report (const juce::Result&, const juce::String& ok = {}); void choose (int flags, const juce::String& title, const juce::File&, const juce::String& pattern, std::function<void (juce::FileChooser&)>);
    void prompt (const juce::String& title, const juce::String& initial, std::function<void (juce::String)>); int selected() const; juce::String folder() const;
    struct Cats : juce::ListBoxModel { Browser& b; explicit Cats (Browser& x) : b (x) {} int getNumRows() override { return b.cats.size(); } void paintListBoxItem (int, juce::Graphics&, int, int, bool) override; void selectedRowsChanged (int) override { b.refreshList(); } };
    Processor& proc; Cats catModel { *this }; juce::StringArray cats; juce::ListBox catList { {}, &catModel }, list { {}, this }; juce::TextEditor search; juce::ComboBox engine; std::vector<int> shown; Snapshot before; bool quiet = false; std::unique_ptr<juce::FileChooser> chooser; std::unique_ptr<juce::AlertWindow> dialog; juce::String message; bool bad = false;
    juce::TextButton favOnly { "Favorites" }, saveB { "Save as..." }, renameB { "Rename" }, deleteB { "Delete" }, folderB { "New folder" }, importB { "Import" }, exportB { "Export" }, backupB { "Back up all" }, showB { "Show folder" }, keepB { "Keep" }, cancelB { "Revert" }, mixB { "Lock mix" };
};
}
