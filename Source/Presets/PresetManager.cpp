#include "PresetManager.h"

namespace strega
{
juce::File PresetManager::defaultFolder()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("Strega Triple").getChildFile ("Presets");
}
PresetManager::PresetManager (juce::File r) : root (std::move (r)) { refresh(); }

void PresetManager::refresh()
{
    favourites.clear(); favourites.addLines (root.getSiblingFile ("favourites.txt").loadFileAsString()); favourites.removeEmptyStrings();
    list.clear(); const auto& f = factoryPresets();
    for (size_t i = 0; i < f.size(); ++i) list.push_back ({ f[i].name, factoryCategories()[(size_t) f[i].category], (int) i, {}, false });
    if (root.isDirectory())
    {
        auto files = root.findChildFiles (juce::File::findFiles, true, juce::String ("*") + extension); files.sort();
        for (const auto& x : files) { const auto parent = x.getParentDirectory(); list.push_back ({ x.getFileNameWithoutExtension(), parent == root ? juce::String ("User") : parent.getFileName(), -1, x, false }); }
    }
    for (auto& e : list) e.favourite = favourites.contains (e.key());
}
std::optional<Patch> PresetManager::load (int i) const
{
    if (! juce::isPositiveAndBelow (i, (int) list.size())) return {};
    const auto& e = list[(size_t) i];
    if (e.isFactory()) return buildFactoryPreset (e.factoryIndex);
    Patch p; if (! loadPatch (e.file, p)) return {};
    p.name = e.name.toStdString(); p.category = e.category.toStdString(); return p;
}
int PresetManager::find (const juce::String& k) const { for (size_t i = 0; i < list.size(); ++i) if (list[i].key() == k) return (int) i; return -1; }
juce::StringArray PresetManager::userCategories() const { juce::StringArray a; for (const auto& e : list) if (! e.isFactory()) a.addIfNotAlreadyThere (e.category); return a; }
juce::File PresetManager::fileFor (const juce::String& n, const juce::String& c) const
{
    const auto cat = juce::File::createLegalFileName (c.trim()); return root.getChildFile (cat.isEmpty() ? "User" : cat).getChildFile (juce::File::createLegalFileName (n.trim()) + extension);
}
juce::Result PresetManager::save (Patch p, const juce::String& name, const juce::String& category, bool overwrite)
{
    if (juce::File::createLegalFileName (name.trim()).isEmpty()) return juce::Result::fail ("Type a name for the preset.");
    const auto f = fileFor (name, category);
    if (f.existsAsFile() && ! overwrite) return juce::Result::fail ("A preset with that name already exists in " + category + ".");
    p.name = name.trim().toStdString(); p.category = category.toStdString();
    if (! savePatch (p, f)) return juce::Result::fail ("Could not write to " + f.getFullPathName());
    refresh(); return juce::Result::ok();
}
juce::Result PresetManager::rename (int i, const juce::String& n)
{
    if (! juce::isPositiveAndBelow (i, (int) list.size()) || list[(size_t) i].isFactory()) return juce::Result::fail ("Factory presets can not be renamed.");
    const auto e = list[(size_t) i]; const auto f = fileFor (n, e.category);
    if (juce::File::createLegalFileName (n.trim()).isEmpty()) return juce::Result::fail ("Type a name for the preset.");
    if (f.existsAsFile()) return juce::Result::fail ("A preset with that name already exists.");
    if (! e.file.moveFileTo (f)) return juce::Result::fail ("Could not rename the file.");
    refresh(); if (e.favourite) setFavourite (find ("user:" + e.category + "/" + f.getFileNameWithoutExtension()), true);
    return juce::Result::ok();
}
juce::Result PresetManager::move (int i, const juce::String& c)
{
    if (! juce::isPositiveAndBelow (i, (int) list.size()) || list[(size_t) i].isFactory()) return juce::Result::fail ("Factory presets can not be moved.");
    const auto e = list[(size_t) i]; const auto f = fileFor (e.name, c);
    if (f.existsAsFile()) return juce::Result::fail ("A preset with that name already exists in " + c + ".");
    if (! f.getParentDirectory().createDirectory() || ! e.file.moveFileTo (f)) return juce::Result::fail ("Could not move the file.");
    refresh(); return juce::Result::ok();
}
juce::Result PresetManager::remove (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) list.size()) || list[(size_t) i].isFactory()) return juce::Result::fail ("Factory presets can not be deleted.");
    const auto f = list[(size_t) i].file;
    if (! f.moveToTrash() && ! f.deleteFile()) return juce::Result::fail ("Could not delete the file.");
    refresh(); return juce::Result::ok();
}
juce::Result PresetManager::importFile (const juce::File& f)
{
    if (f.hasFileExtension ("zip"))
    {
        juce::ZipFile z (f); int n = 0;
        for (int i = 0; i < z.getNumEntries(); ++i)
        {
            const auto path = z.getEntry (i)->filename; if (! path.endsWith (extension)) continue;
            std::unique_ptr<juce::InputStream> in (z.createStreamForEntry (i)); Patch p;
            if (in == nullptr || ! patchFromVar (juce::JSON::parse (in->readEntireStreamAsString()), p, false)) continue;
            const auto parts = juce::StringArray::fromTokens (path, "/", ""); const auto cat = parts.size() > 1 ? parts[parts.size() - 2] : juce::String ("User");      // names are rebuilt, so a zip can not write outside the folder
            juce::String name = juce::File::createLegalFileName (parts[parts.size() - 1].upToLastOccurrenceOf (extension, false, false)), base = name; for (int k = 2; fileFor (name, cat).existsAsFile(); ++k) name = base + " " + juce::String (k);
            p.name = name.toStdString(); p.category = cat.toStdString(); n += savePatch (p, fileFor (name, cat));
        }
        refresh(); return n > 0 ? juce::Result::ok() : juce::Result::fail ("No presets found in this archive.");
    }
    Patch p; if (! loadPatch (f, p)) return juce::Result::fail ("This is not a readable preset file.");
    const juce::String base = f.getFileNameWithoutExtension(); juce::String name = base; for (int k = 2; fileFor (name, p.category).existsAsFile(); ++k) name = base + " " + juce::String (k);
    return save (p, name, p.category, false);
}
juce::Result PresetManager::exportTo (int i, const juce::File& f) const { const auto p = load (i); return p && savePatch (*p, f) ? juce::Result::ok() : juce::Result::fail ("Could not write the file."); }
juce::Result PresetManager::backup (const juce::File& zip) const
{
    juce::ZipFile::Builder b; int n = 0; for (const auto& e : list) if (! e.isFactory()) { b.addFile (e.file, 9, e.category + "/" + e.file.getFileName()); ++n; }
    if (n == 0) return juce::Result::fail ("There are no user presets yet.");
    zip.deleteFile(); juce::FileOutputStream out (zip); return out.openedOk() && b.writeToStream (out, nullptr) ? juce::Result::ok() : juce::Result::fail ("Could not write the backup.");
}
void PresetManager::setFavourite (int i, bool on)
{
    if (! juce::isPositiveAndBelow (i, (int) list.size())) return;
    auto& e = list[(size_t) i]; e.favourite = on; if (on) favourites.addIfNotAlreadyThere (e.key()); else favourites.removeString (e.key());
    const auto f = root.getSiblingFile ("favourites.txt"); f.getParentDirectory().createDirectory(); f.replaceWithText (favourites.joinIntoString ("\n"));
}
}
