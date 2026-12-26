#pragma once

// Translations (docs/notes/mods.md, "Translations"): the code page of a text file and the font its characters need, as
// the folder the file is in states them. A translation, a mod or the game folder has them in translation.toml:
//     name = "Polski"
//     encoding = 1250
//     font = "SomeFont.otf"      (only for characters the game's own font lacks)
// Without the file the texts are in 1251, the Russian game's. The original took every text for the system's code page.

#include "platform/platform.h"

#include <string>
#include <string_view>

namespace translation {

struct Info {
    std::string name;            // the language, as the main menu lists it
    unsigned codePage = 1251;    // of its texts (lib/code_pages.h)
    std::string font;            // the font file for the characters the game's own font lacks, in full; empty for none
};

// `folder`'s translation.toml; a key that is not there, or not one we know (logged), as Info has it.
Info InfoOf(const std::string& folder);
// The infos of the game folder, the mod and the translation played, read again: at the start and at each switch
// (platform::SwitchMod, SwitchTranslation).
void Refresh(const std::string& gameFolder);
// The code page of the texts in the file `path`, as the game names it.
unsigned PageOf(std::string_view path);
// The code page of the texts in `place`, a layer's file or folder in full (platform::FilesByLayer).
unsigned PageOfPlace(std::string_view place);
// The font file of the translation, else the mod's, else the game folder's; empty for none.
std::string FontFile();

} // namespace translation
