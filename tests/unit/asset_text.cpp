// The asset text's code pages (src/engine/core/asset_text.h): DetectCodePage on texts of each translation's alphabet,
// CodePageFor, the conversions both ways, and the case of the letters of code page 1250. ei_unit_check (unit_check.cpp)
// and ei_port_check run it.
#include "../../src/engine/core/asset_text.h"
#include "../../src/lib/text_case.h"

#include <cstdio>
#include <string>
#include <string_view>

namespace {

int failures = 0;

void Expect(const char* what, bool holds) {
    if (holds) return;
    ++failures;
    std::printf("ei_unit_check: asset text: %s\n", what);
}

// `text` (UTF-8) in code page `page`, as an asset holds it.
std::string InPage(std::string_view text, unsigned page) {
    text::SetAssetCodePage(page);
    const std::string bytes = text::ToAssetText(text);
    text::SetAssetCodePage(text::kDefaultCodePage);
    return bytes;
}

// `text` in `page` is told to be in it, and reads back.
void ExpectPage(const char* what, std::string_view text, unsigned page) {
    const std::string bytes = InPage(text, page);
    Expect(what, text::DetectCodePage(bytes, 0) == page && text::FromCodePage(bytes, page) == text &&
                     text::CodePageFor(text, 0) == page);
}

} // namespace

int RunAssetTextChecks() {
    failures = 0;
    ExpectPage("Russian", "Без модов. Новая игра", 1251);
    ExpectPage("Polish", "Wyjście z gry, wczytaj zapisaną grę: źdźbło żółte", 1250);
    ExpectPage("German", "Zurück zum Hauptmenü, größere Schläge", 1252);
    ExpectPage("French", "Où êtes-vous ? Le château brûlé, déjà", 1252);
    ExpectPage("a German title", "Könige", 1252);

    const std::string plain = "Please wait\x85 the enemy didn\x92t notice";
    Expect("signs without letters do not tell", text::DetectCodePage(plain, 0) == 0 && text::DetectCodePage(plain, 1252) == 1252);
    const std::string stray = std::string(20000, 'a') + " " + InPage("Выйти", 1251);
    Expect("a Russian line in English texts does not tell", text::DetectCodePage(stray, 0) == 0);

    // The names of files and models are Russian whatever the texts are in.
    const std::string name = InPage("Гоблин", 1251);
    text::SetAssetCodePage(1250);
    Expect("a name's code page", text::FromNameText(name) == "Гоблин" && text::ToNameText("Гоблин") == name);
    text::SetAssetCodePage(text::kDefaultCodePage);

    // Every byte of each code page goes there and back.
    for (unsigned page = 1250; page <= 1252; ++page) {
        std::string bytes;
        for (int byte = 0x80; byte < 0x100; ++byte) (bytes += static_cast<char>(byte)) += ' ';
        Expect("every byte both ways", InPage(text::FromCodePage(bytes, page), page) == bytes);
    }

    std::string word = "ZAŻÓŁĆ GĘŚLĄ JAŹŃ ŠŽŸŒ";
    text::LowerInPlace(word.data(), word.size());
    Expect("lower case", word == "zażółć gęślą jaźń šžÿœ");
    text::UpperInPlace(word.data(), word.size());
    Expect("upper case", word == "ZAŻÓŁĆ GĘŚLĄ JAŹŃ ŠŽŸŒ");
    return failures;
}
