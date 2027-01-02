-- The rules SpellAddon's settings change: a mod that has a SPELLADDON.INI plays by it as it is. SpellAddon is a plugin
-- of the original game; only what its settings are called and what they do is followed here (docs/modding.md, "Rules").
-- A mod's own Res\rules\rules.lua is asked after this file.
--
-- Above each rule: the switch, the values of it that are followed, and what it does. With a switch off or missing the
-- table has no hook for it, or the game's own value, and the game's rule stays.

local settings = Settings("SPELLADDON.INI")
if not settings then return {} end

---@type ei.Rules
local rules = {}
local gameplay, balance = settings.gameplay, settings.rebalanceengine
-- The mod's file shares the library's tables: what the rules below call stays theirs whatever it does to them.
local floor, max, min, gmatch = math.floor, math.max, math.min, string.gmatch

-- SpellAddon takes a decimal comma too.
local function number(section, key, default)
    local value = section[key]
    if type(value) == "string" then value = tonumber((value:gsub(",", "."))) end
    return value or default
end

-- What the log names: a switch that is on and has no rule here.
local missing = {}

-- Whether `switch`, which has several ways of its own, is set to the one there is a rule for.
local function is(switch, followed)
    local value = number(gameplay, switch, 0)
    if value ~= 0 and value ~= followed then missing[#missing + 1] = string.format("%s=%g", switch, value) end
    return value == followed
end

-- changeexpforint = 1: what a unit gains of experience grows by the factor expforint for each point of intelligence
-- above 25, and shrinks by it for each below. The game's factor: 1.04.
if gameplay.changeexpforint == 1 then
    local perPoint = number(gameplay, "expforint", 1.0245)
    function rules.ExperienceFactor(unit, factor)
        return perPoint ^ (unit.intelligence - 25)
    end
end

-- fullexpforall = 1: every hero gets the whole award of experience. The game divides it: equally among the heroes of
-- one player, in a network game by the heroes' experience.
if gameplay.fullexpforall == 1 then
    function rules.ExperienceShare(share, award)
        return award
    end
end

-- What a tick of running costs of the stamina. The game's: a 150th of the maximum.
-- rewriterunabilitytime = 1: runconst is the part of the maximum in place of 1 / 150.
-- newrunsystem = 1: that number is the cost itself, the same for everyone. = 2: runconstex is added to the part.
local system = balance.newrunsystem
if balance.rewriterunabilitytime == 1 or system == 1 or system == 2 then
    local part = balance.rewriterunabilitytime == 1 and number(balance, "runconst", 1 / 150) or 1 / 150
    local added = system == 2 and number(balance, "runconstex", 0.5) or 0
    function rules.RunCost(unit, cost, maxMana)
        if system == 1 then return part end
        return maxMana * part + added
    end
end

-- nonstopmanaregen = 1 or more: stamina comes back all the time, in a fight and on the run too. The game gives it back
-- only to a unit that does nothing.
if number(gameplay, "nonstopmanaregen", 0) > 0 then
    function rules.RegeneratesMana(unit, regenerates)
        return true
    end
end

-- possessioncharmlink = 1: the spells Possession, Charm and Link work. The game was shipped with them switched off:
-- they can be cast, and nothing happens.
if gameplay.possessioncharmlink == 1 then
    local cut = { possession = true, charm = true, link = true }
    function rules.AllowsSpell(allowed, spell)
        return allowed or cut[spell] == true
    end
end

-- splashdamageonair = 1: spells that hit an area hit those who fly above it too. = 2: Invoke Lightning alone does. The
-- game's hit none who fly.
local onAir = gameplay.splashdamageonair
if onAir == 1 or onAir == 2 then
    function rules.AreaSpellHits(unit, hits, spell)
        return hits or onAir == 1 or spell == "inv_lit"
    end
end

-- batterycharge = 1 or more: no spell with a rune of an item that casts by itself (ic: while it is worn, it: at a hit)
-- goes into a wand. The game allows it.
if number(gameplay, "batterycharge", 0) > 0 then
    function rules.WandAccepts(accepts, spell, runes)
        for rune in gmatch(runes, "%S+") do
            if rune == "ic" or rune == "it" then return false end
        end
        return accepts
    end
end

-- nightpowervisionpatch = 1: night, when units see less far, comes and goes by steps. From visionevening it grows by
-- visionmulpowbetween of the whole an hour, and is whole from visionnight to visionmorning; from there it shrinks as
-- fast, and is over by visionday. The game's grows from 20 to 24 and ends at once, at 8.
if gameplay.nightpowervisionpatch == 1 then
    local evening, night = number(gameplay, "visionevening", 18), number(gameplay, "visionnight", 22)
    local morning, day = number(gameplay, "visionmorning", 4), number(gameplay, "visionday", 8)
    local slope = number(gameplay, "visionmulpowbetween", 0.25)
    function rules.NightLevel(level, hours)
        if hours >= night or hours <= morning then return 1 end
        if hours < day then return max(1 - (hours - morning) * slope, 0) end
        if hours > evening then return min((hours - evening) * slope, 1) end
        return 0
    end
end

-- visioninweather = 1: in rain and snow units see visionweathermul times as far as when it is dry. The game's: 0.9.
if gameplay.visioninweather == 1 then
    local bad = number(gameplay, "visionweathermul", 0.9)
    function rules.WeatherSight(factor, weather)
        return weather ~= 0 and bad or factor
    end
end

-- heroscanhideweapons = 1: the key of the weapon in hand, or a click on it, puts it away, and the hero fights with his
-- bare hands. In the game that does nothing.
rules.SheathesWeapon = gameplay.heroscanhideweapons == 1

-- longnick = 1: the name of a hero of the network game may have 28 characters. The game's: 10.
if gameplay.longnick == 1 then rules.NameLength = 28 end

-- The panel of the unit under the mouse or chosen.
-- infowindowremake = 1: it shows the unit's hearing beside its sight, and attack and defence in one line.
rules.ShowsHearing = gameplay.infowindowremake == 1
-- showtype = 1: it says how the unit moves for those that walk too; the game says it only of the others.
rules.ShowsGait = gameplay.showtype == 1
-- showmanaforeveryone = 1: it has the stamina bar for every unit; the game's only for the party.
rules.ShowsEveryMana = gameplay.showmanaforeveryone == 1

-- strengthstats = 1: other numbers for strength. strhp and strdmg: what a point of the strength spell adds to the hit
-- points and to the damage, as a part of them (a point of the weakness spell takes as much away); the game's: 0.005 and
-- 0.003. strweight: the load a point of a unit's strength carries; the game's: 12.
if gameplay.strengthstats == 1 then
    rules.HitPointsPerMight = number(gameplay, "strhp", 0.005)
    rules.DamagePerMight = number(gameplay, "strdmg", 0.003)
    rules.CarriedPerStrength = number(gameplay, "strweight", 12)
end

-- damageboost = 1: attributes strengthen blows and spells. Each point above 25 adds a part of the damage, and each
-- below takes it away: 1 / str for strength and 1 / dex for dexterity with a weapon, 1 / int for intelligence with a
-- spell. It comes on top of the game's own damage.
if is("damageboost", 1) then
    local strength, dexterity = number(gameplay, "str", 100.0012), number(gameplay, "dex", 100.0013)
    local intelligence = number(gameplay, "int", 100.0014)
    function rules.WeaponDamage(unit, damage)
        return damage * (1 + (unit.strength - 25) / strength + (unit.dexterity - 25) / dexterity)
    end
    function rules.SpellPower(unit, power, spell)
        return power * (1 + (unit.intelligence - 25) / intelligence)
    end
end

-- linkremaster = 1: the Link spell moves stamina between the two it ties, towards both having the same share of their
-- maximum, at most the spell's strength at a time. The game's link, which possessioncharmlink switches on, does nothing
-- but hold.
if is("linkremaster", 1) then
    function rules.LinkFlow(flow, mana, maxMana, otherMana, otherMax, power)
        local wanted = (mana + otherMana) * otherMax / (maxMana + otherMax) - otherMana
        local most = max(power, 0)
        return max(-most, min(wanted, most))
    end
end

-- visionfix = 1: a unit loses sight of one that is after it as of anyone else. In the game it goes on seeing him,
-- wherever he is. aggrmod = 6 does the same.
rules.SeesPursuers = gameplay.visionfix ~= 1
-- aggrmod = 6: monsters give up who got away; the game's never do. While an enemy is out of a monster's senses, it
-- counts towards losehardcore each time it thinks, and there it gives him up. It counts faster the farther he is
-- (losefactor1 a unit of distance, and losefactor3 to start with), the lower its level (losefactor2 is added to the
-- level, which divides) and the higher the difficulty (difffactor is added to it, and multiplies); maxadd is the least
-- for which the distance and the level count at all.
-- follow = 0: it goes to look where it lost him; = 1: it does not. visiondependence: how many times farther than it
-- finds an enemy it goes on seeing one it has found.
if is("aggrmod", 6) then
    local perDistance, farther = number(gameplay, "losefactor1", 15), number(gameplay, "losefactor3", 5)
    local perLevel, harder = number(gameplay, "losefactor2", 5), number(gameplay, "difffactor", 2)
    local least = number(gameplay, "maxadd", 2)
    rules.SeesPursuers = false
    rules.LooksWhereLost = number(gameplay, "follow", 0) == 0
    rules.KeptSight = number(gameplay, "visiondependence", 1.05)
    rules.GivesUpAt = floor(number(gameplay, "losehardcore", 100000)) % 65536
    function rules.LosesTrack(gain, side, level, distance, difficulty)
        if side == 0 then return -1 end
        local times = (floor(distance + 0.5) * perDistance + farther) // max(level + perLevel, 1)
        local added = difficulty + harder
        return times >= least and added * times or added
    end
    -- Not followed: allies who count too, and the alarm that the plugin raises at the wrong unit.
    if number(gameplay, "loseallyfast", 0) == 0 then missing[#missing + 1] = "loseallyfast=0" end
    if number(gameplay, "improve", 0) ~= 0 then missing[#missing + 1] = "improve" end
end

-- backstabsforall = 1: a monster's blow from behind is a stab in the back as well, and nobody stabs one who runs. In
-- the game only the units of the players stab.
rules.EveryoneBackstabs = gameplay.backstabsforall == 1

-- The switches nothing here follows, by section (some have two); the log names those a mod has on. Left out are the
-- ones the game has no use for: what it does itself (automaticruncontrol, bigmapspatch) and the patches of the original
-- program (unlockmoney, expirementalfxes, notrash, ultrafixes, manygameexe, importantalerts, versionalerts).
local switches = {
    aicastertable = [[
        rebuildedaicastertable]],
    aioffendtable = [[
        rebuildedaioffendtable]],
    animationsspeed = [[
        rewriteactionsspeed]],
    fonts = [[
        changefont]],
    gameplay = [[
        avrgarmors showallquestsinmulti spellsaimod spellsarealwaysconstructable archersdefence unbreakablebodyparts
        enablekillsinmulti rangedweaponbackstabs newattackdefence changeweightrangebonuses allowheroesarmors
        newrangedweapontypes randomlessaimedhits increasinghitchance runawaydistcontrol nightpower duels acidattack
        armorspell heroalwayscanrun speedboost actionspatch actionsdexteritymovespeed cleveranimationsspeedup nhits
        diffchange newdifficultylevels saveall extendedmerc shopschanges shopsnewnormalchanges copystatscut
        liftchanges liftdebuffs encumbrancemovespeed encumbranceattackspeed improvedstealing dmgtypes avgarmors
        itemslightchanges camp newoptions newperks possessionpatch npcsmana newspells lastspellsdamagetype
        offensivespells inspirationintelligence teleportboost shrinkenlargerebalance hidefireworks wallsfrequency
        wallspercentage controlmagic effectredraws stenchremaster regenerationremaster speedslowremaster
        strengthweakrebalance allowcastsonbriefings fakesrcrune filtersarealwaysusing tornadochanges changesounds
        vampirism maxmanatrans fhrunetrans rewritenpcvisionarc spellsprioritys otherspellcastingai
        npcsspellcastingtactics removenpcsblock everyoneishero allysseeseachothers newplayersafetyconditions
        fearpatch stupidenemies hyperreactions hearingreactionspatch nightvisionincaves newbigtables allvisible
        sizerebalance unitsrunfromdangers enablecheatsinmulti extendedparams disableexppenalty rewriteperssize
        infowindowschanges meterscale allodsinfo exploredcolors lightsboost mainmenuweather drawvisiblepatch
        playingnewloadingscreens musictimings newzonescpecificmusic disabledragon noruinszoneanimation
        dontmergegipathzones newallodsacks newcounters nogameoveronleadersdeath hiddenzonesexits segmentsonexitenter
        autorunmobfile infiniteaddmobspawn standtrans waslootedtrans castscripttrans castspellunittrans
        castspellpointtrans giveunitspelltrans hptrans mptrans legendaryspellsystem getplayertrans setplayertrans
        groupseetrans unitseetrans getaiclasstrans runtrans crawltrans killunittrans fixworldtimetrans
        movetoobjecttrans playmusictrans notifydeaths notifylootings genocideincvars genocidedipvars removefrozenvar
        freemultiplayervars setspellaggressiontrans]],
    rebalanceengine = [[
        rewriteskillscounting rewriteherolevelcounting useonlymindamage backstabvisualbase difficultyreset
        meleesum_low meleesum_1 meleesum_2]],
    saves = [[
        savecontrol]],
    skills = [[
        extendedskills]],
    speed = [[
        spellsaimod spellsarealwaysconstructable allowmpspeed rewritespeed rewritespeedkey rewriteotherspeed
        disablepause disablepausekey showallquestsinmulti gsgetvar gssetvar]],
    speedrun = [[
        timervars]],
    stealing = [[
        extendedstealing]],
    tech = [[
        scriptchecking drawunitsids]],
}
for section, names in pairs(switches) do
    for name in names:gmatch("%S+") do
        if number(settings[section], name, 0) ~= 0 then missing[#missing + 1] = name end
    end
end
if #missing > 0 then print("SPELLADDON.INI: no rule here for " .. table.concat(missing, ", ")) end

return rules
