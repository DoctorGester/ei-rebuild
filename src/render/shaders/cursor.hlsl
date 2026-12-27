// The game's cursor drawn into the present ([game] SoftwareCursor; render_cursor.cpp): its picture, already at the
// window's scale and through the gamma ramp, a texel a pixel over what the window shows.
#include "rect_vs.hlsli"
#ifdef EI_FRAGMENT
struct CursorParams {
    float2 at;   // the picture's left, top (target pixels)
};
ConstantBuffer<CursorParams> params : FS_BLOCK(0);
Texture2D<float4> tex0 : FS_TEXTURE(0);
SamplerState smp : FS_SAMPLER(0);
float4 ps_main(float4 pos : SV_Position) : SV_Target0 { return tex0.Load(int3(int2(pos.xy - params.at), 0)); }
#endif
