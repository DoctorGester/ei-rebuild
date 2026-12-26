#pragma once

// The mod window, opened from the main menu's bottom left (docs/notes/mods.md, "The mod window").

#include "engine/mods/mod_list.h"
#include "game/ui/ui.h"
#include "game/ui/ui_scroll_text.h"
#include "game/ui/ui_scrollbar.h"

// The main menu's line that opens the window: the mod played, or "Mods".
std::string ModLineText();

// The mods installed: their list at the left, the selected one's picture, details and description at the right. OK, Enter
// or a double click plays it (app::RequestModSwitch); one that cannot be played says why.
class ModWindow : public UiContainer {
public:
    ~ModWindow() override;                                    // the picture released
    void CreateScreen() override;
    void CloseScreen() override {}
    void Update() override;
    void OnEvent(UiEvent& event) override;
    void LeftDown(UiEvent& event);
    void LeftDouble(UiEvent& event);
    void KeyDown(UiEvent& event);

    static constexpr int kVisibleRows = 16;
    std::vector<modlist::Entry> mods;   // the game without a mod first
    int selected = 0;
    int firstVisible = 0;               // the list's scroll position
    UiScrollText* description = nullptr;

private:
    // Entry `index` (kept within the list) selected and scrolled into view, its details shown.
    void Select(int index);
    // The marker on the selected row, the OK button dim for a mod that cannot be played.
    void PlaceMarks();
    void ShowDetails();
    // Plays the selected mod and closes the window; a sound only for one that cannot be played.
    void Play();
    void Close(const char* sound);
    // The entry of the row under the mouse, or -1.
    int EntryUnder(Point point) const;
    void PaintList(UiSurface& surface) const;

    UiRegion* okButton = nullptr;
    UiRegion* cancelButton = nullptr;
    UiRegion* rows[kVisibleRows] = {};
    UiMesh* okIcon = nullptr;
    UiMesh* marker = nullptr;            // on the selected row
    UiMesh* pictureSprite = nullptr;
    std::vector<UiMesh*> pictureLayout, plainLayout;   // the right side's frames with a picture, and without
    UiScrollbar* scrollbar = nullptr;
    Texture* picture = nullptr;
    int detailsTop = 0;                  // the right side's texts' (layout)
    std::vector<std::string> details;    // the lines under the selected mod's title
};
