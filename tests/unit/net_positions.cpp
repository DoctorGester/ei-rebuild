// A position packed into a delta field and read back (src/game/net/net_delta.h): on the game's maps, and on one larger
// than they are. ei_unit_check (unit_check.cpp) and the POSIX port check run it.
#include "../../src/engine/core/core_streams.h"
#include "../../src/game/net/net_delta.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace {

// The position as it goes over the wire, and as read back.
struct Wire {
    std::uint16_t words[3] = {};
    Vector3 read;
    std::uint16_t pathWords[2] = {};
    Vector2 pathRead;   // a path's, in half cells
};

Wire Sent(const Vector3& position, float mapSide) {
    DeltaField server, client;
    DeltaWriter writer(server, DeltaWrite::Changes, PositionStretchOn(mapSide));
    writer.WritePosition(position);
    writer.WritePosition2D({position.x * 2.0f, position.y * 2.0f});
    writer.End();
    Wire wire;
    const std::uint8_t* bytes = server.snapshot[1].data.data();
    std::copy_n(bytes, sizeof wire.words, reinterpret_cast<std::uint8_t*>(wire.words));
    std::copy_n(bytes + sizeof wire.words, sizeof wire.pathWords, reinterpret_cast<std::uint8_t*>(wire.pathWords));
    MemoryStream sent;
    sent.Write(server.out[1].data.data(), server.out[1].Size());
    sent.Seek(0);
    DeltaReader reader(client, 1, &sent, PositionStretchOn(mapSide));
    wire.read = reader.ReadPosition();
    wire.pathRead = reader.ReadPosition2D();
    reader.End();
    return wire;
}

bool Near(const Wire& wire, const Vector3& b, float step) {
    const Vector3& a = wire.read;
    const Vector2 path = wire.pathRead;
    return std::fabs(a.x - b.x) <= step && std::fabs(a.y - b.y) <= step && std::fabs(a.z - b.z) <= 0.002f &&
           std::fabs(path.x - 2.0f * b.x) <= 2.0f * step && std::fabs(path.y - 2.0f * b.y) <= 2.0f * step;
}

} // namespace

int RunNetPositionChecks() {
    int failures = 0;
    const auto expect = [&failures](const char* what, bool got) {
        if (got) return;
        ++failures;
        std::printf("ei_unit_check: net positions: %s\n", what);
    };
    const Vector3 inside{511.5f, -15.0f, 12.25f};
    const Wire game = Sent(inside, 512.0f);
    expect("the game's largest map keeps the original's numbers",
           game.words[0] == 63547 && game.words[1] == 120 && game.words[2] == 15104 && game.pathWords[0] == 63547 &&
               game.pathWords[1] == 120);
    expect("a position on it", Near(game, inside, 0.005f));
    for (const float side : {544.0f, 576.0f, 1024.0f, 1088.0f, 3200.0f})
        for (const Vector3& position : {inside, Vector3{side, side - 470.25f, 12.25f}})
            expect("a position anywhere on a larger map", Near(Sent(position, side), position, side / 65535.0f));
    std::printf("ei_unit_check: net positions: %d failed\n", failures);
    return failures;
}
