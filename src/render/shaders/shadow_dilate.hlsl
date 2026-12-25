// The nearest and farthest depth of the cells within `cellsAround` cells around each (render_shadows.cpp: enough for the
// receivers' search and filter), with the cell's own nearest and the ground's nearest (shadow_reduce.hlsl).
#include "fullscreen.hlsli"
#ifdef EI_FRAGMENT
struct ShadowDilateParams {
    int cellsAround;       // the wide map's
    int lastCell;          // of a map, a side
    int nearCellsAround;   // the near map's
    int farCellsAround;    // the far map's
};
ConstantBuffer<ShadowDilateParams> params : FS_BLOCK(0);
Texture2D<float4> cells : FS_TEXTURE(0);
SamplerState point_smp : FS_SAMPLER(0);
float4 ps_main(float4 pos : SV_Position) : SV_Target0 {
    int2 c = int2(pos.xy);
    int last = params.lastCell;
    int which = c.y / (last + 1);   // the map: the wide one's cells, below them the near one's, then the far one's
    int top = which * (last + 1);
    int around = which == 0 ? params.cellsAround : which == 1 ? params.nearCellsAround : params.farCellsAround;
    float lo = 1.0, hi = 0.0;
    for (int j = -around; j <= around; ++j) {
        for (int i = -around; i <= around; ++i) {
            float4 r = cells.Load(int3(clamp(c + int2(i, j), int2(0, top), int2(last, top + last)), 0));
            lo = min(lo, r.x);
            hi = max(hi, r.y);
        }
    }
    float4 own = cells.Load(int3(c, 0));
    return float4(lo, hi, own.x, own.w);
}
#endif
