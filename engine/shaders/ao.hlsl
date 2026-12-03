// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// ao.hlsl - Oclusion ambiental en pantalla (GTAO): la luz de ambiente entra peor en rincones y juntas (DXIL, SM 6.0).
//
// SdlGpuBackend::DrawAmbientOcclusion la aplica despues de las mallas opacas. Para cada pixel, la profundidad
// da su punto y su normal en la vista; en unas pocas direcciones de la pantalla se busca hasta donde tapa el
// horizonte lo que tiene alrededor, y de esos horizontes sale que parte del cielo ve (Jimenez y otros,
// "Practical Real-Time Strategies for Accurate Indirect Occlusion", 2016). Solo se oscurece la luz de
// ambiente: mesh.hlsl deja en el alfa de la escena que parte de la luz de cada pixel es ambiente (el
// entorno, los rebotes); la luz directa del sol y de las lamparas no cambia. Lo que no es una malla (el
// cielo, los planetas, la nebulosa) tiene alfa 0 y no se toca.
// Las direcciones giran en cada pixel y en cada fotograma: el suavizado temporal junta el ruido.

struct VsOut {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

Texture2D<float4> gScene : register(t0, space2);  // copia de la escena: rgb y, en alfa, la parte de ambiente
SamplerState gSceneSampler : register(s0, space2);
Texture2D<float> gDepth : register(t1, space2);   // Z invertida: cerca / z (0 = infinito)
SamplerState gDepthSampler : register(s1, space2);

cbuffer AoCB : register(b0, space3) {
    float4 uProj;    // x, y = escala de la proyeccion (p00, p11), z = plano cercano (km), w = fotograma (para el ruido)
    float4 uJitter;  // xy = temblor del suavizado temporal en NDC
    float4 uSize;    // xy = 1 / tamano, zw = tamano
    float4 uShape;   // x = radio como fraccion de la distancia, y = radio maximo (km), z = fuerza, w = direcciones
};

static const float kPi = 3.14159265358979;
static const uint kSteps = 4;  // pasos por lado en cada direccion
static const float kFarKm = 50.0;  // mas lejos no hay detalle que ocluir: solo la nave y lo que tiene al lado

float3 ViewAt(float2 uv, float depth) {
    const float z = uProj.z / max(depth, 1e-12);
    const float2 ndc = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    return float3((ndc - uJitter.xy) / uProj.xy * z, z);
}

float3 ViewAt(float2 uv) { return ViewAt(uv, gDepth.SampleLevel(gDepthSampler, uv, 0.0)); }

// Ruido de gradiente entrelazado (Jimenez 2014): reparte bien las direcciones entre pixeles vecinos.
float Noise(float2 pixel) { return frac(52.9829189 * frac(dot(pixel, float2(0.06711056, 0.00583715)))); }

float FastAcos(float x) {
    const float a = abs(x);
    const float r = (-0.156583 * a + kPi * 0.5) * sqrt(1.0 - a);
    return x >= 0.0 ? r : kPi - r;
}

float4 PSAmbientOcclusion(VsOut i) : SV_Target0 {
    const float2 uv = i.uv;
    const float4 scene = gScene.SampleLevel(gSceneSampler, uv, 0.0);
    const float depth = gDepth.SampleLevel(gDepthSampler, uv, 0.0);
    if (scene.a <= 1e-3 || depth <= 0.0) return scene;
    const float3 p = ViewAt(uv, depth);
    if (p.z > kFarKm) return scene;

    // La normal, de los vecinos: de cada eje, el lado mas parecido en profundidad (en un borde, el otro lado
    // es otra pieza).
    const float3 left = ViewAt(uv - float2(uSize.x, 0.0)), right = ViewAt(uv + float2(uSize.x, 0.0));
    const float3 up = ViewAt(uv - float2(0.0, uSize.y)), down = ViewAt(uv + float2(0.0, uSize.y));
    const float3 dx = abs(right.z - p.z) < abs(p.z - left.z) ? right - p : p - left;
    const float3 dy = abs(down.z - p.z) < abs(p.z - up.z) ? down - p : p - up;
    const float3 toEye = normalize(-p);
    float3 n = normalize(cross(dx, dy));
    if (dot(n, toEye) < 0.0) n = -n;

    // El radio: una fraccion de la distancia (asi vale igual en el pasillo que en el casco), con un tope.
    const float radius = min(uShape.x * p.z, uShape.y);
    const float focalPx = uProj.x * uSize.z * 0.5;
    const float radiusPx = radius * focalPx / p.z;
    if (radiusPx < 1.5) return scene;
    const float falloff = 1.0 / (radius * radius);

    const float2 pixel = uv * uSize.zw;
    const float spin = Noise(pixel + uProj.w * 5.588238);
    const float stride = Noise(pixel.yx + uProj.w * 7.135);
    const uint directions = (uint)uShape.w;
    float visible = 0.0;
    for (uint s = 0; s < directions; ++s) {
        const float phi = (s + spin) * kPi / directions;
        const float2 omega = float2(cos(phi), sin(phi));  // en pantalla y en la vista, +y hacia abajo
        const float3 direction = float3(omega, 0.0);
        const float3 ortho = direction - dot(direction, toEye) * toEye;
        const float3 axis = normalize(cross(ortho, toEye));
        const float3 projected = n - axis * dot(n, axis);
        const float projectedLength = length(projected);
        const float sgn = dot(ortho, projected) >= 0.0 ? 1.0 : -1.0;
        const float cosN = saturate(dot(projected, toEye) / max(projectedLength, 1e-6));
        const float angleN = sgn * FastAcos(cosN);

        // Los dos horizontes, partiendo del plano de la superficie: lo de mas alla del radio cuenta menos.
        const float low0 = cos(angleN + kPi * 0.5), low1 = cos(angleN - kPi * 0.5);
        float horizon0 = low0, horizon1 = low1;
        [unroll] for (uint k = 0; k < kSteps; ++k) {
            const float t = (k + stride) / kSteps;
            const float2 offset = omega * (t * t * radiusPx + 1.0) * uSize.xy;
            const float3 d0 = ViewAt(uv + offset) - p;
            const float3 d1 = ViewAt(uv - offset) - p;
            const float l0 = dot(d0, d0), l1 = dot(d1, d1);
            const float c0 = dot(d0, toEye) * rsqrt(max(l0, 1e-12));
            const float c1 = dot(d1, toEye) * rsqrt(max(l1, 1e-12));
            horizon0 = max(horizon0, lerp(low0, c0, saturate(1.0 - l0 * falloff)));
            horizon1 = max(horizon1, lerp(low1, c1, saturate(1.0 - l1 * falloff)));
        }
        float h0 = -FastAcos(horizon1);
        float h1 = FastAcos(horizon0);
        h0 = angleN + max(h0 - angleN, -kPi * 0.5);
        h1 = angleN + min(h1 - angleN, kPi * 0.5);
        const float sinN = sin(angleN);
        const float arc0 = cosN + 2.0 * h0 * sinN - cos(2.0 * h0 - angleN);
        const float arc1 = cosN + 2.0 * h1 * sinN - cos(2.0 * h1 - angleN);
        visible += projectedLength * 0.25 * (arc0 + arc1);
    }
    const float ao = pow(saturate(visible / directions), abs(uShape.z));
    // Pruebas (EPS_AO_VER): la oclusion sola, en gris, y en rojo la parte de la luz que es ambiente.
    if (uShape.z < 0.0) return float4(ao, ao * (1.0 - scene.a), ao * (1.0 - scene.a), scene.a);
    // Solo la parte de ambiente: el resto de la luz del pixel se queda como estaba.
    return float4(scene.rgb * (1.0 - scene.a * (1.0 - ao)), scene.a);
}
