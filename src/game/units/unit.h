#pragma once

// Units (creatures; class id 0x50), their controllers, statistics and party records.

#include "game/units/ack_kind.h"
#include "engine/core/engine_object.h"
#include "game/items/item.h"
#include "game/objects/map_object.h"
#include "lib/vecmath.h"
#include "game/ai/ai_motion.h"
#include "game/spells/spell_db.h"

#include "lib/containers.h"
#include "lib/enum_array.h"
#include "lib/crt.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class Light;
class Party;
class Player;
struct UnitStats;

// The bits of UnitStats::flags; UnitParams::flags sends the low byte to the clients, whose net state shows a
// hit's number by the first three (MapObjectCompanion::Hit's kind) and skips StatChanged's effects by Alive.
enum class UnitStatsFlag : std::uint32_t {
    Backstab = 0x1,             // the hit's backstab factor was not 1 (DamageSlot)
    Head = 0x2,                 // a hit at the head, location 0 (ApplyHit)
    Electrical = 0x4,           // a hit with electrical damage (ApplyHit); the client's sparks (Wound)
    Alive = 0x8,                // RecomputeHitPoints left hit points
    Struck = 0x10,              // the defence failed against a hit (UnitServer); the client shows the hit
};
template <> inline constexpr bool lib::kBitFlags<UnitStatsFlag> = true;

// The weapon slot of no weapon: ShowWeapon's argument, and CHeroRecord::weaponIndex when the hero shows none.
inline constexpr std::uint32_t kNoWeaponSlot = 0xFFFFFFFFu;
struct UnitParams;
class DeltaReader;
struct UnitPrototypeRecord;
struct UnitModelRecord;
struct SkillLevelRecord;
struct SkillDatabase;
struct DamageInfo;

// Eight damage or protection words (an AI attack option's damage, a combat controller's
// protection): word 0 apart, words 1..7 per damage type.
struct DamageWords {
    std::uint16_t words[8] = {};

    // The sum over words 1..7 of what exceeds the matching protection word (a difference with its top bit set
    // counts 0), as 16 bits.
    std::uint32_t ExcessOver(const DamageWords* protection) const;
};
static_assert(sizeof(DamageWords) == 0x10);

// The largest of the damage words 1..7 of `words` (unsigned).
std::uint16_t MaxDamage(const std::uint16_t* words);

// A body slot as UnitParams keeps it (UnitStatSlot rounded).
struct UnitParamsSlot {
    int type = 0;
    std::uint8_t vitalMask = 0;
    std::uint8_t unused_05 = 0;
    std::int16_t protection[7] = {};  // the three layers' absorb values summed, per damage type
    // The part's state as the unit panel shows it: 0 none (not shown), 1 drawn in red, 3 with a bar of
    // current / maximum.
    int kind = 0;
    std::int16_t current = 0;
    std::uint16_t maximum = 0;
};
static_assert(sizeof(UnitParamsSlot) == 0x1C);

// Unit::fightAtWill of a unit that attacks on its own.
inline constexpr int kFightAtWill = 1;
// A unit's radius and standing height after Reset.
inline constexpr float kDefaultUnitRadius = 0.75f;
inline constexpr float kDefaultStandingHeight = 0.5f;
// UnitParams::lastHitSource after Reset.
inline constexpr std::int16_t kResetParams20 = 7;

// The unit's parameter block: UnitStats rounded to bytes and shorts, what the client and the saved games see.
struct UnitParams {
    float Period();
    float ExperienceFactor() const;     // UnitStats::ExperienceFactor on the packed numbers
    // Zeroes the block; the slot types become 4 and lastHitSource 7.
    int Reset();
    // UnitStats::WeaponSkillBonus on the packed bytes (the client's party units), with the weapon's prototype
    // record `weapon` (or null).
    float WeaponSkillBonus(WeaponType type, const itemdb::WeaponRecord* weapon);

    std::uint8_t unused_00[4] = {};
    int experience = 0;
    int unspentExperience = 0;      // experience + pending - spent
    std::uint8_t strength = 0;
    std::uint8_t dexterity = 0;
    std::uint8_t intelligence = 0;    // (UnitStats::intelligence rounded)
    std::uint8_t movementKind = 0;  // 2: flies (over the surface, the water's with its waves on a client)
    // Speed bytes of movement modes 3 (and 2's backward), 2, 1, 0 (UnitStats mode speeds * 255 / 2, at most 255).
    std::uint8_t modeSpeeds[4] = {};
    std::uint8_t baseSpeed = 0;     // (UnitStats::speed * 25.5, at most 255)
    std::uint8_t rate = 0;
    std::int16_t capacity = 0;
    std::uint8_t combat[5] = {};    // reach, attack, attack spread, defence, speed
    std::uint8_t damage = 0;        // (truncated)
    std::uint8_t damageSpread = 0;  // (truncated)
    std::uint8_t naturalWeapon = 0;
    std::int16_t lastHitSource = kResetParams20;  // what last damaged the unit (7 after Reset)
    // UnitStats::perception[i].current ([0] night sight range, [1] its day percentage)
    std::uint8_t perception[6] = {};
    std::uint8_t conspicuity[6] = {};  // UnitStats::conspicuity[i].current
    std::uint8_t unused_2E[2] = {};
    UnitParamsSlot slots[6];
    std::uint8_t attributes[3] = {};
    std::uint8_t skills[8] = {};
    std::uint8_t skillLevels[0x24] = {};
    std::uint8_t flags = 0;         // UnitStatsFlag bits (UnitStats::flags, low byte)

    // The sight range at `daylight` (0 night .. 1 day):
    // perception[0] x ((1 - daylight) + perception[1] x daylight x 0.01).
    float VisionRange(float daylight);

    // The seven protection values the unit panel shows: for text-key units (`keyed`) the body slots'
    // protection weighted by kSlotWeights and the packed vitals' protection added; others get the packed protection
    // times the difficulty factor.
    std::array<float, 7> ProtectionBlock(const struct UnitVitalsPacked* vitals, std::uint8_t keyed);
};
static_assert(offsetof(UnitParams, intelligence) == 0x0E);
static_assert(offsetof(UnitParams, combat) == 0x18);
static_assert(offsetof(UnitParams, slots) == 0x30);
static_assert(offsetof(UnitParams, attributes) == 0xD8);
static_assert(offsetof(UnitParams, flags) == 0x107);
static_assert(sizeof(UnitParams) == 0x108);   // sent as its 264 bytes

struct PathOrder;
struct SpeechRecord;
class Unit;
enum class ExposureKind : int;   // below

// A unit's movement mode (Unit::moveMode, the wanted moveMode2, the scripts' Lie / Crawl / Walk / Run style, the
// movement modes' sectors of the interface): the numbers of the animation data. Run is 3 for the unit and the
// style, and 2 with MoveModeState::wasMode3 in the controller's records; the order's run flag asks for Walk. Stop
// is the controller's mode while it holds a path (the animation key bits of the Stop mode).
enum class MoveMode : int { Lie = 0, Crawl = 1, Walk = 2, Run = 3, Stop = 4 };
class UnitServer;
class UnitClientSpecific;

// The unit's controller: UnitServer (class id 0x3E) on the server, UnitClientSpecific (0x3D) for party
// units on the client; this base has the small defaults. Names: docs/notes/map_objects.md, "Virtual slot
// names".
class UnitController : public EngineObject {
public:
    // This controller as the server's or the client's: null on the other side.
    virtual UnitServer* ServerSide() { return nullptr; }
    virtual UnitClientSpecific* ClientSide() { return nullptr; }
    ~UnitController() override;
    void Create() override;
    void Destroy() override;

    virtual int FiguresLoaded();
    // Plays the unit's animationEntry / secondEntry from frame `time` (client).
    virtual void RestartAnimation(float) {}
    virtual PathOrder* Path() = 0;
    virtual void PlayerChanged(void*) {}
    virtual void RefreshVitals(bool withHitPoints);
    // Either unit may be null.
    virtual void TakeHit(DamageInfo* hit, Unit* attacker, Unit* source);
    virtual bool Heal(float amount);
    virtual void RepackStats() {}
    virtual void UpdateSizeClasses() {}
    virtual int Level() = 0;
    virtual int ShowWeapon(std::uint32_t slot) = 0;   // the weapon the figure holds (-1 none)
    virtual void ArmourPutOn(std::uint32_t itemId) = 0;
    virtual void ArmourTakenOff(std::uint32_t slot) = 0;
    virtual void ClearOuterArmourLayers() {}
    // After the items changed; the client reloads a hero's two figure textures when their names change.
    virtual void RefreshEquipment() {}
    virtual int RefreshModel() { return 0; }     // after a weapon change
    virtual void RefreshWounds() {}
    // Count capped at 7.
    virtual void SetArmourModels(const std::uint32_t*) {}
    // Count capped at 4.
    virtual void SetWeaponModels(const std::uint32_t*) {}
    virtual bool WeaponAdded(std::uint32_t itemId);
    virtual bool RemoveWeaponModel(std::uint32_t itemId);
    virtual bool HasOtherArmour() = 0;
    virtual bool HasMainArmour() = 0;
    virtual void HostileMaskChanged() {}
    virtual int TamingStage() { return 0; }
    virtual void AdvanceTime(float) {}
    // The unit's path was replaced; the client places the unit on it.
    virtual void MotionChanged() {}
    // `object` is going away: the server's targets and brain forget it.
    virtual void ObjectDeleted(EngineObject*) {}
    // The fade-in starts again (alpha 0 on every part), for units joining a session.
    virtual int RestartFadeIn() { return 0; }
    virtual void Resettle() {}
    virtual void UpdateMoveFactors() {}
    // A body part's condition changed by `change` (a fraction of its maximum) for stat `stat` (0..5); `flags`
    // is the unit's Params->flags byte (UnitStatsFlag::Alive skips it). The client shows text and a particle effect.
    virtual void StatChanged(int, float, std::uint32_t) {}
    // The hit had the wound flag.
    virtual void Wound() {}
    virtual void Died() {}                       // the client: the light goes out, blood
    virtual void EffectsChanged() {}
    virtual void GetAttackParams(struct AttackParams* out) = 0;
    // Queues `speech` (an acks.db record) as `kind` (client).
    virtual void Say(const SpeechRecord*, AckKind) {}
    virtual void StopSpeech() {}
    virtual void MoveFactorsChanged() {}

    Unit* unit = nullptr;  // the unit it controls (Unit::AttachObject sets and clears it)
};

// Items and the spells they carry, gathered in order.
struct ItemsAndSpells {
    // `item` (none for null) joins `items` and its spell, when it has one, `spells`.
    void Add(Item* item);

    std::vector<Item*> items;
    std::vector<Spell*> spells;
};

// The prototype name is Object3D::name, the figure's build its scale.y, the packed vitals (hit points, mana)
// MapObject::packedVitals.
class Unit : public MapObject {
public:
    Unit();
    ~Unit() override;

    void Create() override;
    void Destroy() override;
    void ClearState() override;
    bool RunTick() override;
    std::string_view GetName() override;          // the script name
    void Load(ByteStream* stream) override;
    void Save(ByteStream* stream) override;
    const char* ClassName() override;
    ClassId GetClassId() override;
    bool IsSynchronised() override;
    void ReceiveHit(DamageInfo* hit, Unit* attacker, Unit* caster) override;
    Vector3 EyePoint() override;
    bool ReadNetState(bool update) override;
    void WriteNetState() override;
    // The parts of ReadNetState (net_state.cpp): the statistics field, the path field, the relations field.
    void ReadNetStats(DeltaReader& field, bool update, float hpBefore);
    void ReadNetPath(DeltaReader& field);
    void ReadNetRelations(DeltaReader& field);
    // The position predicted along the path at world time `time`, the point the animation acts on.
    Vector3 PositionAt(int time) override;
    Vector3 AimPoint() override;
    bool IsLargeUnit() override;
    bool IsDead() override;
    // The controller's ForgetObject; nothing reads the result (0).
    int ForgetObject(EngineObject* object) override;
    void UpdateMoveFactors() override;
    void RefreshWounds() override;
    float MoveSpeed() override;             // the forward speed (GetMoveSpeeds)
    float Radius() override;
    void SetScriptName(std::string_view newName) override;

    // The controller's AdvanceTime; a text-key (party) unit then marks its sight on the client world (its
    // VisionRange at the world's daylight, around its position).
    void AdvanceTime(float time) override;

    // Adds `mask` to the hostile mask (relationsA); marks part 11 changed when it grows.
    void AddHostileMask(std::uint32_t mask);
    void SetRelationsB(std::uint32_t mask);
    // Sets the side; flags bit 0x80000; marks part 11 when the unit has a controller.
    void SetSide(int side);
    // Non-zero when this unit regards `other`'s side as hostile (the bit of other's side in both relation
    // masks).
    bool IsHostileTo(const Unit* other);

    // Marks part 13.
    void SetFightAtWill(int value);
    // Marks part 8.
    void SetAnimationEntries(std::int8_t entry, std::int8_t second, int start, std::int8_t sound);
    // Set motionMode / pathTimeShift; mark part 7 when they change.
    void SetMotionMode(int mode);
    void SetPathTimeShift(int shift);
    // Marks part 6.
    void SetMoveModes(MoveMode mode, MoveMode mode2);
    // Shows the helmet (clears MapObjectFlag::HelmetHidden) or hides it (sets it); marks part 5.
    void ShowHelmet(bool show);
    // Sets (stunned) or clears flags bit 0x1000000. Returns the new flags.
    std::uint32_t SetStunned(int on) override;

    // The item ids of the 4 weapons and then of the 7 armour pieces (-1 for an empty slot).
    std::array<std::uint32_t, 11> GetEquipmentIds();

    // Whether the unit can cast the spell in slot `slot` (0..7): false with no spell there, with an effect whose
    // kind greys its spells (SpellRecord::greysSpells: feeblemind), or with too little mana.
    bool CanCastSpell(std::uint32_t slot);
    // Whether quick item `slot` is a wand or potion and a wand has the charge for its spell.
    bool CanUseQuickItem(std::uint32_t slot);

    // Movement speeds for the current movement mode; `backward` scaled by the global.
    struct MoveSpeeds {
        float forward = 0.0f;
        float turn = 0.0f;  // the turn rate
    };
    MoveSpeeds GetMoveSpeeds();
    float MoveSpeed2();
    // The speed of movement mode `mode` (0..4; other values: the base speed).
    float MoveSpeedFor(MoveMode mode);
    // 3 * value + 10 for units without a player and (value capped at 10) while MapObjectFlag::ChoosingTarget is
    // set, else 1000000.
    float ScaledValue(float value);

    // BaseSpeed scaled by the movement mode: x0.2 when standing or inactive, x0.7 in mode 1.
    float ModeSpeed();
    // 1.8 * above[2] when bit 1 of boundsFlags is set, else 0.7 * radius + center[2] (a height from the
    // figure's bounds, despite the name).
    float BaseSpeed();

    float TotalItemWeight();

    UnitPrototypeRecord* GetPrototype();
    UnitModelRecord* GetPrototypeModel();
    UnitPrototypeRecord* GetSecondPrototype();
    // Stores the index of prototype record `record` in secondPrototype. Returns 1 when `record` lies before the
    // table.
    std::uint32_t SetSecondPrototype(const UnitPrototypeRecord* record);

    // Puts an item into the first free weapon (4), quick item (4) or spell (8) slot and takes a reference:
    // returns the slot that holds it (where it was already, if anywhere), -1 for null or when full.
    int AddWeapon(Item* item);
    int AddQuickItem(Item* item);
    int AddSpell(Item* item);
    // Empties weapon / quick item slot `slot` (releasing the item); part 5. Nothing when out of range.
    void RemoveWeapon(std::uint32_t slot);
    void RemoveQuickItem(std::uint32_t slot);

    // From the player's party record for party units. Null when out of range.
    ItemWeapon* GetWeapon(std::uint32_t slot);
    ItemWeapon* ActiveWeapon() { return GetWeapon(activeWeapon); }   // the weapon in slot activeWeapon
    Item* GetQuickItem(std::uint32_t slot);
    Item* GetSpell(std::uint32_t slot);
    Spell* GetSpellObject(std::uint32_t slot);

    // The unit's speed factor for the action of animation `entry` (its key's bits 18-21: 0x80000 attack,
    // 0xC0000 cast, 0x240000 mode transition heroes: the global 0x40000 skill; others 1). Animation steps
    // divide the entry's frames by it.
    float ActionSpeed(const FigureAnimation* entry);

    // For hero units, whether the animation entry's flags have the bits the controller asks for
    // (AnimationFlag::WithUnderArmour by HasOtherArmour, WithOuterArmour by HasMainArmour); true for other units.
    bool AcceptsAnimation(const FigureAnimation* entry) override;

    // Ratio of the animation factors of the scale's and the base scale's z.
    float AnimationRatio();

    // The per-tick update (another name, so it is no override): the controller's update, then the map object's.
    void Tick();
    void RecomputeScale() override;
    void EffectsChanged() override;
    // The figures take the base scale again.
    void ApplyBaseScale() override;
    // Loads the figures (unless flags has 0x80) and tells the controller.
    void LoadFigures() override;
    // A companion of type SideObjectType::Unit becomes the controller (the old one is detached and released); others go to the map object's AttachObject.
    void AttachObject(EngineObject* object) override;
    // Statistics changed: the map object's (packs the server object's vitals), then the controller's.
    int StatsChanged() override;
    // The controller's RefreshVitals with `value` (0 without a controller).
    void ScaleEffectChanged(bool scaleEffect) override;
    // A server controller (class 0x3E) copies `stats` in.
    void SetStats(const UnitStats* stats) override;
    void UpdateSizeClasses() override;
    // `out` = the position with z = the ground (or water surface) height plus the mode speed. Returns `out`.
    float* StandPoint(float* out);
    // Stores `offset` and puts the unit on the ground (or, for movement kind 2, on the water surface plus its
    // z or the offset).
    void PlaceOnGround(float offset) override;
    void SetFromStats(UnitStats* stats);

    // The controller's for text-key units, else the prototype's (reads through null without a prototype).
    int Level();

    // For units with a player and no bow or crossbow in hand: is this unit behind `target` (the direction to it against
    // the target's facing below -0.5)? With rules::Values::everyoneBackstabs all units can be, but behind nobody who
    // runs.
    bool IsBehind(const Unit* target);

    // Puts armour piece `item` (condition rounding above 0) into the armour slot of its type (referenced; the
    // controller's ArmourPutOn gets its id) and releases the piece that was there. Returns that piece (null
    // for an item that does not qualify).
    ItemArmor* EquipArmour(Item* item);
    // The controller's ArmourTakenOff gets the piece's type, the piece is released. Returns the piece
    // (released).
    ItemArmor* UnequipArmour(int slot);
    // Releases every item (weapons, armour with ArmourTakenOff and ClearOuterArmourLayers, quick items,
    // spells, the carried ones) and frees the carried array.
    void ReleaseAllItems();
    // Adds `item` (referenced) to the carried items; no item (an unknown name in a unit record) adds nothing.
    void AddCarried(Item* item);
    // Releases carried item `index` and closes the gap. Returns the new count.
    int RemoveCarried(int index);
    // Every item the unit holds (empty slots skipped) and their spells.
    ItemsAndSpells CollectItems();
    // Fresh vitals and statistics (reset, then the owner's BuildFromPrototype for `prototype`), packed into the
    // vitals and parameters.
    void TakePrototype(std::string_view prototype) override;
    // Sends the equipment ids to the controller (the 7 armour ids, then the 4 weapon ids).
    void SendEquipment();
    // secondPrototype = the index of the unit prototype named `prototypeName`, or -1.
    std::uint32_t SetSecondPrototypeByName(std::string_view prototypeName);
    int SetSecondPrototypeIndex(int index);

    // Back to a blank unit: no name, prototypes, controller (released), relations, player, side, items (the slots
    // cleared without releasing) or carried array; standard sizes and movement modes, the parameter block cleared,
    // the network records reset.
    void Reset();

    // After a hit: armour pieces and weapons whose condition rounds to 0 or less leave their slots (armour:
    // ArmourTakenOff with the type; weapons: message 0x16 to the player, the slots above move down,
    // ShowWeapon(-1) at the end) and go to the owning player, then lose the unit's reference. Units without a
    // player keep everything.
    void DropBrokenEquipment();

    // The map object part, the controller, the unit's name, relations, player, movement fields, items by id
    // (counted references), the carried items, and from version 0x4D the prototype names (prototypeId /
    // secondPrototype).
    void LoadUnit(ByteStream* stream);
    // The same fields in the same order (the active weapon twice), items as ids (-1 for none), the prototype
    // names as zero-terminated strings.
    void SaveUnit(ByteStream* stream);

    // After the controller's UpdateMoveFactors: with a server controller, the size class of the movement mode
    // (sizeClass20 in mode 0, sizeClass60 in mode 1, else sizeClass), the standing height 0.9 x the larger of
    // above.x / above.y (plus 0.2 with a player, at most 2; 0.01 for size class 0 when the prototype's height
    // is above 1.5) and the radius 0.9 x that extent + 0.05. Other controllers: size class 0 for movement
    // kind 2, else 3, radius 0.75.
    void UpdateSizeClass();

    // Stealing: takes the first carried item (the rest move down), or else a random filled quick item slot
    // (one IsaacRandom draw) is emptied; marks part 5. Returns the item, null when there is none (nothing
    // changes then).
    Item* TakeRandomItem();

    // An animation entry of the unit's figure for `key` (bits: docs/notes/combat.md), only for units (type
    // 0x32..0x34): a random entry matching the key, else one matching the key without its low 15 bits, else
    // for movement bits 0x8000 (alone among 0x38000) one without movement bits or with 0x10000 in place of
    // 0x8000; then, when `anyOfKind`, a random entry of the key's kind. The picks draw from `random`'s generator
    // (RandomAnimation). Null when none.
    FigureAnimation* FindAnimation(std::uint32_t key, bool anyOfKind, AnimationRandom random = AnimationRandom::Game);
    // The figure's animation entry `key & 0xFF`; null (and "Can't find animation entry index" to the DebugLog
    // stub) when there is none.
    FigureAnimation* AnimationEntry(std::uint32_t key);
    // The horizontal extent of the body: the box maximum's (x, y) length of the figure part "bd" (else
    // "chest"), doubled for the mosquito (MapObjectType::Creature, prototype "unmosp"); 0 when the figure has neither
    // part.
    float BodyExtent();
    // The ground height at (x, y); for flyers (movementKind 2: Banshee, Bat, Beholder, Dragon, Succub, Willowisp,
    // Ancient Curse, Shadow) the surface height (on a client the water's with its waves where it is above the ground)
    // plus the unit's z (server units) or its heightOffset.
    float GroundHeight(float x, float y);
    // Where effects (lightning, particles) start from the unit: on a client, a hero's right hand (part
    // "rh3"), another unit's weapon point (the controller's) turned by the orientation, or else its position
    // plus the bounding box centre. The server and a hero without the part rotate uninitialised stack (see
    // the notes).
    Vector3 EffectPoint();

    // Sets the hostile mask (relationsA), tells the controller, sets flags 0x80000 and marks part 11 changed.
    void SetHostileMask(std::uint32_t mask);
    // After the controller's path changed: the path forgets this unit as a tracked object, the motion takes the
    // movement speeds, its segment -1, and is rebuilt for the path; marks part 10.
    void RefreshMotion();
    // Moves the unit to `newPlayer` (nothing when it is the current one): the old player loses it, the new one gains
    // it, part 11 is marked and the controller hears of it.
    void SetPlayer(Player* newPlayer);
    // As RefreshMotion with the speeds given (the motion's speed scale and base turn rate) and no part
    // marked.
    void SetMotionSpeeds(float speed, float turnRate);
    bool HasPlayer() const;
    // Twice above.z.
    float DoubleHeight() const;
    ItemArmor* WornItem(int slot) const;
    // SetPlayer(null), the controller's release, every item slot released and emptied (quick items, weapons, spells,
    // armour), the carried items released and their array freed.
    void ReleaseUnit();
    // The object's release, the map object's Destroy, then Reset.
    void DestroyUnit();

    UnitServer* ServerController() const { return controller ? controller->ServerSide() : nullptr; }
    UnitClientSpecific* ClientController() const { return controller ? controller->ClientSide() : nullptr; }
    MapObject* AsMapObject() { return this; }

    std::string scriptName;        // network field 9
    int secondPrototype = -1;         // a second prototype index (-1 none)
    // `controller` (or null) replaces the side half: the old one is detached and released, the new one points
    // back here and gains a reference.
    void SetController(UnitController* controller);
    Ref<UnitController> controller;    // the side half (the script code calls it the perception object)
    std::uint32_t relationsA = 0;   // \ a unit regards side s as hostile when both have
    std::uint32_t relationsB = 0xFFFFFFFFu;  // / bit s set
    Player* player = nullptr;
    int side = 0;
    // The animation entries (FigureAnimation::index) the unit shows: -1 none; the second -2 for the special idle. The
    // client's RestartAnimation plays them.
    std::int8_t animationEntry = -1;
    float actionSpeed = 1.0f;       // the client: how fast an attack or a cast plays (UnitServer::ShownActionSpeed)
    std::int8_t secondEntry = -1;
    std::int8_t actionSound = 0;    // a hero's action sound (UnitClientSpecific's sounds)
    int animationStart = 0;         // the world tick the animation started at (+1 per paused tick)
    int motionMode = 0;             // 0 plays, 1 paused (the start moves on), 2 scaled
    int pathTimeShift = 0;          // 1: the client shifts its motion path's time each update
    MoveMode moveMode = MoveMode::Walk;
    MoveMode moveMode2 = MoveMode::Walk;
    std::uint32_t activeWeapon = 0xFFFFFFFFu;  // slot of the weapon in use
    int pendingWeapon = -1;         // the weapon slot to take up (-1 none; TakeUpWeapon / ShowWeapon)
    int dead = 0;
    std::uint32_t obstacle = 0;         // the unit blocks others on the sector map
    UnitMotion motion;
    float heightOffset = 0.0f;      // height above the water surface (PlaceOnGround)
    int sizeClass = 3;              // selects the 4-bit passability field in each AI map cell
    float unitRadius = kDefaultUnitRadius;  // 0.75 after Reset
    float standingHeight = kDefaultStandingHeight;  // deeper water or higher ground than (2 - height) * 16 blocks it
    // The parameter block (UnitStats rounded): the attack rate, the movement kind (2 flies), the
    // mode and base speeds and the six body slots (the unit panel's parts are their kind / current / maximum).
    UnitParams params;
    int fightAtWill = kFightAtWill;     // kFightAtWill: a party unit attacks on its own (the move panel's flag; PlayerMode::UpdateCombat), 0 not
    std::uint32_t altPassCosts = 0;     // set: path searches use the AI map's alternative cost table
    Item* weapons[4] = {};
    Item* quickItems[4] = {};
    Item* spells[8] = {};
    ItemArmor* armor[7] = {};           // a piece per armour type
    std::vector<Item*> carried;    // further items, each holding a reference
    float actionSpeeds[6] = {};     // per action kind (ActionSpeed; from the model record)
    lib::EnumArray<float, ExposureKind, 5> exposure = {};         // by ExposureKind; any at most 2 (or NaN) asks for a party refresh
};

// The slots of Unit::exposure: how near the nearest hostile unit is to sensing this one, as distance / range (at most 3).
enum class ExposureKind : int {
    Sight = 0,
    Smell = 1,     // the Sense::Smell pair
    Hearing = 2,
    Unused = 3,    // never written: stays 3
    Near = 4,
};

inline Unit* UnitOrNull(EngineObject* object) {
    return object && object->GetClassId() == ClassId::Unit ? static_cast<Unit*>(object) : nullptr;
}

// The object registered under a unit's id (the party's and the players' unit ids, a unit's speech), or null; taken as
// a unit without a class test.
inline Unit* UnitWithId(const BaseManager* objects, unsigned id) { return objects->FindObjectAs<Unit>(id); }

// Unit prototypes (global vectors; see item_db.h for the lookup rule).
namespace unitdb {
UnitPrototypeRecord* PrototypeRecord(std::uint32_t index);
UnitModelRecord* ModelRecord(std::uint32_t index);
// The weight of a body slot's protection by slot type (head 10, body 30, ...): UnitParams::ProtectionBlock.
inline constexpr int kSlotTypes = 5;
inline constexpr float kSlotWeights[kSlotTypes] = /*0073E0FC*/ {10.0f, 30.0f, 15.0f, 15.0f, 15.0f};
} // namespace unitdb

// One of the three protection layers of a body slot: what each of the seven damage types loses to it.
struct UnitStatLayer {

    int layerMask = 0;                  // the layer mask bits of the pieces added (AddArmourLayer)
    float absorb[7] = {};           // per damage type
    float spareAbsorb[7] = {};          // zeroed by ClearOuterLayers only; nothing reads it
    int state = 0;                  // > 1: the layer is there
    int reserved[2] = {};               // zeroed by the builders, saved with the stats; nothing reads them
};

// One of the six body slots of UnitStats (0 head, 1 body, 2/3 hands, 4/5 legs, as the hit locations).
struct UnitStatSlot {

    int type = 0;                   // 2 arms, 3 legs; reset to 4
    std::uint32_t vitalMask = 0;    // damage types whose full hit severs the slot
    UnitStatLayer layers[3];
    int kind = 0;                   // 0 unused, 1 severed, 2 disabled, 3 working (> 1: counts)
    float current = 0.0f;           // its hit points
    float maximum = 0.0f;
    float share = 0.0f;                 // the model slot's share of the hit points
    float factor = 0.0f;            // its share of the unit's hit points
};
static_assert(offsetof(UnitStatSlot, kind) == 0xE0);

// A value and what it currently is after modifiers.
struct UnitStatPair {
    float base = 0.0f;
    float current = 0.0f;
};
static_assert(offsetof(UnitStatPair, current) == 4);
constexpr bool NoPadding(const UnitStatPair*) { return lib::FieldsFill<&UnitStatPair::base, &UnitStatPair::current>(); }

// The hit points, mana and protection of a unit as the server keeps them (party records keep one too).
struct UnitVitals {
    // Every 15th call mana (unless `inCombat`, or as a mod's rules say) and hit points (through the slots)
    // regenerate. Returns 1 when something may have changed.
    bool Regenerate(UnitStats* stats, Unit* unit, char inCombat);
    // Zeroes everything but the first dword.
    void Reset();
    // The values rounded to nearest into `out`.
    void Pack(UnitVitalsPacked* out);

    int builtFlags = 0;                 // bit 0 set when built from the prototype
    int regenTicks = 0;             // counts 1..15
    float hitPoints = 0.0f;
    float maxHitPoints = 0.0f;
    float hitPointRegen = 0.0f;     // fraction of the maximum per regeneration
    float mana = 0.0f;
    float maxMana = 0.0f;
    float manaRegen = 0.0f;
    UnitStatPair protection[7];     // per damage type (current: what a hit loses to it)
};
constexpr bool NoPadding(const UnitVitals*) {
    return lib::FieldsFill<&UnitVitals::builtFlags, &UnitVitals::regenTicks, &UnitVitals::hitPoints,
                           &UnitVitals::maxHitPoints, &UnitVitals::hitPointRegen, &UnitVitals::mana,
                           &UnitVitals::maxMana, &UnitVitals::manaRegen, &UnitVitals::protection>();
}

// The slots of UnitStats::perception (what a unit senses) and UnitStats::conspicuity (what others sense of it). A
// seer's perception multiplies the seen unit's conspicuity in the same slot.
enum class Sense : int {
    Sight = 0,        // perception: the sight range at night; conspicuity: how visible the unit is
    DaySight = 1,     // perception only: the sight range's percentage by day
    Near = 2,         // the range sensed whatever the light / how near it is sensed
    Hearing = 3,      // perception: hearing; conspicuity: how loud the unit is (the noise it makes)
    // Read only by AIMemory::MeasureExposure; the Stench spell (effect 19) raises its conspicuity.
    Smell = 4,
    // The sixth value of the records ("unread" in units.udb.toml) is copied with the others into the stats and the
    // unit's params (saved and sent) and read by nothing.
};

// A creature's computed statistics (built from the unit's parameters).
struct UnitStats {
    // Indices of combat[].
    enum class CombatIndex : int { Reach, Attack, AttackSpread, Defence, Speed };
    // Period20: 25 / intelligence.
    float Period20();
    // The item panel's lines: strength over the setting "HP Val 1", dexterity over "MP Val 1".
    float StrengthRatio();
    float DexterityRatio();
    // pendingExperience 0, then the block read raw, as long as the stream's format version knew it (below
    // 0x45: 0x6F8 bytes, below 0x50: 0x6FC, below 0x63: 0x700, else 0x704). Returns the stream's result.
    void Load(ByteStream* stream);
    void Save(ByteStream* stream) const;
    float AttributeBase(int index);
    // Attribute `index` (0..2) with the bonus of the stat it depends on (stat - 25).
    float AttributeWithBonus(int index);
    float SkillBase(int index);
    // Skill `index` plus (stat - 25) of the stat its name starts with ('s', 'd', 'i').
    float SkillWithBonus(std::uint32_t index);
    // The weapon skill for weapon type `type`.
    float WeaponSkill(int type);
    float SkillLevelValue(int index);
    ::SkillLevelRecord* SkillLevelRecord(int index);
    // Strength * 12 (a mod's CarriedPerStrength) scaled by (1 + 0.01 * the level value of skill level 21).
    float ScaledStrength();
    // Global + 0.01 * the level value of skill level 22.
    float BackstabFactor();
    // `value` minus what the six slots take from it (by their kind, current, maximum and factor).
    float Reduce(float value);
    // `value` minus value * factor of each slot record of kind 1.
    float ReduceKind1(float value);
    // Two factors from strength and dexterity (relative to 15, over 20).
    void GetFactors(float* scaleX, float* scaleY, int unused);

    // Recomputes the current values from the bases, the skill levels, the unit's effects, the carried weight and the
    // slots; writes the maxima and hit points into `vitals`.
    void Recompute(UnitVitals* vitals, Unit* unit);
    // Only the hit point maximum and the hit points (and UnitStatsFlag::Alive when they are above 0).
    void RecomputeHitPoints(UnitVitals* vitals, Unit* unit);
    // Heals the working-or-disabled slots below their maximum by `amount`, spread by their factors over `scale` (the
    // unit's maximum); a slot back above 0.001 works again.
    void HealSlots(float scale, float amount);
    // HealSlots(vitals' maximum, amount), then the hit points.
    void Heal(UnitVitals* vitals, float amount);
    // Each used slot's maximum becomes `maxHitPoints` times its share relative to the body's; the current
    // value is clamped to it.
    void SetSlotMaxima(float maxHitPoints);
    // The same, keeping each slot's current value in proportion.
    void ScaleSlotMaxima(float maxHitPoints);
    // Slots of kind 2 or more are healed fully.
    void* RefillSlots();
    // Every used slot works again at its maximum.
    void* RestoreSlots();
    // The lowest current / maximum ratio of the used leg (type 3) / arm (type 2) slots mapped to a factor.
    // The argument is not used.
    float LegsFactor();
    float ArmsFactor();
    // 2 when `checkLoad` and the load exceeds the capacity, 1 when a leg is below the damageLevelRunLimit
    // share of its maximum, else 0.
    int MovementState(char checkLoad);
    // The hit point / mana maximum from the experience curve ("HP Val" / "MP Val" settings), strength /
    // dexterity and skill levels 16 / 17.
    float HitPointCurve();
    float ManaCurve();
    // (dexterity * 0.2 + 10) scaled by the arms and skill level 20.
    float RateValue();
    // Adds `amount` to the pending experience; a positive total moves into the experience.
    void AddExperience(float amount);
    // What the experience the unit gains is multiplied by, by its intelligence.
    float ExperienceFactor() const;
    void AddScaledExperience(float amount);
    void TakePendingExperience(float amount);
    // For a unit with a server object: AddScaledExperience, then the maxima of its vitals from the curves
    // (the slots scaled along) and its hit points.
    void GainExperience(Unit* unit, float amount);
    // Script GiveSkill: raises skill `skill` / attribute `index` by the low byte of `amount`; what the new
    // level is worth over the old one (the 1.61 ^ level curve, truncated) is booked as experience and as
    // spent experience. Then the maxima and Recompute. False when the unit has no server object.
    bool RaiseSkill(int skill, int amount, Unit* unit);
    bool RaiseAttribute(int index, int amount, Unit* unit);
    // GiveStrength / GiveDexterity / GiveIntelligence: the base value grows by `amount`, the maxima are recomputed
    // (each its own way), strength makes the unit 0.2 wider and dexterity 0.2 less high, then Recompute. Nothing
    // when the unit has no server object.
    void RaiseStrength(int amount, Unit* unit);
    void RaiseDexterity(int amount, Unit* unit);
    void RaiseIntelligence(int amount, Unit* unit);
    float SkillLevelValueCopy(int skill);

    // Applies `hit` (from `weapon`'s attack, may be null): UnitStatsFlag Head / Electrical, the
    // vitals' protection (scaled by the difficulty for units without a player), wear of the
    // weapon, then the hit location's slot (DamageSlot) or, for location 6, every slot by its
    // share. Returns whether a slot took damage (0 when nothing passed the protection).
    int ApplyHit(Unit* unit, UnitVitals* vitals, const DamageInfo* hit, Item* weapon);
    // The slot of the hit's location takes each damage type through its armour layers
    // (text-key units; each layer's armour piece wears), the weapon wears, a slot may be
    // severed (-5 times its maximum) or disabled; every damage type is logged (stream).
    // Then the hit points. Returns whether any damage passed.
    int DamageSlot(Unit* unit, UnitVitals* vitals, const DamageInfo* hit, Item* weapon);

    // The current values from the bases plus the skills (15: perception[1] by its percentage; 23-25: the stats;
    // unknown_044 = -2), the slot maxima from the hit point curve (current values clamped to them), `load`,
    // the capacity, the legs and arms factors and the rate. NPC statistics are built with it (scale 1).
    void ResetToBase(float load);
    // Learns the skill level `record` of the skill database (index / 3 is the skill, index % 3 + 1 the level)
    // unless the unit knows it at that level or better; when the hit point maximum of the curve (before and
    // after, both above 1) changes, the slots are healed by what keeps the hit points in proportion.
    void LearnSkill(const SkillDatabase* database, const ::SkillLevelRecord* record);
    // The attack skill for weapon type `type` (0-4 use skill 0, 5 and 6 skill 1, 8 the bonused skill 0;
    // others 0): for text-key units the skill byte, the weapon prototype's bonus and the stat the skill's
    // name starts with minus 25, plus the level value of skill `type`. The skill byte with the unit's effects'
    // MeleeSkill / ArcherySkill.
    float WeaponSkillBonus(WeaponType type, Unit* unit);
    // Can the unit learn skill level `record` of the skill database: learnable, the three stats at least the
    // record's, the required attribute and skill level present unless named "none" or empty, no known level
    // of the same skill id in another skill, and the record's own level above the one known. 0/1.
    bool CanLearn(const SkillDatabase* database, const ::SkillLevelRecord* record);
    // The experience learning skill level `record` (of the level records) costs: what its worth
    // (1.61 ^ (value / Skill Val 2) * Skill Val 1, the school curve) is over the level below's, truncated
    // (the first level of a skill over level 0), times perkPowerBase ^ (the sum of the known skill levels,
    // a byte), rounded to one significant digit, or two when the first digit is below 4; a price of 10 or
    // less with a first digit below 4 is rounded up.
    int SkillPrice(const ::SkillLevelRecord* record);
    // The hit location an attack aimed at `location` lands on: `location` while its slot works (kind 3; read
    // without a range check), else the first working neighbour (head: 1, 2, 3; body: 0, 2-5; hands 2 / 3: the
    // other hand, then the body; legs 4 / 5: the other leg, then the body), else a random working slot (one
    // IsaacRandom draw), else 1.
    int PickLocation(int location);

    // The rounded values into `params`.
    void Pack(UnitParams* params);
    // Zeroes the block; the attack spread becomes 1, the natural weapon none and the slot types 4.
    void Reset();
    // Clears layers 1 and 2 of every slot.
    void ClearOuterLayers();

    // Adds the armour piece to the slots its type covers (up to three, table kArmourCoverage; 7 none): for
    // each covered slot that is used, layer GetTypeGroup() gains the piece's absorb values (one set for the
    // first slot, another for the others), its layerMask the piece's mask and its state 3.
    void AddArmourLayer(ItemArmor* piece);
    // Zeroes layers 1 and 2 of every slot, then adds each piece `unit` wears whose condition rounds above 0.
    void RebuildArmourLayers(Unit* unit);
    // Out[1..7]: each damage type's protection (vitals' current value) plus the body slot's layers that are
    // there (state >= 2; layers 2, 1, 0 for text-key units, else layer 0), rounded to nearest. out[0] is left
    // alone.
    void PackBodyProtection(Unit* unit, const UnitVitals* vitals, DamageWords* out);
    // Attribute `index` for skill checks: the attribute byte for units without a text key; otherwise the
    // attribute with its stat bonus (stat - 25; 0 for other indices) plus the largest bonus of the unit's
    // quick items. Attributes 0 and 2 with the unit's effects' Science / Taming.
    float AttributeWithItems(int index, Unit* unit);
    // The skill for spell school `school` (4 counts as 3, 6 and 7 as 5): skill byte 3 (schools 0-2), 4 (3-4)
    // or 5 (5-7) with `unit`'s effects' ElementalSkill / SenseSkill / AstralSkill (none without a unit: the
    // interface's party records), plus the level value of skill school + 7, plus intelligence - 25.
    float SpellSchoolSkill(SpellSchool school, Unit* unit = nullptr);

    std::uint32_t builtFlags = 0;       // bit 0 set when built from the prototype
    float experience = 0.0f;
    float spentExperience = 0.0f;
    float strengthBase = 0.0f;
    float strength = 0.0f;          // 's'
    float dexterityBase = 0.0f;
    float dexterity = 0.0f;         // 'd'
    float intelligenceBase = 0.0f;
    float intelligence = 0.0f;      // 'i'
    float speedBase = 0.0f;
    float speed = 0.0f;             // speedBase * loadFactor
    float rateBase = 0.0f;          // 15, or dexterity * 0.2 + 10 for text-key units
    float rate = 0.0f;              // at least 1
    float modeSpeeds[4] = {};
    float sightCone = 0.0f;             // cosine of half the sight angle (-2 for text-key units: all around)
    float peripheralRange = 0.0f;       // the AI's peripheral sight range
    float sideCone = 0.0f;              // cos(90 degrees) from the builders; nothing reads it
    float load = 0.0f;              // carried weight
    float capacity = 0.0f;
    float loadFactor = 0.0f;        // LegsFactor when movementKind is 1, else 1
    float armsFactor = 0.0f;
    int movementKind = 0;               // the model's: 1 legs (load factor), 2 flies (no size classes)
    // The combat values.
    float reachHeightScale = 0.0f;  // from the model: a non-hero strikes low when the target's
                                    // standing height plus (this + 1) x its own radius passes the distance
    std::int16_t sizeClass = 0;     // 1..4 by size, 5/6 when loaded above 0.85, 7 above 1.5
    std::int16_t unused_06A = 0;
    std::int16_t sizeClass20 = 0;   // the same for 0.2 times the size
    std::int16_t sizeClass60 = 0;   // and for 0.6 times the size
    lib::EnumArray<float, CombatIndex, 5> combat;   // the prototype's
    float damage = 0.0f;
    float damageSpread = 0.0f;
    float attackCategory = 0.0f;    // the natural attack's category (UnitPrototypeRecord::attackCategory)
    float damageWeights[7] = {};    // the natural attack's, per damage type
    WeaponType naturalWeapon = WeaponType::NoWeapon;  // weapon type of the natural attack (SpellsOnly: none)
    // What the unit senses (the AI's sight and hearing), by Sense.
    lib::EnumArray<UnitStatPair, Sense, 6> perception;
    // What others sense of it, multiplied with their perception, by Sense.
    lib::EnumArray<UnitStatPair, Sense, 6> conspicuity;
    UnitStatSlot slots[6];
    std::uint8_t attributes[3] = {};
    std::uint8_t skills[8] = {};
    std::uint8_t skillLevels[0x25] = {}; // 1-based level per skill, 0 none
    std::uint32_t flags = 0;        // UnitStatsFlag bits; RepackStats clears them
    float fixedMaxHitPoints = 0.0f;  // the maximum of units without a text key
    float pendingExperience = 0.0f;
};
static_assert(offsetof(UnitStats, strengthBase) == 0x0C && offsetof(UnitStats, strength) == 0x10);
static_assert(offsetof(UnitStats, dexterityBase) == 0x14 && offsetof(UnitStats, dexterity) == 0x18);
static_assert(offsetof(UnitStats, intelligenceBase) == 0x1C);
static_assert(offsetof(UnitStats, intelligence) == 0x20);
static_assert(offsetof(UnitStats, speedBase) == 0x24);
static_assert(offsetof(UnitStats, load) == 0x50);
static_assert(offsetof(UnitStats, sizeClass) == 0x68 && offsetof(UnitStats, combat) == 0x70);
static_assert(offsetof(UnitStats, damageWeights) == 0x90 && offsetof(UnitStats, naturalWeapon) == 0xAC);
static_assert(offsetof(UnitStats, perception) == 0xB0);
static_assert(offsetof(UnitStats, slots) == 0x110);
static_assert(offsetof(UnitStats, flags) == 0x6F8);
static_assert(sizeof(UnitStats) == 0x704);   // saved as its bytes (UnitStats::Save / Load)

// The record the player keeps for each unit of the party (found by unit id through a party's record array).
// Each item list is an aligned pointer array of the record's own copies of the items.
struct PartyUnitRecord {
    // Empty texts and lists and the defaults below; value-initialised (in the party's array) the rest is zeroed.
    PartyUnitRecord() = default;
    PartyUnitRecord(PartyUnitRecord&&) noexcept = default;
    // This record's items released first (the array's erase moves the records after a removed one down).
    PartyUnitRecord& operator=(PartyUnitRecord&& from) noexcept;
    PartyUnitRecord(const PartyUnitRecord&) = delete;
    PartyUnitRecord& operator=(const PartyUnitRecord&) = delete;
    // Releases the items.
    ~PartyUnitRecord() { ClearItems(); }

    // Releases every item of the four lists, then empties them.
    void ClearItems();

    // A copy of `item` (its Clone with the world's spell manager), counted and appended to the weapons / quick items /
    // armour / spells; returns the copy.
    Item* AddWeapon(Item* item);
    Item* AddQuickItem(Item* item);
    Item* AddArmor(Item* item);
    Item* AddSpell(Item* item);
    // Releases `entry` and takes it out of the list (nothing when it is not there).
    void RemoveWeapon(Item* entry);
    void RemoveQuickItem(Item* entry);
    void RemoveArmor(Item* entry);
    void RemoveSpell(Item* entry);

    // ClearItems, then each of the four lists sized to `source`'s and filled with `party`'s copies of its items, each
    // with the source item's count and a reference.
    void CopyItemsFrom(const PartyUnitRecord* source, Party* party);
    // Ours: this record becomes a copy of `source`, a record of another party: every field, and the items as
    // CopyItemsFrom makes them in `party`, this record's.
    void CopyFrom(const PartyUnitRecord& source, Party* party);
    // The weights of the entries of the four lists added up (empty entries skipped).
    float CarriedWeight() const;

    // ClearItems and the defaults, then scriptName, figureName, parentIname, skinTexture, prototype (secondPrototype becomes a copy of it), unitId, the stats,
    // scaleX / scaleY / height and the four lists (a count, then item ids resolved in the item manager of
    // `party`, the party being loaded, and counted), then name; from version 0x51 moveMode2, weaponIndex and
    // selected, from 0x5B leaderId, from 0x61 fightAtWill, from 0x6B secondPrototype.
    void Load(ByteStream* stream, Party* party);
    // Writes what Load reads (newest version).
    void Save(ByteStream* stream);

    std::string scriptName;         // the unit's script name; a multiplayer hero's name in the hero list
    std::string name;               // the name whose text key is the unit id
    std::string figureName;         // the figure (model) name
    std::string parentIname;        // the look it was made from (WorldServer::TakeLookFromUnit)
    std::string skinTexture;
    std::string prototype;          // the unit prototype's name
    std::string secondPrototype;    // the unit's second prototype (a hero's voice file in the hero screens)
    std::uint32_t unitId = 0;           // the unit's id (saved and loaded)
    UnitStats stats;                    // the unit's statistics
    float scaleX = 0.8f;                // the figure's scale: x ...
    float scaleY = 0.2f;                // ... y; height is z
    float height = 1.0f;            // the hero's height (the hero screen shows it * 100)
    std::vector<Item*> weapons;
    std::vector<Item*> quickItems;   // (an entry counts only with count > 0)
    std::vector<Item*> armor;
    std::vector<Item*> spells;
    MoveMode moveMode2 = MoveMode::Walk;   // the unit's moveMode2
    std::uint32_t weaponIndex = 0;  // the weapon shown in the camp
    std::uint8_t selected = 0;          // the unit is selected (flags bit 4)
    int leaderId = -1;                  // the unit it follows (-1 none)
    int fightAtWill = 1;                // the unit's fightAtWill
};

// Wears `item` by `amount` (shared by its count pieces); the owner says `brokenRemark` when its condition
// rounds to 0 or less, `wornRemark` when it drops below the itemDurabilityCritical share of its maximum.
void WearItem(Item* item, Unit* unit, float amount, AckKind brokenRemark, AckKind wornRemark);
// Text-key units: the armour pieces covering hit location `location` at layer `layer` (1 or 2) wear by
// `amount`.
void WearArmour(Unit* unit, int location, int layer, float amount);
// The skill bonus byte of the weapon prototype `itemId >> 16`, as a float.
float WeaponPrototypeSkillBonus(std::uint32_t itemId);

// The unit's active effects' total `stat` (EffectTotals; 0 without a unit).
float EffectTotal(Unit* unit, EffectStat stat);
// An attack's damage `value` plus the unit's effects' Damage, scaled by their Might and Frailty with k = 0.003
// (a mod's DamagePerMight), at least 1: (1 + Might * k) / (1 + Frailty * k), 1 without a unit.
float ScaleDamageByEffects(Unit* unit, float value);
// A hit point maximum plus the effects' MaxHitPoints, scaled the same with k = 0.005 (a mod's
// HitPointsPerMight), at least 1.
float ScaleHitPointsByEffects(Unit* unit, float value);
static_assert(offsetof(UnitStats, attributes) == 0x6C8);
static_assert(offsetof(UnitStats, skillLevels) == 0x6D3);

// Resets a hit: all weights 1, multiplier 1, attackRoll and amount 3.4e36, location 6, the rest 0.
std::uint32_t ResetDamageInfo(DamageInfo* info);
// Has the hit a non-zero weight for damage type 3, 4 or 5 (NaN counts as zero)?
bool HasElementalDamage(const DamageInfo* info);

// The server-side state object of map objects (class id 0x39): the hit points.
class MapObjectServer : public MapObjectCompanion {
public:
    MapObjectServer();
    ~MapObjectServer() override;
    const char* ClassName() override;
    ClassId GetClassId() override;
    MapObjectServer* ServerSide() override { return this; }

    // Hit points rounded to a 16-bit value are <= 0.
    bool IsDead() override;
    // Hit points below -5 times the maximum.
    bool IsOverkilled() override;

    // Per-tick update: counts down the owner's effects and removes the expired ones. Returns 0.
    bool RunTick() override;
    // Copies the vitals block (0x58 bytes) from `data` and marks the owner's part 0 changed.
    void SetData(const UnitVitals* data);

    // The vitals block, the two names and the string array (a count, then each string with its terminator;
    // Load appends to the array).
    void Load(ByteStream* stream) override;
    void Save(ByteStream* stream) override;
    // No map object, the vitals reset. Returns 1.
    void Create() override;
    void Destroy() override;

    UnitVitals vitals;
    std::string parentIname;
    std::string skinTexture;
    std::vector<std::string> strings;
    ActiveEffectStats effectStats;   // the owner's effect totals (MapObject::EffectTotals; not saved)
};
inline MapObjectServer* MapObject::ServerCompanion() const { return companion ? companion->ServerSide() : nullptr; }
inline UnitVitals& MapObject::Vitals() const { return ServerCompanion()->vitals; }

class ParticleSource;

// One effect particle record of the client companion.
struct ParticleRecord {
    // Out of line (map_object_companion.cpp): releasing the source needs the complete ParticleSource.
    ParticleRecord() = default;
    ParticleRecord(ParticleRecord&&) noexcept;
    ParticleRecord& operator=(ParticleRecord&&) noexcept;
    ~ParticleRecord();

    int kind = -1;                      // the effect's kind (MapEffect::Kind())
    int power = 0x10;                   // the effect's power byte
    HeldRef<ParticleSource> source;    // null when the kind has no look
    std::uint8_t present = 0;           // set while the effect list is compared
};

// One effect kind's sound record.
struct EffectSoundRecord {
    int kind = -1;              // the effect's kind (MapEffect::Kind())
    int handle = -1;            // the kind's loop as a sound sequence, -1 none
    std::uint32_t timer = 0;    // ticks to the next sound of a loop by ticks (it plays when the count runs below 0)
    std::uint8_t present = 0;   // set while the effect list is compared
};

// The client-side companion of a map object (ClassName "MapObjectClientSpecific"); its owner is a unit for IsDead
// / IsOverkilled.
class MapObjectClientSpecific : public MapObjectCompanion {
public:
    // Defined in map_object_companion.cpp: the members' destructors need Light complete.
    MapObjectClientSpecific();
    ~MapObjectClientSpecific() override;
    const char* ClassName() override;
    ClassId GetClassId() override;
    MapObjectClientSpecific* ClientSide() override { return this; }

    bool IsDead() override;
    bool IsOverkilled() override;
    // A hit of `damage` with the hit-kind bits `kind` on a living MapObjectFlag::InParty object shows its number
    // over it.
    void Hit(int damage, int kind) override;

    // No light state, the particle array emptied, no end sound, no map object. Returns 1.
    void Create() override;

    // Effect countdown and end sounds, looping effect sounds, the light following the object. Returns 1.
    bool RunTick() override;

    // The object's effect list changed; the particles and the looping sounds follow it. `first` is set when
    // the list arrives with the object (no start sounds, the loops start; looks run 30 ticks ahead, the starting
    // rings are left out).
    void EffectsChanged(bool first) override;
    // One particle record per effect kind at the kind's highest power, its look from the kind's record
    // (SpellRecord::look, lookRing, figure): records still matching are kept (a power change rescales the source),
    // new ones make the kind's look and start its ring; records whose kind is gone stop their look and start the ring
    // again, inverted; the figure flags (Invisible, Stunned) follow the kinds left, their tint or alpha reset as they
    // go.
    void UpdateEffectParticles(bool first);
    // One sound record per effect kind: a new kind plays its start sound and starts its loop, a vanished one stops
    // its loop, plays its end sound (unless the object is dead) and is removed.
    void UpdateEffectSounds(bool first);
    // A new point light (the light factory's class 0x31) of `colour` (rgb of an rgba) and `radius`, 2 above
    // the object, replaces the light (the old one hidden first); flags 0x580 (0x40 more with `flag`), then
    // shown.
    void CreateLight(const float* colour, float radius, bool flag);
    // A hidden light (flags 0x80) that is not held (0x200) is shown: the light manager adds it and a unit's
    // client half lights its figure.
    void ShowLight();
    // A shown light not held is hidden: the light manager drops it and the client half unlights the figure.
    void HideLight();
    // Mode 1: the light (a new default one when there is none) is shown and held (flags 0x200), its id added
    // to the light factory's list; mode 2: a light is hidden, its id removed from the list and the light
    // released.
    void SetLightMode(int mode) override;
    // Everything released: particles, light, no object.
    void Destroy() override;


    // How far above the object its light stands.
    static constexpr float kLightHeight = 2.0f;

    std::uint32_t lightStateA = 0;      // cleared by Construct, Create and Destroy; nothing reads it
    std::uint32_t lightStateB = 0;      // the same
    std::vector<ParticleRecord> particles;  // the effect particles
    std::vector<EffectSoundRecord> sounds;        // the looping effect sounds
    Ref<Light> light;       // counted
    int endSound = 0;       // the end sound's handle (-1 none)
};
inline MapObjectClientSpecific* MapObject::ClientCompanion() const { return companion ? companion->ClientSide() : nullptr; }

