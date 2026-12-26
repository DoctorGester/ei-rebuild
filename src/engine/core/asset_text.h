#pragma once

// Text in UTF-8: every string inside the game is UTF-8. Text in the asset code page (AssetCodePage: the one the game's
// texts are written in, 1251 for the Russian game) is converted where it crosses into the game: the assets where they
// are read, the saves and the network both ways (they stay in the asset code page, as the original's, so saves and
// vanilla peers read the same bytes). A colour
// escape ("\007C" and three raw colour bytes, built by the game) is kept as it is both ways. See
// docs/notes/standalone.md section 4.

#include <cstddef>
#include <string>

#include <string_view>

namespace text {

// The code pages of the game's translations (lib/code_pages.h has their tables): 1250 Polish, 1251 Russian, 1252 English,
// German and French. The original left the choice to the system's locale; ours reads it off the texts (DetectCodePage).

// The code page of the assets', the saves' and the network's text: the game's texts' (TextManager::ChooseCodePage),
// 1251 before they are open and for texts that do not tell.
inline constexpr unsigned kDefaultCodePage = 1251;
unsigned AssetCodePage();
void SetAssetCodePage(unsigned page);

// The code page `bytes`, a text or many, are written in, by the letters past ASCII: Cyrillic ones stand next to each
// other, a Latin alphabet's among ASCII letters, and 1250's and 1252's alphabets differ. `otherwise` for a text with
// (next to) none, and where 1250 and 1252 fit alike and it is one of them.
unsigned DetectCodePage(std::string_view bytes, unsigned otherwise);
// The code page that has the letters of `text` (UTF-8), 1252 before 1251 and 1250 where several do; `otherwise` as above.
unsigned CodePageFor(std::string_view text, unsigned otherwise);

// `bytes` in code page `page` as UTF-8 (colour escapes kept).
std::string FromCodePage(std::string_view bytes, unsigned page);

// The names of files, models and records are Russian in every translation: 1251, whatever the texts' code page. These
// convert them for the UTF-8 files they are written to and read from (TOML, glTF, a loose file's name).
inline constexpr unsigned kNameCodePage = 1251;
std::string FromNameText(std::string_view bytes);
std::string ToNameText(std::string_view text);

// `bytes`, text in the asset code page, as UTF-8.
std::string FromAssetText(std::string_view bytes);
// A string just read from an asset, a save or the network, converted in place.
void FromAssetText(std::string* text);
// The other way, for looking up an asset by a text name (one text database key holds Cyrillic): true with `*out`
// set when `text` is valid UTF-8 and not plain ASCII.
bool ToAssetText(std::string_view text, std::string* out);
// `text` as the save files and the network carry it: in the asset code page, a character the code page has no byte for as
// '?' (never a look-alike); text that is not valid UTF-8 as it is.
std::string ToAssetText(std::string_view text);

// The code points of `text` for drawing and measuring it: UTF-8's, or for text that is not valid UTF-8 (8-bit text
// that has not crossed FromAssetText) the asset code page's characters of its bytes.
std::u32string CodePoints(std::string_view text);

// The length the game measures `text` by where a length means time (a briefing phrase lasts 0.05 s a
// character) or a limit: its characters, what the original's bytes in the asset code page counted. A colour
// escape ("\007C" and three raw bytes, built by the game) counts its 5 bytes.
int CharacterCount(std::string_view text);
inline int CharacterCount(const std::string& text) { return CharacterCount(std::string_view(text)); }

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
