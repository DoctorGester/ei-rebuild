#pragma once

// The rules a mod changes in Lua (docs/notes/lua-scripting.md, "Rules"): a formula of the game asks the rules files in
// order, each given the last one's answer, the first the game's own. The files are the game's own
// assets/rules/spelladdon.lua, which follows a mod's SPELLADDON.INI, and the mod's Res\rules\rules.lua. A hook works on
// its arguments alone: the state has no world, no random numbers and nothing a save would keep, so every game that
// plays the mod works out the same.

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace rules {

// What a hook reads of a unit (script_rules_api.inc), from a UnitStats or the packed UnitParams a client has.
struct UnitValues {
    float strength = 0.0f;
    float dexterity = 0.0f;
    float intelligence = 0.0f;
    float experience = 0.0f;
};
template <class Stats>
UnitValues ValuesOf(const Stats& stats) {
    return {static_cast<float>(stats.strength), static_cast<float>(stats.dexterity),
            static_cast<float>(stats.intelligence), static_cast<float>(stats.experience)};
}

// The values of the files' tables (script_rules_api.inc), read once as they load; the last file's count.
struct Values {
#define EI_RULES_VALUE(name, kind, type, field, initial, text) type field = initial;
#include "game/script/script_rules_api.inc"
};
inline constinit Values g_values{};

// Reads the files again (a start, a switch of mods).
void Load();

// The hooks (script_rules_api.inc): the value the files make of the game's.
float ExperienceFactor(const UnitValues& unit, float factor);
float ExperienceShare(float share, float award);
float RunCost(const UnitValues& unit, float cost, float maxMana);
bool RegeneratesMana(const UnitValues& unit, bool regenerates);
bool AllowsSpell(bool allowed, std::string_view spell);
bool AreaSpellHits(const UnitValues& unit, bool hits, std::string_view spell);
bool WandAccepts(bool accepts, std::string_view spell, std::string_view runes);
float NightLevel(float level, float hours);
float WeatherSight(float factor, int weather);
float WeaponDamage(const UnitValues& unit, float damage);
float SpellPower(const UnitValues& unit, float power, std::string_view spell);
float LinkFlow(float flow, float mana, float maxMana, float otherMana, float otherMax, float power);
float LosesTrack(float gain, int side, int level, float distance, int difficulty);

// The text of a file of assets/rules ("spelladdon"); empty without one.
std::string_view BuiltinFile(std::string_view name);

// Load with the texts given (by the names their messages have) in place of the files, and `settings` as every .ini file
// of the mod (ei-convert's checks).
void LoadTexts(const std::vector<std::pair<std::string, std::string>>& texts, std::string_view settings);

} // namespace rules
