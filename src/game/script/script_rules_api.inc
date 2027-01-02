// The rules' Lua API (docs/notes/lua-scripting.md, "Rules"): the hooks and values a rules file may hold, the fields of
// the unit the hooks get and the function its top level has, once. script_rules.cpp takes its hooks, values and fields
// from these rows; script_lua_api.h has them among the game's rows, so ei-convert --lua-api writes them into the LuaLS
// definition file and docs/modding.md's tables (tools/convert/lua_api.cpp).
//
// EI_RULES_HOOK(name, params, returns, text)    a function the table may hold; it returns the value's new one
// EI_RULES_VALUE(name, kind, type, field, initial, text)
//                                               a value the table may hold, of the Lua type `kind`: Values::field
// EI_RULES_UNIT(name, text)                     unit.name, the number rules::UnitValues::name
// EI_RULES_GLOBAL(name, params, returns, text)  a global of the rules' state alone
//
// params and returns as in script_lua_api.inc; the type `unit` (ei.RulesUnit).

#ifndef EI_RULES_HOOK
#define EI_RULES_HOOK(name, params, returns, text)
#endif
#ifndef EI_RULES_VALUE
#define EI_RULES_VALUE(name, kind, type, field, initial, text)
#endif
#ifndef EI_RULES_UNIT
#define EI_RULES_UNIT(name, text)
#endif
#ifndef EI_RULES_GLOBAL
#define EI_RULES_GLOBAL(name, params, returns, text)
#endif

EI_RULES_HOOK(ExperienceFactor, "unit: unit, factor: number", "number",
              "what the experience a unit gains is multiplied by; the game's: 1.04 ^ (intelligence - 25). Units placed "
              "on a map gain the experience of their record the same way")
EI_RULES_HOOK(ExperienceShare, "share: number, award: number", "number",
              "asked where an award is divided: the part of `award` one of them gets, before his ExperienceFactor; the "
              "game's: an equal part, or for the heroes of a network game one by their experience. A network quest's "
              "award is divided twice, among the players and then among each one's heroes")
EI_RULES_HOOK(RunCost, "unit: unit, cost: number, maxMana: number", "number",
              "the stamina one tick of running takes from a player's unit; the game's: `maxMana` / 150")
EI_RULES_HOOK(RegeneratesMana, "unit: unit, regenerates: boolean", "boolean",
              "whether a unit below its maximum gets stamina back now (asked every 15 ticks); the game's: only while "
              "it does nothing")
EI_RULES_HOOK(AllowsSpell, "allowed: boolean, spell: string", "boolean",
              "whether a cast that has come to its end does anything (`spell`: the spell's code in spells.sdb); the "
              "game's: all but `\"possession\"`, `\"charm\"` and `\"link\"`, which it was shipped without")
EI_RULES_HOOK(AreaSpellHits, "unit: unit, hits: boolean, spell: string", "boolean",
              "whether a spell that hits an area (`spell`: its code in spells.sdb) hits the unit; the game's: all but "
              "those that fly and are 0.5 high or more in their figure's record. Asked for each unit in the area, for "
              "the target a unit would aim it at, and without a code by one that stands in a lasting spell")
EI_RULES_HOOK(WandAccepts, "accepts: boolean, spell: string, runes: string", "boolean",
              "whether the camp's constructor may put the spell into a wand, one the wand's charge and level allow "
              "(`spell`, and `runes`, those in it with a space between: their codes in spells.sdb); the game's: always")
EI_RULES_HOOK(NightLevel, "level: number, hours: number", "number",
              "how much of the night there is at `hours` (0 to 24), 1 all of it: by it a unit sees its night's share "
              "of its range. The game's: 0 from 8 to 20, then up to 1 at 24, and 1 until 8")
EI_RULES_HOOK(WeatherSight, "factor: number, weather: number", "number",
              "what a unit's sight range is multiplied by in the weather (0 dry, 1 rain, 2 snow); the game's: 1 when "
              "it is dry, else 0.9")
EI_RULES_HOOK(WeaponDamage, "unit: unit, damage: number", "number",
              "the damage rolled for the unit's blow or shot with a weapon, before the spells on it and the other's "
              "armour; asked for the units with a weapon of their own (the heroes), not for a monster's claws")
EI_RULES_HOOK(SpellPower, "unit: unit, power: number, spell: string", "number",
              "how strong the spell that the unit has cast is, its `damage` in spells.sdb with the runes' share "
              "(`spell`: its code there); what it means is the spell's own: a harm, a healing, the strength of an "
              "effect")
EI_RULES_HOOK(LinkFlow,
              "flow: number, mana: number, maxMana: number, otherMana: number, otherMax: number, power: number",
              "number",
              "the stamina that goes from the caster of a link to the one he is linked to (below 0: to him), asked "
              "every 32 ticks of it, `power` being the spell's strength; no more goes than one has and the other has "
              "room for. The game's: none, its link does nothing but hold. Asked only when both can have stamina")
EI_RULES_HOOK(LosesTrack, "gain: number, side: number, level: number, distance: number, difficulty: number", "number",
              "asked every time a unit thinks and an enemy it knows of is out of its senses, unless SeesPursuers keeps "
              "him in sight: how much nearer it is to giving him up (`side`: the unit's, 0 the heroes'; `distance`: to "
              "the enemy; `difficulty`: 0 to 2). The gains of a unit add up, for all its enemies together; once they "
              "have come to GivesUpAt, the next gain makes it give that enemy up and count from 0. 0: it goes on "
              "seeing him. Below 0: it gives him up at once. The game's: 0 for a monster, which never does, and -1 for "
              "a player's unit")

EI_RULES_VALUE(SheathesWeapon, boolean, bool, sheathesWeapon, false,
               "the key of the weapon in hand, or a click on it, puts it away; the hero then fights with his bare "
               "hands")
EI_RULES_VALUE(NameLength, number, float, nameLength, 10.0f,
               "the characters a hero of the network game may have in his name, and as many in the suffix he can be "
               "given later (1 to 200, without a fraction); above 10 they may also be wider than the field they are "
               "typed in")
EI_RULES_VALUE(ShowsHearing, boolean, bool, showsHearing, false,
               "the unit panel's numbers have the unit's hearing beside its sight (labelled by texts.res's "
               "infounit_19, a mod's), and its attack and defence in one line")
EI_RULES_VALUE(ShowsGait, boolean, bool, showsGait, false,
               "the unit panel says how the unit moves for those that walk too (texts.res's move_0), not only for the "
               "others")
EI_RULES_VALUE(ShowsEveryMana, boolean, bool, showsEveryMana, false,
               "the unit panel has the stamina bar for every unit, not only for the party's")
EI_RULES_VALUE(CarriedPerStrength, number, float, carriedPerStrength, 12.0f,
               "the load a point of strength carries (the encumbrance perk adds its percentage)")
EI_RULES_VALUE(HitPointsPerMight, number, float, hitPointsPerMight, 0.005f,
               "what the strength and the weakness spell do to his hit points: times 1 + the strength's points * this, "
               "divided by 1 + the weakness's points * this")
EI_RULES_VALUE(DamagePerMight, number, float, damagePerMight, 0.003f,
               "the same for the damage he does")
EI_RULES_VALUE(SeesPursuers, boolean, bool, seesPursuers, true,
               "a unit goes on seeing one that is after it, wherever he is")
EI_RULES_VALUE(LooksWhereLost, boolean, bool, looksWhereLost, true,
               "a unit goes to look where it lost sight of an enemy")
EI_RULES_VALUE(KeptSight, number, float, keptSight, 1.05f,
               "how much farther than it finds him a monster goes on seeing one it has found")
EI_RULES_VALUE(GivesUpAt, number, float, givesUpAt, 1.0f,
               "the gains of LosesTrack at which a unit gives an enemy up")
EI_RULES_VALUE(EveryoneBackstabs, boolean, bool, everyoneBackstabs, false,
               "a monster's blow from behind is a stab in the back as a player's unit's is; nobody then stabs one who "
               "runs")

EI_RULES_UNIT(strength, "its strength at the moment")
EI_RULES_UNIT(dexterity, "its dexterity at the moment")
EI_RULES_UNIT(intelligence, "its intelligence at the moment")
EI_RULES_UNIT(experience,
              "all the experience it has gained, the spent part too; where a player's own game shows a number (the "
              "experience over a hero) the four are rounded and may be a tick old")

EI_RULES_GLOBAL(Settings, "file: string", "table?",
                "the .ini file `file` of the mod's own folder as `settings[section][key]`, the names in lower case: a "
                "number where the text is one, else the text, without the comment after a `;`. A section it lacks is "
                "empty; nil without the file. Not for desktop.ini. Only while the rules file loads")

#undef EI_RULES_HOOK
#undef EI_RULES_VALUE
#undef EI_RULES_UNIT
#undef EI_RULES_GLOBAL
