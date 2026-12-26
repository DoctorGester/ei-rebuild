// The kinds of rain. See rain_spell.h.
#include "game/effects/rain_spell.h"

#include "lib/maths.h"

#include <algorithm>

namespace weather {

namespace {

// Of a hundred rains, those that are light and those that are normal; the rest are downpours.
constexpr std::uint32_t kLightShare = 40, kNormalShare = 50;
// The checks a rain lasts at least (a check is about 3.6 s): half a minute, a downpour 2 to 4 minutes. After them each
// check ends it with 1 in 31, two minutes more on average.
constexpr int kLeastChecks = 10;
constexpr int kDownpourChecks = 34, kDownpourMoreChecks = kMostRainChecks - kDownpourChecks + 1;

// A kind's rain: its middle level and how far it goes to either side, its rise and its fall in ticks (18 a second), its
// wetness.
struct Shape {
    float level = 1.0f, swing = 0.0f;
    float rise = 0.0f, fall = 0.0f;
    float wetness = 1.0f;
};
constexpr Shape kShapes[] = {
    {1.0f, 0.0f, 0.0f, 0.0f, 1.0f},          // steady
    {0.22f, 0.12f, 180.0f, 180.0f, 0.5f},    // light: 10 s
    {0.5f, 0.2f, 270.0f, 270.0f, 0.85f},     // normal: 15 s
    {0.92f, 0.08f, 720.0f, 450.0f, 1.0f},    // downpour: 40 s and 25 s
};
const Shape& ShapeOf(RainKind kind) { return kShapes[static_cast<int>(kind)]; }

// The swell: two waves of about 30 and 12 seconds, together -1 .. 1.
constexpr float kLongWave = 2.0f * 3.14159265f / 541.0f, kShortWave = 2.0f * 3.14159265f / 223.0f;
constexpr float kLongShare = 0.65f;

// The fade a roll's change of the weather is sent with; the kinds' fades follow it.
constexpr int kRollFade = 20;
constexpr int kMostFade = 0xFFFF;

// The kind whose number `number` is, steady when it is none's.
RainKind KindOf(int number) {
    return number >= 1 && number <= static_cast<int>(RainKind::Downpour) ? static_cast<RainKind>(number) : RainKind::Steady;
}

} // namespace

RainSpell PickRain(std::uint32_t word) {
    const std::uint32_t share = word % 100, more = word / 100;
    if (share < kLightShare) return {RainKind::Light, kLeastChecks};
    if (share < kLightShare + kNormalShare) return {RainKind::Normal, kLeastChecks};
    return {RainKind::Downpour, kDownpourChecks + static_cast<int>(more % kDownpourMoreChecks)};
}

float RainLevel(RainKind kind, float tick) {
    const float swell = kLongShare * lib::Cos(tick * kLongWave) + (1.0f - kLongShare) * lib::Cos(tick * kShortWave);
    return std::clamp(ShapeOf(kind).level + ShapeOf(kind).swing * swell, 0.0f, 1.0f);
}

float RainRise(RainKind kind) { return ShapeOf(kind).rise; }
float RainFall(RainKind kind) { return ShapeOf(kind).fall; }
float RainWetness(RainKind kind) { return ShapeOf(kind).wetness; }

std::uint16_t PackRain(int fade, RainKind kind) {
    if (kind != RainKind::Steady) return static_cast<std::uint16_t>((fade == 0 ? 0 : kRollFade) + static_cast<int>(kind));
    return static_cast<std::uint16_t>(std::clamp(fade, 0, kMostFade));
}

PackedRain UnpackRain(std::uint16_t bits) {
    if (const RainKind kind = KindOf(bits); kind != RainKind::Steady) return {0, kind};
    if (const RainKind kind = KindOf(bits - kRollFade); kind != RainKind::Steady) return {kRollFade, kind};
    return {bits, RainKind::Steady};
}

} // namespace weather
