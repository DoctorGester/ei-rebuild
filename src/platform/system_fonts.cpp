// The system's fonts for Korean and Chinese texts (platform.h, SystemFonts): by their usual places, those of a serif
// first (the game's own font is one).
#include "platform/platform.h"

namespace platform {

std::vector<SystemFont> SystemFonts(unsigned page) {
    std::vector<SystemFont> fonts;
#if defined(_WIN32)
    std::string folder = EnvironmentVariable("SystemRoot");
    if (folder.empty()) folder = "C:\\Windows";
    folder += "\\Fonts\\";
    if (page == 949) fonts = {{"batang.ttc"}, {"malgun.ttf"}};
    else if (page == 936) fonts = {{"simsun.ttc"}, {"msyh.ttc"}};
    else fonts = {{"mingliu.ttc"}, {"msjh.ttc"}};
    for (SystemFont& font : fonts) font.path = folder + font.path;
#elif defined(__APPLE__)
    const std::string folder = "\\System\\Library\\Fonts\\";
    if (page == 949) fonts = {{folder + "Supplemental\\AppleMyungjo.ttf"}, {folder + "AppleSDGothicNeo.ttc"}};
    else fonts = {{folder + "Supplemental\\Songti.ttc"}, {folder + "STHeiti Light.ttc"}};
#else
    // The Noto CJK collections: Japanese, Korean, simplified and traditional Chinese.
    const int index = page == 949 ? 1 : page == 936 ? 2 : 3;
    for (const char* name : {"NotoSerifCJK-Regular.ttc", "NotoSansCJK-Regular.ttc"})
        for (const char* folder : {"opentype\\noto\\", "noto-cjk\\", "google-noto-serif-cjk-fonts\\", "google-noto-sans-cjk-fonts\\"})
            fonts.push_back({std::string("\\usr\\share\\fonts\\") + folder + name, index});
#endif
    return fonts;
}

} // namespace platform
