// The picture options of common/effects.h in the campaign and co-op: the shadow map's size and filter, ambient occlusion,
// and shader model 3's lighting past white with its eye adaptation. The levels still hold what the PC game's shader model 3
// was tuned with (LevelInfo's SM3S_, HDR_ and TM_ values), and those are what is used here.
//
// The game's thread says where the passes go (d3d::Post), the renderer's thread runs them through its hooks, the same way
// on Direct3D 11, 12 and Vulkan. Worked out after github.com/TGP482/SCDA-XBERecomp; its notice is in effects_hlsl.h.
#include "common/effects.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <iterator>

#include "campaign/effects_hlsl.h"
#include "campaign/smaa_hlsl.h"
#include "campaign/smaa_textures.h"
#include "core/log.h"
#include "gpu/render_hooks.h"
#include "xdk/d3d8.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

enum : uint32_t { kSceneBegin = 1, kSceneEnd, kOcclusion, kFilterShadows, kApplyShadows, kSmooth };

// Lit colour is kept divided by this while a view is drawn, so lights add up past 1. Alpha, which holds the shadows, is not
constexpr float kHeadroom = 8;
constexpr float kGlow = 0.6f;
constexpr float kRadius = 80, kMostSpan = 0.15f;  // of the occlusion, in cm and as a share of the view's height
constexpr uint32_t kConsoleShadows = 512;
constexpr uint32_t kCopySize = 256, kMaskSize = 128;
constexpr uint8_t kPastWhite = 1;  // TexInfo::flags: the target read holds colour over kHeadroom

// The surfaces the game makes once: its 512x512 shadow map with a colour surface that has no memory of its own, and over the
// map's memory the 256 to 16 chain that blurs shadow edges, later the glow
std::atomic<uint32_t> g_map{0}, g_chain_from{0}, g_chain_to{0};

struct Rect {
    float x, y, w, h;
};

class Hooks final : public gpu::RenderHooks, public gpu::ShaderHooks {
public:
    const gpu::ShaderHooks* Shaders() const override { return this; }

    bool Settings() override {
        const uint32_t shadows = effects::shadow_resolution;
        const bool hdr = effects::shader_model >= 3 && effects::hdr_rendering;
        if (shadows == shadows_ && hdr == hdr_) return false;
        shadows_ = shadows;
        hdr_ = hdr;
        LOGI("effects: shadow map %u, HDR rendering %s", shadows, hdr ? "on" : "off");
        return true;
    }

    void Reset(gpu::RenderContext& c) override {  // every picture is gone
        c.GuestSize(guest_w_, guest_h_);
        for (Kept& k : kept_) k = {};
        filtered_ = {};
        waiting_ = false;
        for (Eye& e : eyes_) e = {};
        areas_ = searches_ = nullptr;
    }

    // with a shadow map of its own size the empty colour surface beside it could not be bound: the depth goes alone
    bool TargetKey(const gpu::Surface& s, bool depth, uint64_t&) override {
        if (depth || s.data || !shadows_ || !g_map) return true;
        uint32_t w, h;
        gpu::SurfaceSize(s, w, h);
        return w != kConsoleShadows || h != kConsoleShadows;
    }

    void MakeTarget(const gpu::Surface& s, bool depth, uint32_t w, uint32_t h, float& scale, uint32_t&, DXGI_FORMAT& format) override {
        if (depth && shadows_ && s.data == g_map && w == kConsoleShadows) {
            scale = float(shadows_) / float(w);
            LOGI("effects: a shadow map of %u", shadows_);
        }
        if (depth) return;
        if (shadows_ == kConsoleShadows && s.data >= g_chain_from && s.data < g_chain_to) scale = 1;
        if (hdr_ && w == guest_w_ && h == guest_h_) format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    }

    // a view of the scene waits for its first draw: only then is its target known
    bool Bound(gpu::RenderContext& c, const gpu::State&, gpu::TargetBase* rt, gpu::TargetBase* ds, bool flat) override {
        if (!waiting_ || flat || !ds || !Scene(rt)) return false;
        waiting_ = false;
        if (rt->range != 1) return false;
        if (!Rescale(c, *rt, 1 / kHeadroom)) return true;
        rt->range = kHeadroom;
        return true;
    }

    void Resolve(gpu::RenderContext& c, gpu::TargetBase& t) override {  // read in the middle of a view
        if (t.range == 1) return;
        const float m = t.range;
        t.range = 1;
        Rescale(c, t, m);
        waiting_ = false;
    }

    void Command(gpu::RenderContext& c, const gpu::State& s, uint32_t id, const float* p, uint32_t) override {
        gpu::TargetBase* rt = c.FindTarget(s.rt, false);
        gpu::TargetBase* ds = c.FindTarget(s.zs, true);
        switch (id) {
            case kSceneBegin: waiting_ = hdr_; break;
            case kSceneEnd:
                waiting_ = false;
                if (Scene(rt) && rt->range != 1) Tone(c, s, *rt, p);
                break;
            case kOcclusion:
                if (Scene(rt) && Fits(*rt, ds)) Occlude(c, s, *rt, *ds, p);
                break;
            case kFilterShadows:
                filtered_ = {};
                if (Scene(rt) && Fits(*rt, ds)) Filter(c, s, *rt, *ds, p);
                else LOG_FIRST(3, "effects: no scene to filter the shadows of, rt %08X ds %08X", s.rt.data, s.zs.data);
                break;
            case kApplyShadows:
                if (filtered_.out && rt == filtered_.scene) Apply(c, *rt);
                filtered_ = {};
                break;
            case kSmooth:
                if (Scene(rt) && rt->range == 1) Smooth(c, s, *rt);
                break;
            default: break;
        }
    }

    void Sampled(const gpu::TextureDesc&, const gpu::TargetBase* bound, uint8_t, gpu::TexInfo& info) override {
        if (bound && !bound->depth && bound->range != 1) info.flags |= kPastWhite;
    }

    void Constants(float (*)[4], gpu::DrawConstants& c, const gpu::TargetBase* rt, uint32_t src) override {
        // what is multiplied by the target's own colour is over the headroom already
        c.ext[0] = rt && rt->range != 1 && src != 0 && src != kDestColor ? 1 / rt->range : 1;
        c.ext[1] = kHeadroom;
    }

    // Only draws with something past white take another shader: with the option off all are the ones players have cached
    uint32_t PixelVariant(const gpu::State& s) const override { return hdr_ && s.rt.header ? 1 : 0; }
    std::string Pixel(std::string hlsl, uint32_t) const override {
        const std::string from = Output(), to = "outc = saturate(outc);\noutc.rgb *= ext.x;\n";
        if (const size_t at = hlsl.rfind(from); at != std::string::npos) hlsl.replace(at, from.size(), to);
        return hlsl;
    }
    std::string ReadScale(const gpu::TexInfo& t) const override { return t.flags & kPastWhite ? "ext.y" : "1"; }
    std::string Fetched(const gpu::TexInfo& t, int i) const override {
        if ((t.flags & (kPastWhite | gpu::kTexWide)) != kPastWhite) return {};
        const std::string n = "t" + std::to_string(i) + ".rgb";
        return n + " = saturate(" + n + " * ext.y);\n";
    }

private:
    static constexpr uint32_t kDestColor = 0x306;  // D3DBLEND_DESTCOLOR

    enum Place { kAo0, kAo1, kSmall, kQuarter, kPenumbra, kFiltered, kGlow0, kGlow1, kEdges, kWeights, kPlaces };
    struct Kept {
        gpu::Picture* p = nullptr;
    };
    struct Eye {  // of one view: its place and how far its eye has adapted
        gpu::Picture* p = nullptr;
        float x = -1, y = -1;
        bool night = false, tone = false;
        std::chrono::steady_clock::time_point at;
    };

    gpu::Picture* Keep(gpu::RenderContext& c, Place place, uint32_t w, uint32_t h, DXGI_FORMAT f) {
        gpu::Picture*& p = kept_[place].p;
        if (p && (p->w != w || p->h != h || p->fmt != f)) {
            c.ReleasePicture(p);
            p = nullptr;
        }
        if (!p) p = c.MakePicture(w, h, f);
        return p;
    }

    bool Scene(const gpu::TargetBase* rt) const { return rt && !rt->depth && rt->gw == guest_w_ && rt->gh == guest_h_; }
    static bool Fits(const gpu::TargetBase& rt, const gpu::TargetBase* ds) { return ds && ds->w == rt.w && ds->h == rt.h; }

    static Rect View(const gpu::State& s, const gpu::TargetBase& t) {
        const float kx = float(t.w) / float(t.gw), ky = float(t.h) / float(t.gh);
        const gpu::Viewport& v = s.viewport;
        const float x = std::round(float(v.x) * kx), y = std::round(float(v.y) * ky);
        return {x, y, std::min(std::round(float(v.x + v.w) * kx), float(t.w)) - x,
                std::min(std::round(float(v.y + v.h) * ky), float(t.h)) - y};
    }
    static void Limit(gpu::PassInfo& p, const Rect& r) {
        p.rect[0] = int32_t(r.x);
        p.rect[1] = int32_t(r.y);
        p.rect[2] = int32_t(r.x + r.w);
        p.rect[3] = int32_t(r.y + r.h);
    }
    // view z = z[0] / (depth as stored - z[1]), from the projection's z = p[0] / (depth - p[1])
    static bool DepthToView(const gpu::State& s, const float* p, float z[2]) {
        const double range = double(s.viewport.max_z) - s.viewport.min_z;
        if (range <= 0) return false;
        const double a = p[0] * range, b = s.viewport.min_z + p[1] * range;
        z[0] = float(gpu::g_reversed_depth ? -a : a);
        z[1] = float(gpu::g_reversed_depth ? 1 - b : b);
        return true;
    }

    static bool Rescale(gpu::RenderContext& c, gpu::TargetBase& t, float by) {
        const float k[24] = {by};
        gpu::Picture* from = c.CopyTarget(t);
        return from && c.RunPass({.hlsl = effects::kToneHlsl, .ps = "rescale", .in = {from}, .constants = k, .bytes = sizeof(k)}, t);
    }

    // p: 1 / the projection's x and y scale, its centre, view z's two, GTAO, the distance fog's slope, offset and amount
    void Occlude(gpu::RenderContext& c, const gpu::State& s, gpu::TargetBase& rt, gpu::TargetBase& ds, const float* p) {
        const Rect r = View(s, rt);
        float z[2];
        if (r.w < 8 || r.h < 8 || !DepthToView(s, p + 4, z)) return;
        gpu::Picture* depth = c.ReadTarget(ds);
        gpu::Picture* ao[2] = {Keep(c, kAo0, rt.w, rt.h, DXGI_FORMAT_R16G16_FLOAT), Keep(c, kAo1, rt.w, rt.h, DXGI_FORMAT_R16G16_FLOAT)};
        if (!depth || !ao[0] || !ao[1]) return;
        LOG_FIRST(1, "effects: %s, view %g %g %gx%g, z = %g / (depth - %.8f)", p[6] ? "GTAO" : "SSAO", r.x, r.y, r.w, r.h, z[0], z[1]);
        float k[20] = {p[0], p[1], p[2], p[3], z[0], z[1], gpu::g_reversed_depth ? 0.0f : 1.0f, 0, r.x, r.y, r.w, r.h, kRadius, kMostSpan * r.h, 0, 0, p[7], p[8], p[9], 0};
        gpu::PassInfo pass{.hlsl = effects::kOcclusionHlsl, .ps = p[6] ? "gtao" : "occlusion", .in = {depth}, .constants = k, .bytes = sizeof(k)};
        Limit(pass, r);
        if (!c.RunPass(pass, *ao[0])) return;
        k[14] = 1;
        pass.ps = "occlusion_blur";
        pass.in[0] = nullptr;
        pass.in[1] = ao[0];
        if (!c.RunPass(pass, *ao[1])) return;
        k[14] = 0;
        k[15] = 1;
        pass.ps = "occlusion_apply";
        pass.in[1] = ao[1];
        pass.blend = gpu::PassBlend::Multiply;
        c.RunPass(pass, rt);
    }

    // p: view z's two, then the level's disk and mixing
    void Filter(gpu::RenderContext& c, const gpu::State& s, gpu::TargetBase& rt, gpu::TargetBase& ds, const float* p) {
        const Rect r = View(s, rt);
        float z[2];
        if (r.w < 8 || r.h < 8 || !DepthToView(s, p, z)) return;
        const uint32_t grown = std::max(1u, uint32_t(std::lround(float(rt.h) / float(rt.gh))));
        const uint32_t copy = kCopySize * grown, mask = kMaskSize * grown;
        gpu::Picture* small = Keep(c, kSmall, copy, copy, DXGI_FORMAT_R16G16_FLOAT);
        gpu::Picture* quarter = Keep(c, kQuarter, mask, mask, DXGI_FORMAT_R16_FLOAT);
        gpu::Picture* penumbra = Keep(c, kPenumbra, mask, mask, DXGI_FORMAT_R8_UNORM);
        gpu::Picture* out = Keep(c, kFiltered, rt.w, rt.h, DXGI_FORMAT_R16_FLOAT);
        gpu::Picture* scene = c.ReadTarget(rt);
        gpu::Picture* depth = c.ReadTarget(ds);
        if (!small || !quarter || !penumbra || !out || !scene || !depth) return;
        LOG_FIRST(1, "effects: soft shadows, view %g %g %gx%g, z = %g / (depth - %.8f), disk %g %g", r.x, r.y, r.w, r.h, z[0], z[1], p[2], p[3]);
        const float k[20] = {z[0], z[1], 0, 0, r.x, r.y, r.w, r.h, float(copy), float(mask), 0, 0, p[2], p[3], p[4], p[5], p[6], p[7], 0, 0};
        auto pass = [&](const char* entry, gpu::PassInfo i, gpu::Picture& to) {
            i.hlsl = effects::kSoftShadowHlsl;
            i.ps = entry;
            i.constants = k;
            i.bytes = sizeof(k);
            return c.RunPass(i, to);
        };
        if (!pass("shadow_small", {.in = {depth, scene}}, *small)) return;
        if (!pass("shadow_quarter", {.in = {nullptr, nullptr, small}}, *quarter)) return;
        if (!pass("shadow_penumbra", {.in = {nullptr, nullptr, nullptr, quarter}}, *penumbra)) return;
        gpu::PassInfo last{.in = {depth, scene, small, penumbra}};
        Limit(last, r);
        if (!pass("shadow_filter", last, *out)) return;
        filtered_ = {out, &rt, r};
    }

    void Apply(gpu::RenderContext& c, gpu::TargetBase& rt) {
        const float k[20] = {};
        gpu::PassInfo pass{.hlsl = effects::kSoftShadowHlsl, .ps = "shadow_apply", .in = {nullptr, filtered_.out}, .constants = k,
                           .bytes = sizeof(k), .blend = gpu::PassBlend::AlphaOnly};
        Limit(pass, filtered_.view);
        c.RunPass(pass, rt);
    }

    // p: glow strength and start, scales dark, normal, bright; the ends dark, normal from, to, bright; most, least,
    // seconds to adapt, HDR glow start, night vision, tone mapping
    void Tone(gpu::RenderContext& c, const gpu::State& s, gpu::TargetBase& rt, const float* p) {
        const Rect r = View(s, rt);
        const uint32_t gw = std::max(1u, rt.w / 4), gh = std::max(1u, rt.h / 4);
        gpu::Picture* glow[2] = {Keep(c, kGlow0, gw, gh, DXGI_FORMAT_R16G16B16A16_FLOAT), Keep(c, kGlow1, gw, gh, DXGI_FORMAT_R16G16B16A16_FLOAT)};
        gpu::Picture* scene = c.CopyTarget(rt);
        Eye* eye = &eyes_[0];
        for (Eye& e : eyes_)
            if (e.p && e.x == r.x && e.y == r.y) eye = &e;
        if (eye->x != r.x || eye->y != r.y) eye = eyes_[0].x < 0 || !(r.x || r.y) ? &eyes_[0] : &eyes_[1];
        if (!eye->p) eye->p = c.MakePicture(1, 1, DXGI_FORMAT_R16G16B16A16_FLOAT);
        if (!glow[0] || !glow[1] || !scene || !eye->p) return Resolve(c, rt);
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - eye->at).count();
        const bool night = p[13] != 0, tone = p[14] != 0;
        const bool fresh = eye->x != r.x || eye->y != r.y || dt > 2 || eye->night != night || eye->tone != tone;
        eye->x = r.x;
        eye->y = r.y;
        eye->at = now;
        eye->night = night;
        eye->tone = tone;
        LOG_FIRST(2, "effects: tone mapping %d, view %g %g %gx%g, scales %g %g %g, %g s, glow from %g", int(tone), r.x, r.y, r.w, r.h, p[2], p[3], p[4], p[11], p[12]);
        const float w = float(rt.w), h = float(rt.h), one = 1;
        float k[24] = {rt.range, p[0], p[1], p[9], p[10], p[5], p[6], p[7], p[8], tone ? p[2] : one, tone ? p[3] : one, tone ? p[4] : one,
                       fresh ? 1.0f : std::clamp(dt / std::max(p[11], 0.01f), 0.0f, 1.0f), p[12], 0, 0,
                       r.x / w, r.y / h, (r.x + r.w) / w, (r.y + r.h) / h, 1 / w, 1 / h, kGlow, 0};
        gpu::PassInfo pass{.hlsl = effects::kToneHlsl, .ps = "exposure", .in = {scene}, .constants = k, .bytes = sizeof(k),
                           .blend = fresh ? gpu::PassBlend::None : gpu::PassBlend::Alpha};
        bool ok = c.RunPass(pass, *eye->p);
        pass.blend = gpu::PassBlend::None;
        pass.ps = "bright";
        ok = ok && c.RunPass(pass, *glow[0]);
        pass.ps = "blur";
        pass.in[0] = glow[0];
        k[14] = 1 / float(gw);
        ok = ok && c.RunPass(pass, *glow[1]);
        pass.in[0] = glow[1];
        k[14] = 0;
        k[15] = 1 / float(gh);
        ok = ok && c.RunPass(pass, *glow[0]);
        pass.ps = "tone";
        pass.in[0] = scene;
        pass.in[1] = glow[0];
        pass.in[2] = eye->p;
        ok = ok && c.RunPass(pass, rt);
        if (!ok) return Resolve(c, rt);
        rt.range = 1;
    }

    void Smooth(gpu::RenderContext& c, const gpu::State& s, gpu::TargetBase& rt) {
        const Rect r = View(s, rt);
        if (r.w < 8 || r.h < 8) return;
        if (!areas_) areas_ = c.MakePicture(160, 560, DXGI_FORMAT_R8G8_UNORM, SmaaAreaTex, 160 * 2);
        if (!searches_) searches_ = c.MakePicture(64, 16, DXGI_FORMAT_R8_UNORM, SmaaSearchTex, 64);
        gpu::Picture* edges = Keep(c, kEdges, rt.w, rt.h, DXGI_FORMAT_R8G8_UNORM);
        gpu::Picture* weights = Keep(c, kWeights, rt.w, rt.h, DXGI_FORMAT_R8G8B8A8_UNORM);
        gpu::Picture* scene = c.CopyTarget(rt);
        if (!areas_ || !searches_ || !edges || !weights || !scene) return;
        LOG_FIRST(1, "effects: SMAA, view %g %g %gx%g", r.x, r.y, r.w, r.h);
        const float k[4] = {1 / float(rt.w), 1 / float(rt.h), float(rt.w), float(rt.h)};
        gpu::PassInfo pass{.hlsl = effects::kSmaaHlsl, .ps = "edges", .in = {scene}, .constants = k, .bytes = sizeof(k)};
        Limit(pass, r);
        if (!c.RunPass(pass, *edges)) return;
        pass.ps = "weights";
        pass.in[0] = edges;
        pass.in[1] = areas_;
        pass.in[2] = searches_;
        if (!c.RunPass(pass, *weights)) return;
        pass.ps = "blend";
        pass.in[0] = scene;
        pass.in[1] = weights;
        pass.in[2] = nullptr;
        c.RunPass(pass, rt);
    }

    struct Filtered {
        gpu::Picture* out = nullptr;
        gpu::TargetBase* scene = nullptr;
        Rect view{};
    };

    uint32_t shadows_ = 0;
    bool hdr_ = false;
    bool waiting_ = false;
    uint32_t guest_w_ = 640, guest_h_ = 480;
    Kept kept_[kPlaces];
    Filtered filtered_;
    Eye eyes_[2];
    gpu::Picture* areas_ = nullptr;  // of SMAA
    gpu::Picture* searches_ = nullptr;
};

const bool g_set = [] {
    effects::g_start = [] { gpu::SetRenderHooks(std::make_unique<Hooks>()); };
    return true;
}();

// The game's side

// scene: +4 its viewport, +8 the scene it is a part of, +8C its projection; viewport: +30 the player; player: +78 the level's
// LevelInfo, +2B4 the pawn, whose zone is at +AC
constexpr uint32_t kViewport = 4, kParent = 8, kProjection = 0x8C, kNightVision = 0x20C;

uint32_t Player(uint32_t scene) {
    const uint32_t viewport = R32(scene + kViewport);
    return viewport ? R32(viewport + 0x30) : 0;
}

bool Perspective(const float* m) { return m[11] == 1 && m[15] == 0 && m[0] != 0 && m[5] != 0; }

void PostOcclusion(uint32_t scene) {
    const float* m = &G<float>(scene + kProjection);
    const uint32_t mode = effects::ambient_occlusion;
    if (!mode || !Perspective(m)) return;
    float p[10] = {1 / m[0], 1 / m[5], m[8], m[9], m[14], m[10], mode == 2 ? 1.0f : 0.0f};
    const uint32_t player = Player(scene), pawn = player ? R32(player + 0x2B4) : 0, zone = pawn ? R32(pawn + 0xAC) : 0;
    if (zone && R32(zone + 0x2BC) & 4) {  // bDistanceFog, with its start and end: under it the occlusion fades out
        const float from = GF(zone + 0x31C), to = GF(zone + 0x320);
        if (to > from) {
            p[7] = 1 / (to - from);
            p[8] = -from * p[7];
            p[9] = 1;
        }
    }
    d3d::Post(kOcclusion, p, std::size(p));
}

void PostSceneEnd(uint32_t scene) {
    const uint32_t player = Player(scene), level = player ? R32(player + 0x78) : 0;
    const bool night = R32(scene + kNightVision) != 0;
    // TM_0_AdaptationTime and on, then the same for night vision
    float p[15] = {256, 16.0f / 255, 1.5f, 1, 0.5f, 0.05f, 0.2f, 0.6f, 1.2f, 16, 0.01f, 0.75f, 1.1f, night ? 1.0f : 0.0f, effects::tone_mapping ? 1.0f : 0.0f};
    if (level) {
        const uint32_t tm = level + (night ? 0x7F8 : 0x7C8);
        p[11] = GF(tm);
        p[0] = GF(tm + 4);
        p[1] = float(G<uint8_t>(tm + 8)) / 255;
        for (uint32_t i = 0; i < 9; i++) p[2 + i] = GF(tm + 0xC + 4 * i);
        p[12] = GF(level + 0x7C4);
    }
    d3d::Post(kSceneEnd, p, std::size(p));
}

bool g_view = false;  // the main scene of a view is drawn past white

}  // namespace

// the renderer makes its surfaces. this = the device: +4C2C the shadow map, +4B44 to +4B94 the chain, each a resource with
// its memory at +4
X86_EXTERN_FUNC(__imp__sub_00264CAF);
X86_FUNC(sub_00264CAF) {
    const uint32_t device = ctx.ecx;
    __imp__sub_00264CAF(ctx, base);
    g_map = R32(device + 0x4C2C + 4);
    g_chain_from = R32(device + 0x4B44 + 4);
    g_chain_to = R32(device + 0x4B94 + 4) + 16 * 16 * 4;
    LOGI("effects: the shadow map is at %08X, its chain at %08X to %08X", g_map.load(), g_chain_from.load(), g_chain_to.load());
}

// a scene is drawn: (scene, the interface, a hit test). Skies and mirrors are scenes with a parent, drawn within
X86_EXTERN_FUNC(__imp__sub_00236EEB);
X86_FUNC(sub_00236EEB) {
    const uint32_t scene = R32(ctx.esp + 4);
    const bool whole = !R32(scene + kParent) && !R32(ctx.esp + 0xC) && Perspective(&G<float>(scene + kProjection));
    if (whole && effects::shader_model >= 3 && effects::hdr_rendering) {
        g_view = true;
        d3d::Post(kSceneBegin);
    }
    __imp__sub_00236EEB(ctx, base);
    if (whole && g_view) {
        g_view = false;
        PostSceneEnd(scene);
    }
    if (whole && effects::smaa) d3d::Post(kSmooth);
}

// what can be seen through begins: (the scene's lists, a hit test). All else is lit and in the depth buffer
X86_EXTERN_FUNC(__imp__sub_00233E19);
X86_FUNC(sub_00233E19) {
    const uint32_t scene = R32(R32(ctx.esp + 4));
    if (!R32(ctx.esp + 8) && !R32(scene + kParent)) PostOcclusion(scene);
    __imp__sub_00233E19(ctx, base);
}

// the last two passes of a scene before the effects over the whole picture: (lists, 0, a hit test) and, when lists +988 has
// any, (lists, the interface, a hit test)
static void Passed(uint32_t scene) {
    if (!g_view || R32(scene + kParent)) return;
    g_view = false;
    PostSceneEnd(scene);
}
X86_EXTERN_FUNC(__imp__sub_00230FC4);
X86_FUNC(sub_00230FC4) {
    const uint32_t lists = R32(ctx.esp + 4);
    __imp__sub_00230FC4(ctx, base);
    if (!R32(lists + 0x988)) Passed(R32(lists));
}
X86_EXTERN_FUNC(__imp__sub_00230C91);
X86_FUNC(sub_00230C91) {
    const uint32_t lists = R32(ctx.esp + 4);
    __imp__sub_00230C91(ctx, base);
    Passed(R32(lists));
}

// the frame's shadows, in the scene's alpha, go down the chain and back up into it, blurred. this = the interface; called by
// the scene's drawing with its lists in ebx
X86_EXTERN_FUNC(__imp__sub_0026E02D);
X86_FUNC(sub_0026E02D) {
    const bool soft = effects::shadow_filter >= 3 && R32(ctx.esp) == 0x2382B6;
    if (soft) {
        const uint32_t scene = R32(ctx.ebx), player = Player(scene), level = player ? R32(player + 0x78) : 0;
        const float* m = &G<float>(scene + kProjection);
        float p[8] = {m[14], m[10], 0.02f, 3.2f, 0.6f, -0.4f, 1, -0.3f};
        if (level && GF(level + 0x7A8) > 0)  // SM3S_DepthRadius and on
            for (uint32_t i = 0; i < 6; i++) p[2 + i] = GF(level + 0x7A8 + 4 * i);
        if (Perspective(m)) d3d::Post(kFilterShadows, p, std::size(p));
    }
    __imp__sub_0026E02D(ctx, base);
    if (soft) d3d::Post(kApplyShadows);
}

// Shadow distance. A light goes out past TurnOffDistance (+2C0), its shadow fades out from ShadowsTurnOffStart (+2C8) to
// ShadowsTurnOffDistance (+2CC). They are scaled only while they are read here, so no save ever holds a scaled one
namespace {
class Further {
public:
    Further(uint32_t light, std::initializer_list<uint32_t> at) : light_(light) {
        const float by = float(effects::shadow_distance);
        if (!light || by == 1) return;
        for (const uint32_t a : at) {
            at_[n_] = a;
            was_[n_++] = R32(light + a);
            W32(light + a, std::bit_cast<uint32_t>(GF(light + a) * by));
        }
    }
    ~Further() {
        while (n_--) W32(light_ + at_[n_], was_[n_]);
    }

private:
    uint32_t light_, at_[2] = {}, was_[2] = {};
    int n_ = 0;
};
}  // namespace

// one light's shadow in a view; the light in eax
X86_EXTERN_FUNC(__imp__sub_002317E8);
X86_FUNC(sub_002317E8) {
    const Further further(ctx.eax, {0x2C8, 0x2CC});
    __imp__sub_002317E8(ctx, base);
}

// one light's strength in a view: (its entry, whose first is the light, ...)
X86_EXTERN_FUNC(__imp__sub_00230224);
X86_FUNC(sub_00230224) {
    const Further further(R32(R32(ctx.esp + 4)), {0x2C0});
    __imp__sub_00230224(ctx, base);
}
