#include "PresetManager.h"
#include "BinaryData.h"

namespace firm {
using namespace juce;

bool isPresetParam (int i)
{
    switch (i) { case P::InputLevel: case P::OutputLevel: case P::Freeze: case P::Infinite: case P::Bypass: case P::Tap: case P::DryMode: case P::InputMode: case P::Protect: case P::Spill: case P::SpillTime: case P::Persist: case P::CabType: case P::CabRoute: return false; default: return true; }
}
PresetManager::PresetManager (const File& over)
{
    auto base = File::getSpecialLocation (File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    dir = over != File() ? over : base.getChildFile ("Firmament").getChildFile ("Presets"); dir.createDirectory(); loadFactory(); rescan();
}
bool PresetManager::fromVar (const var& v, Preset& p)
{
    auto* params = v["params"].getDynamicObject(); if (params == nullptr || v["name"].toString().isEmpty()) return false;
    p.name = v["name"].toString().substring (0, 80); p.category = v["category"].toString(); p.author = v["author"].toString(); if (p.category.isEmpty()) p.category = "User";
    for (int i = 0; i < kNumParams; ++i) p.values[(size_t) i] = paramDef (i).def;
    for (auto& kv : params->getProperties())
    {
        const int i = paramIndex (kv.name.toString().toStdString()); if (i < 0 || ! isPresetParam (i)) continue; auto& d = paramDef (i); float x = (float) (double) kv.value;
        if (d.type == PType::Choice && kv.value.isString()) { for (int c = 0; c < numChoices (i); ++c) if (String (choiceName (i, c)) == kv.value.toString()) x = (float) c; }
        if (std::isfinite (x)) p.values[(size_t) i] = d.type == PType::Float ? jlimit (d.min, d.max, x) : std::round (jlimit (d.min, d.max, x));
    }
    return true;
}
String PresetManager::toJson (const Preset& p)
{
    auto* o = new DynamicObject(); var root (o); o->setProperty ("format", "firmament-preset"); o->setProperty ("version", 1); o->setProperty ("name", p.name); o->setProperty ("category", p.category); o->setProperty ("author", p.author);
    auto* q = new DynamicObject(); o->setProperty ("params", var (q));
    for (int i = 0; i < kNumParams; ++i) if (isPresetParam (i)) { auto& d = paramDef (i); if (d.type == PType::Choice) q->setProperty (d.key, String (choiceName (i, (int) p.values[(size_t) i]))); else q->setProperty (d.key, p.values[(size_t) i]); }
    return JSON::toString (root);
}
void PresetManager::loadFactory()
{
    const var v = JSON::parse (String::fromUTF8 (BinaryData::factory_json, BinaryData::factory_jsonSize));
    if (auto* a = v["presets"].getArray()) for (auto& e : *a) { Preset p; if (fromVar (e, p)) { p.factory = true; p.author = "Factory"; presets.push_back (std::move (p)); } }
    factoryCount = presets.size();
}
void PresetManager::rescan()
{
    presets.resize (factoryCount); std::vector<Preset> user;
    for (auto& f : dir.findChildFiles (File::findFiles, true, String ("*") + extension))
    { Preset p; if (f.getSize() < 1 << 20 && fromVar (JSON::parse (f), p)) { p.file = f; p.folder = f.getParentDirectory() == dir ? String() : f.getParentDirectory().getRelativePathFrom (dir).replaceCharacter ('\\', '/'); user.push_back (std::move (p)); } }
    std::sort (user.begin(), user.end(), [] (const Preset& a, const Preset& b) { return (a.folder + "/" + a.name).compareNatural (b.folder + "/" + b.name) < 0; });
    for (auto& p : user) presets.push_back (std::move (p)); loadFavourites();
}
void PresetManager::loadFavourites() { favourites.clear(); dir.getChildFile ("favourites.txt").readLines (favourites); favourites.removeEmptyStrings(); for (auto& p : presets) p.favourite = favourites.contains (p.id()); }
void PresetManager::saveFavourites() const { dir.getChildFile ("favourites.txt").replaceWithText (favourites.joinIntoString ("\n")); }
void PresetManager::toggleFavourite (int i) { if (! isPositiveAndBelow (i, (int) presets.size())) return; auto& p = presets[(size_t) i]; p.favourite = ! p.favourite; if (p.favourite) favourites.addIfNotAlreadyThere (p.id()); else favourites.removeString (p.id()); saveFavourites(); }
std::vector<int> PresetManager::search (const String& text, const String& cat, int engine, bool fav) const
{
    std::vector<int> r; const auto words = StringArray::fromTokens (text.trim(), " ", "");
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        auto& p = presets[(size_t) i]; if (fav && ! p.favourite) continue; if (engine >= 0 && p.engine() != engine) continue;
        if (cat.isNotEmpty() && ! (cat == "User" ? ! p.factory : cat.startsWith ("/") ? (! p.factory && "/" + p.folder == cat) : p.category == cat)) continue;
        const String hay = p.name + " " + p.category + " " + p.folder + " " + engineInfo (p.engine()).name; bool ok = true; for (auto& w : words) ok &= hay.containsIgnoreCase (w); if (ok) r.push_back (i);
    }
    return r;
}
StringArray PresetManager::categories() const { StringArray s; for (auto& p : presets) if (p.factory) s.addIfNotAlreadyThere (p.category); return s; }
StringArray PresetManager::folders() const { StringArray s; for (auto& f : dir.findChildFiles (File::findDirectories, true)) s.add (f.getRelativePathFrom (dir).replaceCharacter ('\\', '/')); s.sortNatural(); return s; }
int PresetManager::find (const String& id) const { for (int i = 0; i < (int) presets.size(); ++i) if (presets[(size_t) i].id() == id) return i; return -1; }
static String legal (const String& s) { return File::createLegalFileName (s.trim()).replaceCharacters ("/\\", "--").trimCharactersAtStart ("."); }
Result PresetManager::save (const String& name, const String& cat, const String& folder, const Values& v, String* newId)
{
    const auto n = legal (name); if (n.isEmpty()) return Result::fail ("Give the preset a name."); auto d = folder.isEmpty() ? dir : dir.getChildFile (folder); if (d != dir && ! d.isAChildOf (dir)) return Result::fail ("That folder is outside the preset library.");
    if (auto r = d.createDirectory(); r.failed()) return r; Preset p; p.name = n; p.category = cat; p.author = SystemStats::getFullUserName(); p.values = v; p.folder = folder.replaceCharacter ('\\', '/');
    if (! d.getChildFile (n + extension).replaceWithText (toJson (p))) return Result::fail ("Could not write to " + d.getFullPathName()); rescan(); if (newId) *newId = p.id(); return Result::ok();
}
Result PresetManager::rename (int i, const String& nn)
{
    if (! isPositiveAndBelow (i, (int) presets.size()) || presets[(size_t) i].factory) return Result::fail ("Factory presets cannot be renamed. Save a copy instead."); auto p = presets[(size_t) i]; const auto n = legal (nn); if (n.isEmpty()) return Result::fail ("Give the preset a name.");
    auto to = p.file.getSiblingFile (n + extension); if (to.existsAsFile() && to != p.file) return Result::fail ("A preset with that name already exists here."); const bool fav = p.favourite; const auto oldId = p.id(); p.name = n;
    if (! to.replaceWithText (toJson (p))) return Result::fail ("Could not write the preset."); if (to != p.file) p.file.deleteFile(); if (fav) { favourites.removeString (oldId); favourites.add (p.id()); saveFavourites(); } rescan(); return Result::ok();
}
Result PresetManager::remove (int i) { if (! isPositiveAndBelow (i, (int) presets.size()) || presets[(size_t) i].factory) return Result::fail ("Factory presets cannot be deleted."); if (! presets[(size_t) i].file.moveToTrash()) return Result::fail ("Could not move the preset to the trash."); rescan(); return Result::ok(); }
Result PresetManager::createFolder (const String& n) { const auto l = legal (n); return l.isEmpty() ? Result::fail ("Give the folder a name.") : dir.getChildFile (l).createDirectory(); }
Result PresetManager::exportPreset (int i, const File& f) const { if (! isPositiveAndBelow (i, (int) presets.size())) return Result::fail ("Nothing selected."); return f.withFileExtension (extension).replaceWithText (toJson (presets[(size_t) i])) ? Result::ok() : Result::fail ("Could not write " + f.getFullPathName()); }
Result PresetManager::importFiles (const Array<File>& files, const String& folder, int& n)
{
    n = 0; auto d = folder.isEmpty() ? dir : dir.getChildFile (folder); d.createDirectory();
    auto store = [&] (const String& json, File target) { Preset p; if (! fromVar (JSON::parse (json), p)) return; target.getParentDirectory().createDirectory(); if (target.getNonexistentSibling().replaceWithText (json)) ++n; };
    for (auto& f : files)
    {
        if (f.hasFileExtension ("zip"))
        {
            ZipFile z (f); for (int i = 0; i < z.getNumEntries(); ++i)
            {
                auto* e = z.getEntry (i); if (! e->filename.endsWith (extension) || e->uncompressedSize > 1 << 20) continue; auto target = d.getChildFile (e->filename); if (! target.isAChildOf (dir)) continue;     // ignore paths that climb out of the library
                if (std::unique_ptr<InputStream> s (z.createStreamForEntry (i)); s) store (s->readEntireStreamAsString(), target);
            }
        }
        else if (f.getSize() < 1 << 20) store (f.loadFileAsString(), d.getChildFile (legal (f.getFileNameWithoutExtension()) + extension));
    }
    rescan(); return n > 0 ? Result::ok() : Result::fail ("No Firmament presets were found in that selection.");
}
Result PresetManager::backup (const File& zip) const
{
    ZipFile::Builder b; int n = 0; for (auto& p : presets) if (! p.factory) { b.addFile (p.file, 9, p.file.getRelativePathFrom (dir).replaceCharacter ('\\', '/')); ++n; } if (n == 0) return Result::fail ("There are no user presets to back up yet.");
    TemporaryFile t (zip); { FileOutputStream o (t.getFile()); if (! o.openedOk() || ! b.writeToStream (o, nullptr)) return Result::fail ("Could not write the backup."); } return t.overwriteTargetFileWithTemporary() ? Result::ok() : Result::fail ("Could not write the backup.");
}
} // namespace firm
