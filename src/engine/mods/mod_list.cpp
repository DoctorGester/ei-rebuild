// The main menu's list of mods (mod_list.h).
#include "engine/mods/mod_list.h"

#include "engine/data/registry.h"
#include "engine/data/translation.h"

#include "lib/text_case.h"
#include "platform/path_layers.h"
#include "platform/platform.h"

#include <algorithm>
#include <string_view>

namespace modlist {
namespace {

constexpr const char* kModsFolder = "starter\\Mods";
constexpr const char* kTranslationsFolder = "starter\\Translations";

std::string WithoutSlash(std::string folder) {
    while (folder.size() > 3 && (folder.back() == '\\' || folder.back() == '/')) folder.pop_back();
    return folder;
}

bool IsZip(std::string_view name) {
    return name.size() > 4 && text::CompareIgnoringCase(name.substr(name.size() - 4), ".zip") == 0;
}

bool SameFolder(const std::string& a, const std::string& b) {
    return !a.empty() && text::CompareIgnoringCase(WithoutSlash(a), WithoutSlash(b)) == 0;
}

// [MOD] `key` without the blanks and zero bytes around it (some mods' empty values are one zero byte).
std::string ModText(FileRegistry& registry, const char* key) {
    constexpr std::string_view kBlank("\0 \t\r\n", 5);
    const std::string text = registry.GetString("MOD", key, "");
    const std::size_t first = text.find_first_not_of(kBlank);
    if (first == std::string::npos) return {};
    return text.substr(first, text.find_last_not_of(kBlank) + 1 - first);
}

// Entry::details of a mod's config.reg.
std::string DetailsOf(FileRegistry& registry) {
    std::string version = ModText(registry, "Version");
    if (!version.empty() && version[0] >= '0' && version[0] <= '9') version.insert(0, "v. ");
    std::string details;
    for (const std::string& part : {version, ModText(registry, "Author"), ModText(registry, "Date_DMY")}) {
        if (part.empty()) continue;
        if (!details.empty()) details += " | ";
        details += part;
    }
    return details;
}

// The entry for the mod at `path` (a folder or a .zip: platform::ModRoot), titled `name` when its config.reg has no
// title (with `texts`' kind of game after it); false when it has no config.reg.
bool ModEntry(const std::string& path, const std::string& name, const Texts& texts, Entry* entry) {
    const std::string root = platform::ModRoot(path);
    FileRegistry registry;
    if (root.empty() || !registry.Open(root + "\\config.reg", translation::InfoOf(root).codePage)) return false;
    entry->folder = root;
    entry->setting = SettingOf(platform::FullGamePath(path));
    entry->title = name;
    const std::string title = registry.GetString("MOD", "Title", "");
    if (!title.empty()) entry->title = title;
    entry->details = DetailsOf(registry);
    const int single = registry.GetInt("MOD", "Single", -1);
    const int multi = registry.GetInt("MOD", "Multi", -1);
    if (single == 1 && multi == 0) entry->title += " " + texts.singlePlayer;
    else if (single == 0 && multi == 1) entry->title += " " + texts.multiplayer;
    return true;
}


// The entry for the translation at `path` (a folder or a .zip: platform::TranslationRoot); false when it has no
// translation.toml.
bool TranslationEntry(const std::string& path, const std::string& name, const std::function<bool(std::string_view)>& drawable,
                      Entry* entry) {
    const std::string root = platform::TranslationRoot(path);
    std::string bytes;
    if (root.empty() || !platform::ReadLayerFile(root + "\\" + platform::kTranslationFile, &bytes)) return false;
    entry->folder = root;
    entry->setting = SettingOf(platform::FullGamePath(path));
    const std::string title = translation::InfoOf(root).name;
    entry->title = !title.empty() && drawable(title) ? title : name;
    return true;
}

// `first`, then the entries `make(path, name, &entry)` has for the folders and .zip files of the game folder's `folder`,
// by name, and the one for `current` when it is not among them.
std::vector<Entry> ScanFolder(const std::string& folder, const std::string& current, Entry first,
                              const std::function<bool(const std::string&, const std::string&, Entry*)>& make) {
    std::vector<Entry> entries{std::move(first)};
    std::vector<platform::FolderEntry> all;
    for (platform::FolderEntry& found : platform::FolderEntries(folder + "\\*"))
        if (found.folder ? !found.IsDots() : IsZip(found.name)) all.push_back(std::move(found));
    std::sort(all.begin(), all.end(), [](const platform::FolderEntry& a, const platform::FolderEntry& b) {
        return text::CompareIgnoringCase(a.name, b.name) < 0;
    });
    for (const platform::FolderEntry& found : all) {
        Entry entry;
        if (make(found.path, found.folder ? found.name : found.Title(), &entry)) entries.push_back(std::move(entry));
    }
    if (!current.empty() && IndexOf(entries, current) == 0) {
        const std::string played = WithoutSlash(current);
        const std::string name = played.substr(played.find_last_of('\\') + 1);
        Entry entry;
        if (!make(played, name, &entry)) {
            entry.folder = platform::FullGamePath(played);
            entry.setting = SettingOf(entry.folder);
            entry.title = name;
        }
        entries.push_back(std::move(entry));
    }
    return entries;
}

} // namespace

std::vector<Entry> Scan(const std::string& gameFolder, const std::string& current, const Texts& texts) {
    return ScanFolder(WithoutSlash(gameFolder) + "\\" + kModsFolder, current, Entry{texts.noMod, {}, {}, {}},
                      [&](const std::string& path, const std::string& name, Entry* entry) { return ModEntry(path, name, texts, entry); });
}

std::vector<Entry> ScanTranslations(const std::string& gameFolder, const std::string& current, const std::string& own,
                                    const std::function<bool(std::string_view)>& drawable) {
    return ScanFolder(WithoutSlash(gameFolder) + "\\" + kTranslationsFolder, current, Entry{own, {}, {}, {}},
                      [&](const std::string& path, const std::string& name, Entry* entry) {
                          return TranslationEntry(path, name, drawable, entry);
                      });
}

int IndexOf(const std::vector<Entry>& entries, const std::string& current) {
    for (std::size_t i = 1; i < entries.size(); ++i)
        if (SameFolder(entries[i].folder, current)) return static_cast<int>(i);
    return 0;
}

std::string SettingOf(const std::string& folder) {
    const std::string program = platform::ProgramPath();
    const std::string exeFolder = platform::FullGamePath(program.substr(0, program.find_last_of("\\/")));
    std::string_view rest;
    if (!exeFolder.empty() && platform::PathBelow(folder, exeFolder, &rest) && !rest.empty()) return std::string(rest);
    return folder;
}

} // namespace modlist
