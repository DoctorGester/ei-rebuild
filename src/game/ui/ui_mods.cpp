// The mod window (ModWindow, ui_mods.h) in the look of the save / load window. See docs/notes/mods.md, "The mod window".
#include "game/ui/ui_mods.h"

#include "engine/models/texture.h"
#include "game/app/app.h"
#include "platform/log.h"
#include "game/ui/screen_layout.h"
#include "game/ui/ui_menu_pieces.h"
#include "game/ui/ui_mesh.h"
#include "game/ui/ui_message_box.h"
#include "game/ui/ui_options.h"
#include "lib/png.h"
#include "platform/platform.h"

#include <algorithm>
#include <utility>

namespace {

constexpr int kRowHeight = 24;
constexpr int kListTop = 108;                               // the first row's (layout)
constexpr Rect kSurfaceRect{100, 100, 700, 500};
constexpr Rect kPictureRect{410, 100, 700, 320};
constexpr int kDetailsWithPicture = 344, kDetailsPlain = 104;
constexpr int kDetailsLeft = 420, kDetailsRight = 692, kDetailsBottom = 482;
constexpr int kTitleHeight = 28, kLineHeight = 20, kTextGap = 10;   // the details' lines, the space below them
constexpr std::uint32_t kClose = 0x120001;                  // the interface's pending value: this window closes
constexpr std::uint32_t kDimColour = 0xA0A0A0;
constexpr float kDimIcon = 0.35f;

// The window's own texts, which the game's texts lack: in Russian where the game's are (GameTextsInRussian).
struct WindowTexts {
    const char* title = nullptr;
    const char* playing = nullptr;      // before the title of the mod played, in the main menu
    const char* noMod = nullptr;
    const char* noModText = nullptr;    // the description of the game without a mod
    const char* singlePlayer = nullptr;
    const char* multiplayer = nullptr;
    const char* played = nullptr;
    const char* play = nullptr;
    const char* close = nullptr;
    const char* noConfig = nullptr;
    const char* badConfig = nullptr;
    const char* badZip = nullptr;
};
constexpr WindowTexts kRussian = {
    "Моды", "Мод: ", "Без мода",
    "Игра без изменений.\n\nМоды кладут в папку starter\\Mods в папке игры: каждый - отдельная папка или файл .zip. "
    "У каждого мода свои сохранения.",
    "Для одиночной игры", "Для сетевой игры", "Сейчас в игре", "Играть", "Закрыть",
    "Этот мод нельзя запустить: в его папке нет файла config.reg. Возможно, он лежит на одну папку глубже или это не мод.",
    "Этот мод нельзя запустить: его файл config.reg не читается.",
    "Этот мод нельзя запустить: архив .zip не открывается."};
constexpr WindowTexts kEnglish = {
    "Mods", "Mod: ", "No mod",
    "The game as it is.\n\nMods go in the folder starter\\Mods of the game's folder, each a folder or a .zip file of its "
    "own. Every mod has its own saves.",
    "For single player games", "For multiplayer games", "Played now", "Play", "Close",
    "This mod cannot be played: there is no config.reg in its folder. It may lie one folder deeper, or this is no mod.",
    "This mod cannot be played: its config.reg does not read.",
    "This mod cannot be played: the .zip file does not open."};

const WindowTexts& Texts() { return GameTextsInRussian() ? kRussian : kEnglish; }

const char* ProblemText(modlist::Problem problem) {
    if (problem == modlist::Problem::NoConfig) return Texts().noConfig;
    return problem == modlist::Problem::BadZip ? Texts().badZip : Texts().badConfig;
}

} // namespace

std::string ModLineText() {
    const std::string folder = platform::ModFolder();
    return folder.empty() ? Texts().title : Texts().playing + modlist::TitleOf(folder);
}

ModWindow::~ModWindow() {
    if (picture) picture->Release();
}

void ModWindow::CreateScreen() {
    rect = Rect{0, 0, 800, 600};
    LoadTexture("saveload", TextureKind::Interface);

    okIcon = AddBlankSprite();
    okIcon->SetRectangle(kDialogDepth, kSpriteScale, 213.0f, 526.0f, 287.0f, 574.0f, 0x51, 2, 0x9B, 0x32);
    AddBlankSprite()->SetRectangle(kDialogDepth, kSpriteScale, 513.0f, 526.0f, 587.0f, 574.0f, 0xA0, 2, 0xEA, 0x32);
    okButton = AddRect(this, 213, 526, 287, 574);
    okButton->SetTipString(Texts().play);
    cancelButton = AddRect(this, 513, 526, 587, 574);
    cancelButton->SetTipString(Texts().close);

    pictureSprite = AddBlankSprite();
    pictureSprite->visible = false;
    marker = AddBlankSprite();
    marker->SetRectangle(kDialogDepth, kSpriteScale, 108.0f, 108.0f, 370.0f, 132.0f, 0, 0, kUiTextureSize, kUiTextureSize);
    marker->texture = nullptr;
    marker->flatColour = 0xC8A06800;
    marker->flags |= FigureMeshFlag::Flat;
    Frame(this, 2.0f, 95.0f, 95.0f, 395.0f, 505.0f);
    Shade(this, 5.0f, 100.0f, 100.0f, 390.0f, 500.0f);
    const auto panels = [this](std::vector<UiMesh*>* meshes, auto&& add) {
        const std::size_t before = sceneObjects.size();
        add();
        meshes->assign(sceneObjects.begin() + static_cast<std::ptrdiff_t>(before), sceneObjects.end());
    };
    panels(&pictureLayout, [this] {
        Frame(this, 2.0f, 405.0f, 95.0f, 705.0f, 325.0f);
        Shade(this, 5.0f, 410.0f, 100.0f, 700.0f, 320.0f);
        Frame(this, 2.0f, 405.0f, 335.0f, 705.0f, 505.0f);
        Shade(this, 5.0f, 410.0f, 340.0f, 700.0f, 500.0f);
    });
    panels(&plainLayout, [this] {
        Frame(this, 2.0f, 405.0f, 95.0f, 705.0f, 505.0f);
        Shade(this, 5.0f, 410.0f, 100.0f, 700.0f, 500.0f);
    });

    for (int row = 0; row < kVisibleRows; ++row) {
        const int top = kListTop + row * kRowHeight;
        rows[row] = AddRect(this, 108, top, 370, top + kRowHeight);
    }
    AddSurface(NewSurface(kSurfaceRect))->PaintWith([this](UiSurface& out) { PaintList(out); });
    scrollbar = AddChild(std::make_unique<UiScrollbar>(Rect{108, 108, 384, 492}, 3.0f, 0, 1.0f));
    description = AddChild(std::make_unique<UiScrollText>("", Rect{kDetailsLeft, kDetailsPlain, kDetailsRight, kDetailsBottom}, 3.0f));
    description->align = kAlignLeft;

    // The title on a plate of ours: the other menu windows' stones carry their words, some mods' in the stone itself.
    Frame(this, 2.0f, 315.0f, 45.0f, 485.0f, 85.0f);
    Shade(this, 5.0f, 320.0f, 50.0f, 480.0f, 80.0f);
    AddSurface(NewSurface(Rect{320, 50, 480, 80}))->PaintWith([](UiSurface& out) {
        out.DrawTextIn(Texts().title, Rect{0, 3, 160, 30}, TextStyle{2, kUiTextColour, render::text::Format::Center});
    });

    mods = modlist::Scan(app::GameFolder(), platform::ModFolder(), Texts().noMod);
    scrollbar->SetMaximum(std::max(0, static_cast<int>(mods.size()) - kVisibleRows));
    Select(modlist::IndexOf(mods, platform::ModFolder()));
}

void ModWindow::Select(int index) {
    selected = std::clamp(index, 0, static_cast<int>(mods.size()) - 1);
    firstVisible = std::clamp(firstVisible, selected - (kVisibleRows - 1), selected);
    scrollbar->SetPosition(firstVisible);
    firstVisible = scrollbar->TakePosition();
    PlaceMarks();
    ShowDetails();
}

void ModWindow::PlaceMarks() {
    const int row = selected - firstVisible;
    marker->visible = row >= 0 && row < kVisibleRows;
    if (marker->visible) marker->Place(239.0f, static_cast<float>(kListTop + row * kRowHeight + kRowHeight / 2), 3.0f);
    const float tint = mods[selected].problem == modlist::Problem::None ? 1.0f : kDimIcon;
    for (float& channel : okIcon->tint) channel = tint;
}

void ModWindow::ShowDetails() {
    const modlist::Entry& mod = mods[selected];
    if (Texture* old = std::exchange(picture, nullptr)) old->Release();
    pictureSprite->visible = false;
    pictureSprite->texture = nullptr;
    save_picture::Picture shown;
    std::string error;
    if (const std::string png = modlist::PictureOf(mod.folder);
        !png.empty() && !png::ReadRgba(png, &shown.width, &shown.height, &shown.rgba, &error)) {
        ei::Log("mod: the picture of %s does not read: %s", mod.folder, error);
        shown = {};
    }
    const Size room = screen_layout::ToScreen(kPictureRect).Extent();
    picture = PictureTexture(save_picture::Fit(shown, room.w, room.h));
    if (picture) {
        // As large as fits, the picture's shape kept, in the middle.
        const float scale = std::min(static_cast<float>(kPictureRect.Width()) / static_cast<float>(picture->width),
                                     static_cast<float>(kPictureRect.Height()) / static_cast<float>(picture->height));
        const int width = static_cast<int>(static_cast<float>(picture->width) * scale);
        const int height = static_cast<int>(static_cast<float>(picture->height) * scale);
        const Point corner{(kPictureRect.left + kPictureRect.right - width) / 2, (kPictureRect.top + kPictureRect.bottom - height) / 2};
        pictureSprite->SetRectangle(kDialogDepth, kSpriteScale, Rect{corner.x, corner.y, corner.x + width, corner.y + height}, 0,
                                    0x100, 0x100, 0);
        ShowTexture(pictureSprite, picture);
    }
    for (UiMesh* mesh : pictureLayout) mesh->visible = picture != nullptr;
    for (UiMesh* mesh : plainLayout) mesh->visible = picture == nullptr;

    detailsTop = picture ? kDetailsWithPicture : kDetailsPlain;
    details.clear();
    if (!mod.details.empty()) details.push_back(mod.details);
    if (mod.kind == modlist::Entry::Kind::SinglePlayer) details.push_back(Texts().singlePlayer);
    else if (mod.kind == modlist::Entry::Kind::Multiplayer) details.push_back(Texts().multiplayer);
    if (selected == modlist::IndexOf(mods, platform::ModFolder())) details.push_back(Texts().played);
    const int descriptionTop = detailsTop + kTitleHeight + static_cast<int>(details.size()) * kLineHeight + kTextGap;
    description->SetRect(Rect{kDetailsLeft, descriptionTop, kDetailsRight, kDetailsBottom});
    if (mod.problem != modlist::Problem::None) description->SetText(ProblemText(mod.problem));
    else description->SetText(mod.folder.empty() ? Texts().noModText : modlist::DescriptionOf(mod.folder));
}

void ModWindow::PaintList(UiSurface& surface) const {
    Rect row{12, 11, 268, 32};
    const int end = std::min(static_cast<int>(mods.size()), firstVisible + kVisibleRows);
    for (int i = firstVisible; i < end; ++i, row.Offset(0, kRowHeight)) {
        const bool playable = mods[i].problem == modlist::Problem::None;
        surface.DrawTextIn(mods[i].title, row, TextStyle{1, playable ? kUiTextColour : kDimColour, render::text::Format::NoPrefix});
    }

    Rect line{kDetailsLeft - kSurfaceRect.left, detailsTop - kSurfaceRect.top, kDetailsRight - kSurfaceRect.left, 0};
    line.bottom = line.top + kTitleHeight;
    surface.DrawTextIn(mods[selected].title, line, TextStyle{2, kUiTextColour, render::text::Format::NoPrefix});
    line.Offset(0, kTitleHeight);
    for (const std::string& detail : details) {
        surface.DrawTextIn(detail, line, TextStyle{1, kDimColour, render::text::Format::NoPrefix});
        line.Offset(0, kLineHeight);
    }
}

void ModWindow::Close(const char* sound) {
    g_interface.PlayInterfaceSound(sound);
    g_interface.SetPendingValue(kClose);
}

void ModWindow::Play() {
    const modlist::Entry& mod = mods[selected];
    if (mod.problem != modlist::Problem::None) {
        g_interface.PlayInterfaceSound(kMessageBoxCancelSound);
        return;
    }
    if (selected != modlist::IndexOf(mods, platform::ModFolder())) app::RequestModSwitch(mod.setting);
    Close(kMessageBoxOkSound);
}

void ModWindow::Update() {
    UiContainer::Update();
    if (scrollbar->TakeMoved()) {
        firstVisible = scrollbar->Position();
        PlaceMarks();
    }
}

int ModWindow::EntryUnder(Point point) const {
    const int row = RegionIndex(rows, RegionUnder(point));
    const int index = firstVisible + row;
    return row >= 0 && index < static_cast<int>(mods.size()) ? index : -1;
}

void ModWindow::OnEvent(UiEvent& event) {
    switch (event.kind) {
    case UiEventKind::LeftDown: LeftDown(event); break;
    case UiEventKind::LeftDouble: LeftDouble(event); break;
    case UiEventKind::KeyDown: KeyDown(event); break;
    default: UiContainer::OnEvent(event); break;
    }
}

void ModWindow::LeftDown(UiEvent& event) {
    const UiRegion* region = RegionUnder(event.at);
    if (region && region == okButton) {
        Play();
    } else if (region && region == cancelButton) {
        Close(kMessageBoxCancelSound);
    } else if (const int index = EntryUnder(event.at); index >= 0) {
        g_interface.PlayInterfaceSound(kSaveSelectSound);
        Select(index);
    }
    UiContainer::OnEvent(event);
}

void ModWindow::LeftDouble(UiEvent& event) {
    if (const int index = EntryUnder(event.at); index >= 0) {
        Select(index);
        Play();
    }
    UiContainer::OnEvent(event);
}

void ModWindow::KeyDown(UiEvent& event) {
    UiContainer::OnEvent(event);
    if (event.handled) return;
    event.handled = true;
    int step = 0;
    switch (event.key) {
    case platform::Key::Return: Play(); return;
    case platform::Key::Escape: Close(kMessageBoxCancelSound); return;
    case platform::Key::PageUp: step = -kVisibleRows; break;
    case platform::Key::PageDown: step = kVisibleRows; break;
    case platform::Key::Up: step = -1; break;
    case platform::Key::Down: step = 1; break;
    default: event.handled = false; return;
    }
    g_interface.PlayInterfaceSound(kSaveSelectSound);
    Select(selected + step);
}
