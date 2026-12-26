#pragma once

// The mods and the languages the menus list (docs/notes/mods.md, "The mod window", "Languages"): the folders and .zip
// files of the game folder's starter\Mods, by their config.reg's [MOD] Title, and of its Languages\.

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace modlist {

// Why a folder or .zip of starter\Mods cannot be played.
enum class Problem {
    None,
    NoConfig,       // no config.reg in it or in its one folder (platform::ModRoot)
    BadConfig,      // a config.reg with errors
    BadZip,         // a .zip that does not open
};

struct Entry {
    std::string title;     // the shown text (UTF-8)
    std::string details;   // config.reg's version, author and date ("v. 1.0.2 | Matilda | 27.01.2006"), those it has
    std::string folder;    // the mod's folder in full (platform::ModRoot: in a zip for one), empty for the game without a mod
    std::string setting;   // [game] Mod (or Language, Voices) for it (as app::UseFolders reads it), empty for none
    Problem problem = Problem::None;
    // The games a mod says it is for (its config.reg's Single and Multi: 1 for the one and 0 for the other).
    enum class Kind { Any, SinglePlayer, Multiplayer } kind = Kind::Any;
};

// The mods, `noMod` (the game without one) first, then by their folder's or zip's name; one that cannot be played with
// its problem, titled by that name. The mod being played (`current`: platform::ModFolder, empty for none) is among them,
// as a folder outside starter\Mods too.
std::vector<Entry> Scan(const std::string& gameFolder, const std::string& current, const std::string& noMod);
// The title of the mod in `folder` (platform::ModFolder).
std::string TitleOf(const std::string& folder);
// What the mod in `folder` says of itself, in UTF-8: its config.reg's [MOD] Description, else its readme.txt (in the
// mod's code page, or UTF-8); empty for nothing.
std::string DescriptionOf(const std::string& folder);
// The bytes of the mod's picture, mod.png in `folder`; empty for none.
std::string PictureOf(const std::string& folder);

// The languages with a folder `part` (platform::kLanguageText or kLanguageSound), the folders and .zip files of the game
// folder's Languages\, by their folder's or zip's name after the entry `own` for the game's own; the one played
// (`current`: platform::LanguageFolder or VoicesFolder) among them, as Scan's. The title is the language's name when
// `drawable` says its characters can be drawn (a font for them comes with the language, once it is played), else its
// plain name or the folder's name.
std::vector<Entry> ScanLanguages(const std::string& gameFolder, const char* part, const std::string& current,
                                 const std::string& own, const std::function<bool(std::string_view)>& drawable);

// The entry of `entries` for the mod or language played now (`current` as Scan's); 0 for none or a folder not in the list.
int IndexOf(const std::vector<Entry>& entries, const std::string& current);

// The settings' [game] Mod of `folder` (in full): relative to the exe's folder when it is below it, else in full.
std::string SettingOf(const std::string& folder);

} // namespace modlist
