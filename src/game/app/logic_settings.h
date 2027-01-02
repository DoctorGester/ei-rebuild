#pragma once

// The game's logic settings (a global): the defaults below, then what LogicSettings::Load reads from a registry file
// at each start of the game (app/main_loop.cpp, StartGame). Field names are the registry keys.

#include <cstddef>
#include <cstdint>
#include <string>

struct LogicSettings {
    // The defaults, then the keys from the registry at `path`; a key that is missing keeps its default. The difficulty
    // arrays take up to three values each.
    void Load(const std::string& path);

    // The defaults Load keeps for a missing key.
    // [Logic]
    float guardStayTime = 10.0f;
    float sentryStayTime = 10.0f;
    float followMinDist = 2.0f;
    float followMaxDist = 4.0f;
    float guardRadius = 10.0f;
    float callForHelpRadius = 7.0f;
    float callForHelpRadiusDefault = 7.0f;
    float followLimit = 15.0f;
    float playerCallForHelp = 16.0f;
    float rangedRunDist = 4.0f;
    float rangedAttackDist = 7.0f;
    float swarmRadius = 10.0f;
    // [RPG]
    float humanCrossAnimationSpeed = 1.0f;
    float backstabAdd = 3.0f;
    float backstabMult = 0.0f;
    float rotateSpeedMult = 100.0f;
    float damageLevel1 = 0.5f;
    float damageLevel1Value = 0.5f;
    float damageLevel2 = 0.0f;
    float damageLevel2Value = 0.33f;
    float damageLevelRunLimit = 0.5f;
    float int1ExpBonus = 0.2f;
    float hpVal[5] = {25.0f, 30.0f, 50.0f, 1.1f, 1.61f};   // "HP Val 1..5"
    float mpVal[5] = {25.0f, 30.0f, 50.0f, 1.1f, 1.61f};   // "MP Val 1..5"
    float skillVal[2] = {50.0f, 5.0f};                     // "Skill Val 1..2"
    float perkPowerBase = 2.0f;
    float considerModifier = 200.0f;
    float considerLogBase = 1.61f;
    // [LMP]
    float lostMoney = 0.1f;
    float lostXp = 0.1f;
    int questsToRespawn = 3;                // [Scenario]
    float itemDurabilityCritical = 0.3f;    // [RPG]
    // [DifficultyLevels], per difficulty
    float absorption[3] = {1.0f, 1.0f, 1.0f};
    float attack[3] = {1.0f, 1.0f, 1.0f};
    float defence[3] = {1.0f, 1.0f, 1.0f};
    // [Addon], a mod's: every quest zone of a multiplayer base is offered, not one per map (PickZones).
    bool showAllQuests = false;
    bool attackAnimSpeed = false;   // an attack's or a cast's animation lasts as long as the action
    bool improveInfoWindows = false;    // spells' descriptions have the effect to a tenth and the cast time in seconds
    bool disableCrippled = false;   // a hit that would sever a body part disables it (UnitStats::DamageSlot)
    // [AddonPerk], a mod's: the level the trade panel trains each skill to, by its index in UnitStats::skills.
    int skillCaps[6] = {100, 100, 100, 100, 100, 100};
};

inline constinit LogicSettings g_logicSettings{};
