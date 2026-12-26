// The texts' code pages (src/engine/core/asset_text.h, lib/code_pages.h): the translations' texts into UTF-8, stored text
// both ways, where a line of Chinese breaks, how long a text is read, and the case of the letters of code page 1250; the
// folder's translation.toml (engine/data/translation.h). ei_unit_check (unit_check.cpp) and ei_port_check run it.
#include "../../src/engine/core/asset_text.h"
#include "../../src/engine/data/translation.h"
#include "../../src/lib/code_pages.h"
#include "../../src/lib/text_case.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace {

int failures = 0;

void Expect(const char* what, bool holds) {
    if (holds) return;
    ++failures;
    std::printf("ei_unit_check: asset text: %s\n", what);
}

// Text 1251 holds is stored in it, any other as UTF-8 after the mark; each reads back.
void ExpectStored(const char* what, const std::string& text, std::string_view bytes) {
    const std::string stored = text::ToStoredText(text);
    Expect(what, stored == bytes && text::FromStoredText(stored) == text);
}

// translation.toml with `toml` in it, read.
translation::Info InfoWith(const std::string& toml) {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / "ei_translation_check";
    fs::create_directories(folder);
    std::ofstream(folder / platform::kTranslationFile, std::ios::binary) << toml;
    const translation::Info info = translation::InfoOf(folder.string());
    fs::remove(folder / platform::kTranslationFile);
    fs::remove(folder);
    return info;
}

} // namespace

int RunAssetTextChecks() {
    failures = 0;
    Expect("Russian", text::FromCodePage("\xCD\xE5\xF2 \xEC\xEE\xE4\xE0", 1251) == "Нет мода");
    Expect("Polish", text::FromCodePage("\x9F" "d\x9F" "b\xB3o \xBF\xF3\xB3te", 1250) == "źdźbło żółte");
    Expect("German", text::FromCodePage("gr\xF6\xDF" "ere Schl\xE4ge", 1252) == "größere Schläge");
    Expect("Korean", text::FromCodePage("\xBB\xF5 \xB0\xD4\xC0\xD3 1", 949) == "새 게임 1");
    Expect("Simplified Chinese", text::FromCodePage("\xD3\xCE\xCF\xB7\xC9\xE8\xB6\xA8", 936) == "游戏设定");
    // Trail bytes that are ASCII signs (0x5C in the first character here).
    Expect("Traditional Chinese", text::FromCodePage("\xA5\x5C\xAF\xE0", 950) == "功能");
    Expect("UTF-8", text::FromCodePage("\xEF\xBB\xBF" "Größe", 65001) == "Größe");
    Expect("a space between two Chinese characters left out", text::FromCodePage("\xA5\x5C \xAF\xE0 A", 950) == "功能 A");
    // One broken byte costs one character.
    Expect("a broken byte", text::FromCodePage("\xFF\xBB\xF5\xB0", 949) == "?새?");
    Expect("a colour escape kept", text::FromCodePage(std::string("\007C\xBB\xF5\xB0\xBB\xF5", 7), 949) ==
                                       std::string("\007C\xBB\xF5\xB0", 5) + "새");

    // The names of files and models are Russian whatever the texts are in.
    const std::string name = "\xC3\xEE\xE1\xEB\xE8\xED";
    Expect("a name", text::FromNameText(name) == "Гоблин" && text::ToNameText("Гоблин") == name);

    ExpectStored("ASCII stored", "save 1", "save 1");
    ExpectStored("Russian stored", "Гоблин", name);
    ExpectStored("Korean stored", "새 게임", "\xEF\xBB\xBF" "새 게임");
    ExpectStored("German stored", "Größe", "\xEF\xBB\xBF" "Größe");
    ExpectStored("Russian and Korean stored", "Гоблин 새", "\xEF\xBB\xBF" "Гоблин 새");
    std::string bytes;
    for (int byte = 0x80; byte < 0x100; ++byte) (bytes += static_cast<char>(byte)) += ' ';
    Expect("every byte of 1251 both ways", text::ToStoredText(text::FromStoredText(bytes)) == bytes);

    Expect("a line breaks between Chinese characters", text::BreaksBetween(U'游', U'戏') && text::BreaksBetween(U'戏', U'A'));
    Expect("not before a closing mark nor after an opening one", !text::BreaksBetween(U'戏', U'。') && !text::BreaksBetween(U'「', U'戏'));
    Expect("nor in a Korean or an English word", !text::BreaksBetween(U'게', U'임') && !text::BreaksBetween(U'a', U'b'));
    Expect("the time a text is read", text::ReadingLength("Привет") == 6 && text::ReadingLength("새 게임") == 7 &&
                                          text::ReadingLength("游戏。") == 6);

    const translation::Info korean = InfoWith("name = \"한국어\"\nencoding = 949\nfont = \"Korean.otf\"\n");
    Expect("translation.toml", korean.name == "한국어" && korean.codePage == 949 && korean.font.ends_with("\\Korean.otf"));
    Expect("UTF-8 in translation.toml", InfoWith("encoding = \"utf-8\"\n").codePage == 65001);
    Expect("an encoding we do not know", InfoWith("encoding = 1\n").codePage == 1251);
    Expect("no translation.toml", translation::InfoOf("no such folder").codePage == 1251);

    std::string word = "ZAŻÓŁĆ GĘŚLĄ JAŹŃ ŠŽŸŒ";
    text::LowerInPlace(word.data(), word.size());
    Expect("lower case", word == "zażółć gęślą jaźń šžÿœ");
    text::UpperInPlace(word.data(), word.size());
    Expect("upper case", word == "ZAŻÓŁĆ GĘŚLĄ JAŹŃ ŠŽŸŒ");
    return failures;
}
