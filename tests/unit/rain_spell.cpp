// The kinds of rain (src/game/effects/rain_spell.h): how often each is picked and how long it lasts at least, its level
// in bounds and without jumps, the weather message's bits. ei_unit_check (unit_check.cpp) and ei_port_check run it.
#include "../../src/game/effects/rain_spell.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>

namespace {

int failures = 0;

void Expect(const char* what, bool holds) {
    if (holds) return;
    ++failures;
    std::printf("ei_unit_check: rain: %s\n", what);
}

} // namespace

int RunRainSpellChecks() {
    using weather::RainKind;
    failures = 0;
    int picked[4] = {};
    bool lasts = true;
    std::uint32_t word = 12345;
    for (int i = 0; i < 100000; ++i) {
        word = word * 1664525u + 1013904223u;
        const weather::RainSpell spell = weather::PickRain(word >> 5);
        ++picked[static_cast<int>(spell.kind)];
        const bool downpour = spell.kind == RainKind::Downpour;
        lasts = lasts && spell.checks >= (downpour ? 34 : 10) && spell.checks <= (downpour ? 67 : 10);
    }
    Expect("the shares are 40, 50 and 10 of a hundred", picked[0] == 0 && std::abs(picked[1] - 40000) < 1500 &&
                                                            std::abs(picked[2] - 50000) < 1500 && std::abs(picked[3] - 10000) < 1000);
    Expect("the least lengths", lasts);
    for (const RainKind kind : {RainKind::Steady, RainKind::Light, RainKind::Normal, RainKind::Downpour}) {
        float least = 1.0f, most = 0.0f, step = 0.0f;
        for (int tick = 0; tick < 20000; ++tick) {
            const float level = weather::RainLevel(kind, static_cast<float>(tick));
            least = std::fmin(least, level);
            most = std::fmax(most, level);
            step = std::fmax(step, std::fabs(weather::RainLevel(kind, static_cast<float>(tick + 1)) - level));
        }
        Expect("a level in bounds that never jumps", least > 0.05f && most <= 1.0f && step < 0.01f);
        for (const int fade : {0, 20}) {
            const std::uint16_t sent = weather::PackRain(fade, kind);
            const weather::PackedRain back = weather::UnpackRain(sent);
            Expect("the message both ways", back.fade == fade && back.kind == kind);
            Expect("a fade the original's players can take", sent >= fade && sent <= fade + 3);
        }
    }
    Expect("a steady weather's fade is as it is", weather::PackRain(40, RainKind::Steady) == 40 && weather::UnpackRain(40).fade == 40);
    return failures;
}
