#pragma once

// The main menu's list of mods (docs/notes/mods.md, "The menu's list"): the folders and .zip files of the game folder's
// starter\Mods that hold a config.reg (platform::ModRoot), by their [MOD] Title, and the entry for the game without a
// mod.

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace modlist {

struct Entry {
    std::string title;     // the shown text (UTF-8)
    std::string details;   // config.reg's version, author and date ("v. 1.0.2 | Matilda | 27.01.2006"), those it has
    std::string folder;    // the mod's folder in full (platform::ModRoot: in a zip for one), empty for the game without a mod
    std::string setting;   // [game] Mod (or Language, Voices) for it (as app::UseFolders reads it), empty for none
};

// The list's own texts (UTF-8), in the game's language (the menu picks them: GameTextsInRussian).
struct Texts {
    std::string noMod;          // the entry for the game without a mod
    std::string singlePlayer;   // after the title of a mod for single player games only, with a space before it
    std::string multiplayer;    // after the title of a mod for multiplayer games only
};

// The entries, `texts.noMod` first, then every mod by its folder's or zip's name. A mod whose config.reg says it is for
// one kind of game only (Single or Multi present and 0 for the other) has `texts.singlePlayer` or `texts.multiplayer`
// after its title. The mod being played (`current`: platform::ModFolder, empty for none) is among them, as a folder
// outside starter\Mods too: its title is the folder's name then.
std::vector<Entry> Scan(const std::string& gameFolder, const std::string& current, const Texts& texts);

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
