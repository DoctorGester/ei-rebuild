// The key bindings file (the base path + the name): loaded at start and saved on the interface's shutdown.
// Each line is "<key> <action>", the key with its modifiers before it ("CTRL+W weapon2"; the original game skips such
// a line). The tables are the ones FindCommandByKey and the options window use: the action of each chord
// (g_keyActions), the keys (0x48-byte entries at Scan code, the file's name, Windows' display text) and the actions
// (0x10-byte entries at Id, name, options group and row; the first is a blank id 0). See docs/notes/ui.md section 8.
#include "game/console/console.h"

#include "platform/platform.h"
#include <cstring>
#include <string>
#include "lib/str.h"
#include "lib/text_case.h"
#include "engine/core/text_split.h"
#include "game/ui/ui.h"
#include "game/ui/ui_options.h"
#include "game/app/key_bindings.h"
#include "game/app/singletons.h"

#include <cstdint>
#include <memory>
#include <format>

// The keys (UiKeyName): scan code, the bindings file's name and Windows' text
// (LoadKeyBindings fills it). The actions' table (kActionDefinitions) follows it in memory.
UiKeyName g_keyNames[88] = /*007857B0*/ {
    {2, "1", ""}, {3, "2", ""}, {4, "3", ""}, {5, "4", ""}, {6, "5", ""}, {7, "6", ""}, {8, "7", ""}, {9, "8", ""},
    {10, "9", ""}, {11, "0", ""}, {12, "-", ""}, {13, "+", ""}, {15, "TAB", ""}, {16, "Q", ""}, {17, "W", ""},
    {18, "E", ""}, {19, "R", ""}, {20, "T", ""}, {21, "Y", ""}, {22, "U", ""}, {23, "I", ""}, {24, "O", ""},
    {25, "P", ""}, {26, "[", ""}, {27, "]", ""}, {30, "A", ""}, {31, "S", ""}, {32, "D", ""}, {33, "F", ""},
    {34, "G", ""}, {35, "H", ""}, {36, "J", ""}, {37, "K", ""}, {38, "L", ""}, {39, ";", ""}, {40, "'", ""},
    {43, "\\", ""}, {44, "Z", ""}, {45, "X", ""}, {46, "C", ""}, {47, "V", ""}, {48, "B", ""}, {49, "N", ""},
    {50, "M", ""}, {51, ",", ""}, {52, ".", ""}, {53, "/", ""}, {55, "KP_STAR", ""}, {57, "SPACE", ""},
    {58, "CAPSLOCK", ""}, {59, "F1", ""}, {60, "F2", ""}, {61, "F3", ""}, {62, "F4", ""}, {63, "F5", ""},
    {64, "F6", ""}, {65, "F7", ""}, {66, "F8", ""}, {67, "F9", ""}, {68, "F10", ""}, {69, "PAUSE", ""},
    {71, "KP_HOME", ""}, {72, "KP_UP", ""}, {73, "KP_PGUP", ""}, {74, "KP_MINUS", ""}, {75, "KP_LEFT", ""},
    {76, "KP_CENTER", ""}, {77, "KP_RIGHT", ""}, {78, "KP_PLUS", ""}, {79, "KP_END", ""}, {80, "KP_DOWN", ""},
    {81, "KP_PGDN", ""}, {82, "KP_INS", ""}, {83, "KP_DEL", ""}, {87, "F11", ""}, {88, "F12", ""},
    {309, "KP_SLASH", ""}, {325, "KP_NUMLOCK", ""}, {327, "HOME", ""}, {328, "UP", ""}, {329, "PGUP", ""},
    {331, "LEFT", ""}, {333, "RIGHT", ""}, {335, "END", ""}, {336, "DOWN", ""}, {337, "PGDN", ""}, {338, "INS", ""},
    {339, "DEL", ""}
};

namespace keybind {

namespace {

constexpr int kKeyCount = kUiKeyNameCount;
constexpr int kActionCount = 60;

struct ModifierName {
    std::uint8_t modifier = 0;
    std::string_view file;    // the bindings file's prefix
    std::string_view shown;
};
constexpr ModifierName kModifierNames[] = {{platform::kModifierControl, "CTRL+", "Ctrl+"},
                                           {platform::kModifierAlt, "ALT+", "Alt+"},
                                           {platform::kModifierShift, "SHIFT+", "Shift+"}};

const UiKeyName* KeyOf(int chord) {
    for (const UiKeyName& key : g_keyNames)
        if (key.scan == keybind::ScanOf(chord)) return &key;
    return nullptr;
}

std::string ModifierPrefix(int chord, std::string_view ModifierName::* name) {
    std::string prefix;
    for (const ModifierName& each : kModifierNames)
        if (ModifiersOf(chord) & each.modifier) prefix += each.*name;
    return prefix;
}

// The chord the bindings file names, or 0. "+" itself is a key's name, so only the prefixes are taken off.
int ChordNamed(std::string_view name) {
    std::uint8_t modifiers = 0;
    for (bool again = true; again;) {
        again = false;
        for (const ModifierName& each : kModifierNames) {
            if (name.size() <= each.file.size() ||
                text::CompareIgnoringCase(name.substr(0, each.file.size()), each.file) != 0)
                continue;
            modifiers |= each.modifier;
            name.remove_prefix(each.file.size());
            again = true;
        }
    }
    for (const UiKeyName& key : g_keyNames)
        if (text::CompareIgnoringCase(key.file, name) == 0) return Chord(key.scan, modifiers);
    return 0;
}

} // namespace

// Each key's text from its scan code (empty when Windows has no name), the table
// cleared, then "key action" lines read: both names looked up case-insensitively, the action's id
// stored for the chord (a line whose key is unknown is skipped after the action lookup).
void LoadKeyBindings() {
    for (int i = 0; i < kKeyCount; ++i) {
        UiKeyName& k = g_keyNames[i];
        // At most 30 bytes (GetKeyNameTextA's 31 with the terminator), cut at a character's start.
        const std::string name = platform::KeyName(k.scan);
        std::size_t n = name.size();
        if (n > 30) {
            n = 30;
            while (n > 0 && (static_cast<unsigned char>(name[n]) & 0xC0) == 0x80) --n;
        }
        std::memcpy(k.name, name.data(), n);
        k.name[n] = '\0';
    }
    std::vector<std::string> words;
    std::string bytes;
    std::memset(g_keyActions, 0, sizeof(g_keyActions));
    if (!platform::ReadWholeFile(g_dataFolder + "config\\keyboard.ini", &bytes)) return;
    for (const std::string& line : str::Lines(bytes)) {
        words = text::SplitWords(line, ' ');
        if (words.size() <= 1) continue;
        const int chord = ChordNamed(words[0]);
        for (int action = 0; action < kActionCount; ++action) {
            if (text::CompareIgnoringCase(kActionDefinitions[action].name, words[1]) != 0) continue;
            if (chord != 0) g_keyActions[chord] = static_cast<signed char>(kActionDefinitions[action].id);
            break;
        }
    }
}

// One line per chord with an action, when both the key and the action are known:
// key name, action name.
void SaveKeyBindings() {
    platform::File file;
    if (!file.Open(g_dataFolder + "config\\keyboard.ini", platform::FileMode::Create)) return;
    for (int chord = 0; chord < kKeyActionCount; ++chord) {
        signed char id = g_keyActions[chord];
        if (!id) continue;
        const UiKeyName* key = KeyOf(chord);
        for (int action = 0; action < kActionCount; ++action) {
            if (kActionDefinitions[action].id != id) continue;
            if (key)
                file.WriteLine(std::format("{}{} {}", ModifierPrefix(chord, &ModifierName::file), key->file,
                                           kActionDefinitions[action].name));
            break;
        }
    }
    file.Close();
}

int PressedChord(int scan, std::uint8_t modifiers) {
    const int chord = Chord(scan, modifiers);
    return g_keyActions[chord] != 0 ? chord : scan;
}

std::string ChordName(int chord) {
    const UiKeyName* key = KeyOf(chord);
    if (!key) return {};
    return ModifierPrefix(chord, &ModifierName::shown) + (key->name[0] ? key->name : key->file);
}

} // namespace keybind

std::string FindCommandByKey(int action) {
    for (int chord = 0; chord < kKeyActionCount; ++chord) {
        if (g_keyActions[chord] != action) continue;
        if (std::string name = keybind::ChordName(chord); !name.empty()) return name;
    }
    return {};
}
