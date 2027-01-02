// The rules files' Lua state, their hooks and the `unit` the hooks read. See script_rules.h.
#include "game/script/script_rules.h"

#include "engine/core/lua_sandbox.h"
#include "engine/data/ini_file.h"
#include "engine/mods/mod_folders.h"
#include "game/script/script_lua_number.h"

#include "lib/crt.h"
#include "lib/text_case.h"
#include "platform/log.h"
#include "platform/platform.h"

#include "rule_files/builtin.h"

#include "eris/lua.h"
#include "eris/lauxlib.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <optional>
#include <utility>
#include <variant>

namespace rules {
namespace {

enum class Hook : int {
#define EI_RULES_HOOK(name, params, returns, text) name,
#include "game/script/script_rules_api.inc"
    Count
};
constexpr int kHooks = static_cast<int>(Hook::Count);
constexpr std::array<const char*, kHooks> kHookNames = {
#define EI_RULES_HOOK(name, params, returns, text) #name,
#include "game/script/script_rules_api.inc"
};

constexpr struct {
    std::string_view name;
    float UnitValues::*value = nullptr;
} kUnitFields[] = {
#define EI_RULES_UNIT(name, text) {#name, &UnitValues::name},
#include "game/script/script_rules_api.inc"
};

// The values by name.
struct ValueField {
    std::string_view name;
    std::variant<float Values::*, bool Values::*> field;
};
constexpr std::initializer_list<ValueField> kValues = {
#define EI_RULES_VALUE(name, kind, type, field, initial, text) {#name, &Values::field},
#include "game/script/script_rules_api.inc"
};

constexpr const char* kFile = "Res\\rules\\rules.lua";
constexpr const char* kUnitMeta = "ei.rules_unit";
// The instructions one hook (or a file's top level) may run, counted in steps: a loop that never ends is an error.
constexpr int kStep = 1000;
constexpr int kSteps = 100;
// Lua's own globals the rules go without, a formula having no use for them: what could catch that error and go on, and
// what could give a value a finalizer, which Lua runs without the count.
constexpr const char* kRemovedGlobals[] = {"pcall", "xpcall", "coroutine", "setmetatable", "collectgarbage"};

struct File {
    std::string path;       // for messages
    std::array<int, kHooks> hooks{};    // the registry's references to its functions (LUA_NOREF: none)
    std::array<bool, kHooks> told{};    // its failure is in the log
};

// What a hook gets and gives.
using Value = std::variant<float, bool, std::string_view>;

void Push(lua_State* L, Value value) {
    if (const float* number = std::get_if<float>(&value)) lua_pushnumber(L, scriptlua::ToLuaNumber(*number));
    else if (const bool* truth = std::get_if<bool>(&value)) lua_pushboolean(L, *truth);
    else lua_pushlstring(L, std::get<std::string_view>(value).data(), std::get<std::string_view>(value).size());
}

// The answer on the top of the stack, when it is of the kind of `asked`: a finite number, or true or false.
std::optional<Value> Answer(lua_State* L, Value asked) {
    if (std::holds_alternative<bool>(asked)) {
        if (lua_isboolean(L, -1)) return Value(lua_toboolean(L, -1) != 0);
    } else if (lua_type(L, -1) == LUA_TNUMBER) {
        const float number = scriptlua::FromLuaNumber(lua_tonumber(L, -1));
        if (std::isfinite(number)) return Value(number);
    }
    return std::nullopt;
}

// The value on the top of the stack into the field, when it is of its type.
bool Set(lua_State* L, std::variant<float Values::*, bool Values::*> field) {
    if (const auto* truth = std::get_if<bool Values::*>(&field)) {
        const std::optional<Value> answer = Answer(L, false);
        if (answer) g_values.*(*truth) = std::get<bool>(*answer);
        return answer.has_value();
    }
    const std::optional<Value> answer = Answer(L, 0.0f);
    if (answer) g_values.*std::get<float Values::*>(field) = std::get<float>(*answer);
    return answer.has_value();
}

struct Runtime {
    Runtime();
    ~Runtime() { lua_close(L); }
    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;

    void Add(const std::string& path, std::string_view text);
    void StartSteps();
    Value Ask(Hook hook, const UnitValues* asked, Value value, std::initializer_list<Value> more);

    lua_State* L = nullptr;
    std::vector<File> files;            // in the order they are asked
    int unitValue = LUA_NOREF;          // the one `unit`
    const UnitValues* unit = nullptr;    // the unit of the hook that runs
    int steps = 0;                      // the count hook's calls since the running call began
    bool loading = false;               // a file's top level runs
    std::optional<std::string> settings;    // LoadTexts'
};

std::unique_ptr<Runtime> g_runtime;

void CountSteps(lua_State* L, lua_Debug*) {
    if (++g_runtime->steps < kSteps) return;
    luaL_where(L, 0);   // the function that runs, not this hook
    lua_pushfstring(L, "ran over %d instructions", kStep * kSteps);
    lua_concat(L, 2);
    lua_error(L);
}

int PrintToLog(lua_State* L) {
    std::string line;
    for (int i = 1, count = lua_gettop(L); i <= count; ++i) {
        if (i > 1) line += '\t';
        line += luaL_tolstring(L, i, nullptr);
        lua_pop(L, 1);
    }
    ei::Log("rules: lua: %s", line);
    return 0;
}

int UnitField(lua_State* L) {
    const std::string_view name = luaL_checkstring(L, 2);
    if (!g_runtime->unit) return luaL_error(L, "a unit works only in the hook it was given to");
    for (const auto& field : kUnitFields)
        if (field.name == name) {
            lua_pushnumber(L, scriptlua::ToLuaNumber(g_runtime->unit->*field.value));
            return 1;
        }
    return luaL_error(L, "a unit has no value %s", name.data());
}

int UnitSet(lua_State* L) { return luaL_error(L, "a unit's values are read only"); }

// The error on the top of the stack (its own __tostring would run unprotected).
std::string ErrorText(lua_State* L) {
    const char* text = lua_tostring(L, -1);
    return text ? text : std::string("an error that is a ") + luaL_typename(L, -1);
}

std::string Lower(std::string text) {
    text::LowerInPlace(text.data(), text.size());
    return text;
}

// A key's value: what stands before a comment, as a number when it is one.
void PushValue(lua_State* L, std::string value) {
    value.resize(std::min(value.find(';'), value.size()));
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) value.pop_back();
    if (lua_stringtonumber(L, value.c_str()) == 0) lua_pushlstring(L, value.data(), value.size());
}

int EmptySection(lua_State* L) {
    lua_newtable(L);
    return 1;
}

int Settings(lua_State* L) {
    const std::string name = luaL_checkstring(L, 1);
    if (!g_runtime->loading) return luaL_error(L, "Settings works only while the rules file loads");
    // desktop.ini, Windows' own, is none of the files the peers of a network game compare (modhash::Counted).
    const std::string lower = Lower(name);
    if (lower.find_first_of("\\/:") != std::string::npos || !lower.ends_with(".ini") || lower == "desktop.ini")
        return luaL_error(L, "Settings takes an .ini file of the mod's own folder");
    IniFile ini;
    if (g_runtime->settings) {
        ini.LoadText(*g_runtime->settings);
    } else {
        const std::string path = modfolders::ModPath() + name;
        if (!modfolders::Active() || !platform::IsFile(path)) {
            lua_pushnil(L);
            return 1;
        }
        ini.Load(path);
    }
    lua_newtable(L);
    for (const IniFile::Entry& entry : ini.AllEntries()) {
        const std::string section = Lower(std::string(entry.section)), key = Lower(std::string(entry.key));
        if (lua_getfield(L, -1, section.c_str()) == LUA_TNIL) {
            lua_pop(L, 1);
            lua_newtable(L);
            lua_pushvalue(L, -1);
            lua_setfield(L, -3, section.c_str());
        }
        if (lua_getfield(L, -1, key.c_str()) == LUA_TNIL) {
            PushValue(L, entry.value);
            lua_setfield(L, -3, key.c_str());
        } else {
            game::Warning("rules: %s: [%s] %s is there twice; the first counts", name, section, key);
        }
        lua_pop(L, 2);
    }
    lua_newtable(L);
    lua_pushcfunction(L, EmptySection);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
    return 1;
}

Runtime::Runtime() {
    L = luaL_newstate();
    if (!L) game::FatalExit("rules: no memory for the Lua state");
    // An error outside a protected call: only memory running out (every file and hook runs under lua_pcall).
    lua_atpanic(L, [](lua_State* state) -> int { game::FatalExit("rules: Lua: %s", lua_tostring(state, -1)); });
    luasandbox::OpenLibraries(L);
    for (const char* name : kRemovedGlobals) {
        lua_pushnil(L);
        lua_setglobal(L, name);
    }
    lua_register(L, "print", PrintToLog);
#define EI_RULES_GLOBAL(name, params, returns, text) lua_register(L, #name, name);
#include "game/script/script_rules_api.inc"
    luasandbox::ReplacePairsAndLoad(L);
    lua_newuserdata(L, 1);
    luaL_newmetatable(L, kUnitMeta);
    lua_pushcfunction(L, UnitField);
    lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, UnitSet);
    lua_setfield(L, -2, "__newindex");
    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "__metatable");
    lua_setmetatable(L, -2);
    unitValue = luaL_ref(L, LUA_REGISTRYINDEX);
}

// The steps counted from the start, the instructions Lua has toward the next one too: what one call is allowed does
// not hang on the calls before it.
void Runtime::StartSteps() {
    steps = 0;
    lua_sethook(L, CountSteps, LUA_MASKCOUNT, kStep);
}

// A file that does not load, or a hook that is no function, leaves the rules as they are without it.
void Runtime::Add(const std::string& path, std::string_view text) {
    StartSteps();
    loading = true;
    const bool ran = luaL_loadbufferx(L, text.data(), text.size(), ("@" + path).c_str(), "t") == LUA_OK &&
                     lua_pcall(L, 0, 1, 0) == LUA_OK;
    loading = false;
    if (!ran || !lua_istable(L, -1)) {
        if (ran) game::Warning("rules: %s gives no table of hooks; left out", path);
        else game::Warning("rules: %s; the file is left out", ErrorText(L));
        lua_pop(L, 1);
        return;
    }
    File& file = files.emplace_back();
    file.path = path;
    std::string names;
    for (int i = 0; i < kHooks; ++i) {
        file.hooks[i] = LUA_NOREF;
        lua_pushstring(L, kHookNames[i]);
        const int type = lua_rawget(L, -2);   // a metatable's function would run unprotected
        if (type == LUA_TFUNCTION) {
            file.hooks[i] = luaL_ref(L, LUA_REGISTRYINDEX);
            (names += names.empty() ? "" : ", ") += kHookNames[i];
            continue;
        }
        if (type != LUA_TNIL) game::Warning("rules: %s: %s is no function; left out", path, kHookNames[i]);
        lua_pop(L, 1);
    }
    for (const ValueField& value : kValues) {
        lua_pushlstring(L, value.name.data(), value.name.size());
        if (lua_rawget(L, -2) != LUA_TNIL) {
            if (Set(L, value.field)) (names += names.empty() ? "" : ", ") += value.name;
            else game::Warning("rules: %s: %s is of another type; left out", path, value.name);
        }
        lua_pop(L, 1);
    }
    // A misspelt name would be silent.
    for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
        const char* key = lua_type(L, -2) == LUA_TSTRING ? lua_tostring(L, -2) : "(a key that is no name)";
        if (std::ranges::find(kHookNames, std::string_view(key)) == kHookNames.end() &&
            std::ranges::find(kValues, std::string_view(key), &ValueField::name) == kValues.end())
            game::Warning("rules: %s: no hook %s", path, key);
    }
    lua_pop(L, 1);
    if (!names.empty()) ei::Log("rules: %s: %s", path, names);
}

Value Runtime::Ask(Hook hook, const UnitValues* asked, Value value, std::initializer_list<Value> more) {
    unit = asked;
    for (File& file : files) {
        const int index = static_cast<int>(hook);
        if (file.hooks[index] == LUA_NOREF) continue;
        StartSteps();
        lua_rawgeti(L, LUA_REGISTRYINDEX, file.hooks[index]);
        if (asked) lua_rawgeti(L, LUA_REGISTRYINDEX, unitValue);
        Push(L, value);
        for (const Value& argument : more) Push(L, argument);
        const int arguments = (asked ? 2 : 1) + static_cast<int>(more.size());
        const bool ran = lua_pcall(L, arguments, 1, 0) == LUA_OK;
        if (const std::optional<Value> answer = ran ? Answer(L, value) : std::nullopt) {
            value = *answer;
        } else if (!file.told[index]) {
            // The hook is asked again all the same: what a formula gives must not hang on what was asked before.
            file.told[index] = true;
            const char* wanted = std::holds_alternative<bool>(value) ? "neither true nor false" : "no number";
            if (ran) game::Warning("rules: %s: %s gives %s; the value stays", file.path, kHookNames[index], wanted);
            else game::Warning("rules: %s; %s's value stays", ErrorText(L), kHookNames[index]);
        }
        lua_pop(L, 1);
    }
    unit = nullptr;
    return value;
}

template <class T>
T Ask(Hook hook, const UnitValues* unit, T value, std::initializer_list<Value> more = {}) {
    return g_runtime ? std::get<T>(g_runtime->Ask(hook, unit, value, more)) : value;
}

std::string_view TextOf(const builtin_rules::File& file) {
    return {reinterpret_cast<const char*>(file.bytes), file.size};
}

} // namespace

void Load() {
    g_values = {};
    g_runtime = std::make_unique<Runtime>();
    for (const builtin_rules::File& file : builtin_rules::kFiles)
        g_runtime->Add(std::format("assets\\rules\\{}.lua", file.name), TextOf(file));
    // The mod's own file alone: a game without a mod keeps its rules, and the peers of a network game compare the mod.
    const std::string path = modfolders::ModPath() + kFile;
    if (!modfolders::Active() || !platform::IsFile(path)) return;
    std::string text;
    if (platform::ReadWholeFile(path, &text)) g_runtime->Add(path, text);
    else game::Warning("rules: %s cannot be read; the file is left out", path);
}

float ExperienceFactor(const UnitValues& unit, float factor) { return Ask(Hook::ExperienceFactor, &unit, factor); }

float ExperienceShare(float share, float award) { return Ask(Hook::ExperienceShare, nullptr, share, {award}); }

float RunCost(const UnitValues& unit, float cost, float maxMana) { return Ask(Hook::RunCost, &unit, cost, {maxMana}); }

bool RegeneratesMana(const UnitValues& unit, bool regenerates) {
    return Ask(Hook::RegeneratesMana, &unit, regenerates);
}

bool AllowsSpell(bool allowed, std::string_view spell) { return Ask(Hook::AllowsSpell, nullptr, allowed, {spell}); }

bool AreaSpellHits(const UnitValues& unit, bool hits, std::string_view spell) {
    return Ask(Hook::AreaSpellHits, &unit, hits, {spell});
}

bool WandAccepts(bool accepts, std::string_view spell, std::string_view runes) {
    return Ask(Hook::WandAccepts, nullptr, accepts, {spell, runes});
}

float NightLevel(float level, float hours) { return Ask(Hook::NightLevel, nullptr, level, {hours}); }

float WeatherSight(float factor, int weather) {
    return Ask(Hook::WeatherSight, nullptr, factor, {static_cast<float>(weather)});
}

float WeaponDamage(const UnitValues& unit, float damage) { return Ask(Hook::WeaponDamage, &unit, damage); }

float SpellPower(const UnitValues& unit, float power, std::string_view spell) {
    return Ask(Hook::SpellPower, &unit, power, {spell});
}

float LinkFlow(float flow, float mana, float maxMana, float otherMana, float otherMax, float power) {
    return Ask(Hook::LinkFlow, nullptr, flow, {mana, maxMana, otherMana, otherMax, power});
}

float LosesTrack(float gain, int side, int level, float distance, int difficulty) {
    return Ask(Hook::LosesTrack, nullptr, gain,
               {static_cast<float>(side), static_cast<float>(level), distance, static_cast<float>(difficulty)});
}

std::string_view BuiltinFile(std::string_view name) {
    for (const builtin_rules::File& file : builtin_rules::kFiles)
        if (file.name == name) return TextOf(file);
    return {};
}

void LoadTexts(const std::vector<std::pair<std::string, std::string>>& texts, std::string_view settings) {
    g_values = {};
    g_runtime = std::make_unique<Runtime>();
    g_runtime->settings = settings;
    for (const auto& [path, text] : texts) g_runtime->Add(path, text);
}

} // namespace rules
