// Languages (language.h).
#include "engine/data/language.h"

#include "lib/code_pages.h"
#include "lib/text_case.h"
#include "lib/toml.h"
#include "platform/log.h"

#include <array>
#include <atomic>

namespace language {

namespace {

// By platform::FileOrigin. Replaced whole, never deleted: another thread may be reading a file's text.
using Infos = std::array<Info, 4>;
const Infos kUnread;
std::atomic<const Infos*> g_infos{&kUnread};

const Info& InfoFor(platform::FileOrigin origin) {
    return (*g_infos.load(std::memory_order_acquire))[static_cast<std::size_t>(origin)];
}

// The languages told by their folder's name, the three-letter codes of ISO 639 (Chinese by its script).
struct Known {
    std::string_view folder;
    const char* name = nullptr;
    unsigned codePage = 0;
    const char* plainName = "";
};
constexpr Known kKnown[] = {
    {"RUS", "Русский", 1251},
    {"UKR", "Українська", 1251},
    {"BEL", "Беларуская", 1251},
    {"BUL", "Български", 1251},
    {"ENG", "English", 1252},
    {"DEU", "Deutsch", 1252},
    {"FRA", "Français", 1252},
    {"SPA", "Español", 1252},
    {"ITA", "Italiano", 1252},
    {"POR", "Português", 1252},
    {"POL", "Polski", 1250},
    {"CES", "Čeština", 1250},
    {"SLK", "Slovenčina", 1250},
    {"HUN", "Magyar", 1250},
    {"KOR", "한국어", 949, "Korean"},
    {"ZHS", "简体中文", 936, "Chinese (simplified)"},
    {"ZHT", "繁體中文", 950, "Chinese (traditional)"},
};

// `folder`'s language.toml over `info`.
Info ReadInfo(const std::string& folder, Info info) {
    if (folder.empty()) return info;
    const std::string path = folder + "\\" + platform::kLanguageFile;
    std::string bytes;
    if (!platform::ReadLayerFile(path, &bytes)) return info;
    toml::Document document;
    if (!document.Parse(bytes, path)) {
        ei::Log("language: %s does not read: %s", path, document.Error());
        return info;
    }
    const toml::Value root = document.Root();
    if (const std::string_view name = root["name"].String(); !name.empty()) info.name = name;
    if (const toml::Value encoding = root["encoding"]; encoding.Exists()) {
        const unsigned page = encoding.String() == "utf-8" ? 65001 : static_cast<unsigned>(encoding.Int());
        if (text::IsKnownPage(page)) info.codePage = page;
        else ei::Log("language: %s line %d: no such encoding; 1250, 1251, 1252, 936, 949, 950 or \"utf-8\"", path, encoding.Line());
    }
    if (const std::string_view font = root["font"].String(); !font.empty()) info.font = folder + "\\" + std::string(font);
    return info;
}

} // namespace

Info InfoOf(const std::string& folder) { return ReadInfo(folder, {}); }

Info LanguageInfoOf(const std::string& folder) {
    std::string_view name = std::string_view(folder).substr(folder.find_last_of('\\') + 1);
    if (name.size() > 4 && text::CompareIgnoringCase(name.substr(name.size() - 4), ".zip") == 0) name.remove_suffix(4);
    for (const Known& known : kKnown)
        if (text::CompareIgnoringCase(name, known.folder) == 0) return ReadInfo(folder, {known.name, known.plainName, known.codePage, {}});
    return ReadInfo(folder, {});
}

void Refresh(const std::string& gameFolder) {
    auto* infos = new Infos{InfoOf(gameFolder), InfoOf(platform::ModFolder()),
                            LanguageInfoOf(platform::LanguageFolder()),
                            LanguageInfoOf(platform::ModLanguageFolder())};
    g_infos.store(infos, std::memory_order_release);
    ei::Log("texts: code page %u of the game folder's, %u of the mod's, %u of the language's", (*infos)[0].codePage,
            (*infos)[1].codePage, (*infos)[2].codePage);
}

unsigned PageOf(std::string_view path) { return InfoFor(platform::OriginOf(path)).codePage; }

unsigned PageOfPlace(std::string_view place) { return InfoFor(platform::OriginOfPlace(place)).codePage; }

Font SecondFont() {
    Font font;
    constexpr platform::FileOrigin kOrigins[] = {platform::FileOrigin::Language, platform::FileOrigin::ModLanguage,
                                                 platform::FileOrigin::Mod, platform::FileOrigin::Game};
    for (const auto origin : kOrigins) {
        const std::string& file = InfoFor(origin).font;
        if (file.empty()) continue;
        if (platform::ReadLayerFile(file, &font.bytes)) return font;
        ei::Log("language: no font %s", file);
    }
    // None given: the system's, for the first of them whose texts are in a two-byte code page (a Korean mod over a game in
    // another language).
    unsigned page = 0;
    for (const auto origin : kOrigins) {
        page = InfoFor(origin).codePage;
        if (text::IsTwoBytePage(page)) break;
    }
    if (!text::IsTwoBytePage(page)) return font;
    for (const platform::SystemFont& each : platform::SystemFonts(page)) {
        if (!platform::ReadLayerFile(each.path, &font.bytes)) continue;
        ei::Log("language: the system's font %s", each.path);
        font.index = each.index;
        return font;
    }
    ei::Log("language: no font of the system's for code page %u; its characters are drawn as boxes", page);
    return font;
}

} // namespace language
