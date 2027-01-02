// A spell effect's later states: the per-tick dispatch and the lasting effects (state 2), plus the release helpers. See docs/notes/items_spells.md.
#include "game/ai/ai_map.h"
#include "game/objects/map_object.h"
#include "game/script/script.h"
#include "game/script/script_rules.h"
#include "game/script/script_spell_host.h"
#include "game/spells/spell.h"
#include "game/spells/spell_effect_internal.h"
#include "game/combat/combat.h"
#include "game/players/player.h"
#include "game/units/unit.h"
#include "game/ai/unit_ai.h"
#include "game/effects/world_effect.h"
#include "lib/float_select.h"

#include <algorithm>

using namespace spellfx;

namespace {

// --- State 2 -------------------------------------------------------------------------------------

// Possession: the caster's player sees the target, its controller's two lists and its id;
// the target is flagged (0x2000000) and the units around it wake.
// CastSpell refuses possession without a mod's rules (rules::AllowsSpell); a save's cast goes on.
void Possession(SpellEffect* e) {
    if (!IsUnit(e->caster)) {
        e->state = kStateEnded;
        return;
    }
    auto* player = e->caster->player;
    if (player && IsUnit(e->target)) {
        MapObject* target = e->target;
        UnitServer* server = ControllerOf(UnitOrNull(target));
        ScriptGroup* group = &player->Server()->possessedGroup;
        group->Insert(target);
        group->InsertAll(server->brain.memory.visible);
        group->InsertAll(server->brain.memory.seenCorpses);
        player->Server()->possessedId = target->id;
        target->flags |= MapObjectFlag::SeeAll;
        float sight = server->moveFactors[MoveFactor::Sight] * server->stats.perception[Sense::Sight].current;
        float floor = server->stats.perception[Sense::Near].current;
        float reach = MaxKeepB(sight, floor);
        float wake = reach * kPossessWake + kPossessWakeBase;
        e->world->WakeUnitsAround(target->localPosition, wake);
    }
    int ticks = e->timer - 1;
    e->timer = ticks;
    if (ticks < 0) e->state = kStateEnded;
}

constexpr int kLinkShareTicks = 32;

// What a mod's rules send along the link (rules::LinkFlow), within what one has and the other has room for.
void ShareMana(SpellEffect* e) {
    Unit* target = UnitOrNull(e->target);
    if (!target) return;
    UnitVitals& from = e->caster->Vitals();
    UnitVitals& to = target->Vitals();
    if (!(from.maxMana > 0.0f && to.maxMana > 0.0f)) return;
    float flow = rules::LinkFlow(0.0f, from.mana, from.maxMana, to.mana, to.maxMana, e->HeldSpell()->damage);
    flow = std::min({flow, from.mana, std::max(0.0f, to.maxMana - to.mana)});
    flow = std::max({flow, -to.mana, std::min(0.0f, from.mana - from.maxMana)});
    if (flow == 0.0f) return;
    from.mana -= flow;
    to.mana += flow;
    e->caster->MarkChanged(NetField::Vitals);
    target->MarkChanged(NetField::Vitals);
}

// Link: the link lasts while both units are free; it ends with a sound (and a complaint from the
// caster when a unit got busy).
// CastSpell refuses the link without a mod's rules (rules::AllowsSpell); a save's cast goes on.
void Link(SpellEffect* e) {
    bool free = e->target && e->caster && e->target->IsLargeUnit() == 0 &&
                e->caster->IsLargeUnit() == 0 && e->target->IsDead() == 0 &&
                e->caster->IsDead() == 0;
    if (free) {
        if (e->timer % kLinkShareTicks == 0) ShareMana(e);
        int ticks = e->timer - 1;
        e->timer = ticks;
        if (ticks >= 0) return;
        e->CreateSound("magic\\Link\\end.wav", e->position, kZeroVector, kVolume, kHearing);
    } else {
        e->CreateSound("magic\\Link\\end.wav", e->position, kZeroVector, kVolume, kHearing);
        if (IsUnit(e->caster)) ControllerOf(e->caster)->Shout(AckKind::LinkEnded);
    }
    e->state = kStateEnded;
}

} // namespace

int SpellEffect::Update() {
    if (!world) return 0;
    SpellType type = HeldSpell()->Behaviour();
    switch (state) {
    case kStateCasting: Start(type); return 1;
    case kStateMissile: state = kStateEnded; return 1;   // a save's cast of a spell that runs on its script now
    case kStateLasting: UpdateLasting(type); return 1;
    case kStateScripted:
        if (!host || !host->Tick(*this)) state = kStateEnded;
        return 1;
    default:
        if (footprintStamped) Unblock();
        ReleaseOwned();
        ReleaseVisual();
        ReleaseSound();
        ReleaseLight();
        return 0;
    }
}

void SpellEffect::UpdateLasting(SpellType type) {
    switch (type) {
    case SpellType::Possession: Possession(this); break;
    case SpellType::Link: Link(this); break;
    default: state = kStateEnded; break;   // a save's cast of a spell that runs on its script now
    }
}

void SpellEffect::Own(Effect* object, int ticks, int payload) {
    world->AddTimedObject(object);
    SpellOwned& entry = owned.emplace_back();
    entry.object.Assign(object);
    entry.ticks = ticks;
    entry.payload = payload;
}

void SpellEffect::TickOwned(std::vector<SpellArrival>* arrived) {
    for (auto entry = owned.begin(); entry != owned.end();) {
        Effect* object = entry->object;
        bool goes = false;
        if (entry->payload) {
            const auto* missile = static_cast<EffectMissile*>(object);
            if (missile->arrived) {
                arrived->push_back({entry->payload, missile->targetId, missile->localPosition});
                goes = true;
            }
        } else if (entry->ticks > 0) {
            goes = --entry->ticks == 0;
        }
        if (goes) {
            world->RemoveTimedObject(static_cast<unsigned>(object->id));
            entry = owned.erase(entry);
        } else if (!world->timedObjects.map.contains(static_cast<unsigned>(object->id))) {
            entry = owned.erase(entry);   // it ended on its own (a one-shot particle)
        } else {
            ++entry;
        }
    }
}

bool SpellEffect::OwnsPending() const {
    for (const SpellOwned& entry : owned)
        if (entry.ticks > 0 || entry.payload) return true;
    return false;
}

void SpellEffect::ReleaseOwned() {
    for (const SpellOwned& entry : owned) world->RemoveTimedObject(static_cast<unsigned>(entry.object->id));
    owned.clear();
}

void SpellEffect::ReleaseVisual() { Hold(this, visual, nullptr); }

void SpellEffect::ReleaseSound() { Hold(this, sound, nullptr); }

void SpellEffect::ReleaseLight() { Hold(this, light, nullptr); }
