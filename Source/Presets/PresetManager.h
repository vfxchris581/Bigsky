// Factory bank plus an unlimited user library on disk. The plugin and the standalone app share the same folder and format.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include "../Parameters/ParameterTable.h"

namespace firm {

using Values = std::array<float, kNumParams>;
bool isPresetParam (int id);         // false for session-level settings (levels, routing, bypass, holds)

struct Preset
{
    juce::String name, category, author, folder; juce::File file;    // file is empty for factory presets
    Values values {}; bool factory = false, favourite = false;
    int engine() const { return (int) std::lround (values[P::Engine]); }
    juce::String id() const { return factory ? "factory/" + name : "user/" + folder + "/" + name; }
};

class PresetManager
{
public:
    explicit PresetManager (const juce::File& overrideRoot = {});
    const std::vector<Preset>& all() const { return presets; }
    void rescan();
    std::vector<int> search (const juce::String& text, const juce::String& category, int engine, bool favouritesOnly) const;
    juce::StringArray categories() const, folders() const;
    int find (const juce::String& id) const;
    juce::Result save (const juce::String& name, const juce::String& category, const juce::String& folder, const Values&, juce::String* newId = nullptr);
    juce::Result rename (int index, const juce::String& newName);
    juce::Result remove (int index);                                        // moves the file to the system trash
    juce::Result createFolder (const juce::String&);
    void toggleFavourite (int index);
    juce::Result exportPreset (int index, const juce::File&) const;
    juce::Result importFiles (const juce::Array<juce::File>&, const juce::String& folder, int& imported);  // presets or backups (.zip)
    juce::Result backup (const juce::File& zip) const;
    juce::File root() const { return dir; }
    static juce::String toJson (const Preset&);
    static bool fromVar (const juce::var&, Preset&);
    static constexpr const char* extension = ".firmpreset";
private:
    void loadFactory(); void loadFavourites(); void saveFavourites() const;
    juce::File dir; std::vector<Preset> presets; juce::StringArray favourites; size_t factoryCount = 0;
};
} // namespace firm
