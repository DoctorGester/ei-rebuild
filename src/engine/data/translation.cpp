// Translations (translation.h).
#include "engine/data/translation.h"

#include "lib/code_pages.h"
#include "lib/toml.h"
#include "platform/log.h"

#include <array>
#include <atomic>

namespace translation {

namespace {

// By platform::FileOrigin. Replaced whole, never deleted: another thread may be reading a file's text.
using Infos = std::array<Info, 3>;
const Infos kUnread;
std::atomic<const Infos*> g_infos{&kUnread};

const Info& InfoFor(platform::FileOrigin origin) {
    return (*g_infos.load(std::memory_order_acquire))[static_cast<std::size_t>(origin)];
}

} // namespace

Info InfoOf(const std::string& folder) {
    Info info;
    if (folder.empty()) return info;
    const std::string path = folder + "\\" + platform::kTranslationFile;
    std::string bytes;
    if (!platform::ReadLayerFile(path, &bytes)) return info;
    toml::Document document;
    if (!document.Parse(bytes, path)) {
        ei::Log("translation: %s does not read: %s", path, document.Error());
        return info;
    }
    const toml::Value root = document.Root();
    info.name = root["name"].String();
    if (const toml::Value encoding = root["encoding"]; encoding.Exists()) {
        const unsigned page = encoding.String() == "utf-8" ? 65001 : static_cast<unsigned>(encoding.Int());
        if (text::IsKnownPage(page)) info.codePage = page;
        else ei::Log("translation: %s line %d: no such encoding; 1250, 1251, 1252, 936, 949, 950 or \"utf-8\"", path, encoding.Line());
    }
    if (const std::string_view font = root["font"].String(); !font.empty()) info.font = folder + "\\" + std::string(font);
    return info;
}

void Refresh(const std::string& gameFolder) {
    auto* infos = new Infos{InfoOf(gameFolder), InfoOf(platform::ModFolder()), InfoOf(platform::TranslationFolder())};
    g_infos.store(infos, std::memory_order_release);
    ei::Log("texts: code page %u of the game folder's, %u of the mod's, %u of the translation's", (*infos)[0].codePage,
            (*infos)[1].codePage, (*infos)[2].codePage);
}

unsigned PageOf(std::string_view path) { return InfoFor(platform::OriginOf(path)).codePage; }

unsigned PageOfPlace(std::string_view place) { return InfoFor(platform::OriginOfPlace(place)).codePage; }

std::string FontFile() {
    for (const auto origin : {platform::FileOrigin::Translation, platform::FileOrigin::Mod, platform::FileOrigin::Game})
        if (!InfoFor(origin).font.empty()) return InfoFor(origin).font;
    return {};
}

} // namespace translation
