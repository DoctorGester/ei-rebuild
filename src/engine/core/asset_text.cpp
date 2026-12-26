// Text of the code pages to UTF-8, names and stored text back; lengths, cuts and typed text by character. See asset_text.h.
#include "engine/core/asset_text.h"

#include "lib/code_pages.h"

#include <algorithm>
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

// What a stored text that 1251 cannot hold starts with, its UTF-8 after it (a text's own 1251 bytes never start so).
constexpr std::string_view kUtf8Mark = "\xEF\xBB\xBF";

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

// `bytes` in code page `page` as UTF-8. The Traditional Chinese texts have a space here and there between two characters,
// put in where the original was to break a line (it broke at spaces only): left out, lines break between any two now.
std::string ToUtf8(std::string_view bytes, unsigned page) {
    std::string text;
    if (IsTwoBytePage(page)) {
        const std::u32string characters = TwoByteCharacters(bytes, page);
        for (std::size_t i = 0; i < characters.size(); ++i)
            if (characters[i] != U' ' || i == 0 || i + 1 == characters.size() || !IsIdeographic(characters[i - 1]) ||
                !IsIdeographic(characters[i + 1]))
                AppendUtf8(text, characters[i]);
        return text;
    }
    for (char byte : bytes) AppendUtf8(text, CharacterOf(static_cast<unsigned char>(byte), page));
    return text;
}

// The characters' bytes in 1251 added to `*bytes`: false when it lacks one.
bool AppendNameBytes(const std::u32string& characters, std::string* bytes) {
    const char16_t* half = UpperHalf(kNameCodePage);
    for (char32_t c : characters) {
        if (c < 0x80) {
            *bytes += static_cast<char>(c);
            continue;
        }
        const char16_t* found = c > 0xFFFF ? half + 128 : std::find(half, half + 128, static_cast<char16_t>(c));
        if (found == half + 128) return false;
        *bytes += static_cast<char>(0x80 + (found - half));
    }
    return true;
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

} // namespace

// ---- Conversion -----------------------------------------------------------------------------------

// A colour escape's three bytes are raw (the game builds them), so they are copied as they are, and only the text
// between escapes is converted.
std::string FromCodePage(std::string_view bytes, unsigned page) {
    if (page == kUtf8CodePage) return std::string(bytes.starts_with(kUtf8Mark) ? bytes.substr(kUtf8Mark.size()) : bytes);
    if (IsAscii(bytes)) return std::string(bytes);
    std::string text;
    for (std::size_t i = 0; i < bytes.size();) {
        const std::size_t escape = NextEscape(bytes, i);
        const std::string_view plain = bytes.substr(i, escape - i);
        text += IsAscii(plain) ? std::string(plain) : ToUtf8(plain, page);
        const std::size_t length = (std::min)(kEscapeLength, bytes.size() - escape);
        text.append(bytes.data() + escape, length);
        i = escape + length;
    }
    return text;
}

std::string FromNameText(std::string_view bytes) { return FromCodePage(bytes, kNameCodePage); }

bool ToNameText(std::string_view text, std::string* out) {
    std::string bytes;
    std::u32string characters;
    for (std::size_t i = 0; i < text.size();) {
        const std::size_t escape = NextEscape(text, i);
        if (!DecodeUtf8(text.substr(i, escape - i), &characters) || !AppendNameBytes(characters, &bytes)) return false;
        const std::size_t length = (std::min)(kEscapeLength, text.size() - escape);
        bytes.append(text.data() + escape, length);
        i = escape + length;
    }
    *out = std::move(bytes);
    return true;
}

std::string ToNameText(std::string_view text) {
    std::string bytes;
    return ToNameText(text, &bytes) ? bytes : std::string(text);
}

std::string FromStoredText(std::string_view bytes) {
    return FromCodePage(bytes, bytes.starts_with(kUtf8Mark) ? kUtf8CodePage : kNameCodePage);
}

void FromStoredText(std::string* text) {
    if (!IsAscii(*text)) *text = FromStoredText(std::string_view(*text));
}

std::string ToStoredText(std::string_view text) {
    if (IsAscii(text)) return std::string(text);
    std::string bytes;
    if (ToNameText(text, &bytes)) return bytes;
    // 8-bit text that has not been converted is stored as it is.
    std::u32string characters;
    for (std::size_t i = 0; i < text.size();) {
        const std::size_t escape = NextEscape(text, i);
        if (!DecodeUtf8(text.substr(i, escape - i), &characters)) return std::string(text);
        i = escape + (std::min)(kEscapeLength, text.size() - escape);
    }
    return std::string(kUtf8Mark) += text;
}

std::u32string CodePoints(std::string_view text) {
    std::u32string characters;
    if (DecodeUtf8(text, &characters)) return characters;
    characters.clear();
    for (char byte : text) characters.push_back(CharacterOf(static_cast<unsigned char>(byte), kNameCodePage));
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

int ReadingLength(std::string_view text) {
    int length = CharacterCount(text);
    std::u32string characters;
    if (!IsAscii(text) && DecodeUtf8(text, &characters))
        for (char32_t c : characters) length += IsWide(c);
    return length;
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
