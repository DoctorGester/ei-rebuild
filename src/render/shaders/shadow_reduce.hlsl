// The shadow map's depth range per cell (render_shadows.cpp; receivers.hlsli's `shadow_range`), two passes after the
// casters: this one, then shadow_dilate.hlsl. Here the nearest and farthest texel of each kRangeCell x kRangeCell
// cell of the map (a gather: four texels a fetch), and the nearest of the ground's map's texels over the cell
// (`w`). The constants are render_shadows.cpp's (its static_assert).
#include "fullscreen.hlsli"
#ifdef EI_FRAGMENT
Texture2D<float> map : FS_TEXTURE(0);
SamplerState point_smp : FS_SAMPLER(0);
Texture2D<float> ground : FS_TEXTURE(1);
SamplerState ground_smp : FS_SAMPLER(1);
static const int kCell = 16;           // kRangeCell
static const float2 kTexels = float2(4096.0, 12288.0);   // kMapSize, three maps one above the other
static const int kGroundCell = 4;          // kGroundSize / kRangeSize
static const float2 kGroundTexels = float2(1024.0, 2048.0);   // kGroundSize, the wide map's above the far one's
float4 ps_main(float4 pos : SV_Position) : SV_Target0 {
    float2 base = floor(pos.xy) * kCell;
    float lo = 1.0, hi = 0.0;
    for (int j = 0; j < kCell / 2; ++j) {
        for (int i = 0; i < kCell / 2; ++i) {
            float4 g = map.GatherRed(point_smp, (base + float2(i * 2 + 1, j * 2 + 1)) / kTexels);
            lo = min(lo, min(min(g.x, g.y), min(g.z, g.w)));
            hi = max(hi, max(max(g.x, g.y), max(g.z, g.w)));
        }
    }
    // The ground's texels over the cell, kGroundCell a side (two by two a gather).
    float nearest = 1.0;
    float2 cell = floor(pos.xy);
    int which = int(cell.y) / int(kTexels.x / kCell);   // the map: wide, near, far
    if (which == 1) return float4(lo, hi, 0.0, 1.0);   // the near one: the ground is read from the wide one
    if (which == 2) cell.y -= kTexels.x / kCell;
    for (int gj = 0; gj < kGroundCell / 2; ++gj) {
        for (int gi = 0; gi < kGroundCell / 2; ++gi) {
            float4 g = ground.GatherRed(ground_smp, (cell * kGroundCell + float2(gi * 2 + 1, gj * 2 + 1)) / kGroundTexels);
            nearest = min(nearest, min(min(g.x, g.y), min(g.z, g.w)));
        }
    }
    return float4(lo, hi, 0.0, nearest);
}
#endif
