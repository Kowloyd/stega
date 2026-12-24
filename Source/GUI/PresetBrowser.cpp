#include "PresetBrowser.h"
namespace strega::ui
{
PresetBrowser::PresetBrowser (StregaProcessor& pr) : Panel (pr, "PRESETS"), close (add<TextButton> ("Close")), save (add<TextButton> ("Save", col::gold)), rename (add<TextButton> ("Rename")), move (add<TextButton> ("Move")), remove (add<TextButton> ("Delete")), import (add<TextButton> ("Import...")), exportOne (add<TextButton> ("Export...")), backup (add<TextButton> ("Back up library...")), openFolder (add<TextButton> ("Show folder"))
{
    groups.setModel (&groupModel); list.setModel (&presetModel); groups.setRowHeight (25); list.setRowHeight (27); for (auto* x : { &groups, &list }) addAndMakeVisible (*x);
    for (auto* e : { &search, &name, &category }) { addAndMakeVisible (*e); e->setFont (font (14.5f)); e->setIndents (8, 5); } search.setTextToShowWhenEmpty ("Search by name", col::faint); name.setTextToShowWhenEmpty ("Preset name", col::faint); category.setTextToShowWhenEmpty ("Category", col::faint); search.onTextChange = [this] { filter(); }; name.onReturnKey = [this] { save.onClick(); }; name.onTextChange = [this] { confirmReplace = false; updateButtons(); }; category.onTextChange = name.onTextChange;
    close.onClick = [this] { if (onClose) onClose(); };
    save.onClick = [this] { const auto cat = category.getText().trim().isEmpty() ? juce::String ("User") : category.getText().trim(); const auto r = p.savePreset (name.getText(), cat, confirmReplace); if (r.failed() && r.getErrorMessage().contains ("already exists")) { confirmReplace = true; message = r.getErrorMessage() + " Press Replace to overwrite it."; bad = true; updateButtons(); repaint(); return; } confirmReplace = false; rebuild(); report (r, "Saved."); };
    rename.onClick = [this] { const int i = selected(); const auto old = i >= 0 ? p.presets.entries()[(size_t) i].key() : juce::String(); const auto r = p.presets.rename (i, name.getText()); if (r.wasOk() && old == p.presetKey) { p.presetName = juce::File::createLegalFileName (name.getText().trim()); p.presetKey = "user:" + p.presetCategory + "/" + p.presetName; } rebuild(); report (r, "Renamed."); };
    move.onClick = [this] { const int i = selected(); const auto old = i >= 0 ? p.presets.entries()[(size_t) i].key() : juce::String(); const auto c = category.getText().trim(); const auto r = p.presets.move (i, c); if (r.wasOk() && old == p.presetKey) { p.presetCategory = juce::File::createLegalFileName (c); p.presetKey = "user:" + p.presetCategory + "/" + p.presetName; } rebuild(); report (r, "Moved to " + c + "."); };
    remove.onClick = [this] { if (! confirmDelete) { confirmDelete = true; message = "Press Delete again to remove this preset."; bad = true; repaint(); return; } confirmDelete = false; const auto r = p.presets.remove (selected()); rebuild(); report (r, "Deleted."); };
    import.onClick = [this] { chooser = std::make_unique<juce::FileChooser> ("Import a preset or a library backup", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.stpreset;*.zip"); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems, [this] (const juce::FileChooser& c) { juce::Result r = juce::Result::ok(); int n = 0; for (const auto& f : c.getResults()) { r = p.presets.importFile (f); n += r.wasOk(); } if (c.getResults().isEmpty()) return; rebuild(); report (n > 0 ? juce::Result::ok() : r, "Imported."); }); };
    exportOne.onClick = [this] { const int i = selected(); if (i < 0) return; const auto n = p.presets.entries()[(size_t) i].name; chooser = std::make_unique<juce::FileChooser> ("Export preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (n + PresetManager::extension), "*.stpreset"); chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this, i] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) report (p.presets.exportTo (i, c.getResult().withFileExtension (PresetManager::extension)), "Exported."); }); };
    backup.onClick = [this] { chooser = std::make_unique<juce::FileChooser> ("Back up all user presets", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Strega Triple presets.zip"), "*.zip"); chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) report (p.presets.backup (c.getResult().withFileExtension ("zip")), "Backup written."); }); };
    openFolder.onClick = [this] { p.presets.folder().createDirectory(); p.presets.folder().revealToUser(); }; setWantsKeyboardFocus (true); rebuild();
}
void PresetBrowser::visibilityChanged() { if (isVisible()) { message.clear(); rebuild(); name.setText (p.presetName, false); category.setText (p.presetKey.startsWith ("user:") ? p.presetCategory : juce::String ("User"), false); for (size_t i = 0; i < shown.size(); ++i) if (p.presets.entries()[(size_t) shown[i]].key() == p.presetKey) { list.selectRow ((int) i); break; } updateButtons(); } }
bool PresetBrowser::keyPressed (const juce::KeyPress& k) { if (k == juce::KeyPress::escapeKey && onClose) { onClose(); return true; } return false; }
void PresetBrowser::beginSave (bool as)
{
    name.setText (p.presetName + (as || ! p.presetKey.startsWith ("user:") ? " 2" : ""), false); category.setText (p.presetKey.startsWith ("user:") ? p.presetCategory : juce::String ("User"), false); name.selectAll(); name.grabKeyboardFocus(); message = "Type a name and press Save."; bad = false; confirmReplace = false; updateButtons(); repaint();
}
void PresetBrowser::rebuild()
{
    const int old = groups.getSelectedRow(); p.presets.refresh(); const auto& e = p.presets.entries(); auto count = [&] (auto&& f) { return (int) std::count_if (e.begin(), e.end(), f); };
    groupNames = { { "All presets", 1, (int) e.size() }, { "Favourites", 2, count ([] (auto& x) { return x.favourite; }) }, { "Factory presets", 0, count ([] (auto& x) { return x.isFactory(); }) } }; for (const auto& c : factoryCategories()) groupNames.push_back ({ c, 3, count ([&] (auto& x) { return x.isFactory() && x.category == juce::String (c); }) });
    groupNames.push_back ({ "User presets", 0, count ([] (auto& x) { return ! x.isFactory(); }) }); for (const auto& c : p.presets.userCategories()) groupNames.push_back ({ c, 4, count ([&] (auto& x) { return ! x.isFactory() && x.category == c; }) });
    groups.updateContent(); groups.selectRow (juce::jlimit (0, (int) groupNames.size() - 1, std::max (0, old))); filter();
}
void PresetBrowser::filter()
{
    shown.clear(); const auto& e = p.presets.entries(); const auto g = groupNames[(size_t) juce::jlimit (0, (int) groupNames.size() - 1, groups.getSelectedRow())]; const auto q = search.getText().trim();
    for (size_t i = 0; i < e.size(); ++i) { const bool in = g.kind == 1 || (g.kind == 2 && e[i].favourite) || (g.kind == 0 && e[i].isFactory() == (g.name == "Factory presets")) || (g.kind == 3 && e[i].isFactory() && e[i].category == g.name) || (g.kind == 4 && ! e[i].isFactory() && e[i].category == g.name); if (in && (q.isEmpty() || e[i].name.containsIgnoreCase (q))) shown.push_back ((int) i); }
    list.deselectAllRows(); list.updateContent(); list.repaint(); updateButtons();
}
int PresetBrowser::selected() const { const int r = list.getSelectedRow(); return juce::isPositiveAndBelow (r, (int) shown.size()) ? shown[(size_t) r] : -1; }
void PresetBrowser::pick (int r)
{
    if (! juce::isPositiveAndBelow (r, (int) shown.size())) return; list.selectRow (r); p.loadPreset (shown[(size_t) r]); const auto& e = p.presets.entries()[(size_t) shown[(size_t) r]]; name.setText (e.name, false); category.setText (e.isFactory() ? juce::String ("User") : e.category, false); confirmDelete = confirmReplace = false; message.clear(); updateButtons(); repaint();
}
void PresetBrowser::updateButtons() { const int i = selected(); const bool user = i >= 0 && ! p.presets.entries()[(size_t) i].isFactory(); rename.setEnabled (user); move.setEnabled (user); remove.setEnabled (user); exportOne.setEnabled (i >= 0); save.setText (confirmReplace ? "Replace" : "Save"); }
void PresetBrowser::report (const juce::Result& r, const juce::String& ok) { message = r.wasOk() ? ok : r.getErrorMessage(); bad = r.failed(); repaint(); }
void PresetBrowser::Groups::paintListBoxItem (int r, juce::Graphics& g, int w, int h, bool sel)
{
    const auto& x = b.groupNames[(size_t) r]; if (sel) { g.setColour (col::raised); g.fillRoundedRectangle (juce::Rectangle<float> (0, 1, (float) w, (float) h - 2), 3); } const bool head = x.kind == 0; g.setColour (sel ? col::gold : (head ? col::text : col::dim)); g.setFont (font (14, head ? Weight::Medium : Weight::Regular)); g.drawText (x.name, head || x.kind < 3 ? 8 : 20, 0, w - 60, h, juce::Justification::centredLeft); g.setColour (col::faint); g.setFont (font (12.5f)); g.drawText (juce::String (x.count), 0, 0, w - 12, h, juce::Justification::centredRight);
}
void PresetBrowser::Presets::paintListBoxItem (int r, juce::Graphics& g, int w, int h, bool sel)
{
    if (! juce::isPositiveAndBelow (r, (int) b.shown.size())) return; const auto& e = b.p.presets.entries()[(size_t) b.shown[(size_t) r]]; if (sel) { g.setColour (col::raised); g.fillRoundedRectangle (juce::Rectangle<float> (0, 1, (float) w - 6, (float) h - 2), 3); }
    g.setColour (sel ? col::gold : col::text); g.setFont (font (15)); g.drawText (e.name, 10, 0, 240, h, juce::Justification::centredLeft); g.setColour (col::dim); g.setFont (font (13)); g.drawText (e.category, 256, 0, 190, h, juce::Justification::centredLeft); g.setColour (e.isFactory() ? col::faint : col::terra); g.drawText (e.isFactory() ? "Factory" : "User", 440, 0, 60, h, juce::Justification::centredLeft); g.setColour (e.favourite ? col::gold : col::line); if (e.favourite) g.fillEllipse (heart (w, h)); else g.drawEllipse (heart (w, h), 1.2f);
}
void PresetBrowser::Presets::listBoxItemClicked (int r, const juce::MouseEvent& e)
{
    if (! juce::isPositiveAndBelow (r, (int) b.shown.size())) return; if (e.x > b.list.getVisibleRowWidth() - 44) { const int i = b.shown[(size_t) r]; b.p.presets.setFavourite (i, ! b.p.presets.entries()[(size_t) i].favourite); b.groups.repaint(); b.list.repaintRow (r); return; } b.pick (r);
}
void PresetBrowser::paint (juce::Graphics& g)
{
    Panel::paint (g); const int x = getWidth() - 372; g.setColour (col::line); g.fillRect (262, 44, 1, getHeight() - 58); g.fillRect (x - 18, 44, 1, getHeight() - 58); g.setFont (font (13)); g.setColour (col::dim); g.drawText ("Name", x, 40, 200, 18, juce::Justification::centredLeft); g.drawText ("Category", x, 96, 200, 18, juce::Justification::centredLeft); g.setColour (bad ? col::terra : col::gold); g.setFont (font (14)); g.drawFittedText (message, x, 230, 356, 40, juce::Justification::topLeft, 2);
    g.setColour (col::dim); g.setFont (font (13)); g.drawFittedText ("Factory presets are read-only. Saving always makes a user preset.", x, getHeight() - 38, 356, 24, juce::Justification::centredLeft, 1);
}
void PresetBrowser::resized()
{
    const int h = getHeight(), x = getWidth() - 372; close.setBounds (getWidth() - 92, 5, 80, 22); search.setBounds (276, 4, 330, 25); groups.setBounds (10, 40, 244, h - 50); list.setBounds (274, 40, x - 300, h - 50); name.setBounds (x, 60, 356, 30); category.setBounds (x, 116, 356, 30); const int w = 84; int i = 0; for (auto* b : { &save, &rename, &move, &remove }) b->setBounds (x + (w + 7) * i++, 156, w, 28); import.setBounds (x, 192, 174, 28); exportOne.setBounds (x + 182, 192, 174, 28); backup.setBounds (x, 276, 174, 28); openFolder.setBounds (x + 182, 276, 174, 28);
}
}
