// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// taa.hlsl - Suavizado temporal (TAA): junta los fotogramas para quitar dientes y parpadeos (DXIL, SM 6.0).
//
// Cada fotograma la proyeccion se mueve una fraccion de pixel (secuencia de Halton 2,3), asi que cada
// pixel ve un punto algo distinto de su area. SdlGpuBackend::DrawTaa busca cada pixel en la imagen
// acumulada del fotograma anterior y la mezcla con la nueva: al cabo de unos fotogramas cada pixel es la
// media de muchos puntos, como un supermuestreo. Para encontrar donde estaba, la profundidad da el punto
// en la vista: lo cercano (la nave y lo que lleva al lado) se sigue con la nave; lo lejano, con el giro y
// el paso de la camara, y el fondo sin profundidad (cielo, nebulosa), solo con el giro.
// Lo que no aparecia en la imagen anterior (algo que se destapa, una explosion nueva) se recorta a los
// colores de alrededor del pixel nuevo, para que no deje estela.

struct VsOut {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

Texture2D<float4> gScene : register(t0, space2);    // el fotograma nuevo, con el temblor
SamplerState gSceneSampler : register(s0, space2);
Texture2D<float> gDepth : register(t1, space2);     // su profundidad: Z invertida, cerca / z (0 = infinito)
SamplerState gDepthSampler : register(s1, space2);
Texture2D<float4> gHistory : register(t2, space2);  // lo acumulado hasta el fotograma anterior
SamplerState gHistorySampler : register(s2, space2);

cbuffer TaaCB : register(b0, space3) {
    float4x4 uNear;   // de la vista nueva a la anterior, para lo cercano (sigue a la nave)
    float4x4 uFar;    // lo mismo para lo lejano (sigue a la camara)
    float4 uProj;     // x, y = escala de la proyeccion nueva (p00, p11), z = plano cercano (km), w = limite de lo cercano (km)
    float4 uPrev;     // x, y = escala de la proyeccion anterior, z = hay historia, w = peso del fotograma nuevo
    float4 uJitter;   // xy = temblor de este fotograma en NDC
    float4 uSize;     // xy = 1 / tamano, zw = tamano
};

// Los colores HDR se comprimen antes de mezclar (x / (1 + x)): si no, un pixel muy brillante que aparece
// y desaparece con el temblor (una estrella, un destello) domina la media y parpadea.
float3 Squash(float3 c) { return c / (1.0 + max(c.r, max(c.g, c.b))); }
float3 Unsquash(float3 c) { return c / max(1.0 - max(c.r, max(c.g, c.b)), 1e-4); }

float3 ToYCoCg(float3 c) {
    return float3(0.25 * c.r + 0.5 * c.g + 0.25 * c.b, 0.5 * c.r - 0.5 * c.b, -0.25 * c.r + 0.5 * c.g - 0.25 * c.b);
}
float3 FromYCoCg(float3 c) {
    return float3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z);
}

// La historia con un filtro de Catmull-Rom en 5 lecturas bilineales: la bilineal sola emborrona un poco
// mas en cada fotograma, y al acumular la imagen acaba blanda.
float3 HistoryAt(float2 uv) {
    const float2 pos = uv * uSize.zw;
    const float2 centre = floor(pos - 0.5) + 0.5;
    const float2 f = pos - centre;
    const float2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    const float2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    const float2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    const float2 w3 = f * f * (-0.5 + 0.5 * f);
    const float2 w12 = w1 + w2;
    const float2 t0 = (centre - 1.0) * uSize.xy;
    const float2 t3 = (centre + 2.0) * uSize.xy;
    const float2 t12 = (centre + w2 / w12) * uSize.xy;
    float4 sum = 0.0;
    sum += float4(gHistory.SampleLevel(gHistorySampler, float2(t12.x, t0.y), 0.0).rgb, 1.0) * (w12.x * w0.y);
    sum += float4(gHistory.SampleLevel(gHistorySampler, float2(t0.x, t12.y), 0.0).rgb, 1.0) * (w0.x * w12.y);
    sum += float4(gHistory.SampleLevel(gHistorySampler, float2(t12.x, t12.y), 0.0).rgb, 1.0) * (w12.x * w12.y);
    sum += float4(gHistory.SampleLevel(gHistorySampler, float2(t3.x, t12.y), 0.0).rgb, 1.0) * (w3.x * w12.y);
    sum += float4(gHistory.SampleLevel(gHistorySampler, float2(t12.x, t3.y), 0.0).rgb, 1.0) * (w12.x * w3.y);
    return max(sum.rgb / max(sum.a, 1e-4), 0.0);
}

// Recorta el color c hacia el centro de la caja [lo, hi] (en YCoCg) hasta que quede dentro.
float3 ClipToBox(float3 c, float3 lo, float3 hi) {
    const float3 centre = 0.5 * (hi + lo);
    const float3 extent = 0.5 * (hi - lo) + 1e-4;
    const float3 offset = c - centre;
    const float3 unit = abs(offset / extent);
    const float most = max(unit.x, max(unit.y, unit.z));
    return most > 1.0 ? centre + offset / most : c;
}

float4 PSTaa(VsOut i) : SV_Target0 {
    const float2 uv = i.uv;
    const float3 current = gScene.SampleLevel(gSceneSampler, uv, 0.0).rgb;
    if (uPrev.z < 0.5) return float4(current, 1.0);

    // La caja de colores de los 3 x 3 vecinos, por media y desviacion (mas ajustada que el minimo y el
    // maximo), y la profundidad mas cercana de la cruz: en el borde de la nave manda la nave, y su silueta
    // no deja estela.
    float3 m1 = 0.0, m2 = 0.0;
    float closest = 0.0;
    [unroll] for (int y = -1; y <= 1; ++y)
        [unroll] for (int x = -1; x <= 1; ++x) {
            const float2 at = uv + float2(x, y) * uSize.xy;
            const float3 c = ToYCoCg(Squash(gScene.SampleLevel(gSceneSampler, at, 0.0).rgb));
            m1 += c;
            m2 += c * c;
            if (x == 0 || y == 0) closest = max(closest, gDepth.SampleLevel(gDepthSampler, at, 0.0));
        }
    const float3 mean = m1 / 9.0;
    const float3 sigma = sqrt(max(m2 / 9.0 - mean * mean, 0.0));
    const float3 lo = mean - 1.25 * sigma;
    const float3 hi = mean + 1.25 * sigma;

    // El punto en la vista, en coordenadas homogeneas (x/z, y/z, 1, 1/z): con profundidad 0 (el infinito)
    // queda una direccion, que solo gira.
    const float2 ndc = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    const float invZ = closest / uProj.z;
    const float4 view = float4((ndc - uJitter.xy) / uProj.xy, 1.0, invZ);
    const bool near = closest > 0.0 && invZ > 1.0 / uProj.w;
    const float4 before = mul(near ? uNear : uFar, view);
    float weight = uPrev.w;
    float2 prevUv = uv;
    if (before.z > 1e-6) {
        const float2 prevNdc = before.xy / before.z * uPrev.xy;
        prevUv = float2(prevNdc.x * 0.5 + 0.5, 0.5 - prevNdc.y * 0.5);
    } else {
        weight = 1.0;
    }
    if (any(prevUv < 0.0) || any(prevUv > 1.0)) weight = 1.0;

    const float3 history = ToYCoCg(Squash(HistoryAt(prevUv)));
    const float3 clipped = ClipToBox(history, lo, hi);
    const float3 fresh = ToYCoCg(Squash(current));
    // Cuanto se mueve el pixel: deprisa, menos historia, o la imagen en movimiento queda borrosa.
    const float moved = length((prevUv - uv) * uSize.zw);
    weight = saturate(max(weight, uPrev.w + 0.02 * moved));
    const float3 mixed = lerp(clipped, fresh, weight);
    return float4(Unsquash(max(FromYCoCg(mixed), 0.0)), 1.0);
}
