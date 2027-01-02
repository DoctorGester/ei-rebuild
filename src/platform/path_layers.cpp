// The layered path map (path_layers.h; docs/notes/mods.md) and what stands over the game
// folder: the mod and the languages (platform.h, SwitchMod, SwitchLanguage, SwitchVoices).
#include "platform/path_layers.h"

#include "lib/text_case.h"
#include "platform/zip_folders.h"

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <system_error>

namespace platform {

namespace {

namespace fs = std::filesystem;

// A zip's files and folders too (zip_folders.h).
bool Exists(const std::string& path) {
    ZipPlace place;
    if (InZip(path, &place)) return place.found;
    std::error_code error;
    return fs::exists(NativePath(path), error);
}

bool IsFolderPath(const std::string& path) {
    ZipPlace place;
    if (InZip(path, &place)) return place.folder;
    std::error_code error;
    return fs::is_directory(NativePath(path), error);
}

std::string Joined(std::string_view folder, std::string_view relative) {
    std::string path(folder);
    if (relative.empty()) return path;
    if (path.empty()) return std::string(relative);
    if (path.back() != '\\') path += '\\';
    path += relative;
    return path;
}

// The folders of `file` made (below the first that exists).
void MakeFoldersOf(const std::string& file) {
    const std::size_t cut = file.find_last_of('\\');
    if (cut == std::string::npos || cut == 0) return;
    std::error_code error;
    fs::create_directories(NativePath(file.substr(0, cut)), error);
}

// Whether `relative` is `folder` or below it ("saves", "saves\save1").
bool InFolder(std::string_view relative, std::string_view folder) {
    return relative.size() >= folder.size() &&
           text::CompareIgnoringCase(relative.data(), folder.data(), folder.size(), false) == 0 &&
           (relative.size() == folder.size() || relative[folder.size()] == '\\');
}

constexpr std::string_view kSaves = "saves";
constexpr std::string_view kHeroes = "mp";   // the multiplayer heroes' folder: a mod's own, below its saves

std::atomic<const Overlays*> g_overlays{nullptr};

} // namespace

std::string FullGamePath(std::string_view path) {
    std::string text(path);
    std::replace(text.begin(), text.end(), '/', '\\');
    if (text.empty()) return {};
    std::string root;   // the part ".." never removes: "C:\", "\\" (a share's start) or "\"
    std::size_t at = 0;
    if (text.size() >= 2 && text[1] == ':') {
        if (text.size() < 3 || text[2] != '\\') return {};
        root = text.substr(0, 3);
        at = 3;
    } else if (text.starts_with("\\\\")) {
        root = "\\\\";
        at = 2;
    } else if (text[0] == '\\') {
        // The current drive's root on Windows, the system's root elsewhere.
        const std::string current = CurrentFolder();
        root = current.size() >= 2 && current[1] == ':' ? current.substr(0, 2) + "\\" : "\\";
        at = 1;
    } else {
        const std::string current = CurrentFolder();
        if (current.empty()) return {};
        return FullGamePath(Joined(current, text));
    }
    std::vector<std::string_view> parts;
    const std::string_view rest = std::string_view(text).substr(at);
    for (std::size_t start = 0; start <= rest.size();) {
        const std::size_t end = std::min(rest.find('\\', start), rest.size());
        const std::string_view part = rest.substr(start, end - start);
        if (part == "..") {
            if (!parts.empty()) parts.pop_back();
        } else if (!part.empty() && part != ".") {
            parts.push_back(part);
        }
        start = end + 1;
    }
    std::string full = root;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i) full += '\\';
        full += parts[i];
    }
    return full;
}

bool PathBelow(std::string_view full, std::string_view folder, std::string_view* rest) {
    std::size_t n = folder.size();
    if (n == 0 || full.size() < n || text::CompareIgnoringCase(full.data(), folder.data(), n, false) != 0) return false;
    if (folder.back() != '\\') {
        if (full.size() > n && full[n] != '\\') return false;
        if (full.size() > n) ++n;
    }
    *rest = full.substr(n);
    return true;
}

std::string PathLayer::Place(std::string_view relative) const { return place ? place(relative) : Joined(folder, relative); }

std::string Replacement::Of(std::string path) const {
    std::string_view rest;
    const std::string full = FullGamePath(path);
    if (!PathBelow(full, folder, &rest)) return path;
    std::string name(rest);
    text::LowerInPlace(name.data(), name.size());
    return files.contains(name) ? Joined(with, rest) : path;
}

bool PathLayers::Relative(const std::string& full, std::string* relative) const {
    std::string_view rest;
    if (!saves.empty() && PathBelow(full, saves, &rest)) return false;
    if (writesToTop && !layers.empty() && PathBelow(full, layers.front().folder, &rest)) return false;
    for (const std::string& base : bases) {
        if (PathBelow(full, base, &rest)) {
            *relative = rest;
            return true;
        }
    }
    return false;
}

std::string PathLayers::Find(std::string_view relative, std::size_t from, std::size_t* found) const {
    for (std::size_t i = from; i < layers.size(); ++i) {
        const PathLayer& layer = layers[i];
        std::string path = layer.Place(relative);
        if (path.empty()) continue;
        if (Exists(path) || (layer.owns && layer.owns(relative))) {
            if (found) *found = i;
            return path;
        }
    }
    if (found) *found = layers.size();
    return {};
}

std::string PathLayers::Map(std::string_view path, PathUse use, Placed* placed) const {
    std::string place = Place(path, use, placed);
    if (use != PathUse::Read || replacement.files.empty()) return place;
    return replacement.Of(std::move(place));
}

std::string PathLayers::Place(std::string_view path, PathUse use, Placed* placed) const {
    if (placed) *placed = Placed::Kept;
    const std::string full = FullGamePath(path);
    std::string relative;
    if (full.empty() || !Relative(full, &relative)) return std::string(path);
    const bool inSaves = !saves.empty() && InFolder(relative, kSaves);
    if (inSaves || (!saves.empty() && InFolder(relative, kHeroes))) {
        if (placed) *placed = Placed::Saves;
        if (use != PathUse::Read && !Exists(saves)) {
            std::error_code error;
            fs::create_directories(NativePath(saves), error);
        }
        // mp\ is saves\<mod>\mp\, beside the saves: a hero keeps the items of the mod it was made under.
        if (!inSaves) return Joined(saves, std::string(kHeroes) + relative.substr(kHeroes.size()));
        return Joined(saves, std::string_view(relative).substr(std::min(relative.size(), kSaves.size() + 1)));
    }
    // A read, or the game's write: the top layer that has the file.
    if (use == PathUse::Read || !writesToTop || layers.empty()) {
        std::size_t at = 0;
        std::string found = relative.empty() ? std::string() : Find(relative, 0, &at);
        if (found.empty()) return std::string(path);
        if (placed) *placed = Placed::Layer;
        if (use != PathUse::Read && layers[at].readOnly && at > 0) {
            // A zip's file is written above it, starting from its bytes for an Update.
            const std::string target = layers[at - 1].Place(relative);
            if (target.empty()) return found;
            MakeFoldersOf(target);
            if (use == PathUse::Update && !Exists(target)) CopySystemFile(found, target, false);
            return target;
        }
        return found;
    }
    // The game folder's own write (a search's "..": the empty folder removed) is the top layer's folder.
    std::string target = layers.front().Place(relative);
    if (target.empty()) return std::string(path);
    if (placed) *placed = Placed::Layer;
    if (relative.empty()) return target;
    MakeFoldersOf(target);
    if (use == PathUse::Update && !Exists(target)) {
        std::string from = Find(relative, 1);
        if (from.empty()) from = path;
        if (Exists(from) && (!copiesUp || copiesUp(relative, from))) CopySystemFile(from, target, false);
    }
    return target;
}

std::vector<FolderSearch> PathLayers::Searches(std::string_view pattern) const {
    const std::size_t slash = pattern.find_last_of("\\/");
    const std::string_view folder = slash == std::string_view::npos ? std::string_view(".") : pattern.substr(0, slash);
    const std::string_view mask = slash == std::string_view::npos ? pattern : pattern.substr(slash + 1);
    const std::string full = FullGamePath(folder);
    std::string relative;
    if (full.empty() || !Relative(full, &relative) ||
        (!saves.empty() && (InFolder(relative, kSaves) || InFolder(relative, kHeroes))))
        return {{Map(pattern, PathUse::Read), {}}};
    std::vector<FolderSearch> searches;
    const std::string relativePattern = Joined(relative, mask);
    for (const PathLayer& layer : layers) {
        const std::string place = layer.Place(relative);
        if (place.empty()) continue;
        if (layer.owns && layer.owns(relativePattern)) {
            searches.push_back({Joined(place, mask), {}});
            return searches;
        }
        if (!IsFolderPath(place)) continue;
        searches.push_back({Joined(place, mask), [layer, relative](std::string_view name) {
                                return !layer.Place(Joined(relative, name)).empty();
                            }});
    }
    searches.push_back({std::string(pattern), {}});
    return searches;
}

// ---- The mod and the languages -------------------------------------------------------------------------------------

namespace {

bool HasExtension(std::string_view name, std::string_view extension) {
    return name.size() > extension.size() &&
           text::CompareIgnoringCase(name.substr(name.size() - extension.size()), extension) == 0;
}

// The layer of `folder`, a mod's or a language's: the files of its folders, not its root's (config.reg, its readme,
// Rebirth's plugin); with `archives` its .res files too.
PathLayer FoldersLayer(const std::string& folder, bool archives) {
    PathLayer layer;
    layer.folder = folder;
    layer.readOnly = InZip(folder);
    layer.place = [folder, archives](std::string_view relative) -> std::string {
        if (relative.empty()) return folder;
        const std::string path = Joined(folder, relative);
        if (!archives && HasExtension(relative, ".res")) return {};
        if (relative.find('\\') == std::string_view::npos && !IsFolderPath(path)) return {};
        return path;
    };
    return layer;
}

// The folders of loose files that go with a language's archives ("Res\texts" for its Res\texts.res).
std::vector<std::string> ArchiveFolders(const std::string& language) {
    std::vector<std::string> folders;
    for (const std::string_view folder : {"Res", "Maps"}) {
        const std::string pattern = Joined(Joined(language, folder), "*");
        for (const FolderEntry& entry : SearchFolder(pattern, pattern))
            if (!entry.folder && (HasExtension(entry.name, ".res") || HasExtension(entry.name, ".mq")))
                folders.push_back(Joined(folder, entry.Title()));
    }
    return folders;
}

// The layer of a language's texts or voices, `folder` its Text or Sound.
PathLayer LanguageLayer(const std::string& folder) {
    PathLayer layer = FoldersLayer(folder, true);
    layer.owns = [folders = ArchiveFolders(folder)](std::string_view relative) {
        return std::any_of(folders.begin(), folders.end(), [&](const std::string& each) { return InFolder(relative, each); });
    };
    return layer;
}

// The mod's folder of language packs, each named as the language's folder is (pol, kor ...).
constexpr std::string_view kModLanguages = "lang-packs";

// The pack of `mod` for the language in `language`; empty for none.
std::string ModLanguage(const std::string& mod, const std::string& language) {
    if (mod.empty() || language.empty()) return {};
    std::string name = language.substr(language.find_last_of('\\') + 1);
    if (HasExtension(name, ".zip")) name.resize(name.size() - 4);
    std::string folder = Joined(Joined(mod, kModLanguages), name);
    return IsFolderPath(folder) ? folder : std::string();
}

// What a pack may have another of, each by its lower-case path below the pack: the texts and the quests. Not the
// databases, the maps and the settings: the games of a session must have the same, and a pack is no part of the mod's
// content hash (engine/mods/mod_hash.h).
std::set<std::string> TranslatedFiles(const std::string& pack) {
    std::set<std::string> files;
    for (const std::string_view mask : {"res\\texts*.res", "maps\\*.mq"}) {
        const std::string pattern = Joined(pack, mask);
        for (const FolderEntry& entry : SearchFolder(pattern, pattern)) {
            if (entry.folder) continue;
            std::string name(mask.substr(0, mask.find('\\') + 1));
            name += entry.name;
            text::LowerInPlace(name.data(), name.size());
            files.insert(std::move(name));
        }
    }
    return files;
}

// What stands over the game folder, each folder in full or empty.
struct Chosen {
    std::string mod, language, voices;
};
Chosen CurrentChoice() { return {ModFolder(), LanguageFolder(), VoicesFolder()}; }

// `chosen` over `game` from now on. The overlays so far are never deleted: other threads may still map a path through
// them.
void Overlay(const std::string& game, const Chosen& chosen) {
    const std::string& mod = chosen.mod;
    if (game.empty() || (mod.empty() && chosen.language.empty() && chosen.voices.empty())) {
        g_overlays.store(nullptr, std::memory_order_release);
        return;
    }
    auto* made = new Overlays;
    made->mod = mod;
    made->language = chosen.language;
    made->voices = chosen.voices;
    made->map.bases = {game};
    if (!mod.empty()) {
        made->modName = mod.substr(mod.find_last_of('\\') + 1);
        if (InZip(mod) && HasExtension(made->modName, ".zip"))
            made->modName.resize(made->modName.size() - 4);   // the zip itself is the mod's folder
        made->map.saves = Joined(Joined(game, kSaves), made->modName);
        made->layers.push_back(FoldersLayer(mod, false));
        if (InZip(mod)) {
            // A zip is read only: what the game writes for it (config\tutorial.ini, addrbook.ini) is kept in the mod's
            // saves folder, standing over the zip.
            PathLayer written;
            written.folder = Joined(made->map.saves, "files");
            made->map.layers.push_back(written);
        }
        made->modLanguage = ModLanguage(mod, chosen.language);
        if (!made->modLanguage.empty())
            made->map.replacement = {mod, made->modLanguage, TranslatedFiles(made->modLanguage)};
    }
    if (!chosen.voices.empty()) made->layers.push_back(LanguageLayer(Joined(chosen.voices, kLanguageSound)));
    if (!chosen.language.empty()) made->layers.push_back(LanguageLayer(Joined(chosen.language, kLanguageText)));
    made->map.layers.insert(made->map.layers.end(), made->layers.begin(), made->layers.end());
    g_overlays.store(made, std::memory_order_release);
}

// The folder in full whose files `path` (a folder or a zip) holds: itself, or its one entry when that is a folder and
// only it has one of `marks` (a file or a folder); empty when `path` is neither.
std::string RootWith(std::string_view path, std::initializer_list<std::string_view> marks) {
    const auto marked = [&](const std::string& folder) {
        return std::any_of(marks.begin(), marks.end(), [&](std::string_view mark) { return Exists(Joined(folder, mark)); });
    };
    const std::string named = FullGamePath(path);
    const std::string full = named.empty() ? named : FullGamePath(SystemPath(named, PathUse::Read));
    if (full.empty() || !IsFolderPath(full)) return {};
    if (marked(full)) return full;
    const std::string pattern = Joined(full, "*");
    std::vector<FolderEntry> entries;
    for (FolderEntry& entry : SearchFolder(pattern, pattern))
        if (!entry.IsDots()) entries.push_back(std::move(entry));
    if (entries.size() == 1 && entries[0].folder && marked(entries[0].path)) return entries[0].path;
    return full;
}

} // namespace

const Overlays* CurrentOverlays() { return g_overlays.load(std::memory_order_acquire); }

bool SwitchMod(std::string_view gameFolder, std::string_view modFolder) {
    const std::string folder = ModRoot(modFolder);
    Chosen chosen = CurrentChoice();
    chosen.mod = folder;
    Overlay(FullGamePath(gameFolder), chosen);
    return modFolder.empty() || !folder.empty();
}

namespace {

// `named`'s root when it holds the folder `part` (Text or Sound), else empty.
std::string LanguageWith(std::string_view named, const char* part) {
    const std::string root = LanguageRoot(named);
    return root.empty() || !IsFolderPath(Joined(root, part)) ? std::string() : root;
}

} // namespace

bool SwitchLanguage(std::string_view gameFolder, std::string_view folder) {
    Chosen chosen = CurrentChoice();
    chosen.language = LanguageWith(folder, kLanguageText);
    Overlay(FullGamePath(gameFolder), chosen);
    return folder.empty() || !chosen.language.empty();
}

bool SwitchVoices(std::string_view gameFolder, std::string_view folder) {
    Chosen chosen = CurrentChoice();
    chosen.voices = LanguageWith(folder, kLanguageSound);
    Overlay(FullGamePath(gameFolder), chosen);
    return folder.empty() || !chosen.voices.empty();
}

std::string ModFolder() {
    const Overlays* overlays = CurrentOverlays();
    return overlays ? overlays->mod : std::string();
}

std::string ModName() {
    const Overlays* overlays = CurrentOverlays();
    return overlays ? overlays->modName : std::string();
}

std::string LanguageFolder() {
    const Overlays* overlays = CurrentOverlays();
    return overlays ? overlays->language : std::string();
}

std::string ModLanguageFolder() {
    const Overlays* overlays = CurrentOverlays();
    return overlays ? overlays->modLanguage : std::string();
}

std::string VoicesFolder() {
    const Overlays* overlays = CurrentOverlays();
    return overlays ? overlays->voices : std::string();
}

FileOrigin OriginOfPlace(std::string_view place) {
    const Overlays* overlays = CurrentOverlays();
    std::string_view rest;
    if (overlays && PathBelow(place, overlays->modLanguage, &rest)) return FileOrigin::ModLanguage;
    if (overlays && PathBelow(place, overlays->mod, &rest)) return FileOrigin::Mod;
    if (overlays && PathBelow(place, overlays->language, &rest)) return FileOrigin::Language;
    return FileOrigin::Game;
}

FileOrigin OriginOf(std::string_view path) { return OriginOfPlace(FullGamePath(SystemPath(path, PathUse::Read))); }

std::string ModRoot(std::string_view path) { return RootWith(path, {"config.reg"}); }

std::string LanguageRoot(std::string_view path) { return RootWith(path, {kLanguageText, kLanguageSound, kLanguageFile}); }

} // namespace platform
