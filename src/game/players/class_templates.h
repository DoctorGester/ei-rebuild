#pragma once

// Class templates (a counted object): one per hero class a new game offers, each with the weapons, armors,
// items, spells and modifiers that class may use (the records' class masks). Built at new game into
// PartyManager::templates.

#include "engine/core/core_refcount.h"
#include "game/items/item_stock.h"
#include "game/players/party.h"
#include "game/spells/spell_db.h"

struct PartyManager;

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

class ClassTemplate : public RefCounted {
public:
    // Both parties made (their managers too) and each stock on its party; no class, nothing sold, restock due.
    // weightsTail is zeroed too (the game never sets it, and saves it).
    ClassTemplate();
    ~ClassTemplate() override;
    // Fields 1 class (4 bytes), 2 / 3 the flags (1 byte each), 4 the weights and weightsTail, 5 (both parties
    // without variables, then both stocks' lists: SaveLists / LoadLists), 6 restockDue (1 byte).
    void Serialize(ChunkArchive* ar) override;
    static constexpr ArchiveClass kArchiveClass = ArchiveClass::ClassTemplate;
    ArchiveClass ArchiveType() const override { return kArchiveClass; }
    // Both stocks take the kSchoolCount base and scroll levels.
    void SetLevels(const float (&base)[kSchoolCount], const float (&scroll)[kSchoolCount]);

    // The price weights the trader `person` (its script name) asks: the template's, but the campaign's free class 5 is
    // free with vanilla's cave trader alone; another trader of it (Lost in Astral's Stark) asks the default weights.
    const float (&WeightsOf(std::string_view person) const)[9];

    Party* ItemsParty() { return &items; }
    Party* SpellsParty() { return &spells; }

    int type = -1;                  // class 1..5; bit (type - 1) of the records' class masks
    std::uint8_t sellsItems = 0;    // the constructor's trader sells items (ClassTemplateGenerateItems)
    std::uint8_t sellsSpells = 0;   // and spells (ClassTemplateGenerateMagic)
    float weights[9] = {};
    std::uint8_t weightsTail[4] = {};   // field 4's tenth dword (archived with weights)
    std::uint8_t restockDue = 1;    // set by the constructor and by a quest completion; the camp restocks and clears it
    // the party objects (ItemsParty / SpellsParty).
    Party items;
    Party spells;
    ItemStock allowed{&items};      // everything the class may use
    ItemStock magic{&spells};       // the same layout: spells and modifiers only
};

// The class templates (counted pointers).
class TemplateTable {
public:
    // Releases the templates, then builds new ones: a network game's four (1, 3, 4, 5, each selling items and spells),
    // or the campaign's five (1 items, 2 spells, 3 to 5 both, the fifth with zero weights).
    void Build(bool network);
    ClassTemplate* Find(int type) const;
    const std::vector<HeldRef<ClassTemplate>>& All() const { return templates; }
    // Chunk `id` holding the templates as object references (field 1 per chunk 1); loading replaces them.
    void Serialize(ChunkArchive* ar, int id);

private:
    std::vector<HeldRef<ClassTemplate>> templates;
};

// Adds to the template's lists every weapon, armor, quick item, fourth-kind record, spell and modifier whose
// class mask has the template's bit (spells and modifiers to both lists).
void ClassTemplateFill(ClassTemplate* t);

// The script's quest completion: sets restockDue of every template. Returns the template count.
unsigned ClassTemplatesQuestCompleted(PartyManager* manager);

// The trader stock of a camp's constructor record. With sellsItems: the items party is emptied and refilled from
// the "allowed" stock (its class index type - 1; the "magic" stock's spells and modifiers, fresh material
// units): 40-50 weapons, armors and quick items, 1-3 instructions of each, 20-50 materials, each added (count
// kept, merged) and released.
void ClassTemplateGenerateItems(ClassTemplate* t);
// With sellsSpells: the spells party is emptied and refilled from the "magic" stock: 40-50 scrolls, 1-3 spell
// instructions, 20-50 modifier instructions.
void ClassTemplateGenerateMagic(ClassTemplate* t);
