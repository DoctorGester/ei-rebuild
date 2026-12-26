// Asset text to UTF-8 and back; lengths, cuts and typed text by character. See asset_text.h.
#include "engine/core/asset_text.h"

#include "lib/code_pages.h"
#include "lib/text_case.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>

#include <string>
#include <utility>

namespace text {

namespace {

std::string_view Bytes(const std::string& text) {
    return std::string_view(text);
}

bool IsAscii(std::string_view bytes) {
    for (char c : bytes) {
        if (static_cast<unsigned char>(c) >= 0x80) return false;
    }
    return true;
}

std::atomic<unsigned> g_assetCodePage = kDefaultCodePage;

// The letters past ASCII a translation in 1250 (Polish, Czech, Slovak, Hungarian) and in 1252 (the western languages)
// uses, small ones: the others of the code page do not speak for it.
constexpr std::u16string_view kCentralLetters = u"ąćęłńóśźżáčďéěíňřšťúůýžľĺôäöőüű";
constexpr std::u16string_view kWesternLetters = u"àâäáãåæçèéêëìíîïñòóôõöøùúûüßœ";

// A text with fewer letters past ASCII than one for this many ASCII ones does not tell: the English game's texts have a
// line in Russian.
constexpr std::size_t kLettersPerSign = 2000;

bool IsAsciiLetter(unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }

bool IsCyrillicByte(unsigned char c) {
    if (c < 0x80) return false;
    const char16_t character = kUpperHalf1251[c - 0x80];
    return character >= 0x400 && character < 0x500;
}

// Whether byte `c` is one of `letters` (in either case) in code page `page`.
bool IsLetterOf(unsigned char c, unsigned page, std::u16string_view letters) {
    return letters.find(static_cast<char16_t>(LowerCodePoint(CharacterOf(c, page)))) != std::u16string_view::npos;
}

// The UTF-8 bytes of code point `c` appended to `out`.
void AppendUtf8(std::string& out, std::uint32_t c) {
    if (c < 0x80) {
        out += static_cast<char>(c);
    } else if (c < 0x800) {
        out += static_cast<char>(0xC0 | (c >> 6));
        out += static_cast<char>(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        out += static_cast<char>(0xE0 | (c >> 12));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (c & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (c >> 18));
        out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (c & 0x3F));
    }
}

// The code points of `bytes` when they are well-formed UTF-8 (the shortest form, no surrogate, nothing past
// U+10FFFF, no sequence cut short: what MultiByteToWideChar's MB_ERR_INVALID_CHARS accepted); false otherwise.
bool DecodeUtf8(std::string_view bytes, std::u32string* out) {
    out->clear();
    for (std::size_t i = 0; i < bytes.size();) {
        const unsigned lead = static_cast<unsigned char>(bytes[i]);
        if (lead < 0x80) {
            out->push_back(lead);
            ++i;
            continue;
        }
        int trail;
        unsigned low = 0x80, high = 0xBF;   // the first trail byte's range
        std::uint32_t c;
        if (lead >= 0xC2 && lead <= 0xDF) {
            trail = 1;
            c = lead & 0x1F;
        } else if (lead >= 0xE0 && lead <= 0xEF) {
            trail = 2;
            c = lead & 0x0F;
            if (lead == 0xE0) low = 0xA0;   // not overlong
            if (lead == 0xED) high = 0x9F;  // no surrogate
        } else if (lead >= 0xF0 && lead <= 0xF4) {
            trail = 3;
            c = lead & 0x07;
            if (lead == 0xF0) low = 0x90;   // not overlong
            if (lead == 0xF4) high = 0x8F;  // not past U+10FFFF
        } else {
            return false;
        }
        if (bytes.size() - i <= static_cast<std::size_t>(trail)) return false;
        for (int k = 1; k <= trail; ++k) {
            const unsigned b = static_cast<unsigned char>(bytes[i + k]);
            if (b < (k == 1 ? low : 0x80) || b > (k == 1 ? high : 0xBF)) return false;
            c = (c << 6) | (b & 0x3F);
        }
        out->push_back(c);
        i += static_cast<std::size_t>(trail) + 1;
    }
    return true;
}

// `bytes`, in the code page of `upperHalf`, as UTF-8.
std::string AssetToUtf8(std::string_view bytes, const char16_t* upperHalf) {
    std::string text;
    for (char byte : bytes) {
        const unsigned b = static_cast<unsigned char>(byte);
        AppendUtf8(text, b < 0x80 ? b : upperHalf[b - 0x80]);
    }
    return text;
}

// Code points in the code page of `upperHalf`: a character it has no byte for as '?' (never a look-alike), one beyond U+FFFF as
// "??" (WideCharToMultiByte's two UTF-16 units).
std::string ToAssetBytes(const std::u32string& characters, const char16_t* upperHalf) {
    std::string bytes;
    for (char32_t c : characters) {
        if (c < 0x80) {
            bytes += static_cast<char>(c);
            continue;
        }
        if (c > 0xFFFF) {
            bytes += "??";
            continue;
        }
        const char16_t* found = std::find(upperHalf, upperHalf + 128, static_cast<char16_t>(c));
        bytes += found != upperHalf + 128 ? static_cast<char>(0x80 + (found - upperHalf)) : '?';
    }
    return bytes;
}

constexpr std::size_t kEscapeLength = 5;   // "\007C" and the three colour bytes

bool IsTrailByte(char byte) { return (static_cast<unsigned char>(byte) & 0xC0) == 0x80; }

// A colour escape starts at `text[i]`.
bool IsEscape(std::string_view text, std::size_t i) {
    return text[i] == '\007' && i + 1 < text.size() && text[i + 1] == 'C';
}

// Where the colour escape at or after `from` starts (`text.size()` for none).
std::size_t NextEscape(std::string_view text, std::size_t from) {
    for (std::size_t i = from; i < text.size(); ++i)
        if (IsEscape(text, i)) return i;
    return text.size();
}

// The UTF-8 bytes of code point `character` (U+FFFD for one that is not a character's).
std::string Utf8Of(int character) {
    std::uint32_t c = static_cast<std::uint32_t>(character);
    if (c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) c = 0xFFFD;
    std::string bytes;
    AppendUtf8(bytes, c);
    return bytes;
}

// ToAssetText into `*out`, in code page `page`.
bool ToCodePage(std::string_view text, unsigned page, std::string* out) {
    if (IsAscii(text)) return false;
    std::string bytes;
    std::u32string characters;
    bool converted = false;
    for (std::size_t i = 0; i < text.size();) {
        const std::size_t escape = NextEscape(text, i);
        const std::string_view plain = text.substr(i, escape - i);
        if (IsAscii(plain)) {
            bytes += plain;
        } else {
            if (!DecodeUtf8(plain, &characters)) return false;   // not UTF-8: 8-bit text that has not been converted
            bytes += ToAssetBytes(characters, UpperHalf(page));
            converted = true;
        }
        const std::size_t length = (std::min)(kEscapeLength, text.size() - escape);
        bytes.append(text.data() + escape, length);
        i = escape + length;
    }
    if (!converted) return false;   // ASCII but for the escapes' bytes
    *out = std::move(bytes);
    return true;
}

} // namespace

// ---- The code page --------------------------------------------------------------------------------

unsigned AssetCodePage() { return g_assetCodePage.load(std::memory_order_relaxed); }
void SetAssetCodePage(unsigned page) { g_assetCodePage.store(page, std::memory_order_relaxed); }

unsigned DetectCodePage(std::string_view bytes, unsigned otherwise) {
    const auto at = [&](std::size_t i) { return static_cast<unsigned char>(i < bytes.size() ? bytes[i] : 0); };
    std::size_t ascii = 0, cyrillic = 0, latin = 0, western = 0, central = 0;
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        const unsigned char c = at(i), before = i > 0 ? at(i - 1) : 0, after = at(i + 1);
        if (c < 0x80) {
            ascii += IsAsciiLetter(c);
        } else if (IsAsciiLetter(before) || IsAsciiLetter(after)) {
            const bool isWestern = IsLetterOf(c, 1252, kWesternLetters), isCentral = IsLetterOf(c, 1250, kCentralLetters);
            latin += isWestern || isCentral;
            western += isWestern;
            central += isCentral;
        } else if (IsCyrillicByte(c) && (IsCyrillicByte(before) || IsCyrillicByte(after))) {
            ++cyrillic;
        }
    }
    const std::size_t signs = cyrillic + latin;
    if (signs == 0 || signs * kLettersPerSign < ascii) return otherwise;
    if (cyrillic >= latin) return 1251;
    if (western == central && (otherwise == 1250 || otherwise == 1252)) return otherwise;
    return central > western ? 1250 : 1252;
}

unsigned CodePageFor(std::string_view text, unsigned otherwise) {
    constexpr unsigned kPages[] = {1252, 1251, 1250};
    std::size_t had[3] = {};
    for (char32_t c : CodePoints(text)) {
        if (c < 0xC0 || c > 0xFFFF) continue;
        for (int i = 0; i < 3; ++i) {
            const char16_t* half = UpperHalf(kPages[i]);
            had[i] += std::find(half, half + 128, static_cast<char16_t>(c)) != half + 128;
        }
    }
    const std::size_t most = (std::max)({had[0], had[1], had[2]});
    if (most == 0) return otherwise;
    for (int i = 0; i < 3; ++i)
        if (kPages[i] == otherwise && had[i] == most) return otherwise;
    return kPages[std::find(had, had + 3, most) - had];
}

// ---- Conversion -----------------------------------------------------------------------------------

// A colour escape's three bytes are raw (the game builds them), so they are copied as they are, and only the text
// between escapes is converted.
std::string FromCodePage(std::string_view bytes, unsigned page) {
    if (IsAscii(bytes)) return std::string(bytes);
    std::string text;
    for (std::size_t i = 0; i < bytes.size();) {
        const std::size_t escape = NextEscape(bytes, i);
        const std::string_view plain = bytes.substr(i, escape - i);
        text += IsAscii(plain) ? std::string(plain) : AssetToUtf8(plain, UpperHalf(page));
        const std::size_t length = (std::min)(kEscapeLength, bytes.size() - escape);
        text.append(bytes.data() + escape, length);
        i = escape + length;
    }
    return text;
}

std::string FromAssetText(std::string_view bytes) { return FromCodePage(bytes, AssetCodePage()); }

std::string FromNameText(std::string_view bytes) { return FromCodePage(bytes, kNameCodePage); }

std::string ToNameText(std::string_view text) {
    std::string bytes;
    return ToCodePage(text, kNameCodePage, &bytes) ? bytes : std::string(text);
}

void FromAssetText(std::string* text) {
    if (IsAscii(*text)) return;
    *text = FromAssetText(std::string_view(*text));
}

bool ToAssetText(std::string_view text, std::string* out) { return ToCodePage(text, AssetCodePage(), out); }

std::string ToAssetText(std::string_view text) {
    std::string bytes;
    if (!ToAssetText(text, &bytes)) return std::string(text);
    return bytes;
}

std::u32string CodePoints(std::string_view text) {
    std::u32string characters;
    if (DecodeUtf8(text, &characters)) return characters;
    characters.clear();
    const unsigned page = AssetCodePage();
    for (char byte : text) {
        characters.push_back(CharacterOf(static_cast<unsigned char>(byte), page));
    }
    return characters;
}

int CharacterCount(std::string_view text) {
    int count = 0;
    for (std::size_t i = 0; i < text.size();) {
        if (IsEscape(text, i)) {
            const std::size_t length = (std::min)(kEscapeLength, text.size() - i);
            count += static_cast<int>(length);
            i += length;
            continue;
        }
        // A UTF-8 sequence counts by its lead byte; the continuation bytes (10xxxxxx) do not count.
        if (!IsTrailByte(text[i])) ++count;
        ++i;
    }
    return count;
}

// ---- Lengths and cuts by character ----------------------------------------------------------------

int CharacterLength(std::string_view text) {
    int length = 1;
    while (static_cast<std::size_t>(length) < text.size() && IsTrailByte(text[static_cast<std::size_t>(length)])) ++length;
    return length;
}

int CharacterBytes(std::string_view text, int characters) {
    if (characters <= 0) return 0;
    // CharacterCount's characters: a colour escape by its bytes, a UTF-8 sequence once.
    int count = 0;
    std::size_t i = 0;
    while (i < text.size() && count < characters) {
        if (IsEscape(text, i)) {
            const std::size_t length = (std::min)({kEscapeLength, text.size() - i,
                                                   static_cast<std::size_t>(characters - count)});
            count += static_cast<int>(length);
            i += length;
            continue;
        }
        ++i;
        while (i < text.size() && IsTrailByte(text[i])) ++i;
        ++count;
    }
    return static_cast<int>(i);
}

std::size_t FittingBytes(std::string_view text, std::size_t room) {
    if (text.size() <= room) return text.size();
    std::size_t n = room;
    while (n > 0 && IsTrailByte(text[n])) --n;
    return n;
}

void CopyFitting(char* to, std::size_t size, std::string_view text) {
    if (size == 0) return;
    const std::size_t n = FittingBytes(text, size - 1);
    std::memcpy(to, text.data(), n);
    to[n] = '\0';
}

// ---- Typing ---------------------------------------------------------------------------------------

std::string Typed(const std::string& head, int character) { return head + Utf8Of(character); }

int TypedLength(int character) { return static_cast<int>(Utf8Of(character).size()); }

int NextCharacter(const std::string& text, int at) {
    const std::string_view bytes = Bytes(text);
    if (at < 0 || at >= static_cast<int>(bytes.size())) return at + 1;
    std::size_t next = static_cast<std::size_t>(at) + 1;
    while (next < bytes.size() && IsTrailByte(bytes[next])) ++next;
    return static_cast<int>(next);
}

int PreviousCharacter(const std::string& text, int at) {
    const std::string_view bytes = Bytes(text);
    if (at <= 0 || at > static_cast<int>(bytes.size())) return at - 1;
    std::size_t previous = static_cast<std::size_t>(at) - 1;
    while (previous > 0 && IsTrailByte(bytes[previous])) --previous;
    return static_cast<int>(previous);
}

int CharacterStart(const std::string& text, int at) {
    const std::string_view bytes = Bytes(text);
    if (at <= 0 || at >= static_cast<int>(bytes.size())) return at;
    std::size_t start = static_cast<std::size_t>(at);
    while (start > 0 && IsTrailByte(bytes[start])) --start;
    return static_cast<int>(start);
}

} // namespace text
