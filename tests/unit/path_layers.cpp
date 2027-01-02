// The layered path map (src/platform/path_layers.h; docs/notes/mods.md) on a game folder and a mod folder of its own
// in the temporary folder: full paths, the mod's files read and written in place of the game's (not its root's files
// or archives), its saves apart, a folder search merged; the same for a mod shipped as a zip (zip_folders.h), read
// in place. ei_unit_check (unit_check.cpp) and the POSIX port check run it; it sets the program's mod, so it runs last.
#include "../../src/engine/mods/mod_hash.h"
#include "../../src/platform/path_layers.h"
#include "../../src/platform/platform.h"
#include "miniz/miniz.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;

int failures = 0;

void Expect(const char* what, const std::string& got, const std::string& want) {
    if (got == want) return;
    ++failures;
    std::printf("ei_unit_check: path layers: %s gave '%s', wanted '%s'\n", what, got.c_str(), want.c_str());
}

void Write(const fs::path& file, const char* text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

// A path in the game's form.
std::string Game(const fs::path& path) {
    std::string text = path.string();
    std::replace(text.begin(), text.end(), '/', '\\');
    return text;
}

// The zip `file` made of `entries` (name, bytes; a name ending in '/' a folder): deflated, a .res stored.
void WriteZip(const fs::path& file, const std::vector<std::pair<std::string, std::string>>& entries) {
    mz_zip_archive zip{};
    mz_zip_writer_init_heap(&zip, 0, 0);
    for (const auto& [name, bytes] : entries) {
        const bool stored = name.ends_with(".res") || name.ends_with("/");
        mz_zip_writer_add_mem(&zip, name.c_str(), bytes.data(), bytes.size(),
                              stored ? MZ_NO_COMPRESSION : MZ_DEFAULT_COMPRESSION);
    }
    void* made = nullptr;
    size_t size = 0;
    mz_zip_writer_finalize_heap_archive(&zip, &made, &size);
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary).write(static_cast<const char*>(made), static_cast<std::streamsize>(size));
    mz_zip_writer_end(&zip);
}

// A mod shipped as a zip (zip_folders.h) over the game folder `game` (`g` in the game's form): one of its mod folder
// (a top folder holding config.reg) and one with its files at its root.
void ZipChecks(const fs::path& game, const std::string& g) {
    const std::string zip = g + "\\starter\\Mods\\Astral.zip", folder = zip + "\\Astral";
    WriteZip(game / "starter" / "Mods" / "Astral.zip",
             {{"Astral/", ""}, {"Astral/config.reg", "zip"}, {"Astral/Config/ai.reg", "zip mod"},
              {"Astral/Res/texts.res", "zip archive"}, {"Astral/Maps/zone2.mob", "zip map"},
              {"Astral/Maps/bz9.mob", "z"}, {"Astral/Maps/Sub/note.txt", "a note"}, {"Astral/readme.txt", "zip"}});
    if (!platform::SwitchMod(g, zip)) {
        ++failures;
        std::printf("ei_unit_check: path layers: SwitchMod refused %s\n", zip.c_str());
        return;
    }
    Expect("the zip mod's folder", platform::ModFolder(), folder);
    Expect("the zip mod's name", platform::ModName(), "Astral");
    Expect("the zip's file", platform::SystemPath(".\\config\\ai.reg", platform::PathUse::Read), folder + "\\config\\ai.reg");
    Expect("a file the zip lacks", platform::SystemPath(".\\config\\keyboard.ini", platform::PathUse::Read),
           ".\\config\\keyboard.ini");
    Expect("a zip's archive", platform::SystemPath(".\\res\\texts.res", platform::PathUse::Read), ".\\res\\texts.res");
    Expect("a zip's root file", platform::SystemPath(".\\readme.txt", platform::PathUse::Read), ".\\readme.txt");
    Expect("a zip mod's save", platform::SystemPath(".\\saves\\current\\info.sav", platform::PathUse::Write),
           g + "\\saves\\Astral\\current\\info.sav");
    std::string bytes;
    Expect("the zip's file read whole", platform::ReadWholeFile(".\\config\\ai.reg", &bytes) ? bytes : "(failed)", "zip mod");
    Expect("the zip's archive read whole",
           platform::ReadWholeFile(folder + "\\RES\\Texts.res", &bytes) ? bytes : "(failed)", "zip archive");
    platform::File file;
    char text[8] = {};
    std::string got = "(no open)";
    if (file.Open(".\\maps\\zone2.mob", platform::FileMode::Read)) {
        got = std::to_string(file.Size()) + " " + std::to_string(file.Seek(4, platform::SeekFrom::Begin));
        got += " " + std::to_string(file.Read(text, sizeof(text))) + " " + text;
        got += file.ReadAt(0, text, 3) ? " " + std::string(text, 3) : " (no read)";
        got += file.ReadAt(5, text, 3) ? " (read past the end)" : "";
    }
    Expect("the zip's file", got, "7 4 3 map zip");
    platform::MappedFile mapped;
    Expect("the zip's file mapped",
           mapped.Open(".\\maps\\bz9.mob") ? std::string(static_cast<const char*>(mapped.Data()), mapped.Size()) : "(no)",
           "z");
    Expect("a zip's file", platform::IsFile(".\\maps\\Sub\\NOTE.txt") ? "yes" : "no", "yes");
    Expect("a zip's folder", platform::PathExists(".\\maps\\sub") && !platform::IsFile(".\\maps\\sub") ? "yes" : "no", "yes");
    std::string names;
    for (const platform::FolderEntry& entry : platform::FolderEntries(".\\maps\\*.mob")) {
        if (entry.IsDots()) continue;
        names += entry.name + (entry.path == g + "\\maps\\" + entry.name ? "" : "(" + entry.path + ")") + " ";
        if (entry.name == "zone2.mob" && entry.size != 7) names += "(not the zip's) ";
    }
    Expect("the search merged with the zip's", names, "bz9.mob zone1.mob zone2.mob ");
    names.clear();
    const std::vector<platform::FolderLayer> layers = platform::FilesByLayer(".\\maps");
    for (const platform::LayerFile& each : layers.front().files) names += each.name + " ";
    Expect("the zip's files by layer", names, "bz9.mob Sub\\note.txt zone2.mob ");

    const std::string flat = g + "\\starter\\Mods\\Flat.zip";
    WriteZip(game / "starter" / "Mods" / "Flat.zip", {{"config.reg", "flat"}, {"Config/ai.reg", "flat mod"}});
    Expect("a switch to a zip of files", platform::SwitchMod(g, flat) ? "yes" : "no", "yes");
    Expect("its folder", platform::ModFolder(), flat);
    Expect("its name", platform::ModName(), "Flat");
    Expect("its file", platform::ReadWholeFile(".\\config\\ai.reg", &bytes) ? bytes : "(failed)", "flat mod");
    Expect("a zip's root", platform::ModRoot(flat), flat);
    Expect("a folder mod's root", platform::ModRoot(g + "\\starter\\Mods\\Astral"), g + "\\starter\\Mods\\Astral");
    Expect("no zip", platform::ModRoot(g + "\\starter\\Mods\\None.zip"), "");

    // The zip is read only: a write of its file goes to saves\<mod>\files\, an Update starting from the zip's bytes, and
    // the mod played again (a restart) reads the written copy.
    platform::SwitchMod(g, zip);
    platform::File written;
    Expect("a write over the zip", written.Open(".\\config\\ai.reg", platform::FileMode::Create) ? "opened" : "refused", "opened");
    written.Write("new", 3);
    written.Close();
    Expect("an update over the zip",
           written.Open(".\\maps\\zone2.mob", platform::FileMode::WriteExisting) ? "opened" : "refused", "opened");
    written.Write("X", 1);
    written.Close();
    Expect("the written file is in the files folder",
           fs::exists(game / "saves" / "Astral" / "files" / "config" / "ai.reg") ? "yes" : "no", "yes");
    platform::SwitchMod(g, zip);
    Expect("the written file read", platform::ReadWholeFile(".\\config\\ai.reg", &bytes) ? bytes : "(failed)", "new");
    Expect("the updated file read", platform::ReadWholeFile(".\\maps\\zone2.mob", &bytes) ? bytes : "(failed)", "Xip map");
    Expect("the written file's path", platform::SystemPath(".\\config\\ai.reg", platform::PathUse::Read),
           g + "\\saves\\Astral\\files\\config\\ai.reg");
    Expect("a file the zip lacks is written in the game folder",
           platform::SystemPath(".\\config\\keyboard.ini", platform::PathUse::Write), ".\\config\\keyboard.ini");
}

std::string Read(const char* path) {
    std::string bytes;
    return platform::ReadWholeFile(path, &bytes) ? bytes : "(failed)";
}

std::string OriginName(std::string_view path) {
    switch (platform::OriginOf(path)) {
    case platform::FileOrigin::Mod: return "mod";
    case platform::FileOrigin::Language: return "language";
    case platform::FileOrigin::ModLanguage: return "pack";
    default: return "game";
    }
}

// The languages of the texts and of the voices (SwitchLanguage, SwitchVoices) over the game folder `game` (`g`), alone,
// under the mod `mod`, and as a zip.
void LanguageChecks(const fs::path& game, const std::string& g, const std::string& mod) {
    const fs::path pol = game / "Languages" / "POL", rus = game / "Languages" / "RUS";
    const std::string p = Game(pol), r = Game(rus);
    Write(pol / "Text" / "readme.txt", "POL");
    Write(pol / "Text" / "Res" / "texts.res", "POL");
    Write(pol / "Text" / "Config" / "ai.reg", "POL");
    Write(pol / "Text" / "Maps" / "zone1.mob", "POL");
    Write(pol / "Sound" / "Res" / "speech.res", "POL");
    Write(rus / "Sound" / "Res" / "speech.res", "RUS");
    Write(game / "res" / "speech.res", "game");
    Write(game / "res" / "texts" / "loose.txt", "game");
    platform::SwitchMod(g, "");
    Expect("a language", platform::SwitchLanguage(g, p) ? "yes" : "no", "yes");
    Expect("its folder", platform::LanguageFolder(), p);
    Expect("no mod with it", platform::ModFolder(), "");
    Expect("its archive", Read(".\\res\\texts.res"), "POL");
    Expect("the archive's origin", OriginName(".\\res\\texts.res"), "language");
    Expect("the game's loose files of the archive", Read(".\\res\\texts\\loose.txt"), "(failed)");
    Expect("a file of its Text itself", Read(".\\readme.txt"), "game");
    Expect("a file it lacks", Read(".\\maps\\zone2.mob"), "game");
    Expect("that file's origin", OriginName(".\\maps\\zone2.mob"), "game");
    Expect("the game's voices with it", Read(".\\res\\speech.res"), "game");
    Expect("its saves are the game's", platform::SystemPath(".\\saves\\current\\info.sav", platform::PathUse::Write),
           ".\\saves\\current\\info.sav");
    Expect("another language's voices", platform::SwitchVoices(g, r) ? "yes" : "no", "yes");
    Expect("the voices' archive", Read(".\\res\\speech.res"), "RUS");
    Expect("the texts kept", Read(".\\res\\texts.res"), "POL");
    Expect("a language without texts", platform::SwitchLanguage(g, r) ? "yes" : "no", "no");
    Expect("the voices kept", platform::VoicesFolder(), r);
    platform::SwitchLanguage(g, p);
    platform::SwitchMod(g, mod);
    Expect("the languages kept under a mod", platform::LanguageFolder() + " " + platform::VoicesFolder(), p + " " + r);
    Expect("the mod's file over the language's", Read(".\\config\\ai.reg"), "mod");
    Expect("the mod file's origin", OriginName(".\\config\\ai.reg"), "mod");
    Expect("the language's file under a mod", Read(".\\maps\\zone1.mob"), "POL");
    Expect("the language's archive under a mod", Read(".\\res\\texts.res"), "POL");
    Expect("no pack in the mod", platform::ModLanguageFolder(), "");
    // The mod's own pack for the language, named as its folder in any case: read in place of the mod's files of the same
    // path, by the game's names and by the mod's.
    const fs::path pack = game / "starter" / "Mods" / "Astral" / "lang-packs" / "pol";
    const std::uint64_t hash = modhash::ContentHash(mod);
    Write(pack / "readme.txt", "pack");
    Write(pack / "res" / "texts.res", "pack");
    Write(pack / "maps" / "zone2.mob", "pack");
    Write(pack / "maps" / "z9.mq", "pack");
    Expect("the mod's hash with a pack", modhash::ContentHash(mod) == hash ? "same" : "another", "same");
    platform::SwitchLanguage(g, p);
    Expect("the pack's folder", platform::ModLanguageFolder(), mod + "\\lang-packs\\POL");
    Expect("the pack's archive", Read((mod + "\\Res\\texts.res").c_str()), "pack");
    Write(pack / "res" / "database.res", "pack");
    Write(pack / "maps" / "z1.mq", "pack");
    Write(game / "starter" / "Mods" / "Astral" / "Res" / "database.res", "mod");
    Write(game / "starter" / "Mods" / "Astral" / "Maps" / "z1.mq", "mod");
    platform::SwitchLanguage(g, p);
    Expect("a pack's database", Read((mod + "\\Res\\database.res").c_str()), "mod");
    Expect("the pack's quest", Read(".\\maps\\z1.mq"), "pack");
    Expect("its origin", OriginName(mod + "\\Res\\texts.res"), "pack");
    Expect("a pack's map", Read(".\\maps\\zone2.mob"), "mod");
    Expect("the mod's own beside it", Read((mod + "\\Maps\\bz1h.mob").c_str()), "mod");
    Expect("a file the mod lacks", Read(".\\maps\\z9.mq"), "(failed)");
    Expect("the mod's root file", Read((mod + "\\readme.txt").c_str()), "mod");
    platform::SwitchMod(g, "");
    Expect("no pack without the mod", platform::ModLanguageFolder() + Read(".\\maps\\z1.mq"), "(failed)");
    platform::SwitchMod(g, mod);
    platform::SwitchLanguage(g, "");
    Expect("the mod's archive in the game's language", Read((mod + "\\Res\\texts.res").c_str()), "mod");
    platform::SwitchLanguage(g, p);
    Expect("a missing language", platform::SwitchLanguage(g, g + "\\Languages\\None") ? "yes" : "no", "no");
    Expect("the mod kept", platform::ModFolder(), mod);
    WriteZip(game / "Languages" / "KOR.zip", {{"KOR/Text/Config/ai.reg", "zip"}, {"KOR/Text/Res/texts.res", "zip"}});
    platform::SwitchMod(g, "");
    Expect("a zipped language", platform::SwitchLanguage(g, g + "\\Languages\\KOR.zip") ? "yes" : "no", "yes");
    Expect("its folder in the zip", platform::LanguageFolder(), g + "\\Languages\\KOR.zip\\KOR");
    Expect("the zip's archive", Read(".\\res\\texts.res"), "zip");
    WriteZip(game / "starter" / "Mods" / "Packed.zip", {{"config.reg", "mod"}, {"Maps/z1.mq", "mod"},
                                                        {"lang-packs/kor/maps/z1.mq", "pack"}});
    platform::SwitchMod(g, g + "\\starter\\Mods\\Packed.zip");
    Expect("a zipped mod's pack", Read(".\\maps\\z1.mq"), "pack");
    platform::SwitchMod(g, "");
    platform::SwitchLanguage(g, "");
    platform::SwitchVoices(g, "");
    Expect("the game's own again", Read(".\\res\\texts.res") + Read(".\\res\\speech.res"), "gamegame");
}

} // namespace

int RunPathLayersChecks() {
    failures = 0;
    std::error_code error;
    const fs::path root = fs::temp_directory_path() / "ei_unit_path_layers";
    fs::remove_all(root, error);
    // The game folder reached through a symbolic link where the system makes one (macOS's temporary folder in /var is
    // in /private/var): its paths keep the link's.
    fs::create_directories(root / "real", error);
    fs::create_directory_symlink(root / "real", root / "link", error);
    const fs::path game = (error ? root / "real" : root / "link") / "game", mod = game / "starter" / "Mods" / "Astral";
    Write(game / "config" / "ai.reg", "game");
    Write(game / "config" / "keyboard.ini", "game");
    Write(game / "res" / "texts.res", "game");
    Write(game / "maps" / "zone1.mob", "game");
    Write(game / "maps" / "zone2.mob", "game");
    Write(game / "readme.txt", "game");
    Write(mod / "Config" / "ai.reg", "mod");
    Write(mod / "Res" / "texts.res", "mod");
    Write(mod / "Maps" / "zone2.mob", "mod");
    Write(mod / "Maps" / "bz1h.mob", "mod");
    Write(mod / "readme.txt", "mod");
    Write(mod / "config.reg", "mod");
    const std::string g = Game(game), m = Game(mod);

    Expect("a full path", platform::FullGamePath(g + "\\maps\\.\\..\\config\\\\ai.reg"), g + "\\config\\ai.reg");
    std::string_view rest;
    Expect("a path below", platform::PathBelow(g + "\\Maps\\zone1.mob", g, &rest) ? std::string(rest) : "(not)",
           "Maps\\zone1.mob");
    Expect("a path beside", platform::PathBelow(g + "x\\a", g, &rest) ? std::string(rest) : "(not)", "(not)");

    const std::string before = platform::CurrentFolder();
    std::uint32_t code = 0;
    platform::SetCurrentFolder(g, &code);
    Expect("the current folder's path", platform::FullGamePath(".\\maps\\zone1.mob"), g + "\\maps\\zone1.mob");
    if (!platform::SwitchMod(g, m)) {
        ++failures;
        std::printf("ei_unit_check: path layers: SwitchMod refused %s\n", m.c_str());
    } else {
        Expect("the mod's folder", platform::ModFolder(), m);
        Expect("the mod's file", platform::SystemPath(".\\config\\ai.reg", platform::PathUse::Read), m + "\\config\\ai.reg");
        Expect("a file the mod lacks", platform::SystemPath(".\\config\\keyboard.ini", platform::PathUse::Read),
               ".\\config\\keyboard.ini");
        Expect("an archive", platform::SystemPath(".\\res\\texts.res", platform::PathUse::Read), ".\\res\\texts.res");
        Expect("a root file", platform::SystemPath(".\\readme.txt", platform::PathUse::Read), ".\\readme.txt");
        Expect("a write of the mod's file", platform::SystemPath("config\\ai.reg", platform::PathUse::Write),
               m + "\\config\\ai.reg");
        Expect("a write of the game's file", platform::SystemPath("config\\keyboard.ini", platform::PathUse::Write),
               "config\\keyboard.ini");
        Expect("a save", platform::SystemPath(".\\saves\\current\\info.sav", platform::PathUse::Write),
               g + "\\saves\\Astral\\current\\info.sav");
        Expect("the saves' folder made", fs::is_directory(game / "saves" / "Astral") ? "yes" : "no", "yes");
        // The multiplayer heroes (MOD13) are the mod's own, beside its saves.
        Expect("a hero's file", platform::SystemPath(".\\mp\\1.mp", platform::PathUse::Write), g + "\\saves\\Astral\\mp\\1.mp");
        Expect("the heroes' folder", platform::SystemPath(".\\mp\\", platform::PathUse::Read), g + "\\saves\\Astral\\mp");
        Expect("a hero's temporary file", platform::SystemPath(g + "\\MP\\temp.mp", platform::PathUse::Update),
               g + "\\saves\\Astral\\mp\\temp.mp");
        Expect("a path beside mp", platform::SystemPath(".\\mp2\\1.mp", platform::PathUse::Read), ".\\mp2\\1.mp");
        {
            fs::create_directories(game / "saves" / "Astral" / "mp");
            std::ofstream(game / "saves" / "Astral" / "mp" / "7.mp") << "x";
            std::string heroes;
            for (const platform::FolderEntry& entry : platform::FolderEntries(".\\mp\\*.mp"))
                if (!entry.IsDots()) heroes += entry.name + " ";
            Expect("the mod's heroes", heroes, "7.mp ");
        }
        std::string mapped = platform::SystemPath(m + "\\Maps\\zone2.mob", platform::PathUse::Read);
        Expect("a path in the mod", mapped, m + "\\Maps\\zone2.mob");
        std::string names;
        for (const platform::FolderEntry& entry : platform::FolderEntries(".\\maps\\*.mob")) {
            if (entry.IsDots()) continue;
            names += entry.name + (entry.path == g + "\\maps\\" + entry.name ? "" : "(" + entry.path + ")") + " ";
            if (entry.name == "zone2.mob" && entry.size != 3) names += "(not the mod's) ";
        }
        Expect("the merged search", names, "bz1h.mob zone1.mob zone2.mob ");
        names.clear();
        for (const platform::FolderEntry& entry : platform::FolderEntries(".\\*.*"))
            if (!entry.IsDots()) names += entry.name + " ";
        Expect("the root's search", names, "Config Maps readme.txt Res saves starter ");
        // A switch to the game's own files, then back to the mod.
        Expect("a switch to no mod", platform::SwitchMod(g, "") ? "yes" : "no", "yes");
        Expect("no mod's folder", platform::ModFolder(), "");
        Expect("the game's heroes", platform::SystemPath(".\\mp\\1.mp", platform::PathUse::Write), ".\\mp\\1.mp");
        Expect("the game's file again", platform::SystemPath(".\\config\\ai.reg", platform::PathUse::Read),
               ".\\config\\ai.reg");
        Expect("a missing mod refused", platform::SwitchMod(g, g + "\\starter\\Mods\\None") ? "yes" : "no", "no");
        Expect("no mod after a refusal", platform::ModFolder(), "");
        Expect("a switch back", platform::SwitchMod(g, m) ? "yes" : "no", "yes");
        Expect("the mod's file again", platform::SystemPath(".\\config\\ai.reg", platform::PathUse::Read),
               m + "\\config\\ai.reg");
        ZipChecks(game, g);
        LanguageChecks(game, g, m);
        platform::SwitchMod(g, "");
    }
    platform::SetCurrentFolder(before, &code);
    fs::remove_all(root, error);
    return failures;
}
