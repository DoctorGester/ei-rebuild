// The two-byte code pages (code_pages.h).
#include "lib/code_pages.h"

#include <cstddef>

namespace text {

namespace {

#include "lib/code_pages_two_byte.inc"

constexpr unsigned kFirstLead = 0x81, kLastLead = 0xFE, kFirstTrail = 0x40;
constexpr char32_t kNoCharacter = 0xFFFD;

// The character of a pair of bytes, or kNoCharacter.
char32_t OfPair(unsigned lead, unsigned trail, unsigned page) {
    if (lead < kFirstLead || lead > kLastLead || trail < kFirstTrail) return kNoCharacter;
    const std::u16string_view* rows = page == 936 ? kTwoByte936 : page == 949 ? kTwoByte949 : kTwoByte950;
    const std::u16string_view row = rows[lead - kFirstLead];
    const std::size_t at = trail - kFirstTrail;
    return at < row.size() ? row[at] : kNoCharacter;
}

} // namespace

std::u32string TwoByteCharacters(std::string_view bytes, unsigned page) {
    std::u32string characters;
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        const unsigned lead = static_cast<unsigned char>(bytes[i]);
        if (lead < 0x80) {
            characters += static_cast<char32_t>(lead);
            continue;
        }
        const unsigned trail = i + 1 < bytes.size() ? static_cast<unsigned char>(bytes[i + 1]) : 0;
        const char32_t character = OfPair(lead, trail, page);
        if (character != kNoCharacter) {
            characters += character;
            ++i;
        } else {
            characters += lead == 0x80 && page == 936 ? U'\u20AC' : U'?';
        }
    }
    return characters;
}

bool IsUtf8(std::string_view bytes) {
    for (std::size_t i = 0; i < bytes.size();) {
        const auto lead = static_cast<unsigned char>(bytes[i++]);
        if (lead < 0x80) continue;
        const int more = lead >= 0xC2 && lead < 0xE0 ? 1 : lead >= 0xE0 && lead < 0xF0 ? 2 : lead >= 0xF0 && lead < 0xF5 ? 3 : 0;
        if (more == 0) return false;
        for (int k = 0; k < more; ++k)
            if (i >= bytes.size() || (static_cast<unsigned char>(bytes[i++]) & 0xC0) != 0x80) return false;
    }
    return true;
}

} // namespace text
