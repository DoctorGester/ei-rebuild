// The menus' lists of mods and languages (mod_list.h).
#include "engine/mods/mod_list.h"

#include "engine/core/asset_text.h"

#include "engine/data/registry.h"
#include "engine/data/language.h"

#include "lib/code_pages.h"
#include "lib/text_case.h"
#include "platform/path_layers.h"
#include "platform/platform.h"

#include <algorithm>
#include <string_view>

namespace modlist {
namespace {

constexpr const char* kModsFolder = "starter\\Mods";
constexpr const char* kLanguagesFolder = "Languages";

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
// title or it cannot be played.
Entry ModEntry(const std::string& path, const std::string& name) {
    Entry entry;
    entry.title = name;
    const std::string root = platform::ModRoot(path);
    if (root.empty()) {
        entry.problem = IsZip(path) ? Problem::BadZip : Problem::NoConfig;
        return entry;
    }
    if (!platform::PathExists(root + "\\config.reg") && !platform::PathExists(root + "\\config.reg.toml")) {
        entry.problem = Problem::NoConfig;
        return entry;
    }
    FileRegistry registry;
    if (!registry.Open(root + "\\config.reg", language::InfoOf(root).codePage)) {
        entry.problem = Problem::BadConfig;
        return entry;
    }
    entry.folder = root;
    entry.setting = SettingOf(platform::FullGamePath(path));
    const std::string title = registry.GetString("MOD", "Title", "");
    if (!title.empty()) entry.title = title;
    entry.details = DetailsOf(registry);
    const int single = registry.GetInt("MOD", "Single", -1);
    const int multi = registry.GetInt("MOD", "Multi", -1);
    if (single == 1 && multi == 0) entry.kind = Entry::Kind::SinglePlayer;
    else if (single == 0 && multi == 1) entry.kind = Entry::Kind::Multiplayer;
    return entry;
}

// A folder's or a zip's name without the path and the ".zip".
std::string NameOf(const std::string& path) {
    std::string name = path.substr(path.find_last_of('\\') + 1);
    if (IsZip(name)) name.resize(name.size() - 4);
    return name;
}

// The entry for the language at `path` (a folder or a .zip: platform::LanguageRoot); false when it lacks `part`.
bool LanguageEntry(const std::string& path, const std::string& name, const char* part,
                   const std::function<bool(std::string_view)>& drawable, Entry* entry) {
    const std::string root = platform::LanguageRoot(path);
    if (root.empty() || !platform::PathExists(root + "\\" + part)) return false;
    entry->folder = root;
    entry->setting = SettingOf(platform::FullGamePath(path));
    const language::Info info = language::LanguageInfoOf(root);
    entry->title = !info.name.empty() && drawable(info.name) ? info.name : info.plainName.empty() ? name : info.plainName;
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

std::vector<Entry> Scan(const std::string& gameFolder, const std::string& current, const std::string& noMod) {
    return ScanFolder(WithoutSlash(gameFolder) + "\\" + kModsFolder, current, Entry{.title = noMod},
                      [&](const std::string& path, const std::string& name, Entry* entry) {
                          *entry = ModEntry(path, name);
                          return true;
                      });
}

std::string TitleOf(const std::string& folder) { return ModEntry(folder, NameOf(WithoutSlash(folder))).title; }

std::string DescriptionOf(const std::string& folder) {
    if (folder.empty()) return {};
    const unsigned page = language::InfoOf(folder).codePage;
    FileRegistry registry;
    if (!registry.Open(folder + "\\config.reg", page)) return {};
    std::string description = ModText(registry, "Description");
    if (std::string bytes; description.empty() && platform::ReadLayerFile(folder + "\\readme.txt", &bytes)) {
        if (bytes.starts_with("\xEF\xBB\xBF")) description = bytes.substr(3);
        else description = text::IsUtf8(bytes) ? bytes : text::FromCodePage(bytes, page);
    }
    // Line ends and tabs only: the scrolling text takes other control characters for its formats.
    std::erase_if(description, [](char c) { return static_cast<unsigned char>(c) < ' ' && c != '\n' && c != '\t'; });
    return description;
}

std::string PictureOf(const std::string& folder) {
    std::string bytes;
    if (!folder.empty()) platform::ReadLayerFile(folder + "\\mod.png", &bytes);
    return bytes;
}

std::vector<Entry> ScanLanguages(const std::string& gameFolder, const char* part, const std::string& current,
                                 const std::string& own, const std::function<bool(std::string_view)>& drawable) {
    return ScanFolder(WithoutSlash(gameFolder) + "\\" + kLanguagesFolder, current, Entry{.title = own},
                      [&](const std::string& path, const std::string& name, Entry* entry) {
                          return LanguageEntry(path, name, part, drawable, entry);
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
