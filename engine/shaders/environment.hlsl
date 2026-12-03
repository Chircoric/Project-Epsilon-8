// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// environment.hlsl - El entorno de la camara en un cubemap pequeno, para los reflejos (DXIL, SM 6.0).
//
// SdlGpuBackend::DrawEnvironment lo pinta en cada fotograma, cara a cara, en los ejes de la vista, antes
// de la escena. Lo que cae dentro del encuadre sale de la imagen del fotograma anterior: la nebulosa, el
// cielo, los planetas y las explosiones tal cual se vieron. La propia nave no (lo que esta a menos de
// kNearKm), porque no se refleja en si misma. Lo que cae fuera, del promedio de lo que se ve, mas vivo
// hacia las estrellas (el polvo dispersa su luz hacia delante), con los planetas con atmosfera encima.
// Sin imagen anterior (el primer fotograma, un cambio de tamano), el panorama del cielo y el color de la
// niebla. Despues se generan las mips, y mesh.hlsl lee mas borroso cuanto mas rugoso es el material.

struct VsOut {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

Texture2D<float4> gSky : register(t0, space2);    // panorama equirectangular (2:1)
SamplerState gSkySampler : register(s0, space2);
Texture2D<float4> gScene : register(t1, space2);  // la escena HDR del fotograma anterior
SamplerState gSceneSampler : register(s1, space2);
Texture2D<float> gDepth : register(t2, space2);   // su profundidad: Z invertida, cerca / z
SamplerState gDepthSampler : register(s2, space2);

static const uint kEnvStars = 4;
static const uint kEnvPlanets = 4;
static const float kNearKm = 50.0;       // mas cerca, es la nave (o lo que lleva al lado): no cuenta
// Un sol en pantalla y su halo no se reflejan enteros: ya los pone la luz directa, y si no, una nave a
// contraluz quedaria tan clara como el halo que tiene detras.
static const float kBrightest = 0.6;
// Lo que no se ve (detras de la camara) sale del promedio y se oscurece algo: si no, una nave a contraluz
// queda tan clara como la nebulosa del fondo y pierde la silueta.
static const float kUnseen = 0.7;

cbuffer EnvCB : register(b0, space3) {
    float4x4 uCameraToWorld;
    float4 uSkyTint;                    // a = hay panorama
    float4 uFog;                        // rgb = color de la niebla, a = cuanto tapa el cielo (sin imagen anterior)
    float4 uInfo;                       // x = cara (0 +X, 1 -X, 2 +Y, 3 -Y, 4 +Z, 5 -Z), y = estrellas, z = planetas, w = hay imagen anterior
    float4 uClear;                      // el fondo sin panorama
    float4 uScreen;                     // xy = focal / ancho y focal / alto (de direccion a uv), z = plano cercano (km)
    float4 uStarDir[kEnvStars];         // xyz = direccion en vista
    float4 uStarColor[kEnvStars];       // rgb = color, a = cuanto ilumina la niebla
    float4 uPlanetCenter[kEnvPlanets];  // xyz = centro en vista (km), w = radio (km)
    float4 uPlanetColor[kEnvPlanets];   // rgb = color del aire, a = intensidad
    float4 uPlanetSun[kEnvPlanets];     // xyz = hacia su estrella
};

// La direccion de un pixel de cada cara, con el convenio de los cubemaps de Direct3D (v crece hacia abajo).
float3 FaceDirection(uint face, float2 uv) {
    const float s = uv.x * 2.0 - 1.0, t = uv.y * 2.0 - 1.0;
    switch (face) {
        case 0: return float3(1.0, -t, -s);
        case 1: return float3(-1.0, -t, s);
        case 2: return float3(s, 1.0, t);
        case 3: return float3(s, -1.0, -t);
        case 4: return float3(s, -t, 1.0);
        default: return float3(-s, -t, -1.0);
    }
}

// Un punto de la imagen anterior: su color y si vale (no es la nave).
float4 ScreenAt(float2 uv) {
    const float depth = gDepth.SampleLevel(gDepthSampler, uv, 0.0);
    const bool near = depth > 0.0 && uScreen.z / depth < kNearKm;
    return float4(min(gScene.SampleLevel(gSceneSampler, uv, 0.0).rgb, kBrightest), near ? 0.0 : 1.0);
}

// Cuanto brilla el polvo en una direccion, segun las estrellas que tenga delante (1 = de espaldas a todas).
// La fuerza de una estrella sobre la niebla crece sin limite al acercarse (1 / d^2); aqui satura en 3, o
// junto a un sol todo lo que no se ve, de lado, saldria muchas veces mas claro que lo que se ve.
float GlowToward(float3 d) {
    float glow = 1.0;
    [unroll] for (uint k = 0; k < kEnvStars; ++k) {
        if (k >= (uint)uInfo.y) break;
        const float toward = saturate(dot(d, uStarDir[k].xyz));
        const float strength = 3.0 * uStarColor[k].a / (1.0 + uStarColor[k].a);
        glow += strength * (0.6 * toward * toward + 2.4 * pow(toward, 16.0));
    }
    return glow;
}

float4 PSEnvironment(VsOut i) : SV_Target0 {
    const float3 d = normalize(FaceDirection((uint)uInfo.x, i.uv));
    const float glow = uFog.a > 0.0 ? GlowToward(d) : 1.0;

    float3 c;
    float framed = 0.0;  // cuanto de esta direccion sale de la imagen
    if (uInfo.w > 0.5) {
        // El promedio de lo que se ve, en una rejilla de 5 x 4 puntos sin la nave. A cada punto se le quita
        // lo que brilla por tener una estrella delante, y luego se pone el de esta direccion: si no, mirando
        // hacia el sol, todo lo de detras de la camara saldria tan claro como su halo. Por lo mismo, lo que
        // queda cerca de una estrella (su halo, que puede llenar media pantalla) apenas cuenta.
        float4 sum = 0.0;
        [unroll] for (int y = 0; y < 4; ++y)
            [unroll] for (int x = 0; x < 5; ++x) {
                const float2 at = float2((x + 0.5) / 5.0, (y + 0.5) / 4.0);
                const float4 s = ScreenAt(at);
                const float3 dir = normalize(float3((at - 0.5) / uScreen.xy, 1.0));
                const float lit = uFog.a > 0.0 ? GlowToward(dir) : 1.0;
                float nearest = 0.0;
                [unroll] for (uint k = 0; k < kEnvStars; ++k)
                    if (k < (uint)uInfo.y) nearest = max(nearest, saturate(dot(dir, uStarDir[k].xyz)));
                const float away = 1.0 - nearest * nearest;
                const float weight = s.a * (0.02 + away * away * away);
                sum += float4(s.rgb * (weight / lit), weight);
            }
        c = (sum.a > 0.0 ? sum.rgb / sum.a : uClear.rgb) * glow * kUnseen;
        if (d.z > 0.0) {
            const float2 uv = d.xy / d.z * uScreen.xy + 0.5;
            const float2 inside = saturate(min(uv, 1.0 - uv) / 0.08);
            const float4 s = ScreenAt(uv);
            framed = inside.x * inside.y * s.a;
            c = lerp(c, s.rgb, framed);
        }
    } else {
        c = uClear.rgb;
        if (uSkyTint.a > 0.5) {
            const float3 w = mul((float3x3)uCameraToWorld, d);
            const float pi = 3.14159265358979;
            const float2 uv = float2(atan2(w.x, w.z) / (2.0 * pi) + 0.5, asin(clamp(w.y, -1.0, 1.0)) / pi + 0.5);
            c = gSky.SampleLevel(gSkySampler, uv, 0.0).rgb * uSkyTint.rgb;
        }
        if (uFog.a > 0.0) c = lerp(c, uFog.rgb * glow, uFog.a);
    }

    // Planetas con atmosfera fuera del encuadre: el disco iluminado por su estrella, la cara de noche oscura
    // y un borde de aire.
    [unroll] for (uint p = 0; p < kEnvPlanets; ++p) {
        if (p >= (uint)uInfo.z) break;
        const float3 centre = uPlanetCenter[p].xyz;
        const float radius = uPlanetCenter[p].w;
        const float along = dot(d, centre);
        const float miss2 = dot(centre, centre) - along * along;
        if (along <= 0.0 || miss2 >= radius * radius) continue;
        const float3 hit = d * (along - sqrt(radius * radius - miss2));
        const float3 n = normalize(hit - centre);
        const float day = saturate(dot(n, uPlanetSun[p].xyz));
        const float rim = pow(1.0 - saturate(dot(n, -d)), 3.0);
        const float3 air = uPlanetColor[p].rgb * uPlanetColor[p].a;
        c = lerp(air * (0.5 * day + rim * saturate(day + 0.25)) + c * 0.02, c, framed);
    }
    return float4(c, 1.0);
}
