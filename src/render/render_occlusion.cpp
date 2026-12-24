// The screen's ambient occlusion: the world's depth at half the frame's size, the occlusion found in it and blurred,
// which the ground and the meshes lit on the GPU take off their ambient light. See docs/notes/renderer.md, "The
// renderer's source files".
#include "../platform/log.h"
#include "render.h"
#include "render_internal.h"

#include <algorithm>
#include <cmath>

namespace render {

// The radius the occlusion is looked for in (world units: about a unit's height and a half), the most it darkens
// (horizons all round at the surface's normal: 1 - kStrength), the rise above a surface's plane that hides nothing
// (its facets' creases), and the widest radius in texels (a surface just before the camera).
constexpr float kRadius = 1.5f;
constexpr float kStrength = 1.0f;
constexpr float kAngleBias = 0.1f;
constexpr float kWidestTexels = 40.0f;
// The blur leaves out a texel whose depth lies 1 / kBlurSharpness of the distance nearer or further: another surface.
constexpr float kBlurSharpness = 8.0f;

static OcclusionMode g_mode = OcclusionMode::On;
static OcclusionInfo g_info, g_lastInfo;

// The half-size depth, the models' alone (what the ground looks for) and the occlusion (raw, across, then blurred down into `g_occlusion` again).
static int g_width = 0, g_height = 0;
static gpu::Texture g_depth, g_meshDepth, g_occlusion, g_across;
static gpu::Pipeline g_findPipeline, g_blurPipeline, g_terrainPipeline;
static bool g_pipelinesTried = false;
static CasterDraws g_depthDraws("ei-occlusion-depth");

// What the receivers take this frame.
static OcclusionReceiver g_receiver;

static gpu::PipelineDesc FullScreenDesc(int program) {
    gpu::PipelineDesc p;
    p.program = program;
    p.colour = gpu::Format::R8;
    return p;
}

static bool MakePipelines() {
    if (!g_pipelinesTried) {
        g_pipelinesTried = true;
        g_findPipeline = gpu::MakePipeline(FullScreenDesc(gpu_shaders::occlusion::kIndex), "ei-occlusion");
        g_blurPipeline = gpu::MakePipeline(FullScreenDesc(gpu_shaders::occlusion_blur::kIndex), "ei-occlusion-blur");
        g_terrainPipeline = gpu::MakePipeline(TerrainDepthDesc(), "ei-occlusion-terrain");
        if (!g_findPipeline || !g_blurPipeline || !g_terrainPipeline)
            ei::Log("render: the ambient occlusion's pipelines could not be created (see the gpu messages above)");
    }
    return g_findPipeline && g_blurPipeline && g_terrainPipeline;
}

// The textures of a `width` x `height` frame's half size; false when they cannot be made.
static bool EnsureTextures(int width, int height) {
    const int w = (width + 1) / 2, h = (height + 1) / 2;
    if (w == g_width && h == g_height && g_depth && g_meshDepth && g_occlusion && g_across) return true;
    for (gpu::Texture* t : {&g_depth, &g_meshDepth, &g_occlusion, &g_across}) gpu::Release(*t);
    g_width = g_height = 0;
    g_depth = gpu::MakeTexture({w, h, 1, 1, kDepthFormat, gpu::TextureUse::DepthTarget | gpu::TextureUse::Sampled, "ei-occlusion-depth"});
    g_meshDepth = gpu::MakeTexture({w, h, 1, 1, kDepthFormat, gpu::TextureUse::DepthTarget | gpu::TextureUse::Sampled, "ei-occlusion-meshes"});
    g_occlusion = gpu::MakeTexture({w, h, 1, 1, gpu::Format::R8, gpu::TextureUse::ColourTarget | gpu::TextureUse::Sampled, "ei-occlusion"});
    g_across = gpu::MakeTexture({w, h, 1, 1, gpu::Format::R8, gpu::TextureUse::ColourTarget | gpu::TextureUse::Sampled, "ei-occlusion-across"});
    if (!g_depth || !g_meshDepth || !g_occlusion || !g_across) {
        ei::Log("render: the ambient occlusion's %dx%d textures could not be made", w, h);
        return false;
    }
    g_width = w;
    g_height = h;
    return true;
}

// A camera's clip depth z at the clip w is A + B / w (a perspective: its depth row is A times its w row plus B
// times (0, 0, 0, 1)); `out` gets A and B.
void DepthMap(const Matrix4& clip, float out[2]) {
    const float* m = clip.m;
    const Vector3 depth{m[8], m[9], m[10]}, w{m[12], m[13], m[14]};
    const float ww = LengthSquared(w);
    const float a = ww > 0.0f ? Dot(depth, w) / ww : 0.0f;
    out[0] = a;
    out[1] = m[11] - a * m[15];
}

// A full-screen pass of `pipeline` into `target` reading `textures`.
static void FullScreenPass(gpu::Pipeline pipeline, const gpu::Texture& target,
                           std::span<const gpu::TextureBinding> textures, const void* params, std::uint32_t bytes,
                           const char* label) {
    gpu::PassDesc pass;
    pass.colour.texture = target;
    pass.colour.load = gpu::Load::DontCare;
    pass.label = label;
    if (!gpu::BeginPass(pass)) Fatal("Can't draw the frame: the ambient occlusion's pass could not begin (%s).", gpu::Error());
    ++g_stats.counts[FrameStats::Count::Passes];
    gpu::ApplyPipeline(pipeline);
    gpu::BindTextures(gpu::Stage::Fragment, 0, textures);
    gpu::PushUniforms(gpu::Stage::Fragment, 0, params, bytes);
    gpu::Draw(0, 3);
    gpu::EndPass();
}

void SetOcclusion(OcclusionMode mode) {
    static const char* const kNames[] = {"on", "off", "shown alone"};
    if (mode != g_mode) ei::Log("render: ambient occlusion %s", kNames[static_cast<int>(mode)]);
    g_mode = mode;
}

OcclusionInfo OcclusionState() {
    OcclusionInfo info = g_lastInfo;
    const GroundOcclusionCount ground = GroundOcclusionCounts();
    info.groundSectors = ground.sectors;
    info.groundMade = ground.made;
    return info;
}

void ListOcclusionPipelines(std::vector<gpu::PipelineDesc>& out) {
    out.push_back(FullScreenDesc(gpu_shaders::occlusion::kIndex));
    out.push_back(FullScreenDesc(gpu_shaders::occlusion_blur::kIndex));
    out.push_back(TerrainDepthDesc());
}

void DrawOcclusion(Frame& f) {
    g_receiver = OcclusionReceiver{};
    g_info = OcclusionInfo{};
    if (g_mode == OcclusionMode::Off || f.worldRanges.empty()) return;
    const std::optional<WorldView> view = WorldCamera(f);
    const std::optional<Size> frameSize = FrameSize();
    const std::optional<Matrix4> invertedClip = view ? InvertMatrix(view->clip) : std::nullopt;
    if (!invertedClip || !frameSize) return;
    const Matrix4& fromClip = *invertedClip;
    const Matrix4& camera = view->clip;
    const Vector3& eye = view->eye;
    const int width = frameSize->w, height = frameSize->h;
    if (!MakePipelines() || !EnsureTextures(width, height)) return;

    // The depth: the world's ground (not the water) and its models after it that write the depth (not the sky,
    // the flat geometry or the light added), cut out by their alpha as the shadow map's casters; the ground and
    // the models lit on the GPU receive.
    g_depthDraws.Clear();
    const CachedMesh* lastMesh = nullptr;
    int lastFirst = -1;
    for (int index : f.worldGround) {
        f.terrainBatches[static_cast<std::size_t>(index)].occluded = true;
        ++g_info.receivingTerrain;
    }
    for (const WorldMesh& w : f.worldMeshes) {
        MeshBatch& b = f.meshBatches[static_cast<std::size_t>(w.batch)];
        if (w.additive || b.flat) continue;
        const PassState& s = b.state;
        if (b.lighting >= 0) {
            b.occluded = true;
            ++g_info.receivingMeshes;
        }
        if (!s.depthWrite || (b.cached && b.cached == lastMesh && b.firstIndex == lastFirst)) continue;
        lastMesh = b.cached;
        lastFirst = b.firstIndex;
        Geometry g;
        int first = 0;
        if (!BindMeshBatch(b, g, &first)) continue;
        const StageState& st = s.stages[0];
        CasterInstance instance{f.matrices[static_cast<std::size_t>(b.matrix)], {b.uOffset, b.vOffset}, {}};
        CasterAlpha(s, instance.alpha);
        g_depthDraws.Add(g, b.cached != nullptr, st.texture ? st.texture : SurfaceView(nullptr), StageSampler(st),
                         first, b.indexCount, instance);
    }
    g_depthDraws.Sort(0, g_depthDraws.Count());
    const bool drawMeshes = g_depthDraws.Upload();
    auto begin = [](const gpu::Texture& target, const char* label) {
        gpu::PassDesc pass;
        pass.depth = {target, 0, gpu::Load::Clear, 1.0f, true};
        pass.label = label;
        if (!gpu::BeginPass(pass)) Fatal("Can't draw the frame: the ambient occlusion's pass could not begin (%s).", gpu::Error());
        ++g_stats.counts[FrameStats::Count::Passes];
    };
    begin(g_meshDepth, "ei-occlusion-meshes");
    if (drawMeshes) g_depthDraws.Draw(0, g_depthDraws.Count());
    gpu::EndPass();
    begin(g_depth, "ei-occlusion-depth");
    g_info.terrainDraws = DrawTerrainDepth(f, g_terrainPipeline);
    if (drawMeshes) g_depthDraws.Draw(0, g_depthDraws.Count());
    g_info.meshDraws = static_cast<int>(drawMeshes ? g_depthDraws.Count() : 0);
    gpu::EndPass();

    float depthMap[2];
    DepthMap(camera, depthMap);
    const float* m = camera.m;
    OcclusionParams find{};
    find.fromClip = fromClip;
    find.size[0] = static_cast<float>(g_width);
    find.size[1] = static_cast<float>(g_height);
    find.texel[0] = 1.0f / g_width;
    find.texel[1] = 1.0f / g_height;
    find.eye[0] = eye.x;
    find.eye[1] = eye.y;
    find.eye[2] = eye.z;
    find.radius = kRadius;
    find.inverseRadiusSquared = 1.0f / (kRadius * kRadius);
    find.texelsPerUnit = 0.5f * g_height * Length(Vector3{m[4], m[5], m[6]});   // the y row: the projection's scale
    find.widestRadius = kWidestTexels;
    find.depthOffset = depthMap[0];
    find.depthScale = depthMap[1];
    find.strength = kStrength;
    find.angleBias = kAngleBias;
    const gpu::TextureBinding depth{g_depth, gpu::NearestClampSampler()};
    const gpu::TextureBinding depths[2] = {depth, {g_meshDepth, gpu::NearestClampSampler()}};
    FullScreenPass(g_findPipeline, g_occlusion, depths, &find, sizeof(find), "ei-occlusion");
    OcclusionBlurParams blur{};
    blur.step[0] = 1;
    blur.last[0] = g_width - 1;
    blur.last[1] = g_height - 1;
    blur.depthOffset = depthMap[0];
    blur.depthScale = depthMap[1];
    blur.sharpness = kBlurSharpness;
    const gpu::TextureBinding across[2] = {{g_occlusion, gpu::NearestClampSampler()}, depth};
    FullScreenPass(g_blurPipeline, g_across, across, &blur, sizeof(blur), "ei-occlusion-across");
    blur.step[0] = 0;
    blur.step[1] = 1;
    const gpu::TextureBinding down[2] = {{g_across, gpu::NearestClampSampler()}, depth};
    FullScreenPass(g_blurPipeline, g_occlusion, down, &blur, sizeof(blur), "ei-occlusion-down");

    g_receiver.on = true;
    g_receiver.view = g_mode == OcclusionMode::View;
    g_receiver.depthOffset = depthMap[0];
    g_receiver.depthScale = depthMap[1];
    g_receiver.scale[0] = static_cast<float>(g_width) / width;
    g_receiver.scale[1] = static_cast<float>(g_height) / height;
    g_receiver.texel[0] = 1.0f / g_width;
    g_receiver.texel[1] = 1.0f / g_height;
    g_info.made = true;
    g_info.width = g_width;
    g_info.height = g_height;
}

const OcclusionReceiver& OcclusionOf(bool receives) {
    static const OcclusionReceiver none;
    return receives && g_receiver.on ? g_receiver : none;
}

void OcclusionBindings(gpu::TextureBinding out[2]) {
    const gpu::Texture& none = WhiteView();
    out[0] = {g_receiver.on ? g_occlusion : none, gpu::NearestClampSampler()};
    out[1] = {g_receiver.on ? g_depth : none, gpu::NearestClampSampler()};
}

void BindOcclusion(int slot) {
    gpu::TextureBinding b[2];
    OcclusionBindings(b);
    gpu::BindTextures(gpu::Stage::Fragment, slot, b);
}

void OcclusionFrameDone() {
    g_lastInfo = g_info;
    g_receiver = OcclusionReceiver{};
}

} // namespace render
