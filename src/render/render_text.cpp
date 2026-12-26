// Interface text without GDI: fonts, glyph atlas, DrawText-compatible layout. See render_text.h and
// docs/notes/ui-native.md, section 2.
#include "render_text.h"

#include "lib/code_pages.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

#pragma warning(push, 0)
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb/stb_truetype.h"
#pragma warning(pop)

namespace render::text {

// ---- Fonts --------------------------------------------------------------------------------------------

static int RoundToInt(float value) { return static_cast<int>(std::floor(value + 0.5f)); }

static int ReadU16(const unsigned char* p) { return (p[0] << 8) | p[1]; }
static int ReadS16(const unsigned char* p) { return static_cast<std::int16_t>(ReadU16(p)); }

// A parsed font with the table values GDI's metrics come from.
struct FontFile {
    std::span<const unsigned char> data;
    stbtt_fontinfo info{};
    int unitsPerEm = 2048;
    int winAscent = 0, winDescent = 0;     // OS/2: GDI's tmAscent / tmDescent
    int averageWidth = 0;                  // OS/2 xAvgCharWidth: tmAveCharWidth
    int hheaAscent = 0, hheaDescent = 0, hheaLineGap = 0;
    int index = 0;                         // the font's number in a collection (.ttc)
    std::string bytes;                     // `data`'s, of a font read from a file (SetSecondFont)

    const unsigned char* Table(const char* tag) const {
        if (data.size() < 12) return nullptr;
        const std::size_t start = static_cast<std::size_t>(stbtt_GetFontOffsetForIndex(data.data(), index));
        if (start + 12 > data.size()) return nullptr;
        const int tables = ReadU16(&data[start + 4]);
        for (int i = 0; i < tables; ++i) {
            const std::size_t record = start + 12 + 16 * static_cast<std::size_t>(i);
            if (record + 16 > data.size()) return nullptr;
            if (std::memcmp(&data[record], tag, 4) != 0) continue;
            const std::size_t offset = (std::size_t(data[record + 8]) << 24) | (std::size_t(data[record + 9]) << 16) |
                                       (std::size_t(data[record + 10]) << 8) | data[record + 11];
            return offset < data.size() ? &data[offset] : nullptr;
        }
        return nullptr;
    }

    bool Parse() {
        const int start = stbtt_GetFontOffsetForIndex(data.data(), index);
        if (start < 0 || !stbtt_InitFont(&info, data.data(), start)) return false;
        if (const unsigned char* head = Table("head")) unitsPerEm = ReadU16(head + 18);
        stbtt_GetFontVMetrics(&info, &hheaAscent, &hheaDescent, &hheaLineGap);
        winAscent = hheaAscent;
        winDescent = -hheaDescent;
        if (const unsigned char* os2 = Table("OS/2")) {
            averageWidth = ReadS16(os2 + 2);
            winAscent = ReadU16(os2 + 74);
            winDescent = ReadU16(os2 + 76);
        }
        // Times New Roman's xAvgCharWidth (821) is the old OS/2 weighted average of 'a'..'z' and
        // the space; Liberation's is the plain average of all glyphs (much wider). Recompute the old
        // way, so tab stops come out as GDI's (equal for a fixed-pitch font).
        static const int kWeights[27] = {64, 14, 27, 35, 100, 20, 14, 42, 63, 3, 6, 35, 20, 56,
                                         56, 17, 4, 49, 56, 71, 31, 10, 18, 3, 18, 2, 166};
        int weighted = 0;
        bool complete = true;
        for (int i = 0; i < 27 && complete; ++i) {
            const int codepoint = i < 26 ? 'a' + i : ' ';
            complete = stbtt_FindGlyphIndex(&info, codepoint) != 0;
            int advance = 0, bearing = 0;
            stbtt_GetCodepointHMetrics(&info, codepoint, &advance, &bearing);
            weighted += kWeights[i] * advance;
        }
        if (complete) averageWidth = (weighted + 500) / 1000;
        return unitsPerEm > 0;
    }
};

// The parsed font files by their data (FontForFace's), each shared by the fonts made from it while one lives.
static std::map<const unsigned char*, std::weak_ptr<FontFile>> g_fontFiles;

static std::shared_ptr<FontFile> ParseFontFile(std::span<const unsigned char> data) {
    if (auto parsed = g_fontFiles[data.data()].lock()) return parsed;
    auto font = std::make_shared<FontFile>();
    font->data = data;
    if (font->data.empty() || !font->Parse()) return nullptr;
    g_fontFiles[data.data()] = font;
    return font;
}

// SetSecondFont's, null for none, and its number, part of the key of the fonts kept.
static std::shared_ptr<const FontFile> g_secondFont;
static int g_secondFontNumber = 0;

bool SetSecondFont(std::string bytes, int index) {
    ++g_secondFontNumber;
    g_secondFont.reset();
    if (bytes.empty()) return true;
    auto font = std::make_shared<FontFile>();
    font->bytes = std::move(bytes);
    font->index = index;
    font->data = {reinterpret_cast<const unsigned char*>(font->bytes.data()), font->bytes.size()};
    if (font->data.size() < 12 || !font->Parse()) return false;
    g_secondFont = std::move(font);
    return true;
}

// stb_truetype at one em height; a character the font lacks from the second font, at the same em height. Control
// characters (below U+0020) have no advance and no ink, as they have in GDI's DrawText with the TrueType fonts the game
// uses.
class StbFont final : public Font {
public:
    StbFont(std::shared_ptr<FontFile> newFile, int pixels) : file(std::move(newFile)), second(g_secondFont) {
        if (second) secondScale = static_cast<float>(pixels) / static_cast<float>(second->unitsPerEm);
        scale = static_cast<float>(pixels) / static_cast<float>(file->unitsPerEm);
        metrics.ascent = RoundToInt(file->winAscent * scale);
        metrics.descent = RoundToInt(file->winDescent * scale);
        metrics.height = metrics.ascent + metrics.descent;
        metrics.cellAscent = static_cast<int>(std::ceil(file->winAscent * scale));
        metrics.cellDescent = static_cast<int>(std::ceil(file->winDescent * scale));
        const int hheaHeight = file->hheaAscent - file->hheaDescent + file->hheaLineGap;
        const int winHeight = file->winAscent + file->winDescent;
        metrics.lineGap = std::max(0, RoundToInt((hheaHeight - winHeight) * scale));
        metrics.averageWidth = RoundToInt(file->averageWidth * scale);
    }

    const FontMetrics& Metrics() const override { return metrics; }

    GlyphMetrics Glyph(char32_t ch) const override {
        GlyphMetrics glyph;
        if (ch < 0x20) return glyph;
        const Found at = Find(ch);
        int advance = 0, bearing = 0;
        stbtt_GetGlyphHMetrics(at.info, at.index, &advance, &bearing);
        glyph.advance = RoundToInt(advance * at.scale);
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        stbtt_GetGlyphBitmapBox(at.info, at.index, at.scale, at.scale, &x0, &y0, &x1, &y1);
        if (x1 > x0 && y1 > y0) {
            glyph.left = x0;
            glyph.top = y0;
            glyph.width = x1 - x0;
            glyph.height = y1 - y0;
        }
        return glyph;
    }

    int Kerning(char32_t left, char32_t right) const override {
        const int kern = stbtt_GetCodepointKernAdvance(&file->info, static_cast<int>(left), static_cast<int>(right));
        return RoundToInt(kern * scale);
    }

    void Rasterise(char32_t ch, std::uint8_t* out, int pitch) const override {
        const GlyphMetrics glyph = Glyph(ch);
        if (glyph.width <= 0) return;
        const Found at = Find(ch);
        stbtt_MakeGlyphBitmap(at.info, out, glyph.width, glyph.height, pitch, at.scale, at.scale, at.index);
    }

private:
    static constexpr char32_t kLastControl = 0x9F;
    static constexpr int kWhiteSquare = 0x25A1;
    struct Found {
        const stbtt_fontinfo* info = nullptr;
        int index = 0;
        float scale = 1.0f;
    };
    // The glyph for `ch`: the font's own, the second font's, or a box (Liberation's own sign for a missing one is empty).
    Found Find(char32_t ch) const {
        const int index = stbtt_FindGlyphIndex(&file->info, static_cast<int>(ch));
        const int other = index == 0 && second ? stbtt_FindGlyphIndex(&second->info, static_cast<int>(ch)) : 0;
        if (other != 0) return {&second->info, other, secondScale};
        const bool box = index == 0 && ch > kLastControl;
        return {&file->info, box ? stbtt_FindGlyphIndex(&file->info, kWhiteSquare) : index, scale};
    }

    std::shared_ptr<FontFile> file;
    std::shared_ptr<const FontFile> second;
    float scale = 1.0f, secondScale = 1.0f;
    FontMetrics metrics;
};

constexpr int kAtlasPadding = 1;   // empty pixels between glyphs, so bilinear sampling would not bleed
static int AtlasWidthFor(const Font& font) {
    const int wanted = font.Metrics().height * 16;
    int width = 256;
    while (width < wanted && width < 4096) width *= 2;
    return width;
}

constexpr char32_t kLowCharacters = 0x500;   // Latin, Greek and Cyrillic: advances in a flat table

static bool IsLineBreak(char32_t ch) { return ch == U'\r' || ch == U'\n'; }
static bool IsWhite(char32_t ch) { return ch == U' ' || ch == U'\t'; }

// Uniscribe splits text into runs by script and kerns only within a run; characters of no script
// (spaces, digits, punctuation) join the run before them. 1 Latin, 2 Cyrillic, 0 none.
static int Script(char32_t ch) {
    if ((ch >= U'A' && ch <= U'Z') || (ch >= U'a' && ch <= U'z')) return 1;
    if (ch >= 0xC0 && ch <= 0x24F && ch != 0xD7 && ch != 0xF7) return 1;
    if (ch >= 0x400 && ch <= 0x52F) return 2;
    return 0;
}

// The width of "..." (DT_END_ELLIPSIS).
static int EllipsisWidth(TextFont& font) { return 3 * font.Advance(U'.') + 2 * font.Kerning(U'.', U'.'); }

class LineMaker {
public:
    LineMaker(TextFont& newFont, std::u32string_view newText, Format newFormat)
        : font(newFont), text(newText), format(newFormat), prefixes(!(lib::Has(newFormat, Format::NoPrefix))),
          expandTabs(lib::Has(newFormat, Format::ExpandTabs)), tabLength(8 * newFont.Metrics().averageWidth) {}

    // Calls visit(index, character, x) for each character drawn of [begin, end) from x = origin;
    // returns the pen position after the last one. `prefix(index, x, width)` gets each prefix
    // character (its underline), and index -1 where a tab starts a new segment.
    template <class Visit, class Prefix>
    int Walk(int begin, int end, int origin, Visit&& visit, Prefix&& prefix) {
        int x = origin;
        char32_t previous = 0;   // kerning pairs stay within a tab segment
        int run = 0;             // the script of the current run (see Script)
        // A prefix character's underline reaches the next character's (kerned) position, so it is
        // reported once that is known.
        int pending = -1, pendingX = 0, pendingAdvance = 0;
        auto flush = [&](int width) {
            if (pending >= 0) prefix(pending, pendingX, width);
            pending = -1;
        };
        for (int i = begin; i < end; ++i) {
            char32_t ch = text[i];
            bool prefixed = false;
            if (ch == U'&' && prefixes) {
                if (i + 1 >= end) continue;   // a trailing '&' draws nothing
                ++i;
                ch = text[i];
                prefixed = ch != U'&';   // "&&" is a literal '&'
            }
            if (ch == U'\t') {
                flush(pendingAdvance);
                if (expandTabs) {
                    const int stop = tabLength > 0 ? origin + ((x - origin) / tabLength + 1) * tabLength : x;
                    if (prefixed) prefix(i, x, stop - x);   // a prefixed tab is underlined to its stop
                    prefix(-1, 0, 0);
                    x = stop;
                } else if (prefixed) {
                    // Not expanded: no width and no ink; as the segment's last prefix it leaves no underline.
                    prefix(i, x, 0);
                }
                previous = 0;   // no kerning pair across a tab
                continue;
            }
            const int script = Script(ch);
            if (previous && (script == 0 || run == 0 || script == run)) x += font.Kerning(previous, ch);
            if (script) run = script;
            flush(x - pendingX);
            if (prefixed) {
                pending = i;
                pendingX = x;
                pendingAdvance = font.Advance(ch);
            }
            visit(i, ch, x);
            x += font.Advance(ch);
            previous = ch;
        }
        flush(pendingAdvance);
        return x;
    }

    int Width(int begin, int end) {
        return Walk(begin, end, 0, [](int, char32_t, int) {}, [](int, int, int) {});
    }

    // The end of the word starting at `at` (see the rules above).
    int WordEnd(int at) const {
        const int size = static_cast<int>(text.size());
        if (IsWhite(text[at])) return at + 1;
        int end = at;
        while (end < size && !IsWhite(text[end]) && !IsLineBreak(text[end]) &&
               (end == at || !::text::BreaksBetween(text[end - 1], text[end]))) ++end;
        return end;
    }

    struct Line {
        int begin = 0, end = 0, next = 0;
        bool lastBreak = false;  // ended at a CR / LF that was the text's last character(s)
    };

    // The line starting at `begin`, and where the next one starts.
    Line Next(int begin, int rectWidth) {
        const int size = static_cast<int>(text.size());
        Line line{begin, begin, begin, false};
        if (lib::Has(format, Format::SingleLine)) {    // the whole text, CR and LF as characters, no word breaks
            line.end = line.next = size;
            return line;
        }
        int at = begin;
        bool wrapped = false;
        if (lib::Has(format, Format::WordBreak)) {
            while (at < size && !IsLineBreak(text[at])) {
                const int wordEnd = WordEnd(at);
                if (Width(begin, wordEnd) > rectWidth) {
                    // A first word too wide for the rectangle is a line of its own, even when a line
                    // break follows it (that break then makes an empty line).
                    line.end = line.next = at != begin ? at : wordEnd;
                    wrapped = true;
                    break;
                }
                at = wordEnd;
            }
        } else {
            while (at < size && !IsLineBreak(text[at])) ++at;
        }
        if (wrapped) {
            if (!(lib::Has(format, Format::Right)) && line.next < size && IsWhite(text[line.next])) ++line.next;
            if (lib::Has(format, Format::Right | Format::Center) && line.end > line.begin && IsWhite(text[line.end - 1])) --line.end;
            return line;
        }
        line.end = line.next = at;
        if (at < size) {
            const char32_t first = text[at];
            line.next = at + 1;
            if (line.next < size && IsLineBreak(text[line.next]) && text[line.next] != first) ++line.next;
            line.lastBreak = line.next >= size;
        }
        return line;
    }

private:
    TextFont& font;
    std::u32string_view text;
    Format format = {};
    bool prefixes = false, expandTabs = false;
    int tabLength = 0;
};

std::unique_ptr<Font> LoadFont(std::span<const unsigned char> data, int pixels) {
    if (pixels <= 0) return nullptr;
    auto file = ParseFontFile(data);
    if (!file) return nullptr;
    return std::make_unique<StbFont>(std::move(file), pixels);
}

int PointSizeToPixels(int tenths, int dpi) { return dpi * tenths / 720; }

// ---- Glyph atlas --------------------------------------------------------------------------------------

GlyphAtlas::GlyphAtlas(const Font& newFont, bool newSmoothing)
    : font(newFont), smoothing(newSmoothing), width(AtlasWidthFor(newFont)) {}

const AtlasGlyph& GlyphAtlas::Get(char32_t ch) {
    auto found = glyphs.find(ch);
    if (found != glyphs.end()) return found->second;
    AtlasGlyph& glyph = glyphs[ch];
    glyph.metrics = font.Glyph(ch);
    Place(glyph, ch);
    return glyph;
}

void GlyphAtlas::Place(AtlasGlyph& glyph, char32_t ch) {
    const int w = glyph.metrics.width, h = glyph.metrics.height;
    if (w <= 0 || h <= 0) return;
    if (w + kAtlasPadding > width) {
        // Wider than the atlas (not at interface sizes): keep the metrics, draw nothing.
        glyph.metrics.width = glyph.metrics.height = 0;
        return;
    }
    if (shelfX + w + kAtlasPadding > width) {
        shelfY += shelfHeight;
        shelfX = 0;
        shelfHeight = 0;
    }
    if (shelfY + h + kAtlasPadding > height) {
        int newHeight = std::max(height, 64);
        while (shelfY + h + kAtlasPadding > newHeight) newHeight *= 2;
        pixels.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(newHeight), 0);
        height = newHeight;
    }
    glyph.atlasX = shelfX;
    glyph.atlasY = shelfY;
    std::uint8_t* out = &pixels[static_cast<std::size_t>(shelfY) * static_cast<std::size_t>(width) + static_cast<std::size_t>(shelfX)];
    font.Rasterise(ch, out, width);
    if (!smoothing) {
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                std::uint8_t& value = out[y * width + x];
                value = value >= 128 ? 255 : 0;
            }
    }
    shelfX += w + kAtlasPadding;
    shelfHeight = std::max(shelfHeight, h + kAtlasPadding);
    ++generation;
}

// ---- Fonts with atlases -------------------------------------------------------------------------------

TextFont::TextFont(std::unique_ptr<Font> newFont, bool smoothing)
    : font(std::move(newFont)), atlas(*font, smoothing), lowAdvances(kLowCharacters, -1) {}

int TextFont::Kerning(char32_t left, char32_t right) {
    const std::uint64_t key = (std::uint64_t(left) << 32) | right;
    auto found = kerning.find(key);
    if (found != kerning.end()) return found->second;
    const int kern = font->Kerning(left, right);
    kerning.emplace(key, kern);
    return kern;
}

int TextFont::Advance(char32_t ch) {
    if (ch < kLowCharacters) {
        int& advance = lowAdvances[ch];
        if (advance < 0) advance = font->Glyph(ch).advance;
        return advance;
    }
    auto found = advances.find(ch);
    if (found != advances.end()) return found->second;
    const int advance = font->Glyph(ch).advance;
    advances.emplace(ch, advance);
    return advance;
}

bool Draws(std::string_view face, std::u32string_view text) {
    const std::shared_ptr<FontFile> own = ParseFontFile(FontForFace(face));
    const auto has = [](const FontFile* font, char32_t ch) {
        return font && stbtt_FindGlyphIndex(&font->info, static_cast<int>(ch)) != 0;
    };
    return std::all_of(text.begin(), text.end(), [&](char32_t ch) { return has(own.get(), ch) || has(g_secondFont.get(), ch); });
}

std::string FontKey(std::string_view face, int pixels, bool smoothing) {
    return std::string(face) + '|' + std::to_string(pixels) + (smoothing ? "|1|" : "|0|") + std::to_string(g_secondFontNumber);
}

// GetTextFont's fonts by FontKey (null: the face could not be loaded), kept for the process. Built
// before main, so destroyed after the exit functions the game registers; the fonts hold only memory.
static std::map<std::string, std::unique_ptr<TextFont>> g_textFonts;

TextFont* GetTextFont(std::string_view face, int pixels, bool smoothing) {
    const std::string key = FontKey(face, pixels, smoothing);
    auto found = g_textFonts.find(key);
    if (found != g_textFonts.end()) return found->second.get();
    std::unique_ptr<TextFont>& slot = g_textFonts[key];
    if (auto font = LoadFont(FontForFace(face), pixels))
        slot = std::make_unique<TextFont>(std::move(font), smoothing);
    return slot.get();
}

// ---- Code page ----------------------------------------------------------------------------------------

std::u32string DecodeCp1251(const char* text, int count) {
    if (!text) return {};
    const std::size_t length = count < 0 ? std::strlen(text) : static_cast<std::size_t>(count);
    std::u32string out;
    out.reserve(length);
    for (std::size_t i = 0; i < length; ++i)
        out.push_back(::text::CharacterOf(static_cast<unsigned char>(text[i]), 1251));
    return out;
}

// ---- Layout -------------------------------------------------------------------------------------------
// DrawText-compatible layout rules (measured against user32's DrawTextA on Windows 10 with fixed-pitch fonts;
// tools/text_check checks each): docs/notes/ui-native.md, "DrawText layout rules".

void Layout(TextFont& font, std::u32string_view text, const Rect& rect, Format format, TextLayout& out) {
    out = TextLayout{};
    out.rect = rect;
    out.clip = rect;
    out.clipped = !(lib::Has(format, Format::NoClip));
    const bool calc = lib::Has(format, Format::CalcRect);
    if (text.empty() && !(lib::Has(format, Format::SingleLine))) {   // (a single line is one line high, empty or not)
        if (calc) {
            out.rect.right = rect.left;
            out.rect.bottom = rect.top;
        }
        out.result = 1;
        return;
    }

    const FontMetrics& metrics = font.Metrics();
    const int rectWidth = rect.Width();
    LineMaker maker(font, text, format);
    GlyphAtlas& atlas = font.Atlas();
    const int size = static_cast<int>(text.size());
    int y = rect.top;
    // One line centred in the rectangle's height: half the room left, rounded towards zero (also when negative).
    if ((lib::Has(format, Format::SingleLine)) && (lib::Has(format, Format::VCenter))) y = rect.top + (rect.Height() - metrics.height) / 2;
    int widest = 0;
    int at = 0;
    for (;;) {
        LineMaker::Line line = maker.Next(at, rectWidth);
        int width = maker.Width(line.begin, line.end);
        // DT_END_ELLIPSIS: a line wider than the rectangle loses characters from its end until it fits with "..."
        // after it (the fit measured without the kerning between the last character kept and the dots, which the
        // drawing has: DrawText draws the shortened text whole).
        bool ellipsis = false;
        int dotsKerning = 0;
        if ((lib::Has(format, Format::EndEllipsis)) && width > rectWidth) {
            const int dots = EllipsisWidth(font);
            while (line.end > line.begin && maker.Width(line.begin, line.end) + dots > rectWidth) --line.end;
            if (line.end > line.begin) dotsKerning = font.Kerning(text[line.end - 1], U'.');
            width = maker.Width(line.begin, line.end) + dotsKerning + dots;
            ellipsis = true;
        }
        widest = std::max(widest, width);
        int x = rect.left;
        if (lib::Has(format, Format::Right)) x = rect.right - width;
        else if (lib::Has(format, Format::Center)) x = rect.left + ((rectWidth - width) >> 1);   // rounds down, also when the line is wider
        out.lines.push_back({line.begin, line.end, x, y, width});
        if (!calc) {
            bool underlined = false, underlinedTab = false;
            int underlineX = 0, underlineWidth = 0;
            auto flush = [&] {
                if (!underlined || underlineWidth <= 0) return;
                // An expanded tab's underline sits one pixel higher than a character's.
                const int top = y + metrics.ascent + (underlinedTab ? 0 : 1);
                out.underlines.push_back({underlineX, top, underlineX + underlineWidth, top + 1});
                underlined = false;
            };
            auto place = [&](char32_t ch, int where) {
                const AtlasGlyph& glyph = atlas.Get(ch);
                if (glyph.metrics.width <= 0) return;
                out.quads.push_back({glyph.atlasX, glyph.atlasY, glyph.metrics.width, glyph.metrics.height,
                                     where + glyph.metrics.left, y + metrics.ascent + glyph.metrics.top});
            };
            int lineEnd = maker.Walk(
                line.begin, line.end, x,
                [&](int, char32_t ch, int where) { place(ch, where); },
                [&](int index, int pen, int advance) {
                    if (index < 0) {
                        flush();
                        return;
                    }
                    underlined = true;
                    underlinedTab = text[index] == U'\t';
                    underlineX = pen;
                    underlineWidth = advance;
                });
            flush();
            lineEnd += dotsKerning;
            for (int dot = 0; ellipsis && dot < 3; ++dot) {
                place(U'.', lineEnd);
                lineEnd += font.Advance(U'.') + (dot < 2 ? font.Kerning(U'.', U'.') : 0);
            }
        }
        y += metrics.height;
        if (!line.lastBreak && line.next >= size) break;
        if (!calc && out.clipped && y > rect.bottom) {
            // Stopped below the rectangle: a line break ending the text still counts its empty line.
            if (IsLineBreak(text.back())) y += metrics.height;
            break;
        }
        if (line.lastBreak) {
            // The text ends with a line break: one more, empty line.
            out.lines.push_back({size, size, rect.left, y, 0});
            y += metrics.height;
            break;
        }
        at = line.next;
    }
    out.result = y - rect.top;
    if (calc) {
        out.rect.right = rect.left + widest;
        out.rect.bottom = y;
        // A word wider than the rectangle widens it, and DT_CALCRECT wraps the text again at that width.
        if ((lib::Has(format, Format::WordBreak)) && widest > rectWidth) {
            Rect wider = rect;
            wider.right = rect.left + widest;
            Layout(font, text, wider, format, out);
        }
    }
}

Size TextExtent(TextFont& font, std::u32string_view text) {
    // An empty text measures 0 x 0, as GDI's GetTextExtentPoint32 does: the tooltips add no row for the empty
    // line after a text's final line break.
    if (text.empty()) return Size{0, 0};
    Size extent;
    for (char32_t ch : text) extent.w += font.Advance(ch);
    extent.h = font.Metrics().height;
    return extent;
}

// ---- CPU composition ----------------------------------------------------------------------------------

void ComposeAgainstBlack(TextFont& font, const TextLayout& layout, std::uint32_t colour, std::uint32_t* pixels,
                         int width, int height, int pitch) {
    int x0 = 0, y0 = 0, x1 = width, y1 = height;
    if (layout.clipped) {
        x0 = std::max(x0, layout.clip.left);
        y0 = std::max(y0, layout.clip.top);
        x1 = std::min(x1, layout.clip.right);
        y1 = std::min(y1, layout.clip.bottom);
    }
    if (x1 <= x0 || y1 <= y0) return;
    const int w = x1 - x0;
    std::vector<std::uint8_t> coverage(static_cast<std::size_t>(w) * static_cast<std::size_t>(y1 - y0), 0);
    auto at = [&](int x, int y) -> std::uint8_t& {
        return coverage[static_cast<std::size_t>(y - y0) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x - x0)];
    };
    const GlyphAtlas& atlas = font.Atlas();
    for (const GlyphQuad& quad : layout.quads) {
        const int qx0 = std::max(x0, quad.x), qx1 = std::min(x1, quad.x + quad.width);
        const int qy0 = std::max(y0, quad.y), qy1 = std::min(y1, quad.y + quad.height);
        for (int y = qy0; y < qy1; ++y) {
            const std::uint8_t* source = atlas.Pixels() + static_cast<std::size_t>(quad.atlasY + y - quad.y) * static_cast<std::size_t>(atlas.Width()) +
                                         static_cast<std::size_t>(quad.atlasX - quad.x);
            for (int x = qx0; x < qx1; ++x) at(x, y) = std::max(at(x, y), source[x]);
        }
    }
    for (const Rect& line : layout.underlines) {
        for (int y = std::max(y0, line.top); y < std::min(y1, line.bottom); ++y)
            for (int x = std::max(x0, line.left); x < std::min(x1, line.right); ++x) at(x, y) = 255;
    }
    const unsigned red = colour & 0xFF, green = (colour >> 8) & 0xFF, blue = (colour >> 16) & 0xFF;
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            const unsigned cover = at(x, y);
            if (!cover) continue;
            auto shade = [cover](unsigned channel) { return (channel * cover + 127) / 255; };
            pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(pitch) + static_cast<std::size_t>(x)] =
                0xFF000000u | (shade(red) << 16) | (shade(green) << 8) | shade(blue);
        }
    }
}

} // namespace render::text
