#pragma once

// Text in UTF-8: every string inside the game is UTF-8. Text in a code page is converted where it crosses into the game:
// - the texts of the game, a translation or a mod, in the code page its folder states (engine/data/translation.h);
// - names (of files, models, records) and the maps, in 1251 whatever the texts are in;
// - what the game stores, the saves and the network's messages: "stored text" (below), the same in every language.
// A colour escape ("\007C" and three raw colour bytes, built by the game) is kept as it is. See
// docs/notes/standalone.md section 4.

#include <cstddef>
#include <string>

#include <string_view>

namespace text {

// `bytes` in code page `page` (lib/code_pages.h's) as UTF-8 (colour escapes kept).
inline constexpr unsigned kUtf8CodePage = 65001;
std::string FromCodePage(std::string_view bytes, unsigned page);

// The names of files, models and records are Russian in every translation: 1251. These convert them for the UTF-8 files
// they are written to and read from (TOML, glTF, a loose file's name) and for looking an entry up by a text name (the
// people's, "pers <name>").
inline constexpr unsigned kNameCodePage = 1251;
std::string FromNameText(std::string_view bytes);
// Text 1251 lacks a character of (or that is not UTF-8) stays as it is.
std::string ToNameText(std::string_view text);
// False, `*out` as it was, for such text.
bool ToNameText(std::string_view text, std::string* out);

// Stored text, the saves' and the network's: 1251, as the Russian original's; a text with a character 1251 lacks is its
// UTF-8 after a mark (EF BB BF), so it reads back in full, and in a game in another language too.
std::string FromStoredText(std::string_view bytes);
// A string just read, converted in place.
void FromStoredText(std::string* text);
// Text that is not valid UTF-8 as it is.
std::string ToStoredText(std::string_view text);

// The code points of `text` for drawing and measuring it: UTF-8's, or for text that is not valid UTF-8 (8-bit text
// that has not been converted) 1251's characters of its bytes.
std::u32string CodePoints(std::string_view text);

// The length the game measures `text` by where a length is a limit: its characters, what the original's bytes counted. A
// colour escape ("\007C" and three raw bytes, built by the game) counts its 5 bytes.
int CharacterCount(std::string_view text);
inline int CharacterCount(const std::string& text) { return CharacterCount(std::string_view(text)); }

// The length where it means time (a briefing phrase lasts 0.05 s a character): a Chinese or Korean character, two of the
// original's bytes, counts twice.
int ReadingLength(std::string_view text);

// --- Lengths and cuts by character -----------------------------------------------------------
// These count characters and never cut inside a UTF-8 sequence.

// The bytes of the character `text` starts with (at most all of it; 1 for an empty text).
int CharacterLength(std::string_view text);
// The bytes of `text`'s first `characters` characters (all of it when it has fewer; 0 for none).
int CharacterBytes(std::string_view text, int characters);
inline int CharacterBytes(const std::string& text, int characters) {
    return CharacterBytes(std::string_view(text), characters);
}
// The longest start of `text` that fits `room` bytes (without the terminator) and ends at a character's end.
std::size_t FittingBytes(std::string_view text, std::size_t room);
// `from` copied into `to` (`size` bytes, always terminated; nothing when `size` is 0), cut at a character's end.
void CopyFitting(char* to, std::size_t size, std::string_view from);

// --- Typing ---------------------------------------------------------------------------------
// The game window is a Unicode one: a typed character reaches the editors as its code point (DispatchInput joins a
// surrogate pair) and is stored as UTF-8. The caret stays a byte offset at a character's start.

// `head` with typed character `character` after it.
std::string Typed(const std::string& head, int character);
// The bytes typed character `character` takes: its UTF-8 length.
int TypedLength(int character);
// The caret's step right from byte offset `at` (`at` + 1 at or past either end, as the game stepped before
// clamping).
int NextCharacter(const std::string& text, int at);
// The caret's step left: the previous character's start (`at` - 1 at or past either end).
int PreviousCharacter(const std::string& text, int at);
// The start of the character holding byte offset `at` (`at` itself outside the text).
int CharacterStart(const std::string& text, int at);

} // namespace text
