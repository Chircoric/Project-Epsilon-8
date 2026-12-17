// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#include "epsilon/SdlGpuBackend.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <future>
#include <cstdlib>
#include <cstring>

#include "epsilon/FrameBuilder.h"
#include "epsilon/Math3D.h"
#include "epsilon/PlanetColor.h"
#include "epsilon/RootGrid.h"

// Generados con dxc durante la compilacion.
#include "vs_sprite.h"
#include "vs_line.h"
#include "vs_fullscreen.h"
#include "ps_textured.h"
#include "ps_soft_sprite.h"
#include "ps_line.h"
#include "ps_sky.h"
#include "vs_sphere.h"
#include "ps_sphere.h"
#include "ps_star_halo.h"
#include "ps_sphere_bake.h"
#include "ps_root_segments.h"
#include "ps_sphere_local_bake.h"
#include "ps_cloud_bake.h"
#include "vs_flare.h"
#include "ps_flare.h"
#include "vs_mesh.h"
#include "ps_mesh.h"
#include "ps_mesh_soft.h"
#include "ps_censor_mask.h"
#include "ps_censor_source.h"
#include "ps_censor_blur.h"
#include "vs_post.h"
#include "ps_bloom_down.h"
#include "ps_bloom_up.h"
#include "ps_composite.h"
#include "ps_copy.h"
#include "ps_unpremultiply.h"
#include "ps_hologram.h"
#include "ps_nebula_upsample.h"
#include "ps_shadow.h"
#include "ps_nebula.h"
#include "ps_star_corona.h"
#include "ps_blackhole.h"
#include "ps_environment.h"
#include "ps_taa.h"
#include "ps_ao.h"

namespace eps {

namespace {

constexpr SDL_GPUTextureFormat kTargetFormat = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
constexpr SDL_GPUTextureFormat kSceneFormat = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
constexpr SDL_GPUTextureFormat kDepthFormat = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
constexpr float kSpriteMipBias = 0.75f;  // los sprites usan un mipmap mas difuso y barato
constexpr float kLineWidthPx = 1.5f;
constexpr float kSkyDistance = 1.0e4f;  // lejos del plano cercano para que no se recorte
constexpr int kMaxNebulae = 8;  // igual que kMaxVolumes en nebula.hlsl
constexpr int kMaxStarLights = 2;
constexpr int kMaxAtmospheres = 2;
constexpr int kNoiseSize = 64;

struct FrameUniforms {
    Mat4f projection;
    float viewportW, viewportH;
    std::uint32_t firstInstance;
    float censorRadius;  // solo en la mascara de la censura (mesh.hlsl)
};
struct SphereUniforms {
    float nearZ, time, starBoost, detail;
    float ambient[4];  // luz que llega de la nebulosa por todos lados
    // Parametros de forma de cada variante (PlanetColor.h, ajustes en vivo): dos float4 por variante.
    float shape[astro::kVariantSlots * astro::kVariantParams];
};

// Copia los ajustes de las variantes a los uniformes de las esferas.
void FillShape(SphereUniforms& u) {
    std::memcpy(u.shape, astro::ShapeValues(), sizeof(u.shape));
}
struct FlareUniforms {
    float view[4];                    // ancho, alto, focal en pixeles, plano cercano
    float star[kMaxStarLights][4];    // centro en vista (km), radio
    float tint[kMaxStarLights][4];    // color, fuerza del destello
    float params[4];                  // estrellas
};
struct BloomUniforms {
    float texelX, texelY, threshold, strength;
};
struct CompositeUniforms {
    float bloomStrength, exposure, vignette, aberration, grain, time, pad0, pad1;
};
struct EffectUniforms {
    float width, height, time, intensity;
    float params[12];
};
struct NebulaUniforms {
    Mat4f viewToWorld;
    float viewportW, viewportH, focalPx, nearZ;
    float time, count, fogTone, fogRampOn;
    float fog[4];        // color y distancia
    float fogOrigin[4];  // w = estrellas
    float ramp[4][4];
    float starCenter[kMaxStarLights][4];  // km en vista, radio en km
    float starColor[kMaxStarLights][4];   // a = intensidad
    float starShape[kMaxStarLights][4];   // semilla, corona
    float atmosphereCount[4];
    float atmosphereCenter[kMaxAtmospheres][4];  // km en vista, radio en km
    float atmosphereColor[kMaxAtmospheres][4];   // a = intensidad
    float atmosphereSun[kMaxAtmospheres][4];     // direccion, semilla
    float atmosphereAxis[kMaxAtmospheres][4];    // eje de giro, achatamiento
    float center[kMaxNebulae][4];
    float inner[kMaxNebulae][4];
    float outer[kMaxNebulae][4];
    float cloud[4];  // km de la baldosa de la nube (0 = niebla lisa), pasos, calidad, planetas que tapan
    float blocker[2][4];  // planetas: centro en vista (km) y radio
};
struct BlackHoleUniforms {
    Mat4f viewToWorld;
    float centerX, centerY, centerZ, rs;
    float axisX, axisY, axisZ, spin;
    float viewportW, viewportH, focalPx, nearZ;
    float discInner, discOuter, brightness, seed;
    float time, horizon, reach, hasSky;
    Color skyTint;
};
struct BatchUniforms {
    std::uint32_t first, pad0, pad1, pad2;
};
struct SkyUniforms {
    Mat4f cameraToWorld;
    Color tint;
    float viewportW, viewportH, focalPx, pad;
};

// EnvCB de environment.hlsl.
constexpr int kEnvStars = 4, kEnvPlanets = 4;
struct TaaUniforms {
    Mat4f nearToPrevious, farToPrevious;  // de la vista nueva a la anterior (homogeneas)
    float projection[4];  // p00, p11, plano cercano, limite de lo cercano (km)
    float previous[4];    // p00 y p11 anteriores, hay historia, peso del fotograma nuevo
    float jitter[4];
    float size[4];        // 1 / ancho, 1 / alto, ancho, alto
};

// Secuencia de Halton: puntos repartidos sin agruparse, para el temblor del suavizado temporal.
static float Halton(std::uint32_t index, std::uint32_t base) {
    float f = 1.0f, r = 0.0f;
    for (; index > 0; index /= base) {
        f /= static_cast<float>(base);
        r += f * static_cast<float>(index % base);
    }
    return r;
}

struct AoUniforms {
    float projection[4];  // p00, p11, plano cercano, fotograma
    float jitter[4];
    float size[4];        // 1 / ancho, 1 / alto, ancho, alto
    float shape[4];       // radio / distancia, radio maximo (km), fuerza, direcciones
};

struct EnvUniforms {
    Mat4f cameraToWorld;
    Color skyTint;   // a = hay panorama
    Color fog;       // a = cuanto tapa el cielo
    float face, stars, planets, history;  // history: hay imagen del fotograma anterior
    Color clear;
    float screen[4];  // focal / ancho, focal / alto, plano cercano (km)
    float starDir[kEnvStars][4];
    float starColor[kEnvStars][4];
    float planetCenter[kEnvPlanets][4];
    float planetColor[kEnvPlanets][4];
    float planetSun[kEnvPlanets][4];
};

// El color de la niebla en esta zona: el de la paleta si la hay, si no el suyo.
Color FogTint(const FramePacket& f) {
    if (!f.fogRampOn) return f.fogColor;
    const float at = std::clamp(f.fogTone, 0.0f, 1.0f) * 3.0f;
    const int k = std::min(static_cast<int>(at), 2);
    const float t = at - static_cast<float>(k);
    const Color& a = f.fogRamp[static_cast<std::size_t>(k)];
    const Color& b = f.fogRamp[static_cast<std::size_t>(k) + 1];
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1.0f};
}

// 0 alfa, 1 suma, 2 opaco, 3 uno mas uno, 4 nebulosa, 5 alfa que acumula cobertura.
SDL_GPUColorTargetBlendState MakeBlendState(int mode) {
    SDL_GPUColorTargetBlendState b{};
    if (mode == 2) return b;
    b.enable_blend = true;
    b.color_blend_op = SDL_GPU_BLENDOP_ADD;
    b.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    b.dst_color_blendfactor = mode == 1 ? SDL_GPU_BLENDFACTOR_ONE : SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    if (mode == 3) {
        b.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    }
    if (mode == 4) {  // luz sumada; lo de detras se atenua segun la transparencia de la nube
        b.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    }
    // El alfa del destino se mantiene en 1 para que las capturas sean opacas.
    b.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    b.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    // Salvo en el 5: sobre un fondo transparente (el editor) lo semitransparente tambien cuenta, o el
    // pelo que sobresale del cuerpo se borraria al pegar la imagen. Sobre alfa 1 se queda en 1.
    if (mode == 5) {
        b.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    }
    return b;
}

// Ruido que se repite sin costuras: la nube lo muestrea varias veces con escalas distintas.
std::vector<std::uint8_t> MakeNoiseVolume(int size) {
    std::vector<float> lattice(static_cast<std::size_t>(size) * size * size);
    std::uint32_t state = 0x1234ABCDu;
    for (float& v : lattice) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        v = static_cast<float>(state & 0xFFFF) / 65535.0f;
    }
    const auto at = [&](int x, int y, int z) {
        const int m = size - 1;
        return lattice[static_cast<std::size_t>(((z & m) * size + (y & m)) * size + (x & m))];
    };
    const auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };

    std::vector<float> sum(lattice.size(), 0.0f);
    float amplitude = 0.5f, total = 0.0f;
    for (int period = size / 4; period >= 2; period /= 2) {
        const float scale = 1.0f / static_cast<float>(period);
        const auto grid = [&](int i, int j, int k) { return at(i * period, j * period, k * period); };
        std::size_t index = 0;
        for (int z = 0; z < size; ++z) {
            for (int y = 0; y < size; ++y) {
                for (int x = 0; x < size; ++x, ++index) {
                    const int ix = x / period, iy = y / period, iz = z / period;
                    const float fx = static_cast<float>(x % period) * scale, fy = static_cast<float>(y % period) * scale, fz = static_cast<float>(z % period) * scale;
                    const float sx = fx * fx * (3.0f - 2.0f * fx), sy = fy * fy * (3.0f - 2.0f * fy), sz = fz * fz * (3.0f - 2.0f * fz);
                    const float low = lerp(lerp(grid(ix, iy, iz), grid(ix + 1, iy, iz), sx), lerp(grid(ix, iy + 1, iz), grid(ix + 1, iy + 1, iz), sx), sy);
                    const float high = lerp(lerp(grid(ix, iy, iz + 1), grid(ix + 1, iy, iz + 1), sx), lerp(grid(ix, iy + 1, iz + 1), grid(ix + 1, iy + 1, iz + 1), sx), sy);
                    sum[index] += lerp(low, high, sz) * amplitude;
                }
            }
        }
        total += amplitude;
        amplitude *= 0.5f;
    }
    std::vector<std::uint8_t> out(sum.size());
    for (std::size_t i = 0; i < sum.size(); ++i) out[i] = static_cast<std::uint8_t>(std::clamp(sum[i] / total, 0.0f, 1.0f) * 255.0f + 0.5f);
    return out;
}

// Las lamparas (PointLight) para mesh.hlsl, detras de los 20 floats de la sombra: cuantas hay y, de
// cada una, posicion y alcance (km) y color. Si hay de sobra, las que mas cerca pueden alumbrar algo.
void PackLamps(const FramePacket& f, float* uniforms) {
    std::vector<const PointLight*> chosen;
    chosen.reserve(f.pointLights.size());
    for (const PointLight& p : f.pointLights) chosen.push_back(&p);
    if (chosen.size() > static_cast<std::size_t>(kMaxPointLights)) {
        const auto reach = [](const PointLight* p) { return Length(p->viewPosition) - p->range - Length(p->viewAxis); };
        std::nth_element(chosen.begin(), chosen.begin() + kMaxPointLights, chosen.end(), [&](const PointLight* a, const PointLight* b) { return reach(a) < reach(b); });
        chosen.resize(static_cast<std::size_t>(kMaxPointLights));
    }
    const int lamps = static_cast<int>(chosen.size());
    uniforms[20] = static_cast<float>(lamps);
    uniforms[21] = static_cast<float>(f.post.detail);  // la luz de los shaders: con 2 o mas, reflejos de la sala
    for (int k = 0; k < lamps; ++k) {
        const PointLight& p = *chosen[static_cast<std::size_t>(k)];
        float* at = uniforms + 24 + 4 * k;
        at[0] = p.viewPosition.x;
        at[1] = p.viewPosition.y;
        at[2] = p.viewPosition.z;
        at[3] = p.range;
        float* tint = uniforms + 24 + 4 * kMaxPointLights + 4 * k;
        tint[0] = p.color.r;
        tint[1] = p.color.g;
        tint[2] = p.color.b;
        float* axis = uniforms + 24 + 8 * kMaxPointLights + 4 * k;  // luz de tubo: media longitud
        axis[0] = p.viewAxis.x;
        axis[1] = p.viewAxis.y;
        axis[2] = p.viewAxis.z;
    }
}

std::uint32_t MipCount(int width, int height) {
    std::uint32_t levels = 1;
    for (int size = std::max(width, height); size > 1; size /= 2) ++levels;
    return levels;
}

}  // namespace

SdlGpuBackend::~SdlGpuBackend() { Shutdown(); }

bool SdlGpuBackend::Initialize(SDL_Window* window, bool debugLayer) {
    device_ = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_DXIL, debugLayer, "direct3d12");
    if (!device_ && debugLayer) device_ = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_DXIL, false, "direct3d12");
    if (!device_) {
        lastError_ = std::string("SDL_CreateGPUDevice: ") + SDL_GetError();
        return false;
    }
    if (!SDL_ClaimWindowForGPUDevice(device_, window)) {
        lastError_ = std::string("SDL_ClaimWindowForGPUDevice: ") + SDL_GetError();
        return false;
    }
    window_ = window;

    SDL_GPUSamplerCreateInfo sampler{};
    sampler.min_filter = SDL_GPU_FILTER_LINEAR;
    sampler.mag_filter = SDL_GPU_FILTER_LINEAR;
    sampler.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    sampler.max_lod = 1000.0f;
    sampler.mip_lod_bias = kSpriteMipBias;
    sampler.address_mode_u = sampler.address_mode_v = sampler.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    clampSampler_ = SDL_CreateGPUSampler(device_, &sampler);
    sampler.mip_lod_bias = 0.0f;
    postSampler_ = SDL_CreateGPUSampler(device_, &sampler);
    sampler.address_mode_u = sampler.address_mode_v = sampler.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    repeatSampler_ = SDL_CreateGPUSampler(device_, &sampler);
    // Las chapas del casco se ven casi siempre de refilon: sin anisotropia se emborronan.
    sampler.enable_anisotropy = true;
    sampler.max_anisotropy = 8.0f;
    meshSampler_ = SDL_CreateGPUSampler(device_, &sampler);
    sampler.enable_anisotropy = false;
    sampler.max_anisotropy = 0.0f;
    sampler.min_filter = sampler.mag_filter = SDL_GPU_FILTER_NEAREST;
    sampler.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    sampler.address_mode_u = sampler.address_mode_v = sampler.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    pointSampler_ = SDL_CreateGPUSampler(device_, &sampler);
    if (!clampSampler_ || !postSampler_ || !repeatSampler_ || !pointSampler_ || !meshSampler_) {
        lastError_ = std::string("SDL_CreateGPUSampler: ") + SDL_GetError();
        return false;
    }

    if (!CreatePipelines() || !CreateNoiseVolume()) return false;

    // Texturas integradas: blanco liso y halo suave.
    const std::uint32_t white = 0xFFFFFFFFu;
    if (UploadTexture(&white, 1, 1, 4, false) != kWhiteTexture) return false;

    constexpr int kGlowSize = 128;
    std::vector<std::uint32_t> glow(kGlowSize * kGlowSize);
    for (int y = 0; y < kGlowSize; ++y) {
        for (int x = 0; x < kGlowSize; ++x) {
            const float dx = (static_cast<float>(x) + 0.5f) / kGlowSize * 2.0f - 1.0f;
            const float dy = (static_cast<float>(y) + 0.5f) / kGlowSize * 2.0f - 1.0f;
            const float fall = std::max(0.0f, 1.0f - std::sqrt(dx * dx + dy * dy));
            const auto alpha = static_cast<std::uint32_t>(fall * fall * 255.0f + 0.5f);
            glow[static_cast<std::size_t>(y) * kGlowSize + x] = 0x00FFFFFFu | (alpha << 24);
        }
    }
    if (UploadTexture(glow.data(), kGlowSize, kGlowSize, kGlowSize * 4, true) != kGlowTexture) return false;

    // Anillo fino con el borde exterior nitido: la onda de choque de las explosiones.
    constexpr int kRingSize = 256;
    std::vector<std::uint32_t> ring(kRingSize * kRingSize);
    for (int y = 0; y < kRingSize; ++y) {
        for (int x = 0; x < kRingSize; ++x) {
            const float dx = (static_cast<float>(x) + 0.5f) / kRingSize * 2.0f - 1.0f;
            const float dy = (static_cast<float>(y) + 0.5f) / kRingSize * 2.0f - 1.0f;
            const float r = std::sqrt(dx * dx + dy * dy);
            const float outer = std::clamp((0.97f - r) / 0.02f, 0.0f, 1.0f);
            const float inner = std::clamp((r - 0.78f) / 0.19f, 0.0f, 1.0f);
            const auto alpha = static_cast<std::uint32_t>(outer * inner * inner * inner * 255.0f + 0.5f);
            ring[static_cast<std::size_t>(y) * kRingSize + x] = 0x00FFFFFFu | (alpha << 24);
        }
    }
    if (UploadTexture(ring.data(), kRingSize, kRingSize, kRingSize * 4, true) != kRingTexture) return false;

    // Mapas por defecto de una malla sin los suyos: relieve plano y un material mate, sin metal.
    // Sin mapa horneado: relieve plano, nada tapa y ninguna arista (R, G, B = oclusion, A = arista).
    const std::uint32_t flat = 0xFFFF8080u, plain = 0xFF008CFFu, unbaked = 0x00FF8080u;  // ABGR: (128,128,255) y (255,140,0)
    flatNormal_ = UploadTexture(&flat, 1, 1, 4, false);
    plainOrm_ = UploadTexture(&plain, 1, 1, 4, false);
    plainBake_ = UploadTexture(&unbaked, 1, 1, 4, false);
    if (flatNormal_ == kNoTexture || plainOrm_ == kNoTexture || plainBake_ == kNoTexture) return false;

    // El cubemap del entorno (DrawEnvironment). Sin el no se pueden dibujar mallas.
    SDL_GPUTextureCreateInfo env{};
    env.type = SDL_GPU_TEXTURETYPE_CUBE;
    env.format = kSceneFormat;
    env.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    env.width = env.height = kEnvSize;
    env.layer_count_or_depth = 6;
    env.num_levels = kEnvLevels;
    envCube_ = SDL_CreateGPUTexture(device_, &env);
    if (!envCube_) {
        lastError_ = std::string("Cubemap del entorno: ") + SDL_GetError();
        return false;
    }
    return true;
}

void SdlGpuBackend::SetTextureMaps(TextureId color, TextureId normal, TextureId orm) {
    if (color >= textures_.size()) return;
    if (textureMaps_.size() <= color) textureMaps_.resize(color + 1, {kNoTexture, kNoTexture});
    textureMaps_[color] = {normal, orm};
}

void SdlGpuBackend::Shutdown() {
    if (!device_) return;
    SDL_WaitForGPUIdle(device_);

    for (SDL_GPUTexture* t : textures_) SDL_ReleaseGPUTexture(device_, t);  // con las vistas y la interfaz
    textures_.clear();
    for (View& v : views_) {
        if (v.depth) SDL_ReleaseGPUTexture(device_, v.depth);
        if (v.premultiplied) SDL_ReleaseGPUTexture(device_, v.premultiplied);
        ReleaseCensorTargets(v.censor);
        v = View{};
    }
    for (SDL_GPUGraphicsPipeline** p : {&censorMaskPipeline_, &censorSourcePipeline_, &censorBlurPipeline_}) {
        if (*p) SDL_ReleaseGPUGraphicsPipeline(device_, *p);
        *p = nullptr;
    }
    hudId_ = kNoTexture;
    if (meshGlowPipeline_) SDL_ReleaseGPUGraphicsPipeline(device_, meshGlowPipeline_);
    meshGlowPipeline_ = nullptr;
    if (meshSoftPipeline_) SDL_ReleaseGPUGraphicsPipeline(device_, meshSoftPipeline_);
    meshSoftPipeline_ = nullptr;
    if (meshFurPipeline_) SDL_ReleaseGPUGraphicsPipeline(device_, meshFurPipeline_);
    meshFurPipeline_ = nullptr;
    ReleaseTargets();
    if (noiseVolume_) SDL_ReleaseGPUTexture(device_, noiseVolume_);
    noiseVolume_ = nullptr;
    for (const GpuMesh& m : meshes_) {
        if (m.vertices) SDL_ReleaseGPUBuffer(device_, m.vertices);
        if (m.indices) SDL_ReleaseGPUBuffer(device_, m.indices);
    }
    meshes_.clear();
    freeMeshes_.clear();
    if (spriteBuffer_) SDL_ReleaseGPUBuffer(device_, spriteBuffer_);
    if (lineBuffer_) SDL_ReleaseGPUBuffer(device_, lineBuffer_);
    if (sphereBuffer_) SDL_ReleaseGPUBuffer(device_, sphereBuffer_);
    if (meshBuffer_) SDL_ReleaseGPUBuffer(device_, meshBuffer_);
    if (uploadBuffer_) SDL_ReleaseGPUTransferBuffer(device_, uploadBuffer_);
    for (SDL_GPUSampler* s : {clampSampler_, postSampler_, repeatSampler_, pointSampler_, meshSampler_})
        if (s) SDL_ReleaseGPUSampler(device_, s);
    if (shadowMap_) SDL_ReleaseGPUTexture(device_, shadowMap_);
    shadowMap_ = nullptr;
    if (envCube_) SDL_ReleaseGPUTexture(device_, envCube_);
    envCube_ = nullptr;
    if (envPipeline_) SDL_ReleaseGPUGraphicsPipeline(device_, envPipeline_);
    envPipeline_ = nullptr;
    if (taaPipeline_) SDL_ReleaseGPUGraphicsPipeline(device_, taaPipeline_);
    taaPipeline_ = nullptr;
    if (aoPipeline_) SDL_ReleaseGPUGraphicsPipeline(device_, aoPipeline_);
    aoPipeline_ = nullptr;
    if (unpremultiplyPipeline_) SDL_ReleaseGPUGraphicsPipeline(device_, unpremultiplyPipeline_);
    unpremultiplyPipeline_ = nullptr;
    for (SDL_GPUTexture* t : {bakeColor_, bakeSlope_, bakeDummy_})
        if (t) SDL_ReleaseGPUTexture(device_, t);
    bakeColor_ = bakeSlope_ = bakeDummy_ = nullptr;
    if (bakeSampler_) SDL_ReleaseGPUSampler(device_, bakeSampler_);
    bakeSampler_ = nullptr;
    if (bakePipeline_) SDL_ReleaseGPUGraphicsPipeline(device_, bakePipeline_);
    bakePipeline_ = nullptr;
    bakeTextureWidth_ = 0;
    if (rootPipeline_) SDL_ReleaseGPUGraphicsPipeline(device_, rootPipeline_);
    rootPipeline_ = nullptr;
    for (SDL_GPUTexture*& t : rootSlots_) {
        if (t) SDL_ReleaseGPUTexture(device_, t);
        t = nullptr;
    }
    for (SDL_GPUTransferBuffer** t : {&rootDownload_, &rootUpload_}) {
        if (*t) SDL_ReleaseGPUTransferBuffer(device_, *t);
        *t = nullptr;
    }
    for (SDL_GPUBuffer** b : {&rootGrid_, &rootGridDummy_}) {
        if (*b) SDL_ReleaseGPUBuffer(device_, *b);
        *b = nullptr;
    }
    rootGridCapacity_ = rootUploadCapacity_ = 0;
    rootReady_ = false;
    if (localPipeline_) SDL_ReleaseGPUGraphicsPipeline(device_, localPipeline_);
    localPipeline_ = nullptr;
    for (SDL_GPUTexture** t : {&localColor_, &localSlope_}) {
        if (*t) SDL_ReleaseGPUTexture(device_, *t);
        *t = nullptr;
    }
    localShown_ = localJob_ = LocalTile{};
    localRows_ = -1;
    if (groundFence_) {
        SDL_WaitForGPUFences(device_, true, &groundFence_, 1);
        SDL_ReleaseGPUFence(device_, groundFence_);
        groundFence_ = nullptr;
    }
    if (groundJob_.valid()) groundJob_.wait();
    if (groundDownload_) SDL_ReleaseGPUTransferBuffer(device_, groundDownload_);
    groundDownload_ = nullptr;
    groundWanted_ = false;
    if (cloudPipeline_) SDL_ReleaseGPUGraphicsPipeline(device_, cloudPipeline_);
    cloudPipeline_ = nullptr;
    if (cloudTile_) SDL_ReleaseGPUTexture(device_, cloudTile_);
    cloudTile_ = nullptr;
    cloudShown_ = cloudJob_ = LocalTile{};
    cloudRows_ = -1;
    cloudReady_ = false;
    for (SDL_GPUGraphicsPipeline* p : {shadowPipeline_, alphaPipeline_, additivePipeline_, softAlphaPipeline_, softAdditivePipeline_, linePipeline_, skyPipeline_, spherePipeline_, starHaloPipeline_, flarePipeline_, miniaturePipeline_, starCoronaPipeline_, meshPipeline_, meshTwoSidedPipeline_,
                                       nebulaPipeline_, nebulaBlendPipeline_, blackHolePipeline_, bloomDownPipeline_, bloomUpPipeline_, compositePipeline_, hologramPipeline_})
        if (p) SDL_ReleaseGPUGraphicsPipeline(device_, p);
    for (const PostEffect& e : effects_)
        if (e.pipeline) SDL_ReleaseGPUGraphicsPipeline(device_, e.pipeline);
    effects_.clear();

    if (window_) SDL_ReleaseWindowFromGPUDevice(device_, window_);
    SDL_DestroyGPUDevice(device_);

    device_ = nullptr;
    window_ = nullptr;
    spriteBuffer_ = lineBuffer_ = sphereBuffer_ = meshBuffer_ = nullptr;
    uploadBuffer_ = nullptr;
    clampSampler_ = postSampler_ = repeatSampler_ = pointSampler_ = meshSampler_ = nullptr;
    textureMaps_.clear();
    shadowPipeline_ = nullptr;
    alphaPipeline_ = additivePipeline_ = softAlphaPipeline_ = softAdditivePipeline_ = linePipeline_ = skyPipeline_ = spherePipeline_ = starHaloPipeline_ = flarePipeline_ = miniaturePipeline_ = starCoronaPipeline_ = meshPipeline_ = meshTwoSidedPipeline_ = nullptr;
    nebulaPipeline_ = nebulaBlendPipeline_ = blackHolePipeline_ = bloomDownPipeline_ = bloomUpPipeline_ = compositePipeline_ = hologramPipeline_ = nullptr;
    spriteCapacity_ = lineCapacity_ = sphereCapacity_ = meshCapacity_ = uploadCapacity_ = 0;
}

int SdlGpuBackend::TargetFormat() const { return static_cast<int>(kTargetFormat); }

std::string SdlGpuBackend::DriverName() const { return device_ ? SDL_GetGPUDeviceDriver(device_) : ""; }

bool SdlGpuBackend::SetVsync(bool enabled) {
    const SDL_GPUPresentMode mode = enabled ? SDL_GPU_PRESENTMODE_VSYNC : SDL_GPU_PRESENTMODE_IMMEDIATE;
    if (!device_ || !SDL_WindowSupportsGPUPresentMode(device_, window_, mode)) return false;
    return SDL_SetGPUSwapchainParameters(device_, window_, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode);
}

SDL_GPUGraphicsPipeline* SdlGpuBackend::CreatePipeline(const PipelineDesc& d) {
    SDL_GPUShaderCreateInfo info{};
    info.format = SDL_GPU_SHADERFORMAT_DXIL;
    info.code = d.vs;
    info.code_size = d.vsSize;
    info.entrypoint = "main";
    info.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    info.num_uniform_buffers = static_cast<Uint32>(d.vsUniforms);
    info.num_storage_buffers = static_cast<Uint32>(d.vsStorage);
    info.num_samplers = static_cast<Uint32>(d.vsSamplers);
    SDL_GPUShader* vertex = SDL_CreateGPUShader(device_, &info);

    SDL_GPUShaderCreateInfo finfo{};
    finfo.format = SDL_GPU_SHADERFORMAT_DXIL;
    finfo.code = d.fs;
    finfo.code_size = d.fsSize;
    finfo.entrypoint = "main";
    finfo.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    finfo.num_samplers = static_cast<Uint32>(d.fsSamplers);
    finfo.num_uniform_buffers = static_cast<Uint32>(d.fsUniforms);
    finfo.num_storage_buffers = static_cast<Uint32>(d.fsStorage);
    SDL_GPUShader* fragment = SDL_CreateGPUShader(device_, &finfo);

    SDL_GPUGraphicsPipeline* pipeline = nullptr;
    if (vertex && fragment) {
        SDL_GPUColorTargetDescription color{};
        color.format = static_cast<SDL_GPUTextureFormat>(d.format);
        color.blend_state = MakeBlendState(static_cast<int>(d.blend));

        SDL_GPUGraphicsPipelineCreateInfo p{};
        p.vertex_shader = vertex;
        p.fragment_shader = fragment;
        p.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        p.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        p.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        p.target_info.color_target_descriptions = &color;
        p.target_info.num_color_targets = 1;
        if (d.depth != DepthMode::None) {
            p.target_info.has_depth_stencil_target = true;
            p.target_info.depth_stencil_format = kDepthFormat;
            p.depth_stencil_state.enable_depth_test = d.depth != DepthMode::Ignore;
            p.depth_stencil_state.enable_depth_write = d.depth == DepthMode::TestAndWrite;
            p.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_GREATER_OR_EQUAL;  // Z invertida
        }

        SDL_GPUVertexBufferDescription buffer{};
        SDL_GPUVertexAttribute attributes[6]{};
        if (d.meshInput) {
            buffer.slot = 0;
            buffer.pitch = sizeof(MeshVertex);
            buffer.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
            attributes[0] = {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, static_cast<Uint32>(offsetof(MeshVertex, position))};
            attributes[1] = {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, static_cast<Uint32>(offsetof(MeshVertex, normal))};
            attributes[2] = {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(MeshVertex, u))};
            attributes[3] = {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(MeshVertex, u2))};
            attributes[4] = {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, static_cast<Uint32>(offsetof(MeshVertex, boneIndices))};  // piel: mesh.hlsl
            attributes[5] = {5, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, static_cast<Uint32>(offsetof(MeshVertex, boneWeights))};
            p.vertex_input_state.vertex_buffer_descriptions = &buffer;
            p.vertex_input_state.num_vertex_buffers = 1;
            p.vertex_input_state.vertex_attributes = attributes;
            p.vertex_input_state.num_vertex_attributes = 6;
            p.rasterizer_state.cull_mode = d.twoSided ? SDL_GPU_CULLMODE_NONE : SDL_GPU_CULLMODE_BACK;
            p.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        }
        pipeline = SDL_CreateGPUGraphicsPipeline(device_, &p);
    }
    if (!pipeline) lastError_ = std::string("Pipeline: ") + SDL_GetError();

    if (vertex) SDL_ReleaseGPUShader(device_, vertex);
    if (fragment) SDL_ReleaseGPUShader(device_, fragment);
    return pipeline;
}

// PSSphereBake: un triangulo que cubre la textura y escribe dos destinos, el color (RGBA8) y la pendiente (RG16F).
SDL_GPUGraphicsPipeline* SdlGpuBackend::CreateBakePipeline() {
    SDL_GPUShaderCreateInfo info{};
    info.format = SDL_GPU_SHADERFORMAT_DXIL;
    info.code = gVsPost;
    info.code_size = sizeof(gVsPost);
    info.entrypoint = "main";
    info.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    SDL_GPUShader* vertex = SDL_CreateGPUShader(device_, &info);
    SDL_GPUShaderCreateInfo finfo{};
    finfo.format = SDL_GPU_SHADERFORMAT_DXIL;
    finfo.code = gPsSphereBake;
    finfo.code_size = sizeof(gPsSphereBake);
    finfo.entrypoint = "main";
    finfo.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    finfo.num_samplers = 5;          // horneado, baldosa local y sus nubes: van antes de los buffers en sphere.hlsl
    finfo.num_uniform_buffers = 2;   // SphereCB y BakeCB
    finfo.num_storage_buffers = 2;   // las esferas y la rejilla de raices (Rock la declara aunque aqui no la lea)
    SDL_GPUShader* fragment = SDL_CreateGPUShader(device_, &finfo);
    SDL_GPUGraphicsPipeline* pipeline = nullptr;
    if (vertex && fragment) {
        SDL_GPUColorTargetDescription targets[2]{};
        targets[0].format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        targets[0].blend_state = MakeBlendState(static_cast<int>(Blend::Opaque));
        targets[1].format = SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT;
        targets[1].blend_state = MakeBlendState(static_cast<int>(Blend::Opaque));
        SDL_GPUGraphicsPipelineCreateInfo p{};
        p.vertex_shader = vertex;
        p.fragment_shader = fragment;
        p.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        p.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        p.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        p.target_info.color_target_descriptions = targets;
        p.target_info.num_color_targets = 2;
        pipeline = SDL_CreateGPUGraphicsPipeline(device_, &p);
    }
    if (!pipeline) lastError_ = std::string("Pipeline del horneado: ") + SDL_GetError();
    if (vertex) SDL_ReleaseGPUShader(device_, vertex);
    if (fragment) SDL_ReleaseGPUShader(device_, fragment);
    return pipeline;
}

// PSRootSegments: un triangulo que cubre la textura de huecos y escribe los dos extremos de cada tramo (RGBA32F).
SDL_GPUGraphicsPipeline* SdlGpuBackend::CreateRootPipeline() {
    SDL_GPUShaderCreateInfo info{};
    info.format = SDL_GPU_SHADERFORMAT_DXIL;
    info.code = gVsPost;
    info.code_size = sizeof(gVsPost);
    info.entrypoint = "main";
    info.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    SDL_GPUShader* vertex = SDL_CreateGPUShader(device_, &info);
    SDL_GPUShaderCreateInfo finfo{};
    finfo.format = SDL_GPU_SHADERFORMAT_DXIL;
    finfo.code = gPsRootSegments;
    finfo.code_size = sizeof(gPsRootSegments);
    finfo.entrypoint = "main";
    finfo.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    finfo.num_uniform_buffers = 2;   // SphereCB (sin usar) y BakeCB, que trae la semilla
    SDL_GPUShader* fragment = SDL_CreateGPUShader(device_, &finfo);
    SDL_GPUGraphicsPipeline* pipeline = nullptr;
    if (vertex && fragment) {
        SDL_GPUColorTargetDescription targets[2]{};
        for (SDL_GPUColorTargetDescription& t : targets) {
            t.format = SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
            t.blend_state = MakeBlendState(static_cast<int>(Blend::Opaque));
        }
        SDL_GPUGraphicsPipelineCreateInfo p{};
        p.vertex_shader = vertex;
        p.fragment_shader = fragment;
        p.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        p.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        p.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        p.target_info.color_target_descriptions = targets;
        p.target_info.num_color_targets = 2;
        pipeline = SDL_CreateGPUGraphicsPipeline(device_, &p);
    }
    if (!pipeline) lastError_ = std::string("Pipeline de las raices: ") + SDL_GetError();
    if (vertex) SDL_ReleaseGPUShader(device_, vertex);
    if (fragment) SDL_ReleaseGPUShader(device_, fragment);
    return pipeline;
}

SDL_GPUGraphicsPipeline* SdlGpuBackend::CreateShadowPipeline() {
    SDL_GPUShaderCreateInfo info{};
    info.format = SDL_GPU_SHADERFORMAT_DXIL;
    info.code = gVsMesh;
    info.code_size = sizeof(gVsMesh);
    info.entrypoint = "main";
    info.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    info.num_uniform_buffers = 1;
    info.num_storage_buffers = 1;
    SDL_GPUShader* vertex = SDL_CreateGPUShader(device_, &info);
    SDL_GPUShaderCreateInfo finfo{};
    finfo.format = SDL_GPU_SHADERFORMAT_DXIL;
    finfo.code = gPsShadow;
    finfo.code_size = sizeof(gPsShadow);
    finfo.entrypoint = "main";
    finfo.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    SDL_GPUShader* fragment = SDL_CreateGPUShader(device_, &finfo);

    SDL_GPUGraphicsPipeline* pipeline = nullptr;
    if (vertex && fragment) {
        SDL_GPUGraphicsPipelineCreateInfo p{};
        p.vertex_shader = vertex;
        p.fragment_shader = fragment;
        p.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        p.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        p.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;  // las dos caras tapan la luz
        p.target_info.num_color_targets = 0;
        p.target_info.has_depth_stencil_target = true;
        p.target_info.depth_stencil_format = kDepthFormat;
        p.depth_stencil_state.enable_depth_test = true;
        p.depth_stencil_state.enable_depth_write = true;
        p.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_GREATER_OR_EQUAL;  // mas alto = mas cerca de la luz
        SDL_GPUVertexBufferDescription buffer{};
        buffer.slot = 0;
        buffer.pitch = sizeof(MeshVertex);
        buffer.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        SDL_GPUVertexAttribute attributes[6]{};
        attributes[0] = {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, static_cast<Uint32>(offsetof(MeshVertex, position))};
        attributes[1] = {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, static_cast<Uint32>(offsetof(MeshVertex, normal))};
        attributes[2] = {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(MeshVertex, u))};
        attributes[3] = {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(MeshVertex, u2))};
        attributes[4] = {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, static_cast<Uint32>(offsetof(MeshVertex, boneIndices))};  // piel: mesh.hlsl
        attributes[5] = {5, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, static_cast<Uint32>(offsetof(MeshVertex, boneWeights))};
        p.vertex_input_state.vertex_buffer_descriptions = &buffer;
        p.vertex_input_state.num_vertex_buffers = 1;
        p.vertex_input_state.vertex_attributes = attributes;
        p.vertex_input_state.num_vertex_attributes = 6;
        pipeline = SDL_CreateGPUGraphicsPipeline(device_, &p);
    }
    if (!pipeline) lastError_ = std::string("Pipeline de sombras: ") + SDL_GetError();
    if (vertex) SDL_ReleaseGPUShader(device_, vertex);
    if (fragment) SDL_ReleaseGPUShader(device_, fragment);
    return pipeline;
}

bool SdlGpuBackend::DrawShadowMap(SDL_GPUCommandBuffer* cmd, const FramePacket& f, float* out) {
    constexpr Uint32 kShadowSize = 2048;
    if (!shadows_) return false;
    // Lo que proyecta sombra: la propia nave y lo que lleva montado (las mallas de primer plano).
    Vec3f lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
    Vec3f toLight{0, 0, 0};
    float power = 0.0f;
    bool any = false;
    for (const MeshBatch& b : f.meshBatches) {
        if (!b.foreground || b.mesh >= meshes_.size() || !meshes_[b.mesh].vertices) continue;
        for (std::uint32_t k = b.first; k < b.first + b.count && k < f.meshes.size(); ++k) {
            const MeshInstance& m = f.meshes[k];
            const float r = meshes_[b.mesh].radius * m.scale * std::max({1.0f, m.stretchX, m.stretchY});
            lo = {std::min(lo.x, m.viewPosition.x - r), std::min(lo.y, m.viewPosition.y - r), std::min(lo.z, m.viewPosition.z - r)};
            hi = {std::max(hi.x, m.viewPosition.x + r), std::max(hi.y, m.viewPosition.y + r), std::max(hi.z, m.viewPosition.z + r)};
            if (!any) {
                toLight = m.lightDirection;
                power = std::max({m.lightColor.r, m.lightColor.g, m.lightColor.b});
            }
            any = true;
        }
    }
    if (!any || power < 0.01f || Length(toLight) < 0.5f || !shadowPipeline_) return false;
    if (!shadowMap_) {
        SDL_GPUTextureCreateInfo info{};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = kDepthFormat;
        info.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
        info.width = info.height = kShadowSize;
        info.layer_count_or_depth = 1;
        info.num_levels = 1;
        shadowMap_ = SDL_CreateGPUTexture(device_, &info);
        if (!shadowMap_) return false;
    }

    // Caja ortogonal mirando desde la estrella que abarca toda la nave.
    const Vec3f l = Normalize(toLight);
    const Vec3f reference = std::fabs(l.y) < 0.9f ? Vec3f{0, 1, 0} : Vec3f{1, 0, 0};
    const Vec3f u = Normalize(Cross(reference, l));
    const Vec3f v = Cross(l, u);
    const Vec3f c = (lo + hi) * 0.5f;
    const float radius = std::max(Length(hi - lo) * 0.5f * 1.02f, 1e-6f);
    Mat4f m;  // m[columna][fila]
    const Vec3f rows[3] = {u * (1.0f / radius), v * (1.0f / radius), l * (0.5f / radius)};
    const float offsets[3] = {-Dot(u, c) / radius, -Dot(v, c) / radius, 0.5f - 0.5f * Dot(l, c) / radius};
    for (int r = 0; r < 3; ++r) {
        m.m[0][r] = rows[r].x;
        m.m[1][r] = rows[r].y;
        m.m[2][r] = rows[r].z;
        m.m[3][r] = offsets[r];
    }
    m.m[3][3] = 1.0f;

    SDL_GPUDepthStencilTargetInfo depth{};
    depth.texture = shadowMap_;
    depth.clear_depth = 0.0f;
    depth.load_op = SDL_GPU_LOADOP_CLEAR;
    depth.store_op = SDL_GPU_STOREOP_STORE;
    depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    depth.cycle = true;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, nullptr, 0, &depth);
    SDL_BindGPUGraphicsPipeline(pass, shadowPipeline_);
    SDL_BindGPUVertexStorageBuffers(pass, 0, &meshBuffer_, 1);
    FrameUniforms frame{};
    frame.projection = m;
    frame.viewportW = frame.viewportH = static_cast<float>(kShadowSize);
    for (const MeshBatch& b : f.meshBatches) {
        if (!b.foreground || b.mesh >= meshes_.size() || !meshes_[b.mesh].vertices) continue;
        const GpuMesh& mesh = meshes_[b.mesh];
        frame.firstInstance = b.first;
        SDL_PushGPUVertexUniformData(cmd, 0, &frame, sizeof(frame));
        SDL_GPUBufferBinding vertices{mesh.vertices, 0};
        SDL_GPUBufferBinding indices{mesh.indices, 0};
        SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
        SDL_BindGPUIndexBuffer(pass, &indices, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        SDL_DrawGPUIndexedPrimitives(pass, mesh.indexCount, b.count, 0, 0, 0);
    }
    SDL_EndGPURenderPass(pass);

    std::memcpy(out, &m.m[0][0], sizeof(float) * 16);
    const float texelKm = 2.0f * radius / static_cast<float>(kShadowSize);
    out[16] = 1.0f;
    out[17] = 1.0f / static_cast<float>(kShadowSize);
    out[18] = texelKm * 2.0f * 0.5f / radius;  // dos texeles de margen, en unidades de profundidad
    out[19] = texelKm * 1.5f;                  // se mira un poco fuera de la superficie
    return true;
}

bool SdlGpuBackend::DrawEnvironment(SDL_GPUCommandBuffer* cmd, const FramePacket& f) {
    if (!environment_ || !envCube_ || !envPipeline_) return false;
    EnvUniforms u{};
    u.cameraToWorld = InverseAffine(f.viewRotation);
    const bool sky = f.skyTexture != kNoTexture && f.skyTexture < textures_.size();
    u.skyTint = f.skyTint;
    u.skyTint.a = sky ? 1.0f : 0.0f;
    // Dentro de una nebulosa la niebla tapa casi todo el cielo: lo lejano apenas se ve.
    const Color fog = FogTint(f);
    u.fog = {fog.r, fog.g, fog.b, f.fogDistance > 0.0f ? 0.85f : 0.0f};
    u.clear = f.clearColor;
    int stars = 0;
    for (const StarLight& s : f.starLights) {
        if (stars >= kEnvStars || s.corona <= 0.0f) continue;  // un agujero negro no ilumina la niebla
        const float d = Length(s.viewCenter);
        if (d <= 0.0f) continue;
        float* dir = u.starDir[stars];
        dir[0] = s.viewCenter.x / d;
        dir[1] = s.viewCenter.y / d;
        dir[2] = s.viewCenter.z / d;
        float* c = u.starColor[stars];
        c[0] = s.color.r;
        c[1] = s.color.g;
        c[2] = s.color.b;
        c[3] = s.strength;
        ++stars;
    }
    int planets = 0;
    for (const AtmosphereLight& a : f.atmospheres) {
        if (planets >= kEnvPlanets) break;
        float* centre = u.planetCenter[planets];
        centre[0] = a.viewCenter.x;
        centre[1] = a.viewCenter.y;
        centre[2] = a.viewCenter.z;
        centre[3] = a.radius;
        float* c = u.planetColor[planets];
        c[0] = a.color.r;
        c[1] = a.color.g;
        c[2] = a.color.b;
        c[3] = a.color.a;
        float* sun = u.planetSun[planets];
        sun[0] = a.sunDirection.x;
        sun[1] = a.sunDirection.y;
        sun[2] = a.sunDirection.z;
        ++planets;
    }
    u.stars = static_cast<float>(stars);
    u.planets = static_cast<float>(planets);
    // Lo que cae en el encuadre sale de la imagen anterior, si la hay y es de este tamano.
    u.history = envHistory_ && scene_ && depth_ ? 1.0f : 0.0f;
    u.screen[0] = f.focalPx / static_cast<float>(std::max(f.width, 1));
    u.screen[1] = f.focalPx / static_cast<float>(std::max(f.height, 1));
    u.screen[2] = f.nearZ;
    SpendSamplers(18);
    SDL_GPUTexture* previous = u.history > 0.5f ? scene_ : textures_[kWhiteTexture];
    SDL_GPUTexture* previousDepth = u.history > 0.5f ? depth_ : textures_[kWhiteTexture];
    const SDL_GPUTextureSamplerBinding bindings[3] = {{textures_[sky ? f.skyTexture : kWhiteTexture], repeatSampler_}, {previous, postSampler_}, {previousDepth, pointSampler_}};
    for (int face = 0; face < 6; ++face) {
        SDL_GPUColorTargetInfo color{};
        color.texture = envCube_;
        color.layer_or_depth_plane = static_cast<Uint32>(face);
        color.mip_level = 0;
        color.load_op = SDL_GPU_LOADOP_DONT_CARE;
        color.store_op = SDL_GPU_STOREOP_STORE;
        color.cycle = face == 0;  // el fotograma anterior puede estar leyendolo todavia
        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &color, 1, nullptr);
        u.face = static_cast<float>(face);
        SDL_PushGPUFragmentUniformData(cmd, 0, &u, sizeof(u));
        SDL_BindGPUGraphicsPipeline(pass, envPipeline_);
        SDL_BindGPUFragmentSamplers(pass, 0, bindings, 3);
        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        SDL_EndGPURenderPass(pass);
    }
    // Mips por promedio: cada nivel, el doble de borroso. Es lo que lee un material mas rugoso.
    SDL_GenerateMipmapsForGPUTexture(cmd, envCube_);
    return true;
}

bool SdlGpuBackend::CreatePipelines() {
    const int scene = static_cast<int>(kSceneFormat), target = static_cast<int>(kTargetFormat);
    const auto make = [&](const unsigned char* vs, std::size_t vsSize, int vsUniforms, int vsStorage, const unsigned char* fs, std::size_t fsSize,
                          int samplers, int fsUniforms, int fsStorage, Blend blend, DepthMode depth, int format, bool mesh = false, bool twoSided = false) {
        return CreatePipeline({vs, vsSize, vsUniforms, vsStorage, fs, fsSize, samplers, fsUniforms, fsStorage, blend, depth, format, mesh, twoSided});
    };
#define EPS_CODE(name) name, sizeof(name)
    alphaPipeline_ = make(EPS_CODE(gVsSprite), 2, 1, EPS_CODE(gPsTextured), 1, 0, 0, Blend::Alpha, DepthMode::Test, scene);
    additivePipeline_ = make(EPS_CODE(gVsSprite), 2, 1, EPS_CODE(gPsTextured), 1, 0, 0, Blend::Additive, DepthMode::Test, scene);
    // Los sprites del mundo leen la profundidad como textura y se funden con lo que tapan: van en un
    // pase sin profundidad enlazada.
    softAlphaPipeline_ = make(EPS_CODE(gVsSprite), 2, 1, EPS_CODE(gPsSoftSprite), 2, 1, 0, Blend::Alpha, DepthMode::None, scene);
    softAdditivePipeline_ = make(EPS_CODE(gVsSprite), 2, 1, EPS_CODE(gPsSoftSprite), 2, 1, 0, Blend::Additive, DepthMode::None, scene);
    linePipeline_ = make(EPS_CODE(gVsLine), 2, 2, EPS_CODE(gPsLine), 0, 0, 0, Blend::Additive, DepthMode::Test, scene);
    skyPipeline_ = make(EPS_CODE(gVsFullscreen), 0, 0, EPS_CODE(gPsSky), 1, 1, 0, Blend::Alpha, DepthMode::Ignore, scene);
    // Las tuberias de sphere.hlsl llevan las dos texturas del horneado (color y pendiente) antes del buffer.
    // Y dos buffers: las esferas y la rejilla de las raices de Europa (RootGrid.h).
    spherePipeline_ = make(EPS_CODE(gVsSphere), 1, 1, EPS_CODE(gPsSphere), 5, 3, 2, Blend::Alpha, DepthMode::TestAndWrite, scene);
    starHaloPipeline_ = make(EPS_CODE(gVsSphere), 1, 1, EPS_CODE(gPsStarHalo), 5, 1, 1, Blend::Additive, DepthMode::Test, scene);
    // El vertex shader lee la profundidad para saber cuanto de la estrella esta tapado.
    flarePipeline_ = CreatePipeline({EPS_CODE(gVsFlare), 1, 0, EPS_CODE(gPsFlare), 0, 1, 0, Blend::One, DepthMode::None, scene, false, false, 1});
    miniaturePipeline_ = make(EPS_CODE(gVsSphere), 1, 1, EPS_CODE(gPsSphere), 5, 3, 2, Blend::Alpha, DepthMode::TestAndWrite, target);
    starCoronaPipeline_ = make(EPS_CODE(gVsPost), 0, 0, EPS_CODE(gPsStarCorona), 1, 1, 0, Blend::Additive, DepthMode::None, target);
    // Mallas: color, relieve, ORM y el mapa de sombras; un uniform con su matriz.
    meshPipeline_ = make(EPS_CODE(gVsMesh), 1, 1, EPS_CODE(gPsMesh), 6, 1, 0, Blend::Opaque, DepthMode::TestAndWrite, scene, true);
    meshTwoSidedPipeline_ = make(EPS_CODE(gVsMesh), 1, 1, EPS_CODE(gPsMesh), 6, 1, 0, Blend::Opaque, DepthMode::TestAndWrite, scene, true, true);
    meshGlowPipeline_ = make(EPS_CODE(gVsMesh), 1, 1, EPS_CODE(gPsMesh), 6, 1, 0, Blend::One, DepthMode::Test, scene, true, true);
    // Cejas y pestanas: su alfa difumina el borde sobre la piel ya pintada; prueban la profundidad sin escribirla.
    meshSoftPipeline_ = make(EPS_CODE(gVsMesh), 1, 1, EPS_CODE(gPsMeshSoft), 6, 1, 0, Blend::Cover, DepthMode::Test, scene, true, true);
    shadowPipeline_ = CreateShadowPipeline();
    meshFurPipeline_ = make(EPS_CODE(gVsMesh), 1, 1, EPS_CODE(gPsMeshSoft), 6, 1, 0, Blend::Cover, DepthMode::TestAndWrite, scene, true, true);
    censorMaskPipeline_ = CreateCensorMaskPipeline();
    censorSourcePipeline_ = make(EPS_CODE(gVsPost), 0, 0, EPS_CODE(gPsCensorSource), 2, 0, 0, Blend::Opaque, DepthMode::None, scene);
    censorBlurPipeline_ = make(EPS_CODE(gVsPost), 0, 0, EPS_CODE(gPsCensorBlur), 2, 0, 0, Blend::Cover, DepthMode::None, scene);
    bakePipeline_ = CreateBakePipeline();
    rootPipeline_ = CreateRootPipeline();   // si falta, las raices se siguen recorriendo enteras
    localPipeline_ = CreateLocalBakePipeline();   // si falta, de cerca se calcula en vivo
    cloudPipeline_ = CreateCloudBakePipeline();   // si falta, las nubes se calculan en vivo
    nebulaPipeline_ = make(EPS_CODE(gVsPost), 0, 0, EPS_CODE(gPsNebula), 2, 1, 0, Blend::Opaque, DepthMode::None, scene);
    nebulaBlendPipeline_ = make(EPS_CODE(gVsPost), 0, 0, EPS_CODE(gPsNebulaUpsample), 2, 0, 0, Blend::Nebula, DepthMode::None, scene);
    blackHolePipeline_ = make(EPS_CODE(gVsPost), 0, 0, EPS_CODE(gPsBlackHole), 3, 1, 0, Blend::Opaque, DepthMode::None, scene);
    bloomDownPipeline_ = make(EPS_CODE(gVsPost), 0, 0, EPS_CODE(gPsBloomDown), 1, 1, 0, Blend::Opaque, DepthMode::None, scene);
    bloomUpPipeline_ = make(EPS_CODE(gVsPost), 0, 0, EPS_CODE(gPsBloomUp), 1, 1, 0, Blend::One, DepthMode::None, scene);
    compositePipeline_ = make(EPS_CODE(gVsPost), 0, 0, EPS_CODE(gPsComposite), 2, 1, 0, Blend::Opaque, DepthMode::None, target);
    hologramPipeline_ = make(EPS_CODE(gVsPost), 0, 0, EPS_CODE(gPsHologram), 2, 1, 0, Blend::Nebula, DepthMode::None, target);
    // Si falla, sin reflejos del entorno: el ambiente queda de un solo color.
    envPipeline_ = make(EPS_CODE(gVsPost), 0, 0, EPS_CODE(gPsEnvironment), 3, 1, 0, Blend::Opaque, DepthMode::None, scene);
    // Si falla, sin suavizado temporal.
    taaPipeline_ = make(EPS_CODE(gVsPost), 0, 0, EPS_CODE(gPsTaa), 3, 1, 0, Blend::Opaque, DepthMode::None, scene);
    // Si falla, sin oclusion de ambiente.
    aoPipeline_ = make(EPS_CODE(gVsPost), 0, 0, EPS_CODE(gPsAmbientOcclusion), 2, 1, 0, Blend::Opaque, DepthMode::None, scene);
    // Si falla, el tripulante del editor sale con el pelo suave del borde algo oscuro.
    unpremultiplyPipeline_ = make(EPS_CODE(gVsPost), 0, 0, EPS_CODE(gPsUnpremultiply), 1, 0, 0, Blend::Opaque, DepthMode::None, scene);
#undef EPS_CODE
    // Sin la censura no se arranca: nunca se dibuja piel a la vista sin ella.
    return censorMaskPipeline_ && censorSourcePipeline_ && censorBlurPipeline_ && bakePipeline_ && shadowPipeline_ && alphaPipeline_ && additivePipeline_ && softAlphaPipeline_ && softAdditivePipeline_ && linePipeline_ && skyPipeline_ && spherePipeline_ && starHaloPipeline_ && flarePipeline_ && miniaturePipeline_ && starCoronaPipeline_ && meshPipeline_ && meshTwoSidedPipeline_ && meshGlowPipeline_ && meshSoftPipeline_ && meshFurPipeline_ && nebulaPipeline_ &&
           nebulaBlendPipeline_ && blackHolePipeline_ && bloomDownPipeline_ && bloomUpPipeline_ && compositePipeline_ && hologramPipeline_;
}

bool SdlGpuBackend::CreateNoiseVolume() {
    const std::vector<std::uint8_t> data = MakeNoiseVolume(kNoiseSize);

    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_3D;
    info.format = SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = info.height = kNoiseSize;
    info.layer_count_or_depth = kNoiseSize;
    info.num_levels = 1;
    noiseVolume_ = SDL_CreateGPUTexture(device_, &info);

    SDL_GPUTransferBufferCreateInfo transferInfo{};
    transferInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    transferInfo.size = static_cast<Uint32>(data.size());
    SDL_GPUTransferBuffer* transfer = SDL_CreateGPUTransferBuffer(device_, &transferInfo);
    if (!noiseVolume_ || !transfer) {
        lastError_ = std::string("Volumen de ruido: ") + SDL_GetError();
        if (transfer) SDL_ReleaseGPUTransferBuffer(device_, transfer);
        return false;
    }
    std::memcpy(SDL_MapGPUTransferBuffer(device_, transfer, false), data.data(), data.size());
    SDL_UnmapGPUTransferBuffer(device_, transfer);

    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device_);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureTransferInfo source{};
    source.transfer_buffer = transfer;
    source.pixels_per_row = kNoiseSize;
    source.rows_per_layer = kNoiseSize;
    SDL_GPUTextureRegion region{};
    region.texture = noiseVolume_;
    region.w = region.h = region.d = kNoiseSize;
    SDL_UploadToGPUTexture(copy, &source, &region, false);
    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(device_, transfer);
    textureBytes_ += data.size();
    return true;
}

MeshId SdlGpuBackend::CreateMesh(const MeshData& mesh) {
    if (!device_ || mesh.vertices.empty() || mesh.indices.empty()) return kNoMesh;
    const auto vertexBytes = static_cast<Uint32>(mesh.vertices.size() * sizeof(MeshVertex));
    const auto indexBytes = static_cast<Uint32>(mesh.indices.size() * sizeof(std::uint32_t));

    GpuMesh gpu;
    SDL_GPUBufferCreateInfo info{};
    info.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    info.size = vertexBytes;
    gpu.vertices = SDL_CreateGPUBuffer(device_, &info);
    info.usage = SDL_GPU_BUFFERUSAGE_INDEX;
    info.size = indexBytes;
    gpu.indices = SDL_CreateGPUBuffer(device_, &info);
    gpu.indexCount = static_cast<std::uint32_t>(mesh.indices.size());
    gpu.censorBlur = mesh.censorBlur;
    for (const MeshVertex& v : mesh.vertices) gpu.radius = std::max(gpu.radius, Length(v.position));  // para el mapa de sombras

    SDL_GPUTransferBufferCreateInfo transferInfo{};
    transferInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    transferInfo.size = vertexBytes + indexBytes;
    SDL_GPUTransferBuffer* transfer = SDL_CreateGPUTransferBuffer(device_, &transferInfo);
    if (!gpu.vertices || !gpu.indices || !transfer) {
        lastError_ = std::string("CreateMesh: ") + SDL_GetError();
        if (gpu.vertices) SDL_ReleaseGPUBuffer(device_, gpu.vertices);
        if (gpu.indices) SDL_ReleaseGPUBuffer(device_, gpu.indices);
        if (transfer) SDL_ReleaseGPUTransferBuffer(device_, transfer);
        return kNoMesh;
    }

    auto* mapped = static_cast<char*>(SDL_MapGPUTransferBuffer(device_, transfer, false));
    std::memcpy(mapped, mesh.vertices.data(), vertexBytes);
    std::memcpy(mapped + vertexBytes, mesh.indices.data(), indexBytes);
    SDL_UnmapGPUTransferBuffer(device_, transfer);

    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device_);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTransferBufferLocation source{transfer, 0};
    SDL_GPUBufferRegion target{gpu.vertices, 0, vertexBytes};
    SDL_UploadToGPUBuffer(copy, &source, &target, false);
    source.offset = vertexBytes;
    target = {gpu.indices, 0, indexBytes};
    SDL_UploadToGPUBuffer(copy, &source, &target, false);
    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(device_, transfer);

    if (!freeMeshes_.empty()) {
        const MeshId id = freeMeshes_.back();
        freeMeshes_.pop_back();
        meshes_[id] = gpu;
        return id;
    }
    meshes_.push_back(gpu);
    return static_cast<MeshId>(meshes_.size() - 1);
}

void SdlGpuBackend::ReleaseMesh(MeshId id) {
    if (id >= meshes_.size() || !meshes_[id].vertices) return;
    SDL_ReleaseGPUBuffer(device_, meshes_[id].vertices);  // SDL espera a que la GPU termine
    SDL_ReleaseGPUBuffer(device_, meshes_[id].indices);
    meshes_[id] = {};
    freeMeshes_.push_back(id);
}

std::size_t SdlGpuBackend::MeshCount() const { return meshes_.size() - freeMeshes_.size(); }

int SdlGpuBackend::AddPostEffect(const std::string& name, const unsigned char* pixelShader, std::size_t size, bool behindForeground) {
    PipelineDesc d{};
    d.vs = gVsPost;
    d.vsSize = sizeof(gVsPost);
    d.fs = pixelShader;
    d.fsSize = size;
    d.fsSamplers = 1;
    d.fsUniforms = 1;
    d.blend = Blend::Opaque;
    d.format = static_cast<int>(behindForeground ? kSceneFormat : kTargetFormat);
    SDL_GPUGraphicsPipeline* pipeline = CreatePipeline(d);
    if (!pipeline) return -1;
    effects_.push_back({name, pipeline, false, 1.0f, {}, behindForeground});
    return static_cast<int>(effects_.size()) - 1;
}

void SdlGpuBackend::SetPostEffect(int index, bool enabled, float intensity) {
    if (index < 0 || static_cast<std::size_t>(index) >= effects_.size()) return;
    effects_[static_cast<std::size_t>(index)].enabled = enabled;
    effects_[static_cast<std::size_t>(index)].intensity = intensity;
}

void SdlGpuBackend::SetPostEffectParams(int index, const float (&params)[12]) {
    if (index < 0 || static_cast<std::size_t>(index) >= effects_.size()) return;
    std::memcpy(effects_[static_cast<std::size_t>(index)].params, params, sizeof(params));
}

int SdlGpuBackend::FindPostEffect(const std::string& name) const {
    for (std::size_t i = 0; i < effects_.size(); ++i)
        if (effects_[i].name == name) return static_cast<int>(i);
    return -1;
}

TextureId SdlGpuBackend::LoadTexture(const std::string& path, int maxSize) {
    SDL_Surface* loaded = SDL_LoadPNG(path.c_str());
    if (!loaded) {
        lastError_ = path + ": " + SDL_GetError();
        return kNoTexture;
    }
    SDL_Surface* rgba = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(loaded);
    if (rgba && maxSize > 0 && std::max(rgba->w, rgba->h) > maxSize) {
        const float k = static_cast<float>(maxSize) / static_cast<float>(std::max(rgba->w, rgba->h));
        SDL_Surface* smaller = SDL_ScaleSurface(rgba, std::max(1, static_cast<int>(static_cast<float>(rgba->w) * k)),
                                                std::max(1, static_cast<int>(static_cast<float>(rgba->h) * k)), SDL_SCALEMODE_LINEAR);
        SDL_DestroySurface(rgba);
        rgba = smaller;
    }
    if (!rgba) {
        lastError_ = path + ": " + SDL_GetError();
        return kNoTexture;
    }
    const TextureId id = UploadTexture(rgba->pixels, rgba->w, rgba->h, rgba->pitch, true);
    SDL_DestroySurface(rgba);
    return id;
}

TextureId SdlGpuBackend::CreateTexture(const void* rgba, int width, int height) { return UploadTexture(rgba, width, height, width * 4, true); }

TextureId SdlGpuBackend::UploadTexture(const void* rgba, int width, int height, int pitch, bool mipmaps) {
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = kTargetFormat;
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | (mipmaps ? SDL_GPU_TEXTUREUSAGE_COLOR_TARGET : 0);
    info.width = static_cast<Uint32>(width);
    info.height = static_cast<Uint32>(height);
    info.layer_count_or_depth = 1;
    info.num_levels = mipmaps ? MipCount(width, height) : 1;
    SDL_GPUTexture* texture = SDL_CreateGPUTexture(device_, &info);

    const auto bytes = static_cast<Uint32>(pitch) * static_cast<Uint32>(height);
    SDL_GPUTransferBufferCreateInfo transferInfo{};
    transferInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    transferInfo.size = bytes;
    SDL_GPUTransferBuffer* transfer = SDL_CreateGPUTransferBuffer(device_, &transferInfo);

    if (!texture || !transfer) {
        lastError_ = std::string("UploadTexture: ") + SDL_GetError();
        if (texture) SDL_ReleaseGPUTexture(device_, texture);
        if (transfer) SDL_ReleaseGPUTransferBuffer(device_, transfer);
        return kNoTexture;
    }

    void* mapped = SDL_MapGPUTransferBuffer(device_, transfer, false);
    std::memcpy(mapped, rgba, bytes);
    SDL_UnmapGPUTransferBuffer(device_, transfer);

    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device_);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureTransferInfo source{};
    source.transfer_buffer = transfer;
    source.pixels_per_row = static_cast<Uint32>(pitch / 4);
    source.rows_per_layer = static_cast<Uint32>(height);
    SDL_GPUTextureRegion region{};
    region.texture = texture;
    region.w = static_cast<Uint32>(width);
    region.h = static_cast<Uint32>(height);
    region.d = 1;
    SDL_UploadToGPUTexture(copy, &source, &region, false);
    SDL_EndGPUCopyPass(copy);
    if (info.num_levels > 1) SDL_GenerateMipmapsForGPUTexture(cmd, texture);  // una textura de 1x1 no tiene reducciones
    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(device_, transfer);

    const std::uint64_t baseBytes = static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height) * 4;
    textureBytes_ += mipmaps ? baseBytes * 4 / 3 : baseBytes;  // la cadena de mipmaps suma un tercio
    textures_.push_back(texture);
    return static_cast<TextureId>(textures_.size() - 1);
}

void SdlGpuBackend::ReleaseTargets() {
    ReleaseCensorTargets(censor_);
    for (SDL_GPUTexture** t : {&target_, &scene_, &lensSource_, &nebula_, &effectTarget_, &depth_, &taaHistory_[0], &taaHistory_[1]}) {
        if (*t) SDL_ReleaseGPUTexture(device_, *t);
        *t = nullptr;
    }
    for (SDL_GPUTexture*& t : bloom_) {
        if (t) SDL_ReleaseGPUTexture(device_, t);
        t = nullptr;
    }
}

// Hasta 2: por encima de 1 es supermuestreo, y la composicion reduce la escena a la ventana.
void SdlGpuBackend::SetRenderScale(float scale) { renderScale_ = std::clamp(scale, 0.25f, 2.0f); }

bool SdlGpuBackend::EnsureTarget(int width, int height) {
    if (target_ && targetWidth_ == width && targetHeight_ == height && targetScale_ == renderScale_) return true;
    ReleaseTargets();
    envHistory_ = false;
    taaValid_ = false;
    // La imagen final va a la resolucion de la ventana; la escena, a la que se haya pedido.
    const int sceneW = std::max(static_cast<int>(static_cast<float>(width) * renderScale_ + 0.5f), 1);
    const int sceneH = std::max(static_cast<int>(static_cast<float>(height) * renderScale_ + 0.5f), 1);

    const auto make = [&](SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, int w, int h) {
        SDL_GPUTextureCreateInfo info{};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = format;
        info.usage = usage;
        info.width = static_cast<Uint32>(std::max(w, 1));
        info.height = static_cast<Uint32>(std::max(h, 1));
        info.layer_count_or_depth = 1;
        info.num_levels = 1;
        return SDL_CreateGPUTexture(device_, &info);
    };
    constexpr SDL_GPUTextureUsageFlags kDraw = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    target_ = make(kTargetFormat, kDraw, width, height);
    effectTarget_ = make(kTargetFormat, kDraw, width, height);
    scene_ = make(kSceneFormat, kDraw, sceneW, sceneH);
    lensSource_ = make(kSceneFormat, kDraw, sceneW, sceneH);
    nebula_ = make(kSceneFormat, kDraw, sceneW / 2, sceneH / 2);
    depth_ = make(kDepthFormat, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, sceneW, sceneH);
    // Si faltan, sin suavizado temporal: no impide pintar.
    for (SDL_GPUTexture*& t : taaHistory_) t = make(kSceneFormat, kDraw, sceneW, sceneH);

    bool ready = target_ && effectTarget_ && scene_ && lensSource_ && nebula_ && depth_;
    for (int i = 0; i < kBloomLevels; ++i) {
        bloom_[i] = make(kSceneFormat, kDraw, sceneW >> (i + 1), sceneH >> (i + 1));
        ready = ready && bloom_[i];
    }
    targetWidth_ = width;
    targetHeight_ = height;
    sceneWidth_ = sceneW;
    sceneHeight_ = sceneH;
    targetScale_ = renderScale_;
    if (!ready) lastError_ = std::string("Destino de render: ") + SDL_GetError();
    return ready;
}

bool SdlGpuBackend::EnsureBuffers(std::uint32_t spriteBytes, std::uint32_t lineBytes, std::uint32_t sphereBytes, std::uint32_t meshBytes) {
    const auto grow = [this](SDL_GPUBuffer*& buffer, std::uint32_t& capacity, std::uint32_t needed) {
        if (needed <= capacity) return true;
        if (buffer) SDL_ReleaseGPUBuffer(device_, buffer);
        capacity = std::max<std::uint32_t>(needed + needed / 2, 64 * 1024);
        SDL_GPUBufferCreateInfo info{};
        info.usage = SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ;
        info.size = capacity;
        buffer = SDL_CreateGPUBuffer(device_, &info);
        return buffer != nullptr;
    };
    // Sprites y lineas se enlazan juntos: los dos deben existir aunque uno este vacio.
    if (!grow(spriteBuffer_, spriteCapacity_, std::max<std::uint32_t>(spriteBytes, 1)) || !grow(lineBuffer_, lineCapacity_, std::max<std::uint32_t>(lineBytes, 1)) ||
        !grow(sphereBuffer_, sphereCapacity_, sphereBytes) || !grow(meshBuffer_, meshCapacity_, meshBytes))
        return false;

    const std::uint32_t total = spriteBytes + lineBytes + sphereBytes + meshBytes;
    if (total > uploadCapacity_) {
        if (uploadBuffer_) SDL_ReleaseGPUTransferBuffer(device_, uploadBuffer_);
        uploadCapacity_ = std::max<std::uint32_t>(total + total / 2, 128 * 1024);
        SDL_GPUTransferBufferCreateInfo info{};
        info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        info.size = uploadCapacity_;
        uploadBuffer_ = SDL_CreateGPUTransferBuffer(device_, &info);
    }
    return uploadBuffer_ != nullptr;
}

void SdlGpuBackend::BuildGpuData(const FramePacket& f) {
    gpuSprites_.clear();
    gpuLines_.clear();
    gpuSpheres_.clear();
    gpuMeshes_.clear();

    for (const MeshInstance& m : f.meshes) {
        // El dano va en los dos huecos libres (mesh.hlsl, DamageOf): dano + 2 x semilla entera, y
        // nivel de detalle + calor por debajo de 1.
        float damage = 0.0f, detail = 0.0f;
        if (m.damageDetail > 0 && m.damage > 0.0f) {
            const float seed = std::floor(std::fmod(std::fabs(m.damageSeed), 64.0f));
            damage = std::clamp(m.damage, 0.0f, 1.0f) + 2.0f * seed;
            detail = static_cast<float>(std::clamp(m.damageDetail, 1, 3)) + std::clamp(m.damageHeat, 0.0f, 1.0f) * 0.9f;
        }
        gpuMeshes_.push_back({m.viewPosition.x, m.viewPosition.y, m.viewPosition.z, m.scale,
                              m.rotation.x, m.rotation.y, m.rotation.z, m.rotation.w,
                              m.lightDirection.x, m.lightDirection.y, m.lightDirection.z, m.ambient,
                              m.color, m.emissive, m.stretchX, m.stretchY, damage,
                              m.lightColor, m.light2Direction.x, m.light2Direction.y, m.light2Direction.z, detail, m.light2Color, m.ambientColor,
                              m.surfaceA, m.surfaceB, m.surfaceC});
        gpuMeshes_.back().lightColor.a = 0.0f;   // indice del bloque de crateres; 0 = ninguno
        gpuMeshes_.back().light2Color.a = 0.0f;  // cuantos
        // El parpadeo, en el hueco del color ambiente: 0 sin datos; 1 + cuanto cierra, si la malla los lleva.
        // Con el parpadeo van el que acompana a las sacadas grandes y el parpado que baja al mirar abajo (EyeGaze).
        if (m.blinkSeed > 0.0f) {
            const EyeLife life = EyeGaze(f.time, m.blinkSeed);
            const float blink = std::max(BlinkAmount(f.time, m.blinkSeed), life.blink);
            gpuMeshes_.back().ambientColor.a = 1.0f + std::min(1.0f, blink + LidFollow(life) * (1.0f - blink));
        } else
            gpuMeshes_.back().ambientColor.a = 0.0f;
        // El ojo vivo: la mirada de ahora en surfaceB (mesh.hlsl, ShadeLivingEye): giro, inclinacion, pupila fijada (1 + 0..1;
        // 0, la pone la luz) y cuanto mira a la camara.
        if (m.eyeSeed > 0.0f) {
            const EyeLife life = EyeGaze(f.time, m.eyeSeed);
            const float pupil = ForcedPupil();
            gpuMeshes_.back().surfaceB = {life.yaw, life.pitch, pupil >= 0.0f ? 1.0f + std::min(pupil, 1.0f) : 0.0f, life.attention};
        }
    }
    // Los crateres van detras de las instancias, en bloques del mismo tamano: cuatro por bloque.
    // mesh.hlsl los lee con el indice que lleva la instancia en el alfa de sus colores de luz.
    const std::size_t instances = gpuMeshes_.size();
    for (std::size_t i = 0; i < instances; ++i) {
        const MeshInstance& m = f.meshes[i];
        const std::uint32_t bones = std::min<std::uint32_t>(m.boneCount, static_cast<std::uint32_t>(kMaxSkinBones));
        if (bones > 0 && m.boneFirst + bones <= f.bones.size()) {
            // Piel: la paleta va en bloques de cuatro huesos (48 bytes cada uno) y la instancia dice donde empieza (alfa de
            // lightColor) y cuantos son, en negativo (alfa de light2Color: > 0 son crateres, < 0 huesos; mesh.hlsl).
            gpuMeshes_[i].lightColor.a = static_cast<float>(gpuMeshes_.size());
            gpuMeshes_[i].light2Color.a = -static_cast<float>(bones);
            for (std::uint32_t k = 0; k < bones; k += 4) {
                GpuMeshInstance block{};
                std::memcpy(&block, &f.bones[m.boneFirst + k], sizeof(BoneMatrix) * std::min<std::uint32_t>(4, bones - k));
                gpuMeshes_.push_back(block);
            }
            continue;
        }
        const std::uint32_t count = std::min<std::uint32_t>(m.craterCount, kMaxMeshCraters);
        if (count == 0 || m.craterFirst + count > f.craters.size()) continue;
        GpuMeshInstance block{};
        float* slots = reinterpret_cast<float*>(&block);
        for (std::uint32_t k = 0; k < count; ++k) {
            const MeshCrater& c = f.craters[m.craterFirst + k];
            float* at = slots + k * 8;
            at[0] = c.center.x;
            at[1] = c.center.y;
            at[2] = c.center.z;
            at[3] = c.radius;
            at[4] = c.depth;
            at[5] = c.heat;
            at[6] = c.seed;
            at[7] = 0.0f;
        }
        gpuMeshes_[i].lightColor.a = static_cast<float>(gpuMeshes_.size());
        gpuMeshes_[i].light2Color.a = static_cast<float>(count);
        gpuMeshes_.push_back(block);
    }

    const auto addSphere = [&](const SphereInstance& s) {
        const SurfaceLook& look = (*f.surfaces)[s.surface];
        gpuSpheres_.push_back({s.viewCenter.x, s.viewCenter.y, s.viewCenter.z, s.radius,
                               s.viewToBody.x, s.viewToBody.y, s.viewToBody.z, s.viewToBody.w,
                               s.lightDirection.x, s.lightDirection.y, s.lightDirection.z, s.pixelRadius,
                               s.detail, s.seed, static_cast<float>(look.kind), look.flattening,
                               look.a, look.b, look.c, look.atmosphere,
                               look.oceanLevel, look.iceCap, look.cloudCover, look.relief,
                               s.light2Direction.x, s.light2Direction.y, s.light2Direction.z, s.light2Strength,
                               s.lightColor.r, s.lightColor.g, s.lightColor.b, s.scarHeat,
                               s.light2Color.r, s.light2Color.g, s.light2Color.b, s.sunFlux,
                               s.scarDirection.x, s.scarDirection.y, s.scarDirection.z, s.scarSize,
                               look.composition, look.variant, look.rings, Color{0.0f, 0.0f, 0.0f, 0.0f}});   // bake: sin horneado (ScheduleBakes lo pone)
    };
    for (const SphereInstance& s : f.spheres) addSphere(s);
    worldSphereCount_ = static_cast<std::uint32_t>(gpuSpheres_.size());
    ScheduleBakes(f);
    if (f.hasMiniature && f.surfaces) addSphere(f.miniature);  // va al final: se dibuja aparte

    if (f.sky) {
        for (const SkyStar& s : *f.sky) {
            const Vec3f v = f.viewRotation.TransformDirection(s.direction);
            if (v.z <= 0.01f) continue;
            const float b = SkyStarBrightness(s, f.time);
            gpuSprites_.push_back({v.x * kSkyDistance, v.y * kSkyDistance, v.z * kSkyDistance, (s.size + 1.0f) * 1.5f, b, b, b, 1.0f});
        }
    }
    skyStarCount_ = static_cast<std::uint32_t>(gpuSprites_.size());
    worldSpriteFirst_ = skyStarCount_;

    for (const SpriteInstance& s : f.sprites) {
        gpuSprites_.push_back({s.viewPosition.x, s.viewPosition.y, s.viewPosition.z, s.pixelRadius,
                               s.tint.r, s.tint.g, s.tint.b, s.tint.a});
    }

    hasScreenTint_ = f.screenTint.a > 0.0f;
    if (hasScreenTint_) {
        const auto cover = static_cast<float>(std::max(f.width, f.height));
        gpuSprites_.push_back({0, 0, f.nearZ * 2.0f, cover, f.screenTint.r, f.screenTint.g, f.screenTint.b, f.screenTint.a});
    }

    const float nearZ = f.nearZ * 1.001f;
    for (const LineInstance& l : f.lines) {
        Vec3f a = l.viewA, b = l.viewB;
        if (a.z < nearZ || b.z < nearZ) {  // recorte contra el plano cercano
            const float t = (nearZ - a.z) / (b.z - a.z);
            const Vec3f cut = a + (b - a) * t;
            (a.z < nearZ ? a : b) = cut;
        }
        gpuLines_.push_back({a.x, a.y, a.z, 0, b.x, b.y, b.z, kLineWidthPx, l.color.r, l.color.g, l.color.b, l.color.a});
    }
}

void SdlGpuBackend::UploadGpuData(SDL_GPUCommandBuffer* cmd) {
    const auto spriteBytes = static_cast<Uint32>(gpuSprites_.size() * sizeof(GpuSprite));
    const auto lineBytes = static_cast<Uint32>(gpuLines_.size() * sizeof(GpuLine));
    const auto sphereBytes = static_cast<Uint32>(gpuSpheres_.size() * sizeof(GpuSphere));
    const auto meshBytes = static_cast<Uint32>(gpuMeshes_.size() * sizeof(GpuMeshInstance));
    if (spriteBytes + lineBytes + sphereBytes + meshBytes == 0) return;

    auto* mapped = static_cast<char*>(SDL_MapGPUTransferBuffer(device_, uploadBuffer_, true));
    if (spriteBytes) std::memcpy(mapped, gpuSprites_.data(), spriteBytes);
    if (lineBytes) std::memcpy(mapped + spriteBytes, gpuLines_.data(), lineBytes);
    if (sphereBytes) std::memcpy(mapped + spriteBytes + lineBytes, gpuSpheres_.data(), sphereBytes);
    if (meshBytes) std::memcpy(mapped + spriteBytes + lineBytes + sphereBytes, gpuMeshes_.data(), meshBytes);
    SDL_UnmapGPUTransferBuffer(device_, uploadBuffer_);

    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    const auto send = [&](SDL_GPUBuffer* buffer, Uint32 offset, Uint32 bytes) {
        if (!bytes) return;
        SDL_GPUTransferBufferLocation src{uploadBuffer_, offset};
        SDL_GPUBufferRegion dst{buffer, 0, bytes};
        SDL_UploadToGPUBuffer(copy, &src, &dst, true);
    };
    send(spriteBuffer_, 0, spriteBytes);
    send(lineBuffer_, spriteBytes, lineBytes);
    send(sphereBuffer_, spriteBytes + lineBytes, sphereBytes);
    send(meshBuffer_, spriteBytes + lineBytes + sphereBytes, meshBytes);
    SDL_EndGPUCopyPass(copy);
}

void SdlGpuBackend::DrawNebulae(SDL_GPUCommandBuffer* cmd, const FramePacket& f) {
    NebulaUniforms u{};
    u.viewToWorld = InverseAffine(f.viewRotation);
    u.viewportW = static_cast<float>(f.width);
    u.viewportH = static_cast<float>(f.height);
    u.focalPx = f.focalPx;
    u.nearZ = f.nearZ;
    u.time = static_cast<float>(std::fmod(f.time, 3600.0));
    const std::size_t first = f.nebulae.size() > kMaxNebulae ? f.nebulae.size() - kMaxNebulae : 0;  // las mas cercanas
    u.count = static_cast<float>(f.nebulae.size() - first);
    u.fog[0] = f.fogColor.r;
    u.fog[1] = f.fogColor.g;
    u.fog[2] = f.fogColor.b;
    u.fog[3] = f.fogDistance;
    u.fogOrigin[0] = f.fogOrigin.x;
    u.fogOrigin[1] = f.fogOrigin.y;
    u.fogOrigin[2] = f.fogOrigin.z;
    u.fogTone = f.fogTone;
    u.fogRampOn = f.fogRampOn ? 1.0f : 0.0f;
    u.cloud[0] = f.fogScale;
    u.cloud[1] = f.post.detail >= 3 ? 44.0f : f.post.detail == 2 ? 34.0f : f.post.detail == 1 ? 22.0f : 14.0f;
    u.cloud[2] = static_cast<float>(f.post.detail);
    const std::size_t blockers = std::min<std::size_t>(f.lightBlockers.size(), 2);
    u.cloud[3] = static_cast<float>(blockers);
    for (std::size_t i = 0; i < blockers; ++i) {
        u.blocker[i][0] = f.lightBlockers[i].x;
        u.blocker[i][1] = f.lightBlockers[i].y;
        u.blocker[i][2] = f.lightBlockers[i].z;
        u.blocker[i][3] = f.lightBlockers[i].w;
    }
    for (std::size_t i = 0; i < 4; ++i) {
        u.ramp[i][0] = f.fogRamp[i].r;
        u.ramp[i][1] = f.fogRamp[i].g;
        u.ramp[i][2] = f.fogRamp[i].b;
    }
    const std::size_t stars = std::min<std::size_t>(f.starLights.size(), kMaxStarLights);
    u.fogOrigin[3] = static_cast<float>(stars);
    const std::size_t airs = std::min<std::size_t>(f.atmospheres.size(), kMaxAtmospheres);
    u.atmosphereCount[0] = static_cast<float>(airs);
    for (std::size_t i = 0; i < airs; ++i) {
        const AtmosphereLight& a = f.atmospheres[i];
        u.atmosphereCenter[i][0] = a.viewCenter.x;
        u.atmosphereCenter[i][1] = a.viewCenter.y;
        u.atmosphereCenter[i][2] = a.viewCenter.z;
        u.atmosphereCenter[i][3] = a.radius;
        u.atmosphereColor[i][0] = a.color.r;
        u.atmosphereColor[i][1] = a.color.g;
        u.atmosphereColor[i][2] = a.color.b;
        u.atmosphereColor[i][3] = a.color.a;
        u.atmosphereSun[i][0] = a.sunDirection.x;
        u.atmosphereSun[i][1] = a.sunDirection.y;
        u.atmosphereSun[i][2] = a.sunDirection.z;
        u.atmosphereSun[i][3] = a.seed;
        u.atmosphereAxis[i][0] = a.pole.x;
        u.atmosphereAxis[i][1] = a.pole.y;
        u.atmosphereAxis[i][2] = a.pole.z;
        u.atmosphereAxis[i][3] = a.flattening;
    }
    for (std::size_t i = 0; i < stars; ++i) {
        const StarLight& s = f.starLights[i];
        u.starCenter[i][0] = s.viewCenter.x;
        u.starCenter[i][1] = s.viewCenter.y;
        u.starCenter[i][2] = s.viewCenter.z;
        u.starCenter[i][3] = s.radius;
        u.starColor[i][0] = s.color.r;
        u.starColor[i][1] = s.color.g;
        u.starColor[i][2] = s.color.b;
        u.starColor[i][3] = s.strength;
        u.starShape[i][0] = s.seed;
        u.starShape[i][1] = s.corona;
    }
    for (std::size_t i = first; i < f.nebulae.size(); ++i) {
        const NebulaInstance& n = f.nebulae[i];
        const std::size_t k = i - first;
        u.center[k][0] = n.viewCenter.x;
        u.center[k][1] = n.viewCenter.y;
        u.center[k][2] = n.viewCenter.z;
        u.center[k][3] = n.radius;
        u.inner[k][0] = n.inner.r;
        u.inner[k][1] = n.inner.g;
        u.inner[k][2] = n.inner.b;
        u.inner[k][3] = n.density;
        u.outer[k][0] = n.outer.r;
        u.outer[k][1] = n.outer.g;
        u.outer[k][2] = n.outer.b;
        u.outer[k][3] = n.seed;
    }

    SDL_GPUColorTargetInfo color{};
    color.texture = nebula_;
    color.clear_color = {0.0f, 0.0f, 0.0f, 1.0f};
    color.load_op = SDL_GPU_LOADOP_CLEAR;
    color.store_op = SDL_GPU_STOREOP_STORE;
    color.cycle = true;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &color, 1, nullptr);
    SDL_PushGPUFragmentUniformData(cmd, 0, &u, sizeof(u));
    SDL_BindGPUGraphicsPipeline(pass, nebulaPipeline_);
    SDL_GPUTextureSamplerBinding bindings[2] = {{noiseVolume_, repeatSampler_}, {depth_, pointSampler_}};
    SDL_BindGPUFragmentSamplers(pass, 0, bindings, 2);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);

    SDL_GPUColorTargetInfo scene{};
    scene.texture = scene_;
    scene.load_op = SDL_GPU_LOADOP_LOAD;
    scene.store_op = SDL_GPU_STOREOP_STORE;
    pass = SDL_BeginGPURenderPass(cmd, &scene, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, nebulaBlendPipeline_);
    SDL_GPUTextureSamplerBinding sources[2] = {{nebula_, postSampler_}, {depth_, pointSampler_}};
    SDL_BindGPUFragmentSamplers(pass, 0, sources, 2);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}

void SdlGpuBackend::DrawBlackHoles(SDL_GPUCommandBuffer* cmd, const FramePacket& f) {
    // El shader trabaja con los pixeles de la imagen que escribe: la escena, quiza reducida.
    const float width = static_cast<float>(sceneWidth_), height = static_cast<float>(sceneHeight_);
    const float scale = width / static_cast<float>(std::max(f.width, 1));
    const float focal = f.focalPx * scale;
    const Mat4f viewToWorld = InverseAffine(f.viewRotation);
    const TextureId sky = f.skyTexture != kNoTexture && f.skyTexture < textures_.size() ? f.skyTexture : kWhiteTexture;

    for (const BlackHoleInstance& h : f.blackHoles) {
        // Cada uno lee la imagen con los anteriores ya dibujados.
        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTextureLocation from{scene_, 0, 0, 0, 0, 0};
        SDL_GPUTextureLocation to{lensSource_, 0, 0, 0, 0, 0};
        SDL_CopyGPUTextureToTexture(copy, &from, &to, static_cast<Uint32>(sceneWidth_), static_cast<Uint32>(sceneHeight_), 1, true);
        SDL_EndGPUCopyPass(copy);

        BlackHoleUniforms u{};
        u.viewToWorld = viewToWorld;
        u.centerX = h.viewCenter.x;
        u.centerY = h.viewCenter.y;
        u.centerZ = h.viewCenter.z;
        u.rs = h.schwarzschildRadius;
        u.axisX = h.viewAxis.x;
        u.axisY = h.viewAxis.y;
        u.axisZ = h.viewAxis.z;
        u.spin = h.spin;
        u.viewportW = width;
        u.viewportH = height;
        u.focalPx = focal;
        u.nearZ = f.nearZ;
        u.discInner = h.discInner;
        u.discOuter = h.discOuter;
        u.brightness = h.discBrightness;
        u.seed = h.seed;
        u.time = static_cast<float>(std::fmod(f.time, 3600.0));
        u.horizon = static_cast<float>(0.5 * (1.0 + std::sqrt(std::max(1.0 - static_cast<double>(h.spin) * h.spin, 0.0))));
        u.reach = h.reach;
        u.hasSky = f.skyTexture != kNoTexture ? 1.0f : 0.0f;
        u.skyTint = f.skyTint;

        SDL_GPUColorTargetInfo color{};
        color.texture = scene_;
        color.load_op = SDL_GPU_LOADOP_LOAD;
        color.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &color, 1, nullptr);

        // Solo los pixeles que puede afectar: lejos, el coste es el de un circulo pequeno.
        SDL_Rect scissor{0, 0, sceneWidth_, sceneHeight_};
        if (h.viewCenter.z > 0.0f && h.distance > h.reach * h.schwarzschildRadius * 1.01f) {
            const float cx = h.viewCenter.x / h.viewCenter.z * focal + width * 0.5f;
            const float cy = h.viewCenter.y / h.viewCenter.z * focal + height * 0.5f;
            const float r = h.pixelRadius * scale + 2.0f;
            const int left = static_cast<int>(std::clamp(cx - r, 0.0f, width)), top = static_cast<int>(std::clamp(cy - r, 0.0f, height));
            const int right = static_cast<int>(std::clamp(cx + r, 0.0f, width)), bottom = static_cast<int>(std::clamp(cy + r, 0.0f, height));
            scissor = {left, top, right - left, bottom - top};
        }
        if (scissor.w > 0 && scissor.h > 0) {
            SDL_SetGPUScissor(pass, &scissor);
            SDL_PushGPUFragmentUniformData(cmd, 0, &u, sizeof(u));
            SDL_BindGPUGraphicsPipeline(pass, blackHolePipeline_);
            SDL_GPUTextureSamplerBinding bindings[3] = {{lensSource_, postSampler_}, {depth_, pointSampler_}, {textures_[sky], repeatSampler_}};
            SDL_BindGPUFragmentSamplers(pass, 0, bindings, 3);
            SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        }
        SDL_EndGPURenderPass(pass);
    }
}

SDL_GPUCommandBuffer* SdlGpuBackend::DrawFlares(SDL_GPUCommandBuffer* cmd, const FramePacket& f) {
    if (f.post.flare <= 0.0f || f.width <= 0 || f.height <= 0) return cmd;
    FlareUniforms u{};
    u.view[0] = static_cast<float>(f.width);
    u.view[1] = static_cast<float>(f.height);
    u.view[2] = f.focalPx;
    u.view[3] = f.nearZ;
    int count = 0;
    const std::size_t stars = std::min<std::size_t>(f.starLights.size(), kMaxStarLights);
    for (std::size_t i = 0; i < stars; ++i) {
        const StarLight& s = f.starLights[i];
        const Vec3f c = s.viewCenter;
        if (s.corona <= 0.0f || c.z <= s.radius * 1.1f) continue;  // agujero negro, detras o encima
        const float distance = std::sqrt(c.x * c.x + c.y * c.y + c.z * c.z);
        // Lo que deslumbra depende de lo grande que se ve (en escala logaritmica, como lo nota el
        // ojo): a 1 UA de un sol como el nuestro, casi pleno; a 20 UA, la mitad; entre estrellas, nada.
        float power = std::clamp((std::log10(std::max(s.radius / distance, 1e-9f)) + 5.5f) / 3.2f, 0.0f, 1.0f);
        // Fuera del cuadro la lente aun lo recoge un poco, y se apaga al alejarse.
        const float x = c.x / c.z * f.focalPx / static_cast<float>(f.height);
        const float y = c.y / c.z * f.focalPx / static_cast<float>(f.height);
        const float aspect = static_cast<float>(f.width) / static_cast<float>(f.height);
        const float out = std::max(std::abs(x) - aspect * 0.5f, std::abs(y) - 0.5f);
        const float edge = std::clamp(out / 0.40f, 0.0f, 1.0f);
        power *= 1.0f - edge * edge * (3.0f - 2.0f * edge);
        // Un planeta por delante tapa la estrella aunque ninguno de los dos quepa en el cuadro.
        const float starAngle = std::asin(std::min(s.radius / distance, 1.0f));
        for (const Vec4f& b : f.lightBlockers) {
            const float away = std::sqrt(b.x * b.x + b.y * b.y + b.z * b.z);
            if (away <= b.w || away >= distance) continue;
            const float planetAngle = std::asin(std::min(b.w / away, 1.0f));
            const float gap = std::acos(std::clamp((b.x * c.x + b.y * c.y + b.z * c.z) / (away * distance), -1.0f, 1.0f));
            const float t = std::clamp((gap - (planetAngle - starAngle)) / std::max(2.0f * starAngle, 1e-6f), 0.0f, 1.0f);
            power *= t * t * (3.0f - 2.0f * t);
        }
        power *= f.post.flare * (count == 0 ? 1.0f : 0.7f);
        if (power <= 0.004f) continue;
        u.star[count][0] = c.x;
        u.star[count][1] = c.y;
        u.star[count][2] = c.z;
        u.star[count][3] = s.radius;
        u.tint[count][0] = s.color.r;
        u.tint[count][1] = s.color.g;
        u.tint[count][2] = s.color.b;
        u.tint[count][3] = power;
        ++count;
    }
    if (count == 0) return cmd;
    u.params[0] = static_cast<float>(count);

    if (!SpendSamplers(1)) {
        cmd = NextCommandBuffer(cmd);
        SpendSamplers(1);
    }
    SDL_GPUColorTargetInfo color{};
    color.texture = scene_;
    color.load_op = SDL_GPU_LOADOP_LOAD;
    color.store_op = SDL_GPU_STOREOP_STORE;
    // Sin profundidad enlazada: el vertex shader la lee como textura.
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &color, 1, nullptr);
    SDL_PushGPUVertexUniformData(cmd, 0, &u, sizeof(u));
    SDL_PushGPUFragmentUniformData(cmd, 0, &u, sizeof(u));
    SDL_BindGPUGraphicsPipeline(pass, flarePipeline_);
    const SDL_GPUTextureSamplerBinding depth{depth_, pointSampler_};
    SDL_BindGPUVertexSamplers(pass, 0, &depth, 1);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    return cmd;
}

void SdlGpuBackend::DrawBloom(SDL_GPUCommandBuffer* cmd, const FramePacket& f) {
    const auto draw = [&](SDL_GPUTexture* output, SDL_GPUTexture* input, SDL_GPUGraphicsPipeline* pipeline, bool keep, int inputW, int inputH, float threshold, float strength) {
        SDL_GPUColorTargetInfo color{};
        color.texture = output;
        color.clear_color = {0.0f, 0.0f, 0.0f, 1.0f};
        color.load_op = keep ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR;
        color.store_op = SDL_GPU_STOREOP_STORE;
        color.cycle = !keep;
        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &color, 1, nullptr);
        BloomUniforms u{1.0f / static_cast<float>(std::max(inputW, 1)), 1.0f / static_cast<float>(std::max(inputH, 1)), threshold, strength};
        SDL_PushGPUFragmentUniformData(cmd, 0, &u, sizeof(u));
        SDL_BindGPUGraphicsPipeline(pass, pipeline);
        SDL_GPUTextureSamplerBinding source{input, postSampler_};
        SDL_BindGPUFragmentSamplers(pass, 0, &source, 1);
        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        SDL_EndGPURenderPass(pass);
    };

    // Cada nivel reduce a la mitad; al volver, se suman: una gran mancha suave y barata.
    const int w = sceneWidth_, h = sceneHeight_;
    draw(bloom_[0], scene_, bloomDownPipeline_, false, w, h, f.post.bloomThreshold, 1.0f);
    for (int i = 1; i < kBloomLevels; ++i) draw(bloom_[i], bloom_[i - 1], bloomDownPipeline_, false, w >> i, h >> i, -1.0f, 1.0f);
    for (int i = kBloomLevels - 1; i > 0; --i) draw(bloom_[i - 1], bloom_[i], bloomUpPipeline_, true, w >> (i + 1), h >> (i + 1), -1.0f, 0.8f);
}

void SdlGpuBackend::DrawAmbientOcclusion(SDL_GPUCommandBuffer* cmd, const FramePacket& f) {
    // El radio: un 8 % de la distancia, hasta 40 m. En el pasillo, a 3 m de la pared, unos 25 cm; en el casco,
    // visto a kilometros, los 40 m de las juntas grandes.
    constexpr float kRadius = 0.08f;
    constexpr float kMaxRadiusKm = 0.04f;
    constexpr float kStrength = 1.5f;

    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureLocation from{};
    from.texture = scene_;
    SDL_GPUTextureLocation to{};
    to.texture = lensSource_;
    SDL_CopyGPUTextureToTexture(copy, &from, &to, static_cast<Uint32>(sceneWidth_), static_cast<Uint32>(sceneHeight_), 1, true);
    SDL_EndGPUCopyPass(copy);

    AoUniforms u{};
    u.projection[0] = f.projection.m[0][0];
    u.projection[1] = f.projection.m[1][1];
    u.projection[2] = f.nearZ;
    // Con el suavizado temporal, el ruido cambia cada fotograma y se junta; sin el, queda quieto y se usan
    // el doble de direcciones.
    const bool temporal = taa_ && taaPipeline_;
    u.projection[3] = temporal ? static_cast<float>(f.frameNumber % 64) : 0.0f;
    u.jitter[0] = taaJitter_[0];
    u.jitter[1] = taaJitter_[1];
    u.size[0] = 1.0f / static_cast<float>(sceneWidth_);
    u.size[1] = 1.0f / static_cast<float>(sceneHeight_);
    u.size[2] = static_cast<float>(sceneWidth_);
    u.size[3] = static_cast<float>(sceneHeight_);
    u.shape[0] = kRadius;
    u.shape[1] = kMaxRadiusKm;
    // Pruebas: EPS_AO_VER=1 pinta la oclusion sola (ao.hlsl).
    static const bool show = std::getenv("EPS_AO_VER") != nullptr;
    u.shape[2] = show ? -kStrength : kStrength;
    u.shape[3] = temporal ? 2.0f : 4.0f;

    SDL_GPUColorTargetInfo color{};
    color.texture = scene_;
    color.load_op = SDL_GPU_LOADOP_DONT_CARE;
    color.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &color, 1, nullptr);
    SDL_PushGPUFragmentUniformData(cmd, 0, &u, sizeof(u));
    SDL_BindGPUGraphicsPipeline(pass, aoPipeline_);
    SpendSamplers(2);
    const SDL_GPUTextureSamplerBinding bindings[2] = {{lensSource_, pointSampler_}, {depth_, pointSampler_}};
    SDL_BindGPUFragmentSamplers(pass, 0, bindings, 2);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}

void SdlGpuBackend::DrawTaa(SDL_GPUCommandBuffer* cmd, const FramePacket& f) {
    // Lo que tiene la nave (o la camara, si no hay nave) a menos de esto se sigue con ella.
    constexpr float kNearKm = 50.0f;
    // Cuanto pesa el fotograma nuevo: con 0,1 la media abarca unos 10 fotogramas.
    constexpr float kFresh = 0.1f;

    const auto transpose = [](const Mat4d& a) {
        Mat4d r = Mat4d::Identity();
        for (int c = 0; c < 3; ++c)
            for (int k = 0; k < 3; ++k) r.m[c][k] = a.m[k][c];
        return r;
    };
    const auto withTranslation = [](Mat4d a, const Vec3d& t) {
        a.m[3][0] = t.x;
        a.m[3][1] = t.y;
        a.m[3][2] = t.z;
        return a;
    };
    const Mat4d view = Mat4d::Cast(f.viewRotation);
    const Mat4d anchor = f.anchorOrientation.ToMatrix();

    TaaUniforms u{};
    u.nearToPrevious = u.farToPrevious = Mat4f::Identity();
    if (taaValid_) {
        // Lo lejano: del mundo con la camara nueva a la vista anterior. Las cuentas en double: las posiciones
        // del mundo son grandes y solo importa la diferencia.
        const Mat4d back = taaView_ * transpose(view);
        const Mat4d distant = withTranslation(back, taaView_.TransformDirection(f.cameraPosition - taaCamera_));
        u.farToPrevious = Mat4f::Cast(distant);
        u.nearToPrevious = u.farToPrevious;
        if (f.hasAnchor && taaHasAnchor_) {
            // Lo cercano: a los ejes de la nave nueva y de ahi, con la nave anterior, a la vista anterior.
            const Mat4d previousAnchor = taaAnchorRotation_.ToMatrix();
            const Mat4d follow = previousAnchor * transpose(anchor);
            const Vec3d moved = follow.TransformDirection(f.cameraPosition - f.anchorPosition) + taaAnchor_ - taaCamera_;
            u.nearToPrevious = Mat4f::Cast(withTranslation(taaView_ * follow * transpose(view), taaView_.TransformDirection(moved)));
        }
    }
    u.projection[0] = f.projection.m[0][0];
    u.projection[1] = f.projection.m[1][1];
    u.projection[2] = f.nearZ;
    u.projection[3] = kNearKm;
    u.previous[0] = taaValid_ ? taaScale_[0] : u.projection[0];
    u.previous[1] = taaValid_ ? taaScale_[1] : u.projection[1];
    u.previous[2] = taaValid_ ? 1.0f : 0.0f;
    u.previous[3] = kFresh;
    u.jitter[0] = taaJitter_[0];
    u.jitter[1] = taaJitter_[1];
    u.size[0] = 1.0f / static_cast<float>(sceneWidth_);
    u.size[1] = 1.0f / static_cast<float>(sceneHeight_);
    u.size[2] = static_cast<float>(sceneWidth_);
    u.size[3] = static_cast<float>(sceneHeight_);

    const int write = taaIndex_ ^ 1;
    SDL_GPUColorTargetInfo color{};
    color.texture = taaHistory_[write];
    color.load_op = SDL_GPU_LOADOP_DONT_CARE;
    color.store_op = SDL_GPU_STOREOP_STORE;
    color.cycle = true;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &color, 1, nullptr);
    SDL_PushGPUFragmentUniformData(cmd, 0, &u, sizeof(u));
    SDL_BindGPUGraphicsPipeline(pass, taaPipeline_);
    SpendSamplers(3);
    const SDL_GPUTextureSamplerBinding bindings[3] = {{scene_, pointSampler_}, {depth_, pointSampler_}, {taaHistory_[taaIndex_], postSampler_}};
    SDL_BindGPUFragmentSamplers(pass, 0, bindings, 3);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);

    // De vuelta a scene_: lo que viene despues lo lee de ahi.
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureLocation from{};
    from.texture = taaHistory_[write];
    SDL_GPUTextureLocation to{};
    to.texture = scene_;
    SDL_CopyGPUTextureToTexture(copy, &from, &to, static_cast<Uint32>(sceneWidth_), static_cast<Uint32>(sceneHeight_), 1, false);
    SDL_EndGPUCopyPass(copy);

    taaIndex_ = write;
    taaValid_ = true;
    taaView_ = view;
    taaCamera_ = f.cameraPosition;
    taaHasAnchor_ = f.hasAnchor;
    taaAnchor_ = f.anchorPosition;
    taaAnchorRotation_ = f.anchorOrientation;
    taaScale_[0] = u.projection[0];
    taaScale_[1] = u.projection[1];
}

void SdlGpuBackend::DrawComposite(SDL_GPUCommandBuffer* cmd, const FramePacket& f) {
    int active = 0;
    for (const PostEffect& e : effects_) active += e.enabled && !e.behindForeground ? 1 : 0;

    // Se alterna entre dos imagenes y la ultima tiene que ser target_.
    SDL_GPUTexture* current = active % 2 == 0 ? target_ : effectTarget_;
    SDL_GPUColorTargetInfo color{};
    color.texture = current;
    color.load_op = SDL_GPU_LOADOP_DONT_CARE;
    color.store_op = SDL_GPU_STOREOP_STORE;
    color.cycle = true;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &color, 1, nullptr);

    CompositeUniforms u{};
    u.bloomStrength = f.post.bloom ? f.post.bloomStrength : 0.0f;
    u.exposure = f.post.exposure;
    u.vignette = f.post.vignette;
    u.aberration = f.post.aberration;
    u.grain = f.post.grain;
    u.time = static_cast<float>(std::fmod(f.time, 1000.0));
    SDL_PushGPUFragmentUniformData(cmd, 0, &u, sizeof(u));
    SDL_BindGPUGraphicsPipeline(pass, compositePipeline_);
    SDL_GPUTextureSamplerBinding bindings[2] = {{scene_, postSampler_}, {bloom_[0], postSampler_}};
    SDL_BindGPUFragmentSamplers(pass, 0, bindings, 2);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);

    for (const PostEffect& e : effects_) {
        if (!e.enabled || e.behindForeground) continue;
        SDL_GPUTexture* next = current == target_ ? effectTarget_ : target_;
        SDL_GPUColorTargetInfo out{};
        out.texture = next;
        out.load_op = SDL_GPU_LOADOP_DONT_CARE;
        out.store_op = SDL_GPU_STOREOP_STORE;
        out.cycle = true;
        SDL_GPURenderPass* effect = SDL_BeginGPURenderPass(cmd, &out, 1, nullptr);
        EffectUniforms eu{static_cast<float>(f.width), static_cast<float>(f.height), static_cast<float>(std::fmod(f.time, 1000.0)), e.intensity, {}};
        std::memcpy(eu.params, e.params, sizeof(eu.params));
        SDL_PushGPUFragmentUniformData(cmd, 0, &eu, sizeof(eu));
        SDL_BindGPUGraphicsPipeline(effect, e.pipeline);
        SDL_GPUTextureSamplerBinding source{current, postSampler_};
        SDL_BindGPUFragmentSamplers(effect, 0, &source, 1);
        SDL_DrawGPUPrimitives(effect, 3, 1, 0, 0);
        SDL_EndGPURenderPass(effect);
        current = next;
    }
}

// --- Censura de la piel a la vista --------------------------------------------------------------------
// Tres pasadas, y solo cuando hay alguna malla que la pida: (1) la mascara, volviendo a dibujar esas mallas
// contra la profundidad de la escena; (2) la piel visible a media resolucion, con sus reducciones; (3) encima
// de la imagen, la media de la piel de alrededor donde lo dice la mascara (post.hlsl).

SDL_GPUGraphicsPipeline* SdlGpuBackend::CreateCensorMaskPipeline() {
    SDL_GPUShaderCreateInfo info{};
    info.format = SDL_GPU_SHADERFORMAT_DXIL;
    info.code = gVsMesh;  // el mismo vertex shader que dibujo la escena: la profundidad coincide exacta
    info.code_size = sizeof(gVsMesh);
    info.entrypoint = "main";
    info.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    info.num_uniform_buffers = 1;
    info.num_storage_buffers = 1;
    SDL_GPUShader* vertex = SDL_CreateGPUShader(device_, &info);
    SDL_GPUShaderCreateInfo finfo{};
    finfo.format = SDL_GPU_SHADERFORMAT_DXIL;
    finfo.code = gPsCensorMask;
    finfo.code_size = sizeof(gPsCensorMask);
    finfo.entrypoint = "main";
    finfo.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    SDL_GPUShader* fragment = SDL_CreateGPUShader(device_, &finfo);

    SDL_GPUGraphicsPipeline* pipeline = nullptr;
    if (vertex && fragment) {
        SDL_GPUColorTargetDescription target{};
        target.format = kSceneFormat;
        // El maximo de cada canal: da igual el orden en que lleguen las mallas.
        target.blend_state.enable_blend = true;
        target.blend_state.color_blend_op = target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_MAX;
        target.blend_state.src_color_blendfactor = target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        target.blend_state.src_alpha_blendfactor = target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        SDL_GPUGraphicsPipelineCreateInfo p{};
        p.vertex_shader = vertex;
        p.fragment_shader = fragment;
        p.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        p.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        p.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;  // las de atras las descarta la profundidad
        p.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        p.target_info.color_target_descriptions = &target;
        p.target_info.num_color_targets = 1;
        p.target_info.has_depth_stencil_target = true;
        p.target_info.depth_stencil_format = kDepthFormat;
        p.depth_stencil_state.enable_depth_test = true;
        p.depth_stencil_state.enable_depth_write = false;
        p.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_GREATER_OR_EQUAL;  // Z invertida: lo visible
        SDL_GPUVertexBufferDescription buffer{};
        buffer.slot = 0;
        buffer.pitch = sizeof(MeshVertex);
        buffer.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        SDL_GPUVertexAttribute attributes[6]{};
        attributes[0] = {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, static_cast<Uint32>(offsetof(MeshVertex, position))};
        attributes[1] = {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, static_cast<Uint32>(offsetof(MeshVertex, normal))};
        attributes[2] = {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(MeshVertex, u))};
        attributes[3] = {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(MeshVertex, u2))};
        attributes[4] = {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, static_cast<Uint32>(offsetof(MeshVertex, boneIndices))};  // piel: mesh.hlsl
        attributes[5] = {5, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, static_cast<Uint32>(offsetof(MeshVertex, boneWeights))};
        p.vertex_input_state.vertex_buffer_descriptions = &buffer;
        p.vertex_input_state.num_vertex_buffers = 1;
        p.vertex_input_state.vertex_attributes = attributes;
        p.vertex_input_state.num_vertex_attributes = 6;
        pipeline = SDL_CreateGPUGraphicsPipeline(device_, &p);
    }
    if (!pipeline) lastError_ = std::string("Pipeline de la censura: ") + SDL_GetError();
    if (vertex) SDL_ReleaseGPUShader(device_, vertex);
    if (fragment) SDL_ReleaseGPUShader(device_, fragment);
    return pipeline;
}

bool SdlGpuBackend::EnsureCensorTargets(CensorTargets& t, int width, int height) {
    if (t.mask && t.source && t.width == width && t.height == height) return true;
    ReleaseCensorTargets(t);
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = kSceneFormat;
    info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = static_cast<Uint32>(width);
    info.height = static_cast<Uint32>(height);
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    t.mask = SDL_CreateGPUTexture(device_, &info);
    info.width = static_cast<Uint32>(std::max((width + 1) / 2, 1));
    info.height = static_cast<Uint32>(std::max((height + 1) / 2, 1));
    info.num_levels = MipCount(static_cast<int>(info.width), static_cast<int>(info.height));
    t.source = SDL_CreateGPUTexture(device_, &info);
    if (!t.mask || !t.source) {
        lastError_ = std::string("Destinos de la censura: ") + SDL_GetError();
        ReleaseCensorTargets(t);
        return false;
    }
    t.width = width;
    t.height = height;
    return true;
}

void SdlGpuBackend::ReleaseCensorTargets(CensorTargets& t) {
    for (SDL_GPUTexture* texture : {t.mask, t.source})
        if (texture) SDL_ReleaseGPUTexture(device_, texture);
    t = CensorTargets{};
}

bool SdlGpuBackend::HasCensored(const FramePacket& f, bool foreground) const {
    for (const MeshBatch& b : f.meshBatches)
        if (b.foreground == foreground && !b.furCovered && b.mesh < meshes_.size() && meshes_[b.mesh].vertices && meshes_[b.mesh].censorBlur > 0.0f) return true;
    return false;
}

SDL_GPUCommandBuffer* SdlGpuBackend::DrawCensor(SDL_GPUCommandBuffer* cmd, const FramePacket& f, const void* frameUniforms, int which, SDL_GPUTexture* color, SDL_GPUTexture* depth,
                                                CensorTargets& t, int width, int height) {
    const bool ready = EnsureCensorTargets(t, width, height);
    if (!SpendSamplers(4)) {
        cmd = NextCommandBuffer(cmd);
        SpendSamplers(4);
    }
    if (!ready) {
        // Sin memoria para desenfocar no se ensena la piel: la imagen entera queda en negro.
        SDL_GPUColorTargetInfo black{};
        black.texture = color;
        black.clear_color = {0.0f, 0.0f, 0.0f, 1.0f};
        black.load_op = SDL_GPU_LOADOP_CLEAR;
        black.store_op = SDL_GPU_STOREOP_STORE;
        SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cmd, &black, 1, nullptr));
        return cmd;
    }

    // 1. La mascara.
    SDL_GPUColorTargetInfo mask{};
    mask.texture = t.mask;
    mask.clear_color = {0.0f, 0.0f, 0.0f, 0.0f};
    mask.load_op = SDL_GPU_LOADOP_CLEAR;
    mask.store_op = SDL_GPU_STOREOP_STORE;
    mask.cycle = true;
    SDL_GPUDepthStencilTargetInfo tested{};
    tested.texture = depth;
    tested.load_op = SDL_GPU_LOADOP_LOAD;
    tested.store_op = SDL_GPU_STOREOP_STORE;
    tested.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    tested.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &mask, 1, &tested);
    SDL_BindGPUGraphicsPipeline(pass, censorMaskPipeline_);
    SDL_BindGPUVertexStorageBuffers(pass, 0, &meshBuffer_, 1);
    for (const MeshBatch& b : f.meshBatches) {
        if (b.furCovered || (which >= 0 && b.foreground != (which == 1)) || b.mesh >= meshes_.size() || !meshes_[b.mesh].vertices || meshes_[b.mesh].censorBlur <= 0.0f) continue;
        const GpuMesh& mesh = meshes_[b.mesh];
        FrameUniforms batch = *static_cast<const FrameUniforms*>(frameUniforms);
        batch.firstInstance = b.first;
        batch.censorRadius = mesh.censorBlur;
        SDL_PushGPUVertexUniformData(cmd, 0, &batch, sizeof(batch));
        SDL_GPUBufferBinding vertices{mesh.vertices, 0};
        SDL_GPUBufferBinding indices{mesh.indices, 0};
        SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
        SDL_BindGPUIndexBuffer(pass, &indices, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        SDL_DrawGPUIndexedPrimitives(pass, mesh.indexCount, b.count, 0, 0, 0);
    }
    SDL_EndGPURenderPass(pass);

    // 2. La piel visible, a media resolucion y con sus reducciones.
    SDL_GPUColorTargetInfo half{};
    half.texture = t.source;
    half.load_op = SDL_GPU_LOADOP_DONT_CARE;
    half.store_op = SDL_GPU_STOREOP_STORE;
    half.cycle = true;
    pass = SDL_BeginGPURenderPass(cmd, &half, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, censorSourcePipeline_);
    const SDL_GPUTextureSamplerBinding skin[2] = {{color, pointSampler_}, {t.mask, pointSampler_}};
    SDL_BindGPUFragmentSamplers(pass, 0, skin, 2);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    SDL_GenerateMipmapsForGPUTexture(cmd, t.source);

    // 3. El desenfoque, encima de la imagen. Suma su cobertura al alfa (Blend::Cover): con fondo transparente (el editor),
    // sin ella el borde del desenfoque quedaba sin alfa y, al dividir la vista por el (PSUnpremultiply), salia un halo verdoso.
    SDL_GPUColorTargetInfo over{};
    over.texture = color;
    over.load_op = SDL_GPU_LOADOP_LOAD;
    over.store_op = SDL_GPU_STOREOP_STORE;
    pass = SDL_BeginGPURenderPass(cmd, &over, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, censorBlurPipeline_);
    const SDL_GPUTextureSamplerBinding blurred[2] = {{t.source, postSampler_}, {t.mask, pointSampler_}};
    SDL_BindGPUFragmentSamplers(pass, 0, blurred, 2);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    // Lo que se dibuje despues cuenta con sus uniformes de vertice.
    SDL_PushGPUVertexUniformData(cmd, 0, frameUniforms, sizeof(FrameUniforms));
    return cmd;
}

// --- Horneado de los planetas cercanos ---------------------------------------------------------------
// Cerca de un planeta solido, su superficie (el ruido de Terrestrial o de Rock, lo mas caro del fotograma)
// se pinta una vez en una textura equirectangular y despues se lee. Se pinta por franjas de filas, unas
// pocas cada fotograma, para que no haya tirones. Hay kBakeSlots huecos: el que menos se usa deja sitio.

void SdlGpuBackend::SetPlanetBake(int width, float distanceRadii) {
    bakeWidth_ = width > 0 ? std::clamp(width, 512, 8192) : 0;
    bakeDistance_ = std::max(distanceRadii, 1.5f);
}

int SdlGpuBackend::BakedPlanets() const {
    int n = 0;
    for (const BakeSlot& b : bakeSlots_) n += b.ready ? 1 : 0;
    return n;
}

namespace {
std::string gRootGridInfo;   // tramos y entradas de la ultima rejilla de raices (BuildRootGrid)
}  // namespace

std::string SdlGpuBackend::BakeStatus() const {
    return "horneados " + std::to_string(BakedPlanets()) + ", trabajos empezados " + std::to_string(bakeJobsStarted_) + ", filas pintadas " +
           std::to_string(bakeRowsDrawn_) + ", trabajo " + std::to_string(bakeJob_) + " (esfera " + std::to_string(bakeJobInstance_) + "), textura " +
           std::to_string(bakeTextureWidth_) + "; rejillas de raices " + std::to_string(rootGridsBuilt_) + (rootReady_ ? " (lista)" : "") + gRootGridInfo +
           "; baldosas locales " + std::to_string(localTilesBuilt_) + ", ciclos de nubes " + std::to_string(cloudCycles_) + (localRows_ >= 0 ? " (pintando fila " + std::to_string(localRows_) + ")" : "") +
           GroundStatus();
}


bool SdlGpuBackend::EnsureBakeTargets() {
    if (!bakeSampler_) {
        SDL_GPUSamplerCreateInfo info{};
        info.min_filter = SDL_GPU_FILTER_LINEAR;
        info.mag_filter = SDL_GPU_FILTER_LINEAR;
        info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
        info.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;          // la longitud da la vuelta
        info.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;   // la latitud acaba en los polos
        info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        info.max_lod = 16.0f;
        bakeSampler_ = SDL_CreateGPUSampler(device_, &info);
    }
    if (!bakeDummy_) {
        SDL_GPUTextureCreateInfo t{};
        t.type = SDL_GPU_TEXTURETYPE_2D_ARRAY;
        t.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        t.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        t.width = t.height = 1;
        t.layer_count_or_depth = 1;
        t.num_levels = 1;
        bakeDummy_ = SDL_CreateGPUTexture(device_, &t);
    }
    if (bakeTextureWidth_ != bakeWidth_) {
        // Otro tamano: lo horneado no vale. Se esperan los fotogramas en vuelo antes de soltar las texturas.
        SDL_WaitForGPUIdle(device_);
        for (SDL_GPUTexture* t : {bakeColor_, bakeSlope_})
            if (t) SDL_ReleaseGPUTexture(device_, t);
        bakeColor_ = bakeSlope_ = nullptr;
        for (BakeSlot& b : bakeSlots_) b = BakeSlot{};
        bakeJob_ = -1;
        bakeTextureWidth_ = bakeWidth_;
        if (bakeWidth_ > 0) {
            int levels = 1;
            while ((bakeWidth_ >> levels) >= 4) ++levels;
            SDL_GPUTextureCreateInfo t{};
            t.type = SDL_GPU_TEXTURETYPE_2D_ARRAY;
            t.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
            t.width = static_cast<Uint32>(bakeWidth_);
            t.height = static_cast<Uint32>(bakeWidth_ / 2);
            t.layer_count_or_depth = kBakeSlots;
            t.num_levels = static_cast<Uint32>(levels);
            t.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
            bakeColor_ = SDL_CreateGPUTexture(device_, &t);
            t.format = SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT;
            bakeSlope_ = SDL_CreateGPUTexture(device_, &t);
            if (!bakeColor_ || !bakeSlope_) {
                lastError_ = std::string("Texturas del horneado: ") + SDL_GetError();
                bakeTextureWidth_ = bakeWidth_ = 0;
            }
        }
    }
    return bakeSampler_ && bakeDummy_;
}

namespace {
// Huella de lo que se hornea: el aspecto del astro, su semilla y los parametros de forma de su variante.
// Si cambia algo (un ajuste en vivo, un choque que lo funde), es otro horneado.
std::uint64_t BakeKey(const SurfaceLook& look, float seed, int width) {
    std::uint64_t h = 1469598103934665603ull;
    const auto mix = [&](float v) {
        std::uint32_t bits;
        std::memcpy(&bits, &v, sizeof(bits));
        for (int k = 0; k < 4; ++k) {
            h ^= (bits >> (8 * k)) & 0xFFu;
            h *= 1099511628211ull;
        }
    };
    const auto mixColor = [&](const Color& c) { mix(c.r); mix(c.g); mix(c.b); mix(c.a); };
    mix(static_cast<float>(look.kind));
    mixColor(look.a);
    mixColor(look.b);
    mixColor(look.c);
    mix(look.oceanLevel);
    mix(look.iceCap);
    mix(look.cloudCover);
    mix(look.relief);
    mix(look.flattening);
    mixColor(look.composition);
    mixColor(look.variant);
    mix(seed);
    mix(static_cast<float>(width));
    const int slot = std::clamp(static_cast<int>(look.variant.r + 0.5f), 0, astro::kVariantSlots - 1);
    for (int k = 0; k < astro::kVariantParams; ++k) mix(astro::ShapeValues()[slot * astro::kVariantParams + k]);
    return h == 0 ? 1 : h;
}
}  // namespace

void SdlGpuBackend::ScheduleBakes(const FramePacket& f) {
    if (!mainFrame_ || !f.surfaces) return;
    ++bakeFrame_;
    bakeJobInstance_ = -1;
    // Raices de Europa: el planeta helado mas grande en pantalla que pueda llevarlas (estilo Europa por
    // composicion o por semilla) tiene su rejilla en cuanto pasa de 400 pixeles de radio; con ella lista, la
    // usa (bake.w = 1) y sphere.hlsl la lee cuando un pixel es lo bastante fino.
    rootWanted_ = false;
    float rootPixels = 400.0f;
    for (std::size_t i = 0; i < f.spheres.size(); ++i) {
        const SphereInstance& s = f.spheres[i];
        const SurfaceLook& look = (*f.surfaces)[s.surface];
        const int style = static_cast<int>(look.composition.a + 0.5f);
        if (look.kind != SurfaceKind::Rock || look.iceCap < 0.80f || (style != 0 && style != 2)) continue;
        if (rootReady_ && s.seed == rootSeed_) gpuSpheres_[i].bake.a = 1.0f;
        if (s.pixelRadius > rootPixels) {
            rootPixels = s.pixelRadius;
            rootWanted_ = true;
            rootWantedSeed_ = s.seed;
        }
    }
    ScheduleLocalTile(f);
    if (bakeTextureWidth_ <= 0 || !bakeColor_) return;
    const int width = bakeTextureWidth_, height = bakeTextureWidth_ / 2;
    int best = -1;
    float bestPixels = 0.0f;
    std::uint64_t bestKey = 0;
    for (std::size_t i = 0; i < f.spheres.size(); ++i) {
        const SphereInstance& s = f.spheres[i];
        const SurfaceLook& look = (*f.surfaces)[s.surface];
        // Solo los solidos: roca, hielo, Mercurial y terrestres. El planeta ojo depende de donde esta la
        // estrella y se queda sin hornear; la lava y los gaseosos se mueven y ya son baratos.
        const bool terran = look.kind == SurfaceKind::Terrestrial && static_cast<int>(look.composition.a + 0.5f) != 10;
        const bool solid = terran || look.kind == SurfaceKind::Rock || look.kind == SurfaceKind::Mercurial;
        if (!solid || s.distance > bakeDistance_ * s.radius || s.pixelRadius < 96.0f) continue;
        const std::uint64_t key = BakeKey(look, s.seed, width);
        int slot = -1;
        for (int k = 0; k < kBakeSlots; ++k)
            if (bakeSlots_[k].key == key) slot = k;
        if (slot >= 0) {
            bakeSlots_[slot].lastUsed = bakeFrame_;
            // Se usa mientras un texel no ocupe mas de 1,25 pixeles (en la textura, pi radianes son height
            // texeles; en pantalla, un radian del centro son pixelRadius pixeles). Mas cerca la textura se
            // queda corta (borrosa, y lo mas fino sale en escalera): se vuelve a calcular la superficie.
            const bool sharpEnough = s.pixelRadius <= 1.25f * static_cast<float>(height) / 3.1415927f;
            if (bakeSlots_[slot].ready && sharpEnough) gpuSpheres_[i].bake = {static_cast<float>(slot + 1), static_cast<float>(width), static_cast<float>(height), gpuSpheres_[i].bake.a};
            else if (slot == bakeJob_) bakeJobInstance_ = static_cast<int>(i);
            continue;
        }
        if (s.pixelRadius > bestPixels) {
            best = static_cast<int>(i);
            bestPixels = s.pixelRadius;
            bestKey = key;
        }
    }
    // Un trabajo que se queda sin su planeta (se alejo o cambio de aspecto) se deja: el hueco queda libre.
    if (bakeJob_ >= 0 && bakeJobInstance_ < 0) {
        bakeSlots_[bakeJob_] = BakeSlot{};
        bakeJob_ = -1;
    }
    if (bakeJob_ < 0 && best >= 0) {
        int slot = -1;
        std::uint64_t oldest = bakeFrame_;
        for (int k = 0; k < kBakeSlots; ++k) {
            if (bakeSlots_[k].key == 0) { slot = k; break; }
            if (bakeSlots_[k].lastUsed < oldest) { oldest = bakeSlots_[k].lastUsed; slot = k; }
        }
        if (slot >= 0) {
            bakeSlots_[slot] = BakeSlot{bestKey, false, 0, bakeFrame_};
            bakeJob_ = slot;
            bakeJobInstance_ = best;
            ++bakeJobsStarted_;
            // El detalle que tendria una esfera de width / 2pi pixeles de radio (FrameBuilder, SurfaceDetail).
            bakeJobDetail_ = std::clamp(std::log2(static_cast<float>(width) / 6.2831853f / 3.0f), 1.0f, 10.0f);
        }
    }
}

void SdlGpuBackend::BindBakeSamplers(SDL_GPURenderPass* pass, bool dummy) {
    SDL_GPUTexture* color = !dummy && bakeColor_ ? bakeColor_ : bakeDummy_;
    SDL_GPUTexture* slope = !dummy && bakeSlope_ ? bakeSlope_ : bakeDummy_;
    SDL_GPUTexture* localColor = !dummy && localColor_ ? localColor_ : bakeDummy_;
    SDL_GPUTexture* localSlope = !dummy && localSlope_ ? localSlope_ : bakeDummy_;
    SDL_GPUTexture* clouds = !dummy && cloudTile_ ? cloudTile_ : bakeDummy_;
    const SDL_GPUTextureSamplerBinding bindings[5] = {{color, bakeSampler_}, {slope, bakeSampler_}, {localColor, bakeSampler_}, {localSlope, bakeSampler_}, {clouds, bakeSampler_}};
    SDL_BindGPUFragmentSamplers(pass, 0, bindings, 5);
}

void SdlGpuBackend::BindSphereFragmentBuffers(SDL_GPURenderPass* pass) {
    SDL_GPUBuffer* buffers[2] = {sphereBuffer_, rootReady_ && rootGrid_ ? rootGrid_ : rootGridDummy_};
    SDL_BindGPUFragmentStorageBuffers(pass, 0, buffers, 2);
}

// --- Rejilla de las raices de Europa (RootGrid.h) ------------------------------------------------------
namespace {
constexpr Uint32 kRootSlotWidth = 512;                 // como en sphere.hlsl
constexpr Uint32 kRootSlots = 84 * 2 * 14 * 33;        // sistemas, lados, nudos y huecos por nudo
constexpr Uint32 kRootSlotHeight = (kRootSlots + kRootSlotWidth - 1) / kRootSlotWidth;
constexpr int kRootCellsPerEdge = 48;                  // celdas de 1,9 grados en cada arista del cubo
constexpr float kRootGridMaxTexel = 0.0016f;           // kRootGridMaxTexel en sphere.hlsl
}  // namespace

bool SdlGpuBackend::BuildRootGrid(float seed) {
    if (!rootPipeline_ || !device_) return false;
    for (SDL_GPUTexture*& t : rootSlots_) {
        if (t) continue;
        SDL_GPUTextureCreateInfo info{};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
        info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        info.width = kRootSlotWidth;
        info.height = kRootSlotHeight;
        info.layer_count_or_depth = 1;
        info.num_levels = 1;
        t = SDL_CreateGPUTexture(device_, &info);
        if (!t) return false;
    }
    const Uint32 half = kRootSlotWidth * kRootSlotHeight * 16;
    if (!rootDownload_) {
        SDL_GPUTransferBufferCreateInfo info{};
        info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        info.size = half * 2;
        rootDownload_ = SDL_CreateGPUTransferBuffer(device_, &info);
        if (!rootDownload_) return false;
    }

    // 1. Los tramos, un pixel por hueco, y su descarga.
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device_);
    if (!cmd) return false;
    SDL_GPUColorTargetInfo targets[2]{};
    for (int k = 0; k < 2; ++k) {
        targets[k].texture = rootSlots_[k];
        targets[k].load_op = SDL_GPU_LOADOP_CLEAR;
        targets[k].store_op = SDL_GPU_STOREOP_STORE;
    }
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, targets, 2, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, rootPipeline_);
    const SDL_GPUViewport viewport{0.0f, 0.0f, static_cast<float>(kRootSlotWidth), static_cast<float>(kRootSlotHeight), 0.0f, 1.0f};
    SDL_SetGPUViewport(pass, &viewport);
    SphereUniforms sphere{};
    FillShape(sphere);
    SDL_PushGPUFragmentUniformData(cmd, 0, &sphere, sizeof(sphere));
    struct { std::uint32_t instance; float width, height, seed; } job{0, static_cast<float>(kRootSlotWidth), static_cast<float>(kRootSlotHeight), seed};
    SDL_PushGPUFragmentUniformData(cmd, 1, &job, sizeof(job));
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    for (int k = 0; k < 2; ++k) {
        SDL_GPUTextureRegion region{};
        region.texture = rootSlots_[k];
        region.w = kRootSlotWidth;
        region.h = kRootSlotHeight;
        region.d = 1;
        SDL_GPUTextureTransferInfo destination{};
        destination.transfer_buffer = rootDownload_;
        destination.offset = half * static_cast<Uint32>(k);
        SDL_DownloadFromGPUTexture(copy, &region, &destination);
    }
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    if (!fence) return false;
    SDL_WaitForGPUFences(device_, true, &fence, 1);
    SDL_ReleaseGPUFence(device_, fence);

    // 2. La rejilla, en el procesador.
    std::vector<std::uint32_t> grid;
    {
        const auto* mapped = static_cast<const float*>(SDL_MapGPUTransferBuffer(device_, rootDownload_, false));
        if (!mapped) return false;
        grid = ::eps::BuildRootGrid(mapped, mapped + half / 4, kRootSlots, kRootCellsPerEdge, kRootGridMaxTexel);
        SDL_UnmapGPUTransferBuffer(device_, rootDownload_);
    }
    const auto bytes = static_cast<Uint32>(grid.size() * sizeof(std::uint32_t));
    gRootGridInfo = ", " + std::to_string((grid.size() - grid[3]) / 8) + " tramos, " + std::to_string(grid[3] - grid[2]) + " entradas";

    // 3. Subirla. Va en su propio command buffer, antes que el del fotograma: la cola respeta el orden.
    if (bytes > rootGridCapacity_) {
        if (rootGrid_) SDL_ReleaseGPUBuffer(device_, rootGrid_);
        rootGridCapacity_ = bytes + bytes / 4;
        SDL_GPUBufferCreateInfo info{};
        info.usage = SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ;
        info.size = rootGridCapacity_;
        rootGrid_ = SDL_CreateGPUBuffer(device_, &info);
        if (!rootGrid_) {
            rootGridCapacity_ = 0;
            return false;
        }
    }
    if (bytes > rootUploadCapacity_) {
        if (rootUpload_) SDL_ReleaseGPUTransferBuffer(device_, rootUpload_);
        rootUploadCapacity_ = bytes + bytes / 4;
        SDL_GPUTransferBufferCreateInfo info{};
        info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        info.size = rootUploadCapacity_;
        rootUpload_ = SDL_CreateGPUTransferBuffer(device_, &info);
        if (!rootUpload_) {
            rootUploadCapacity_ = 0;
            return false;
        }
    }
    void* upload = SDL_MapGPUTransferBuffer(device_, rootUpload_, true);
    if (!upload) return false;
    std::memcpy(upload, grid.data(), bytes);
    SDL_UnmapGPUTransferBuffer(device_, rootUpload_);
    cmd = SDL_AcquireGPUCommandBuffer(device_);
    if (!cmd) return false;
    copy = SDL_BeginGPUCopyPass(cmd);
    const SDL_GPUTransferBufferLocation src{rootUpload_, 0};
    const SDL_GPUBufferRegion dst{rootGrid_, 0, bytes};
    SDL_UploadToGPUBuffer(copy, &src, &dst, true);
    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(cmd);
    rootReady_ = true;
    ++rootGridsBuilt_;
    return true;
}

// --- Baldosa local (horneado de cerca) -------------------------------------------------------------------
namespace {
constexpr Uint32 kLocalSize = 4096;            // texeles por lado: de cerca, el detalle de unas 10 capas de ruido
constexpr int kLocalPixelsPerFrame = 1000000;  // lo que se pinta por fotograma (unas 240 filas)
constexpr Uint32 kCloudSize = 2048;            // las nubes son suaves: con la mitad de texeles sobra
constexpr int kCloudCycleFrames = 4;           // fotogramas por ciclo de nubes (se repintan enteras cada 4)
constexpr Uint32 kGroundSize = 256;            // lado de la rejilla de alturas: un mipmap de la pendiente de la baldosa

// Un medio flotante (RG16F de la pendiente) a float.
float HalfToFloat(std::uint16_t h) {
    const std::uint32_t sign = static_cast<std::uint32_t>(h & 0x8000u) << 16;
    std::uint32_t exponent = (h >> 10) & 0x1Fu, mantissa = h & 0x3FFu, bits;
    if (exponent == 0) {
        if (mantissa == 0) bits = sign;
        else {   // subnormal: se normaliza
            exponent = 127 - 15 + 1;
            while ((mantissa & 0x400u) == 0) { mantissa <<= 1; --exponent; }
            bits = sign | (exponent << 23) | ((mantissa & 0x3FFu) << 13);
        }
    } else if (exponent == 31) bits = sign | 0x7F800000u | (mantissa << 13);
    else bits = sign | ((exponent + 127 - 15) << 23) | (mantissa << 13);
    float f;
    std::memcpy(&f, &bits, sizeof(f));
    return f;
}

// Una baldosa en el formato de LocalCB: centro y media anchura; eje x y capa; eje y y texeles por lado.
template <class Tile>   // SdlGpuBackend::LocalTile, que es privada: se deduce sin nombrarla
void FillLocal(float* out, const Tile& t, int layer, Uint32 size) {
    const float v[12] = {t.center[0], t.center[1], t.center[2], t.halfWidth, t.axisX[0], t.axisX[1], t.axisX[2], static_cast<float>(layer),
                         t.axisY[0], t.axisY[1], t.axisY[2], static_cast<float>(size)};
    std::copy(v, v + 12, out);
}
}  // namespace

SDL_GPUGraphicsPipeline* SdlGpuBackend::CreateLocalBakePipeline() {
    SDL_GPUShaderCreateInfo info{};
    info.format = SDL_GPU_SHADERFORMAT_DXIL;
    info.code = gVsPost;
    info.code_size = sizeof(gVsPost);
    info.entrypoint = "main";
    info.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    SDL_GPUShader* vertex = SDL_CreateGPUShader(device_, &info);
    SDL_GPUShaderCreateInfo finfo{};
    finfo.format = SDL_GPU_SHADERFORMAT_DXIL;
    finfo.code = gPsSphereLocalBake;
    finfo.code_size = sizeof(gPsSphereLocalBake);
    finfo.entrypoint = "main";
    finfo.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    finfo.num_samplers = 5;          // los del horneado, la baldosa y las nubes (vacios: no se lee de lo que se pinta)
    finfo.num_uniform_buffers = 3;   // SphereCB, BakeCB y LocalCB
    finfo.num_storage_buffers = 2;   // las esferas y la rejilla de raices
    SDL_GPUShader* fragment = SDL_CreateGPUShader(device_, &finfo);
    SDL_GPUGraphicsPipeline* pipeline = nullptr;
    if (vertex && fragment) {
        SDL_GPUColorTargetDescription targets[2]{};
        targets[0].format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        targets[0].blend_state = MakeBlendState(static_cast<int>(Blend::Opaque));
        targets[1].format = SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT;
        targets[1].blend_state = MakeBlendState(static_cast<int>(Blend::Opaque));
        SDL_GPUGraphicsPipelineCreateInfo p{};
        p.vertex_shader = vertex;
        p.fragment_shader = fragment;
        p.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        p.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        p.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        p.target_info.color_target_descriptions = targets;
        p.target_info.num_color_targets = 2;
        pipeline = SDL_CreateGPUGraphicsPipeline(device_, &p);
    }
    if (!pipeline) lastError_ = std::string("Pipeline de la baldosa local: ") + SDL_GetError();
    if (vertex) SDL_ReleaseGPUShader(device_, vertex);
    if (fragment) SDL_ReleaseGPUShader(device_, fragment);
    return pipeline;
}

void SdlGpuBackend::ScheduleLocalTile(const FramePacket& f) {
    localJobInstance_ = -1;
    localShownInstance_ = -1;
    localCloudy_ = false;
    if (!localPipeline_ || bakeWidth_ == 0) return;   // con el horneado apagado (horneado no), tampoco hay baldosa
    // El planeta solido mas grande en pantalla, cuando ya es demasiado grande para el horneado entero (que
    // vale hasta 1,25 * alto / pi pixeles de radio) y la camara esta a menos de 3 radios.
    const float bakeLimit = bakeTextureWidth_ > 0 ? 1.25f * static_cast<float>(bakeTextureWidth_ / 2) / 3.1415927f : 0.0f;
    int best = -1;
    float bestPixels = 0.75f * bakeLimit;
    for (std::size_t i = 0; i < f.spheres.size(); ++i) {
        const SphereInstance& s = f.spheres[i];
        const SurfaceLook& look = (*f.surfaces)[s.surface];
        const bool terran = look.kind == SurfaceKind::Terrestrial && static_cast<int>(look.composition.a + 0.5f) != 10;
        const bool solid = terran || look.kind == SurfaceKind::Rock || look.kind == SurfaceKind::Mercurial;
        if (!solid || s.distance > 3.0f * s.radius || s.pixelRadius <= bestPixels) continue;
        best = static_cast<int>(i);
        bestPixels = s.pixelRadius;
    }
    if (best < 0) return;
    const SphereInstance& s = f.spheres[static_cast<std::size_t>(best)];
    const SurfaceLook& bestLook = (*f.surfaces)[s.surface];
    const std::uint64_t key = BakeKey(bestLook, s.seed, static_cast<int>(kLocalSize));
    localCloudy_ = bestLook.kind == SurfaceKind::Terrestrial && bestLook.cloudCover > 0.0f;
    // Donde esta la camara vista desde el cuerpo: el centro de la vista, girado al cuerpo y de signo contrario.
    const Vec3f q{s.viewToBody.x, s.viewToBody.y, s.viewToBody.z};
    const Vec3f v = s.viewCenter * -1.0f;
    const Vec3f rotated = v + Cross(q, Cross(q, v) + v * s.viewToBody.w) * 2.0f;
    const float len = Length(rotated);
    if (len < 1e-6f) return;
    const Vec3f centre = rotated * (1.0f / len);
    // Hasta el horizonte y un poco mas, sin pasar de 72 grados (tangente 3).
    const float altitude = std::max(s.distance / std::max(s.radius, 1e-6f), 1.0001f);
    const float angle = std::min(std::acos(std::min(1.0f / altitude, 1.0f)) + 0.06f, 1.25f);
    const float halfWidth = std::tan(angle);
    cameraDir_[0] = centre.x, cameraDir_[1] = centre.y, cameraDir_[2] = centre.z;
    cameraKey_ = key;

    const auto describe = [&](LocalTile& t) {
        t.key = key;
        t.center[0] = centre.x;
        t.center[1] = centre.y;
        t.center[2] = centre.z;
        const Vec3f up = std::fabs(centre.y) < 0.9f ? Vec3f{0, 1, 0} : Vec3f{1, 0, 0};
        const Vec3f ax = Normalize(Cross(up, centre));
        const Vec3f ay = Cross(centre, ax);
        t.axisX[0] = ax.x, t.axisX[1] = ax.y, t.axisX[2] = ax.z;
        t.axisY[0] = ay.x, t.axisY[1] = ay.y, t.axisY[2] = ay.z;
        t.halfWidth = halfWidth;
        t.radius = s.radius;
        // Como SurfaceDetail (FrameBuilder): los texeles por radian en el centro de la baldosa.
        t.detail = std::clamp(std::log2(static_cast<float>(kLocalSize) / (2.0f * halfWidth) / 3.0f) + 0.5f, 1.0f, 12.0f);
    };
    // La que se ve sigue valiendo mientras la camara no se aparte una quinta parte del angulo y el horizonte
    // no cambie mucho; si no, se pinta otra en la capa de atras.
    const auto stale = [&](const LocalTile& t) {
        if (t.key != key) return true;
        const float moved = std::acos(std::clamp(centre.x * t.center[0] + centre.y * t.center[1] + centre.z * t.center[2], -1.0f, 1.0f));
        const float shownAngle = std::atan(t.halfWidth);
        return moved > 0.2f * shownAngle || halfWidth > t.halfWidth * 1.05f || halfWidth < t.halfWidth * 0.7f;
    };
    if (localShown_.key == key && localRows_ < 0 && !stale(localShown_)) {
        // Nada que hacer.
    } else if (localRows_ < 0 || stale(localJob_)) {
        describe(localJob_);   // empieza (o vuelve a empezar, si la que se pintaba ya no sirve)
        localRows_ = 0;
    }
    if (localRows_ >= 0) localJobInstance_ = best;
    // La que se ve se usa siempre que sea de este planeta, aunque toque repintar: lo que quede fuera de ella lo
    // resuelve cada pixel (LocalSurface devuelve false y se pasa al horneado entero o al calculo en vivo).
    if (localShown_.key == key) {
        localShownInstance_ = best;
        gpuSpheres_[static_cast<std::size_t>(best)].bake.a += 2.0f;
        if (localCloudy_ && cloudReady_ && cloudShown_.key == key) gpuSpheres_[static_cast<std::size_t>(best)].bake.a += 4.0f;
    }
}

SDL_GPUGraphicsPipeline* SdlGpuBackend::CreateCloudBakePipeline() {
    SDL_GPUShaderCreateInfo info{};
    info.format = SDL_GPU_SHADERFORMAT_DXIL;
    info.code = gVsPost;
    info.code_size = sizeof(gVsPost);
    info.entrypoint = "main";
    info.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    SDL_GPUShader* vertex = SDL_CreateGPUShader(device_, &info);
    SDL_GPUShaderCreateInfo finfo{};
    finfo.format = SDL_GPU_SHADERFORMAT_DXIL;
    finfo.code = gPsCloudBake;
    finfo.code_size = sizeof(gPsCloudBake);
    finfo.entrypoint = "main";
    finfo.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    finfo.num_samplers = 5;
    finfo.num_uniform_buffers = 3;   // SphereCB (la hora), BakeCB (la esfera) y LocalCB (la geometria)
    finfo.num_storage_buffers = 2;
    SDL_GPUShader* fragment = SDL_CreateGPUShader(device_, &finfo);
    SDL_GPUGraphicsPipeline* pipeline = nullptr;
    if (vertex && fragment) {
        SDL_GPUColorTargetDescription target{};
        target.format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
        target.blend_state = MakeBlendState(static_cast<int>(Blend::Opaque));
        SDL_GPUGraphicsPipelineCreateInfo p{};
        p.vertex_shader = vertex;
        p.fragment_shader = fragment;
        p.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        p.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        p.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        p.target_info.color_target_descriptions = &target;
        p.target_info.num_color_targets = 1;
        pipeline = SDL_CreateGPUGraphicsPipeline(device_, &p);
    }
    if (!pipeline) lastError_ = std::string("Pipeline de las nubes de la baldosa: ") + SDL_GetError();
    if (vertex) SDL_ReleaseGPUShader(device_, vertex);
    if (fragment) SDL_ReleaseGPUShader(device_, fragment);
    return pipeline;
}

void SdlGpuBackend::DrawCloudBake(SDL_GPUCommandBuffer* cmd, float time) {
    // Solo mientras se ve una baldosa de un planeta con nubes.
    if (!cloudPipeline_ || !localCloudy_ || localShownInstance_ < 0) {
        cloudRows_ = -1;
        return;
    }
    if (!cloudTile_) {
        SDL_GPUTextureCreateInfo t{};
        t.type = SDL_GPU_TEXTURETYPE_2D_ARRAY;
        t.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
        t.width = t.height = kCloudSize;
        t.layer_count_or_depth = 2;
        t.num_levels = 1;
        t.format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
        cloudTile_ = SDL_CreateGPUTexture(device_, &t);
        if (!cloudTile_) {
            SDL_ReleaseGPUGraphicsPipeline(device_, cloudPipeline_);
            cloudPipeline_ = nullptr;
            return;
        }
    }
    // Cada ciclo copia la geometria de la baldosa que se ve en ese momento.
    if (cloudRows_ < 0) {
        cloudJob_ = localShown_;
        cloudRows_ = 0;
    }
    const int size = static_cast<int>(kCloudSize);
    const int first = cloudRows_, last = std::min(first + (size + kCloudCycleFrames - 1) / kCloudCycleFrames, size);
    const int layer = 1 - cloudLayer_;
    SDL_GPUColorTargetInfo target{};
    target.texture = cloudTile_;
    target.layer_or_depth_plane = static_cast<Uint32>(layer);
    target.load_op = first == 0 ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    target.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &target, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, cloudPipeline_);
    const SDL_GPUViewport viewport{0.0f, 0.0f, static_cast<float>(size), static_cast<float>(size), 0.0f, 1.0f};
    SDL_SetGPUViewport(pass, &viewport);
    const SDL_Rect scissor{0, first, size, last - first};
    SDL_SetGPUScissor(pass, &scissor);
    BindBakeSamplers(pass, true);
    BindSphereFragmentBuffers(pass);
    SphereUniforms sphere{};
    FillShape(sphere);
    sphere.time = time;
    SDL_PushGPUFragmentUniformData(cmd, 0, &sphere, sizeof(sphere));
    const struct { std::uint32_t instance; float width, height, detail; } job{static_cast<std::uint32_t>(localShownInstance_), static_cast<float>(size), static_cast<float>(size), 0.0f};
    SDL_PushGPUFragmentUniformData(cmd, 1, &job, sizeof(job));
    float local[24];
    FillLocal(local, localShown_, localLayer_, kLocalSize);
    FillLocal(local + 12, cloudJob_, layer, kCloudSize);
    SDL_PushGPUFragmentUniformData(cmd, 2, local, sizeof(local));
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    cloudRows_ = last;
    if (last >= size) {
        cloudShown_ = cloudJob_;
        cloudLayer_ = layer;
        cloudReady_ = true;
        cloudRows_ = -1;   // el siguiente fotograma empieza otro ciclo, con la hora nueva
        ++cloudCycles_;
    }
}

bool SdlGpuBackend::EnsureLocalTargets() {
    if (localColor_ && localSlope_) return true;
    if (!localPipeline_) return false;
    Uint32 levels = 1;
    while ((kLocalSize >> levels) >= 4) ++levels;
    SDL_GPUTextureCreateInfo t{};
    t.type = SDL_GPU_TEXTURETYPE_2D_ARRAY;
    t.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    t.width = t.height = kLocalSize;
    t.layer_count_or_depth = 2;
    t.num_levels = levels;
    t.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    localColor_ = SDL_CreateGPUTexture(device_, &t);
    t.format = SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT;
    localSlope_ = SDL_CreateGPUTexture(device_, &t);
    if (!localColor_ || !localSlope_) {
        for (SDL_GPUTexture** p : {&localColor_, &localSlope_}) {
            if (*p) SDL_ReleaseGPUTexture(device_, *p);
            *p = nullptr;
        }
        // Sin memoria: se suelta la tuberia y no se vuelve a intentar; de cerca se sigue calculando en vivo.
        SDL_ReleaseGPUGraphicsPipeline(device_, localPipeline_);
        localPipeline_ = nullptr;
        return false;
    }
    return true;
}

void SdlGpuBackend::PushLocalUniforms(SDL_GPUCommandBuffer* cmd) {
    const struct { std::uint32_t instance; float width, height, detail; } bake{0, 0.0f, 0.0f, 0.0f};
    SDL_PushGPUFragmentUniformData(cmd, 1, &bake, sizeof(bake));
    float local[24];
    FillLocal(local, localShown_, localLayer_, kLocalSize);
    FillLocal(local + 12, cloudShown_, cloudLayer_, kCloudSize);
    SDL_PushGPUFragmentUniformData(cmd, 2, local, sizeof(local));
}

void SdlGpuBackend::DrawLocalBake(SDL_GPUCommandBuffer* cmd) {
    if (localRows_ < 0 || localJobInstance_ < 0 || !localPipeline_ || !EnsureLocalTargets()) return;
    const int size = static_cast<int>(kLocalSize);
    const int rows = std::clamp(kLocalPixelsPerFrame / size, 16, size);
    const int first = localRows_, last = std::min(first + rows, size);
    const int layer = 1 - localLayer_;
    SDL_GPUColorTargetInfo targets[2]{};
    for (int k = 0; k < 2; ++k) {
        targets[k].texture = k == 0 ? localColor_ : localSlope_;
        targets[k].layer_or_depth_plane = static_cast<Uint32>(layer);
        targets[k].load_op = first == 0 ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
        targets[k].store_op = SDL_GPU_STOREOP_STORE;
    }
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, targets, 2, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, localPipeline_);
    const SDL_GPUViewport viewport{0.0f, 0.0f, static_cast<float>(size), static_cast<float>(size), 0.0f, 1.0f};
    SDL_SetGPUViewport(pass, &viewport);
    const SDL_Rect scissor{0, first, size, last - first};
    SDL_SetGPUScissor(pass, &scissor);
    BindBakeSamplers(pass, true);
    BindSphereFragmentBuffers(pass);
    SphereUniforms sphere{};
    FillShape(sphere);
    SDL_PushGPUFragmentUniformData(cmd, 0, &sphere, sizeof(sphere));
    const struct { std::uint32_t instance; float width, height, detail; } job{static_cast<std::uint32_t>(localJobInstance_), static_cast<float>(size), static_cast<float>(size), localJob_.detail};
    SDL_PushGPUFragmentUniformData(cmd, 1, &job, sizeof(job));
    float local[24];
    FillLocal(local, localJob_, layer, kLocalSize);
    FillLocal(local + 12, cloudShown_, cloudLayer_, kCloudSize);
    SDL_PushGPUFragmentUniformData(cmd, 2, local, sizeof(local));
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    localRows_ = last;
    if (last >= size) {
        SDL_GenerateMipmapsForGPUTexture(cmd, localColor_);
        SDL_GenerateMipmapsForGPUTexture(cmd, localSlope_);
        localShown_ = localJob_;
        localLayer_ = layer;
        localRows_ = -1;
        ++localTilesBuilt_;
        groundTile_ = localJob_;   // su pendiente se descarga en el fotograma siguiente (UpdateGround)
        groundLayer_ = layer;
        groundWanted_ = true;
    }
}

void SdlGpuBackend::DrawPlanetBake(SDL_GPUCommandBuffer* cmd) {
    if (bakeJob_ < 0 || bakeJobInstance_ < 0 || !bakeColor_ || !bakePipeline_) return;
    BakeSlot& slot = bakeSlots_[bakeJob_];
    const int width = bakeTextureWidth_, height = bakeTextureWidth_ / 2;
    // Unos 1,5 millones de pixeles por fotograma: con 4096 x 2048, unas 360 filas (seis fotogramas).
    const int rows = std::clamp(1500000 / width, 16, height);
    const int first = slot.rows, last = std::min(first + rows, height);

    SDL_GPUColorTargetInfo targets[2]{};
    for (int k = 0; k < 2; ++k) {
        targets[k].texture = k == 0 ? bakeColor_ : bakeSlope_;
        targets[k].layer_or_depth_plane = static_cast<Uint32>(bakeJob_);
        targets[k].load_op = first == 0 ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
        targets[k].store_op = SDL_GPU_STOREOP_STORE;
    }
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, targets, 2, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, bakePipeline_);
    const SDL_GPUViewport viewport{0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f};
    SDL_SetGPUViewport(pass, &viewport);
    const SDL_Rect scissor{0, first, width, last - first};
    SDL_SetGPUScissor(pass, &scissor);
    BindBakeSamplers(pass, true);   // no se lee de lo que se esta pintando
    BindSphereFragmentBuffers(pass);
    SphereUniforms sphere{};
    FillShape(sphere);
    SDL_PushGPUFragmentUniformData(cmd, 0, &sphere, sizeof(sphere));
    struct { std::uint32_t instance; float width, height, detail; } job{static_cast<std::uint32_t>(bakeJobInstance_), static_cast<float>(width), static_cast<float>(height), bakeJobDetail_};
    SDL_PushGPUFragmentUniformData(cmd, 1, &job, sizeof(job));
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);

    slot.rows = last;
    bakeRowsDrawn_ += static_cast<std::uint64_t>(last - first);
    if (last >= height) {
        // Terminado: los mipmaps para verlo sin parpadeo cuando un texel es mas pequeno que un pixel.
        SDL_GenerateMipmapsForGPUTexture(cmd, bakeColor_);
        SDL_GenerateMipmapsForGPUTexture(cmd, bakeSlope_);
        slot.ready = true;
        bakeJob_ = -1;
    }
}

void SdlGpuBackend::Render(const FramePacket& f) {
    if (!device_ || f.width <= 0 || f.height <= 0) return;

    EnsureBakeTargets();
    if (!rootGridDummy_) {
        SDL_GPUBufferCreateInfo info{};
        info.usage = SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ;
        info.size = 64;
        rootGridDummy_ = SDL_CreateGPUBuffer(device_, &info);
    }
    mainFrame_ = true;
    BuildGpuData(f);
    mainFrame_ = false;
    // La rejilla de raices que pide ScheduleBakes: se arma aqui, en sus propios command buffers, y se usa
    // desde el fotograma siguiente.
    // Si falla, no se reintenta con el mismo planeta (seria una espera a la tarjeta en cada fotograma).
    if (rootWanted_ && rootSeed_ != rootWantedSeed_) {
        rootReady_ = false;
        rootSeed_ = rootWantedSeed_;
        BuildRootGrid(rootWantedSeed_);
    }
    UpdateGround();
    const auto spriteBytes = static_cast<std::uint32_t>(gpuSprites_.size() * sizeof(GpuSprite));
    const auto lineBytes = static_cast<std::uint32_t>(gpuLines_.size() * sizeof(GpuLine));
    const auto sphereBytes = static_cast<std::uint32_t>(gpuSpheres_.size() * sizeof(GpuSphere));
    const auto meshBytes = static_cast<std::uint32_t>(gpuMeshes_.size() * sizeof(GpuMeshInstance));
    if (!EnsureTarget(f.width, f.height) || !EnsureBuffers(spriteBytes, lineBytes, sphereBytes, meshBytes)) return;

    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device_);
    if (!cmd) {
        lastError_ = std::string("SDL_AcquireGPUCommandBuffer: ") + SDL_GetError();
        return;
    }
    samplerWrites_ = 0;
    UploadGpuData(cmd);
    DrawPlanetBake(cmd);   // antes de la escena: lee las esferas recien subidas y escribe en las texturas del horneado
    DrawLocalBake(cmd);    // y unas filas de la baldosa local, si se esta pintando
    DrawCloudBake(cmd, static_cast<float>(std::fmod(f.time, 3600.0)));   // y un cuarto de sus nubes

    // Sombras de la nave sobre si misma: antes que nada, la nave vista desde su estrella.
    // Detras de la sombra (20 floats), las lamparas (PointLight): cuantas hay y, de cada una,
    // posicion y alcance (km) y color. Es el MeshCB de mesh.hlsl.
    float shadowUniforms[20 + 4 + 12 * kMaxPointLights] = {};
    if (!DrawShadowMap(cmd, f, shadowUniforms)) shadowUniforms[16] = 0.0f;
    PackLamps(f, shadowUniforms);
    // Con el cubemap pintado, mesh.hlsl refleja el entorno: [22] = hay entorno, [23] = su ultima mip.
    if (DrawEnvironment(cmd, f)) {
        shadowUniforms[22] = 1.0f;
        shadowUniforms[23] = static_cast<float>(kEnvLevels - 1);
    }
    // Con oclusion de ambiente, las mallas dejan en el alfa la parte de su luz que es ambiente ([22] + 2), y lo
    // que no es malla se queda con el alfa 0 del fondo: ao.hlsl no lo toca.
    const bool aoOn = ambientOcclusion_ && aoPipeline_ && lensSource_;
    if (aoOn) shadowUniforms[22] += 2.0f;

    SDL_GPUColorTargetInfo color{};
    color.texture = scene_;
    color.clear_color = {f.clearColor.r, f.clearColor.g, f.clearColor.b, aoOn ? 0.0f : 1.0f};
    color.load_op = SDL_GPU_LOADOP_CLEAR;
    color.store_op = SDL_GPU_STOREOP_STORE;
    color.cycle = true;

    SDL_GPUDepthStencilTargetInfo depth{};
    depth.texture = depth_;
    depth.clear_depth = 0.0f;  // Z invertida: 0 es el infinito
    depth.load_op = SDL_GPU_LOADOP_CLEAR;
    depth.store_op = SDL_GPU_STOREOP_STORE;  // la nebulosa y el agujero negro la leen
    depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    depth.cycle = true;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &color, 1, &depth);

    const auto bindTexture = [&](TextureId id, SDL_GPUSampler* sampler) {
        const TextureId valid = id < textures_.size() ? id : kWhiteTexture;
        SDL_GPUTextureSamplerBinding binding{textures_[valid], sampler};
        SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
    };

    FrameUniforms frame{};
    frame.projection = f.projection;
    frame.viewportW = static_cast<float>(f.width);
    frame.viewportH = static_cast<float>(f.height);
    frame.firstInstance = 0;
    // Suavizado temporal: la proyeccion se mueve una fraccion de pixel (8 puntos de Halton 2,3). Se suma a
    // x e y de recorte lo proporcional a w (= z), asi el desplazamiento en pantalla es el mismo a toda
    // distancia. El cielo, la nebulosa y los agujeros negros no tiemblan: no tienen dientes que quitar.
    const bool taaOn = taa_ && taaPipeline_ && taaHistory_[0] && taaHistory_[1];
    taaJitter_[0] = taaJitter_[1] = 0.0f;
    if (taaOn) {
        taaFrame_ = taaFrame_ % 8 + 1;
        taaJitter_[0] = 2.0f * (Halton(taaFrame_, 2) - 0.5f) / static_cast<float>(sceneWidth_);
        taaJitter_[1] = -2.0f * (Halton(taaFrame_, 3) - 0.5f) / static_cast<float>(sceneHeight_);
        frame.projection.m[2][0] += taaJitter_[0];
        frame.projection.m[2][1] += taaJitter_[1];
    } else {
        taaValid_ = false;
    }
    SDL_PushGPUVertexUniformData(cmd, 0, &frame, sizeof(frame));

    const auto drawSprites = [&](std::uint32_t first, std::uint32_t count) {
        BatchUniforms batch{first, 0, 0, 0};
        SDL_PushGPUVertexUniformData(cmd, 1, &batch, sizeof(batch));
        SDL_DrawGPUPrimitives(pass, 6, count, 0, 0);
    };

    const bool flat = flatBackdrop_ != kNoTexture && flatBackdrop_ < textures_.size();
    if (flat || (f.skyTexture != kNoTexture && f.skyTexture < textures_.size())) {
        SkyUniforms sky{};
        sky.cameraToWorld = InverseAffine(f.viewRotation);
        sky.tint = flat ? Color{1.0f, 1.0f, 1.0f, 1.0f} : f.skyTint;
        sky.viewportW = frame.viewportW;
        sky.viewportH = frame.viewportH;
        sky.focalPx = f.focalPx;
        sky.pad = flat ? 1.0f : 0.0f;
        SDL_PushGPUFragmentUniformData(cmd, 0, &sky, sizeof(sky));
        SDL_BindGPUGraphicsPipeline(pass, skyPipeline_);
        bindTexture(flat ? flatBackdrop_ : f.skyTexture, flat ? clampSampler_ : repeatSampler_);
        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    }

    const auto bindSpriteBuffers = [&] {
        SDL_GPUBuffer* buffers[] = {spriteBuffer_, lineBuffer_};
        SDL_BindGPUVertexStorageBuffers(pass, 0, buffers, 2);
    };
    bindSpriteBuffers();

    if (skyStarCount_ > 0) {
        SDL_BindGPUGraphicsPipeline(pass, additivePipeline_);
        bindTexture(kGlowTexture, clampSampler_);
        drawSprites(0, skyStarCount_);
    }

    // Las esferas van antes que lo transparente: escriben la profundidad que lo oculta.
    SphereUniforms sphere{};
    sphere.nearZ = f.nearZ;
    FillShape(sphere);
    sphere.time = static_cast<float>(std::fmod(f.time, 3600.0));
    sphere.starBoost = f.post.starBoost;  // las estrellas superan 1 y el bloom las hace brillar
    sphere.detail = static_cast<float>(f.post.detail);
    if (f.fogDistance > 0.0f) {
        // Dentro de una nebulosa el gas brilla por todos lados: el lado de noche no queda negro, sino
        // teñido del color de la nube.
        const Color tint = FogTint(f);
        sphere.ambient[0] = tint.r;
        sphere.ambient[1] = tint.g;
        sphere.ambient[2] = tint.b;
        sphere.ambient[3] = 1.0f;
    }
    if (worldSphereCount_ > 0) {
        SDL_PushGPUFragmentUniformData(cmd, 0, &sphere, sizeof(sphere));
        SDL_BindGPUGraphicsPipeline(pass, spherePipeline_);
        PushLocalUniforms(cmd);
        BindBakeSamplers(pass, false);
        SDL_BindGPUVertexStorageBuffers(pass, 0, &sphereBuffer_, 1);
        BindSphereFragmentBuffers(pass);
        SDL_DrawGPUPrimitives(pass, 6, worldSphereCount_, 0, 0);
        bindSpriteBuffers();
    }

    // glow: solo los hologramas, que van despues de lo opaco y de las nubes; si no, todo lo demas. Los hologramas de
    // primer plano (el interior de la nave) van despues de lo opaco de primer plano: si no, lo opaco los taparia.
    // soft: las de borde suave (cejas, pestanas), despues de lo opaco de su plano.
    const auto drawMeshes = [&](bool foreground, bool glow = false, bool soft = false) {
        SDL_GPUGraphicsPipeline* bound = glow ? meshGlowPipeline_ : soft ? meshSoftPipeline_ : meshPipeline_;
        SDL_BindGPUGraphicsPipeline(pass, bound);
        SDL_BindGPUVertexStorageBuffers(pass, 0, &meshBuffer_, 1);
        SDL_PushGPUFragmentUniformData(cmd, 0, shadowUniforms, sizeof(shadowUniforms));
        SDL_GPUTexture* shadowTexture = shadowMap_ ? shadowMap_ : textures_[kWhiteTexture];
        for (const MeshBatch& b : f.meshBatches) {
            if (b.glow != glow || (b.soft && !b.glow) != soft || b.foreground != foreground || b.mesh >= meshes_.size() || !meshes_[b.mesh].vertices) continue;
            SDL_GPUGraphicsPipeline* wanted = glow ? meshGlowPipeline_ : soft ? (b.furDepth ? meshFurPipeline_ : meshSoftPipeline_) : b.doubleSided ? meshTwoSidedPipeline_ : meshPipeline_;
            if (!SpendSamplers(6)) {
                // El monton de muestreadores no da para mas: se sigue en otro command buffer, cargando
                // lo ya pintado. Los uniformes son de cada command buffer y hay que volver a darlos.
                SDL_EndGPURenderPass(pass);
                cmd = NextCommandBuffer(cmd);
                SpendSamplers(6);
                color.load_op = SDL_GPU_LOADOP_LOAD;
                color.cycle = false;
                depth.load_op = SDL_GPU_LOADOP_LOAD;
                depth.cycle = false;
                pass = SDL_BeginGPURenderPass(cmd, &color, 1, &depth);
                SDL_PushGPUFragmentUniformData(cmd, 0, shadowUniforms, sizeof(shadowUniforms));
                bound = nullptr;
            }
            if (wanted != bound) {
                bound = wanted;
                SDL_BindGPUGraphicsPipeline(pass, bound);
                SDL_BindGPUVertexStorageBuffers(pass, 0, &meshBuffer_, 1);
            }
            const GpuMesh& mesh = meshes_[b.mesh];
            FrameUniforms batch = frame;
            batch.firstInstance = b.first;
            SDL_PushGPUVertexUniformData(cmd, 0, &batch, sizeof(batch));
            {
                // Color, relieve y oclusion-rugosidad-metal (SetTextureMaps); sin mapas, los neutros.
                const TextureId base = b.texture < textures_.size() ? b.texture : kWhiteTexture;
                TextureId normal = flatNormal_, orm = plainOrm_;
                if (base < textureMaps_.size()) {
                    if (textureMaps_[base][0] < textures_.size()) normal = textureMaps_[base][0];
                    if (textureMaps_[base][1] < textures_.size()) orm = textureMaps_[base][1];
                }
                const TextureId bake = b.bake != 0 && b.bake < textures_.size() ? b.bake : plainBake_;
                SDL_GPUTextureSamplerBinding maps[6] = {{textures_[base], meshSampler_}, {textures_[normal], meshSampler_}, {textures_[orm], meshSampler_}, {shadowTexture, pointSampler_}, {textures_[bake], meshSampler_}, {envCube_, postSampler_}};
                SDL_BindGPUFragmentSamplers(pass, 0, maps, 6);
            }
            SDL_GPUBufferBinding vertices{mesh.vertices, 0};
            SDL_GPUBufferBinding indices{mesh.indices, 0};
            SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
            SDL_BindGPUIndexBuffer(pass, &indices, SDL_GPU_INDEXELEMENTSIZE_32BIT);
            SDL_DrawGPUIndexedPrimitives(pass, mesh.indexCount, b.count, 0, 0, 0);
        }
        SDL_PushGPUVertexUniformData(cmd, 0, &frame, sizeof(frame));
    };
    bool hasForeground = false, hasGlow = false, hasForegroundGlow = false, hasSoft = false, hasForegroundSoft = false;
    for (const MeshBatch& b : f.meshBatches) {
        hasForeground = hasForeground || b.foreground;
        hasSoft = hasSoft || (b.soft && !b.glow && !b.foreground);
        hasForegroundSoft = hasForegroundSoft || (b.soft && !b.glow && b.foreground);
        hasGlow = hasGlow || (b.glow && !b.foreground);
        hasForegroundGlow = hasForegroundGlow || (b.glow && b.foreground);
    }
    if (!f.meshBatches.empty()) {
        drawMeshes(false);
        bindSpriteBuffers();
    }

    // Las nubes necesitan la profundidad de lo opaco; lineas y sprites van encima de ellas.
    if (!f.nebulae.empty() || f.fogDistance > 0.0f) {
        SDL_EndGPURenderPass(pass);
        DrawNebulae(cmd, f);
        color.load_op = SDL_GPU_LOADOP_LOAD;
        color.cycle = false;
        depth.load_op = SDL_GPU_LOADOP_LOAD;
        depth.cycle = false;
        pass = SDL_BeginGPURenderPass(cmd, &color, 1, &depth);
        bindSpriteBuffers();
    }

    // El halo y los rayos de las estrellas, encima de la niebla y sumando luz.
    if (worldSphereCount_ > 0) {
        SDL_PushGPUFragmentUniformData(cmd, 0, &sphere, sizeof(sphere));
        SDL_BindGPUGraphicsPipeline(pass, starHaloPipeline_);
        BindBakeSamplers(pass, false);
        SDL_BindGPUVertexStorageBuffers(pass, 0, &sphereBuffer_, 1);
        SDL_BindGPUFragmentStorageBuffers(pass, 0, &sphereBuffer_, 1);
        SDL_DrawGPUPrimitives(pass, 6, worldSphereCount_, 0, 0);
        bindSpriteBuffers();
    }

    if (hasSoft) {
        drawMeshes(false, false, true);
        bindSpriteBuffers();
    }
    if (hasGlow) {
        drawMeshes(false, true);
        bindSpriteBuffers();
    }

    // La censura, en cuanto la piel esta pintada: antes de las lentes, que la curvarian sin su mascara.
    if (HasCensored(f, false)) {
        SDL_EndGPURenderPass(pass);
        cmd = DrawCensor(cmd, f, &frame, 0, scene_, depth_, censor_, sceneWidth_, sceneHeight_);
        color.load_op = SDL_GPU_LOADOP_LOAD;
        color.cycle = false;
        depth.load_op = SDL_GPU_LOADOP_LOAD;
        depth.cycle = false;
        pass = SDL_BeginGPURenderPass(cmd, &color, 1, &depth);
        SDL_PushGPUVertexUniformData(cmd, 0, &frame, sizeof(frame));
        bindSpriteBuffers();
    }

    if (!gpuLines_.empty()) {
        SDL_BindGPUGraphicsPipeline(pass, linePipeline_);
        SDL_DrawGPUPrimitives(pass, 6, static_cast<Uint32>(gpuLines_.size()), 0, 0);
    }

    // Los sprites del mundo, en un pase sin profundidad enlazada: la leen como textura para fundirse
    // con lo que atraviesan (una estela con el casco, una explosion con la roca). Sin lente de
    // curvatura van despues de la nave, que se dibuja al final: asi una estela que pasa por delante
    // del casco se ve delante y se funde con el. Con la lente van antes, para que ella los curve.
    bool lensActive = false;
    for (const PostEffect& e : effects_) lensActive = lensActive || (e.enabled && e.behindForeground);
    const auto drawWorldSprites = [&] {
        color.load_op = SDL_GPU_LOADOP_LOAD;
        color.cycle = false;
        pass = SDL_BeginGPURenderPass(cmd, &color, 1, nullptr);
        bindSpriteBuffers();
        // Si van despues del velo de niebla de pantalla, se velan en el shader en la misma medida.
        const float soft[4] = {f.nearZ, hasScreenTint_ && !lensActive ? f.screenTint.a : 0.0f, 0, 0};
        SDL_PushGPUFragmentUniformData(cmd, 0, soft, sizeof(soft));
        bool additiveBound = false, anyBound = false;
        for (const SpriteBatch& b : f.batches) {
            const bool additive = b.blend == BlendMode::Additive;
            if (!SpendSamplers(2)) {  // como en las mallas: otro command buffer
                SDL_EndGPURenderPass(pass);
                cmd = NextCommandBuffer(cmd);
                SpendSamplers(2);
                pass = SDL_BeginGPURenderPass(cmd, &color, 1, nullptr);
                bindSpriteBuffers();
                SDL_PushGPUVertexUniformData(cmd, 0, &frame, sizeof(frame));
                SDL_PushGPUFragmentUniformData(cmd, 0, soft, sizeof(soft));
                anyBound = false;
            }
            if (!anyBound || additive != additiveBound) {
                SDL_BindGPUGraphicsPipeline(pass, additive ? softAdditivePipeline_ : softAlphaPipeline_);
                additiveBound = additive;
                anyBound = true;
            }
            const TextureId valid = b.texture < textures_.size() ? b.texture : kWhiteTexture;
            SDL_GPUTextureSamplerBinding bindings[2] = {{textures_[valid], clampSampler_}, {depth_, pointSampler_}};
            SDL_BindGPUFragmentSamplers(pass, 0, bindings, 2);
            drawSprites(worldSpriteFirst_ + b.first, b.count);
        }
        SDL_EndGPURenderPass(pass);
    };
    if (lensActive && !f.batches.empty()) {
        SDL_EndGPURenderPass(pass);
        drawWorldSprites();
        depth.load_op = SDL_GPU_LOADOP_LOAD;
        depth.cycle = false;
        pass = SDL_BeginGPURenderPass(cmd, &color, 1, &depth);
        bindSpriteBuffers();
    }

    if (hasScreenTint_) {
        SDL_BindGPUGraphicsPipeline(pass, alphaPipeline_);
        bindTexture(kWhiteTexture, clampSampler_);
        drawSprites(static_cast<std::uint32_t>(gpuSprites_.size()) - 1, 1);
    }
    SDL_EndGPURenderPass(pass);

    if (!f.blackHoles.empty()) DrawBlackHoles(cmd, f);

    // Efectos sobre la escena: leen una copia y escriben encima.
    for (const PostEffect& e : effects_) {
        if (!e.enabled || !e.behindForeground) continue;
        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTextureLocation from{scene_, 0, 0, 0, 0, 0};
        SDL_GPUTextureLocation to{lensSource_, 0, 0, 0, 0, 0};
        SDL_CopyGPUTextureToTexture(copy, &from, &to, static_cast<Uint32>(sceneWidth_), static_cast<Uint32>(sceneHeight_), 1, true);
        SDL_EndGPUCopyPass(copy);

        SDL_GPUColorTargetInfo out{};
        out.texture = scene_;
        out.load_op = SDL_GPU_LOADOP_LOAD;
        out.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPURenderPass* effect = SDL_BeginGPURenderPass(cmd, &out, 1, nullptr);
        EffectUniforms eu{static_cast<float>(f.width), static_cast<float>(f.height), static_cast<float>(std::fmod(f.time, 1000.0)), e.intensity, {}};
        std::memcpy(eu.params, e.params, sizeof(eu.params));
        SDL_PushGPUFragmentUniformData(cmd, 0, &eu, sizeof(eu));
        SDL_BindGPUGraphicsPipeline(effect, e.pipeline);
        SDL_GPUTextureSamplerBinding source{lensSource_, postSampler_};
        SDL_BindGPUFragmentSamplers(effect, 0, &source, 1);
        SDL_DrawGPUPrimitives(effect, 3, 1, 0, 0);
        SDL_EndGPURenderPass(effect);
    }

    // Lo que va por delante de las lentes: ya no puede salir en ellas.
    if (hasForeground) {
        color.load_op = SDL_GPU_LOADOP_LOAD;
        color.cycle = false;
        depth.load_op = SDL_GPU_LOADOP_LOAD;
        depth.cycle = false;
        pass = SDL_BeginGPURenderPass(cmd, &color, 1, &depth);
        drawMeshes(true);
        if (hasForegroundSoft) drawMeshes(true, false, true);
        if (hasForegroundGlow) drawMeshes(true, true);
        SDL_EndGPURenderPass(pass);
    }
    // Con todas las mallas opacas ya pintadas, y antes de la censura, que difumina lo que hay en scene_.
    if (aoOn) DrawAmbientOcclusion(cmd, f);
    if (hasForeground && HasCensored(f, true)) cmd = DrawCensor(cmd, f, &frame, 1, scene_, depth_, censor_, sceneWidth_, sceneHeight_);
    if (!lensActive && !f.batches.empty()) drawWorldSprites();

    // Antes de los destellos y el bloom: esos no tiemblan y se pintan sobre la imagen ya suavizada.
    if (taaOn) DrawTaa(cmd, f);
    cmd = DrawFlares(cmd, f);
    if (f.post.bloom) DrawBloom(cmd, f);
    DrawComposite(cmd, f);
    envHistory_ = true;  // scene_ y depth_ ya guardan este fotograma: el entorno del siguiente lee de ellos

    // La capa va en su propia pasada, sin depth buffer, para no depender de sus pipelines.
    SDL_GPUColorTargetInfo keep{};
    keep.texture = target_;
    keep.load_op = SDL_GPU_LOADOP_LOAD;
    keep.store_op = SDL_GPU_STOREOP_STORE;
    if (overlay_) {
        // La interfaz necesita su parte del monton de muestreadores.
        if (!SpendSamplers(kOverlaySamplers)) {
            cmd = NextCommandBuffer(cmd);
            SpendSamplers(kOverlaySamplers);
        }
        overlay_->Prepare(cmd);
        // Para las consolas holograficas la interfaz va a su textura, sobre fondo negro.
        SDL_GPUColorTargetInfo hud{};
        const bool toHud = overlayToTexture_ && hudId_ < textures_.size();
        if (toHud) {
            EnsureHudTexture(f.width, f.height);
            hud.texture = textures_[hudId_];
            hud.clear_color = {0, 0, 0, 1};
            hud.load_op = SDL_GPU_LOADOP_CLEAR;
            hud.store_op = SDL_GPU_STOREOP_STORE;
        }
        // Holograma adaptativo: la interfaz va a una imagen transparente y una pasada a pantalla
        // completa la mezcla con la escena pixel a pixel (post.hlsl, PSHologram).
        const bool adaptive = !toHud && adaptiveOverlay_ && effectTarget_ && hologramPipeline_;
        if (adaptive) {
            hud.texture = effectTarget_;
            hud.clear_color = {0, 0, 0, 0};
            hud.load_op = SDL_GPU_LOADOP_CLEAR;
            hud.store_op = SDL_GPU_STOREOP_STORE;
            hud.cycle = true;
        }
        SDL_GPURenderPass* overlayPass = SDL_BeginGPURenderPass(cmd, toHud || adaptive ? &hud : &keep, 1, nullptr);
        overlay_->Draw(cmd, overlayPass);
        SDL_EndGPURenderPass(overlayPass);
        if (adaptive) {
            SDL_GPURenderPass* mix = SDL_BeginGPURenderPass(cmd, &keep, 1, nullptr);
            CompositeUniforms u{};
            u.exposure = f.post.exposure;
            SDL_PushGPUFragmentUniformData(cmd, 0, &u, sizeof(u));
            SDL_BindGPUGraphicsPipeline(mix, hologramPipeline_);
            SDL_GPUTextureSamplerBinding bindings[2] = {{scene_, postSampler_}, {effectTarget_, postSampler_}};
            SDL_BindGPUFragmentSamplers(mix, 0, bindings, 2);
            SDL_DrawGPUPrimitives(mix, 3, 1, 0, 0);
            SDL_EndGPURenderPass(mix);
        }
    }

    // La corona de una estrella en el mapa, debajo de su miniatura y en un rectangulo mayor.
    if (f.miniatureCorona && f.coronaW > 0 && f.coronaH > 0 && f.miniatureSize > 0) {
        NebulaUniforms u{};
        u.viewToWorld = f.coronaView.ToMatrix();
        u.viewportW = static_cast<float>(f.coronaW);
        u.viewportH = static_cast<float>(f.coronaH);
        u.focalPx = f.miniatureFocalPx;
        u.nearZ = f.nearZ;
        u.time = static_cast<float>(std::fmod(f.time, 3600.0));
        u.fogOrigin[0] = static_cast<float>(f.miniatureX - f.coronaX) + static_cast<float>(f.miniatureSize) * 0.5f;
        u.fogOrigin[1] = static_cast<float>(f.miniatureY - f.coronaY) + static_cast<float>(f.miniatureSize) * 0.5f;
        u.starCenter[0][0] = f.miniature.viewCenter.x;
        u.starCenter[0][1] = f.miniature.viewCenter.y;
        u.starCenter[0][2] = f.miniature.viewCenter.z;
        u.starCenter[0][3] = f.miniature.radius;
        u.starColor[0][0] = f.coronaColor.x;
        u.starColor[0][1] = f.coronaColor.y;
        u.starColor[0][2] = f.coronaColor.z;
        u.starColor[0][3] = f.coronaIntensity;
        u.starShape[0][0] = f.coronaSeed;
        u.starShape[0][1] = 1.0f;
        SDL_GPURenderPass* halo = SDL_BeginGPURenderPass(cmd, &keep, 1, nullptr);
        SDL_GPUViewport viewport{static_cast<float>(f.coronaX), static_cast<float>(f.coronaY), static_cast<float>(f.coronaW), static_cast<float>(f.coronaH), 0.0f, 1.0f};
        SDL_Rect scissor{f.coronaX, f.coronaY, f.coronaW, f.coronaH};
        SDL_SetGPUViewport(halo, &viewport);
        SDL_SetGPUScissor(halo, &scissor);
        SDL_PushGPUFragmentUniformData(cmd, 0, &u, sizeof(u));
        SDL_BindGPUGraphicsPipeline(halo, starCoronaPipeline_);
        SDL_GPUTextureSamplerBinding noise{noiseVolume_, repeatSampler_};
        SDL_BindGPUFragmentSamplers(halo, 0, &noise, 1);
        SDL_DrawGPUPrimitives(halo, 3, 1, 0, 0);
        SDL_EndGPURenderPass(halo);
    }

    // Miniatura: la misma esfera por pixel, en un rectangulo de la pantalla y encima de la capa.
    if (gpuSpheres_.size() > worldSphereCount_ && f.miniatureSize > 0) {
        depth.load_op = SDL_GPU_LOADOP_CLEAR;
        depth.store_op = SDL_GPU_STOREOP_DONT_CARE;
        depth.cycle = true;
        SDL_GPURenderPass* mini = SDL_BeginGPURenderPass(cmd, &keep, 1, &depth);
        const auto size = static_cast<float>(f.miniatureSize);
        SDL_GPUViewport viewport{static_cast<float>(f.miniatureX), static_cast<float>(f.miniatureY), size, size, 0.0f, 1.0f};
        SDL_Rect scissor{f.miniatureX, f.miniatureY, f.miniatureSize, f.miniatureSize};
        SDL_SetGPUViewport(mini, &viewport);
        SDL_SetGPUScissor(mini, &scissor);

        FrameUniforms miniFrame{};
        miniFrame.projection = PerspectiveReverseZ(f.miniatureFocalPx, size, size, f.nearZ);
        miniFrame.viewportW = miniFrame.viewportH = size;
        miniFrame.firstInstance = worldSphereCount_;
        SDL_PushGPUVertexUniformData(cmd, 0, &miniFrame, sizeof(miniFrame));
        sphere.starBoost = 1.0f;
        for (float& a : sphere.ambient) a = 0.0f;  // la miniatura del mapa no esta dentro de la nube
        SDL_PushGPUFragmentUniformData(cmd, 0, &sphere, sizeof(sphere));
        SDL_BindGPUGraphicsPipeline(mini, miniaturePipeline_);
        PushLocalUniforms(cmd);
        BindBakeSamplers(mini, false);
        SDL_BindGPUVertexStorageBuffers(mini, 0, &sphereBuffer_, 1);
        BindSphereFragmentBuffers(mini);
        SDL_DrawGPUPrimitives(mini, 6, 1, 0, 0);
        SDL_EndGPURenderPass(mini);
    }

    SDL_GPUTexture* swapchain = nullptr;
    Uint32 swapW = 0, swapH = 0;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, window_, &swapchain, &swapW, &swapH)) {
        lastError_ = std::string("Swapchain: ") + SDL_GetError();
    }
    if (swapchain) {
        SDL_GPUBlitInfo blit{};
        blit.source.texture = target_;
        blit.source.w = static_cast<Uint32>(f.width);
        blit.source.h = static_cast<Uint32>(f.height);
        blit.destination.texture = swapchain;
        blit.destination.w = swapW;
        blit.destination.h = swapH;
        blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
        blit.filter = SDL_GPU_FILTER_LINEAR;
        SDL_BlitGPUTexture(cmd, &blit);
        ++presentedFrames_;
    }

    if (!screenshotPath_.empty()) SaveScreenshot(cmd);
    else SDL_SubmitGPUCommandBuffer(cmd);
}

TextureId SdlGpuBackend::HudTexture() {
    if (!device_) return kNoTexture;
    if (hudId_ == kNoTexture) {
        textures_.push_back(nullptr);
        hudId_ = static_cast<TextureId>(textures_.size() - 1);
        EnsureHudTexture(std::max(targetWidth_, 16), std::max(targetHeight_, 16));
    }
    return hudId_;
}

void SdlGpuBackend::EnsureHudTexture(int width, int height) {
    if (hudId_ >= textures_.size()) return;
    static int hudW = 0, hudH = 0;
    if (textures_[hudId_] && hudW == width && hudH == height) return;
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = kTargetFormat;
    info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = static_cast<Uint32>(std::max(width, 1));
    info.height = static_cast<Uint32>(std::max(height, 1));
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    SDL_GPUTexture* texture = SDL_CreateGPUTexture(device_, &info);
    if (!texture) return;
    if (textures_[hudId_]) SDL_ReleaseGPUTexture(device_, textures_[hudId_]);  // SDL espera a que la GPU acabe con ella
    textures_[hudId_] = texture;
    hudW = width;
    hudH = height;
}

TextureId SdlGpuBackend::ViewTexture(int slot, int width, int height) {
    if (!device_ || slot < 0 || slot >= kMaxViews) return kNoTexture;
    View& v = views_[slot];
    if (v.color) return v.id;
    const auto make = [&](SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage) {
        SDL_GPUTextureCreateInfo info{};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = format;
        info.usage = usage;
        info.width = static_cast<Uint32>(std::max(width, 1));
        info.height = static_cast<Uint32>(std::max(height, 1));
        info.layer_count_or_depth = 1;
        info.num_levels = 1;
        return SDL_CreateGPUTexture(device_, &info);
    };
    v.color = make(kSceneFormat, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
    v.depth = make(kDepthFormat, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET);
    if (!v.color || !v.depth) {
        lastError_ = std::string("Vista extra: ") + SDL_GetError();
        if (v.color) SDL_ReleaseGPUTexture(device_, v.color);
        if (v.depth) SDL_ReleaseGPUTexture(device_, v.depth);
        v = View{};
        return kNoTexture;
    }
    v.width = width;
    v.height = height;
    textures_.push_back(v.color);
    v.id = static_cast<TextureId>(textures_.size() - 1);
    textureBytes_ += static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height) * 8;
    return v.id;
}

void SdlGpuBackend::RenderView(const FramePacket& f, int slot) {
    if (!device_ || slot < 0 || slot >= kMaxViews || !views_[slot].color) return;
    const View& v = views_[slot];
    BuildGpuData(f);
    const auto spriteBytes = static_cast<std::uint32_t>(gpuSprites_.size() * sizeof(GpuSprite));
    const auto lineBytes = static_cast<std::uint32_t>(gpuLines_.size() * sizeof(GpuLine));
    const auto sphereBytes = static_cast<std::uint32_t>(gpuSpheres_.size() * sizeof(GpuSphere));
    const auto meshBytes = static_cast<std::uint32_t>(gpuMeshes_.size() * sizeof(GpuMeshInstance));
    if (!EnsureBuffers(spriteBytes, lineBytes, sphereBytes, meshBytes)) return;
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device_);
    if (!cmd) return;
    samplerWrites_ = 0;
    UploadGpuData(cmd);

    float uniforms[20 + 4 + 12 * kMaxPointLights] = {};  // sin sombras: [16] = 0
    PackLamps(f, uniforms);

    // Sin las nubes, el fondo seria casi negro dentro de una nebulosa: se pinta del color de su niebla.
    const Color back = f.fogDistance > 0.0f ? f.fogColor : f.clearColor;
    // Con fondo transparente, lo semitransparente deja su color multiplicado por la cobertura: se pinta
    // aparte y al final se divide en la textura que se ve (PSUnpremultiply).
    const bool transparent = f.fogDistance <= 0.0f && back.a < 1.0f && unpremultiplyPipeline_;
    if (transparent && !v.premultiplied) {
        SDL_GPUTextureCreateInfo info{};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = kSceneFormat;
        info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
        info.width = static_cast<Uint32>(std::max(v.width, 1));
        info.height = static_cast<Uint32>(std::max(v.height, 1));
        info.layer_count_or_depth = 1;
        info.num_levels = 1;
        views_[slot].premultiplied = SDL_CreateGPUTexture(device_, &info);
        if (views_[slot].premultiplied) textureBytes_ += static_cast<std::uint64_t>(v.width) * static_cast<std::uint64_t>(v.height) * 8;
    }
    SDL_GPUTexture* const target = transparent && v.premultiplied ? v.premultiplied : v.color;
    SDL_GPUColorTargetInfo color{};
    color.texture = target;
    color.clear_color = {back.r, back.g, back.b, f.fogDistance > 0.0f ? 1.0f : back.a};  // alfa 0: fondo transparente (el tripulante del editor)
    color.load_op = SDL_GPU_LOADOP_CLEAR;
    color.store_op = SDL_GPU_STOREOP_STORE;
    color.cycle = false;  // la textura es la misma que leen las pantallas: sin ciclar, ven esta imagen
    SDL_GPUDepthStencilTargetInfo depth{};
    depth.texture = v.depth;
    depth.clear_depth = 0.0f;
    depth.load_op = SDL_GPU_LOADOP_CLEAR;
    // Si las mallas no caben en un command buffer (ver kSamplerHeap), la profundidad tiene que
    // sobrevivir al corte.
    std::uint32_t meshDraws = 0;
    for (const MeshBatch& b : f.meshBatches) meshDraws += b.mesh < meshes_.size() && meshes_[b.mesh].vertices ? 1u : 0u;
    // Y si hay piel que censurar, la mascara la necesita despues.
    const bool censored = HasCensored(f, false) || HasCensored(f, true);
    depth.store_op = censored || 8u + 6u * meshDraws > kSamplerHeap - kSamplerReserve ? SDL_GPU_STOREOP_STORE : SDL_GPU_STOREOP_DONT_CARE;
    depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    depth.cycle = true;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &color, 1, &depth);

    FrameUniforms frame{};
    frame.projection = f.projection;
    frame.viewportW = static_cast<float>(v.width);
    frame.viewportH = static_cast<float>(v.height);
    SDL_PushGPUVertexUniformData(cmd, 0, &frame, sizeof(frame));
    if (f.skyTexture != kNoTexture && f.skyTexture < textures_.size()) {
        SkyUniforms sky{};
        sky.cameraToWorld = InverseAffine(f.viewRotation);
        sky.tint = f.skyTint;
        sky.viewportW = frame.viewportW;
        sky.viewportH = frame.viewportH;
        sky.focalPx = f.focalPx;
        SDL_PushGPUFragmentUniformData(cmd, 0, &sky, sizeof(sky));
        SDL_BindGPUGraphicsPipeline(pass, skyPipeline_);
        SDL_GPUTextureSamplerBinding binding{textures_[f.skyTexture], repeatSampler_};
        SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    }
    SDL_GPUBuffer* spriteBuffers[] = {spriteBuffer_, lineBuffer_};
    if (skyStarCount_ > 0) {
        SDL_BindGPUVertexStorageBuffers(pass, 0, spriteBuffers, 2);
        SDL_BindGPUGraphicsPipeline(pass, additivePipeline_);
        SDL_GPUTextureSamplerBinding glow{textures_[kGlowTexture], clampSampler_};
        SDL_BindGPUFragmentSamplers(pass, 0, &glow, 1);
        BatchUniforms batch{0, 0, 0, 0};
        SDL_PushGPUVertexUniformData(cmd, 1, &batch, sizeof(batch));
        SDL_DrawGPUPrimitives(pass, 6, skyStarCount_, 0, 0);
    }
    if (worldSphereCount_ > 0) {
        SphereUniforms sphere{};
        sphere.nearZ = f.nearZ;
        FillShape(sphere);
        sphere.time = static_cast<float>(std::fmod(f.time, 3600.0));
        sphere.starBoost = f.post.starBoost;
        sphere.detail = static_cast<float>(std::min(f.post.detail, 1));  // una camara no necesita la luz fina
        SDL_PushGPUFragmentUniformData(cmd, 0, &sphere, sizeof(sphere));
        SDL_BindGPUGraphicsPipeline(pass, spherePipeline_);
        PushLocalUniforms(cmd);
        BindBakeSamplers(pass, false);
        SDL_BindGPUVertexStorageBuffers(pass, 0, &sphereBuffer_, 1);
        BindSphereFragmentBuffers(pass);
        SDL_DrawGPUPrimitives(pass, 6, worldSphereCount_, 0, 0);
    }
    // Las mallas: primero lo opaco, luego las de borde suave y al final los hologramas.
    for (const int meshPass : {0, 1, 2}) {
        const bool glowPass = meshPass == 2, softPass = meshPass == 1;
        SDL_GPUGraphicsPipeline* bound = nullptr;
        for (const MeshBatch& b : f.meshBatches) {
            if (b.glow != glowPass || (b.soft && !b.glow) != softPass || b.mesh >= meshes_.size() || !meshes_[b.mesh].vertices) continue;
            SDL_GPUGraphicsPipeline* wanted = glowPass ? meshGlowPipeline_ : softPass ? (b.furDepth ? meshFurPipeline_ : meshSoftPipeline_) : b.doubleSided ? meshTwoSidedPipeline_ : meshPipeline_;
            if (!SpendSamplers(6)) {  // como en Render: otro command buffer, cargando lo pintado
                SDL_EndGPURenderPass(pass);
                cmd = NextCommandBuffer(cmd);
                SpendSamplers(6);
                color.load_op = SDL_GPU_LOADOP_LOAD;
                depth.load_op = SDL_GPU_LOADOP_LOAD;
                depth.cycle = false;
                pass = SDL_BeginGPURenderPass(cmd, &color, 1, &depth);
                bound = nullptr;  // vuelve a enlazar el pipeline y a dar los uniformes
            }
            if (wanted != bound) {
                bound = wanted;
                SDL_BindGPUGraphicsPipeline(pass, bound);
                SDL_BindGPUVertexStorageBuffers(pass, 0, &meshBuffer_, 1);
                SDL_PushGPUFragmentUniformData(cmd, 0, uniforms, sizeof(uniforms));
            }
            const GpuMesh& mesh = meshes_[b.mesh];
            FrameUniforms batch = frame;
            batch.firstInstance = b.first;
            SDL_PushGPUVertexUniformData(cmd, 0, &batch, sizeof(batch));
            const TextureId base = b.texture < textures_.size() && b.texture != v.id ? b.texture : kWhiteTexture;  // ni a si misma
            TextureId normal = flatNormal_, orm = plainOrm_;
            if (base < textureMaps_.size()) {
                if (textureMaps_[base][0] < textures_.size()) normal = textureMaps_[base][0];
                if (textureMaps_[base][1] < textures_.size()) orm = textureMaps_[base][1];
            }
            const TextureId bake = b.bake != 0 && b.bake < textures_.size() ? b.bake : plainBake_;
            // El entorno es el de la camara principal, girado con ella: aqui no vale ([22] = 0, sin reflejos).
            SDL_GPUTextureSamplerBinding maps[6] = {{textures_[base], meshSampler_}, {textures_[normal], meshSampler_}, {textures_[orm], meshSampler_}, {textures_[kWhiteTexture], pointSampler_}, {textures_[bake], meshSampler_}, {envCube_, postSampler_}};
            SDL_BindGPUFragmentSamplers(pass, 0, maps, 6);
            SDL_GPUBufferBinding vertices{mesh.vertices, 0};
            SDL_GPUBufferBinding indices{mesh.indices, 0};
            SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
            SDL_BindGPUIndexBuffer(pass, &indices, SDL_GPU_INDEXELEMENTSIZE_32BIT);
            SDL_DrawGPUIndexedPrimitives(pass, mesh.indexCount, b.count, 0, 0, 0);
        }
    }
    SDL_EndGPURenderPass(pass);
    if (censored) cmd = DrawCensor(cmd, f, &frame, -1, target, v.depth, views_[slot].censor, v.width, v.height);
    if (target != v.color) {
        SDL_GPUColorTargetInfo straight{};
        straight.texture = v.color;
        straight.load_op = SDL_GPU_LOADOP_DONT_CARE;
        straight.store_op = SDL_GPU_STOREOP_STORE;
        straight.cycle = false;
        SDL_GPURenderPass* divide = SDL_BeginGPURenderPass(cmd, &straight, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(divide, unpremultiplyPipeline_);
        const SDL_GPUTextureSamplerBinding source{target, pointSampler_};
        SDL_BindGPUFragmentSamplers(divide, 0, &source, 1);
        SDL_DrawGPUPrimitives(divide, 3, 1, 0, 0);
        SDL_EndGPURenderPass(divide);
    }
    SDL_SubmitGPUCommandBuffer(cmd);
}

bool SdlGpuBackend::SpendSamplers(std::uint32_t n, std::uint32_t limit) {
    if (samplerWrites_ > 0 && samplerWrites_ + n > limit) return false;  // vacio, cabe siempre
    samplerWrites_ += n;
    samplerPeak_ = std::max(samplerPeak_, samplerWrites_);
    return true;
}

SDL_GPUCommandBuffer* SdlGpuBackend::NextCommandBuffer(SDL_GPUCommandBuffer* cmd) {
    SDL_SubmitGPUCommandBuffer(cmd);
    ++commandBufferSplits_;
    samplerWrites_ = 0;
    SDL_GPUCommandBuffer* next = SDL_AcquireGPUCommandBuffer(device_);
    if (!next) lastError_ = std::string("SDL_AcquireGPUCommandBuffer: ") + SDL_GetError();
    return next;
}

void SdlGpuBackend::SaveScreenshot(SDL_GPUCommandBuffer* cmd) {
    const std::string path = screenshotPath_;
    screenshotPath_.clear();

    const auto bytes = static_cast<Uint32>(targetWidth_) * static_cast<Uint32>(targetHeight_) * 4;
    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    info.size = bytes;
    SDL_GPUTransferBuffer* download = SDL_CreateGPUTransferBuffer(device_, &info);
    if (!download) {
        lastError_ = std::string("Captura: ") + SDL_GetError();
        SDL_SubmitGPUCommandBuffer(cmd);
        return;
    }

    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureRegion region{};
    region.texture = target_;
    region.w = static_cast<Uint32>(targetWidth_);
    region.h = static_cast<Uint32>(targetHeight_);
    region.d = 1;
    SDL_GPUTextureTransferInfo destination{};
    destination.transfer_buffer = download;
    SDL_DownloadFromGPUTexture(copy, &region, &destination);
    SDL_EndGPUCopyPass(copy);

    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    if (fence) {
        SDL_WaitForGPUFences(device_, true, &fence, 1);
        SDL_ReleaseGPUFence(device_, fence);

        void* pixels = SDL_MapGPUTransferBuffer(device_, download, false);
        SDL_Surface* surface = SDL_CreateSurfaceFrom(targetWidth_, targetHeight_, SDL_PIXELFORMAT_RGBA32, pixels, targetWidth_ * 4);
        if (!surface || !SDL_SavePNG(surface, path.c_str())) lastError_ = std::string("Captura: ") + SDL_GetError();
        if (surface) SDL_DestroySurface(surface);
        SDL_UnmapGPUTransferBuffer(device_, download);
    }
    SDL_ReleaseGPUTransferBuffer(device_, download);
}


// --- Alturas del suelo (GroundHeight.h) --------------------------------------------------------------
std::string SdlGpuBackend::GroundStatus() const {
    std::string out = "; rejillas de suelo " + std::to_string(groundGrids_);
    if (groundGrids_ == 0) return out;
    char text[160];
    float km = 0.0f;
    if (GroundHeightKm(cameraKey_, cameraDir_, km))
        std::snprintf(text, sizeof(text), " (%.1f ms), suelo bajo la camara a %.0f m del radio medio", groundMs_, km * 1000.0f);
    else
        std::snprintf(text, sizeof(text), " (%.1f ms), la camara fuera de la rejilla", groundMs_);
    float ref = 0.0f;
    if (GroundHeightKm(cameraKey_, groundRefDir_, ref)) {
        char more[80];
        std::snprintf(more, sizeof(more), "; en el punto de referencia, %.0f m", ref * 1000.0f);
        return out + text + more;
    }
    return out + text;
}

bool SdlGpuBackend::GroundHeightKm(std::uint64_t planetKey, const float dir[3], float& km) const {
    if (planetKey == 0 || planetKey != groundKey_) return false;
    float h = 0.0f;
    if (!ground_.Sample(dir, h)) return false;
    km = h * groundRadius_;
    return true;
}

void SdlGpuBackend::UpdateGround() {
    const Uint32 side = kGroundSize;
    const Uint32 bytes = side * side * 4;   // RG16F
    // 0. La integracion terminada: se ajusta a la rejilla anterior (si es del mismo planeta) y pasa a usarse.
    if (groundJob_.valid()) {
        if (groundJob_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        eps::GroundGrid grid = groundJob_.get();
        if (groundPending_.key == groundKey_) eps::AlignGroundGrid(grid, ground_);
        else
            for (int k = 0; k < 3; ++k) groundRefDir_[k] = grid.center[k];
        ground_ = std::move(grid);
        groundRadius_ = groundPending_.radius;
        groundKey_ = groundPending_.key;
        ++groundGrids_;
        groundMs_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - groundStart_).count();
    }
    // 1. Lo descargado, si la tarjeta ya acabo: a float y, en otro hilo, a pendiente en la base del plano y a altura.
    if (groundFence_) {
        if (!SDL_QueryGPUFence(device_, groundFence_)) return;
        SDL_ReleaseGPUFence(device_, groundFence_);
        groundFence_ = nullptr;
        const auto* mapped = static_cast<const std::uint16_t*>(SDL_MapGPUTransferBuffer(device_, groundDownload_, false));
        if (mapped) {
            groundStart_ = std::chrono::steady_clock::now();
            std::vector<float> slope(static_cast<std::size_t>(side) * side * 2);
            for (std::size_t k = 0; k < slope.size(); ++k) slope[k] = HalfToFloat(mapped[k]);
            SDL_UnmapGPUTransferBuffer(device_, groundDownload_);
            eps::GroundGrid grid;
            for (int k = 0; k < 3; ++k) {
                grid.center[k] = groundPending_.center[k];
                grid.axisX[k] = groundPending_.axisX[k];
                grid.axisY[k] = groundPending_.axisY[k];
            }
            grid.halfWidth = groundPending_.halfWidth;
            groundJob_ = std::async(std::launch::async, [grid, slope = std::move(slope), side]() mutable {
                eps::BuildGroundGrid(grid, slope.data(), static_cast<int>(side));
                return grid;
            });
            return;   // la siguiente se pide cuando esta acabe
        }
    }
    // 2. Pedir la de la ultima baldosa terminada. La cola respeta el orden: va detras de sus mipmaps.
    if (!groundWanted_ || !localSlope_) return;
    if (!groundDownload_) {
        SDL_GPUTransferBufferCreateInfo info{};
        info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        info.size = bytes;
        groundDownload_ = SDL_CreateGPUTransferBuffer(device_, &info);
        if (!groundDownload_) return;
    }
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device_);
    if (!cmd) return;
    Uint32 mip = 0;
    while ((kLocalSize >> mip) > side) ++mip;
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureRegion region{};
    region.texture = localSlope_;
    region.mip_level = mip;
    region.layer = static_cast<Uint32>(groundLayer_);
    region.w = region.h = side;
    region.d = 1;
    SDL_GPUTextureTransferInfo destination{};
    destination.transfer_buffer = groundDownload_;
    SDL_DownloadFromGPUTexture(copy, &region, &destination);
    SDL_EndGPUCopyPass(copy);
    groundFence_ = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    groundPending_ = groundTile_;
    groundWanted_ = false;
}

}  // namespace eps
