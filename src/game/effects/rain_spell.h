#pragma once

// The rains of a zone whose climate brings rain (WorldServer::RollWeather): each is light, normal or, seldom, a downpour
// that lasts for minutes. The server picks a rain's kind as it starts and sends it with the weather; the client's rain
// layer builds it up, lets it swell and slacken and fades it out (RainSnow). A rain a script or the menu asks for is
// steady: whole at once, for the fade it was given. docs/notes/world.md, "The rains".

#include <cstdint>

namespace weather {

enum class RainKind : std::uint8_t { Steady = 0, Light = 1, Normal = 2, Downpour = 3 };

struct RainSpell {
    RainKind kind = RainKind::Normal;
    int checks = 0;   // the weather checks (64 ticks each) it lasts at least
};
// The most `checks` a rain has.
inline constexpr int kMostRainChecks = 67;
// The rain that a starting roll's `word` (any random word) picks.
RainSpell PickRain(std::uint32_t word);

// How much of the whole rain falls at world time `tick` (ticks) in a rain of `kind` that is up: 0 .. 1.
float RainLevel(RainKind kind, float tick);
// The ticks such a rain takes to build up and to fade out.
float RainRise(RainKind kind);
float RainFall(RainKind kind);
// How wet it makes the ground, and how far its puddles fill, against a steady rain: 0 .. 1.
float RainWetness(RainKind kind);

// The rain's kind within the weather message's fade (ticks), so that the original's players in a network game still read
// it as a fade: a rain of a kind fades over 20 ticks and its kind's number (21 light, 22 normal, 23 downpour), or, there
// at once, over the number alone. A steady rain's fade is as it is.
std::uint16_t PackRain(int fade, RainKind kind);
struct PackedRain {
    int fade = 0;
    RainKind kind = RainKind::Steady;
};
PackedRain UnpackRain(std::uint16_t bits);

} // namespace weather
