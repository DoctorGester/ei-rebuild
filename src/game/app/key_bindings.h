#pragma once

// The key bindings file, config\keyboard.ini, and its tables.

#include <cstdint>
#include <string>

// A chord is a key with the modifiers held for it: its scan code (0..0x1FF) + kScanCodeCount * the modifiers
// (platform::kModifierShift, kModifierControl, kModifierAlt). A key alone is its scan code; 0 is none.
constexpr int kScanCodeCount = 0x200;
// The in-game key bindings' size (g_keyActions): every scan code under every set of modifiers.
constexpr int kKeyActionCount = kScanCodeCount * 8;

namespace keybind {
void LoadKeyBindings();
void SaveKeyBindings();

constexpr int Chord(int scan, std::uint8_t modifiers) { return modifiers * kScanCodeCount + scan; }
constexpr int ScanOf(int chord) { return chord % kScanCodeCount; }
constexpr std::uint8_t ModifiersOf(int chord) { return static_cast<std::uint8_t>(chord / kScanCodeCount); }
// The chord a press stands for: the key with its modifiers when that has an action, else the key alone.
int PressedChord(int scan, std::uint8_t modifiers);
// As the options window shows it ("Ctrl+W"); empty when the key has no entry in g_keyNames.
std::string ChordName(int chord);
}

// The in-game key bindings (config\keyboard.ini; key_bindings.cpp): the action of each chord (the options window's OK
// stores its copy there).
inline std::int8_t g_keyActions[kKeyActionCount] = {};

// The keys (0x48 bytes each, 88 of them; key_bindings.cpp's g_keyNames): the options window lists them, and
// the bindings file names them.
struct UiKeyName {
    int scan = 0;                    // scan code
    const char* file = nullptr;      // the bindings file's name ("TAB", "Q", ...)
    char name[0x40] = {};            // GetKeyNameTextA's text (up to 31 bytes; LoadKeyBindings)
};
constexpr int kUiKeyNameCount = 88;
extern UiKeyName g_keyNames[kUiKeyNameCount];

// The name of the first chord with the action `action`, a key alone before one with modifiers; empty for none.
std::string FindCommandByKey(int action);
