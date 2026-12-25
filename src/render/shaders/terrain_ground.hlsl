// The landscape's ground (render_terrain.cpp: the zone's ground mesh), lit here (scene_lighting.hlsli): the vertices
// carry the normal, the material colour (colour word) and how readily rain pools there (its alpha: `pool`, the
// puddles'), the root of the light lost under the water (`loss`, negative above it; `rest.x`; the pixels square it) and
// the vertex's node in the zone's ground grid (`rest.w`), where the normal and the ground's own occlusion of the ambient
// light are read per pixel; the screen's (ambient_occlusion.hlsli) darkens more. `depth` (`rest.y`) is the depth of a swamp over the ground (-1
// where there is none near), for the swamps' muddy rim, and `otherWater` (`rest.z`) 1 where it lies under water that is
// not a swamp. The weather (wet ground, puddles, snow, the rain's rings) and the ground's tiles' animation (terrain_common.hlsli)
// are here; the water is terrain_water.hlsl.
#define SHADOW_BLOCK_SLOT 1
#define SHADOW_MAP_SLOT 1
#define SHADOW_RANGE_SLOT 2
#define SCENE_BLOCK_SLOT 2
#define POINT_BLOCK_SLOT 3
#define POINT_MAP_SLOT 3
#define CLOUD_MAP_SLOT 4
#define OCCLUSION_MAP_SLOT 5
#define OCCLUSION_DEPTH_SLOT 6
#define ROOF_MAP_SLOT 7
#define SKY_IMAGE_SLOT 8   // the puddles reflect the sky
#define GROUND_GRID_SLOT 9
#define POINT_LIGHTS_SLOT 10   // the storage buffers after the textures
#define POINT_GRID_SLOT 11
#include "terrain_common.hlsli"

struct VsOut {
    [[vk::location(0)]] float3 col : TEXCOORD0;
    [[vk::location(1)]] float fog : TEXCOORD1;         // the edge fade and the distance fog's factor
    [[vk::location(2)]] float2 uv : TEXCOORD2;
    [[vk::location(3)]] float4 shadow : TEXCOORD3;
    [[vk::location(4)]] float3 world : TEXCOORD4;
    [[vk::location(5)]] float2 node : TEXCOORD5;       // in the ground grid
    [[vk::location(6)]] float loss : TEXCOORD6;
    [[vk::location(7)]] float depth : TEXCOORD7;
    [[vk::location(8)]] float otherWater : TEXCOORD8;
    [[vk::location(9)]] nointerpolation float layer : TEXCOORD9;   // the page's in the texture array
    [[vk::location(10)]] float pool : TEXCOORD10;
    float4 pos : SV_Position;
};

#ifdef EI_VERTEX
struct TerrainGroundVsParams {
    TERRAIN_VS_MEMBERS
};
ConstantBuffer<TerrainGroundVsParams> vs : VS_BLOCK(0);
#endif
#ifdef EI_FRAGMENT
struct TerrainGroundFsParams {
    TERRAIN_FS_MEMBERS
    int levels;            // the harness's level map (render::TerrainLevels): the page textures' grey per level
    // The surfaces' weather (render_weather.cpp): the wetness, the puddles and the snow.
    float wet;
    float puddles;
    float snow;
    int occlusionOn;       // ambient_occlusion's arguments
    int occlusionView;     // the harness's occlusion view (SetOcclusion's View)
    float occlusionDepthOffset;
    float occlusionDepthScale;
    float2 occlusionScale;
    float2 occlusionTexel;
};
ConstantBuffer<TerrainGroundFsParams> fs : FS_BLOCK(0);
#endif
#include "terrain_stages.hlsli"

#ifdef EI_VERTEX
VsOut vs_main(VsIn i) {
    VsOut o;
    o.pos = clip_position(i.pos);
    o.col = i.col.zyx;                  // D3DCOLOR bytes are B, G, R, A
    o.pool = i.col.w;
    o.fog = fog_factor(i.spec.w, i.pos.xy, o.pos.w);
    o.uv = tile_uv(i);
    o.layer = i.uv.z;
    o.shadow = shadow_coord(i.pos, i.normal);
    o.world = i.pos;
    float row = floor(i.rest.w / 4096.0);   // render_terrain.cpp's GridPlace
    o.node = float2(i.rest.w - row * 4096.0, row);
    o.loss = i.rest.x;
    o.depth = i.rest.y;
    o.otherWater = i.rest.z;
    return o;
}
#endif

#ifdef EI_FRAGMENT
#include "ambient_occlusion.hlsli"
// The zone's ground grid (render_terrain.cpp, Zone::grid): the normal and the ground's own occlusion.
Texture2D<float4> ground_grid : FS_TEXTURE(GROUND_GRID_SLOT);
SamplerState ground_grid_smp : FS_SAMPLER(GROUND_GRID_SLOT);
// The grid at `node` by the cubic B-spline of the 4 x 4 nodes around it, in four bilinear reads: across a cliff one
// cell high a bilinear value turns sharply at every node, and the turns show as a row of pickets.
float4 ground_at(float2 node) {
    float2 size;
    ground_grid.GetDimensions(size.x, size.y);
    float2 base = floor(node), f = node - base;
    float2 g = 1.0 - f;
    float2 w0 = g * g * g / 6.0, w3 = f * f * f / 6.0;
    float2 w1 = 2.0 / 3.0 - f * f * (1.0 - 0.5 * f);
    float2 low = w0 + w1, high = 1.0 - low;
    float2 a = (base - 0.5 + w1 / low) / size, b = (base + 1.5 + w3 / high) / size;
    float4 left = lerp(ground_grid.SampleLevel(ground_grid_smp, float2(a.x, b.y), 0.0),
                       ground_grid.SampleLevel(ground_grid_smp, a, 0.0), low.y);
    float4 right = lerp(ground_grid.SampleLevel(ground_grid_smp, b, 0.0),
                        ground_grid.SampleLevel(ground_grid_smp, float2(b.x, a.y), 0.0), low.y);
    return lerp(right, left, low.x);
}
static const float kSnowScale = 1.0 / 11.0;     // the snow's edge pattern's repeats per landscape unit
static const float kWetDark = 0.6;              // wet ground's albedo, of the dry
static const float kPuddleDark = 0.7;           // a puddle's ground under the water, of the wet
static const float kSkyGain = 2.5;              // the sky's light over what its image holds (clipped at white)
static const float3 kSnow = float3(0.90, 0.92, 0.96);
// Fallen snow lies in patches (two layers of the cloud map, 1/9 and 1/3.1 repeats a unit) and on dark ground only: a
// texture this pale (its darkest channel, none to all of it) is snow already and keeps its own look.
static const float kPatchScaleA = 1.0 / 9.0;
static const float kPatchScaleB = 1.0 / 3.1;
static const float2 kPatchEdge = float2(0.30, 0.62);
static const float2 kPale = float2(0.30, 0.55);
static const float kGroundOcclusion = 0.5;      // the share of the ambient occlusion the ground takes: all of it drew dark folds on snow

// The puddles: where the rain pools (the vertices' `pool`, render_terrain.cpp's WorkOutGround: flat and low ground of
// earth, grass, fields, roads, swamps) moved up or down by a pattern, two layers of the cloud map (the large patches
// at 1/61 a unit, their shapes at 1/17, turned), against a level falling with the puddles' share. The water from the
// level up over kPuddleEdge, the ground soaked (as wet as in full rain) over kSoakBand under it.
static const float kPuddleScaleA = 1.0 / 61.0;
static const float kPuddleScaleB = 1.0 / 17.0;
static const float kPuddleSpread = 0.9;         // the pattern's reach, -0.5 .. 0.5 of it
static const float kPuddleEdge = 0.05;
static const float kSoakBand = 0.18;
static const float kPuddleFirst = 1.45;         // the level as the puddles begin (none reach it)
static const float kPuddleFull = 0.72;          // the level at the puddles' full share
static const float kPuddleFlat[2] = {0.93, 0.985};   // the pixel's n.z from none to all of the pool

// The rise per landscape unit of ground with the normal `n` (unit length).
float ground_slope(float3 n) {
    return length(n.xy) / max(n.z, 0.05);
}

static const float kMudRim = 0.6;                      // the swamps' muddy rim on the ground, landscape units
static const float kMudUnder = 0.3;                    // ... and under the swamp, where it fades out
static const float kMudOther = 0.25;                   // the otherWater over which it fades out
static const float3 kMud = float3(0.85, 0.8, 0.5);     // its tint, of the ground's luminance
static const float kMudShare = 0.45;                   // how much of the ground's colour turns to mud
static const float kMudWet = 0.5;                      // how wet it is

// The weather at a ground pixel: how wet (0 .. 1), how much of a puddle and how much snow; and how much of a swamp's
// muddy rim (wet whatever the weather). `open`: how much of it lies under the sky (roof_open), the rest stays dry.
struct GroundWeather {
    float wet, puddle, snow, mud;
};
GroundWeather ground_weather(VsOut i, float3 texel, float3 n, float open) {
    GroundWeather g = (GroundWeather)0;
    float dry = 1.0 - saturate(i.loss * 50.0);   // under the water: none
    if (fs.snow > 0.0) {
        // Snow settles on the flattest ground first, then on steeper; a little sooner higher up. A dusting: at most
        // 0.62 .. 0.87 of the ground (by the noise), so the texture shows through, with a soft edge.
        float noise = cloud_map.Sample(cloud_smp, i.world.xy * kSnowScale);
        float up = n.z + (noise - 0.5) * 0.3 + 0.1 * saturate(i.world.z / 30.0);
        float edge = lerp(1.15, 0.55, fs.snow);
        g.snow = smoothstep(edge - 0.15, edge + 0.15, up) * (0.62 + 0.25 * noise) * dry * open;
        float patches = 0.6 * cloud_map.Sample(cloud_smp, i.world.xy * kPatchScaleA) +
                        0.4 * cloud_map.Sample(cloud_smp, i.world.xy * kPatchScaleB);
        g.snow *= smoothstep(kPatchEdge.x, kPatchEdge.y, patches) *
                  (1.0 - smoothstep(kPale.x, kPale.y, min(texel.r, min(texel.g, texel.b))));
    }
    float exposed = dry * (1.0 - g.snow) * open;
    g.wet = fs.wet * exposed;
    if (fs.puddles > 0.0 && i.pool > 0.0) {
        float2 p = i.world.xy;
        float2 turned = float2(0.8 * p.x - 0.6 * p.y, 0.6 * p.x + 0.8 * p.y);
        float shape = 0.7 * cloud_map.Sample(cloud_smp, p * kPuddleScaleA) +
                      0.3 * cloud_map.Sample(cloud_smp, turned * kPuddleScaleB);
        float field = i.pool * smoothstep(kPuddleFlat[0], kPuddleFlat[1], n.z) + (shape - 0.5) * kPuddleSpread;
        float level = lerp(kPuddleFirst, kPuddleFull, fs.puddles);
        g.puddle = smoothstep(level, level + kPuddleEdge, field) * exposed;
        g.wet = max(g.wet, smoothstep(level - kSoakBand, level, field) * exposed);
    }
    if (i.depth > -0.99) {
        // Where a swamp meets other water both under it, the depth runs to the other's -1 and crosses 0 under the
        // water: no rim there, gone within a quarter of the way to ground under the other water.
        float shore = shore_distance(i.depth, ground_slope(n));
        g.mud = (1.0 - smoothstep(0.0, kMudRim, -shore)) * (1.0 - smoothstep(0.0, kMudUnder, shore)) *
                (1.0 - smoothstep(0.0, kMudOther, i.otherWater));
        g.wet = max(g.wet, g.mud * kMudWet * (1.0 - g.snow));
    }
    return g;
}

// The ground's colour `albedo` under the weather; the snow keeps some of the texture's light and dark.
float3 weathered(float3 albedo, GroundWeather g) {
    float shade = lerp(0.72, 1.08, saturate(dot(albedo, float3(0.3, 0.59, 0.11)) * 2.0));
    float3 mud = dot(albedo, float3(0.3, 0.59, 0.11)) * kMud;
    albedo = lerp(albedo, mud, g.mud * kMudShare);
    return lerp(albedo, kSnow * shade, g.snow) * lerp(1.0, kWetDark, g.wet) * lerp(1.0, kPuddleDark, g.puddle);
}

// The lit ground `c` with the wet ground's sheen of the sun, and in a puddle the sky and the sun reflected by its
// rippled water and the drops' rings and splashes (rain_dimples). The water is clear and shallow: seen from above it
// reflects little (Schlick's term, times kSkyGain: the sky is far brighter than the ground its image is drawn
// beside), so the ground under it shows; the sky it reflects is the open sky's share of it, `open` (the ambient
// occlusion: little among rocks, in a hollow under a slope).
float3 wet_ground(float3 c, VsOut i, float3 n, GroundWeather g, float hidden, float4 rings, float open) {
    if (g.wet <= 0.0) return c;
    float3 toEye = scene.camera - i.world;
    float3 v = toEye * rsqrt(max(dot(toEye, toEye), 1e-12));
    float3 toSun = -scene.sun;
    float3 h = normalize(toSun + v);
    float3 sun = scene.sunColour * saturate(toSun.z * 4.0) * (1.0 - hidden);
    c += sun * pow(saturate(dot(n, h)), 40.0) * 0.12 * g.wet;
    if (g.puddle <= 0.0) return saturate(c);
    float3 pn = normalize(float3(-rings.xy, 1.0));
    float fresnel = 0.02 + 0.98 * pow(1.0 - saturate(dot(pn, v)), 5.0);
    float3 sky = reflected_sky(i.world, upwards(reflect(-v, pn))) * open;
    c = lerp(c, sky, saturate(fresnel * kSkyGain) * g.puddle);
    c += sun * pow(saturate(dot(pn, h)), 300.0) * 0.6 * g.puddle;
    c = lerp(c, rain_dimples(c, sky, rings), g.puddle);
    return saturate(c);
}

float4 Shade(VsOut i) {
    float3 dsx = ddx(i.shadow.xyz), dsy = ddy(i.shadow.xyz);
    float4 t = tex.Sample(smp, float3(i.uv, i.layer));
    if (fs.levels != 0) return float4(t.r, 90.0 / 255.0, 165.0 / 255.0, 1.0);
    // How much of the sun the map and the clouds hide.
    float hidden = shadow_amount(i.shadow.xyz, dsx, dsy, i.pos.xy, 2.0);
    hidden = with_clouds(hidden, i.shadow.xy);
    if (shadow.shadowView != 0) return float4((1.0 - hidden).xxx, 1.0);   // the harness's shadowview
    float4 ground = ground_at(i.node);
    float3 n = surface_normal(ground.xyz * 2.0 - 1.0);
    float footprint = length(fwidth(i.world.xy));
    float open = fs.wet > 0.0 || fs.snow > 0.0 || fs.rain > 0.0 ? roof_open(i.shadow.xyz, n) : 1.0;
    i.loss = max(i.loss, 0.0);
    i.loss *= i.loss;
    float occlusion = ground.w * ambient_occlusion(i.pos.xy, i.pos.z, fs.occlusionOn, fs.occlusionDepthOffset,
                                                   fs.occlusionDepthScale, fs.occlusionScale, fs.occlusionTexel);
    if (fs.occlusionView != 0) return float4(occlusion.xxx, 1.0);   // the harness's occlusion view
    occlusion = lerp(1.0, occlusion, kGroundOcclusion);
    float3 spec;
    float3 lit = ground_light(i.world, n, i.col, 0.0, i.loss, hidden, points.count > 0, pixel_turn(i.pos.xy),
                              occlusion, spec);
    lit *= occlusion_direct(occlusion);
    GroundWeather g = ground_weather(i, t.rgb, n, open);
    float4 rings = 0.0;
    if (g.puddle > 0.0) rings = rain_rings(i.world.xy, fs.rain, footprint);
    float3 c = wet_ground(saturate(weathered(t.rgb, g) * lit + spec), i, n, g, hidden, rings, occlusion);
    if (fs.fogOn != 0) c = lerp(fs.fog, c, i.fog);
    return float4(c, t.a);
}

DepthCopyOut ps_main(VsOut i) { return WithDepthCopy(Shade(i), i.pos.z); }
#endif
