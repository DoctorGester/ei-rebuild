#pragma once

// Languages (docs/notes/mods.md, "Languages"): the code page of a text file and the font its characters need, as the
// folder the file is in states them. A language's folder, a mod or the game folder has them in language.toml:
//     name = "Polski"
//     encoding = 1250
//     font = "SomeFont.otf"      (only for characters the game's own font lacks)
// Without the file a language's folder named by its three-letter code (Languages\POL, a mod's lang-packs\pol) is that
// language; every other text is in 1251, the Russian game's. The original took every text for the system's code page.

#include "platform/platform.h"

#include <string>
#include <string_view>

namespace language {

struct Info {
    std::string name;            // the language, as the main menu lists it
    std::string plainName;       // in ASCII, listed where no font has the name's characters; empty for none
    unsigned codePage = 1251;    // of its texts (lib/code_pages.h)
    std::string font;            // the font file for the characters the game's own font lacks, in full; empty for none
};

// What the language.toml of a mod or the game folder says; a key that is not there, or not one we know (logged), as Info
// has it.
Info InfoOf(const std::string& folder);
// The same for a language's folder (platform::LanguageRoot), its three-letter name telling what the file does not.
Info LanguageInfoOf(const std::string& folder);
// The infos of the game folder, the mod, the language played and the mod's pack for it, read again: at the start and
// at each switch (platform::SwitchMod, SwitchLanguage).
void Refresh(const std::string& gameFolder);
// The code page of the texts in the file `path`, as the game names it.
unsigned PageOf(std::string_view path);
// The code page of the texts in `place`, a layer's file or folder in full (platform::FilesByLayer).
unsigned PageOfPlace(std::string_view place);
// The bytes of the font for the characters the game's own lacks, and its number in a collection (.ttc): the language's,
// its pack's in the mod, else the mod's, else the game folder's; without one, when the texts of any of them are Korean
// or Chinese, one of the system's (platform::SystemFonts). No bytes for none.
struct Font {
    std::string bytes;
    int index = 0;
};
Font SecondFont();

} // namespace language
