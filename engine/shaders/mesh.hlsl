// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// mesh.hlsl - Mallas opacas con instancias (DXIL, Shader Model 6.0).
//
// Sirve igual para un tornillo y para un asteroide: la instancia trae su posicion respecto a
// la camara y su escala, y comparten el mismo depth buffer con Z invertida.

cbuffer FrameCB : register(b0, space1) {
    float4x4 uProjection;
    float2 uViewport;
    uint uFirstInstance;
    float uCensorRadius;  // radio del desenfoque de la malla, en sus unidades (solo la mascara)
};

ByteAddressBuffer gInstances : register(t0, space0);

static const uint kStride = 192;

struct VsIn {
    float3 position : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float2 uv : TEXCOORD2;
    float2 uv2 : TEXCOORD3;  // la del mapa horneado
    uint4 bones : TEXCOORD4;    // piel por huesos: 4 indices (MeshVertex::boneIndices)
    float4 weights : TEXCOORD5; // y sus pesos; todos 0 = el vertice no lleva piel
    uint instance : SV_InstanceID;
};

struct VsOut {
    float4 position : SV_Position;
    float3 normal : TEXCOORD0;
    float3 viewPosition : TEXCOORD1;
    float2 uv : TEXCOORD2;
    float3 light : TEXCOORD3;
    float4 color : TEXCOORD4;
    nointerpolation float2 shading : TEXCOORD5;  // ambiente, emision
    nointerpolation float3 lightColor : TEXCOORD6;
    nointerpolation float3 light2 : TEXCOORD7;
    nointerpolation float3 light2Color : TEXCOORD8;
    nointerpolation float3 ambientColor : TEXCOORD9;
    float3 metres : TEXCOORD10;                   // posicion en la malla, en metros: ahi se dibuja el dano
    nointerpolation float4 damage : TEXCOORD11;   // dano, semilla, nivel, calor
    // Crateres (MeshCrater), ya en metros: centro y radio; hondura, calor, semilla y si existe.
    nointerpolation float4 crater0 : TEXCOORD12;
    nointerpolation float4 craterInfo0 : TEXCOORD13;
    nointerpolation float4 crater1 : TEXCOORD14;
    nointerpolation float4 craterInfo1 : TEXCOORD15;
    nointerpolation float4 crater2 : TEXCOORD16;
    nointerpolation float4 craterInfo2 : TEXCOORD17;
    nointerpolation float4 crater3 : TEXCOORD18;
    nointerpolation float4 craterInfo3 : TEXCOORD19;
    float2 uv2 : TEXCOORD20;                      // la del mapa horneado
    // Superficie propia de un asteroide con variante (MeshInstance::surfaceA/B/C); surfA.x = 0 si no la tiene.
    nointerpolation float4 surfA : TEXCOORD21;
    nointerpolation float4 surfB : TEXCOORD22;
    nointerpolation float4 surfC : TEXCOORD23;
    nointerpolation float censorScale : TEXCOORD24;  // radio del desenfoque x distancia, en alturas de imagen
    float backFur : TEXCOORD26;                   // pelaje de textura: 1 en la espalda, con el pelo como el de las mejillas
    float strandLength : TEXCOORD25;              // en una capa de pelaje, el largo de la hebra (m de la malla); si no, 0
    // Los ejes X y Z de la malla en la vista, con los huesos: el ojo vivo (ShadeLivingEye) los usa como su marco.
    float3 axisX : TEXCOORD27;
    float3 axisZ : TEXCOORD28;
};

// Hundimiento de un crater en un punto: un cuenco hondo y un labio levantado alrededor, como el de
// un impacto de verdad.
float CraterDent(float distance, float radius, float depth) {
    const float q = distance / max(radius, 1e-6);
    if (q >= 1.5) return 0.0;
    if (q < 1.0) {
        const float t = 1.0 - q * q;
        return -radius * depth * 0.55 * t * sqrt(t) + radius * depth * 0.12 * q * q * q * q;
    }
    const float rim = (q - 1.0) / 0.5;
    return radius * depth * 0.12 * (1.0 - rim) * (1.0 - rim);
}

// Lo que SdlGpuBackend empaqueta en los dos huecos libres de la instancia.
float4 DamageOf(float packedDamage, float packedDetail) {
    const float seed = floor(packedDamage * 0.5);
    const float level = floor(packedDetail);
    return float4(packedDamage - 2.0 * seed, seed, level, saturate((packedDetail - level) / 0.9));
}

float3 RotateByQuat(float4 q, float3 v) {
    return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v);
}

VsOut VSMesh(VsIn i) {
    const uint base = (uFirstInstance + i.instance) * kStride;
    const float4 place = asfloat(gInstances.Load4(base));         // posicion, escala
    const float4 rotation = asfloat(gInstances.Load4(base + 16));
    const float4 light = asfloat(gInstances.Load4(base + 32));    // direccion, ambiente
    const float4 color = asfloat(gInstances.Load4(base + 48));
    const float4 extra = asfloat(gInstances.Load4(base + 64));    // emision, estirar X, estirar Y

    float3 local = i.position;
    local.xy *= extra.yz;
    // Parpadeo (MeshInstance::blinkSeed): v2 trae cuanto baja y avanza el vertice con los parpados cerrados,
    // en dos medios flotantes, y la instancia cuanto cierra (1 + de 0 a 1; 0 si la malla no lo lleva).
    const float blink = asfloat(gInstances.Load(base + 140));
    float2 uv2 = i.uv2;
    float strandLength = 0.0, backFur = 0.0;
    if (blink >= 1.0) {
        const uint packed = asuint(i.uv2.y);
        local.y += f16tof32(packed & 0xFFFF) * (blink - 1.0);
        local.z += f16tof32(packed >> 16) * (blink - 1.0);
        uv2.y = 0.0;  // no es una coordenada: el mapa horneado no la ve
    }
    // Pelaje de un hibrido (ModelPart::coat; sin asteroide, surfaceC): en una capa (altura > 0), v2 trae la densidad y el largo
    // de la hebra (m de la malla) en dos medios flotantes. Mojado, el pelo se pega a la piel: la capa baja hacia ella.
    const float4 surfA = asfloat(gInstances.Load4(base + 144));
    const float4 surfC = asfloat(gInstances.Load4(base + 176));
    if (surfA.x < 0.5 && surfC.x > 0.5 && surfC.x < 2.5 && surfC.y > 0.0) {
        const uint packed = asuint(i.uv2.y);
        strandLength = f16tof32(packed >> 16);
        local -= i.normal * (strandLength * surfC.y * 0.45 * smoothstep(0.0, 1.0, saturate(surfC.w)));
        uv2.y = f16tof32(packed & 0xFFFF);  // la densidad, ya como numero (se interpola)
        if (asfloat(gInstances.Load(base + 172)) >= 63.5) {
            // Pelaje de textura (surfaceB.w con +64): la densidad y la espalda, en un byte cada una.
            uv2.y = (packed & 255u) / 255.0;
            backFur = ((packed >> 8) & 255u) / 255.0;
        }
    }

    // Crateres: un bloque de cuatro detras de las instancias (SdlGpuBackend::BuildGpuData).
    // Piel por huesos: el alfa de light2Color (base + 124) es negativo si la instancia lleva paleta (menos el numero de huesos) y
    // el de lightColor (base + 92) dice donde empieza, en bloques de kStride; cada hueso son 3 filas de 4 floats (BoneMatrix).
    // Es la media de las matrices de los huesos del vertice, ponderada: mueve el punto y la normal. En reposo todas son la identidad.
    const float block = asfloat(gInstances.Load(base + 92));
    const float field = asfloat(gInstances.Load(base + 124));
    float3 axisX = float3(1, 0, 0), axisZ = float3(0, 0, 1);
    if (field < 0.0 && dot(i.weights, float4(1, 1, 1, 1)) > 0.0) {
        const uint at = (uint)block * kStride;
        float3 skinned = float3(0, 0, 0), skinnedNormal = float3(0, 0, 0), skinnedX = float3(0, 0, 0), skinnedZ = float3(0, 0, 0);
        [unroll] for (uint k = 0; k < 4; ++k) {
            const float w = i.weights[k];
            if (w <= 0.0) continue;
            const uint o = at + i.bones[k] * 48;
            const float4 r0 = asfloat(gInstances.Load4(o));
            const float4 r1 = asfloat(gInstances.Load4(o + 16));
            const float4 r2 = asfloat(gInstances.Load4(o + 32));
            skinned += w * float3(dot(r0.xyz, local) + r0.w, dot(r1.xyz, local) + r1.w, dot(r2.xyz, local) + r2.w);
            skinnedNormal += w * float3(dot(r0.xyz, i.normal), dot(r1.xyz, i.normal), dot(r2.xyz, i.normal));
            skinnedX += w * float3(r0.x, r1.x, r2.x);
            skinnedZ += w * float3(r0.z, r1.z, r2.z);
        }
        local = skinned;
        i.normal = normalize(skinnedNormal);
        axisX = skinnedX;
        axisZ = skinnedZ;
    }
    const uint craters = field > 0.0 ? (uint)field : 0;
    float4 c[4] = {float4(0, 0, 0, 0), float4(0, 0, 0, 0), float4(0, 0, 0, 0), float4(0, 0, 0, 0)};
    float4 ci[4] = {float4(0, 0, 0, 0), float4(0, 0, 0, 0), float4(0, 0, 0, 0), float4(0, 0, 0, 0)};
    const float3 rest = local;  // sin hundir: el dibujo del dano no se mueve con la abolladura
    if (craters > 0) {
        const uint at = (uint)block * kStride;
        [unroll] for (uint k = 0; k < 4; ++k) if (k < craters) {
            c[k] = asfloat(gInstances.Load4(at + k * 32));
            ci[k] = float4(asfloat(gInstances.Load3(at + k * 32 + 16)), 1.0);
            local += i.normal * CraterDent(distance(rest, c[k].xyz), c[k].w, ci[k].x);
            c[k] *= place.w * 1000.0;  // a metros, como o.metres
        }
    }
    const float3 viewPosition = place.xyz + RotateByQuat(rotation, local * place.w);

    // La normal sigue la pendiente del hundimiento: sin esto la abolladura no se veria con la luz.
    float3 normal = i.normal;
    if (craters > 0) {
        const float scale = place.w * 1000.0;
        [unroll] for (uint k = 0; k < 4; ++k) if (k < craters) {
            const float3 radial = rest - c[k].xyz / scale;
            const float3 along = radial - i.normal * dot(radial, i.normal);
            const float d = length(radial), r = c[k].w / scale, e = r * 0.02;
            const float slope = (CraterDent(d + e, r, ci[k].x) - CraterDent(max(d - e, 0.0), r, ci[k].x)) / (2.0 * e);
            if (length(along) > 1e-6) normal -= normalize(along) * slope;
        }
        normal = normalize(normal);
    }

    VsOut o;
    o.crater0 = c[0];
    o.craterInfo0 = ci[0];
    o.crater1 = c[1];
    o.craterInfo1 = ci[1];
    o.crater2 = c[2];
    o.craterInfo2 = ci[2];
    o.crater3 = c[3];
    o.craterInfo3 = ci[3];
    o.position = mul(uProjection, float4(viewPosition, 1.0));
    o.normal = RotateByQuat(rotation, normal);
    o.axisX = RotateByQuat(rotation, axisX);
    o.axisZ = RotateByQuat(rotation, axisZ);
    o.viewPosition = viewPosition;
    o.uv = i.uv;
    o.uv2 = uv2;
    o.strandLength = strandLength;
    o.backFur = backFur;
    o.light = light.xyz;
    o.color = color;
    o.shading = float2(light.w, extra.x);
    o.lightColor = asfloat(gInstances.Load3(base + 80));
    o.light2 = asfloat(gInstances.Load3(base + 96));
    o.light2Color = asfloat(gInstances.Load3(base + 112));
    o.ambientColor = asfloat(gInstances.Load3(base + 128));
    o.metres = rest * place.w * 1000.0;
    o.damage = DamageOf(extra.w, asfloat(gInstances.Load(base + 108)));
    o.surfA = surfA;
    o.surfB = asfloat(gInstances.Load4(base + 160));
    o.surfC = surfC;
    o.censorScale = uCensorRadius * place.w * abs(uProjection._m11) * 0.5;
    return o;
}

// Ruido de valor en 3D, para que el dano no repita dibujo.
float Hash3(float3 p) {
    p = frac(p * 0.3183099 + 0.1);
    p *= 17.0;
    return frac(p.x * p.y * p.z * (p.x + p.y + p.z));
}

float ValueNoise(float3 p) {
    const float3 i = floor(p);
    const float3 f = frac(p);
    const float3 u = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(lerp(Hash3(i), Hash3(i + float3(1, 0, 0)), u.x), lerp(Hash3(i + float3(0, 1, 0)), Hash3(i + float3(1, 1, 0)), u.x), u.y),
                lerp(lerp(Hash3(i + float3(0, 0, 1)), Hash3(i + float3(1, 0, 1)), u.x), lerp(Hash3(i + float3(0, 1, 1)), Hash3(i + float3(1, 1, 1)), u.x), u.y), u.z);
}

float Fbm(float3 p) {
    float sum = 0.0, amplitude = 0.5;
    [unroll] for (int k = 0; k < 4; ++k) {
        sum += ValueNoise(p) * amplitude;
        p = p * 2.03 + 11.7;
        amplitude *= 0.5;
    }
    return sum / 0.9375;
}

// Casco danado: manchas de quemadura que crecen con el dano; con mas detalle, grietas y bordes al
// rojo que se enfrian con el tiempo, y por ultimo agujeros. albedo se oscurece; devuelve lo que brilla.
float3 HullDamage(float3 metres, float4 damage, inout float3 albedo) {
    const float amount = damage.x;
    const float3 p = metres * 0.022 + damage.y * 13.37;
    const float n = Fbm(p);
    const float reach = amount * 0.95;
    const float burn = smoothstep(n - 0.07, n + 0.07, reach);
    albedo = lerp(albedo, albedo * 0.12 + float3(0.020, 0.016, 0.012), burn);

    float3 glow = 0.0;
    const float3 hot = float3(1.6, 0.55, 0.12);
    if (damage.z >= 2.0) {
        // Grietas: las crestas de otro ruido, solo dentro de lo quemado.
        const float ridge = 1.0 - abs(2.0 * Fbm(p * 2.7 + 5.1) - 1.0);
        const float crack = smoothstep(0.90, 0.97, ridge) * burn;
        // El borde de la quemadura, mientras esta reciente.
        const float rim = (1.0 - smoothstep(0.0, 0.035, abs(n - reach))) * step(0.02, amount);
        glow += hot * (crack * (0.35 + 2.5 * damage.w) + rim * 2.2 * damage.w);
    }
    if (damage.z >= 3.0 && amount > 0.45) {
        // Agujeros: lo peor se ha ido. Su borde sigue fundido un rato.
        const float hole = reach - 0.5;
        if (n < hole) discard;
        const float lip = 1.0 - smoothstep(0.0, 0.04, n - hole);
        glow += hot * lip * (0.6 + 2.0 * damage.w);
        albedo *= 1.0 - 0.7 * lip;
    }
    return glow;
}

// Un crater visto desde fuera: borde mellado, quemadura en rayos, brasas y, si es hondo, un agujero
// con el labio fundido. Desde dentro (cara de atras vista por el agujero) solo cuenta lo cerca que esta.
void CraterShade(float3 m, float4 c, float4 info, bool front, inout float3 albedo, inout float3 glow, inout float inside) {
    if (info.w <= 0.0) return;
    const float3 offset = m - c.xyz;
    const float d = length(offset) / c.w;
    if (d > 1.7) return;
    const float jag = (Fbm(m * (3.0 / c.w) + info.z * 7.1) - 0.5) * 0.55;
    const float q = d + jag;
    const float hole = info.x > 0.4 ? (info.x - 0.28) * 0.85 : -1.0;
    const float3 hot = float3(1.8, 0.6, 0.12);
    if (!front) {
        inside = max(inside, saturate(1.2 - d) * (0.3 + info.y));
        return;
    }
    if (hole > 0.0 && q < hole) discard;

    const float streak = Fbm(normalize(offset + 1e-4) * 5.0 + info.z * 3.3);
    const float scorch = 1.0 - smoothstep(0.35, 1.55 + streak * 0.25, q);
    albedo *= 1.0 - 0.9 * scorch * (0.65 + 0.35 * streak);
    // El cuenco queda en su propia sombra, con una grieta oscura justo dentro del labio y el labio
    // levantado mas claro: asi se lee como crater aunque la luz venga de frente.
    albedo *= lerp(0.08, 1.0, smoothstep(0.1, 0.95, q));
    const float crack = exp(-pow((q - 0.93) / 0.035, 2.0));
    const float ridge = exp(-pow((q - 1.1) / 0.09, 2.0));
    albedo *= (1.0 - 0.75 * crack) * (1.0 + 1.4 * ridge);
    const float lip = hole > 0.0 ? 1.0 - smoothstep(0.0, 0.14, q - hole) : 0.0;
    glow += hot * lip * (0.25 + 3.0 * info.y);
    if (hole <= 0.0) glow += hot * (1.0 - smoothstep(0.0, 0.6, q)) * info.y * 1.2;  // golpe que no perfora
    const float ember = step(0.84, Fbm(m * (9.0 / c.w) + 3.3)) * scorch;
    glow += hot * ember * (0.12 + 0.9 * info.y);
}

Texture2D<float4> gTexture : register(t0, space2);
SamplerState gSampler : register(s0, space2);
Texture2D<float4> gNormalMap : register(t1, space2);  // relieve, de tipo OpenGL
SamplerState gNormalSampler : register(s1, space2);
Texture2D<float4> gOrmMap : register(t2, space2);     // R oclusion, G rugosidad, B metal
SamplerState gOrmSampler : register(s2, space2);
Texture2D<float> gShadowMap : register(t3, space2);   // profundidad vista desde la estrella
SamplerState gShadowSampler : register(s3, space2);
Texture2D<float4> gBakeMap : register(t4, space2);    // horneado: RG relieve, B oclusion, A arista viva
SamplerState gBakeSampler : register(s4, space2);
TextureCube<float4> gEnvironment : register(t5, space2);  // el entorno en los ejes de la vista (environment.hlsl)
SamplerState gEnvSampler : register(s5, space2);

static const uint kMaxPointLights = 64;  // RenderTypes.h

cbuffer MeshCB : register(b0, space3) {
    float4x4 uShadow;    // de vista al mapa de sombras: xy de -1 a 1, z mas alto cuanto mas cerca de la luz
    float4 uShadowInfo;  // x = hay sombras, y = un texel (uv), z = margen de profundidad, w = desplazamiento por la normal (km)
    // x = cuantas lamparas hay, y = detalle de la luz (PostSettings::detail), w = ultima mip del entorno
    // z = banderas: +1 hay entorno, +2 el alfa guarda la parte de luz de ambiente (para ao.hlsl)
    float4 uLampInfo;
    float4 uLampPosition[kMaxPointLights];  // xyz en vista (km), w = alcance (km)
    float4 uLampColor[kMaxPointLights];     // rgb = color por intensidad
    float4 uLampAxis[kMaxPointLights];      // xyz = media longitud de una luz de tubo (km); cero, puntual
};

// Sombra de la nave sobre si misma: el mapa guarda lo que ve la estrella. Doce muestras en disco,
// giradas al azar en cada pixel, dan un borde de penumbra suave en lugar de escalones.
float ShadowAt(float3 viewPosition, float3 geometricNormal, float2 pixel) {
    if (uShadowInfo.x < 0.5) return 1.0;
    const float4 s = mul(uShadow, float4(viewPosition + geometricNormal * uShadowInfo.w, 1.0));
    const float2 uv = float2(s.x * 0.5 + 0.5, 0.5 - s.y * 0.5);
    if (uv.x <= 0.0 || uv.y <= 0.0 || uv.x >= 1.0 || uv.y >= 1.0 || s.z <= 0.0 || s.z >= 1.0) return 1.0;
    static const float2 kDisk[12] = {
        float2(-0.326, -0.406), float2(-0.840, -0.074), float2(-0.696, 0.457), float2(-0.203, 0.621),
        float2(0.962, -0.195), float2(0.473, -0.480), float2(0.519, 0.767), float2(0.185, -0.893),
        float2(0.507, 0.064), float2(0.896, 0.412), float2(-0.322, -0.933), float2(-0.792, -0.598)};
    const float angle = frac(sin(dot(pixel, float2(12.9898, 78.233))) * 43758.5453) * 6.2831853;
    const float c = cos(angle), sn = sin(angle);
    float lit = 0.0;
    [unroll] for (int k = 0; k < 12; ++k) {
        const float2 d = float2(kDisk[k].x * c - kDisk[k].y * sn, kDisk[k].x * sn + kDisk[k].y * c);
        const float depth = gShadowMap.SampleLevel(gShadowSampler, uv + d * uShadowInfo.y * 2.2, 0);
        lit += depth <= s.z + uShadowInfo.z ? 1.0 : 0.0;
    }
    return lit / 12.0;
}

// Oren-Nayar: un material mate y rugoso (la pintura ceramica blanca de las naves de la NASA) no
// se apaga hacia el borde como dice Lambert y devuelve algo de luz hacia el sol. Es el factor que
// multiplica al coseno.
float OrenNayar(float3 n, float3 l, float3 v, float sigma) {
    const float cosI = saturate(dot(n, l)), cosR = saturate(dot(n, v));
    const float s2 = sigma * sigma;
    const float A = 1.0 - 0.5 * s2 / (s2 + 0.33);
    const float B = 0.45 * s2 / (s2 + 0.09);
    const float3 li = l - n * cosI, vr = v - n * cosR;
    const float cosPhi = dot(li, vr) * rsqrt(max(dot(li, li) * dot(vr, vr), 1e-8));
    const float thetaI = acos(cosI), thetaR = acos(cosR);
    return A + B * max(cosPhi, 0.0) * sin(max(thetaI, thetaR)) * tan(min(min(thetaI, thetaR), 1.4));
}

void PSShadow() {}

// Mascara de la censura (SdlGpuBackend::DrawCensor): se dibuja otra vez la piel a la vista, comparando
// con la profundidad de la escena, asi que lo tapado no entra. R = cuanto se desenfoca (el peso del
// vertice, en u2), G = radio del desenfoque en alturas de imagen, B = aqui hay piel.
float4 PSCensorMask(VsOut i, bool front : SV_IsFrontFace) : SV_Target0 {
    // Las capas de pelaje, vistas por detras, no se pintan (ShadeMesh): aqui tampoco cuentan. Si no, desde la espalda asomaba por
    // el costado la cara interior de las del pecho: una cuna lisa junto a la axila. La piel sigue contando siempre.
    if (!front && i.surfA.x < 0.5 && i.surfC.x > 0.5 && i.surfC.x < 2.5 && i.surfC.y > 0.0) discard;
    return float4(saturate(i.uv2.x), i.censorScale / max(i.viewPosition.z, 1e-9), 1.0, 0.0);
}

// Tuerce la normal con el mapa de relieve. La malla no trae tangentes: salen de como cambian la
// posicion y las UV de un pixel al vecino, asi que vale para cualquier modelo.
float3 BumpNormal(float3 n, float3 dp1, float3 dp2, float2 duv1, float2 duv2, float3 bump) {
    const float3 dp2perp = cross(dp2, n), dp1perp = cross(n, dp1);
    const float3 t = dp2perp * duv1.x + dp1perp * duv2.x;
    const float3 b = dp2perp * duv1.y + dp1perp * duv2.y;
    const float longest = max(dot(t, t), dot(b, b));
    if (!(longest > 0.0)) return n;  // sin UV (tapas, mallas sin textura): no hay hacia donde torcer
    const float inv = rsqrt(longest);
    // En glTF la V crece hacia abajo y el verde del mapa apunta hacia arriba: por eso el signo.
    return normalize(t * (bump.x * inv) - b * (bump.y * inv) + n * bump.z);
}

// Luz de una estrella sobre un material: difusa de Lambert y brillo de microfacetas (GGX), con el
// reflejo del color del metal. Sin dividir por pi: la luz ya llega en esa escala.
// l es de donde llega la luz difusa y ls de donde sale el brillo: en una luz puntual son lo mismo;
// en una de tubo, el punto del tramo mas cercano y el que se ve reflejado.
float3 ShineFrom(float3 n, float3 l, float3 ls, float3 toEye, float3 albedo, float rough, float metal, float3 lightColor) {
    const float nl = saturate(dot(n, l)), nls = saturate(dot(n, ls));
    if (nl <= 0.0 && nls <= 0.0) return 0.0;
    const float3 h = normalize(ls + toEye);
    const float nh = saturate(dot(n, h)), nv = max(dot(n, toEye), 0.02), vh = saturate(dot(toEye, h));
    const float a = rough * rough, a2 = a * a;
    const float d = nh * nh * (a2 - 1.0) + 1.0;
    const float distribution = a2 / (d * d);
    const float k = (rough + 1.0) * (rough + 1.0) * 0.125;
    const float visible = 1.0 / ((nls * (1.0 - k) + k) * (nv * (1.0 - k) + k));
    const float3 f0 = lerp(float3(0.04, 0.04, 0.04), albedo, metal);
    const float3 fresnel = f0 + (1.0 - f0) * pow(1.0 - vh, 5.0);
    const float3 specular = min(fresnel * (distribution * visible * 0.25), 4.0);
    // Lo rugoso (rugosidad > 0,4) se reparte como un mate de verdad.
    const float matte = OrenNayar(n, l, toEye, saturate((rough - 0.35) / 0.5) * 0.65);
    return (albedo * (1.0 - metal) * (1.0 - fresnel) * matte * nl + specular * nls) * lightColor;
}

float3 Shine(float3 n, float3 l, float3 toEye, float3 albedo, float rough, float metal, float3 lightColor) {
    return ShineFrom(n, l, l, toEye, albedo, rough, metal, lightColor);
}

// La luz que llega de todo el entorno (IBL), leida del cubemap. El brillo es el reflejo del cielo, mas
// borroso cuanto mas rugoso: cada mip dobla el angulo de un texel (90 grados / 128 en la 0) y se elige
// la que iguala el lobulo de GGX (alfa = rugosidad al cuadrado, en radianes). La integral del brillo
// sale de la aproximacion analitica de Karis (2014), sin tabla; y la energia que un metal rugoso pierde
// entre microfacetas se devuelve (Fdez-Aguera, 2019). La difusa lee una mip casi del todo borrosa.
// geometric: la normal sin relieve. Un reflejo que apunta por debajo de ella se apaga (horizonte).
float3 EnvironmentLight(float3 n, float3 geometric, float3 toEye, float3 albedo, float rough, float metal, float occlusion) {
    const float nv = saturate(dot(n, toEye));
    const float3 f0 = lerp(float3(0.04, 0.04, 0.04), albedo, metal);
    const float4 c0 = float4(-1.0, -0.0275, -0.572, 0.022), c1 = float4(1.0, 0.0425, 1.04, -0.04);
    const float4 r = rough * c0 + c1;
    const float a004 = min(r.x * r.x, exp2(-9.28 * nv)) * r.x + r.y;
    const float2 ab = float2(-1.04, 1.04) * a004 + r.zw;
    const float3 brdf = f0 * ab.x + ab.y;
    const float3 energy = 1.0 + f0 * (1.0 / max(ab.x + ab.y, 1e-3) - 1.0);
    const float maxMip = uLampInfo.w;
    const float3 reflected = reflect(-toEye, n);
    const float mip = clamp(log2(max(rough * rough * 81.0, 1.0)), 0.0, maxMip);
    float3 shine = gEnvironment.SampleLevel(gEnvSampler, reflected, mip).rgb;
    const float horizon = saturate(1.0 + 1.2 * dot(reflected, geometric));
    shine *= horizon * horizon;
    // En un rincon tampoco llega el reflejo, menos aun en lo rugoso (Lagarde, 2014).
    const float specularOcclusion = saturate(pow(nv + occlusion, exp2(-16.0 * rough - 1.0)) - 1.0 + occlusion);
    const float3 irradiance = gEnvironment.SampleLevel(gEnvSampler, n, maxMip - 0.6).rgb;
    const float3 diffuse = irradiance * albedo * (1.0 - metal) * (1.0 - brdf) * occlusion;
    return diffuse + shine * brdf * energy * specularOcclusion;
}

// Asteroides con nombre (lote 4 de docs/plan-variantes-planetas.md). La direccion desde el centro de la malla
// situa el dibujo. sa: estilo (1 metal, 2 basalto, 3 sales) y color oscuro; sb: color claro y parametro 0;
// sc: parametros 1 y 2 y la semilla. Los parametros son los de ShapeParamsOf en PlanetColor.cpp.
void AsteroidSurface(float3 metres, float4 sa, float4 sb, float4 sc, inout float3 albedo, inout float rough, inout float metal) {
    const int style = int(sa.x + 0.5);
    const float3 dark = sa.yzw, light = sb.xyz;
    const float3 d = normalize(metres + 1e-4);
    const float seed = sc.z * 0.37;
    if (style == 1) {
        // Psique: hierro y niquel. Vetas oscuras y claras, y el brillo de un metal.
        const float veins = Fbm(d * 6.0 + seed);
        albedo = lerp(albedo, lerp(dark, light, saturate(0.5 + (veins - 0.5) * 4.0 * sc.y)), 0.7);
        metal = saturate(sb.w);
        rough = clamp(sc.x, 0.05, 1.0);
    } else if (style == 2) {
        // Vesta: basalto con mucho contraste de brillo entre zonas, y parches pardo anaranjados.
        const float zones = Fbm(d * sc.y + seed);
        albedo = lerp(dark, light, saturate(0.5 + (zones - 0.5) * 2.5 * sc.x)) * (albedo / max(dot(albedo, float3(0.30, 0.59, 0.11)), 0.05)) * 0.55;
        const float patches = smoothstep(1.0 - sb.w - 0.05, 1.0 - sb.w + 0.05, Fbm(d * sc.y * 0.7 + seed + 17.0));
        albedo = lerp(albedo, float3(0.63, 0.44, 0.29) * (0.80 + 0.40 * zones), patches * 0.85);
        rough = max(rough, 0.80);
    } else {
        // Ceres: oscuro y moteado, con un punado de manchas muy blancas (sales) en el fondo de un crater.
        albedo = lerp(dark, albedo, Fbm(d * 5.0 + seed));
        const float3 centre = normalize(float3(frac(sin(seed * 12.9898) * 43758.5), frac(sin(seed * 78.233) * 24634.6), frac(sin(seed * 37.719) * 15731.7)) * 2.0 - 1.0 + 1e-3);
        const float angle = acos(clamp(dot(d, centre), -1.0, 1.0));
        const float inCrater = 1.0 - smoothstep(sc.x * 0.85, sc.x, angle);
        const float spots = smoothstep(1.0 - sb.w, 1.0 - sb.w + 0.06, ValueNoise(d * 40.0 + seed)) * inCrater;
        const float core = 1.0 - smoothstep(0.0, sc.x * 0.22, angle);
        const float salt = saturate(spots + core);
        albedo = lerp(albedo, light * sc.y, salt);
        rough = lerp(max(rough, 0.85), 0.45, salt);
    }
}

// Brillo del pelo (Kajiya y Kay, 1989, con el desplazamiento de la tangente de Marschner simplificado): un reflejo
// en banda que cruza el mechon (cada hebra es un cilindro), no un punto. tangent: la direccion de la hebra (vista); un lobulo blanco estrecho y,
// con luz Alta o mas (second), otro mas ancho y teñido por el color del pelo, desplazado hacia la raiz.
// sparkle: variacion por hebra (0 a 1) que rompe el brillo en hilos. wet: humedad (0 a 1); el pelo mojado es una hebra lisa
// con agua encima: el reflejo se estrecha y sube.
float3 HairShine(float3 n, float3 tangent, float3 l, float3 toEye, float3 albedo, float3 lightColor, float sparkle, bool second, float wet) {
    const float3 h = normalize(l + toEye);
    float3 t1 = normalize(tangent + n * (-0.12 + 0.10 * (sparkle - 0.5)));
    float th = dot(t1, h);
    float3 shine = pow(sqrt(saturate(1.0 - th * th)), lerp(90.0, 180.0, wet)) * lerp(0.55, 1.05, wet) * lightColor;
    if (second) {
        const float3 t2 = normalize(tangent + n * (0.22 + 0.12 * (sparkle - 0.5)));
        th = dot(t2, h);
        shine += pow(sqrt(saturate(1.0 - th * th)), lerp(22.0, 40.0, wet)) * 0.30 * sparkle * lightColor * saturate(albedo * 1.6 + 0.1);
    }
    // El pelo solo brilla de cara a la luz (la hebra tapa el resto), y fundido en el borde de la sombra.
    return shine * saturate(dot(n, l) * 2.0 + 0.35);
}

// Una capa del pelaje de un hibrido. s: el texel de la textura de hebras (AvatarMesh.cpp, MakeFurStrandImage): R tono,
// G altura de la hebra (0, ninguna), B distancia al centro de la hebra en su raiz (0 a 1), A numero de la hebra (0 a 1).
// t: altura de la capa (0, la base opaca). density: la del vertice (mapa de forma); deja las hebras de numero menor.
// En la capa t una hebra de altura h sigue ahi si h >= t, y se afina hacia la punta. El color va de la raiz (oscura, algo
// fria) a la punta (clara, algo calida); algunas hebras llevan una banda oscura a media altura (pelo «aguti»).
// Devuelve el color y, en alfa, si hay hebra (0: la capa no pinta aqui). along: 0 en la raiz, 1 en la punta.
// fine: 0 si la hebra se ve de varios pixeles, 1 si es mucho mas fina que uno: entonces se acerca al tono medio, para
// que no se vea como ruido de pixeles (la mezcla de hebras de lejos es un color, no un granulado).
// mix: cuantos pelos son distintos (0 a 1): x espesos (de guarda: mas largos, sin afinarse y algo mas claros), y canosos
// (la punta blanca), z oscuros. Son los que dejan ver la forma del pelaje: un pelaje real no es de hebras iguales. Se eligen
// por el numero de la hebra, asi que siempre son las mismas. grey: cuanto va esta hebra hacia el blanco (canosa).
// near: el texel mas cercano, sin filtrar: el numero (A) y la altura (G) de la hebra no se pueden mezclar entre dos hebras (la
// media de dos numeros es el de una tercera, que podia salir oscura o espesa: granulado). s, filtrado, da el borde (B).
// bWidth: lo que cambia B de un pixel al vecino. El alfa es cuanto del pixel cubre la hebra (0 a 1), no un si o no: las
// capas se funden (tuberia suave) y el borde no sale en escalera. De lejos (fine), la cobertura media de la capa.
float4 CoatStrand(float4 s, float4 near, float bWidth, float t, float density, float wet, float fine, float3 mix, out float along, out float grey) {
    along = 0.0;
    float keep = 1.0;
    s.ga = near.ga;
    const bool thick = frac(s.a * 37.13 + 0.11) < mix.x * 0.30;
    const bool grizzled = frac(s.a * 53.71 + 0.37) < mix.y * 0.45;
    const bool dark = frac(s.a * 71.29 + 0.73) < mix.z * 0.40;
    const float height = s.g * (thick ? 1.3 : 1.0);
    if (t > 0.0) {
        const float a = t / max(height, 1e-3);
        along = saturate(a);
        const float edge = 1.0 - (thick ? 0.35 : 0.82) * a * a;  // el radio de la hebra a esta altura (se afina)
        const float across = saturate((edge - s.b) / max(bWidth, 0.02) + 0.5);
        const float tip = saturate((height - t) / 0.05);  // la punta se desvanece en vez de cortarse
        keep = across * tip * (s.a <= density + 1e-3 ? 1.0 : 0.0);
        // Lejos: las hebras que quedan a esta altura cubren de media algo menos cuanto mas arriba.
        keep = lerp(keep, saturate(1.05 - t) * 0.85 * saturate(density * 1.2), fine);
    }
    const float bandAt = 0.35 + 0.25 * frac(s.a * 13.7);
    const float band = frac(s.a * 7.13) < 0.40 && abs(along - bandAt) < 0.10 ? 0.84 : 1.0;
    // Entre hebras, en la base, el subpelo (algo mas oscuro que la raiz, sin ser un agujero negro). La raiz, poco mas oscura
    // que la punta: con 0,64, lo hondo del pelaje asomaba entre los mechones tumbados como puntos gruesos oscuros.
    float v = s.g > 0.02 ? s.r * (0.78 + 0.28 * pow(along, 0.8)) * band : s.r * 0.95;
    if (s.g > 0.02) v *= (dark ? 0.45 : 1.0) * (thick ? 1.22 : 1.0);
    grey = s.g > 0.02 && grizzled ? smoothstep(0.40, 0.80, along) : 0.0;
    // Lejos (hebras de menos de un pixel) todo se mezcla: el tono medio, con lo que oscurecen los oscuros y aclaran las canas.
    v = lerp(v, (0.66 + 0.30 * along) * (1.0 - 0.22 * mix.z), fine * 0.7);
    grey = lerp(grey, mix.y * 0.16 * along, fine * 0.7);
    v *= lerp(1.0, 0.72 + 0.28 * along, wet);  // mojado, los mechones se cierran y la raiz queda a la sombra
    return float4(v * float3(0.97 + 0.05 * along, 0.98 + 0.02 * along, 1.01 - 0.06 * along), keep);
}

// Un numero de 0 a 1 por casilla (para los mechones y los pelos de las tiras).
float CellHash(float2 cell) { return frac(sin(dot(cell, float2(127.1, 311.7))) * 43758.5453); }

// Lo que mide una hebra sobre la piel, en km: la baldosa de 10 cm (kFurStrandTile) entre las 72 hebras por lado de la
// textura (AvatarMesh.h, kStrandsPerTile). En la cabeza el atlas es mas denso y la hebra algo mas fina: da igual aqui.
static const float kStrandKm = 0.10 / 72.0 * 0.001;

// Ojo vivo (GameModels.cpp, BuildLivingEyes; docs/diseno-ojos.md). La malla es el globo con la cornea abombada y trae su
// propio marco: uv = (x, y) y uv2.x = z del punto en radios del globo (x hacia la nariz, y arriba, z delante); el signo de
// uv2.y dice de que lado es (+1, la nariz hacia +X de la malla). Las medidas, en radios del globo, son las del prototipo de
// Blender (ojo_prototipo/prototipo_ojo.py, globo de 15,8 mm).
static const float kEyeIris = 0.4172;     // radio del iris
static const float kEyeLimbus = 0.4362;   // donde la cornea se junta con la esclerotica
static const float kEyeCorneaR = 0.5689;  // radio de la esfera de la cornea
static const float kEyeIrisRoot = 0.8835; // z de la raiz del iris (el iris es un cono bajo: la pupila va mas adelante)
static const float kEyeIrisRise = 0.0284; // lo que sube el iris de la raiz a la pupila
static const float kEyePupilTex = 0.30;   // radio de la pupila en ojo_iris.png (texturas_ojo.py, PUPILA)
static const float kEyeTextureMean = 0.72;

// Color de la esclerotica (ojo_esclerotica.png, equirrectangular: u, el angulo alrededor desde la sien; v, desde el frente).
float3 EyeSclera(float3 d) {
    d = normalize(d);
    const float u = frac(atan2(d.y, -d.x) / 6.2831853), v = acos(clamp(d.z, -1.0, 1.0)) / 3.1415927;
    float2 du = float2(ddx(u), ddy(u));
    du -= round(du);  // la costura de la sien
    return gTexture.SampleGrad(gSampler, float2(u, v), float2(du.x, ddx(v)), float2(du.y, ddy(v))).rgb;
}

// Primer corte de la recta o + t d (d unitario) con una esfera; 1e9 si no la toca. t puede ser negativo (hacia la camara).
float EyeHit(float3 o, float3 d, float3 centre, float radius) {
    const float3 oc = o - centre;
    const float b = dot(oc, d), c = dot(oc, oc) - radius * radius, disc = b * b - c;
    return disc < 0.0 ? 1e9 : -b - sqrt(disc);
}

// La luz que llega al ojo (estrella, ambiente y lamparas cercanas), para la pupila.
float EyeIlluminance(VsOut i, float3 F) {
    const float3 luma = float3(0.2126, 0.7152, 0.0722);
    float e = dot(i.ambientColor, luma) * 2.0 + dot(i.lightColor, luma) * saturate(dot(F, i.light) + 0.3);
    const uint lamps = (uint)uLampInfo.x;
    for (uint k = 0; k < lamps && k < kMaxPointLights; ++k) {
        const float3 toLamp = uLampPosition[k].xyz - i.viewPosition;
        const float d = length(toLamp), reach = uLampPosition[k].w;
        if (d >= reach) continue;
        const float edge = 1.0 - d / reach, closeness = d / (reach * 0.18);
        e += dot(uLampColor[k].rgb, luma) * edge * edge / (1.0 + closeness * closeness) * saturate(dot(F, toLamp / max(d, 1e-9)) + 0.3);
    }
    return e;
}

// Lo que se ve en un pixel del ojo: el color de debajo de la cornea (con la refraccion hasta el iris), la normal de la superficie
// (cornea lisa o esclerotica mojada), su rugosidad y la oclusion de los parpados. irisTone: el color del iris del aspecto.
// La vida (fase 3; EyeGaze en Models.cpp, por surfaceB): el ojo gira en su cuenca. La malla no se mueve: el globo es una esfera y
// solo la cornea cambia de sitio, asi que el ojo girado se traza a lo largo del rayo de la vista que pasa por este pixel (esfera y
// cornea en el marco del ojo girado). La pupila se cierra con la luz.
void ShadeLivingEye(VsOut i, float3 toEye, float3 irisTone, out float3 albedo, inout float3 n, out float rough, out float occlusion) {
    const float3 L = float3(i.uv.x, i.uv.y, i.uv2.x);
    const float side = i.uv2.y < 0.0 ? -1.0 : 1.0;
    // Hacia donde mira en reposo (BuildLivingEyes): |v2| = 1 + a + 128 b, con a y b los grados de giro hacia la nariz e
    // inclinacion mas 64. Las razas con los ojos a los lados miran algo hacia fuera.
    const float packed = round(abs(i.uv2.y)) - 1.0;
    const float restYaw = (packed - 128.0 * floor(packed / 128.0) - 64.0) * 0.0174533, restPitch = (floor(packed / 128.0) - 64.0) * 0.0174533;
    const float3 rest = packed < 0.5 ? float3(0.0, 0.0, 1.0) : float3(sin(restYaw) * cos(restPitch), sin(restPitch), cos(restYaw) * cos(restPitch));
    // Lo propio de la raza (LivingEyeFor): pupila (surfC.y: 0 redonda, 1 ranura, 2 barra), tamano del iris (surfC.z, 1 el
    // humano), tapetum (surfC.w) y tono del blanco (surfA.yzw; todo 0, sin datos: blanco).
    const float irisScale = i.surfC.z >= 0.5 ? i.surfC.z : 1.0;
    const float kIris = kEyeIris * irisScale, kLimbus = kEyeLimbus * irisScale, kCorneaR = kEyeCorneaR * irisScale;
    const float kIrisRoot = sqrt(1.0 - kIris * kIris) - (sqrt(1.0 - kEyeIris * kEyeIris) - kEyeIrisRoot);
    const float pupilShape = i.surfC.y, tapetum = i.surfC.w;
    const float3 scleraTint = dot(i.surfA.yzw, float3(1.0, 1.0, 1.0)) > 0.0 ? i.surfA.yzw : float3(1.0, 1.0, 1.0);
    const float3 F = normalize(i.axisZ);
    const float3 Xm = normalize(i.axisX - F * dot(i.axisX, F));
    const float3 X = Xm * side, Y = cross(Xm, F);  // y local = arriba (la malla tiene -Y arriba)
    const float3 V = -toEye;
    const float3 Vl = float3(dot(V, X), dot(V, Y), dot(V, F));
    // Hacia donde mira: la camara (attention, surfB.w; la direccion desde este pixel vale para todo el ojo, y cada ojo la suya,
    // asi que convergen solos), hasta 30 grados de su reposo, o su reposo; y encima el desvio de la sacada (surfB.xy; el giro va
    // hacia +X de la malla, que en este ojo es la x local por side).
    float3 toCam = -Vl;
    const float limit = 0.866;  // cos 30
    const float towardCam = dot(toCam, rest);
    if (towardCam < limit) {
        const float3 lateral = toCam - rest * towardCam;
        toCam = rest * limit + (dot(lateral, lateral) > 1e-10 ? normalize(lateral) : float3(0.0, 0.0, 0.0)) * 0.5;
    }
    const float3 base = normalize(lerp(rest, normalize(toCam), saturate(i.surfB.w)));
    const float yaw = atan2(base.x, base.z) + i.surfB.x * side, pitch = asin(clamp(base.y, -1.0, 1.0)) + i.surfB.y;
    const float3 Zg = float3(sin(yaw) * cos(pitch), sin(pitch), cos(yaw) * cos(pitch));
    const float3 Xg = normalize(cross(float3(0.0, 1.0, 0.0), Zg)), Yg = cross(Zg, Xg);
    // Al marco del ojo girado: el punto de la malla, el rayo y la luz.
    const float3 Lg = float3(dot(L, Xg), dot(L, Yg), dot(L, Zg));
    const float3 Vg = normalize(float3(dot(Vl, Xg), dot(Vl, Yg), dot(Vl, Zg)));
    // La superficie de verdad: el primer corte del rayo con el globo o, por delante del limbo, con la cornea.
    const float corneaZ0 = sqrt(1.0 - kLimbus * kLimbus) - sqrt(kCorneaR * kCorneaR - kLimbus * kLimbus);
    const float limbusZ = sqrt(1.0 - kLimbus * kLimbus);
    const float tSphere = EyeHit(Lg, Vg, float3(0.0, 0.0, 0.0), 1.0);
    const float tCornea = EyeHit(Lg, Vg, float3(0.0, 0.0, corneaZ0), kCorneaR);
    float t = tSphere < 1e8 ? tSphere : 0.0;
    if (tCornea < 1e8 && (Lg + Vg * tCornea).z > limbusZ - 0.01) t = min(t, tCornea);
    const float3 P = Lg + Vg * clamp(t, -0.3, 1.0);  // en las ventanas de las razas (BuildLivingEyes), el globo va hasta medio radio detras
    const float rho = length(P.xy);
    const bool front = P.z > 0.0;
    const float cornea = front ? 1.0 - smoothstep(kLimbus - 0.03, kLimbus + 0.01, rho) : 0.0;
    const float3 nSphere = normalize(P), nCornea = normalize(P - float3(0.0, 0.0, corneaZ0));
    const float3 ng = normalize(lerp(nSphere, nCornea, cornea));
    const float3 nl = Xg * ng.x + Yg * ng.y + Zg * ng.z;
    n = normalize(X * nl.x + Y * nl.y + F * nl.z);
    float3 under = EyeSclera(P) * scleraTint;
    if (front && rho < kLimbus + 0.02) {
        // El rayo de la vista se dobla en la cornea (indice 1,376) y baja hasta el iris: el iris se ve hundido y, de lado, la
        // pupila ovalada y corrida. Dos pasos: al plano de la raiz y, desde ahi, a la altura del cono en ese radio.
        const float3 Rl = refract(Vg, nCornea, 1.0 / 1.376);
        const float down = min(Rl.z, -0.05);
        float s = max((kIrisRoot + 0.5 * kEyeIrisRise - P.z) / down, 0.0);
        float2 hit = P.xy + Rl.xy * s;
        // La pupila (radio en el iris): fijada por la orden «pupila» (surfB.z = 1 + 0..1) o por la luz que le llega, de
        // 0,46 a oscuras a 0,20 a pleno sol (sin adaptacion: cambia al momento).
        const float lux = EyeIlluminance(i, normalize(X * Zg.x + Y * Zg.y + F * Zg.z));
        const float pupil = i.surfB.z >= 1.0 ? lerp(0.18, 0.50, saturate(i.surfB.z - 1.0)) : lerp(0.46, 0.20, smoothstep(0.05, 1.6, lux));
        float r = length(hit) / kIris;
        s = max((kIrisRoot + kEyeIrisRise * saturate((1.0 - r) / (1.0 - pupil)) - P.z) / down, 0.0);
        hit = P.xy + Rl.xy * s;
        r = length(hit) / kIris;
        // La imagen del iris: su borde es la raiz (r = 1); la pupila de la imagen se estira a la de ahora. Con una pupila que no es
        // redonda, la imagen entera va de la pupila de la imagen hacia fuera (su pupila redonda no asoma) y la forma se dibuja aparte.
        const bool roundPupil = pupilShape < 0.5;
        const float rTex = !roundPupil ? kEyePupilTex + r * (1.0 - kEyePupilTex)
                         : r < pupil ? r * kEyePupilTex / pupil : kEyePupilTex + (r - pupil) / (1.0 - pupil) * (1.0 - kEyePupilTex);
        const float2 dir = r > 1e-5 ? hit / (r * kIris) : float2(0.0, 0.0);
        const float2 tuv = float2(0.5 + 0.5 * dir.x * rTex, 0.5 - 0.5 * dir.y * rTex);
        const float4 m = gNormalMap.SampleGrad(gNormalSampler, tuv, ddx(tuv), ddy(tuv));
        // Dos tonos: el de fuera es el del aspecto; el collar de dentro, mas calido y claro (como en el prototipo).
        const float3 inner = irisTone * float3(1.28, 1.08, 0.82) + float3(0.030, 0.018, 0.002);
        float3 iris = lerp(irisTone, inner, m.g) * (m.r / kEyeTextureMean);
        iris = iris / max(1.0 - 0.40 * m.a, 0.2);                 // las fibras claras
        iris *= 0.72 + 0.28 * m.b;                                // lo hondo de las criptas, en sombra
        // Caustica: la cornea junta la luz en el lado del iris contrario a la estrella.
        const float3 Lv = float3(dot(i.light, X), dot(i.light, Y), dot(i.light, F));
        const float3 Ll = float3(dot(Lv, Xg), dot(Lv, Yg), dot(Lv, Zg));
        const float2 away = length(Ll.xy) > 1e-4 ? -normalize(Ll.xy) : float2(0.0, 0.0);
        iris *= 0.85 + 0.55 * saturate(dot(away, dir * r)) * saturate(Ll.z + 0.3);
        // La pupila: redonda; en ranura vertical (gato, zorro, reptiles), que de noche se abre casi a un circulo; o en barra
        // horizontal (ciervo). open: de 0 (cerrada) a 1 (abierta), de la misma pupila redonda.
        float pupilMask;
        if (roundPupil) pupilMask = 1.0 - smoothstep(pupil - 0.025, pupil + 0.01, r);
        else {
            const float open = saturate((pupil - 0.18) / 0.32);
            const float2 halfAxes = pupilShape < 1.5 ? float2(lerp(0.05, 0.55, open * open), lerp(0.88, 0.62, open))
                                                 : float2(lerp(0.70, 0.62, open), lerp(0.10, 0.45, open));
            const float e = length((dir * r) / halfAxes);
            const float w = 0.03 / min(halfAxes.x, halfAxes.y);
            pupilMask = 1.0 - smoothstep(1.0 - w, 1.0 + w, e);
        }
        // Lo de dentro: negro o, con tapetum, el brillo de la retina devuelto hacia la luz cuando la luz llega de cerca de quien
        // mira (como al mirar a un gato con una linterna).
        float3 inside = float3(0.006, 0.004, 0.004);
        if (tapetum > 0.5) {
            const float3 shine = tapetum < 1.5 ? float3(0.55, 0.75, 0.25) : tapetum < 2.5 ? float3(0.25, 0.65, 0.70) : float3(0.85, 0.30, 0.12);
            const float retro = pow(saturate(dot(i.light, toEye)), 8.0);
            inside += shine * (0.06 + 0.9 * retro);
        }
        iris = lerp(iris, inside, pupilMask);
        // El limbo: el iris se funde en la esclerotica en una franja corta (la sombra la trae la imagen).
        const float irisAmt = 1.0 - smoothstep(0.97, 1.05, r);
        under = lerp(under, iris, irisAmt);
    }
    albedo = under;
    rough = lerp(0.12, 0.035, cornea);  // la esclerotica tambien va mojada, pero no tan lisa
    // Los parpados (quietos con la cabeza: en el marco sin girar): el de arriba tapa la luz de la parte alta (sombra ancha), los
    // lagrimales y el de abajo, menos.
    occlusion = 1.0 - 0.60 * smoothstep(0.02, 0.50, L.y) - 0.50 * smoothstep(0.35, 0.80, abs(L.x)) - 0.22 * smoothstep(0.35, 0.75, -L.y);
    occlusion = max(occlusion, 0.2);
    albedo *= lerp(0.55, 1.0, occlusion);  // las lamparas del interior no hacen sombra: el contacto, aqui
}

// cut: el alfa por debajo del cual el pixel no se pinta. soft: devuelve el alfa de la textura para fundirse.
float4 ShadeMesh(VsOut i, bool front, float cut, bool soft) {
    // Pelaje (ModelPart::coat): la textura es la de hebras, repetida z veces por unidad de UV. Mojado, las hebras se juntan
    // en mechones: menos y mas gordas (se repite menos). Las tiras de pelo (tipo 3) solo se mojan.
    const bool coatAny = i.surfA.x < 0.5 && i.surfC.x > 0.5;
    const bool coat = coatAny && i.surfC.x < 2.5;
    // Las capas van por la tuberia suave, que dibuja las dos caras: por detras, una capa no pinta (como en la opaca, que las quita).
    if (soft && coat && i.surfC.y > 0.0 && !front) discard;
    // Los mechones tumbados (tira con altura 1) llevan las dos caras como triangulos propios: por detras saldrian casi negros.
    if (soft && coatAny && !coat && i.surfC.y > 0.5 && !front) discard;
    // Capas intermedias del pelaje de textura (tipo + 0,25): solo rellenan los saltos entre capas en el contorno.
    const bool between = coat && frac(i.surfC.x) > 0.1;
    if (between && i.backFur < 0.05 && abs(dot(normalize(i.normal), normalize(-i.viewPosition))) > 0.70) discard;
    // Aletas del contorno (tipo 7): de frente no pintan nada; fuera antes de leer texturas (son muchas y van en la tuberia suave).
    if (coatAny && i.surfC.x > 6.5 && abs(dot(normalize(i.normal), normalize(-i.viewPosition))) > 0.36) discard;
    const float soak = coatAny ? smoothstep(0.0, 1.0, saturate(i.surfC.w)) : 0.0;  // humedad del pelo
    const float2 baseUv = coat ? i.uv * (max(i.surfC.z, 1e-3) * lerp(1.0, 0.62, soak)) : i.uv;
    // Hacia donde va el pelo en la UV (AvatarMesh.cpp, MakeCoatZoneImage: B y A del mapa de zonas, tipo 2). Sin mapa, hacia +V.
    float2 flow = float2(0.0, 1.0);
    if (coat && i.surfC.x > 1.5) {
        const float2 f = gBakeMap.SampleLevel(gBakeSampler, i.uv, 0.0).ba * 2.0 - 1.0;
        if (dot(f, f) > 0.09) flow = normalize(f);
    }
    const float2 across = float2(-flow.y, flow.x);
    // Masificacion (surfaceB.y; el agua la sube): las hebras se juntan en mechones alargados a favor del pelo y en punta, como
    // tejas. Cada punto va con el centro de mechon mas cercano (siete por baldosa, movidos al azar; la distancia cuenta menos a
    // lo largo del pelo, asi que los mechones salen alargados). En la capa t las hebras convergen hacia un punto que baja con la
    // altura: c + flujo·(1,1·radio·t); la hebra que nace en r esta en p + (r - p)·(1 - k). Se lee la textura donde nacio y,
    // fuera de la teja (mas estrecha hacia la punta), queda la raya sin pelo. Cada mechon, de un tono algo distinto.
    // Cuantas hebras caben en un pixel (por la posicion, no por la UV: en las costuras del atlas la UV salta). Empieza a 0,3
    // hebras por pixel y es del todo a 1: antes (0,6 a 1,4) las hebras de medio pixel se veian como grano.
    const float strandsPerPixel = max(length(ddx(i.viewPosition)), length(ddy(i.viewPosition))) / kStrandKm;
    const float fine = saturate((strandsPerPixel - 0.3) * 1.45);
    float2 texUv = baseUv;
    float guardHair = 0.0;  // cuanto de este pixel es un pelo distintivo: brilla menos
    float clumpTone = 1.0, parting = 0.0, clumpStretch = 1.0;  // clumpStretch: cuanto se estira la textura por el mechon
    float clumpEllipse = 0.0;  // donde cae el punto en la teja de su mechon: mas de 1, fuera (raya)
    const float clump = coat ? saturate(i.surfB.y + 0.5 * soak) : 0.0;
    // Pelaje de textura (surfaceB.w con +64; GameModels.cpp): los mechones se pintan en las capas, de lejos tambien.
    const bool texturedFur = coatAny && i.surfB.w >= 63.5;
    const float longFur = smoothstep(0.004, 0.011, i.strandLength);  // 0 el pelo muy corto (hocico), 1 desde 1,1 cm
    float paintedLock = 1.0, lockHeight = 1.0;  // lockHeight: hasta que capa llega el mechon de este punto
    if (coat && clump > 0.0) {
        const float kClumps = 7.0, kLong = 1.7;
        const float2 q = baseUv * kClumps;
        const float2 base = floor(q);
        float2 centre = base + 0.5, cell = base;
        float best = 1e9;
        [unroll] for (int dy = -1; dy <= 1; ++dy)
            [unroll] for (int dx = -1; dx <= 1; ++dx) {
                const float2 c = base + float2(dx, dy);
                const float2 at = c + 0.5 + (float2(CellHash(c), CellHash(c + 17.3)) - 0.5) * 0.9;
                const float2 rel = q - at;
                const float d = pow(dot(rel, flow) / kLong, 2.0) + pow(dot(rel, across), 2.0);
                if (d < best) best = d, centre = at, cell = c;
            }
        const float t = saturate(i.surfC.y);
        const float radius = 0.50 + 0.15 * CellHash(cell + 5.9);
        const float k = clump * 0.65 * pow(t, 0.8);
        float2 tip = centre + flow * (1.1 * radius * kLong * t);
        // Pelaje de textura: cada mechon se ladea a su manera (mas cuanto mas arriba). Todos rectos y paralelos, en el pelo largo
        // (el cuello) sus hebras se alineaban de capa en capa y se veian como rayas rectas.
        if (texturedFur) tip += across * ((CellHash(cell + 61.9) - 0.5) * 1.8 * radius * t * t);
        texUv = (tip + (q - tip) / (1.0 - k)) / kClumps;
        clumpStretch = 1.0 / (1.0 - k);
        // La teja a esta altura: la de la raiz, encogida hacia el punto; a lo largo kLong veces mas larga, y mas estrecha hacia abajo.
        const float2 rel = q - (tip + (centre - tip) * (1.0 - k));
        const float da = dot(rel, flow) / (kLong * radius * (1.0 - k)), dc = dot(rel, across) / (radius * (1.0 - k));
        const float narrow = 1.0 - 0.45 * clump * saturate(da);
        // La raya: abajo, con el numero de la hebra ya leido, deshilachada y fundida.
        clumpEllipse = da * da + pow(dc / narrow, 2.0);
        // Cada mechon, apenas de otro tono (2 %): con 8 %, de cerca se veian escamas mas claras y mas oscuras.
        clumpTone = 1.0 + (CellHash(cell + 41.7) - 0.5) * 0.04 * clump;
        if (texturedFur) {
            lockHeight = 0.72 + 0.28 * CellHash(cell + 23.1);
            // Mechones pintados: cada uno, de su raiz (mas oscura, a la sombra del de encima) a su punta (mas clara, le da la luz),
            // con su propio tono (+-5 %) y el borde de lado a lado algo mas oscuro. Va en el color, no en las hebras: de lejos,
            // con las hebras ya fundidas, sigue viendose el dibujo de mechones en vez de un terciopelo liso.
            const float2 relRoot = q - centre;
            const float along = saturate(0.5 + 0.5 * dot(relRoot, flow) / (kLong * radius));
            const float side = saturate(abs(dot(relRoot, across)) / radius);
            paintedLock = lerp(0.80, 1.10, smoothstep(0.0, 1.0, along)) * (1.0 - 0.10 * side * side) * (1.0 + (CellHash(cell + 7.3) - 0.5) * 0.10);
        }
        // En la base, entre mechones la piel queda algo a la sombra; poco y sin borde, que no parezca una grieta.
        // De lejos casi nada: con las hebras ya fundidas, esos anillos solos dibujaban discos.
        if (t <= 0.0) clumpTone *= 1.0 - 0.03 * clump * (1.0 - 0.8 * fine) * smoothstep(0.6, 1.4, da * da + dc * dc);
    }
    float4 texel = gTexture.SampleGrad(gSampler, texUv, ddx(baseUv), ddy(baseUv));
    // Cuantas hebras caben en un pixel (por la posicion, no por la UV: en las costuras del atlas la UV salta): con mas de
    // media, la hebra ya no se distingue.
    float along = 0.0, grey = 0.0;
    // Los pelos distintos (surfaceB.z: espesos + 256 canosos + 65536 oscuros, de 0 a 255 cada uno).
    const uint mixBits = coatAny ? (uint)(max(i.surfB.z, 0.0) + 0.5) : 0u;
    const float3 hairMix = float3(mixBits & 255u, (mixBits >> 8) & 255u, (mixBits >> 16) & 255u) / 255.0;
    // surfaceB.w = paso entre colores (0 a 1) + 2 si las marcas brillan + 4 x lo corto del pelaje (0 a 15: 15 es x0,25 del largo de
    // la raza, 0 desde x1; GameModels.cpp). Con el pelo corto, los pelos distintos son mas cortos y menos claros y se ve el grano.
    const float blendCode = max(i.surfB.w, 0.0) - (texturedFur ? 64.0 : 0.0);
    const float shortCoat = coatAny ? saturate(floor(blendCode / 4.0) / 15.0) : 0.0;
    const float blendRest = blendCode - 4.0 * floor(blendCode / 4.0);
    const float bWidth = fwidth(texel.b);
    if (coat) {
        uint texW, texH;
        gTexture.GetDimensions(texW, texH);
        float4 near = gTexture.Load(int3(int2(frac(texUv) * float2(texW, texH)) % int2(texW, texH), 0));
        // Discos unidos: la capa esta corrida a favor del pelo respecto a la de debajo (GameModels.cpp: inclinacion y peso).
        // En el pelo largo ese salto pasa del grueso de la hebra y cada hebra se ve como una fila de discos («monedas»). Aqui
        // cada capa estira su hebra hacia atras hasta donde estaba en la capa de debajo: un punto que queda x por detras
        // del centro del disco es de la hebra que hay a x por delante en la textura. Se prueban cuatro puntos del salto y
        // gana el que cae mas dentro de una hebra que llegue a esta altura. Solo cuando el salto pasa de un tercio de hebra.
        if (i.surfC.y > 0.0 && fine < 0.95) {
            const float t = saturate(i.surfC.y);
            const float longness = saturate(log2(max(i.strandLength, 1e-6) / 0.015) * 0.5);
            // Lo que avanza la capa por cada doceavo de altura (derivada del corrimiento), en baldosas de 10 cm de la textura.
            const float gapM = i.strandLength * (1.6 * (0.85 + 0.55 * longness) * pow(max(t, 0.02), 0.6) + 2.0 * (0.25 + 0.45 * longness) * t) / 12.0;
            const float gapUv = gapM / 0.10 * lerp(1.0, 0.62, soak) * clumpStretch;
            if (gapUv > 0.33 / 72.0) {
                float best = near.g * 1.3 >= t ? texel.b : 9.0;
                [unroll] for (int k = 1; k <= 3; ++k) {
                    const float2 at = texUv + flow * (gapUv * k / 3.0);
                    const float4 s = gTexture.SampleGrad(gSampler, at, ddx(baseUv), ddy(baseUv));
                    const float4 n = gTexture.Load(int3(int2(frac(at) * float2(texW, texH)) % int2(texW, texH), 0));
                    if (n.g * 1.3 >= t && s.b < best) best = s.b, texel = s, near = n;
                }
            }
        }
        // La raya entre mechones, deshilachada: cada hebra corre el borde de la teja hasta ±0,25, asi que el borde es de pelos
        // sueltos y no un circulo (mirando contra el pelo, las raices redondas de los mechones se veian como monedas). De
        // lejos, donde las hebras ya son su tono medio, el borde se funde mucho mas.
        if (clump > 0.0) {
            const float ragged = (frac(near.a * 91.73 + 0.29) - 0.5) * 0.5 * (1.0 - fine);
            const float w = 0.5 * max(fwidth(clumpEllipse), 1e-4) + 0.35 * fine;
            // De lejos la raya marca menos: el borde liso de cada mechon, solo, se leia como una moneda.
            parting = smoothstep(1.0 - w, 1.0 + w, clumpEllipse + ragged) * (1.0 - 0.65 * fine);
        }
        texel = CoatStrand(texel, near, bWidth, i.surfC.y, i.uv2.y, soak, fine, hairMix, along, grey);
        // Pelaje de textura, pelo muy largo (gola, cuello): hebras mas parejas. Cada una lleva su tono de la raiz a la punta y, tan
        // largas y peinadas a la vez, las claras y las oscuras se veian como rayas rectas.
        if (texturedFur) texel.rgb = lerp(texel.rgb, (0.66 + 0.30 * along) * float3(0.97 + 0.05 * along, 0.98 + 0.02 * along, 1.01 - 0.06 * along), 0.75 * smoothstep(0.022, 0.038, i.strandLength) * (1.0 - i.backFur));
        texel.rgb *= clumpTone;
        // Pelo corto: cada hebra con su tono (±11 %), un grano mate de pelo raso; sin el, parecia piel pintada. De lejos, nada.
        texel.rgb *= 1.0 + (frac(near.a * 47.31 + 0.61) - 0.5) * 0.22 * shortCoat * (1.0 - fine);
        if (i.surfC.y > 0.0) texel.a *= 1.0 - 0.45 * parting;  // entera, lo hondo asomaba en cada raya y dibujaba escamas
        float lockHere = 1.0;  // 0 donde a esta altura ya no hay mechon: ahi un pelo suelto flotaria en el aire
        if (texturedFur && i.surfC.y > 0.0) {
            // Pelaje de textura: mechones macizos. Con el alfa de las hebras, cada capa era de lejos una lamina pareja y cada vez
            // mas transparente: de frente se sumaban, pero en el contorno se veia el fondo a traves de ellas (un halo en todo el
            // cuerpo). Aqui la cuarta parte de abajo es opaca y, de ahi arriba, cada mechon es opaco y se estrecha hasta acabar en
            // punta a su altura: el contorno son puntas de pelo. El borde de cada uno lo deshilachan sus hebras.
            const float t = saturate(i.surfC.y);
            const float rise = saturate((t - 0.25) / max(lockHeight - 0.25, 0.05));
            // Con menos de un cuarto de radio, fuera: es mas fino que el salto entre capas y quedaban motas sueltas en el aire.
            const float whole = 1.5 * (1.0 - rise), radius = whole < 0.20 ? 0.0 : whole;
            const float frayed = (frac(near.a * 91.73 + 0.29) - 0.5) * lerp(0.45, 0.80, i.backFur) * min(radius, 1.0) * (1.0 - fine);
            const float d = sqrt(max(clumpEllipse, 0.0)) + frayed;
            const float w = clamp(0.7 * fwidth(sqrt(max(clumpEllipse, 0.0))), 0.04, 0.30);
            const float inside = t <= 0.25 ? 1.0 : radius <= 0.0 ? 0.0 : 1.0 - smoothstep(radius - w, radius + w, d);
            const float grows = lerp(near.a <= i.uv2.y + 1e-3 ? 1.0 : 0.0, saturate(i.uv2.y * 1.2), fine);  // densidad de la zona
            // El pelo muy corto (hocico, cara), como siempre: no tiene halo que tapar y en mechones se veia empedrado.
            // Solo donde la piel se ve de canto (el contorno): de frente, los mechones macizos se leian como escamas y el
            // pelaje de hebras ya tapa.
            // En la espalda, tambien de frente: los mechones de las mejillas.
            const float solid = longFur * max(0.72 * i.backFur, 1.0 - smoothstep(0.35, 0.70, abs(dot(normalize(i.normal), normalize(-i.viewPosition)))));
            texel.a = lerp(between ? 0.0 : texel.a, inside * grows, solid);  // las intermedias, solo el mechon macizo
            lockHere = lerp(1.0, inside, solid);
            texel.rgb *= lerp(1.0, lerp(lerp(0.84, 0.92, i.backFur), 1.06, t), solid);  // lo hondo, a la sombra de las puntas: asi se lee el mechon
        }
        // Pelos distintivos (cuantos: los espesos): hebras largas y sueltas, tendidas sobre el pelaje a favor del pelo, que cruzan
        // varios mechones y marcan su direccion. Casillas de 9 mm con hasta dos cada una; cada pelo, de 1 a 1,6 cm, algo
        // torcido y curvo, afinado en la raiz y la punta. Casi todos mas claros que el resto; algunos oscuros o canosos. Lejos
        // (hebras de menos de un pixel) se quitan: serian ruido.
        // Solo en tres capas (8, 10 y 12 de 12, AvatarMesh.h kFurLayers), cada pelo en una: es el bucle mas caro del pelaje y asi
        // corre en 3 capas y no en 9. Son las que quedan con la mitad de capas (FurLayersFor); con un cuarto, la 8 y la 12.
        const int shell = (int)round(i.surfC.y * 12.0);
        // Lo corto del pelo aqui: el del aspecto o el de esta parte (la cara lleva un quinto del largo; 1,5 cm es el del cuerpo
        // en x1). Donde es corto, los pelos distintos son menos, mas cortos y casi del tono del resto: en la cara, con el pelo
        // largo, salian como chispas de escoria.
        const float hairShort = max(shortCoat, saturate((1.0 - i.strandLength / 0.015) / 0.75));
        if (!between && (shell == 8 || shell == 10 || shell == 12) && hairMix.x > 0.0 && fine < 0.9) {
            const float kCell = 0.09;
            const float2 g = floor(baseUv / kCell);
            const float pixel = max(length(ddx(baseUv)), length(ddy(baseUv)));
            // Sin desenrollar: medido, va igual de rapido y el shader queda mas corto. Coste de cerca: ~7 FPS de 112 (antes, en 9 capas, mas).
            [loop] for (int sy = -1; sy <= 1; ++sy)
                [loop] for (int sx = -1; sx <= 1; ++sx)
                    [loop] for (int h = 0; h < 2; ++h) {
                        const float2 seed = g + float2(sx, sy) + float(h) * 7.31;
                        // Con el pelo corto, menos (sobre la piel casi lisa brillaban como chispas).
                        if (CellHash(seed + 2.2) > hairMix.x * 0.9 * (1.0 - 0.85 * hairShort) || CellHash(seed + 9.9) < fine) continue;
                        if (8 + 2 * min((int)(CellHash(seed + 6.6) * 3.0), 2) != shell) continue;  // su capa
                        const float2 centre = (g + float2(sx, sy) + float2(CellHash(seed + 3.3), CellHash(seed + 4.4))) * kCell;
                        const float halfLength = kCell * (0.55 + 0.35 * CellHash(seed + 5.5)) * (1.0 - 0.55 * hairShort);
                        const float2 dir = normalize(flow + across * (CellHash(seed + 7.7) - 0.5) * 0.06);  // casi justo a favor del pelo
                        const float2 rel = baseUv - centre;
                        const float a = dot(rel, dir) / halfLength;  // -1 la raiz (arriba del flujo), 1 la punta
                        if (abs(a) > 1.0) continue;
                        const float bend = (CellHash(seed + 8.8) - 0.5) * 0.08 * halfLength * (1.0 - a * a);
                        const float off = abs(dot(rel, float2(-dir.y, dir.x)) - bend);
                        // Cuanto del pixel cubre el pelo: medio pixel de borde a cada lado, no un recorte.
                        const float cover = saturate((max(0.0019 * (1.0 - 0.6 * a * a), pixel * 0.40) - off) / max(pixel, 1e-6) + 0.5) * saturate((1.0 - abs(a)) * 6.0) * lockHere;
                        if (cover <= 0.0) continue;
                        const float u = a * 0.5 + 0.5;
                        // Claros (1,1 a 1,4; con 1,4 a 1,9 brillaban de mas) o muy oscuros (un cuarto): sobre un pelaje ya parejo, son el detalle que se ve.
                        float v = (1.12 + 0.20 * pow(u, 0.7)) * (1.03 + 0.06 * CellHash(seed + 11.3));
                        v = 1.0 + (v - 1.0) * (1.0 - 0.80 * hairShort);  // pelo corto: claros, pero sin brillar
                        if (CellHash(seed + 10.1) < hairMix.z * 0.5) v *= lerp(0.22, 0.55, hairShort);
                        grey = lerp(grey, CellHash(seed + 12.7) < hairMix.y * 0.6 ? smoothstep(0.35, 0.85, u) : 0.0, cover);
                        along = lerp(along, u, cover);
                        // Encima de lo que haya: el color se mezcla por lo que cubre y el alfa sube hasta el.
                        texel.rgb = lerp(texel.rgb, v * float3(0.97 + 0.05 * u, 0.98 + 0.02 * u, 1.01 - 0.06 * u), cover);
                        texel.a = max(texel.a, cover);
                        guardHair = max(guardHair, cover);
                    }
        }
    } else if (coatAny && i.surfC.x > 6.5) {
        // Aleta del contorno (tipo 7; GameModels.cpp, pelaje de textura): una tira de pie en cada arista de la piel con pelo. Solo
        // se ve donde la piel (su normal, la de la raiz) se ve de canto: de frente desaparece y las capas hacen el resto.
        const float facing = abs(dot(normalize(i.normal), normalize(-i.viewPosition)));
        if (i.surfC.z > 0.5) {
            // Picos de dibujo: conos macizos (GameModels.cpp), del color de la piel de su raiz, algo mas claros hacia la punta.
            // Las caras de atras, fuera. La normal es la de la raiz: cada pico sale o no sale entero.
            if (!front) discard;
            texel.rgb = (0.84 + 0.18 * saturate(i.uv.y)) / 1.80;  // como la imagen de las tiras, dividida por kFurCardImageScale (1,80)
            texel.a = 1.0 - smoothstep(0.22, 0.36, facing);
        } else {
            // Suave: hebras a la mitad y fundidas en la raiz hasta un tercio. Al 70 % y fundidas solo un 12 % (para que la base no
            // se viera cortada) dibujaban una linea oscura alrededor de la cabeza y las mejillas a franjas: el usuario lo rechazo.
            texel.a *= 0.55 * (1.0 - smoothstep(0.06, 0.30, facing)) * smoothstep(0.0, 0.35, i.uv.y);
        }
    } else if (coatAny && i.surfC.x > 4.5) {
        // Mechon 3D macizo (tipo 5, o 6 con mapa de zonas; GameModels.cpp, EmitSolidLock): opaco, sin las rayas por columna ni
        // el desvanecido de canto de las tarjetas (es un volumen: de lado se ve su costado). Solo la punta, donde la textura
        // abre cada hebra en punta, se trama contra un ruido por pixel (gradiente entrelazado): el TAA lo funde en un borde suave.
        const float dither = frac(52.9829189 * frac(dot(i.position.xy, float2(0.06711056, 0.00583715))));
        texel.a = texel.a > lerp(0.10, 0.90, dither) ? 1.0 : 0.0;
    } else if (coatAny) {
        // Tira de pelo: los pelos van a lo largo de la V; cada columna de la imagen (1024 de ancho), un pelo con su suerte.
        // Lejos, cuando caben varias columnas en un pixel, la suerte de cada una se desvanece hacia su media: si no, pixeles
        // vecinos caian en columnas al azar y la tira se veia punteada.
        const float id = CellHash(float2(floor(i.uv.x * 1024.0), 3.1));
        const float columns = fwidth(i.uv.x) * 1024.0;
        // Los mechones detallados (surfC.z = 1; GameModels.cpp) ya traen sus pelos claros y oscuros: sin la suerte por columna,
        // que les ponia rayas de mas y los hacia toscos.
        const bool detailLock = i.surfC.y > 0.5 && i.surfC.z > 0.5;
        const float luck = detailLock ? 0.0 : 1.0 - saturate((columns - 0.5) * 0.8);
        if (frac(id * 71.29 + 0.73) < hairMix.z * 0.40) texel.rgb *= lerp(1.0, 0.30, luck);
        else if (frac(id * 37.13 + 0.11) < hairMix.x * 0.30) texel.rgb *= lerp(1.0, 1.45, luck);
        texel.rgb *= lerp(1.0 - 0.70 * hairMix.z * 0.40 + 0.45 * hairMix.x * 0.30 * 0.6, 1.0, luck);  // de lejos, el tono medio
        if (frac(id * 53.71 + 0.37) < hairMix.y * 0.45) grey = smoothstep(0.45, 0.85, i.uv.y) * luck;
        grey = max(grey, hairMix.y * 0.45 * 0.5 * smoothstep(0.45, 0.85, i.uv.y) * (1.0 - luck));
        // Mechones tumbados (altura 1; GameModels.cpp, AddFurTufts): van en cruz, una tarjeta tumbada y otra de pie. La que se
        // ve de canto (su plano, por las derivadas) se desvanece: seria una raya; la otra, en cruz con ella, se ve de cara.
        if (i.surfC.y > 0.5) {
            const float3 plane = normalize(cross(ddx(i.viewPosition), ddy(i.viewPosition)));
            texel.a *= detailLock ? smoothstep(0.22, 0.60, abs(dot(plane, normalize(-i.viewPosition))))  // de canto: cubrientes, se veian como rayas oscuras
                                  : smoothstep(0.12, 0.40, abs(dot(plane, normalize(-i.viewPosition))));
            if (detailLock) {
                // Mas creibles: la raiz en la sombra de los de alrededor (oclusion suave hasta media altura). El alfa, cubriente
                // por dentro y fundido solo en el borde: con el cuerpo del mechon a medio opacar se veia el pelaje de detras
                // a traves de una lamina tenida, como un cristal que deformaba la imagen.
                texel.rgb *= lerp(0.92, 1.0, smoothstep(0.05, 0.55, i.uv.y));  // con 0,78, lo que asomaba entre las capas eran rayas oscuras
                texel.a = smoothstep(0.10, 0.85, texel.a);
            }
            // Los detallados nacen fundidos en el pelaje: hasta un tercio de su largo no son del todo opacos (la raiz va bajo
            // la piel un 10 %, y con el fundido solo de la imagen entraban con un borde recto).
            // Corto: fundido hasta un tercio, lo que se veia empezaba ya despegado de la piel y el mechon parecia suelto.
            if (detailLock) texel.a *= smoothstep(0.03, 0.17, i.uv.y);
            texel.a *= saturate(i.color.a);  // opacidad de las tarjetas puestas a mano (el alfa del color de la pieza; 1 en las demas)
            // Dos pasadas (AvatarMesh.h, SplitFurTuft): la maciza (altura 2,5, con las piezas opacas) solo pinta desde 0,9 de
            // alfa y escribe profundidad; la blanda (1,5) solo lo que queda por debajo. Se descarta antes de calcular la luz.
            // Los detallados, solo lo casi opaco (0,995): con 0,9 su borde salia recortado y con puntos sueltos macizos.
            const float solidFrom = detailLock ? 0.995 : 0.9;
            if (i.surfC.y > 2.0) {
                if (texel.a < solidFrom) discard;
                texel.a = 1.0;
            } else if (i.surfC.y > 1.2 && texel.a >= solidFrom) discard;
        } else {
            // Las demas tiras (gola, mejillas, cola, pelo): de canto, mas suave que los mechones (no tienen otra en cruz que
            // las cubra). Sin esto, de lado se veian como laminas de vidrio blancas.
            const float3 plane = normalize(cross(ddx(i.viewPosition), ddy(i.viewPosition)));
            texel.a *= smoothstep(0.04, 0.30, abs(dot(plane, normalize(-i.viewPosition))));
            // La base, medio transparente (un 30 % en la raiz, entera desde un 40 % del largo): la raiz de estas tiras tiene el
            // color de donde nace y las capas de debajo el suyo; opaca, el desfase de las dos se leia como un borde.
            texel.a *= lerp(0.30, 1.0, smoothstep(0.0, 0.40, i.uv.y));
        }
    }
    // Brillo de la hebra (opcion de graficos, surfaceB.x): mate a brillante. El agua lo sube igual.
    const float sheen = coatAny ? lerp(saturate(i.surfB.x), 1.0, soak) : 1.0;
    const float3 bump = gNormalMap.Sample(gNormalSampler, i.uv).xyz * 2.0 - 1.0;
    const float4 ormTexel = gOrmMap.Sample(gOrmSampler, i.uv);
    const float3 orm = ormTexel.rgb;
    // El alfa del mapa ORM marca dos materiales del tripulante. Por debajo de 0,25, piel: sin desgaste de
    // chapa, sin pasar de un albedo creible y con la luz que se cuela bajo ella en el borde de la sombra.
    // De 0,25 a 0,75, ojo mojado: sin desgaste y con su reflejo propio (abajo); de 0,55 a 0,75, el ojo vivo (ShadeLivingEye; ojo_orm.png, el de MakeHuman, lleva 0,50).
    // De 0,75 a 0,88, pelaje por capas (la hebra sigue la gravedad sobre la piel); de 0,88 a 0,97, tira de pelo
    // (la hebra va a lo largo de la V de su imagen). Las dos con brillo de hebra (HairShine), sin desgaste de chapa.
    const bool skin = ormTexel.a < 0.25, wet = ormTexel.a >= 0.25 && ormTexel.a < 0.75, livingEye = ormTexel.a >= 0.55 && ormTexel.a < 0.75;
    const bool cardHair = ormTexel.a >= 0.88 && ormTexel.a < 0.97, hair = ormTexel.a >= 0.75 && ormTexel.a < 0.97;
    const float3 dp1 = ddx(i.viewPosition), dp2 = ddy(i.viewPosition);
    const float2 duv1 = ddx(i.uv), duv2 = ddy(i.uv);
    // Lo horneado, sobre la segunda UV: el relieve fino de los cantos, la oclusion de los rincones y
    // las aristas vivas. Sin mapa: plano, nada tapa, ninguna arista.
    // En el pelaje ese hueco lleva el mapa de color de la raza (tipo 2), sobre la UV unica: nada horneado.
    const float4 bakeTexel = gBakeMap.Sample(gBakeSampler, coat ? i.uv : i.uv2);
    const float4 baked = coatAny ? float4(0.5, 0.5, 1.0, 0.0) : bakeTexel;
    // El color del pelaje por zonas (tipo 2, y 4 en las tiras: el mapa se lee en su segunda UV, la de su raiz; AvatarMesh.cpp,
    // MakeCoatZoneImage): R, la marca; G, la zona clara (vientre, hocico,
    // cara interna de brazos y piernas). 0,5 es el borde. surfaceB.w: de 0, paso nitido (milimetros), a 1, muy difuminado (unos
    // centimetros); +2 si las marcas brillan. surfaceA.yzw: el color de las marcas.
    float3 coatBase = i.color.rgb;
    float markAmt = 0.0, creamAmt = 0.0;  // creamAmt: cuanto es zona clara (vientre, hocico)
    // (Tipos 4 y 6 con mapa de zonas; el 5, mechon macizo sin mapa, no.)
    if (coatAny && ((coat && i.surfC.x > 1.5) || (i.surfC.x > 3.5 && i.surfC.x < 4.5) || i.surfC.x > 5.5)) {
        // El paso, de 1,5 mm a 1,6 cm hacia fuera del borde y un tercio hacia dentro (el mapa: 0 a 1 en 10 cm). Simetrico y
        // ancho borraba las rayas finas, que no llegan muy por encima de 0,5; solo hacia fuera, llenaba los huecos entre rayas.
        const float w = lerp(0.015, 0.16, saturate(fmod(blendRest, 2.0)));
        // El grosor de las marcas y la zona clara del aspecto (surfaceA.x, GameModels.cpp: 1 + grosor + 101 x zona, entre 10202,
        // x 0,49; 0 los de serie, 50 y 50). El grosor corre el borde hasta 6 mm hacia fuera o hacia dentro (el mapa: 0,1 por cada cm).
        const float shapeCode = round(i.surfA.x / 0.49 * 10202.0);
        const float markWidth = shapeCode < 0.5 ? 50.0 : fmod(shapeCode - 1.0, 101.0);
        const float lightTone = shapeCode < 0.5 ? 50.0 : floor((shapeCode - 1.0) / 101.0);
        const float widen = (markWidth - 50.0) / 50.0 * 0.06;
        markAmt = smoothstep(0.5 - w - widen, 0.5 + 0.35 * w - widen, bakeTexel.r);
        const float lightAmt = smoothstep(0.5 - w, 0.5 + 0.35 * w, bakeTexel.g);
        // La zona clara: de 0 (no hay) a 50 (crema, la de siempre); de 50 a 100, ademas, hacia el blanco (el vientre del tigre).
        const float lightStrength = saturate(lightTone / 50.0), whiten = saturate((lightTone - 50.0) / 50.0);
        creamAmt = lightAmt * lightStrength;
        const float lum = dot(coatBase, float3(0.30, 0.59, 0.11));
        // Mas claro y menos saturado: crema. En las tiras y los mechones (tipo 4), un poco menos: con la luz que las atraviesa y sus
        // pelos de guarda ya salian mas blancas que las capas de alrededor.
        const float cream = i.surfC.x > 3.5 && i.surfC.x < 4.5 ? 0.95 : 1.0;  // los mechones macizos (6), como la piel de debajo. (Con 0,62, en el vientre los mechones salian naranjas, como motas.)
        const float3 creamTone = lerp(lerp(coatBase, lum + 0.25, 0.55), float3(0.93, 0.91, 0.87) * max(lum + 0.30, 0.75), whiten * 0.85);
        coatBase = lerp(coatBase, creamTone, creamAmt * 0.85 * cream);
        coatBase = lerp(coatBase, i.surfA.yzw, markAmt);
    }
    const float2 dbake1 = ddx(i.uv2), dbake2 = ddy(i.uv2);
    // Las capas del pelaje de textura escriben profundidad (FurWritesDepth): en el contorno, lo casi transparente no se pinta, para
    // que no tape lo de detras dejando un cerco.
    if (soft && coat && texturedFur && i.surfC.y > 0.0 && texel.a < 0.35 && abs(dot(normalize(i.normal), normalize(-i.viewPosition))) < 0.55) discard;
    if (texel.a < cut) discard;  // recorte: permite modelos 2D con silueta

    const float2 bakedXY = baked.xy * 2.0 - 1.0;
    const float3 bakedBump = float3(bakedXY, sqrt(saturate(1.0 - dot(bakedXY, bakedXY))));
    float3 n = BumpNormal(BumpNormal(normalize(i.normal), dp1, dp2, dbake1, dbake2, bakedBump), dp1, dp2, duv1, duv2, bump);
    const float3 toEye = normalize(-i.viewPosition);
    float3 albedo = texel.rgb * coatBase * lerp(1.0, paintedLock, (0.25 + 0.75 * longFur) * (1.0 - 0.8 * smoothstep(0.022, 0.038, i.strandLength) * (1.0 - i.backFur)));  // en el pelo muy largo, apenas: eran rayos  // paintedLock: los mechones pintados del pelaje de textura (1 si no)
    // (Los mechones macizos, tipo 5 y 6, no: llevan el color de la piel de donde nacen, igual que el pelaje de alrededor.)
    if (coatAny && i.surfC.x > 2.5 && i.surfC.x < 4.5) {
        // Igualar con las capas (medido en una captura: las tiras salian ~20 % mas claras y menos saturadas, amarillentas, y
        // sobre la raya de las capas asomaban como cuadros claros): mas saturadas y un 20 % mas oscuras. Las dos pasadas igual.
        albedo = lerp(dot(albedo, float3(0.30, 0.59, 0.11)).xxx, albedo, lerp(1.30, 1.0, creamAmt)) * lerp(0.80, 0.92, creamAmt);
        // Tiras y mechones no son un tono parejo: cada trozo de ~2 cm de la piel de debajo (su UV, la misma en las dos pasadas) lleva
        // su claro y oscuro (±16 %) y un vaiven calido-frio (±5 %), como los mechones de un pelaje real.
        // Ruido suave (no casillas, que se leian como cuadros) sobre la UV de la piel.
        const float cellTone = ValueNoise(float3(i.uv2 * 70.0, 3.1)) - 0.5, cellHue = ValueNoise(float3(i.uv2 * 40.0, 8.7)) - 0.5;
        albedo *= (1.0 + 0.32 * cellTone) * float3(1.0 + 0.10 * cellHue, 1.0, 1.0 - 0.10 * cellHue);
    }
    // Las hebras canosas: la punta, casi blanca (con el tono de su hebra).
    if (grey > 0.0) albedo = lerp(albedo, float3(0.95, 0.94, 0.92) * dot(texel.rgb, float3(0.40, 0.40, 0.40)), saturate(grey));
    // El pelo mojado se ve mas oscuro y con mas color (el agua llena los huecos entre hebras).
    const float soakDark = lerp(1.0, 0.58, soak);
    float3 coatNoise = 1.0;
    if (coatAny) {
        // Ruido en el color, no en la forma: manchas anchas mas claras y mas oscuras (~10 cm), otras mas finas (~3 cm) y un
        // vaiven de tono calido a frio, pegados al cuerpo (metros de la malla). Asi un pelaje de un color no es plano.
        const float3 m = i.metres;
        const float broad = Fbm(m * 9.0 + 2.3) - 0.5, small = ValueNoise(m * 34.0 + 7.7) - 0.5, hue = Fbm(m * 4.0 + 11.1) - 0.5;
        // Poco: con +-25 % y +-9 %, las manchas claras y oscuras se leian como escamas; el detalle lo ponen los pelos sueltos.
        coatNoise = (1.0 + 0.16 * broad + 0.05 * small) * float3(1.0 + 0.06 * hue, 1.0, 1.0 - 0.07 * hue);
        albedo *= coatNoise;
        albedo = max(lerp(dot(albedo, float3(0.30, 0.59, 0.11)), albedo, 1.0 + 0.35 * soak), 0.0) * soakDark;
    }
    // Ninguna chapa envejece igual que la de al lado: manchas anchas, en metros de la pieza, que
    // rompen la repeticion de la textura vista desde lejos.
    const float wear = Fbm(i.metres * 0.011 + 3.7);
    const float streaks = ValueNoise(i.metres * float3(0.21, 0.21, 0.018) + 9.1);
    if (skin) albedo = min(albedo, 0.88);
    else if (!wet && !hair) albedo *= 0.84 + 0.24 * wear + 0.08 * (streaks - 0.5);
    float rough = clamp(orm.g + (skin || wet || hair ? 0.0 : (wear - 0.5) * 0.22), wet ? 0.05 : 0.10, 1.0);
    if (coatAny) rough = lerp(1.0, rough, sheen);  // mate: la piel bajo el pelo no hace reflejo
    rough = lerp(rough, 0.34, soak * 0.85);  // pelo mojado: una pelicula de agua que refleja el entorno
    float metal = orm.b;
    float occlusion = orm.r * baked.z;
    // Tira de pelo (tipo 3): en la raiz la tapan el pelaje y las otras tiras; la sombra se va aclarando hacia la punta
    // (v de la imagen: 0 raiz, 1 punta), en vez de una tira igual de iluminada de punta a punta.
    // Los mechones tumbados (altura 1; GameModels.cpp, AddFurTufts) no: nacen bajo la piel y lo que asoma ya esta encima de las
    // capas; oscurecidos, cada raiz se veia como el borde de una escama.
    // Los mechones macizos (tipo 5 y 6), menos: su raiz ya nace estrecha y metida en el pelaje; con 0,55 salian mas oscuros
    // que el pelaje de alrededor.
    if (coatAny && !coat && i.surfC.y < 0.5) occlusion *= lerp(i.surfC.x > 4.5 ? 0.82 : 0.55, 1.0, smoothstep(0.0, 0.55, i.uv.y));
    // Pintura gastada: en las aristas que sobresalen asoma el acero a desconchones, no en una raya
    // seguida; y en los rincones se junta la mugre.
    const float chips = smoothstep(0.45, 0.7, baked.w * (0.55 + 0.9 * ValueNoise(i.metres * 23.0 + 5.1))) * (1.0 - metal);
    albedo = lerp(albedo, float3(0.52, 0.53, 0.55), chips);
    rough = lerp(rough, 0.32, chips);
    metal = lerp(metal, 1.0, chips);
    albedo *= lerp(0.78, 1.0, baked.z);
    if (livingEye) {
        ShadeLivingEye(i, toEye, i.color.rgb, albedo, n, rough, occlusion);
        metal = 0.0;
    }
    if (i.surfA.x > 0.5) AsteroidSurface(i.metres, i.surfA, i.surfB, i.surfC, albedo, rough, metal);
    // Las lamparas del interior no hacen sombra: la oclusion pone el contacto que les falta.
    const float contact = 0.4 + 0.6 * baked.z;
    const float3 pure = texel.rgb * coatBase * coatNoise * soakDark;  // lo que brilla por si mismo no se ensucia
    float3 damageGlow = 0.0;
    if (coatAny && blendRest >= 2.0) damageGlow += i.surfA.yzw * markAmt * 0.6;  // marcas luminiscentes: solo esteticas
    if (i.damage.z >= 1.0 && i.damage.x > 0.0) damageGlow = HullDamage(i.metres, i.damage, albedo);
    float inside = 0.0;
    CraterShade(i.metres, i.crater0, i.craterInfo0, front, albedo, damageGlow, inside);
    CraterShade(i.metres, i.crater1, i.craterInfo1, front, albedo, damageGlow, inside);
    CraterShade(i.metres, i.crater2, i.craterInfo2, front, albedo, damageGlow, inside);
    CraterShade(i.metres, i.crater3, i.craterInfo3, front, albedo, damageGlow, inside);
    if (!front) {
        // El interior, visto por un agujero: casi a oscuras, con el resplandor del metal fundido.
        n = -n;
        albedo *= 0.15;
        damageGlow += float3(1.8, 0.6, 0.12) * inside * 0.5;
    }

    // En el vacio no hay luz difusa ambiente: el lado en sombra casi no se ve. Lo poco que llega
    // (la nebulosa, el resto del cielo) se cuela peor en juntas y rincones, y un metal pulido la
    // devuelve como reflejo, mas fuerte cuanto mas de refilon se mira.
    const float3 f0 = lerp(float3(0.04, 0.04, 0.04), albedo, metal);
    const float grazing = pow(1.0 - saturate(dot(n, toEye)), 5.0);
    const float3 mirror = f0 + (max(1.0 - rough, f0) - f0) * grazing;
    // Sombra arrojada: lo que la estrella no ve, no recibe su luz directa.
    const float shadow = front ? ShadowAt(i.viewPosition, normalize(i.normal), i.position.xy) : 0.0;
    const float towardSun = dot(n, i.light);
    // El cielo de la nebulosa no es igual por todos lados: la niebla brilla mas hacia la estrella
    // (dispersa su luz hacia delante), asi que la cara que la mira recibe mas luz de ambiente.
    const float3 sky = i.ambientColor * i.shading.x * occlusion * (0.72 + 0.38 * towardSun);
    // Con el cubemap del entorno, el ambiente es el cielo de verdad: la niebla mas viva hacia la estrella,
    // los planetas, el panorama. Sin el (luz baja, camaras de la nave), un solo color como antes.
    const bool environment = fmod(uLampInfo.z, 2.0) > 0.5;
    float3 lit = environment ? EnvironmentLight(n, front ? normalize(i.normal) : -normalize(i.normal), toEye, albedo, rough, metal, occlusion)
                                   : sky * (albedo * (1.0 - metal) + mirror * (1.0 - 0.5 * rough));
    // La luz que no llega directa (el entorno, los rebotes): la que la oclusion de pantalla puede apagar.
    float3 indirect = lit;
    // La oclusion tambien apaga algo la luz directa en las juntas.
    const float crevice = 0.55 + 0.45 * occlusion;
    lit += Shine(n, i.light, toEye, albedo, rough, metal, i.lightColor) * crevice * shadow;
    if (skin) {
        // Dispersion bajo la piel, barata: la luz da la vuelta un poco mas alla del borde de la sombra
        // y sale rojiza (la sangre se queda el verde y el azul). Ablanda el corte duro de la chapa.
        const float wrapped = saturate((towardSun + 0.5) / 1.5) - saturate(towardSun);
        lit += albedo * i.lightColor * wrapped * float3(0.85, 0.36, 0.24) * crevice * lerp(0.6, 1.0, shadow);
    }
    if (hair) {
        // La direccion de la hebra, en vista (+Y es abajo): el pelaje cae sobre la piel (la gravedad sin su parte normal);
        // una tira, a lo largo de su V. Siempre hacia abajo, para que el brillo no cambie de signo de un pixel a otro.
        const float3 down = float3(0.0, 1.0, 0.0);
        float3 strand = down - n * dot(down, n);
        if (cardHair) {
            const float det = duv1.x * duv2.y - duv1.y * duv2.x;
            if (abs(det) > 1e-12) strand = (dp2 * duv1.x - dp1 * duv2.x) / det;
        }
        strand = dot(strand, strand) > 1e-8 ? normalize(strand) : float3(1.0, 0.0, 0.0);
        if (dot(strand, down) < 0.0) strand = -strand;
        const bool detail = uLampInfo.y >= 2.0;
        const float spark = frac(texel.r * 61.0 + texel.g * 17.0);
        lit += (i.surfC.x > 6.5 && i.surfC.z > 0.5 ? 0.25 : 1.0) * (1.0 - 0.75 * guardHair) * HairShine(n, strand, i.light, toEye, albedo, i.lightColor, spark, detail, soak) * shadow * occlusion * (0.35 + 0.65 * texel.r) * sheen * (cardHair ? 0.40 : 1.0);  // tiras y mechones, mas mates: el brillo los dejaba amarillos
        // Fieltro: la luz que atraviesa el pelo y la que se pierde a contraluz (algo de brillo de borde). Mojado, el pelo
        // apelmazado deja pasar menos.
        // Luz envolvente: el pelo es un volumen de hebras, no una superficie; la luz pasa algo mas alla del borde de la sombra y
        // el paso de lo iluminado a lo oscuro es blando (como la dispersion de la piel, sin el tinte rojo).
        // En los mechones tumbados (altura 1) la luz solo pasa cerca de la punta, donde quedan pelos sueltos: la base es un
        // manto macizo, y con la luz de atras entera se veia translucida, como una mancha de otro tono.
        const float through = cardHair ? lerp(i.surfC.y > 0.5 ? 0.15 : 0.35, 0.70, smoothstep(0.45, 0.95, i.uv.y)) : 1.0;  // la punta deja pasar el 70 %, no todo
        const float wrapped = saturate((towardSun + 0.45) / 1.45) - saturate(towardSun);
        lit += albedo * i.lightColor * wrapped * 0.8 * through * crevice * lerp(0.5, 1.0, shadow);
        // Los picos del contorno (tipo 7) llevan la normal de su raiz, siempre de canto: con el brillo de borde entero salian amarillos.
        const float rim = pow(1.0 - saturate(dot(n, toEye)), 3.0) * (i.surfC.x > 6.5 && i.surfC.z > 0.5 ? 0.15 : 1.0);
        lit += albedo * (i.lightColor * (1.0 - shadow) * 0.10 * saturate(towardSun + 0.4) * through + i.ambientColor * rim * 0.9) * crevice * (1.0 - 0.6 * soak);
    }
    if (wet) {
        // Un ojo siempre refleja algo: aunque la ceja le haga sombra, la pelicula de lagrimas devuelve la
        // luz de lo que tiene delante. Un brillo pequeno arriba y a un lado de la pupila (como la luz de
        // relleno de un retrato) y el blanco nunca del todo en sombra.
        const float3 fill = normalize(toEye + float3(-0.12, -0.10, 0.0));  // en vista, -Y es arriba
        // Bajo el parpado (la oclusion horneada) no llega ni el reflejo ni el relleno: el ojo se hunde en su
        // cuenca en vez de flotar delante de la cara.
        const float lid = occlusion * occlusion;
        lit += ShineFrom(n, fill, fill, toEye, 0.0, rough, 0.0, i.lightColor * 0.55 + i.ambientColor * 2.0) * lid;
        lit += albedo * i.lightColor * 0.10 * (1.0 - shadow) * lid;
    }

    // Rebote: las chapas blancas iluminadas devuelven parte de la luz (su albedo ronda 0,8) a lo
    // que tienen alrededor. Llega sobre todo a las caras de espaldas al sol y a lo que queda a la
    // sombra de otra pieza; por eso la sombra no es negra, sino del color de la luz, mas tenue.
    const float bounceIn = 0.13 * saturate(0.55 - 0.45 * towardSun) + 0.12 * (1.0 - shadow) * saturate(towardSun + 0.2);
    const float3 bounce = albedo * (1.0 - metal) * i.lightColor * bounceIn * occlusion;
    lit += bounce;
    indirect += bounce;

    // Segunda luz: otra estrella o el reflejo de un planeta. Un planeta cercano es una lampara
    // enorme: ademas de su brillo directo, baña de luz suave todo el lado que lo mira.
    if (dot(i.light2Color, i.light2Color) > 0.0) {
        lit += Shine(n, i.light2, toEye, albedo, rough, metal, i.light2Color) * crevice;
        const float3 bath = albedo * (1.0 - metal) * i.light2Color * saturate(0.5 + 0.5 * dot(n, i.light2)) * 0.18 * occlusion;
        lit += bath;
        indirect += bath;
    }

    // Lamparas de la nave (balizas, luces de navegacion, focos): iluminan lo que tienen cerca y se
    // notan sobre todo en lo que esta a la sombra. Se apagan suaves hasta su alcance.
    // Con luz Alta o Ultra, ademas, la sala que alumbran se refleja: un metal no solo devuelve el
    // punto de cada lampara, sino las paredes y el techo iluminados a su alrededor. Es un reflejo muy
    // borroso, mas fuerte hacia donde esta la lampara segun se mire, y en la pintura solo asoma de
    // refilon (el brillo satinado del acrilico).
    const bool room = uLampInfo.y >= 2.0;
    const float3 reflected = reflect(-toEye, n);
    const uint lamps = (uint)uLampInfo.x;
    for (uint k = 0; k < lamps && k < kMaxPointLights; ++k) {
        // Luz de tubo: la difusa llega del punto del tramo mas cercano, asi que una tira larga alumbra
        // igual a todo lo largo en vez de dejar una mancha en su centro; el brillo sale del punto del
        // tramo que mas cerca pasa del rayo reflejado, y se estira como el reflejo de un tubo.
        const float3 axis = uLampAxis[k].xyz;
        const float axis2 = dot(axis, axis);
        const float3 toCentre = uLampPosition[k].xyz - i.viewPosition;
        const float3 toLamp = axis2 > 0.0 ? toCentre + axis * clamp(-dot(toCentre, axis) / axis2, -1.0, 1.0) : toCentre;
        const float d = length(toLamp);
        const float reach = uLampPosition[k].w;
        if (d >= reach || d <= 1e-6) continue;
        float3 toShine = toLamp;
        if (axis2 > 0.0) {
            const float3 l0 = toCentre - axis, along = axis * 2.0;
            const float ra = dot(reflected, along);
            const float t = saturate((dot(reflected, l0) * ra - dot(l0, along)) / max(dot(along, along) - ra * ra, 1e-12));
            toShine = l0 + along * t;
        }
        const float edge = 1.0 - d / reach;
        const float closeness = d / (reach * 0.18);
        const float fall = edge * edge / (1.0 + closeness * closeness);
        const float3 l = toLamp / d;
        lit += ShineFrom(n, l, normalize(toShine), toEye, albedo, rough, metal, uLampColor[k].rgb * fall) * crevice * contact;
        float3 around = albedo * (1.0 - metal) * uLampColor[k].rgb * fall * 0.06 * occlusion;  // lo que rebota alrededor
        if (room) {
            const float toward = saturate(dot(reflected, l) * 0.5 + 0.5);
            around += mirror * uLampColor[k].rgb * fall * (0.05 + 0.25 * toward * toward) * (1.0 - 0.5 * rough) * occlusion;
        }
        lit += around;
        indirect += around;
    }
    const float3 total = lit + pure * i.shading.y + damageGlow;
    float alpha = soft ? texel.a : 1.0;
    if (uLampInfo.z > 1.5 && !soft) {
        // Para ao.hlsl: que parte de la luz de este pixel es de ambiente (el brillo propio no se ocluye).
        const float3 luma = float3(0.2126, 0.7152, 0.0722);
        alpha = saturate(dot(indirect, luma) / max(dot(total, luma), 1e-9));
    }
    return float4(total, alpha);
}

float4 PSMesh(VsOut i, bool front : SV_IsFrontFace) : SV_Target0 { return ShadeMesh(i, front, 0.5, false); }

// Borde suave (cejas, pestanas): lo casi transparente no se pinta y lo demas se funde por su alfa.
float4 PSMeshSoft(VsOut i, bool front : SV_IsFrontFace) : SV_Target0 { return ShadeMesh(i, front, 0.02, true); }
