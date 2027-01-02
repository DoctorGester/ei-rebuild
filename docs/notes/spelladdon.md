# SpellAddon's switches: what is ported

SpellAddon is a plugin of the original game. A mod that has its `SPELLADDON.INI` plays by it here through
`assets/rules/spelladdon.lua` (lua-scripting.md, "Rules"). Below is what is ported, and what was looked at and left out.
**Everything else the plugin has is not ported.** All its switches, with what each value does, are described in
[BGforge's eix, docs/spelladdon.md](https://github.com/BGforgeNet/eix/blob/main/docs/spelladdon.md), the settings of
Rebirth's addon in [docs/addon.md](https://github.com/BGforgeNet/eix/blob/main/docs/addon.md) there.

The choice was made by Universal Mod 0.8.7: what it has on, and `changeexpforint`, which it has and leaves off. Its
values are in the last column.

"Checked" names the scenario or the check that plays the rule, or reads the log line of a value without one. The
formulas come from the plugin itself: the code it writes into the original game, read for Universal Mod's numbers.

## Ported

| `SPELLADDON.INI` | Values | What it does | Checked | Universal Mod |
|---|---|---|---|---|
| `fullexpforall` | 1 | every hero gets the whole award | `mod_rules` | 1 |
| `changeexpforint`, `expforint` | 1 | experience by another factor for each point of intelligence | `mod_rules` | 0 |
| `rewriterunabilitytime`, `runconst` | 1 | running costs this part of the maximum stamina | ei-convert --lua-check | 1, 0.004 |
| `newrunsystem`, `runconstex` | 1, 2 | running costs a fixed amount (1), or the part of the maximum and `runconstex` (2) | `mod_rules` | 2, 0.4 |
| `nonstopmanaregen` | 1 and more | stamina comes back in a fight and on the run too | `mod_rules` | 1 |
| `strengthstats`, `strhp`, `strdmg`, `strweight` | 1 | load for a point of strength; what the strength spell adds | `mod_rules` | 1, 0.005, 0.003, 15 |
| `damageboost`, `str`, `dex`, `int` | 1 | strength and dexterity add to weapons' damage, intelligence to spells' | `mod_rules`, `mod_rules_spells` | 1, 50, 200, 100 |
| `backstabsforall` | 1 | monsters stab in the back too | `mod_rules` | 1 |
| `aggrmod` and its numbers, `visiondependence` | 6 | monsters lose track of who got away | `mod_rules` | 6 |
| `follow` | 0, 1 | whether they go to look where they lost him (0) or not (1) | --lua-check | 1 |
| `loseallyfast` | 1 | an enemy alone is counted towards giving up | the log line, by --lua-check | 1 |
| `visionfix` | 1 | being hunted does not keep the hunter in sight | --lua-check; `aggrmod` 6 does the same | 1 |
| `nightpowervisionpatch` and its hours | 1 | dusk and dawn as a ramp | `mod_rules` | 1 |
| `visioninweather`, `visionweathermul` | 1 | sight in rain and snow | `mod_rules` | 1, 0.9 |
| `possessioncharmlink` | 1 | Possession, Charm and Link can be cast | `mod_rules_spells` | 1 |
| `linkremaster` | 1 | a link evens out the stamina of the two | `mod_rules_spells` | 1 |
| `splashdamageonair` | 1, 2 | area spells hit those who fly (1), or Invoke Lightning alone (2) | `mod_rules_spells` | 2 |
| `batterycharge` | 1 and more | no spell with the runes `ic` or `it` in a wand | `mod_rules_wand` | 1 |
| `heroscanhideweapons` | 1 | the weapon in hand can be put away | `mod_rules_hud` | 1 |
| `longnick` | 1 | names up to 28 letters | `mod_rules_name` | 1 |
| `infowindowremake` | 1 | hearing, attack and defence in the unit panel | `mod_rules_hud` | 1 |
| `showtype` | 1 | how a unit moves in the unit panel | `mod_rules_hud` | 1 |
| `showmanaforeveryone` | 1 | the stamina bar for every unit | `mod_rules_hud` | 1 |
| `bigmapspatch` | always | units and effects past 528 units on larger maps (zone35x has 576); here by the map's size | the unit check `net_positions` | 1 |
| `automaticruncontrol` | always | out of stamina a runner walks; the game does so anyway | `mod_rules` | 1 |

| `ai.reg` | What it does | Checked | Universal Mod |
|---|---|---|---|
| `[Addon] ShowAllQuests` | every quest of a multiplayer base on offer | `net_mod_all_quests` | 1 |
| `[Addon] AttackAnimSpeed` | attacks and casts are drawn as fast as they are | `mod_addon_settings`, `net_pair_mod_setting` | 1 |
| `[Addon] ImproveInfoWindows` | exact numbers and the cast time in the tips | `mod_addon_settings` | 1 |
| `[Addon] DisableCrippledHL` | no body part is severed for good | `mod_addon_settings` | 1 |
| `[AddonPerk]`, five skills | how far each can be trained | `mod_skill_caps` (Melee, Archery) | 120 |

## Looked at and left out

| Switch | Why | Named in the log | Universal Mod |
|---|---|---|---|
| `improve` | an alarm that the plugin raises at the wrong unit | yes | 1 |
| `sizerebalance` | writes over other data of the unit | yes | 3 |
| `newoptions` | keys for the camp and for a kick; without `camp` they do nothing | yes | 1 |
| `playmusictrans` | `PlayMusic(player, "0")` and `"1"`, which none of the mod's scripts calls | yes | 1 |
| `notrash` | one folder of speech in place of two, a matter of the original; it also plays standing animations by the model's `action_speeds`, all 1 in the mod | no | 1 |
| `expirementalfxes` | repairs of the original program | no | 10 |
| `unlockmoney` | how the original keeps money in memory | no | 1 |
| `ultrafixes`, `manygameexe`, `importantalerts`, `versionalerts` | matters of the original program | no | 0 |
| `[Addon] AntiCrash` | repairs of the original program | no | 1 |
| `newspells_inspircharm`, `newspells_invislichd` | the plugin itself does nothing with them | no | 1 |
| `damageboost` 2 to 5, `aggrmod` 1, 2, 4, 5, 7, `linkremaster` 2, 3, `loseallyfast` 0 | other ways of what is ported; Universal Mod uses none | yes | |

## Not ported

All the rest, some 160 switches. When a mod has one of them on, the log names it at the start of the game
(`rules: lua: SPELLADDON.INI: no rule here for ...`); their names are the list at the end of `spelladdon.lua`. The other
keys of `ai.reg`'s `[Addon]`, and `[AddonExp]`, are not ported either, and the log does not name them.

## As the plugin has it

- The unit panel, the camp and the monsters' choice of a target count without `damageboost`: the plugin adds it to the
  blow and to the cast alone.
- `splashdamageonair` 2 lets a unit aim Invoke Lightning at one who flies; what it thinks the spell would do to others
  there, its own fliers too, stays the game's.
- `aggrmod` 6 takes both reasons to go on seeing an enemy out of its senses away (he is after the unit, in his guard or
  in his attack), which is what `visionfix` does without it.
- A monster with a bow of its own (no weapon item) stabs in the back from where it shoots under `backstabsforall`.
- The count towards giving up goes on over several enemies and is not reset when one is seen again.
