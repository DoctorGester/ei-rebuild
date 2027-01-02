-- The rules SpellAddon's settings change: a mod that has a SPELLADDON.INI plays by it as it is. SpellAddon is a plugin
-- of the original game; only what its settings are called and what they do is followed here (docs/modding.md, "Rules").
-- A mod's own Res\rules\rules.lua is asked after this file.

local settings = Settings("SPELLADDON.INI")
if not settings then return {} end

---@type ei.Rules
local rules = {}
local gameplay, balance = settings.gameplay, settings.rebalanceengine
-- The mod's file shares the library's tables: what the rules below call stays theirs whatever it does to them.
local max, min, gmatch = math.max, math.min, string.gmatch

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

if gameplay.changeexpforint == 1 then
    local perPoint = number(gameplay, "expforint", 1.0245)
    function rules.ExperienceFactor(unit, factor)
        return perPoint ^ (unit.intelligence - 25)
    end
end

-- Every hero gets the whole award.
if gameplay.fullexpforall == 1 then
    function rules.ExperienceShare(share, award)
        return award
    end
end

-- Running: another part of the maximum (rewriterunabilitytime), which newrunsystem takes as the amount itself (1) or
-- with an amount added (2).
local system = balance.newrunsystem
if balance.rewriterunabilitytime == 1 or system == 1 or system == 2 then
    local part = balance.rewriterunabilitytime == 1 and number(balance, "runconst", 1 / 150) or 1 / 150
    local added = system == 2 and number(balance, "runconstex", 0.5) or 0
    function rules.RunCost(unit, cost, maxMana)
        if system == 1 then return part end
        return maxMana * part + added
    end
end

if number(gameplay, "nonstopmanaregen", 0) > 0 then
    function rules.RegeneratesMana(unit, regenerates)
        return true
    end
end

if gameplay.possessioncharmlink == 1 then
    local cut = { possession = true, charm = true, link = true }
    function rules.AllowsSpell(allowed, spell)
        return allowed or cut[spell] == true
    end
end

-- Every area spell reaches those who fly (1), or Invoke Lightning alone (2).
local onAir = gameplay.splashdamageonair
if onAir == 1 or onAir == 2 then
    function rules.AreaSpellHits(unit, hits, spell)
        return hits or onAir == 1 or spell == "inv_lit"
    end
end

-- No spell with a rune of an item that casts by itself (ic: while it is worn, it: at a hit) goes into a wand.
if number(gameplay, "batterycharge", 0) > 0 then
    function rules.WandAccepts(accepts, spell, runes)
        for rune in gmatch(runes, "%S+") do
            if rune == "ic" or rune == "it" then return false end
        end
        return accepts
    end
end

-- Dusk and dawn: a ramp of visionmulpowbetween an hour between the day and the night.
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

if gameplay.visioninweather == 1 then
    local bad = number(gameplay, "visionweathermul", 0.9)
    function rules.WeatherSight(factor, weather)
        return weather ~= 0 and bad or factor
    end
end

rules.SheathesWeapon = gameplay.heroscanhideweapons == 1

if gameplay.longnick == 1 then rules.NameLength = 28 end

rules.ShowsHearing = gameplay.infowindowremake == 1
rules.ShowsGait = gameplay.showtype == 1
rules.ShowsEveryMana = gameplay.showmanaforeveryone == 1

if gameplay.strengthstats == 1 then
    rules.HitPointsPerMight = number(gameplay, "strhp", 0.005)
    rules.DamagePerMight = number(gameplay, "strdmg", 0.003)
    rules.CarriedPerStrength = number(gameplay, "strweight", 12)
end

-- Each point of strength and dexterity above 25 strengthens a weapon by its share, each of intelligence a spell.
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

-- Towards both having the same share of their maximum, by the spell's strength at a time.
if is("linkremaster", 1) then
    function rules.LinkFlow(flow, mana, maxMana, otherMana, otherMax, power)
        local wanted = (mana + otherMana) * otherMax / (maxMana + otherMax) - otherMana
        local most = max(power, 0)
        return max(-most, min(wanted, most))
    end
end

-- The switches nothing here follows, by section (some have two); the log names those a mod has on. Left out are the
-- ones the game has no use for: what it does itself (automaticruncontrol) and the patches of the original program
-- (unlockmoney, expirementalfxes, notrash, ultrafixes, manygameexe, importantalerts, versionalerts).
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
        visionfix aggrmod
        backstabsforall
        bigmapspatch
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
