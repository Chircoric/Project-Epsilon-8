// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// sphere.hlsl - Esferas calculadas por pixel (DXIL, Shader Model 6.0).
//
// No hay malla. El vertex shader coloca un cuadro que atraviesa el centro de la esfera y
// mira a la camara, con tamano justo para cubrir la silueta. Por pixel se resuelve el
// choque rayo-esfera, se obtiene la normal real y se gira hasta el espacio del cuerpo.
//
// El calculo usa el radio como unidad. Asi se evita restar numeros enormes a gran distancia,
// lo que en float haria temblar el borde.
//
// Registros de SDL_GPU: t[n] space0 = buffers de vertice; b[n] space1 = uniforms de vertice;
//                       t[n] space2 = buffers de fragmento; b[n] space3 = uniforms de fragmento.

cbuffer FrameCB : register(b0, space1) {
    float4x4 uProjection;
    float2 uViewport;
    uint uFirstInstance;  // Direct3D no suma first_instance a SV_InstanceID
    float uFramePad;
};

ByteAddressBuffer gSpheresVS : register(t0, space0);
// La superficie horneada de los planetas cercanos (SdlGpuBackend, horneado): una capa por planeta, en
// proyeccion equirectangular (u = longitud, v = latitud). Color: albedo / 2 y, en el alfa, el brillo del mar
// (terrestres) o la luz propia (roca). Pendiente: sus dos componentes en la base de Tangents(n).
// SDL_GPU pone primero las texturas muestreadas y despues los buffers: gSpheresPS va detras de ellas.
Texture2DArray<float4> gBakeColor : register(t0, space2);
Texture2DArray<float4> gBakeSlope : register(t1, space2);
// La baldosa local (horneado de cerca): el trozo de planeta bajo la camara hasta el horizonte, en proyeccion
// gnomonica sobre el plano tangente en su centro. Dos capas: una se ve mientras se pinta la otra.
Texture2DArray<float4> gLocalColor : register(t2, space2);
Texture2DArray<float4> gLocalSlope : register(t3, space2);
SamplerState gBakeColorSampler : register(s0, space2);
SamplerState gBakeSlopeSampler : register(s1, space2);
// Las nubes de la baldosa (bit 4 de bake.w): densidad, cimas, parte de nube pequena y densidad para la sombra,
// en la misma proyeccion que la baldosa (uCloud*). Se repintan cada pocos fotogramas: las nubes se mueven.
Texture2DArray<float4> gCloudTile : register(t4, space2);
SamplerState gLocalColorSampler : register(s2, space2);
SamplerState gLocalSlopeSampler : register(s3, space2);
SamplerState gCloudTileSampler : register(s4, space2);
ByteAddressBuffer gSpheresPS : register(t5, space2);
// La rejilla de las raices de Europa (RootGrid.h): el planeta cercano que la tiene lleva el bit 1 de bake.w.
ByteAddressBuffer gRootGrid : register(t6, space2);

cbuffer SphereCB : register(b0, space3) {
    float uNearZ;
    float uTime;
    float uStarBoost;    // las estrellas superan 1 para que el bloom las haga brillar
    float uDetail;       // calidad de la luz: 3 = ultra
    float4 uAmbient;     // luz de la nebulosa que llega por todos lados (0 fuera de ella)
    // Parametros de forma de cada variante (PlanetColor.h, ajustes en vivo): uShape[2 * id] y [2 * id + 1].
    float4 uShape[64];
};

// El trabajo de horneado: que esfera del buffer, el tamano de la textura y el nivel de detalle.
cbuffer BakeCB : register(b1, space3) {
    uint uBakeInstance;
    float uBakeWidth;
    float uBakeHeight;
    float uBakeDetail;
};

// La baldosa local: la que se ve (PSSphere, el planeta con el bit 2 de bake.w) o la que se pinta
// (PSSphereLocalBake). Centro y ejes en coordenadas del cuerpo.
cbuffer LocalCB : register(b2, space3) {
    float4 uLocalCenter;   // xyz: centro; w: media anchura en el plano tangente (tangente del angulo)
    float4 uLocalT1;       // xyz: eje x del plano; w: capa
    float4 uLocalT2;       // xyz: eje y del plano; w: texeles por lado
    float4 uCloudCenter;   // lo mismo para la textura de nubes (gCloudTile)
    float4 uCloudT1;
    float4 uCloudT2;
};
static float gCloudTileOn = 0.0;   // 1 = PSSphere lee las nubes de gCloudTile

// Oren-Nayar: la luz sobre un suelo rugoso. Un planeta de roca o de tierra no es plastico: hacia el
// borde no se apaga tanto como dice Lambert y devuelve mas luz hacia donde viene el sol.
float OrenNayar(float3 n, float3 l, float3 v, float sigma) {
    const float cosI = dot(n, l), cosR = dot(n, v);
    if (cosI <= 0.0) return 0.0;
    const float s2 = sigma * sigma;
    const float A = 1.0 - 0.5 * s2 / (s2 + 0.33);
    const float B = 0.45 * s2 / (s2 + 0.09);
    const float3 li = l - n * cosI, vr = v - n * cosR;
    const float cosPhi = dot(li, vr) * rsqrt(max(dot(li, li) * dot(vr, vr), 1e-8));
    const float thetaI = acos(saturate(cosI)), thetaR = acos(saturate(max(cosR, 0.0)));
    const float alpha = max(thetaI, thetaR), beta = min(thetaI, thetaR);
    return cosI * (A + B * max(cosPhi, 0.0) * sin(alpha) * tan(min(beta, 1.5)));
}

static const uint kStride = 272;
static const float kAtmosphere = 0.13;  // grueso maximo de la atmosfera visible, en radios
static const float kStarHalo = 0.9;     // hasta donde llegan los rayos de una estrella, en radios

struct VsOut {
    float4 position : SV_Position;
    float2 plane : TEXCOORD0;                 // coordenadas sobre el cuadro, en radios
    nointerpolation uint instance : TEXCOORD1;
};

// Base ortonormal con w apuntando de la camara al centro.
void MakeBasis(float3 w, out float3 u, out float3 v) {
    const float3 reference = abs(w.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0);
    u = normalize(cross(reference, w));
    v = cross(w, u);
}

VsOut VSSphere(uint vertexId : SV_VertexID, uint instanceId : SV_InstanceID) {
    static const float2 kCorners[6] = {
        float2(-1, -1), float2(1, -1), float2(1, 1),
        float2(-1, -1), float2(1, 1),  float2(-1, 1)
    };

    const uint instance = instanceId + uFirstInstance;
    const uint base = instance * kStride;
    const float4 sphere = asfloat(gSpheresVS.Load4(base));
    const float pixelRadius = asfloat(gSpheresVS.Load(base + 44));
    const float haze = asfloat(gSpheresVS.Load(base + 124));
    const bool star = int(asfloat(gSpheresVS.Load(base + 56)) + 0.5) == 4;
    const float distance = length(sphere.xyz);
    const float3 w = sphere.xyz / distance;
    float3 u, v;
    MakeBasis(w, u, v);

    // El cono tangente corta el plano del centro a r / cos(a), no a r.
    const float sine = min(sphere.w / distance, 0.9995);
    float reach = (1.0 + 2.0 / pixelRadius + (haze > 0.0 ? kAtmosphere * 1.1 : 0.0)) / sqrt(1.0 - sine * sine);
    // Los rayos de una estrella llegan lejos: el cono que los contiene es mas abierto que el del disco.
    if (star) {
        const float wide = 1.0 + kStarHalo + 2.0 / pixelRadius;
        reach = wide / sqrt(max(1.0 - wide * wide * sine * sine, 0.05));
    }
    // Un planeta con anillos: el cuadro tiene que cubrir la corona entera.
    const float ringOuter = asfloat(gSpheresVS.Load(base + 244));
    if (!star && asfloat(gSpheresVS.Load(base + 248)) > 0.0) {
        reach = max(reach, (ringOuter + 2.0 / pixelRadius) / sqrt(max(1.0 - ringOuter * ringOuter * sine * sine, 0.05)));
    }
    const float2 plane = kCorners[vertexId] * reach;
    const float3 position = sphere.xyz + (u * plane.x + v * plane.y) * sphere.w;

    VsOut o;
    o.position = mul(uProjection, float4(position, 1.0));
    o.plane = plane;
    o.instance = instance;
    return o;
}

// --- Ruido 3D ------------------------------------------------------------------
// No usa texturas: no ocupa memoria de video, no tiene costuras ni polos y cada semilla
// produce un cuerpo distinto.

float Hash(int3 p) {
    uint3 v = uint3(p) * 1664525u + 1013904223u;
    v.x += v.y * v.z;
    v.y += v.z * v.x;
    v.z += v.x * v.y;
    v ^= v >> 16;
    v.x += v.y * v.z;
    return float(v.x) * (1.0 / 4294967296.0);
}

float Noise(float3 p) {
    const int3 i = int3(floor(p));
    const float3 f = p - floor(p);
    const float3 s = f * f * (3.0 - 2.0 * f);
    const float x00 = lerp(Hash(i), Hash(i + int3(1, 0, 0)), s.x);
    const float x10 = lerp(Hash(i + int3(0, 1, 0)), Hash(i + int3(1, 1, 0)), s.x);
    const float x01 = lerp(Hash(i + int3(0, 0, 1)), Hash(i + int3(1, 0, 1)), s.x);
    const float x11 = lerp(Hash(i + int3(0, 1, 1)), Hash(i + int3(1, 1, 1)), s.x);
    return lerp(lerp(x00, x10, s.y), lerp(x01, x11, s.y), s.z) * 2.0 - 1.0;
}

// Giro entre capas: evita que las ondulaciones queden alineadas con los ejes.
static const float3x3 kOctaveTurn = float3x3(0.00, 0.80, 0.60, -0.80, 0.36, -0.48, -0.60, -0.48, 0.64);

// Suma capas de ruido. La capa con decimales entra gradualmente, sin saltos al acercarse.
float Fbm(float3 p, float octaves, float gain = 0.54) {
    float sum = 0.0, amplitude = 0.55;
    const int count = int(ceil(octaves));
    [loop] for (int k = 0; k < count; ++k) {
        sum += amplitude * saturate(octaves - float(k)) * Noise(p);
        p = mul(kOctaveTurn, p) * 2.03 + 11.7;
        amplitude *= gain;
    }
    return sum;
}

// --- Superficies ---------------------------------------------------------------

struct Surface {
    float3 albedo;    // reacciona a la luz
    float3 emission;  // brilla por si misma
    float3 slope;     // pendiente del relieve en el espacio del cuerpo: tuerce la normal
    float gloss;      // 1 = agua: refleja el sol
};

Surface MakeSurface(float3 albedo) {
    Surface s;
    s.albedo = albedo;
    s.emission = float3(0, 0, 0);
    s.slope = float3(0, 0, 0);
    s.gloss = 0.0;
    return s;
}

// Dos direcciones tangentes a la esfera en n.
void Tangents(float3 n, out float3 t1, out float3 t2) {
    t1 = normalize(cross(n, abs(n.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0)));
    t2 = cross(n, t1);
}

// Hielo desde los polos. cap = 0 no pone nada; cap = 1 cubre todo el cuerpo.
float IceMask(float3 n, float warp, float cap) {
    const float limit = 1.12 - cap * 1.4;
    return cap <= 0.0 ? 0.0 : smoothstep(limit - 0.02, limit + 0.02, abs(n.y) + warp * 0.10);
}

// Altura de las nubes sobre el suelo, en radios del planeta (exagerada: asi se ve el paralelo y la
// sombra desplazada; la real seria diez veces menor).
static const float kCloudHeight = 0.014;

// Hielo polar organico: el borde sigue una linea irregular (no un paralelo), se deshace en banquisa rota
// por fuera, y dentro tiene grietas y zonas de hielo mas grueso. x = cuanto hielo; y = grietas.
float2 TerranIce(float3 n, float seed, float detail, float cap) {
    if (cap <= 0.0) return float2(0, 0);
    const float limit = 1.12 - cap * 1.4;
    const float edgeNoise = Fbm(n * 3.2 + seed + 7.0, 4.0) * 0.30 + Fbm(n * 13.0 + seed * 2.0, min(detail, 5.0)) * 0.10;
    const float x = abs(n.y) + edgeNoise * 0.5;
    const float pack = smoothstep(limit - 0.12, limit, x) * smoothstep(0.05, 0.50, Fbm(n * 26.0 + seed * 3.0, min(detail, 5.0)) + 0.35);
    const float sheet = smoothstep(limit, limit + 0.07, x);
    const float cracks = pow(saturate(1.0 - abs(Fbm(n * 17.0 + seed * 4.0, min(detail, 5.0), 0.5)) * 2.6), 4.0) * sheet;
    return float2(max(sheet, pack * 0.85), cracks);
}

// Lineae de los mundos tipo Europa en forma de raices. Cada sistema nace en un punto y echa un tronco hacia
// los dos lados: un paseo al azar sobre la esfera, con una curvatura propia, que se afina hacia las puntas.
// De los nudos del tronco salen ramas, y de las ramas raicillas, cada vez mas cortas, finas y tenues.
// Todo sale de un hash de senos, asi que cada pixel rehace el mismo arbol; los sistemas, ramas y
// raicillas lejanos se saltan enteros.
struct RootAcc {
    float dark;     // trazo oscuro
    float halo;     // franja ancha y difusa a los lados (la banda triple)
    float crest;    // centro claro de los troncos (doble cresta)
    float3 ridge;   // pendiente de las crestas
};

float RootHash(float k) { return frac(sin(k * 12.9898 + 4.1414) * 43758.5453); }

// El azar de las raices: el hash entero de Noise con claves enteras (sistema; nudo o rama; cual). Con el hash de
// senos, una diferencia en el ultimo bit entre dos sombreadores (la esfera y PSRootSegments se compilan aparte)
// torcia un tronco o hacia nacer una rama en uno y no en el otro; asi sale igual en todos.
int RootSystemKey(float seed, int s) { return int((asuint(seed) * 2654435761u) >> 1) + s * 7919; }
float RootRand(int sys, int a, int b) { return Hash(int3(sys, a, b)); }

// Gira la direccion tangente d alrededor del punto p de la esfera.
float3 RootTurn(float3 p, float3 d, float angle) { return d * cos(angle) + cross(p, d) * sin(angle); }

// Un tramo de raiz de a a b, de ancho w (radianes); trunk le da cresta y relieve.
void RootSegment(float3 q, float3 a, float3 b, float w, float strength, bool trunk, float texel, inout RootAcc acc) {
    const float3 v = b - a;
    const float t = saturate(dot(q - a, v) / max(dot(v, v), 1e-9));
    const float3 off = q - normalize(a + v * t);
    const float d2 = dot(off, off);
    const float haloW = w * 4.5;
    if (d2 > haloW * haloW * 6.0 && d2 > texel * texel * 6.0) return;
    const float d = sqrt(d2);
    const float wEff = max(w, texel * 0.75);      // menos de un pixel: se ensancha y se aclara
    const float vis = w / wEff;
    const float core = 1.0 - smoothstep(wEff * 0.45, wEff * 1.25, d);
    acc.dark = max(acc.dark, core * vis * strength);
    acc.halo = max(acc.halo, exp(-d2 / (haloW * haloW)) * strength);
    if (trunk) {
        acc.crest = max(acc.crest, exp(-d2 / (wEff * wEff * 0.08)) * vis * vis);
        acc.ridge += off * (-2.0 / (wEff * wEff)) * core * vis;
    }
}

void EuropaRoots(float3 n, float3 q, float seed, float texel, float tint, inout RootAcc acc) {
    // (El azar sale de RootRand, con claves enteras: ya no hace falta desplazar por la semilla aqui.)
    const int kSystems = 84, kTrunk = 14, kBranch = 8, kTwig = 3;
    const float stepT = 0.075, stepB = 0.05, stepW = 0.035;
    // Alcance de una rama con sus raicillas, y de un sistema entero, para saltarlos.
    const float reachB = cos(stepB * kBranch + stepW * kTwig + 0.02);
    const float reachS = cos(stepT * kTrunk + stepB * kBranch + stepW * kTwig + 0.02);
    const float reachW = cos(stepW * kTwig + 0.015);
    [loop] for (int s = 0; s < kSystems; ++s) {
        const int sysKey = RootSystemKey(seed, int(s));
        const float3 c = normalize(float3(RootRand(sysKey, 0, 0), RootRand(sysKey, 0, 1), RootRand(sysKey, 0, 2)) * 2.0 - 1.0 + 1e-4);
        if (dot(n, c) < reachS) continue;
        const float3 r = normalize(float3(RootRand(sysKey, 0, 3), RootRand(sysKey, 0, 4), RootRand(sysKey, 0, 5)) * 2.0 - 1.0 + 1e-4);
        const float3 d0 = normalize(r - c * dot(r, c) + 1e-5);
        const float wTrunk = lerp(0.0030, 0.0062, RootRand(sysKey, 0, 6));
        const float bend = (RootRand(sysKey, 0, 7) - 0.5) * 0.30;     // curvatura propia del tronco
        [loop] for (int side = 0; side < 2; ++side) {
            float3 p = c;
            float3 d = side == 0 ? d0 : -d0;
            const float bendS = side == 0 ? bend : -bend;
            [loop] for (int i = 0; i < kTrunk; ++i) {
                const int ni = 100 + int(side) * 20 + i;
                d = RootTurn(p, d, bendS + (RootRand(sysKey, ni, 0) - 0.5) * 0.65);
                const float3 p2 = normalize(p + d * stepT);
                d = normalize(d - p2 * dot(d, p2));
                // Si lo que queda de tronco (con sus ramas, raicillas y el halo) ya no llega al pixel, se corta.
                // Cada paso acerca como mucho stepT, asi que no cambia nada de lo que se ve.
                if (dot(n, p) < cos(min(stepT * float(kTrunk - i) + stepB * kBranch + stepW * kTwig + 0.09, 3.14))) break;
                const float taper = 1.0 - float(i) / float(kTrunk + 2);
                RootSegment(q, p, p2, wTrunk * taper, 0.95 * tint, true, texel, acc);
                // Rama desde este nudo.
                if (RootRand(sysKey, ni, 1) < 0.85 && dot(n, p2) > reachB) {
                    const float sideB = RootRand(sysKey, ni, 2) < 0.5 ? -1.0 : 1.0;
                    float3 bd = RootTurn(p2, d, sideB * lerp(0.45, 1.10, RootRand(sysKey, ni, 3)));
                    float3 bp = p2;
                    const float wB = wTrunk * taper * 0.55;
                    [loop] for (int j = 0; j < kBranch; ++j) {
                        // Igual en la rama: corta cuando lo que queda (con raicillas y halo) no llega.
                        if (dot(n, bp) < cos(stepB * float(kBranch - j) + stepW * kTwig + 0.06)) break;
                        const int nj = 1000 + (int(side) * 14 + i) * 8 + j;
                        bd = RootTurn(bp, bd, (RootRand(sysKey, nj, 0) - 0.5) * 0.90);
                        const float3 bp2 = normalize(bp + bd * stepB);
                        bd = normalize(bd - bp2 * dot(bd, bp2));
                        const float tb = 1.0 - float(j) / float(kBranch + 2);
                        RootSegment(q, bp, bp2, wB * tb, 0.75 * tint, false, texel, acc);
                        // Raicilla desde la rama.
                        if (RootRand(sysKey, nj, 1) < 0.75 && dot(n, bp2) > reachW) {
                            const float sideW = RootRand(sysKey, nj, 2) < 0.5 ? -1.0 : 1.0;
                            float3 wd = RootTurn(bp2, bd, sideW * lerp(0.55, 1.20, RootRand(sysKey, nj, 3)));
                            float3 wp = bp2;
                            [loop] for (int k = 0; k < kTwig; ++k) {
                                wd = RootTurn(wp, wd, (RootRand(sysKey, nj, 4 + k) - 0.5) * 1.0);
                                const float3 wp2 = normalize(wp + wd * stepW);
                                wd = normalize(wd - wp2 * dot(wd, wp2));
                                RootSegment(q, wp, wp2, wB * tb * 0.5 * (1.0 - float(k) * 0.25), 0.55 * tint, false, texel, acc);
                                wp = wp2;
                            }
                        }
                        bp = bp2;
                    }
                }
                p = p2;
            }
        }
    }
}

// --- Rejilla de las raices (RootGrid.h) ---
// De cerca, recorrer los arboles enteros en cada pixel era casi todo el coste del planeta. PSRootSegments pinta
// cada tramo una vez (con las mismas cuentas que EuropaRoots, asi que salen los mismos), SdlGpuBackend los
// reparte en las celdas de un cubo sobre la esfera, y cada pixel solo mira la lista de su celda.
static float gUseRootGrid = 0.0;   // 1 = este pixel lee la rejilla (PSSphere lo decide)
// Huecos de tramo: por sistema, dos lados; por lado, 14 nudos de tronco; por nudo, su tramo de tronco y 8 de
// rama con 3 de raicilla cada uno (33). Van en una textura de kRootSlotWidth de ancho.
static const uint kRootSlotsPerNode = 33;
static const uint kRootSlotsPerSide = 14 * kRootSlotsPerNode;
static const uint kRootSlotWidth = 512;
// El pixel mas grande con el que se lee la rejilla: con mas, el ensanche de RootSegment pasaria del margen
// con que se repartieron los tramos (RootReach en RootGrid.cpp, con el mismo valor).
static const float kRootGridMaxTexel = 0.0016;

// La celda de una direccion: igual que RootCellOf en RootGrid.cpp.
uint RootCellOf(float3 n, uint cells) {
    const float3 m = abs(n);
    uint face;
    float u, v;
    if (m.x >= m.y && m.x >= m.z) { face = n.x > 0.0 ? 0u : 1u; u = n.y / m.x; v = n.z / m.x; }
    else if (m.y >= m.z) { face = n.y > 0.0 ? 2u : 3u; u = n.x / m.y; v = n.z / m.y; }
    else { face = n.z > 0.0 ? 4u : 5u; u = n.x / m.z; v = n.y / m.z; }
    const float fc = float(cells);
    const uint i = uint(clamp(floor((atan(u) * 1.2732395 + 1.0) * 0.5 * fc), 0.0, fc - 1.0));
    const uint j = uint(clamp(floor((atan(v) * 1.2732395 + 1.0) * 0.5 * fc), 0.0, fc - 1.0));
    return (face * cells + j) * cells + i;
}

void EuropaRootsGrid(float3 n, float3 q, float texel, float tint, inout RootAcc acc) {
    const uint cells = gRootGrid.Load(0);
    const uint startWord = gRootGrid.Load(4), indexWord = gRootGrid.Load(8), segmentWord = gRootGrid.Load(12);
    const uint cell = RootCellOf(n, cells);
    const uint2 span = gRootGrid.Load2((startWord + cell) * 4);
    [loop] for (uint k = span.x; k < span.y; ++k) {
        const uint s = gRootGrid.Load((indexWord + k) * 4);
        const uint at = (segmentWord + s * 8) * 4;
        const float4 a = asfloat(gRootGrid.Load4(at));
        const float4 b = asfloat(gRootGrid.Load4(at + 16));
        RootSegment(q, a.xyz, b.xyz, a.w, abs(b.w) * tint, b.w > 0.0, texel, acc);
    }
}

// El tramo del hueco slot (a.xyz, ancho; b.xyz, fuerza: positiva = tronco). Ancho 0 = ese tramo no existe
// (la rama o la raicilla no nacio). Repite el paseo de EuropaRoots hasta el, sin saltarse nada.
void RootSlot(float seed, uint slot, out float4 a, out float4 b) {
    a = float4(0, 0, 0, 0);
    b = float4(0, 0, 0, 0);
    // (El azar sale de RootRand, con claves enteras: ya no hace falta desplazar por la semilla aqui.)
    const int kSystems = 84, kTrunk = 14, kBranch = 8;
    const float stepT = 0.075, stepB = 0.05, stepW = 0.035;
    const uint s = slot / (2 * kRootSlotsPerSide);
    if (s >= uint(kSystems)) return;
    uint rest = slot % (2 * kRootSlotsPerSide);
    const uint side = rest / kRootSlotsPerSide;
    rest %= kRootSlotsPerSide;
    const int node = int(rest / kRootSlotsPerNode);
    const uint sub = rest % kRootSlotsPerNode;
    const int sysKey = RootSystemKey(seed, int(s));
    const float3 c = normalize(float3(RootRand(sysKey, 0, 0), RootRand(sysKey, 0, 1), RootRand(sysKey, 0, 2)) * 2.0 - 1.0 + 1e-4);
    const float3 r = normalize(float3(RootRand(sysKey, 0, 3), RootRand(sysKey, 0, 4), RootRand(sysKey, 0, 5)) * 2.0 - 1.0 + 1e-4);
    const float3 d0 = normalize(r - c * dot(r, c) + 1e-5);
    const float wTrunk = lerp(0.0030, 0.0062, RootRand(sysKey, 0, 6));
    const float bend = (RootRand(sysKey, 0, 7) - 0.5) * 0.30;
    float3 p = c;
    float3 d = side == 0 ? d0 : -d0;
    const float bendS = side == 0 ? bend : -bend;
    [loop] for (int i = 0; i <= node; ++i) {
        const int ni = 100 + int(side) * 20 + i;
        d = RootTurn(p, d, bendS + (RootRand(sysKey, ni, 0) - 0.5) * 0.65);
        const float3 p2 = normalize(p + d * stepT);
        d = normalize(d - p2 * dot(d, p2));
        if (i < node) { p = p2; continue; }
        const float taper = 1.0 - float(i) / float(kTrunk + 2);
        if (sub == 0) { a = float4(p, wTrunk * taper); b = float4(p2, 0.95); return; }
        if (RootRand(sysKey, ni, 1) >= 0.85) return;
        const float sideB = RootRand(sysKey, ni, 2) < 0.5 ? -1.0 : 1.0;
        float3 bd = RootTurn(p2, d, sideB * lerp(0.45, 1.10, RootRand(sysKey, ni, 3)));
        float3 bp = p2;
        const float wB = wTrunk * taper * 0.55;
        const int branchSeg = int((sub - 1) / 4), twig = int((sub - 1) % 4);
        [loop] for (int j = 0; j <= branchSeg; ++j) {
            const int nj = 1000 + (int(side) * 14 + i) * 8 + j;
            bd = RootTurn(bp, bd, (RootRand(sysKey, nj, 0) - 0.5) * 0.90);
            const float3 bp2 = normalize(bp + bd * stepB);
            bd = normalize(bd - bp2 * dot(bd, bp2));
            if (j < branchSeg) { bp = bp2; continue; }
            const float tb = 1.0 - float(j) / float(kBranch + 2);
            if (twig == 0) { a = float4(bp, wB * tb); b = float4(bp2, -0.75); return; }
            if (RootRand(sysKey, nj, 1) >= 0.75) return;
            const float sideW = RootRand(sysKey, nj, 2) < 0.5 ? -1.0 : 1.0;
            float3 wd = RootTurn(bp2, bd, sideW * lerp(0.55, 1.20, RootRand(sysKey, nj, 3)));
            float3 wp = bp2;
            [loop] for (int k = 0; k < twig; ++k) {
                wd = RootTurn(wp, wd, (RootRand(sysKey, nj, 4 + k) - 0.5) * 1.0);
                const float3 wp2 = normalize(wp + wd * stepW);
                wd = normalize(wd - wp2 * dot(wd, wp2));
                if (k == twig - 1) { a = float4(wp, wB * tb * 0.5 * (1.0 - float(k) * 0.25)); b = float4(wp2, -0.55); return; }
                wp = wp2;
            }
        }
    }
}

// Altura de un mundo con agua: continentes deformados y, encima, cordilleras de crestas afiladas.
// rock = true devuelve solo el relieve (cordilleras, meseta y las octavas finas), sin la forma general
// del continente: esa pendiente suave, iluminada, pintaba vetas largas y remolinos por toda la tierra.
float TerrainHeight(float3 n, float seed, float detail, float sea, float relief, bool rock = false) {
    const float3 p = n * 3.0 + seed;
    const float warp = Fbm(p + 40.0, min(detail, 3.0));
    // Costas: la deformacion es suave, para que los continentes tengan golfos y penínsulas y no remolinos.
    const float continents = Fbm(p + warp * 0.5, detail, 0.5) - (sea - 0.5) * 0.6;
    // Las montanas no cubren todo: se alinean en cordilleras largas (donde chocan las placas) y entre
    // ellas queda llanura y meseta. Las crestas son afiladas arriba y se suavizan en las faldas.
    const float belts = smoothstep(0.06, 0.36, Fbm(p * 0.7 + 90.0, 3.0));
    const float ridges = 1.0 - abs(Fbm(p * 2.1 + 17.0 + warp * 0.15, max(detail - 1.0, 1.0), 0.5));
    const float uplift = pow(ridges, 3.0) * belts * smoothstep(0.0, 0.18, continents);
    const float plateau = Fbm(p * 1.3 + 250.0, 3.0) * 0.05 * smoothstep(0.0, 0.1, continents);
    if (rock) {
        // Octavas finas del continente (de 4 en adelante) como rugosidad, sin su pendiente de fondo.
        const float grain = Fbm(p * 6.0 + warp * 0.2, max(detail - 2.0, 1.0), 0.55) * 0.05;
        return uplift * 0.20 * relief + grain * smoothstep(0.0, 0.06, uplift);
    }
    return continents + uplift * 0.20 * relief + plateau;
}

// Densidad de las nubes: frentes estirados por el viento, ciclones que las enroscan (al reves en
// cada hemisferio) y, de cerca, cumulos hinchados en grano.
// x = densidad (0 a 1); y = altura de las cimas, sin recortar, para que dentro de una nube espesa
// tambien haya bultos que la luz pueda modelar.
static float gSmallShare = 0.0;   // cuanto de la densidad de la ultima consulta es nube pequena (plana, sin relieve)
static float gSmallClouds = 1.0;   // 0 en la sombra: las nubes pequeñas no proyectan una copia suelta sobre el suelo
static float gFrozenLand = 0.0;    // 1 = continentes helados (estilo 16): la tierra es un casquete de hielo, como la Antartida
static float gSeaWorld = 0.0;      // 1 = mundo oceanico (estilo 17): todo agua, sin tierra
float2 StarCells(float3 p, float time, int salt);   // mas abajo, con las estrellas; aqui la usa la banquisa de los continentes helados
float2 CloudField(float3 n, float seed, float detail, float cover) {
    // Dos o tres borrascas enroscan suavemente el cielo (al reves en cada hemisferio); el giro es amplio
    // y suave para que no queden rayas estiradas, solo brazos curvos como los de un ciclon de verdad.
    float3 q = n;
    [unroll] for (int k = 0; k < 4; ++k) {
        const int key = int(seed * 53.0) + k * 7;
        const float3 eye = normalize(float3(Hash(int3(key, 1, 0)) - 0.5, (Hash(int3(key, 2, 0)) - 0.5) * 1.1, Hash(int3(key, 3, 0)) - 0.5));
        const float d2 = dot(q - eye, q - eye);
        // Mas borrascas, mas anchas y mas enroscadas; el giro avanza con el tiempo, asi los brazos se mueven.
        const float twist = (2.6 + 0.35 * sin(uTime * 0.05 + float(k))) * exp(-d2 / 0.11) * (eye.y > 0.0 ? 1.0 : -1.0);
        const float c = cos(twist), s = sin(twist);
        q = q * c + cross(eye, q) * s + eye * dot(eye, q) * (1.0 - c);
    }
    // Isotropo: la misma escala en los tres ejes. El viento las arrastra (se mueven con sus sombras).
    const float3 p = q * 4.4 + seed * 2.0 + float3(uTime * 0.035, uTime * 0.006, 0);
    const float warp = Fbm(p * 0.6 + 13.0, min(detail, 4.0));
    // Sistemas meteorologicos: grandes masas que dejan claros entre ellas.
    const float base = Fbm(p + warp * 0.8, min(detail, 6.0), 0.58);
    // Cumulos: bultos medianos que se montan sobre la masa.
    const float billows = 1.0 - abs(Fbm(q * 13.0 + seed * 3.0 + warp * 0.5, min(detail, 6.0), 0.52));
    float puff = 0.0;
    if (detail > 4.0) puff = (1.0 - abs(Fbm(n * 38.0 + seed * 4.0 + warp, detail - 3.0, 0.5))) * saturate(detail - 4.0);
    // El borde es deshilachado: un ruido fino lo muerde, y por eso nunca es una curva lisa.
    const float ragged = Fbm(q * 52.0 + seed * 5.0, min(detail, 7.0), 0.55) * saturate(detail - 1.5) * 0.10;
    const float start = lerp(0.32, 0.0, cover);   // mucha cobertura: bancos grandes con claros entre ellos
    const float top = base + (billows - 0.6) * 0.20 + puff * 0.12 + ragged - 0.02;
    const float bank = smoothstep(start, start + 0.18, top);
    // Cirros: hilos finos en lo alto, estirados por el viento en una sola direccion, entre los bancos.
    const float stripes = 1.0 - abs(Fbm(q * float3(2.0, 13.0, 2.0) + seed * 3.0 + warp * 0.9 + float3(uTime * 0.06, 0, 0), min(detail, 5.0), 0.55));
    const float where = smoothstep(0.0, 0.40, Fbm(p * 0.5 + 70.0, 3.0) + cover * 0.5);
    // Los hilos aparecen a trozos y se rompen por los extremos: nunca una banda continua y recta.
    const float patchy = smoothstep(0.25, 0.70, Fbm(q * 7.0 + seed * 6.0 + warp, 3.0) + 0.35 * Fbm(q * 23.0 + seed, 3.0));
    const float cirrus = smoothstep(0.80, 0.97, stripes) * where * patchy * 0.75 * (1.0 - bank * 0.5);
    // Nubes pequenas repartidas por todo el cielo: cirrocumulos (granos finos y altos), altocumulos
    // (borreguitos redondos en bandas) y estratocumulos (rollos anchos con claros). Cada tipo sale a
    // manchas distintas, asi el cielo mezcla varias texturas en vez de una sola.
    float small = 0.0, smallTop = 0.0;
    if (detail > 2.0 && gSmallClouds > 0.0) {
        const float lod = min(detail, 7.0);
        const float zoneA = smoothstep(0.22, 0.55, Fbm(q * 3.0 + seed * 7.0 + 21.0, 3.0) + cover * 0.20);
        const float zoneB = smoothstep(0.20, 0.55, Fbm(q * 3.4 + seed * 5.0 + 47.0, 3.0) + cover * 0.20);
        const float zoneC = smoothstep(0.25, 0.58, Fbm(q * 2.6 + seed * 9.0 + 83.0, 3.0) + cover * 0.20);
        // Cirrocumulo: motas diminutas casi en rejilla.
        const float cc = smoothstep(0.14, 0.32, Fbm(q * 80.0 + seed * 2.0 + warp, min(lod, 3.0), 0.5));
        // Altocumulo: bultos redondos de tamano medio, separados por claros.
        const float ac = smoothstep(0.12, 0.30, Fbm(q * 48.0 + seed * 3.0 + warp * 0.7, min(lod, 3.0), 0.5));
        // Estratocumulo: celdas anchas y aplastadas en longitud.
        const float sc = smoothstep(0.10, 0.28, Fbm(q * float3(20.0, 30.0, 20.0) + seed * 4.0 + warp, min(lod, 3.0), 0.5));
        small = max(max(cc * zoneA * 0.80, ac * zoneB * 0.90), sc * zoneC * 0.95) * (1.0 - bank * 0.6);
        smallTop = cc * zoneA * 0.05 + ac * zoneB * 0.09 + sc * zoneC * 0.07;
    }
    const float dens = max(max(bank, cirrus), small);
    gSmallShare = small > 0.0 ? saturate((small - max(bank, cirrus) * 0.9) / max(small, 1e-3)) : 0.0;
    return float2(dens, top + puff * 0.10 + cirrus * 0.04);
}

float CloudDensity(float3 n, float seed, float detail, float cover) { return CloudField(n, seed, detail, cover).x; }

// eye: planeta ojo (variante 14), con x = borde del mar, y = borde del hielo y z = cuanto se retuercen, en d,
// el coseno del angulo al punto bajo la estrella; w = 1 si lo es. Sin estrella (la miniatura) no se aplica.
Surface Terrestrial(float3 n, float seed, float detail, float3 ocean, float3 land, float3 peak, float4 shape, float texel, float3 sunBody, float4 eye) {
    const float sea = shape.x, iceCap = shape.y, cover = shape.z, relief = shape.w;
    const float3 p = n * 3.0 + seed;
    const float warp = Fbm(p + 40.0, min(detail, 3.0));
    // El nivel del mar sale de la fraccion cubierta de agua.
    float height = TerrainHeight(n, seed, detail, sea, relief);
    // Planeta ojo: el mar bajo la estrella, donde el agua no se hiela; alrededor, un anillo de tierra.
    const bool eyeWorld = eye.w > 0.5 && dot(sunBody, sunBody) > 0.5;
    float eyeD = 1.0;
    if (eyeWorld) {
        eyeD = dot(n, sunBody) + eye.z * (Fbm(n * 2.4 + seed * 1.7 + 3100.0, 4.0) + 0.35 * Fbm(n * 9.0 + seed * 2.9 + 3150.0, 3.0));
        height += lerp(0.30, -0.40, smoothstep(eye.x - 0.10, eye.x + 0.10, eyeD));
    }
    // Mundo oceanico: no asoma tierra; lo que serian continentes queda como bajios poco hondos.
    if (gSeaWorld > 0.0) height = min(height * 0.7 - 0.04, -0.012);
    const float landMask = smoothstep(0.0, 0.012, height);
    // Relieve de las montanas (sin la forma del continente): la rugosidad fina solo aflora donde lo hay.
    const float rockH = TerrainHeight(n, seed, detail, sea, relief, true);
    const float rough = 0.06 + 0.94 * smoothstep(0.03, 0.14, rockH);

    // Mar: oscuro en lo hondo y turquesa sobre la plataforma de la costa.
    // El agua se aclara hacia la costa: azul hondo mar adentro y turquesa verdoso en la plataforma.
    const float shelf = smoothstep(-0.16, -0.005, height);
    float3 color = lerp(ocean * float3(0.16, 0.22, 0.34), ocean, smoothstep(-0.34, -0.06, height));
    color = lerp(color, ocean * 1.25 + float3(0.02, 0.13, 0.10), shelf * shelf * 0.75);
    // Mundo oceanico: el agua es mas clara mar adentro (un azul turquesa, como TOI-1452 b), con los bajios
    // aun mas claros y un velo de corrientes a gran escala.
    if (gSeaWorld > 0.0) {
        const float current = Fbm(n * 2.0 + seed * 1.7 + 3700.0 + warp * 0.6, min(detail, 5.0));
        color = lerp(ocean * 0.55, ocean, smoothstep(-0.45, -0.08, height + 0.08 * current));
        color = lerp(color, ocean * 1.15 + float3(0.06, 0.12, 0.08), shelf * shelf * 0.6);
    }

    // Tierra: la vegetacion se apaga hacia los polos y en las latitudes secas aparece el desierto.
    // Cada continente tiene su caracter: una region de gran escala inclina el clima, y la humedad
    // reparte selva, pradera, desierto y tundra segun la latitud (los desiertos suben a los subtropicos).
    const float latitude = abs(n.y);
    const float region = Fbm(p * 0.45 + 300.0, 3.0);
    const float wet = Fbm(p * 0.9 + 150.0 + region * 0.5, min(detail, 4.0));
    const float subtropic = exp(-pow((latitude - 0.45) / 0.18, 2.0));
    // Pendiente suave (0.9) y un moteado de escala media: los biomas se funden poco a poco y con
    // bordes salpicados, en vez de manchas con contorno nitido.
    const float aridity = saturate(0.5 - wet * 0.9 + subtropic * 0.50 + region * 0.20 + Fbm(p * 4.0 + 60.0, min(detail, 4.0)) * 0.12);
    const float cold = smoothstep(0.55, 0.85, latitude + warp * 0.08);
    const float patches = Fbm(n * 11.0 + seed * 1.3, min(detail, 5.0));
    // Paleta natural: bosque oscuro y apagado, pradera amarillenta, sabana, desierto de arena o rojizo
    // segun la region, y tundra gris pardo. Los colores del planeta (land y peak) los inclinan.
    const float redness = smoothstep(-0.05, 0.25, region);
    const float3 sandBase = lerp(peak, lerp(float3(0.80, 0.64, 0.44), float3(0.68, 0.36, 0.22), redness), 0.62);
    const float3 forest = land * float3(0.40, 0.60, 0.36) * (0.88 + patches * 0.16);
    const float3 grass = land * float3(1.00, 0.98, 0.60) * (0.92 + patches * 0.14);
    const float3 savanna = lerp(grass, sandBase, 0.55) * (0.95 + patches * 0.10);
    const float3 sand = sandBase * (0.93 + patches * 0.14);
    const float3 tundra = lerp(float3(0.40, 0.38, 0.32), peak, 0.3) * (0.93 + patches * 0.12);
    float3 ground = lerp(forest, grass, smoothstep(0.10, 0.50, aridity));
    ground = lerp(ground, savanna, smoothstep(0.30, 0.68, aridity));
    ground = lerp(ground, sand, smoothstep(0.50, 0.92, aridity));
    ground = lerp(ground, tundra, cold * 0.85);
    // Las llanuras bajas y humedas son mas oscuras y verdes; las tierras altas, mas secas y claras.
    ground *= 0.97 + 0.10 * saturate(height * 2.2 + 0.30);
    // Estructura a gran escala: cuencas oscuras, mesetas claras, y manchas de suelo de distinto tipo
    // (arcilla, ceniza, roca) que dan contraste al continente en vez de un color unico.
    const float macro = Fbm(p * 1.4 + 700.0, 4.0);
    // Suave y de muy poca amplitud: las manchas grandes de ruido se leen como nubes pintadas en el suelo.
    ground *= 0.88 + 0.24 * smoothstep(-0.30, 0.32, macro);
    const float soil = Fbm(p * 3.6 + 910.0, 4.0);
    ground = lerp(ground, ground * float3(1.12, 0.94, 0.82), smoothstep(0.15, 0.45, soil) * 0.28);   // suelos rojizos
    ground = lerp(ground, ground * float3(0.88, 0.92, 0.97), smoothstep(-0.10, -0.40, soil) * 0.22); // suelos oscuros y frescos
    // Variedad de color a gran y media escala, sin relieve: cada region tiene su propio tono (verde
    // oliva, ocre, rojizo, gris pardo) y dentro de ella hay zonas de vegetacion y suelo que se funden
    // despacio. Solo cambia el matiz (poco el brillo), asi no vuelve la textura de piedra ni de nube.
    const float hueA = Fbm(p * 1.1 + 1200.0, 3.0);
    const float hueB = Fbm(p * 2.6 + 1500.0 + hueA * 0.6, 4.0);
    const float hueC = Fbm(n * 13.0 + seed * 2.3 + 1800.0, min(detail, 4.0));
    ground = lerp(ground, ground * float3(0.82, 1.10, 0.80), smoothstep(0.00, 0.40, hueA) * 0.45 * (1.0 - smoothstep(0.58, 0.82, aridity)));    // verdor
    ground = lerp(ground, ground * float3(1.22, 1.00, 0.72), smoothstep(0.05, 0.45, hueB) * 0.50);                           // ocres
    ground = lerp(ground, ground * float3(1.10, 0.80, 0.70), smoothstep(0.15, 0.50, -hueB) * 0.40);                          // tierras rojizas
    ground = lerp(ground, ground * float3(0.86, 0.92, 1.02), smoothstep(0.10, 0.45, -hueA) * 0.30);                          // suelos fríos
    ground *= 0.94 + 0.12 * smoothstep(-0.25, 0.30, hueC);
    // Los desiertos tambien cambian de color por regiones: arena clara, anaranjada, parda y ceniza.
    const float dryAmt = smoothstep(0.45, 0.80, aridity);
    const float dryA = Fbm(p * 1.8 + 2100.0, 3.0);
    const float dryB = Fbm(p * 4.2 + 2500.0 + dryA * 0.5, 4.0);
    ground = lerp(ground, ground * float3(1.30, 1.12, 0.86), smoothstep(-0.05, 0.35, dryA) * 0.55 * dryAmt);   // arena clara
    ground = lerp(ground, ground * float3(1.18, 0.78, 0.56), smoothstep(0.05, 0.40, dryB) * 0.55 * dryAmt);    // anaranjado
    ground = lerp(ground, ground * float3(0.74, 0.70, 0.66), smoothstep(0.10, 0.45, -dryA) * 0.50 * dryAmt);   // ceniza parda
    ground = lerp(ground, ground * float3(0.66, 0.60, 0.52), smoothstep(0.15, 0.45, -dryB) * 0.35 * dryAmt);   // roca oscura
    // Textura fina: cada escala solo entra cuando cabe en pantalla (un pixel debe ser menor que la mitad
    // de su celda). Mancha el color del suelo como campos, bosques y cauces secos vistos desde arriba.
    const float fine1 = Noise(n * 60.0 + seed) * saturate(1.0 - texel * 60.0 * 9.0);
    const float fine2 = Noise(n * 220.0 + seed * 2.0) * saturate(1.0 - texel * 220.0 * 7.0);
    const float fine3 = Noise(n * 800.0 + seed * 3.0) * saturate(1.0 - texel * 800.0 * 6.0);
    // El bosque se ve moteado (copas de arboles, mas oscuro entre ellas); el desierto, con vetas de dunas.
    const float forestAmt = (1.0 - smoothstep(0.20, 0.50, aridity)) * (1.0 - cold);
    const float desertAmt = smoothstep(0.58, 0.82, aridity) * (1.0 - cold);
    // Sin senoide (daba surcos paralelos de rastrillo): manchas de arena sin direccion.
    const float dunes = 0.5 + 0.5 * Fbm(n * 38.0 + seed * 1.7, 3.0);
    const float mid = Noise(n * 24.0 + seed * 1.3) * saturate(1.0 - texel * 24.0 * 14.0);
    ground *= 1.0 + 0.10 * mid * rough;
    ground *= 1.0 + ((0.14 + 0.10 * forestAmt) * fine1 + (0.10 + 0.12 * forestAmt) * fine2 + 0.08 * fine3) * rough;
    ground *= 1.0 + desertAmt * (dunes - 0.5) * 0.16 * saturate(1.0 - texel * 38.0 * 8.0);
    // La costa tiene playa: una franja estrecha de arena clara donde la tierra toca el mar.
    const float beach = smoothstep(0.0, 0.003, height) * (1.0 - smoothstep(0.004, 0.016, height)) * (1.0 - cold);
    ground = lerp(ground, float3(0.82, 0.76, 0.60) * (0.9 + 0.1 * fine2), beach * 0.65);
    // Rios: hilos finos y sinuosos en las llanuras humedas, que desembocan en el mar.
    const float river = 1.0 - smoothstep(0.0, 0.018, abs(Fbm(p * 1.7 + 500.0 + warp * 0.3, 4.0, 0.5)));
    const float riverMask = river * (1.0 - smoothstep(0.30, 0.60, aridity)) * (1.0 - smoothstep(0.10, 0.30, height));
    ground = lerp(ground, ocean * 1.1, riverMask * 0.8);
    color = lerp(color, ground, landMask);
    // Roca desnuda en las cordilleras y nieve solo por encima de la linea de nieves, que baja hacia los polos.
    // La altura para roca y nieve es la de las montanas, no la del continente: si no, todo el interior
    // de un continente grande se vuelve roca oscura, con el contorno de las curvas de nivel.
    const float h = rockH * 2.6 / max(relief, 0.3) + max(height, 0.0) * 0.08;
    // La roca tiene estratos: bandas de color que siguen la altura.
    // Sin vetas onduladas: el relieve ya da la forma de la roca; aqui solo un tono liso y mate.
    const float3 stone = lerp(float3(0.36, 0.33, 0.30), peak * 0.85, 0.4) * (0.92 + patches * 0.12);
    color = lerp(color, stone, smoothstep(0.19, 0.32, h) * landMask);
    // La nieve solo cubre las cumbres altas y las latitudes frias, y por parches (no una capa continua).
    const float snowline = lerp(0.46, 0.22, smoothstep(0.2, 0.9, latitude));
    const float snowBreak = Fbm(n * 21.0 + seed * 2.0, min(detail, 5.0)) * 0.10;
    const float snowAmt = smoothstep(snowline, snowline + 0.10, h + patches * 0.04 + snowBreak) * landMask;
    // La nieve es lisa y blanda: se le suma un grano muy fino en vez de las vetas del relieve.
    color = lerp(color, float3(0.92, 0.94, 0.97) * (1.0 + 0.05 * fine1 + 0.04 * fine2), snowAmt);
    // Hielo: blanco azulado, con grietas mas azules; el borde es irregular y se deshace en banquisa.
    const float2 icy = TerranIce(n, seed, detail, iceCap);
    float ice = icy.x;
    // La cara de noche del planeta ojo, helada, con el borde roto en banquisa.
    if (eyeWorld) ice = max(ice, smoothstep(eye.y + 0.06, eye.y - 0.06, eyeD) * (0.85 + 0.15 * smoothstep(-0.2, 0.3, Fbm(n * 20.0 + seed * 3.0, 3.0))));
    const float3 iceColor = lerp(float3(0.92, 0.95, 0.98), float3(0.58, 0.78, 0.92), saturate(icy.y * 0.85 + 0.10 * (fine1 * 0.5 + 0.5))) * (0.94 + 0.06 * fine1);
    color = lerp(color, iceColor, ice);
    // Continentes helados, como la Antartida: la tierra queda bajo un casquete blanco y liso, mas gris azulado
    // hacia la costa, con alguna cordillera oscura asomando (nunataks); el hielo se derrama sobre el mar en
    // plataformas planas y, alrededor, el mar lleva una franja de banquisa rota que se deshace mar adentro.
    if (gFrozenLand > 0.0) {
        const float inland = smoothstep(0.0, 0.10, height);
        const float dome = Fbm(n * 5.0 + seed * 1.9 + 3300.0, min(detail, 5.0));
        float3 sheet = lerp(float3(0.86, 0.90, 0.94), float3(0.98, 0.985, 1.0), inland * (0.75 + 0.25 * smoothstep(-0.3, 0.3, dome)));
        // Mas de 1: la nieve compacta devuelve casi toda la luz y tiene que verse tan blanca como las nubes (el
        // suelo terrestre se ilumina con Oren-Nayar, que lo apaga un cuarto).
        sheet *= 1.40 * (0.97 + 0.03 * fine1 + 0.02 * fine2);
        // Glaciares: lenguas algo mas grises que bajan a la costa.
        const float glacier = (1.0 - smoothstep(0.0, 0.03, abs(Fbm(p * 2.4 + 3400.0 + warp * 0.4, 4.0, 0.5)))) * (1.0 - inland);
        sheet = lerp(sheet, float3(0.86, 0.92, 1.0), glacier * 0.3);
        const float nunatak = smoothstep(0.30, 0.40, h) * (1.0 - inland * 0.7);
        sheet = lerp(sheet, stone * 0.8, nunatak * 0.75);
        // Plataformas de hielo: lo poco hondo junto a la costa, plano, con un borde de acantilado.
        const float shelfIce = smoothstep(-0.07, -0.05, height + 0.03 * Fbm(n * 9.0 + seed + 3500.0, 3.0)) * (1.0 - landMask);
        const float3 shelfCol = float3(0.92, 0.96, 1.0) * 1.25 * (0.96 + 0.04 * fine1);
        // Banquisa: placas sueltas en una franja alrededor de la costa, mas ancha hacia los polos.
        const float2 floes = StarCells(n * 26.0 + warp * 1.5 + seed * 4.0, 0.0, 41);
        // Junto a la costa el hielo esta cerrado (sin grietas); mar adentro se abre en placas sueltas.
        const float fringe = smoothstep(-0.20 + latitude * 0.08, -0.07, height + 0.08 * Fbm(n * 4.0 + seed * 2.7 + 3600.0, 4.0)) * (1.0 - landMask);
        const float floeIn = lerp(smoothstep(0.02, 0.08, floes.y - floes.x), 1.0, smoothstep(0.6, 0.95, fringe));
        const float pack = fringe * floeIn * smoothstep(0.15, 0.55, fringe + 0.25 * Noise(n * 12.0 + seed));
        const float3 packCol = lerp(float3(0.70, 0.80, 0.90), float3(1.0, 1.04, 1.08), fringe);
        color = lerp(color, packCol, pack * 0.9);
        color = lerp(color, shelfCol, shelfIce);
        color = lerp(color, sheet, landMask);
        ice = max(ice, max(landMask * (1.0 - nunatak * 0.6), max(shelfIce, pack * 0.9)));
    }

    // Grano fino del terreno: solo aparece de cerca, cuando las capas altas caben en pantalla.
    if (detail > 8.0) color *= 1.0 + 0.12 * rough * saturate((detail - 9.0) / 1.5) * Fbm(n * 48.0 + seed, detail - 4.0, 0.72);

    Surface s = MakeSurface(color);
    // Relieve de la tierra firme: la pendiente sale de la altura en dos puntos vecinos.
    if (landMask > 0.0) {
        float3 t1, t2;
        Tangents(n, t1, t2);
        const float e = clamp(texel, 2e-4, 0.01);
        const float lod = max(detail - 1.0, 1.0);
        const float h1 = TerrainHeight(normalize(n + t1 * e), seed, lod, sea, relief, true);
        const float h2 = TerrainHeight(normalize(n + t2 * e), seed, lod, sea, relief, true);
        const float h0 = TerrainHeight(n, seed, lod, sea, relief, true);
        s.slope = (t1 * (h1 - h0) + t2 * (h2 - h0)) / e * 0.085 * relief * landMask * (1.0 - max(ice, snowAmt) * 0.85);
        // Micro relieve: rugosidad de roca, matorral y arbolado que rompe el aspecto de plastico liso.
        // Cada escala solo entra cuando un pixel es menor que media celda.
        const float em = clamp(texel * 1.5, 4e-4, 0.004);
        const float fadeA = saturate(1.0 - texel * 130.0 * 7.0) * rough, fadeB = saturate(1.0 - texel * 460.0 * 6.0) * rough;
        if (fadeA > 0.0) {
            const float3 mq = n * 130.0 + seed * 1.7;
            const float m0 = Noise(mq) * fadeA + Noise(n * 460.0 + seed) * 0.55 * fadeB;
            const float m1 = Noise(mq + t1 * em * 130.0) * fadeA + Noise(n * 460.0 + seed + t1 * em * 460.0) * 0.55 * fadeB;
            const float m2 = Noise(mq + t2 * em * 130.0) * fadeA + Noise(n * 460.0 + seed + t2 * em * 460.0) * 0.55 * fadeB;
            s.slope += (t1 * (m1 - m0) + t2 * (m2 - m0)) / em * 0.0012 * landMask * (1.0 - max(ice, snowAmt) * 0.8);
        }
    }
    s.gloss = (1.0 - landMask) * (1.0 - ice);
    // Desde el espacio el mar no se ve rugoso: es un cristal liso que refleja cielo, sol y nubes.

    // Las nubes ya no van pintadas en el suelo: son una capa aparte, mas alta (ver CloudLayer). Aqui solo
    // queda su sombra, que cae donde el rayo del sol cruza esa capa: mas lejos cuanto mas rasante el sol.
    if (cover > 0.0 && dot(sunBody, sunBody) > 0.5) {
        const float reach = kCloudHeight / max(dot(sunBody, n), 0.12);
        gSmallClouds = 0.0;
        const float shadow = CloudDensity(normalize(n + sunBody * reach), seed, min(detail, 6.0), cover);
        gSmallClouds = 1.0;
        s.albedo *= 1.0 - lerp(0.88, 0.45, gFrozenLand) * shadow;   // sobre el hielo, la luz que rebota aclara la sombra
        s.gloss *= 1.0 - shadow;
    }
    return s;
}

float3 RotateByQuat(float4 q, float3 v);

// Capa de nubes sobre un mundo con aire. n es el punto de la capa (no el del suelo): asi la nube se
// desplaza respecto al terreno al cambiar el punto de vista, y su sombra cae aparte. Devuelve el color
// ya iluminado y, en alfa, cuanto tapa. En el lado de noche solo la luz del aire las deja ver.
// Donde cae n en la textura de nubes (gnomonica en uCloudCenter); false si fuera. texelAngle: lo que mide un
// texel en la esfera.
bool CloudTileUv(float3 n, out float3 uvw, out float texelAngle) {
    uvw = float3(0, 0, 0);
    texelAngle = 1.0;
    const float h = uCloudCenter.w;
    const float cz = dot(n, uCloudCenter.xyz);
    if (cz < 0.05) return false;
    const float2 xy = float2(dot(n, uCloudT1.xyz), dot(n, uCloudT2.xyz)) / cz;
    if (abs(xy.x) > h || abs(xy.y) > h) return false;
    uvw = float3(xy / h * 0.5 + 0.5, uCloudT1.w);
    texelAngle = 2.0 * h / uCloudT2.w * cz * cz;
    return true;
}

float4 CloudTileRead(float3 uvw) { return gCloudTile.SampleLevel(gCloudTileSampler, uvw, 0.0); }

float4 CloudLayer(float3 n, float3 shellNormal, float3 viewDir, float3 sunView, float3 sunBody, float4 viewToBody, float3 sunTint, float3 sunPass, float3 ambient, float seed, float detail, float cover, float texel) {
    // De cerca, la textura de nubes de la baldosa; si no, el ruido en vivo.
    float3 uvw;
    float tileTexel;
    const bool tiled = gCloudTileOn > 0.5 && CloudTileUv(n, uvw, tileTexel);
    float2 field;
    float flat;   // 1 = nube pequena: tono plano, sin sombreado 3D
    if (tiled) {
        const float4 c = CloudTileRead(uvw);
        field = c.xy;
        flat = c.z;
    } else {
        field = CloudField(n, seed, detail, cover);
        flat = gSmallShare;
    }
    if (field.x <= 0.002) return float4(0, 0, 0, 0);
    float3 t1, t2;
    Tangents(n, t1, t2);
    // Relieve de la nube: la altura de las cimas da los bultos y la densidad, el escalon del borde. Leido de
    // la textura, el paso no baja de texel y medio (con menos, la pendiente saldria a escalones).
    float e = clamp(texel * 2.0, 6e-4, 0.01);
    if (tiled) e = max(e, 1.5 * tileTexel);
    const float lod = min(detail, 7.0);
    float3 uvw1, uvw2;
    float ta1, ta2;
    const float3 n1 = normalize(n + t1 * e), n2 = normalize(n + t2 * e);
    const float2 f1 = tiled && CloudTileUv(n1, uvw1, ta1) ? CloudTileRead(uvw1).xy : CloudField(n1, seed, lod, cover);
    const float2 f2 = tiled && CloudTileUv(n2, uvw2, ta2) ? CloudTileRead(uvw2).xy : CloudField(n2, seed, lod, cover);
    const float3 tops = (t1 * (f1.y - field.y) + t2 * (f2.y - field.y)) / e * 0.0065 + (t1 * (f1.x - field.x) + t2 * (f2.x - field.x)) / e * 0.0038;
    const float4 bodyToView = float4(-viewToBody.xyz, viewToBody.w);
    const float3 tangent = (tops - n * dot(tops, n)) * (1.0 - flat);
    const float3 shade = normalize(shellNormal - RotateByQuat(bodyToView, tangent));
    const bool lit = dot(sunView, sunView) > 0.5;
    const float facing = lit ? dot(shellNormal, sunView) : 1.0;
    // La luz atraviesa lo fino: una nube delgada es traslucida y clara por detras; una gruesa tiene la
    // base en sombra y la cima iluminada.
    const float thick = saturate(field.x * 1.1);
    const float direct = lit ? lerp(saturate((dot(shade, sunView) + 0.12) / 1.12), saturate((facing + 0.12) / 1.12), flat) : 1.0;
    const float scatter = lerp(0.55, 0.0, thick) * saturate(facing + 0.25);
    const float forward = lit ? pow(saturate(dot(viewDir, sunView)), 6.0) * 0.30 * (1.0 - thick * 0.5) : 0.0;   // borde plateado a contraluz
    const float3 tone = lerp(float3(0.90, 0.92, 0.95), float3(1.0, 1.0, 1.0), thick);
    const float3 shadowSide = float3(0.50, 0.55, 0.66);   // la base y la cara sin sol se ven azul grisaceas
    // Hacia el foco de luz la nube sube a su brillo maximo; lejos de el, el relieve (direct) marca
    // mas la cara en sombra, asi se leen mejor los volumenes.
    const float toSun = lit ? smoothstep(0.1, 0.95, facing) : 0.0;
    const float relief = lerp(saturate(direct), 1.0, flat);
    const float shaped = lerp(relief * relief * (3.0 - 2.0 * relief), 1.0, toSun * 0.55);
    const float3 light = sunTint * sunPass * (direct + scatter + forward) * (1.0 + 0.30 * toSun);
    const float3 color = tone * (ambient + lerp(shadowSide, float3(1, 1, 1), shaped) * light * 0.95);
    return float4(color, saturate(pow(field.x, 1.15) * 0.97));
}

// Flujo laminar (0 a 1, param1 de la variante en un gaseoso): como en Saturno, las bandas corren lisas y
// paralelas, con pocos remolinos, casi sin tormentas ni rizos en los bordes.
static float gLaminar = 0.0;

float3 GasGiant(float3 n, float seed, float detail, float3 a, float3 b, float3 c, float4 shape) {
    const float calm = 1.0 - 0.95 * gLaminar;   // lo que queda de remolinos y tormentas
    const int key = int(seed * 97.0);
    // Toda la atmosfera (franjas, marmoleado, tormentas y remolinos) deriva con UNA sola velocidad: se
    // trabaja en un marco que gira con ella. Antes cada tormenta tenia su propia deriva y el marmoleado
    // ninguna, asi que los ojos resbalaban sobre unas franjas que no se enroscaban con ellos. La vida
    // interna viene de que el giro de cada vortice respira un poco, sin desplazarse respecto del flujo.
    const float longitude = atan2(n.z, n.x) - uTime * 0.002;
    const int stormCount = 14;

    // Datos de cada tormenta, calculados una vez y reutilizados al pintar (antes se repetian los Hash).
    float2 stormOff[14];
    float stormSgn[14];

    // Primero, el giro de cada tormenta: alrededor de su centro el flujo gira un angulo que decae con la
    // distancia, y todo el resto del dibujo se muestrea con las coordenadas ya desplazadas. Asi las bandas
    // y los filamentos se enroscan y se pliegan alrededor de ellas, como en un fluido real.
    float dLon = 0.0, dLat = 0.0, stormInfl = 0.0;
    [unroll] for (int j = 0; j < stormCount; ++j) {
        const float szj = lerp(0.30, 0.95, (Hash(int3(key, 41 + j, 5)) + Hash(int3(key, 43 + j, 5)) + Hash(int3(key, 47 + j, 5))) * (1.0 / 3.0));
        const float latj = (Hash(int3(key, 11 + j, 3)) - 0.5) * 1.9;
        float dlj = longitude - Hash(int3(key, 21 + j, 7)) * 6.2831853;
        dlj = dlj - 6.2831853 * floor((dlj + 3.1415927) / 6.2831853);
        const float2 oj = float2(dlj / (0.30 * szj), (n.y - latj) / (0.15 * szj));
        const float d2j = dot(oj, oj);
        const float sgnj = Hash(int3(key, 61 + j, 5)) > 0.5 ? 1.0 : -1.0;
        stormSgn[j] = sgnj;
        // Tormentas fuertes: el espiral queda confinado dentro de una elipse de borde nitido (fuera de ella
        // el flujo es laminar y la rodea); las demas conservan el giro suave de siempre.
        const float rj = sqrt(d2j);
        const float inEll = 1.0 - smoothstep(1.05, 1.55, rj);
        const float breathe = 1.0 + 0.10 * sin(uTime * 0.04 + float(j) * 1.7);
        const float th = sgnj * breathe * (j < 4 ? 3.6 * inEll : 2.3 * exp(-d2j * 0.65)) * calm;
        const float cr = cos(th), sr = sin(th);
        const float2 o2 = float2(cr * oj.x - sr * oj.y, sr * oj.x + cr * oj.y);
        stormOff[j] = o2;   // los anillos se dibujan con el mismo giro que enrosca las franjas
        dLon += (o2.x - oj.x) * 0.30 * szj;
        dLat += (o2.y - oj.y) * 0.15 * szj;
        // Las lineas laminares se abomban justo fuera de la elipse y la rodean, como una corriente que
        // rodea un obstaculo (se muestrea mas cerca del centro).
        if (j < 4) { dLat -= (n.y - latj) * 0.75 * smoothstep(0.7, 1.4, rj) * (1.0 - smoothstep(1.8, 3.2, rj)) * calm; }
        stormInfl = max(stormInfl, exp(-d2j * 0.40) * calm);
    }
    // Remolinos completos: vortices circulares (no ovalados) de todos los tamanos, de muy pequenos a
    // grandes, que enroscan las franjas en espirales de varias vueltas.
    const float cosLat = max(sqrt(saturate(1.0 - n.y * n.y)), 0.25);
    [unroll] for (int v = 0; v < 9; ++v) {
        // Los 4 primeros remolinos estan centrados en las tormentas fuertes (las 4 primeras), con su
        // mismo centro y deriva, para que el espiral rodee el ojo; el resto va suelto.
        const bool onStorm = v < 4;
        const float szv = lerp(0.30, 0.95, (Hash(int3(key, 41 + v, 5)) + Hash(int3(key, 43 + v, 5)) + Hash(int3(key, 47 + v, 5))) * (1.0 / 3.0));
        const float rv = onStorm ? clamp(0.12 * szv, 0.06, 0.20) : lerp(0.03, 0.17, pow(Hash(int3(key, 101 + v, 9)), 2.0));
        const float latv = onStorm ? (Hash(int3(key, 11 + v, 3)) - 0.5) * 1.9 : (Hash(int3(key, 111 + v, 9)) - 0.5) * 1.7;
        float dlv = longitude - (onStorm ? Hash(int3(key, 21 + v, 7)) : Hash(int3(key, 121 + v, 9))) * 6.2831853;
        dlv = dlv - 6.2831853 * floor((dlv + 3.1415927) / 6.2831853);
        const float2 ov = float2(dlv * cosLat, (n.y - latv) / cosLat) / rv;
        const float d2v = dot(ov, ov);
        if (d2v < 9.0) {
            const float thv = (onStorm ? (Hash(int3(key, 61 + v, 5)) > 0.5 ? 1.0 : -1.0) : (Hash(int3(key, 131 + v, 9)) > 0.5 ? 1.0 : -1.0)) * lerp(4.0, 7.0, Hash(int3(key, 141 + v, 9))) * exp(-d2v * 1.3)
                              * (1.0 + 0.10 * sin(uTime * 0.04 + float(v) * 1.7)) * calm;
            const float cv = cos(thv), sv = sin(thv);
            const float2 ov2 = float2(cv * ov.x - sv * ov.y, sv * ov.x + cv * ov.y);
            dLon += (ov2.x - ov.x) * rv / cosLat;
            dLat += (ov2.y - ov.y) * rv * cosLat;
            stormInfl = max(stormInfl, exp(-d2v * 0.60) * calm);
        }
    }
    // Ondulaciones serpenteantes: en las zonas de cizalladura (donde el viento cambia de sentido entre dos
    // bandas) el borde se riza en olas y festones, como las cuerdas de nubes de Jupiter.
    const float shearZone = pow(saturate(1.0 - abs(sin(n.y * 15.0 * shape.w + seed))), 3.0) * (1.0 - 0.85 * gLaminar);
    const float3 rp = float3(cos(longitude) * 6.0, n.y * 22.0, sin(longitude) * 6.0);
    const float ripA = Fbm(rp + seed * 3.7, 4.0);
    const float ripB = Fbm(rp * 1.9 + 41.0 + seed, 3.0);
    const float wave = sin(longitude * 22.0 + 7.0 * ripA + seed);
    dLat += shearZone * (0.040 * wave + 0.075 * ripB);
    dLon += shearZone * 0.16 * ripA;
    const float lonS = longitude + dLon;
    const float latS = n.y + dLat;
    const float3 q = float3(cos(lonS), latS, sin(lonS));

    // Los vientos corren a lo largo de los paralelos: chorros que cambian de sentido de una banda a la
    // siguiente. El desfase en longitud es pequeno (antes 0.6 rad cizallaba el ruido en diagonal); el
    // estiramiento fuerte en longitud hace que las vetas queden paralelas al ecuador, como en Jupiter.
    const float shear = sin(latS * 15.0 * shape.w + seed) * 0.12;
    const float cs = cos(shear), sn = sin(shear);
    const float3 flow = float3(q.x * cs - q.z * sn, q.y, q.x * sn + q.z * cs);
    const float eddies = Fbm(flow * float3(1.6, 17.0, 1.6) + seed * 1.7, detail, 0.58);
    const float turbulence = Fbm(flow * float3(2.0, 12.0, 2.0) + seed + eddies * 0.8, detail);

    const float latitude = latS + turbulence * (0.045 + 0.10 * shape.z) * (1.0 - 0.85 * gLaminar);
    // Bandas de anchura desigual: la fase del seno avanza con un ruido de la latitud.
    const float uneven = Fbm(float3(latitude * 6.0 * shape.w, seed, 3.0), 3.0) * 2.2;
    const float bands = 0.5 + 0.5 * sin(latitude * 15.0 * shape.w + seed + uneven);
    const float fine = 0.5 + 0.5 * sin(latitude * 41.0 * shape.w + seed * 3.0 + uneven * 2.0);
    float3 color = lerp(a, b, smoothstep(0.15, 0.85, bands));
    color = lerp(color, c, smoothstep(0.55, 0.95, fine) * 0.45);
    // Estrias finas dentro de cada banda.
    const float striae = 0.5 + 0.5 * sin(latitude * 113.0 * shape.w + seed * 5.0 + uneven * 3.0);
    color *= 0.93 + 0.12 * striae;
    const float edgeOfBand = 1.0 - abs(bands * 2.0 - 1.0);
    color *= 1.0 + eddies * (0.40 + 0.85 * edgeOfBand) * (1.0 - 0.8 * gLaminar);

    // Marmoleado de fluido: el campo se pliega sobre si mismo dos veces (deformacion de dominio), mas
    // fuerte donde el viento cambia (borde de banda) y alrededor de las tormentas. Con una rampa de
    // colores (pardo oscuro, ocre, crema, blanco, gris azulado) y pliegues finos oscuros marcando las capas.
    const float3 mq = flow * float3(1.8, 8.0, 1.8) + seed * 2.3;
    // Lejos de las tormentas los pliegues se aplastan en vertical: el fluido se desliza en capas y solo
    // junto a los vortices se arremolina de verdad.
    const float3 lamin = float3(1.0, lerp(lerp(0.30, 0.08, gLaminar), 1.0, stormInfl), 1.0);
    const float amp = 0.45 + 1.5 * edgeOfBand + 1.3 * stormInfl;
    const float3 w1 = float3(Fbm(mq + float3(3.1, 1.7, 9.2), 3.0), Fbm(mq + float3(8.3, 2.8, 4.1), 3.0), Fbm(mq + float3(1.9, 7.4, 6.6), 3.0));
    const float3 mq2 = mq + amp * w1 * lamin * 0.9;
    const float3 w2 = float3(Fbm(mq2 * 1.7 + float3(5.2, 1.3, 2.7), 3.0), Fbm(mq2 * 1.7 + float3(9.1, 4.7, 3.3), 3.0), Fbm(mq2 * 1.7 + float3(2.4, 8.8, 7.1), 3.0));
    const float m = Fbm(mq2 * 1.3 + amp * w2 * lamin * 0.8 + 11.0, min(detail, 5.0));
    const float u = saturate(m * 1.1 + 0.5);
    const float coolZone = smoothstep(-0.10, 0.35, Fbm(float3(latS * 2.5, seed, 1.0), 2.0));
    const float3 whiteEnd = lerp(float3(0.97, 0.95, 0.91), float3(0.62, 0.70, 0.84), coolZone * 0.65);
    float3 ramp = lerp(a * 0.45, lerp(a, b, 0.4) * 1.1, smoothstep(0.12, 0.38, u));
    ramp = lerp(ramp, lerp(b, float3(0.95, 0.88, 0.74), 0.5), smoothstep(0.38, 0.62, u));
    ramp = lerp(ramp, whiteEnd, smoothstep(0.64, 0.90, u));
    const float fold = pow(saturate(1.0 - abs(sin(u * 17.0))), 22.0);
    ramp *= 1.0 - 0.30 * fold * smoothstep(0.3, 1.2, amp);
    const float weight = saturate(0.30 + 0.80 * edgeOfBand + 0.90 * stormInfl) * (1.0 - 0.85 * gLaminar);
    color = lerp(color, ramp, weight * 0.92);

    // Tormentas: anticiclones ovalados con un collar claro y anillos concentricos plegados dentro (el
    // giro de arriba ya ha enroscado todo lo de alrededor).
    float3 stormCol = float3(1, 1, 1);
    float stormCover = 0.0;
    float stormTone = 0.5;
    float3 eyeCol = float3(0.5, 0.5, 0.5);
    float eyeCover = 0.0;
    [unroll] for (int k = 0; k < stormCount; ++k) {
        // o ya viene girado por el vortice: el espiral de dentro y el de fuera son el mismo campo.
        const float2 o = stormOff[k];
        const float r0 = sqrt(dot(o, o));
        if (r0 < 1.8) {
            const float sgn = stormSgn[k];
            const float edge = r0 * (1.0 + 0.06 * Noise(float3(o * 1.4, float(k))));
            // Solo unas pocas tormentas se distinguen con claridad; el resto se disuelve en el flujo.
            const float inside = (1.0 - smoothstep(0.30, 1.05, edge)) * (k < 4 ? 1.0 : 0.22);
            // Anillos concentricos retorcidos (como curvas de nivel) y grano de filamentos.
            const float ang = atan2(o.y, o.x) + sgn * 0.8 * Noise(float3(o * 2.0, float(k) * 2.0));
            const float2 sp = float2(cos(ang), sin(ang)) * (0.5 + edge * 1.5);
            const float fil = Fbm(float3(sp * 4.0, float(k) * 3.1 + seed), 4.0) * 0.5 + 0.5;
            const float rings = 0.5 + 0.5 * sin(edge * 15.0 + 2.5 * fil + float(k));
            const float tone = saturate(0.15 + 0.55 * fil + 0.45 * rings);
            const bool dark = Hash(int3(key, 71 + k, 5)) > 0.55;
            // Los colores de las tormentas salen de la paleta del propio planeta (nada de naranja ajeno).
            const float3 pale = lerp(lerp(b, c, 0.5), float3(0.97, 0.95, 0.90), 0.55);
            const float3 deep = lerp(a, b, 0.35) * 1.05;
            const float3 inner = dark ? lerp(deep * 0.62, deep * 1.30, tone) : lerp(pale * 0.66, pale * 1.04, tone);
            if (inside > stormCover) { stormCol = inner; stormTone = tone; }
            stormCover = max(stormCover, inside);
            // Ojo de las tormentas grandes: elipse llena y solida, casi de un solo tono, con apenas unas
            // marcas suaves de lineas (las franjas de fuera llegan hasta su borde y lo rodean).
            if (k < 4) {
                const float core = 1.0 - smoothstep(0.66, 0.90, edge);
                if (core > eyeCover) {
                    const float3 flat = dark ? deep * 0.95 : pale * 0.90;
                    eyeCol = flat * (1.0 + 0.10 * (rings - 0.5) + 0.07 * (fil - 0.5));
                }
                eyeCover = max(eyeCover, core);
            }
        }
    }
    // La tormenta no se pinta encima: conserva las franjas del entorno (ya enroscadas por el giro) y solo
    // las tiñe y modula con los anillos, con un borde que se funde poco a poco.
    const float3 stormed = lerp(color, stormCol, 0.55) * (0.75 + 0.55 * stormTone);
    color = lerp(color, stormed, stormCover * 0.85 * calm);
    color = lerp(color, eyeCol, eyeCover * 0.93 * calm);    // El planeta, en conjunto, algo mas claro.
    color = lerp(color, float3(0.95, 0.92, 0.86), 0.08);
    return color * (0.92 + turbulence * 0.30);
}


// --- Anillos -------------------------------------------------------------------
// Anillos de un planeta (los elige ChooseRings, en PlanetColor.cpp): radio interior y exterior en radios
// del planeta, opacidad y estilo. Estan en el plano del ecuador (y = 0 en el espacio del cuerpo).
static const int kRingIcy = 0, kRingNarrow = 1, kRingDusty = 2;

// Densidad del anillo a r radios del centro, de 0 a 1. fw es lo que mide un pixel en radios: lo que
// no cabe en el se promedia, asi no hay parpadeo de lejos.
//  - Hielo, como Saturno: uno interior tenue, uno central denso, una division ancha y casi vacia y uno
//    exterior con un hueco fino, todo rayado por cientos de anillos finos.
//  - Estrechos, como Urano: de tres a nueve anillos finos y nitidos sobre un velo casi vacio.
//  - Polvo, como Jupiter: un anillo principal cerca del borde interior y un velo que se apaga hacia fuera.
float RingDensity(float r, float4 ring, float seed, float fw) {
    const float span = ring.y - ring.x;
    const float x = (r - ring.x) / span;
    if (x <= 0.0 || x >= 1.0 || span <= 0.0) return 0.0;
    const int key = int(seed * 97.0);
    const int style = int(ring.w + 0.5);
    const float fx = fw / span;   // un pixel, en fraccion de la corona
    float d;
    if (style == kRingNarrow) {
        d = 0.03;
        const int count = 3 + int(Hash(int3(key, 3, 311)) * 6.99);
        [loop] for (int k = 0; k < count; ++k) {
            const float at = (float(k) + 0.15 + 0.7 * Hash(int3(key, 20 + k, 313))) / float(count);
            const float width = lerp(0.008, 0.045, Hash(int3(key, 40 + k, 317)));
            const float sharp = 1.0 - smoothstep(width * 0.5, width * 0.5 + max(fx, 1e-4), abs(x - at));
            // Si el anillo es mas fino que un pixel, se ve su media: mas tenue, pero no desaparece.
            d = max(d, lerp(sharp * 0.85, width / max(fx, width) * 0.85, saturate(fx / width - 0.5)));
        }
    } else if (style == kRingDusty) {
        const float main = 1.0 - smoothstep(0.0, 0.22, abs(x - 0.10));
        d = 0.85 * main + 0.30 * (1.0 - x) * smoothstep(0.0, 0.05, x);
        d *= 1.0 + 0.25 * Noise(float3(x * 40.0, seed * 2.3, 5.0)) * saturate(1.0 - fx * 80.0);
    } else {
        const float split = 0.58 + 0.08 * Hash(int3(key, 9, 305));
        d = lerp(0.16, 0.95, smoothstep(0.16, 0.30, x));            // tenue y despues denso
        d = lerp(d, 0.55, smoothstep(split + 0.03, split + 0.06, x));     // el anillo exterior, menos denso
        // La division principal, ancha; el hueco fino del exterior se apaga cuando no cabe en un pixel.
        d *= lerp(0.05, 1.0, smoothstep(0.012, 0.026, abs(x - split - 0.015)));
        const float encke = lerp(0.12, 1.0, smoothstep(0.003, 0.007, abs(x - 0.93)));
        d *= lerp(encke, 1.0, saturate(fx / 0.006));
        // Anillos finos a dos escalas, con la semilla.
        const float f1 = saturate(1.0 - fx * 90.0 * 2.0), f2 = saturate(1.0 - fx * 380.0 * 2.0);
        d *= 1.0 + 0.40 * Noise(float3(x * 90.0, seed * 3.1, 7.0)) * f1 + 0.28 * Noise(float3(x * 380.0, seed * 1.7, 3.0)) * f2;
        // Y bandas mas anchas de mas y menos material, que se ven tambien a media distancia.
        d *= 1.0 + 0.30 * Noise(float3(x * 25.0, seed * 2.2, 19.0)) * saturate(1.0 - fx * 25.0);
    }
    // Bordes: nitidos, pero sin dientes de sierra.
    const float soft = max(fx, 0.002);
    d *= smoothstep(0.0, soft * 2.0, x) * (1.0 - smoothstep(1.0 - soft * 2.0, 1.0, x));
    return saturate(d);
}

// Color propio de las particulas: hielo de agua claro (con algo del tono del gigante), hollin oscuro en
// los estrechos y polvo pardo rojizo.
// x es la posicion en la corona (0 dentro, 1 fuera) y fx lo que mide un pixel en esa escala.
float3 RingAlbedo(int style, float density, float3 tone, bool gas, float x, float fx, float seed) {
    if (style == kRingNarrow) return float3(0.42, 0.41, 0.40) * (0.85 + 0.30 * density);
    if (style == kRingDusty) return float3(0.58, 0.44, 0.32);
    // Hielo casi limpio: crema, gris perla o algo rosado segun la semilla, con un poco del tono del gigante.
    const int key = int(seed * 97.0);
    float3 ice = lerp(float3(0.90, 0.85, 0.77), float3(0.84, 0.84, 0.86), Hash(int3(key, 13, 321)));
    ice = lerp(ice, float3(0.90, 0.80, 0.76), 0.5 * Hash(int3(key, 17, 323)));
    if (gas) ice = lerp(ice, tone, 0.18);
    // Cada zona con su tono: el anillo interior, fino, mas gris y oscuro; el central, el mas claro; el
    // exterior, algo mas apagado. Y un rayado de brillo propio, aunque el anillo sea opaco.
    const float split = 0.58 + 0.08 * Hash(int3(key, 9, 305));
    float zone = lerp(0.62, 1.12, smoothstep(0.14, 0.32, x));
    zone = lerp(zone, 0.92, smoothstep(split + 0.03, split + 0.06, x));
    const float3 grey = float3(0.78, 0.78, 0.80);
    ice = lerp(grey, ice, smoothstep(0.10, 0.30, x));
    // Tres escalas, de bandas anchas a finas; cada una se apaga cuando ya no cabe en unos pocos pixeles.
    const float s1 = saturate(1.0 - fx * 18.0), s2 = saturate(1.0 - fx * 45.0), s3 = saturate(1.0 - fx * 120.0);
    const float streaks = 1.0 + 0.18 * Noise(float3(x * 18.0, seed * 2.9, 11.0)) * s1 + 0.16 * Noise(float3(x * 45.0, seed * 4.3, 13.0)) * s2
                        + 0.12 * Noise(float3(x * 120.0, seed * 5.1, 17.0)) * s3;
    return ice * zone * streaks * (0.80 + 0.30 * density);
}

// Opacidad: cuanto mas de canto se cruza el anillo, mas camino hay dentro de el.
float RingAlpha(float density, float opacity, float crossing) {
    return saturate(1.0 - exp(-density * 1.6 * opacity / max(abs(crossing), 0.04)));
}

// Corteza de un mundo de lava: placas de roca enfriada separadas por grietas. x = distancia a la
// grieta mas cercana (0 en el centro de la grieta); y = altura de la corteza, que cae hacia la grieta.
float2 LavaCrust(float3 n, float seed, float lod) {
    const float3 p = n * 3.0 + seed;
    const float warp = Fbm(p * 0.7 + 5.0, 3.0);
    const float plates = Fbm(p * 1.1 + warp * 0.8, min(lod, 5.0));
    const float r = abs(Fbm(p * 1.4 + 23.0 + warp * 0.5, lod));
    const float lumps = Fbm(p * 6.0 + 77.0, min(lod, 6.0), 0.5);
    const float height = smoothstep(0.0, 0.16, r) * (0.55 + 0.45 * plates) + lumps * 0.10;
    return float2(r, height);
}

// magma: oceano de magma (variante 15), con x = cuanto esta fundido de noche, y = cuanto mas de dia,
// z = brillo; w = 1 si lo es.
// Azufre de la corteza de lava, de 0 a 1 (composition.y); lo fija PSSphere.
static float gLavaSulfur = 0.0;

Surface Lava(float3 n, float seed, float detail, float3 crust, float3 rock, float3 glow, float texel, float3 sunBody, float4 magma) {
    const float3 p = n * 3.0 + seed;
    const float lod = max(detail, 1.0);
    const float2 f = LavaCrust(n, seed, lod);
    const float plates = Fbm(p * 1.1 + Fbm(p * 0.7 + 5.0, 3.0) * 0.8, min(lod, 5.0));

    // Grietas: anchas en unas zonas y finas en otras; el calor cae desde el centro (blanco amarillento)
    // pasando por naranja a rojo oscuro, y un resplandor ancho tiñe la corteza de alrededor.
    const float width = 0.030 + 0.045 * smoothstep(-0.25, 0.35, Fbm(p * 0.9 + 140.0, 3.0));
    const float core = 1.0 - smoothstep(0.0, width, f.x);
    const float halo = exp(-f.x / (width * 3.2));
    // Grietas finas secundarias, de menos calor.
    const float fine = abs(Fbm(p * 5.2 + 40.0, min(lod, 5.0)));
    const float thin = (1.0 - smoothstep(0.0, 0.016, fine)) * smoothstep(0.10, 0.45, Fbm(p * 2.2 + 300.0, 3.0) + 0.3);
    // El calor late despacio y no por igual en toda la grieta.
    const float pulse = 0.78 + 0.22 * Noise(n * 9.0 + seed + uTime * 0.18) + 0.10 * sin(uTime * 0.5 + plates * 7.0);

    const float3 deep = glow * float3(0.50, 0.10, 0.05);
    const float3 hot = lerp(glow, float3(1.0, 0.92, 0.62), 0.65) * 1.7;
    float3 heat = lerp(deep, glow * 1.15, smoothstep(0.0, 0.55, core));
    heat = lerp(heat, hot, smoothstep(0.55, 1.0, core));

    // Corteza: basalto negro con ceniza gris y zonas de roca mas clara; chamuscada junto a la grieta.
    const float ash = smoothstep(0.0, 0.5, Fbm(p * 4.0 + 90.0, min(lod, 5.0)));
    float3 albedo = lerp(crust, rock, smoothstep(-0.25, 0.3, plates)) * (0.75 + 0.55 * ash);
    albedo = lerp(albedo, albedo * float3(1.1, 1.0, 0.95) + 0.03, ash * 0.35);
    albedo *= 0.45 + 0.55 * smoothstep(0.0, 0.30, f.x);
    // Azufre (gLavaSulfur): costras amarillo verdosas junto a las grietas, no dentro, y a parches.
    if (gLavaSulfur > 0.0) {
        const float rim = smoothstep(0.02, 0.07, f.x) * (1.0 - smoothstep(0.12, 0.30, f.x));
        const float patchy = smoothstep(-0.15, 0.30, Fbm(p * 2.6 + 470.0, 3.0));
        albedo = lerp(albedo, float3(0.66, 0.64, 0.26) * (0.80 + 0.40 * ash), saturate(gLavaSulfur * rim * patchy * 0.85));
    }
    // Grano fino de la corteza, solo cuando cabe en pantalla.
    albedo *= 1.0 + 0.30 * Noise(n * 90.0 + seed) * saturate(1.0 - texel * 90.0 * 5.0) + 0.20 * Noise(n * 320.0 + seed) * saturate(1.0 - texel * 320.0 * 5.0);

    Surface s = MakeSurface(albedo);
    s.emission = (heat * (core * 1.25 + thin * 0.45) * pulse + deep * halo * 0.55 * pulse) * (1.0 - 0.35 * ash);

    // Relieve: las placas se levantan sobre las grietas, con bordes rotos.
    float3 t1, t2;
    Tangents(n, t1, t2);
    const float e = clamp(texel * 1.5, 2e-4, 0.01);
    const float h1 = LavaCrust(normalize(n + t1 * e), seed, lod).y;
    const float h2 = LavaCrust(normalize(n + t2 * e), seed, lod).y;
    s.slope = (t1 * (h1 - f.y) + t2 * (h2 - f.y)) / e * 0.035;
    // Oceano de magma: lo fundido gana a la corteza, mas aun bajo la estrella. Quedan islas de corteza
    // flotando, y la roca fundida se mueve en celdas de conveccion.
    if (magma.w > 0.5) {
        const float day = dot(sunBody, sunBody) > 0.5 ? smoothstep(-0.3, 0.7, dot(n, sunBody)) : 0.5;
        const float edge = magma.x + magma.y * day;
        const float open = 1.0 - smoothstep(edge - 0.03, edge + 0.03, f.x + 0.05 * Fbm(n * 12.0 + seed * 2.2 + 3300.0, 3.0));
        const float flow = Fbm(n * 6.0 + seed * 1.9 + float3(uTime * 0.004, 0.0, uTime * 0.003), min(lod, 4.0));
        // Naranja rojizo casi todo (el color medio de la fila) y amarillo solo en lo que sube mas caliente.
        const float3 melt = lerp(rock * float3(0.90, 0.42, 0.22), lerp(rock, glow, 0.70) * 1.25, smoothstep(-0.10, 0.55, flow));
        s.emission = lerp(s.emission, melt * magma.z * pulse, open);
        s.albedo = lerp(s.albedo, s.albedo * 0.30, open);
        s.slope *= 1.0 - open;
    }
    return s;
}

// Perfil de un crater segun d = distancia al centro / radio, con la altura en radios del crater.
// Cuenco parabolico, con fondo plano y pico central en los grandes; un borde levantado que cae
// deprisa hacia dentro y despacio hacia fuera, donde se extiende el manto de eyecta.
float CraterProfile(float d, float big) {
    const float flatFloor = 0.45 * big;
    const float x = max(d, flatFloor);
    float h = d < 1.0 ? (x * x - 1.0) * 0.42 : 0.0;
    const float rim = 0.09;
    h += d < 1.0 ? rim * exp(-(1.0 - d) * (1.0 - d) / 0.012) : rim * pow(d, -3.2) * (1.0 - smoothstep(1.6, 2.4, d));
    h += big * 0.10 * exp(-d * d / 0.018);  // pico central
    return h;
}

// Una capa de crateres: cada celda de una rejilla puede tener uno, con su centro, tamano y edad al
// azar. Sobre la esfera, la rejilla 3D da circulos de todos los tamanos. Basta con mirar las ocho
// celdas mas cercanas porque ningun crater, con su eyecta, pasa de media celda.
// Un crater nuevo borra lo que habia debajo: dentro de su borde, el relieve viejo casi desaparece.
// Devuelve la altura y la pendiente en el espacio del cuerpo, y en albedo lo claro de lo reciente.
// Cuanta rugosidad propia tienen las paredes y el manto de los crateres (la fija cada sombreador).
static float gCraterRough = 1.0;
// Rayos de eyecta (solo Mercurial): RayLayer acumula en gRays lo que cubren, de 0 a 1.
static float gRays = 0.0;

void CraterLayer(float3 n, float scale, float3 offset, float density, float strength, inout float height, inout float3 slope, inout float fresh) {
    const float3 p = n * scale + offset;
    const int3 start = int3(floor(p - 0.5));
    [loop] for (int k = 0; k < 8; ++k) {
        const int3 c = start + int3(k & 1, (k >> 1) & 1, (k >> 2) & 1);
        if (Hash(c) > density) continue;
        const float3 center = float3(c) + 0.2 + 0.6 * float3(Hash(c + int3(17, 3, 5)), Hash(c + int3(31, 7, 11)), Hash(c + int3(59, 13, 2)));
        // Hay muchos mas pequenos que grandes, y ninguno es un circulo perfecto.
        const float size = Hash(c + int3(83, 29, 41));
        const float radius = 0.06 + 0.15 * size * sqrt(size);
        const float3 toward = p - center;
        const float r = length(toward);
        const float3 dirn = toward / max(r, 1e-5);
        // Contorno irregular pero redondo: dos ondulaciones suaves (senos), sin ruido de rejilla, que dibujaba
        // bordes de poligono de lados rectos.
        const float3 w1 = float3(Hash(c + int3(3, 19, 7)), Hash(c + int3(11, 2, 29)), Hash(c + int3(23, 31, 5))) * 2.0 - 1.0;
        const float3 w2 = float3(Hash(c + int3(37, 5, 13)), Hash(c + int3(7, 43, 17)), Hash(c + int3(19, 9, 47))) * 2.0 - 1.0;
        const float wobble = 0.07 * sin(dot(dirn, w1) * 3.2 + 6.2832 * Hash(c + int3(41, 17, 3))) +
                             0.04 * sin(dot(dirn, w2) * 5.5 + 6.2832 * Hash(c + int3(13, 47, 19)));
        const float d = r / radius * (1.0 + wobble);
        const float age = Hash(c + int3(5, 61, 23));            // 0 recien hecho, 1 muy gastado
        if (d > 2.4) continue;
        const float depth = strength * lerp(1.0, 0.35, age);     // la erosion lo aplana
        const float big = saturate((radius - 0.12) / 0.08);
        const float profile = CraterProfile(d, big) * depth;
        const float change = (CraterProfile(d + 0.02, big) - CraterProfile(d - 0.02, big)) / 0.04 * depth;
        const float3 along = toward / max(r, 1e-5);
        const float inside = 1.0 - smoothstep(0.85, 1.05, d);
        const float keep = lerp(0.25, 0.85, big);   // una cuenca enorme no borra todo el relieve de fondo: seria un borron liso
        height = lerp(height + profile * radius / scale, height * keep + profile * radius / scale, inside);
        slope = lerp(slope + along * change, slope * lerp(0.55, 0.95, big) + along * change, inside);
        // Rugosidad propia del crater: bloques caidos en las paredes, fondo y manto de eyecta aspero,
        // para que no sean cuencos lisos. Es una pendiente extra de ruido, mas fuerte en el borde.
        {
            const float3 q = p * 11.0 + float3(c) * 1.7;
            const float n0 = Noise(q);
            const float3 gr = float3(Noise(q + float3(0.15, 0, 0)) - n0, Noise(q + float3(0, 0.15, 0)) - n0, Noise(q + float3(0, 0, 0.15)) - n0) / 0.15;
            const float rimBand = exp(-(d - 1.0) * (d - 1.0) / 0.10);
            const float ring = (1.0 - smoothstep(1.15, 2.2, d)) * (0.55 + 0.9 * rimBand + 1.1 * inside);
            const float3 gr2 = float3(Noise(q * 3.1 + float3(0.1, 0, 0)) - Noise(q * 3.1), Noise(q * 3.1 + float3(0, 0.1, 0)) - Noise(q * 3.1), Noise(q * 3.1 + float3(0, 0, 0.1)) - Noise(q * 3.1)) / 0.1;
            slope += (gr * 0.16 + gr2 * 0.05) * ring * depth * gCraterRough;
        }
        fresh = max(fresh, (1.0 - age) * (1.0 - age) * (1.0 - smoothstep(0.6, 2.0, d)));
    }
}

// Sistemas de rayos de eyecta, como los de Mercurio: un crater joven y pequeno del que salen lineas finas y
// claras, unas cortas y otras que cruzan buena parte del planeta. Cada sistema vive en una celda grande; solo
// cuenta si su centro esta sobre la superficie (si no, los rayos saldrian de un punto sin crater). Mide en
// celdas, sin curvarse: el alcance maximo es 0,45 celdas, lo que cubren las ocho celdas que se miran.
void RayLayer(float3 n, float scale, float3 offset, float density, inout float3 slope, inout float fresh) {
    const float3 p = n * scale + offset;
    const int3 start = int3(floor(p - 0.5));
    [loop] for (int k = 0; k < 8; ++k) {
        const int3 c = start + int3(k & 1, (k >> 1) & 1, (k >> 2) & 1);
        if (Hash(c + int3(101, 7, 53)) > density) continue;
        const float3 center = float3(c) + 0.2 + 0.6 * float3(Hash(c + int3(17, 3, 5)), Hash(c + int3(31, 7, 11)), Hash(c + int3(59, 13, 2)));
        const float shell = length(center - offset) - scale;
        if (abs(shell) > 0.20) continue;
        const float3 spot = center - normalize(center - offset) * shell;   // el centro, proyectado sobre la superficie
        const float3 toward = p - spot;
        const float3 onPlane = toward - n * dot(toward, n);
        const float dist = length(onPlane);
        if (dist > 0.45) continue;
        const float rr = 0.028 + 0.030 * Hash(c + int3(83, 29, 41));   // radio del crater, en celdas
        const float dn = dist / rr;
        const float3 dirn = onPlane / max(dist, 1e-5);
        // El crater: un cuenco pequeno, de fondo y borde muy claros.
        if (dn < 2.4) slope += dirn * (CraterProfile(dn + 0.02, 0.0) - CraterProfile(dn - 0.02, 0.0)) / 0.04 * 0.9;
        fresh = max(fresh, 1.0 - smoothstep(0.8, 2.2, dn));
        // Rayos: lineas finas segun el angulo (con ruido sobre el circulo unidad, sin costura), de largo variable.
        const float3 axis = normalize(float3(Hash(c + int3(2, 71, 9)), Hash(c + int3(53, 3, 21)), Hash(c + int3(8, 15, 61))) * 2.0 - 1.0 + 0.01);
        const float3 eu = normalize(cross(n, axis));
        const float3 ev = cross(n, eu);
        const float2 u = float2(dot(dirn, eu), dot(dirn, ev));
        const float hc = Hash(c) * 40.0;
        // Lineas finas (muchas, a alta frecuencia) que solo existen en algunos sectores (baja frecuencia).
        const float thin = smoothstep(0.60, 0.80, Noise(float3(u * 16.0, hc)) * 0.5 + 0.5) *
                           (0.55 + 0.45 * smoothstep(0.25, 0.75, Noise(float3(u * 34.0, hc + 5.0)) * 0.5 + 0.5));
        const float lines = thin * smoothstep(0.38, 0.62, Noise(float3(u * 2.2, hc + 3.0)) * 0.5 + 0.5);
        const float lenN = Noise(float3(u * 1.4, hc + 9.0)) * 0.5 + 0.5;
        const float len = 0.14 + 0.62 * lenN;                              // en celdas
        const float span = smoothstep(1.3 * rr, 3.0 * rr, dist) * (1.0 - smoothstep(0.45 * len, len, dist));
        gRays = max(gRays, lines * span);
    }
}

// Relieve de un mundo de roca o hielo: colinas, cordilleras de crestas afiladas y fracturas largas y
// finas, como las de la corteza helada de Enceladus. Devuelve la altura y lo que hay de fractura.
float2 RockRelief(float3 n, float seed, float lod, float icy) {
    const float hills = Fbm(n * 5.1 + seed * 1.7 + 9.0, lod, 0.5);
    float ridges = 1.0 - abs(Fbm(n * 2.6 + seed * 0.9 + 21.0, lod, 0.5));
    ridges = ridges * ridges * ridges;
    const float bend = Fbm(n * 1.3 + seed * 0.4 + 3.0, 3.0);
    const float fracture = pow(saturate(1.0 - abs(Fbm(n * 1.9 + seed * 2.3 + 5.0 + bend * 0.6, min(lod, 5.0), 0.42)) * 1.0), 22.0);
    // La corteza helada se agrieta mucho mas que la roca.
    const float cracked = fracture * (0.2 + 0.8 * icy);
    // Pellizcos: crestas muy afiladas (la pendiente salta a ambos lados de la cima) y arrugas finas, para que
    // la luz rebote de lleno en lo mas alto y deje el resto en sombra.
    const float pinch = pow(saturate(1.0 - abs(Fbm(n * 10.5 + seed * 1.1 + 61.0, lod, 0.5)) * 1.7), 7.0);
    const float wrinkle = pow(saturate(1.0 - abs(Fbm(n * 26.0 + seed * 1.9 + 77.0, lod, 0.5)) * 1.9), 5.0);
    return float2(hills * 0.5 + ridges * 0.7 + pinch * 0.45 + wrinkle * 0.22 + cracked * 0.6, cracked);
}

// Gran canon al estilo Valles Marineris: una zanja larga y sinuosa que sigue un circulo maximo
// deformado por ruido, solo sobre un casquete del planeta (no da la vuelta entera), con paredes
// escalonadas que se abren hacia lo alto. x = profundidad (negativa), y = suelo de la zanja (0 a 1).
float2 Canyon(float3 n, float seed) {
    const int key = int(seed * 13.0);
    const float3 axis = normalize(float3(Hash(int3(key, 1, 2)) - 0.5, (Hash(int3(key, 3, 4)) - 0.5) * 0.5, Hash(int3(key, 5, 6)) - 0.5));
    const float3 centre = normalize(cross(axis, float3(0.1, 1.0, 0.2)));
    const float reach = smoothstep(0.25, 0.60, dot(n, centre));
    if (reach <= 0.0) return float2(0, 0);   // fuera de su casquete no hay canon: no se calcula nada
    const float wander = Fbm(n * 4.5 + seed + 60.0, 3.0) * 0.16 + Fbm(n * 17.0 + seed * 2.0, 3.0) * 0.025;
    // Linea fina: el tronco es una grieta estrecha, y de el salen ramales mas finos aun.
    float d = abs(dot(n, axis) + wander);
    // El ancho varia con holgura: tramos estrechos y sacos (chasmas) donde se ensancha, mas el borde mordido.
    float w = 0.0030 * (0.40 + 1.9 * smoothstep(-0.25, 0.45, Fbm(n * 6.0 + seed + 5.0, 3.0))) * (0.85 + 0.30 * (Noise(n * 23.0 + seed) * 0.5 + 0.5));
    d += (Fbm(n * 85.0 + seed * 3.0, 3.0) * 0.55 + Fbm(n * 28.0 + seed, 3.0) * 0.45) * w * 0.55;
    // Ramales: grandes circulos casi paralelos al tronco, ligeramente girados, que lo cortan en una
    // union y siguen solo por un lado y hasta cierta distancia: una Y que se abre.
    [unroll] for (int k = 0; k < 12; ++k) {
        const float3 tilt = float3(Hash(int3(key, 11 + k, 1)) - 0.5, Hash(int3(key, 12 + k, 2)) - 0.5, Hash(int3(key, 13 + k, 3)) - 0.5);
        const float3 axisK = normalize(axis + tilt * 0.55);
        const float3 junction = normalize(cross(axis, axisK));
        const float3 spot = dot(junction, centre) >= 0.0 ? junction : -junction;
        const float sgn = Hash(int3(key, 14 + k, 4)) > 0.5 ? 1.0 : -1.0;
        const float near = smoothstep(0.62 - 0.03 * k, 0.93, dot(n, spot));
        const float side = smoothstep(-0.004, 0.012, dot(n, axis) * sgn);
        if (near * side <= 0.0) continue;   // el ramal no llega aqui: se ahorran sus tres ruidos
        const float wanderK = Fbm(n * 9.0 + seed + 10.0 * k, 3.0) * 0.05;
        const float dk = abs(dot(n, axisK) + wanderK + Fbm(n * 80.0 + seed + k, 3.0) * 0.0012);
        const float wk = (0.0019 - 0.00015 * k) * (0.45 + 1.2 * smoothstep(-0.2, 0.4, Fbm(n * 14.0 + seed + k, 3.0))) * near * side;
        // Se queda con el que este mas dentro de su propia anchura.
        if (wk > 0.0002 && dk / wk < d / w) { d = dk; w = wk; }
    }
    const float floorMask = 1.0 - smoothstep(w * 0.45, w, d);
    const float walls = 1.0 - smoothstep(w, w * 2.4, d);
    const float step = walls * walls * (3.0 - 2.0 * walls) * (0.80 + 0.20 * Noise(n * 140.0 + seed + walls * 4.0) + 0.10 * Noise(n * 60.0 + walls * 3.0));
    return float2(-(step * 0.7 + floorMask * 0.3) * reach, floorMask * reach);
}

// Pigmento de acuarela en agua: una mancha oscura no es un relleno uniforme. Dentro, la densidad
// ondula (zonas aguadas y zonas cargadas), el borde se difumina y el pigmento se acumula en un anillo
// tenue junto al contorno, con grano fino.
// Polo de un circulo maximo dentro de un cono de 30 grados alrededor de un eje: dos circulos cualquiera de
// la familia se cruzan con un angulo no mayor de 60 grados.
float3 ConeDir(float3 axis, int3 h) {
    const float3 r = float3(Hash(h) - 0.5, Hash(h + int3(1, 0, 0)) - 0.5, Hash(h + int3(0, 1, 0)) - 0.5);
    const float3 p = normalize(r - axis * dot(r, axis) + 1e-4);
    return normalize(axis + p * (0.577 * Hash(h + int3(0, 0, 1))));
}

float Watercolor(float3 n, float seed, float m) {
    const float bloom = Fbm(n * 5.0 + seed * 3.0 + 900.0, 3.0);
    const float bloom2 = Fbm(n * 13.0 + seed * 2.0 + 930.0, 3.0);
    const float grain = Fbm(n * 34.0 + seed * 5.0 + 950.0, 3.0);
    const float soft = smoothstep(0.0, 0.85, m);
    const float pool = smoothstep(0.12, 0.40, m) * (1.0 - smoothstep(0.40, 0.75, m));
    const float density = 0.30 + 0.50 * smoothstep(-0.30, 0.40, bloom) + 0.20 * smoothstep(-0.2, 0.3, bloom2) + 0.10 * grain;
    return saturate(soft * density + pool * 0.28 * smoothstep(-0.25, 0.30, grain));
}

// Lineae de Europa en celdas: cada celda de una rejilla 3D lleva dos tramos de grieta con centro,
// direccion, largo y curvatura al azar; se miran las ocho celdas vecinas, y los tramos no pasan de media
// celda desde su centro, asi que nunca se cortan en el borde de una celda. Devuelve lo oscuro del tramo
// mas marcado. Es barato: sin ruido, solo productos escalares y un hash de senos.
float LineCells(float3 n, float scale, float salt, float widthCells, float texel) {
    const float3 p = n * scale;
    const float3 start = floor(p - 0.5);
    const float pix = texel * scale;   // un pixel, en celdas
    float best = 0.0;
    [loop] for (int k = 0; k < 8; ++k) {
        const float3 c = start + float3(k & 1, (k >> 1) & 1, (k >> 2) & 1);
        [unroll] for (int j = 0; j < 2; ++j) {
            const float hs = dot(c, float3(12.9898, 78.233, 37.719)) + salt + float(j) * 17.31;
            const float3 h1 = frac(sin(float3(hs, hs * 1.37 + 3.1, hs * 0.73 + 7.7)) * 43758.5453);
            const float3 h2 = frac(sin(float3(hs * 2.11 + 1.3, hs * 0.51 + 5.9, hs * 1.83 + 2.2)) * 24634.6345);
            const float3 centre = c + 0.2 + 0.6 * h1;
            float3 v = p - centre;
            v -= n * dot(v, n);                          // sobre el plano tangente
            float3 dir = normalize(h2 * 2.0 - 1.0 + 1e-4);
            dir = normalize(dir - n * dot(dir, n) + 1e-4);
            const float along = dot(v, dir);
            const float halfLen = lerp(0.18, 0.48, h1.x * h2.y);
            if (abs(along) > halfLen) continue;
            const float bend = (h2.z - 0.5) * 1.6;       // curvatura del tramo
            const float d = abs(length(v - dir * along) * sign(dot(cross(dir, n), v)) - bend * along * along);
            const float w = widthCells * lerp(0.6, 1.4, h2.x);
            const float wEff = max(w, pix * 0.75);
            if (d > wEff * 2.5) continue;
            const float ends = 1.0 - smoothstep(halfLen * 0.6, halfLen, abs(along));
            best = max(best, exp(-(d * d) / (wEff * wEff)) * (w / wEff) * ends * lerp(0.55, 1.0, h1.y));
        }
    }
    return best;
}

// Mundos sin aire: roca, polvo, mares de basalto y crateres de todos los tamanos, sombreados por su
// relieve. El color sale de los elementos (dark, light, basalt).
// --- Lunas y enanos helados con efecto propio (lote 2 de docs/plan-variantes-planetas.md) -----------
// effect: 0 mancha roja, 1 hielo acanalado, 2 luna blanca, 3 casquete rosa, 4 dos caras. dark, mid y
// light son los colores de la fila tal cual. n esta en el espacio del cuerpo: y es el eje de giro.
// Devuelve el color del hielo; rough (por pixel) dice cuanto se ven los crateres y el relieve comun, y
// slope recibe el relieve propio del efecto (surcos, hoyuelos, la cresta del ecuador).
// Como en las fotos de las sondas: las regiones tienen formas geologicas (dominio deformado, no manchas
// redondas de ruido), el borde se rompe a todas las escalas y es nitido, y el color sigue al relieve.
float2 StarCells(float3 p, float time, int salt);

// Ruido con el dominio deformado dos veces: formas alargadas y retorcidas, como coladas, regiones
// antiguas o depositos, en vez de los charcos redondos que salen al cortar un ruido simple.
float WarpedNoise(float3 p, float seed) {
    const float3 q = float3(Fbm(p + seed * 1.1 + 3.1, 3.0), Fbm(p + seed * 1.3 + 7.7, 3.0), Fbm(p + seed * 1.7 + 1.9, 3.0));
    const float3 r = float3(Fbm(p + 2.4 * q + 4.3, 3.0), Fbm(p + 2.4 * q + 8.9, 3.0), Fbm(p + 2.4 * q + 2.6, 3.0));
    return Fbm(p + 2.2 * r + seed * 0.7, 4.0);
}

// Borde de una region: nitido, pero ancho al menos un pixel; el detalle fino del borde (edge) lo rompe.
float SharpMask(float value, float threshold, float texel) {
    const float w = max(0.015, texel * 4.0);
    return smoothstep(threshold - w, threshold + w, value);
}

// Densidad de una mancha de pintura diluida donde field pasa de threshold: 0 fuera; dentro, floraciones
// grandes (zonas mas y menos cargadas), un nucleo algo mas denso, un cerco junto al borde (el pigmento se
// acumula al secarse, como en la acuarela) y granulado fino. Ronda 0,4 a 1,4.
float PaintDensity(float field, float threshold, float3 n, float seed, float texel) {
    // El borde se deshace en grano, como polvo de pigmento, en vez de un corte limpio de plantilla.
    field += 0.12 * Noise(n * 70.0 + seed * 3.3) * saturate(1.0 - texel * 70.0 * 2.0)
           + 0.07 * Noise(n * 210.0 + seed * 4.7) * saturate(1.0 - texel * 210.0 * 2.0);
    // Sin borde: la mancha entra muy poco a poco, como un tinte que se difunde.
    const float cover = smoothstep(threshold - 0.16, threshold + 0.26, field);
    if (cover <= 0.0) return 0.0;
    const float depth = field - threshold;
    const float bloom = Fbm(n * 4.0 + seed * 3.0 + 900.0, 3.0);
    const float bloom2 = Fbm(n * 11.0 + seed * 2.0 + 930.0, 3.0) * saturate(1.0 - texel * 11.0 * 3.0);
    const float gran = Noise(n * 55.0 + seed * 5.0) * saturate(1.0 - texel * 55.0 * 3.0)
                     + 0.6 * Noise(n * 170.0 + seed * 7.0) * saturate(1.0 - texel * 170.0 * 3.0);
    float d = 0.55 + 0.45 * smoothstep(-0.30, 0.35, bloom) + 0.30 * bloom2 + 0.45 * smoothstep(0.05, 0.50, depth);
    d *= 1.0 + 0.40 * gran;
    return cover * max(d, 0.0);
}

// Altura del suelo fino: lomas irregulares, microarrugas (crestas finas de ruido plegado, a dos escalas)
// y grano de cemento. Cada escala entra solo cuando cabe en pantalla; ronda 0 de media.
float ConcreteHeight(float3 p, float seed, float texel) {
    const float r1 = 1.0 - abs(Noise(p * 25.0 + seed * 2.3));
    const float r2 = 1.0 - abs(Noise(p * 70.0 + seed * 3.1));
    return 0.60 * Fbm(p * 12.0 + seed * 1.7 + 3300.0, 3.0) * saturate(1.0 - texel * 12.0 * 2.0)
         - 0.50 * (r1 * r1 - 0.35) * saturate(1.0 - texel * 25.0 * 2.0)   // microarrugas: surcos hundidos
         - 0.30 * (r2 * r2 - 0.35) * saturate(1.0 - texel * 70.0 * 2.0)
         + 0.25 * Noise(p * 110.0 + seed * 4.1) * saturate(1.0 - texel * 110.0 * 2.0)
         + 0.12 * Noise(p * 300.0 + seed * 5.3) * saturate(1.0 - texel * 300.0 * 2.0);
}

// sa y sb son los 8 parametros de forma de la variante (ShapeParamsOf en PlanetColor.cpp, en ese orden).
float3 IceVariant(int effect, float3 n, float seed, float3 dark, float3 mid, float3 light, float texel, float fresh, float4 sa, float4 sb, inout float rough, inout float3 slope) {
    const int key = int(seed * 97.0);
    float3 t1, t2;
    Tangents(n, t1, t2);
    const float e = clamp(texel * 1.5, 4e-4, 0.004);                       // paso para las pendientes
    // Detalle del borde a dos escalas, solo cuando cabe en pantalla.
    const float edgeN = Fbm(n * 11.0 + seed * 3.9 + 2160.0, 4.0) * saturate(1.0 - texel * 11.0 * 2.0)
                      + Noise(n * 40.0 + seed * 1.3) * 0.35 * saturate(1.0 - texel * 40.0 * 3.0);
    // Moteado de regolito a tres escalas.
    const float mott = Fbm(n * 6.0 + seed * 2.7 + 2120.0, 3.0) * 0.6
                     + Noise(n * 24.0 + seed * 1.9) * 0.25 * saturate(1.0 - texel * 24.0 * 3.0)
                     + Noise(n * 90.0 + seed * 2.3) * 0.15 * saturate(1.0 - texel * 90.0 * 3.0);
    float3 base;
    // Tinta que el polvo de las manchas deja en poros y grietas cercanas (la usa la cola de cemento).
    float3 inkCol = float3(0, 0, 0);
    float inkAmt = 0.0;
    if (effect == 0) {
        // Como Pluton en color realzado (New Horizons): hielo crema (mid) teñido como acuarela por dos
        // pigmentos, uno frio (dark, lavados azulados en vetas retorcidas) y uno rojo de tolinas (light), denso
        // en una gran mancha de borde roto y diluido en lavados melocoton por el resto. La pintura se mezcla
        // por transmitancia (color ^ densidad): diluida queda palida, densa satura; se acumula en el borde de
        // cada mancha y granula por dentro.
        const float geo = WarpedNoise(n * 1.8, seed);
        const float3 paper = mid * (0.93 + 0.12 * mott);
        // Lavado frio (sb.x, "vetas", es su densidad): regiones grandes, sobre todo hacia los polos (un cuarto
        // de la superficie).
        const float coolField = WarpedNoise(n * 1.1 + 70.0, seed) + 0.25 * geo + 0.30 * abs(n.y) + 0.06 * edgeN;
        const float coolD = PaintDensity(coolField, 0.40, n, seed + 11.0, texel) * sb.x * 1.6;
        // Mancha roja: un centro al azar y un borde muy roto (sa.w), con dedos y lenguas que salen.
        const float lonSpot = Hash(int3(key, 1, 401)) * 6.2831853, latSpot = (Hash(int3(key, 2, 403)) - 0.5) * 0.6;
        const float3 at = float3(cos(lonSpot) * cos(latSpot), sin(latSpot), sin(lonSpot) * cos(latSpot));
        const float size = lerp(sa.x, sa.y, Hash(int3(key, 4, 407)));
        const float inside = (size - acos(clamp(dot(n, at), -1.0, 1.0))) / size + sa.w * WarpedNoise(n * 2.6 + 50.0, seed) + 0.10 * edgeN;
        const float redD = PaintDensity(inside, 0.10, n, seed + 23.0, texel) * sa.z * 2.2;
        // Fuera de la mancha, lavados rojos muy diluidos: tonos melocoton y dorados.
        const float washField = WarpedNoise(n * 1.3 + 130.0, seed) + 0.25 * geo;
        const float washD = PaintDensity(washField, 0.20, n, seed + 37.0, texel) * sa.z * 0.45;
        // La pintura se mete en los poros del cemento y queda fina en los granos (los mismos de la cola,
        // ConcreteHeight): asi el color sigue la textura y no parece una pelicula puesta encima.
        const float soak = max(1.0 - 2.8 * sb.w * ConcreteHeight(n, seed, texel), 0.0);
        // Donde hay rojo no cae el frio: mezclados darian un pardo sucio.
        base = paper * pow(max(dark, 1e-3), coolD * soak * (1.0 - saturate(redD + washD * 2.0))) * pow(max(light, 1e-3), (redD + washD) * soak);
        // Junto a cada mancha (y dentro), el polvo de su pigmento se cuela en poros y grietas: tinta densa del
        // mismo color, que se apaga al alejarse.
        const float nearR = smoothstep(-0.40, 0.15, inside) * saturate(sa.z * 1.4);
        const float nearC = smoothstep(0.08, 0.45, coolField) * saturate(sb.x * 1.8) * (1.0 - nearR);
        inkAmt = saturate(nearR + nearC);
        inkCol = lerp(paper * pow(max(dark, 1e-3), 2.2), paper * pow(max(light, 1e-3), 2.6), nearR / max(nearR + nearC, 1e-3));
        rough = sb.z;
    } else if (effect == 1) {
        // Ganimedes (fotos de Galileo): poligonos de terreno antiguo oscuro, lleno de crateres, cortados por
        // calles claras (sulci) de anchura variable que se cruzan; dentro de cada calle, surcos paralelos a sus
        // bordes. Ademas, grandes zonas claras de forma geologica, casquetes de escarcha y crateres claros.
        float lanes = 0.0, grooves = 0.5, laneSlope = 0.0;
        float3 grooveDir = float3(0, 0, 0);
        const float fadeG = saturate(1.0 - texel * 300.0);
        [loop] for (int k = 0; k < 24; ++k) {
            if (k >= int(sa.y)) break;
            const float3 h1 = float3(Hash(int3(key, 30 + k, 501)), Hash(int3(key, 60 + k, 503)), Hash(int3(key, 90 + k, 505)));
            const float3 h2 = float3(Hash(int3(key, 120 + k, 507)), Hash(int3(key, 150 + k, 509)), Hash(int3(key, 180 + k, 511)));
            const float3 pole = normalize(h1 * 2.0 - 1.0 + 1e-3);
            const float3 mid3 = normalize(float3(h2.y, h2.z, h2.x) * 2.0 - 1.0 + 1e-3);
            const float3 centre = normalize(mid3 - pole * dot(mid3, pole));
            const float along = dot(n, centre);
            const float reach = cos(lerp(0.6, 1.6, h2.x));
            if (along < reach) continue;
            const float width = lerp(sa.z, sa.w, h2.y * h2.y);
            const float signedD = dot(n, pole) + 0.30 * width * edgeN + 0.06 * Fbm(n * 3.0 + float(k), 3.0);
            const float d = abs(signedD);
            if (d > width * 1.3) continue;
            const float ends = smoothstep(reach, lerp(reach, 1.0, 0.3), along);
            const float m = SharpMask(width - d, 0.0, texel) * ends;
            if (m > lanes) {
                lanes = m;
                // Surcos paralelos a la calle: siguen la distancia a su eje.
                const float g = signedD / width * sb.x * lerp(0.72, 1.28, h2.z) + float(k);
                grooves = 0.5 + 0.5 * sin(g * 3.14159);
                grooveDir = pole * cos(g * 3.14159) * sb.x * lerp(0.72, 1.28, h2.z) * 3.14159 / width;
            }
        }
        // Zonas claras grandes y, entre ellas, regiones oscuras enormes (como Galileo Regio): sin remolinos.
        const float wide = SharpMask(Fbm(n * 0.9 + seed * 1.9 + 2500.0, 4.0) + 0.25 * Fbm(n * 3.0 + seed * 2.3 + 2550.0, 3.0) + 0.12 * edgeN, sa.x, texel);   // un tercio oscuro, como Ganimedes
        const float bright = max(lanes, wide);
        const float fadeF = saturate(1.0 - texel * 120.0);
        const float3 brightCol = lerp(mid, light, saturate(0.45 + 0.30 * (lerp(0.5, grooves, fadeF * lanes) - 0.5) * 2.0 + 0.30 * mott));
        const float3 darkCol = dark * (0.78 + 0.45 * (mott + 0.5));
        base = lerp(darkCol, brightCol, bright);
        base = lerp(base, light * 1.02, smoothstep(0.55, 0.85, abs(n.y) + 0.1 * edgeN) * 0.40 * (0.6 + 0.4 * bright));
        base = lerp(base, light * 1.12, smoothstep(0.35, 0.85, fresh) * 0.80);
        slope += grooveDir * 0.0005 * lanes * fadeG;
        rough = lerp(sb.z, sb.z * 0.58, bright);
    } else if (effect == 2) {
        // Encelado: el astro mas blanco que hay. Al norte, hielo viejo con crateres; en el resto, llanuras
        // jovenes cruzadas por fracturas finas, y en el polo sur cuatro rayas azuladas paralelas.
        base = lerp(dark, mid, saturate(0.70 + 0.45 * mott + 0.15 * WarpedNoise(n * 2.0, seed)));
        const float cratered = SharpMask(n.y + 0.25 * WarpedNoise(n * 1.5 + 20.0, seed) + 0.05 * edgeN, sa.x, texel);
        const float3 warp = float3(Noise(n * 1.5 + 31.0), Noise(n * 1.5 + 57.0), Noise(n * 1.5 + 93.0)) * 0.12;   // poco: fracturas casi rectas
        const float w1 = max(0.025, texel * 6.0), w2 = max(0.035, texel * 15.0);
        const float crackA = (1.0 - smoothstep(0.0, w1, abs(Noise(n * 5.0 + warp + seed * 3.1)))) * min(0.025 / w1, 1.0);
        const float crackB = (1.0 - smoothstep(0.0, w2, abs(Noise(n * 13.0 + warp * 2.0 + seed * 4.7)))) * min(0.035 / w2, 1.0);
        base = lerp(base, dark * 0.90, saturate(crackA * sa.y + crackB * sa.y * 0.64) * (1.0 - cratered));
        const float polar = smoothstep(-sb.x, -sb.x - 0.18, n.y);
        const float turn = Hash(int3(key, 5, 409)) * 6.2831853;
        const float across = n.x * cos(turn) + n.z * sin(turn) + 0.035 * Fbm(n * 9.0 + seed + 2300.0, 3.0);
        float stripes = 0.0, borders = 0.0;
        const int stripeCount = clamp(int(sa.z + 0.5), 0, 8);
        [loop] for (int k = 0; k < stripeCount; ++k) {
            const float d = abs(across - (float(k) - 0.5 * float(stripeCount - 1)) * sa.w);
            const float width = max(0.010, texel * 1.5);
            stripes = max(stripes, (1.0 - smoothstep(width * 0.4, width, d)) * min(0.010 / width, 1.0));
            borders = max(borders, (1.0 - smoothstep(width, width * 2.2, d)) * min(0.010 / width, 1.0));
        }
        base = lerp(base, lerp(mid, light, 0.30), polar * 0.30);            // el hielo joven del polo, algo mas azul
        base = lerp(base, dark * 0.80, (borders - stripes) * polar * 0.6);  // las rayas, con el borde sucio
        base = lerp(base, light, stripes * polar);
        rough = lerp(sb.z * 0.24, sb.z, cratered);
    } else if (effect == 3) {
        // Triton: terreno de piel de melon (hoyuelos de unos 30 km con bordes levantados) y un casquete polar
        // grande, rosado palido, de borde muy irregular (entrantes y islas sueltas), con rayas oscuras del viento.
        const float fadeC = saturate(1.0 - texel * sa.z * 6.0);
        const float2 c0 = StarCells(n * sa.z + seed * 3.0, 0.0, key);
        const float ridge = 1.0 - smoothstep(0.0, 0.35, c0.y - c0.x);
        const float3 terrain = lerp(dark, mid, saturate(0.45 + 0.12 * ridge * fadeC + 0.35 * mott + 0.3 * WarpedNoise(n * 2.0, seed)));
        if (fadeC > 0.0) {
            const float2 ca = StarCells(normalize(n + t1 * e) * sa.z + seed * 3.0, 0.0, key);
            const float2 cb = StarCells(normalize(n + t2 * e) * sa.z + seed * 3.0, 0.0, key);
            const float h0 = c0.x * 0.6 + ridge * 0.4;
            const float ha = ca.x * 0.6 + (1.0 - smoothstep(0.0, 0.35, ca.y - ca.x)) * 0.4;
            const float hb = cb.x * 0.6 + (1.0 - smoothstep(0.0, 0.35, cb.y - cb.x)) * 0.4;
            slope += (t1 * (ha - h0) + t2 * (hb - h0)) / e * sa.w * fadeC;
        }
        const float cap = SharpMask(-n.y + sa.y * WarpedNoise(n * 1.6 + 40.0, seed) + 0.06 * edgeN, sa.x, texel);
        const float3 capCol = lerp(light, float3(0.86, 0.81, 0.76), 0.35) * (0.90 + 0.22 * mott);
        base = lerp(terrain, capCol, cap);
        const float streak = smoothstep(0.74, 0.88, Noise(float3(n.x * 5.0, n.y * 45.0, n.z * 5.0) + seed * 2.0) * 0.5 + 0.5);
        base = lerp(base, dark * 0.55, streak * cap * sb.x * saturate(1.0 - texel * 45.0 * 3.0));
        rough = lerp(sb.z, sb.z * 0.49, cap);
        slope *= 1.0 - cap * 0.7;   // el casquete tapa los hoyuelos
    } else {
        // Japeto: el hemisferio que va delante, pardo oscuro (como hollin rojizo) y moteado; el de detras, hielo
        // claro saturado de crateres. El borde es fractal y en el lado claro quedan lenguas y manchas oscuras.
        // Y una cresta a lo largo del ecuador, dentro de la cara oscura.
        const float3 lead = normalize(float3(1.0, 0.0, 0.25));
        const float face = dot(n, lead) + sa.y * WarpedNoise(n * 1.7, seed) + 0.06 * edgeN;
        const float darkSide = SharpMask(face, sa.x, texel);
        const float3 darkCol = lerp(dark, mid * 0.65, saturate(0.35 + 0.5 * mott));
        float3 brightCol = light * (0.86 + 0.22 * (mott + 0.5));
        const float border = 1.0 - smoothstep(0.0, 0.40, abs(face - sa.x));
        const float spots = SharpMask(Noise(n * 18.0 + seed * 6.0) * 0.5 + 0.5 + 0.20 * edgeN, sa.z, texel) * saturate(1.0 - texel * 18.0 * 3.0);
        brightCol = lerp(brightCol, darkCol, saturate(spots * border * 1.2));
        base = lerp(brightCol, darkCol, darkSide);
        base = lerp(base, brightCol * 0.75, smoothstep(0.55, 0.90, fresh) * darkSide * 0.35);   // crateres jovenes que asoman
        const float wR = max(sb.x, 1e-3);
        const float ridgeH = exp(-(n.y * n.y) / (wR * wR)) * smoothstep(-0.05, 0.25, face);
        slope += float3(0.0, -2.0 * n.y / (wR * wR), 0.0) * ridgeH * sa.w;
        rough = sb.z;
    }
    // Superficie de cemento sin pulir (sb.w, "grano"): poros y granos a tres escalas que tuercen la luz y
    // motean el tono. Cada escala entra solo cuando cabe en pantalla.
    if (sb.w > 0.0 && texel < 0.005) {
        const float em = clamp(texel * 1.5, 2e-4, 0.004);
        const float h0 = ConcreteHeight(n, seed, texel);
        const float ha = ConcreteHeight(normalize(n + t1 * em), seed, texel);
        const float hb = ConcreteHeight(normalize(n + t2 * em), seed, texel);
        slope += (t1 * (ha - h0) + t2 * (hb - h0)) / em * 0.012 * sb.w;
        // Poros pequeños y de borde neto a dos escalas, con un labio algo mas claro que los recorta.
        // Umbral alto: solo las puntas del ruido, que son motas pequeñas y casi redondas.
        const float pa = -Noise(n * 320.0 + seed * 4.1), pb = -Noise(n * 750.0 + seed * 5.9), pc = -Noise(n * 1700.0 + seed * 6.7);
        const float fa = saturate(1.0 - texel * 320.0 * 1.5), fb = saturate(1.0 - texel * 750.0 * 1.5), fc = saturate(1.0 - texel * 1700.0 * 1.5);
        const float pores = max(max(smoothstep(0.60, 0.65, pa) * fa, smoothstep(0.60, 0.65, pb) * fb * 0.9), smoothstep(0.60, 0.65, pc) * fc * 0.8);
        const float lip = max((smoothstep(0.48, 0.58, pa) - smoothstep(0.60, 0.65, pa)) * fa, 0.0);
        // Interior de las arrugas: el fondo de los surcos de ConcreteHeight (donde su ruido pasa por cero),
        // como lineas finas, mas un poco en los valles hondos entre lomas.
        const float n1 = abs(Noise(n * 25.0 + seed * 2.3)), n2 = abs(Noise(n * 70.0 + seed * 3.1));
        // El polvo llena los surcos a trozos: se corta y cambia de grosor y de densidad a lo largo de ellos.
        const float fill = smoothstep(-0.25, 0.35, Noise(n * 45.0 + seed * 8.3) + 0.5 * Noise(n * 130.0 + seed * 9.1));
        const float w1 = lerp(0.015, 0.06, fill), w2 = lerp(0.015, 0.07, fill);
        const float creases = fill * 0.75 * max((1.0 - smoothstep(0.0, w1, n1)) * saturate(1.0 - texel * 25.0 * 2.0),
                                                (1.0 - smoothstep(0.0, w2, n2)) * saturate(1.0 - texel * 70.0 * 2.0) * 0.85);
        const float cracks = max(creases, smoothstep(-0.10, -0.40, h0) * 0.4);
        base *= (1.0 - 0.95 * sb.w * pores) * (1.0 + 0.35 * sb.w * lip) * (1.0 + 0.6 * sb.w * h0);
        // Polvo: un velo claro y algo apagado a dos escalas que rompe los colores lisos, y motas finas.
        const float dustF = Fbm(n * 9.0 + seed * 1.7 + 3100.0, 3.0) + 0.5 * Noise(n * 30.0 + seed * 2.2) * saturate(1.0 - texel * 30.0 * 3.0);
        const float veil = smoothstep(-0.05, 0.45, dustF);
        const float lum = dot(base, float3(0.30, 0.59, 0.11));
        const float3 dustCol = lerp(float3(lum, lum, lum), base, 0.55) * 1.12;
        base = lerp(base, dustCol, veil * saturate(sb.w * 1.2));
        const float specks = smoothstep(0.45, 0.85, Noise(n * 90.0 + seed * 6.1) * 0.6 + Noise(n * 260.0 + seed * 7.3) * 0.4) * saturate(1.0 - texel * 90.0 * 2.0);
        base = lerp(base, dustCol * 1.1, specks * saturate(sb.w * 2.0));
        base *= 1.0 + sb.w * 0.5 * Fbm(n * 60.0 + seed * 3.1 + 3200.0, 2.0) * saturate(1.0 - texel * 60.0 * 2.0);
        // Polvo de las manchas metido en poros y grietas: encima del velo, para que no se apague.
        base = lerp(base, inkCol * (0.85 + 0.3 * h0), inkAmt * saturate(pores + cracks));
    }
    // El color sigue al relieve: las paredes empinadas (bordes de crater, crestas) dejan ver hielo limpio,
    // mas claro; el grano fino del regolito rompe el tono liso. Es lo que quita el aspecto de plastico.
    const float steep = saturate(length(slope - n * dot(slope, n)) * 3.0);
    base *= (1.0 + 0.08 * steep * rough) * (1.0 + sb.w * Noise(n * 160.0 + seed * 3.7) * saturate(1.0 - texel * 160.0 * 3.0));
    return base;
}

Surface Rock(float3 n, float seed, float detail, float3 dark, float3 light, float3 basalt, float4 shape, float texel, float rainbow, float4 comp, float4 variant) {
    gRays = 0.0;
    gCraterRough = rainbow > 0.5 ? 0.45 : 0.55;   // los crateres de roca son asperos; los de Mercurio, mucho mas
    const float3 p = n * 3.0 + seed;
    const float height = Fbm(p, detail);
    const float grain = Fbm(p * 2.1 + 31.0, detail);
    // Como la Luna: casi un solo tono de gris (el color de los elementos solo la tiñe un poco) y la
    // textura sale del relieve, no de manchas de color. Variacion suave de brillo entre tierras altas
    // (mas claras) y llanuras; el resto lo hacen los crateres, la luz rasante y el grano del regolito.
    const float contrast = 0.30 * shape.w;
    const float tone = Fbm(p, min(detail, 3.0));
    const float3 baseColor = lerp(dark, light, 0.55);
    const float baseLum = dot(baseColor, float3(0.30, 0.59, 0.11));
    // Telurico como Mercurio: conserva el tono de los elementos (gris, pardo, ocre, malva).
    float3 ground = lerp(float3(baseLum, baseLum, baseLum), baseColor, 0.85);
    ground *= 0.86 + 0.28 * smoothstep(-contrast, contrast, tone);
    const float g1 = Noise(n * 70.0 + seed) * saturate(1.0 - texel * 70.0 * 6.0);
    const float g2 = Noise(n * 260.0 + seed * 2.0) * saturate(1.0 - texel * 260.0 * 6.0);
    const float g3 = Noise(n * 900.0 + seed * 3.0) * saturate(1.0 - texel * 900.0 * 6.0);
    ground *= 1.0 + 0.20 * g1 + 0.16 * g2 + 0.12 * g3;
    ground *= 1.45;
    // Variante tipo Marte: los mundos de oxido (peso wOx de la composicion, sin azar) llevan polvo y grandes
    // marcas oscuras de basalto. El color sigue a wOx de forma continua (mars); la forma (llanuras suaves,
    // mas crateres y un gran canon) va con los mundos oxidados: marsShape sube de 0 a 1 entre wOx 0,30 y 0,60, sin saltos. Los demas son lunares.
    // Una variante con paleta propia apaga los tintes de oxido, pero conserva la forma.
    // Bajo un mundo de hielo completo nada de esto se ve: se apaga para no pagar el canon y el oxido.
    const bool sealedIce = smoothstep(0.80, 0.98, shape.y) * (1.0 - rainbow) >= 0.999;
    const float wOx = rainbow > 0.5 || sealedIce ? 0.0 : saturate(comp.x);
    const float marsShape = smoothstep(0.30, 0.60, wOx);
    // Lunar: cuanto pesa el relieve de tipo Luna (ni oxido ni Mercurial). Lleva mas crateres, rayos y menos alisado.
    const float lunar = (1.0 - marsShape) * (1.0 - rainbow);
    const float mars = variant.x > 0.5 ? 0.0 : wOx;
    // Fuera del oxido, el polvo y lo hondo toman el tinte de la propia fila: claro y oscuro.
    const float3 darkHue = lerp(float3(1, 1, 1), dark / max(dot(dark, float3(0.30, 0.59, 0.11)), 1e-3), 0.6);
    const float3 lightTone = light / max(dot(light, float3(0.30, 0.59, 0.11)), 1e-3) * 0.70;
    const float2 canyon = marsShape > 0.0 ? Canyon(n, seed) * marsShape : float2(0, 0);
    // En los mundos rojizos las paredes de los crateres tienen solo una rugosidad ligera.
    if (rainbow < 0.5) gCraterRough = lerp(0.55, 0.18, marsShape);
    // Polvo claro: campo muy suave y de gran escala. Las manchas oscuras no entran en el polvo.
    const float dust = smoothstep(-0.10, 0.28, Fbm(n * 1.5 + seed * 2.0 + 400.0, 2.0));
    if (mars > 0.0) {
        const float dustMix = smoothstep(-0.30, 0.30, Fbm(p * 0.9 + 800.0, 3.0));
        float3 rust = lerp(float3(0.66, 0.34, 0.19), float3(0.90, 0.62, 0.40), dustMix);
        rust *= 0.90 + 0.20 * smoothstep(-0.35, 0.35, Fbm(n * 6.0 + seed * 1.9 + 950.0, 3.0));
        // Marcas oscuras de gran escala (como Syrtis Major): basalto pardo bajo el polvo, de borde definido.
        const float dark = Watercolor(n, seed, smoothstep(0.04, 0.30, -Fbm(p * 0.8 + 1100.0, 3.0) + Fbm(n * 14.0 + seed, 2.0) * 0.05));
        rust = lerp(rust, float3(0.30, 0.17, 0.11), dark * 0.80 * (1.0 - smoothstep(0.00, 0.06, dust)));
        rust *= 1.0 + 0.20 * g1 + 0.16 * g2 + 0.12 * g3;
        ground = lerp(ground, rust, mars);
    }
    // Mercurio en color realzado (como las imagenes de MESSENGER): un tono que va del azul intenso al gris
    // violaceo, al ocre y al oro segun tres escalas de ruido (region, mancha y moteado), asi el color cambia
    // por todas partes y no hay islas de bordes limpios. Lo reciente (rayos y crateres jovenes) va en blanco
    // azulado sobre el azul y en blanco dorado sobre el oro; hay ademas motas pequenas naranjas y azul oscuro.
    float goldMask = 0.0;
    if (rainbow > 0.5) {
        const float warp = Fbm(n * 2.3 + seed * 0.9 + 200.0, 2.0) * 0.30;
        const float f1 = Fbm(n * 1.6 + seed * 0.7 + 410.0 + warp, 3.0);
        const float f2 = Fbm(n * 5.5 + seed * 2.1 + 520.0, 3.0);
        const float f3 = Fbm(n * 17.0 + seed * 3.3 + 640.0, 3.0) * saturate(1.0 - texel * 17.0 * 4.0);
        // comp.y: parte de oro (sale del azufre); comp.z: saturacion del azul (sale del hierro).
        const float t = smoothstep(-0.30, 0.46, f1 * 1.0 + f2 * 0.55 + f3 * 0.40 + (saturate(comp.y) - 0.5) * 0.80);
        const float gm = Fbm(n * 11.0 + seed * 1.7 + 700.0, 3.0);          // moteado propio del oro
        float3 col = lerp(float3(0.20, 0.28, 0.62), float3(0.52, 0.54, 0.74), smoothstep(0.0, 0.36, t));
        col = lerp(col, float3(0.74, 0.65, 0.52) * (0.80 + 0.40 * (gm + 0.5)), smoothstep(0.36, 0.66, t));
        col = lerp(col, lerp(float3(0.80, 0.58, 0.27), float3(0.99, 0.86, 0.50), smoothstep(-0.25, 0.30, gm)) * (0.84 + 0.32 * (gm + 0.5)), smoothstep(0.68, 1.0, t));
        goldMask = smoothstep(0.55, 0.90, t);
        // Manchas azul oscuro de baja reflectancia, donde no hay oro.
        const float lrm = smoothstep(0.12, 0.34, Fbm(n * 2.4 + seed * 1.3 + 300.0, 3.0));
        col = lerp(col, float3(0.15, 0.23, 0.58), lrm * 0.45 * (1.0 - goldMask));
        const float blueSat = lerp(0.25, 1.15, saturate(comp.z));
        col = lerp(col, lerp(dot(col, float3(0.30, 0.55, 0.15)).xxx, col, blueSat), 1.0 - goldMask);
        col *= 0.88 + 0.24 * (f2 + 0.5);
        col *= 1.0 + 0.16 * g1 + 0.12 * g2 + 0.10 * g3;
        col *= (0.80 + 0.40 * baseLum) * 1.12;
        // Motas pequenas, solo de cerca: naranjas sobre el oro y azul oscuro sobre el fondo.
        const float fadeDots = saturate(1.0 - texel * 70.0 * 5.0);
        const float dotsA = smoothstep(0.84, 0.94, Noise(n * 70.0 + seed * 1.3) * 0.5 + 0.5) * fadeDots;
        const float dotsB = smoothstep(0.84, 0.94, Noise(n * 85.0 + seed * 2.9 + 40.0) * 0.5 + 0.5) * fadeDots;
        col = lerp(col, float3(0.97, 0.50, 0.14), dotsA * 0.65 * (0.4 + 0.6 * goldMask));
        col = lerp(col, float3(0.07, 0.12, 0.50), dotsB * 0.60 * (1.0 - goldMask * 0.7));
        ground = col;
    }
    // El canon: suelo oscuro y paredes claras de estratos.
    // Vistos desde arriba los canones son mas claros que su entorno: paredes de polvo y estratos palidos.
    ground *= 1.0 + 0.10 * canyon.y;
    ground = lerp(ground, ground * 1.35 + float3(0.05, 0.035, 0.02), saturate(-canyon.x * 1.8) * 0.8);

    // Mares: grandes llanuras bajas de basalto, lisas y oscuras, con pocos crateres encima.
    const float maria = Watercolor(n, seed * 1.3, smoothstep(0.02, 0.30, -Fbm(n * 1.6 + seed * 1.7, min(detail, 4.0)))) * (1.0 - smoothstep(0.00, 0.06, dust));
    const float3 mariaColor = rainbow > 0.5 ? float3(0.17, 0.25, 0.44) : lerp(basalt, float3(0.30, 0.17, 0.11), mars);
    ground = lerp(ground, mariaColor * (0.90 + grain * 0.2), maria * 0.85 * (1.0 - mars * 0.6));

    // Relieve de fondo: colinas, cordilleras y fracturas, con la pendiente sacada de dos puntos vecinos.
    float3 t1, t2;
    Tangents(n, t1, t2);
    const float e = clamp(texel, 2e-4, 0.01);
    const float lod = clamp(detail - 1.0, 1.0, 7.0);
    const float icy = saturate(shape.y);
    // Mundos rojizos: la rugosidad era enorme y estaba por todas partes. Ahora sus rasgos son mucho mas
    // pequenos (se muestrea el relieve a mayor frecuencia), de menor altura y solo en parches localizados;
    // el resto es llano y lo que se ve son los crateres.
    const float rs = lerp(1.0, 3.2, marsShape);
    const float roughPatch = smoothstep(0.30, 0.62, Fbm(n * 3.5 + seed * 3.1 + 1500.0, 3.0) * 0.5 + 0.5);
    const float marsHills = lerp(1.0, 0.10 + 0.50 * roughPatch, marsShape);
    const float2 r0 = RockRelief(n * rs, seed, lod, icy);
    const float hills = 0.007 * shape.w * (1.0 - maria * 0.30) * marsHills * (1.0 - rainbow * 0.80);   // los mares siguen rugosos: son los borrones lisos
    // Las lunas y enanos con efecto propio (estilo de hielo 5 a 9) llevan poca arruga de roca: en ellos mandan
    // los crateres y su propio relieve; con la arruga entera parecian papel de aluminio.
    const int shapeSlot = clamp(int(variant.x + 0.5), 0, 31) * 2;   // sus parametros de forma en uShape
    const float hillsIce = comp.w > 4.5 ? uShape[shapeSlot + 1].y : 1.0;   // "arruga"
    float3 slope = (t1 * (RockRelief(normalize(n + t1 * e) * rs, seed, lod, icy).x - r0.x) +
                    t2 * (RockRelief(normalize(n + t2 * e) * rs, seed, lod, icy).x - r0.x)) / e * hills / rs * hillsIce;
    float relief = r0.x * hills;
    // Las crestas altas son roca desnuda, mas clara; las fracturas, algo mas oscuras.
    // Color realista junto a las crestas: la roca expuesta de arriba es algo mas clara y gris (sin brillos
    // quemados) y el polvo se acumula en lo hondo, mas oscuro y rojizo. Nada de pintar halos claros.
    {
        const float crest = saturate(r0.x - 0.55);
        const float lumG = dot(ground, float3(0.30, 0.59, 0.11));
        ground = lerp(ground, float3(lumG, lumG * 0.97, lumG * 0.92) * 1.10, crest * 0.40 * (1.0 - rainbow * 0.8));
        ground *= 0.95 + crest * 0.22;
        const float dust = 1.0 - smoothstep(0.20, 0.60, r0.x);
        ground = lerp(ground, ground * lerp(darkHue, float3(1.10, 0.92, 0.80), max(mars, rainbow)) * 0.88, dust * 0.40 * (1.0 - rainbow * 0.8));
    }
    ground = lerp(ground, ground * 0.7, r0.y * 0.5);

    // Crateres en cuatro escalas, de los viejos y grandes a los pequenos y recientes, que se montan
    // encima. Las escalas finas solo aparecen de cerca, cuando caben en pantalla.
    float fresh = 0.0;
    // Muchos mas crateres que antes: la densidad se duplica y se suma una escala nueva, mas fina.
    const float density = shape.x > 0.0 ? saturate(shape.x * 2.4 + 0.22 + 0.30 * marsShape) * (1.0 - maria * 0.40) : 0.0;
    if (density > 0.0) {
        // Cuencas enormes con borde levantado, como los mares y circos lunares.
        const float sc = rainbow > 0.5 ? 0.62 : 1.0;   // Mercurial: cráteres mas grandes
        CraterLayer(n, 1.1 * sc, seed * 1.5 + float3(6.0, 3.0, 8.0), density * 0.8, 1.0, relief, slope, fresh);
        CraterLayer(n, 3.0 * sc, seed + float3(1.3, 7.1, 4.2), density * 0.7, 1.0, relief, slope, fresh);
        CraterLayer(n, 7.0 * sc, seed * 2.0 + float3(5.0, 2.0, 9.0), density * 0.9, 1.0, relief, slope, fresh);
        // Mas cantidad: capas intermedias de cráteres grandes y medianos, que se suman a las demas. Los
        // oxidados y Mercurial las llevan enteras; los lunares, a algo mas de la mitad (tierras altas
        // muy craterizadas, pero sin tapar los mares).
        const float extra = max(max(rainbow, marsShape), 0.60 * lunar);
        if (extra > 0.0) {
            CraterLayer(n, 1.9, seed * 1.3 + float3(3.0, 8.0, 2.0), density * extra, 1.0, relief, slope, fresh);
            CraterLayer(n, 4.6, seed * 1.7 + float3(9.0, 4.0, 7.0), density * extra, 1.0, relief, slope, fresh);
            CraterLayer(n, 11.0, seed * 2.3 + float3(2.0, 5.0, 6.0), density * extra, 1.0, relief, slope, fresh);
        }
        if (detail > 3.0) {
            float h = relief, f = fresh;
            float3 g = slope;
            CraterLayer(n, 17.0 * sc, seed * 3.0 + float3(8.0, 1.0, 3.0), density, 1.0, h, g, f);
            const float fade = saturate(detail - 3.0);
            relief = lerp(relief, h, fade);
            slope = lerp(slope, g, fade);
            fresh = lerp(fresh, f, fade);
        }
        if (detail > 5.0) {
            float h = relief, f = fresh;
            float3 g = slope;
            CraterLayer(n, 41.0 * sc, seed * 5.0 + float3(2.0, 6.0, 1.0), density, 1.0, h, g, f);
            const float fade = saturate(detail - 5.0);
            slope = lerp(slope, g, fade);
            fresh = lerp(fresh, f, fade);
        }
        if (detail > 6.5) {
            float h = relief, f = fresh;
            float3 g = slope;
            CraterLayer(n, 97.0 * sc, seed * 7.0 + float3(4.0, 9.0, 6.0), density, 1.0, h, g, f);
            const float fade = saturate(detail - 6.5);
            slope = lerp(slope, g, fade);
            fresh = lerp(fresh, f, fade);
        }
    }
    if (rainbow > 0.5) {
        RayLayer(n, 2.4, seed * 1.9 + float3(4.0, 1.0, 7.0), 0.55, slope, fresh);
        RayLayer(n, 3.6, seed * 2.7 + float3(1.0, 8.0, 3.0), 0.45, slope, fresh);
    } else if (lunar > 0.0 && shape.x > 0.0) {
        // Lunares: unos pocos crateres jovenes con rayos claros, como Tycho o Copernico.
        RayLayer(n, 2.4, seed * 1.9 + float3(4.0, 1.0, 7.0), 0.30 * lunar, slope, fresh);
    }
    // Lo reciente es mas claro: la roca molida aun no se ha oscurecido al sol.
    ground *= 1.0 + fresh * (0.35 + 0.25 * lunar);
    // Lo reciente: solo el fondo y el borde de los crateres jovenes se aclaran (sin halos anchos), y de ellos
    // salen rayos de un azul claro saturado.
    const float3 brightCol = lerp(float3(0.62, 0.86, 1.0), float3(1.0, 0.92, 0.58), goldMask);
    ground = lerp(ground, brightCol, rainbow * smoothstep(0.22, 0.70, fresh) * 0.90);
    ground = lerp(ground, lerp(brightCol, float3(1, 1, 1), 0.35), rainbow * saturate(gRays) * 0.75);
    ground = lerp(ground, ground * 1.30 + 0.04, lunar * saturate(gRays) * 0.45);   // rayos lunares: roca molida mas clara, del mismo tono
    {
        const float lumS = dot(ground, float3(0.30, 0.59, 0.11));
        ground = max(lerp(float3(lumS, lumS, lumS), ground, 1.0 + 0.12 * rainbow + (0.35 - 0.24 * mars) * (1.0 - rainbow)), 0.0);   // rocosos: colores mas saturados
    }
    // Tres tonos con sentido, como en un mundo real: zonas de polvo claro (color apagado y palido, con
    // pequenas formas oscuras dentro), zonas de roca naranja intensa y, solo junto a estas, las grandes
    // manchas oscuras. Las transiciones son anchas y suaves: nada de manchas sueltas.
    {
        const float3 dustTone = lerp(lightTone, float3(0.86, 0.66, 0.50), mars);
        const float lumR = dot(ground, float3(0.30, 0.59, 0.11));
        const float3 paled = lerp(float3(lumR, lumR, lumR), ground, 0.55) * 1.12 + 0.03;
        const float3 dusty = lerp(paled, dustTone * (0.55 + lumR), 0.35);
        ground = lerp(ground, dusty, smoothstep(0.30, 0.75, dust) * 0.80 * (1.0 - rainbow) * (1.0 - 0.45 * lunar));   // entre el polvo y las manchas grandes queda siempre una franja naranja
        // Naranja intenso donde casi no hay polvo.
        const float intense = (1.0 - smoothstep(0.15, 0.50, dust)) * (1.0 - maria);
        // Solo el naranja intenso se apaga: se desatura un poco.
        const float intLum = dot(ground, float3(0.30, 0.59, 0.11));
        ground = lerp(ground, lerp(float3(intLum, intLum, intLum), ground, 0.82), intense * (1.0 - rainbow));
        // Pequenas formas oscuras dentro del polvo (y lejos de las manchas grandes).
        const float tiny = smoothstep(0.76, 0.86, Fbm(n * 48.0 + seed * 4.0 + 700.0, 3.0) * 0.5 + 0.5 + 0.12 * Noise(n * 110.0 + seed))
                         * smoothstep(0.55, 0.80, dust) * (1.0 - maria);
        ground *= 1.0 - 0.30 * tiny * (1.0 - rainbow);
        const float smoothZone = smoothstep(-0.12, 0.28, Fbm(n * 2.6 + seed * 7.0 + 600.0, 3.0));
        // Los lunares se alisan menos: sus crateres y crestas son la textura.
        slope *= lerp(lerp(0.12, 0.60, lunar), lerp(0.70, 1.10, lunar), smoothZone) * 0.55;
    }
    slope *= lerp(1.15, 1.0, rainbow);  // las paredes de un crater y las crestas, algo exageradas: la luz rasante hace la textura
    if (marsShape > 0.0 && canyon.x != 0.0) {   // fuera del canon su pendiente es cero
        const float ce = clamp(texel * 1.5, 3e-4, 0.006);
        const float c0 = canyon.x;
        const float c1 = Canyon(normalize(n + t1 * ce), seed).x * marsShape;
        const float c2 = Canyon(normalize(n + t2 * ce), seed).x * marsShape;
        slope += (t1 * (c1 - c0) + t2 * (c2 - c0)) / ce * 0.005;
    }
    // Micro relieve de grava y roca partida: rompe el brillo liso de plastico. Entra de cerca.
    {
        const float em = clamp(texel * 1.5, 4e-4, 0.004);
        const float fa = saturate(1.0 - texel * 90.0 * 5.0), fb = saturate(1.0 - texel * 320.0 * 5.0);
        if (fa > 0.0) {
            const float3 mq = n * 90.0 + seed * 1.7;
            const float m0 = Noise(mq) * fa + Noise(n * 320.0 + seed) * 0.5 * fb;
            const float m1 = Noise(mq + t1 * em * 90.0) * fa + Noise(n * 320.0 + seed + t1 * em * 320.0) * 0.5 * fb;
            const float m2 = Noise(mq + t2 * em * 90.0) * fa + Noise(n * 320.0 + seed + t2 * em * 320.0) * 0.5 * fb;
            slope += (t1 * (m1 - m0) + t2 * (m2 - m0)) / em * 0.0016 * (1.0 - maria * 0.2) * (1.0 - rainbow * 0.75);
        }
    }

    // Hielo: casi blanco, con las fracturas teñidas de azul, donde aflora hielo limpio.
    const float ice = IceMask(n, height, shape.y);
    float3 frost = float3(0.86, 0.89, 0.92) * (0.88 + grain * 0.18);
    frost = lerp(frost, float3(0.52, 0.70, 0.78), saturate(r0.y * 1.3));
    // Mundo de hielo (cubierto por completo): dos variantes por semilla, casi lisas. Los oceanos helados y los
    // continentes helados son variantes de la tabla (PlanetColor.cpp) y se dibujan con el sombreador terrestre.
    //  1 tipo Pluton: llanuras crema, regiones pardo-rojizas y tierras altas blanco-azuladas con cráteres;
    //  2 tipo Europa: blanco crema con manchas ocres y una red de fracturas pardas muy finas.
    const float iceWorld = smoothstep(0.80, 0.98, shape.y) * (1.0 - rainbow);
    float iceRough = 0.10;
    float iceGain = 1.0;
    float iceGlow = 0.0;
    if (iceWorld > 0.0) {
        // comp.w = 4: estilo Pluton con la paleta de la variante (a tolinas, b manchas, c llanuras).
        const bool paletteIce = comp.w > 3.5;
        // El tercio que antes era oceano helado se reparte entre los dos; los demas no cambian.
        const float styleRoll = Hash(int3(int(seed * 29.0), 3, 8));
        const int styleOld = min(int(styleRoll * 3.0), 2);
        // comp.w = 1 a 3: lo elige la composicion (IceStyleOf): 1 Pluton, 2 Europa, 3 hielo sucio.
        const int compStyle = int(comp.w + 0.5);
        const int variant = paletteIce ? 1 : (compStyle >= 1 && compStyle <= 3) ? compStyle : (styleOld == 0 ? 1 + min(int(styleRoll * 6.0), 1) : styleOld);
        // comp.w = 5 a 9: un efecto propio de luna o enano helado (IceVariant).
        const int iceEffect = comp.w > 4.5 ? int(comp.w + 0.5) - 5 : -1;
        const float lowN = Fbm(n * 1.4 + seed * 1.3 + 1300.0, 3.0);
        const float midN = Fbm(n * 3.3 + seed * 2.1 + 1350.0, 3.0);
        const float fineGrain = Noise(n * 210.0 + seed) * saturate(1.0 - texel * 210.0 * 5.0) + Noise(n * 70.0 + seed * 2.0) * saturate(1.0 - texel * 70.0 * 5.0);
        float3 base;
        if (iceEffect >= 0) {
            // En el sombreador de roca, light es el color medio de la fila y basalt el claro.
            base = IceVariant(iceEffect, n, seed, dark, light, basalt, texel, fresh, uShape[shapeSlot], uShape[shapeSlot + 1], iceRough, slope);
        } else if (variant == 1) {
            // Tipo Pluton.
            // Suelo de tolinas con las manchas de Marte: polvo que va del tono medio al claro de la fila, brillo
            // que cambia a varias escalas y marcas oscuras de gran escala (como Syrtis Major) de borde de
            // acuarela (Watercolor). El hielo es solo lo blanco: casquetes y parches, tambien con Watercolor,
            // como los mares de la Luna pero claros. Con paleta (enanos), la fila da los colores.
            const float3 tholin = paletteIce ? dark : float3(0.40, 0.16, 0.12);
            const float3 gold = paletteIce ? light : float3(0.83, 0.60, 0.32);
            const float3 dustCol = paletteIce ? basalt : float3(0.90, 0.66, 0.44);
            const float3 iceWhite = float3(0.90, 0.91, 0.93) * (0.95 + 0.08 * midN);
            const float dustMix = smoothstep(-0.30, 0.30, Fbm(n * 0.9 + seed * 1.1 + 800.0, 3.0));
            base = lerp(gold, dustCol, dustMix * 0.7);
            base *= 0.90 + 0.20 * smoothstep(-0.35, 0.35, Fbm(n * 6.0 + seed * 1.9 + 950.0, 3.0));
            const float darkMark = Watercolor(n, seed, smoothstep(0.04, 0.30, -Fbm(n * 0.8 + seed * 1.5 + 1100.0, 3.0) + Fbm(n * 14.0 + seed, 2.0) * 0.05));
            base = lerp(base, tholin, darkMark * 0.80);
            const float g1 = Fbm(n * 24.0 + seed * 2.3 + 1170.0, 2.0) * saturate(1.0 - texel * 24.0 * 4.0);
            const float g2 = Noise(n * 64.0 + seed * 3.1) * saturate(1.0 - texel * 64.0 * 4.0);
            base *= 1.0 + 0.20 * g1 + 0.14 * g2;
            // Rojo mas saturado: se aleja del gris de su propio brillo.
            base = max(lerp(dot(base, float3(0.30, 0.55, 0.15)).xxx, base, 1.45), 0.0);
            // Una gran isla de tolinas muy saturada (como Cthulhu en Pluton), centrada en el ecuador a una
            // longitud al azar y de unos 60 grados de radio, con el borde roto por ruido.
            const int islandKey = int(seed * 97.0);
            const float islandLon = Hash(int3(islandKey, 1, 401)) * 6.2831853;
            const float islandLat = (Hash(int3(islandKey, 2, 403)) - 0.5) * 0.30;
            const float3 islandAt = float3(cos(islandLon) * cos(islandLat), sin(islandLat), sin(islandLon) * cos(islandLat));
            const float islandSize = 0.85;
            const float islandField = (islandSize - acos(clamp(dot(n, islandAt), -1.0, 1.0))) / islandSize
                                    + 0.45 * Fbm(n * 1.8 + seed * 3.7 + 1260.0, 4.0) + 0.05 * Fbm(n * 14.0 + seed + 1230.0, 2.0);
            // Manchas menores: solo en la franja central del planeta, nunca hacia los polos.
            const float spotField = Fbm(n * 1.3 + seed * 2.9 + 1200.0, 4.0) - 0.90 * (abs(n.y) - 0.35) + Fbm(n * 14.0 + seed + 1230.0, 2.0) * 0.05;
            // Nucleo denso que se degrada poco a poco hacia el borde (rampa ancha), con granulado de acuarela.
            const float islandRamp = smoothstep(0.0, 0.45, islandField);
            const float spotRamp = smoothstep(0.08, 0.40, spotField);
            const float redRamp = max(islandRamp, spotRamp);
            const float redMask = max(saturate(Watercolor(n, seed * 1.7, spotRamp) * (0.55 + 0.45 * spotRamp) * 1.3), islandRamp * (0.80 + 0.20 * Watercolor(n, seed * 1.7, islandRamp)));
            // Paleta naranja o roja: se mira el tono del color claro de la fila (verde/rojo); vale igual en sRGB y
            // en lineal (enano pardo D9B49A: 0,83; enano muy rojo A84A2E: 0,44).
            // Sin paleta (Pluton que no es enano) no hay variante que mirar: queda como la roja, sin isla azul.
            const float orange = paletteIce ? smoothstep(0.50, 0.60, basalt.g / max(basalt.r, 1e-3)) : 0.0;
            // La naranja, algo mas rojiza.
            base *= lerp(float3(1.0, 1.0, 1.0), float3(1.04, 0.86, 0.80), orange);
            // La isla, mas saturada y mas oscura hacia el centro. Con la paleta roja, mas opaca: menos saturada
            // y algo mas apagada, que el rojo intenso no brille como pintura.
            const float3 lum = dot(base, float3(0.30, 0.55, 0.15)).xxx;
            const float islandSat = lerp(1.20, 1.60, orange);
            base = lerp(base, max(lerp(lum, base, islandSat), 0.0) * lerp(1.0, 0.70, smoothstep(0.3, 0.9, islandField)) * lerp(0.85, 1.0, orange), islandRamp);
            base = lerp(iceWhite, base, redMask);
            // Con la paleta naranja, una segunda isla azul marino intenso, de forma parecida y algo menor, en
            // otra longitud del ecuador (a mas de 100 grados de la roja).
            float blueMask = 0.0;
            if (orange > 0.0) {
                const float blueLon = islandLon + 3.1415927 * (0.6 + 0.8 * Hash(int3(islandKey, 5, 409)));
                const float blueLat = (Hash(int3(islandKey, 6, 411)) - 0.5) * 0.40;
                const float3 blueAt = float3(cos(blueLon) * cos(blueLat), sin(blueLat), sin(blueLon) * cos(blueLat));
                const float blueSize = 0.60;
                const float blueField = (blueSize - acos(clamp(dot(n, blueAt), -1.0, 1.0))) / blueSize
                                      + 0.45 * Fbm(n * 1.8 + seed * 4.3 + 1290.0, 4.0) + 0.05 * Fbm(n * 14.0 + seed + 1300.0, 2.0);
                const float blueRamp = smoothstep(0.0, 0.45, blueField);
                blueMask = blueRamp * (0.80 + 0.20 * Watercolor(n, seed * 2.3, blueRamp)) * orange;
                const float3 navy = float3(0.05, 0.10, 0.34) * (0.85 + 0.30 * smoothstep(-0.35, 0.35, Fbm(n * 6.0 + seed * 2.2 + 1320.0, 3.0)))
                                  * (1.0 + 0.20 * g1 + 0.14 * g2) * lerp(1.0, 0.75, smoothstep(0.3, 0.9, blueField));
                base = lerp(base, navy, blueMask);
            }
            // Polvo rojo en la porosidad: junto a las manchas (y solo ahi), las zonas mas bajas del relieve
            // (llanuras hundidas y poros finos) guardan polvo de tolinas.
            const float near = smoothstep(-0.18, 0.0, max(islandField, (spotField - 0.08) * 1.4)) * (1.0 - redMask);
            const float lowGround = smoothstep(-0.04, -0.20, height);
            const float pores = smoothstep(0.10, 0.35, -ConcreteHeight(n, seed, texel));
            const float dustIn = near * saturate(lowGround * 0.8 + pores * 0.7) * (1.0 - blueMask);
            const float3 dustRed = max(lerp(lum, gold, 1.6), 0.0) * 0.95;
            base = lerp(base, dustRed, dustIn * 0.75);
            const float clean = 1.0 - max(max(redMask, blueMask), dustIn * 0.6);
            const float pits = smoothstep(0.56, 0.68, Fbm(n * 38.0 + seed * 5.0 + 1440.0, 3.0) * 0.5 + 0.5) * clean * saturate(1.0 - texel * 38.0 * 5.0);
            base = lerp(base, base * 0.80, pits * 0.5);
            iceRough = lerp(0.50, 0.12, clean);
        } else if (variant == 3) {
            // Hielo sucio (tipo Calisto): hielo mezclado con polvo de carbono, gris pardo oscuro y viejo, con el
            // relieve de crateres de la roca entero. Lo unico claro son los crateres jovenes, que sacan hielo
            // limpio, y un moteado de motas blancas de hielo en las crestas.
            const float3 soot = float3(0.36, 0.34, 0.315);
            const float3 dusk = float3(0.58, 0.55, 0.51);
            base = lerp(soot, dusk, smoothstep(-0.35, 0.35, lowN + 0.45 * midN));
            // Llanuras algo pardas, de borde difuso.
            base = lerp(base, float3(0.39, 0.33, 0.27), smoothstep(0.05, 0.50, Fbm(n * 2.0 + seed * 1.9 + 1390.0, 3.0)) * 0.40);
            const float knobs = smoothstep(0.60, 0.74, Fbm(n * 30.0 + seed * 4.1 + 1460.0, 3.0) * 0.5 + 0.5) * saturate(1.0 - texel * 30.0 * 5.0);
            const float young = smoothstep(0.35, 0.90, fresh);
            base = lerp(base, float3(0.82, 0.82, 0.80), saturate(young * 0.75 + knobs * 0.45));
            iceRough = 0.60;
        } else {
            // Tipo Europa (como las fotos de Galileo y Juno): hielo blanco gris azulado con grandes regiones
            // pardo rojizas de grano moteado (como piedra vista de lejos) y una red de lineae: arcos finos
            // pardo rojizos de todas las longitudes y direcciones que se cruzan al azar, mas densos y mas
            // oscuros dentro de lo pardo. Las grandes son dobles crestas (borde oscuro, centro mas claro).
            // Casi liso, como en las fotos: el relieve heredado de la roca (colinas, crateres, grava) se queda
            // en un quinto y lo que se ve es el color; solo las dobles crestas y las llanuras estriadas marcan.
            slope *= 0.20;
            iceRough = 0.55;
            iceGain = 1.0;
            iceGlow = 0.02;
            // Hielo: blanco grisaceo, algo azul hacia los polos y con un velo verdoso suave en otras zonas.
            const float3 iceA = float3(0.90, 0.88, 0.83);
            const float3 iceB = float3(0.74, 0.81, 0.90);
            base = lerp(iceA, iceB, saturate(smoothstep(-0.15, 0.40, midN) * 0.6 + abs(n.y) * 0.35));
            // Velo pardo claro de gran escala: casi ningun sitio queda blanco puro.
            base = lerp(base, float3(0.84, 0.74, 0.60), smoothstep(-0.05, 0.45, lowN) * 0.40);
            // Regiones pardas: grandes, de borde muy difuso, y dentro un moteado de piedra a varias escalas
            // (manchas, grumos y grano), no un color liso.
            const float region = smoothstep(-0.32, 0.22, Fbm(n * 0.85 + seed * 2.3 + 1380.0, 4.0) + 0.25 * lowN);
            const float blotch = Fbm(n * 7.0 + seed * 3.1 + 1520.0, 3.0);
            const float clumps = Fbm(n * 22.0 + seed * 1.7 + 1580.0, 3.0) * saturate(1.0 - texel * 22.0 * 4.0);
            const float grit = Noise(n * 80.0 + seed * 5.0) * saturate(1.0 - texel * 80.0 * 5.0)
                             + 0.6 * Noise(n * 230.0 + seed * 7.0) * saturate(1.0 - texel * 230.0 * 5.0);
            // Grano de piedra: puntos oscuros pequenos y apretados dentro de lo pardo (las fotos de Galileo).
            const float pits = smoothstep(0.15, 0.55, Noise(n * 48.0 + seed * 2.0) + 0.5 * Noise(n * 130.0 + seed)) * saturate(1.0 - texel * 48.0 * 4.0);
            const float stone = saturate(region * (0.50 + 0.8 * blotch + 0.50 * clumps + 0.30 * grit + 0.35 * pits));
            const float3 brown = lerp(float3(0.70, 0.48, 0.32), float3(0.56, 0.31, 0.17), smoothstep(0.2, 0.9, stone));
            base = lerp(base, brown, saturate(stone * 0.90));
            // Fuera de lo pardo tambien hay grano suave y motas pardas sueltas.
            base *= 1.0 + 0.05 * grit;
            const float freckle = smoothstep(0.55, 0.75, clumps + 0.3 * grit) * (1.0 - region);
            base = lerp(base, brown * 1.05, freckle * 0.35);

            // Lineae en forma de raices (EuropaRoots): troncos que serpentean, ramas y raicillas que se afinan.
            // De cerca el borde se quiebra: se mide la distancia desde un punto algo desplazado por ruido.
            const float ridgeFade = saturate(1.0 - texel * 160.0);
            const float wobbleFine = saturate(1.0 - texel * 55.0 * 4.0);
            const float3 warpQ = float3(Noise(n * 9.0 + seed * 1.3 + 1420.0), Noise(n * 9.0 + seed * 1.3 + 1451.0), Noise(n * 9.0 + seed * 1.3 + 1487.0)) * 0.006
                               + float3(Noise(n * 55.0 + seed * 3.7), Noise(n * 55.0 + seed * 3.7 + 21.0), Noise(n * 55.0 + seed * 3.7 + 43.0)) * (0.0015 * wobbleFine);
            RootAcc roots = (RootAcc)0;
            // De cerca, la rejilla precalculada (los mismos tramos); de lejos o sin ella, el paseo entero.
            if (gUseRootGrid > 0.5) EuropaRootsGrid(n, normalize(n + warpQ), texel, 0.45 + 0.55 * region, roots);
            else EuropaRoots(n, normalize(n + warpQ), seed, texel, 0.45 + 0.55 * region, roots);
            float lineDark = roots.dark, crest = roots.crest, halo = roots.halo;
            float3 ridgeSlope = roots.ridge;
            // De cerca: llanuras estriadas (ridged plains), surcos finos paralelos cuya direccion gira despacio
            // por zonas, como en las fotos cercanas de Galileo. Dos escalas que entran al resolverlas el pixel.
            float3 ridgedSlope = float3(0, 0, 0);
            const float plainFade = saturate(2.0 - texel * 700.0);
            if (plainFade > 0.0) {
                const float3 dq = n * 2.2 + seed * 3.3;
                const float3 dirA = normalize(float3(Noise(dq + 11.0), Noise(dq + 47.0), Noise(dq + 83.0)) + 1e-3);
                const float patch = smoothstep(-0.10, 0.25, Noise(n * 5.0 + seed * 1.9 + 600.0));
                const float3 tA = dirA - n * dot(n, dirA);          // parte tangente: si es corta, no hay surcos
                const float lenA = smoothstep(0.45, 0.75, length(tA));   // sin la diana donde dirA mira de frente
                const float amount = patch * lenA;
                // Ruido estirado: rapido a lo largo de dirA y lento en lo demas, asi salen vetas de separacion,
                // grosor y largo irregulares; con el valor absoluto quedan crestas finas.
                const float3 qa = n * 8.0 + dirA * (dot(n, dirA) * 150.0) + seed * 5.3;
                const float va = abs(Noise(qa));
                const float ra = 1.0 - va;
                const float fineFade = saturate(2.0 - texel * 900.0);
                const float3 qb = n * 22.0 + dirA * (dot(n, dirA) * 430.0) + seed * 6.1 + 70.0;
                const float rb = (1.0 - abs(Noise(qb))) * fineFade;
                const float ridges = smoothstep(0.70, 0.97, ra) * plainFade + 0.7 * smoothstep(0.72, 0.97, rb);
                const float grooves = smoothstep(0.75, 1.0, va) * plainFade;   // valles entre vetas
                base *= 1.0 + (0.05 * ridges - 0.04 * grooves) * amount;
                lineDark = max(lineDark, ridges * 0.16 * amount * (0.4 + 0.6 * region));
                // Pendiente: diferencia finita de la veta gruesa a lo largo de la parte tangente de dirA.
                if (amount > 0.0 && texel < 0.003) {
                    const float3 tn = tA / max(length(tA), 1e-4);
                    const float e = 0.0012;
                    const float3 n2 = n + tn * e;
                    const float ra2 = 1.0 - abs(Noise(n2 * 8.0 + dirA * (dot(n2, dirA) * 150.0) + seed * 5.3));
                    ridgedSlope = tn * ((ra2 - ra) / e) * plainFade * amount * 0.0004;
                }
            }
            const float3 lineCol = lerp(float3(0.56, 0.36, 0.25), float3(0.48, 0.27, 0.17), region);
            base = lerp(base, float3(0.66, 0.42, 0.26), saturate(halo) * 0.60);
            base = lerp(base, lineCol, saturate(lineDark));
            base = lerp(base, float3(0.80, 0.74, 0.68), crest * 0.55);   // centro mas claro de la doble cresta
            // Relieve: las crestas grandes se levantan, y lomas suaves de hielo partido de cerca.
            slope += ridgeSlope * ridgeFade * 0.00012 + ridgedSlope;
            {
                const float em = clamp(texel * 1.5, 4e-4, 0.004);
                const float fa = saturate(1.0 - texel * 45.0 * 5.0), fb = saturate(1.0 - texel * 160.0 * 5.0);
                if (fa > 0.0) {
                    const float3 hq = n * 45.0 + seed * 2.9;
                    const float g0 = Noise(hq) * fa + Noise(n * 160.0 + seed) * 0.4 * fb;
                    const float g1 = Noise(hq + t1 * em * 45.0) * fa + Noise(n * 160.0 + seed + t1 * em * 160.0) * 0.4 * fb;
                    const float g2 = Noise(hq + t2 * em * 45.0) * fa + Noise(n * 160.0 + seed + t2 * em * 160.0) * 0.4 * fb;
                    slope += (t1 * (g1 - g0) + t2 * (g2 - g0)) / em * 0.0007;
                }
            }
            // Crateres: los jovenes, algo mas claros y con un poco de pardo alrededor.
            base = lerp(base, float3(0.62, 0.45, 0.34), smoothstep(0.45, 0.95, fresh) * 0.35);
        }
        base *= 1.0 + 0.12 * fineGrain;
        frost = lerp(frost, base, iceWorld);
    }
    Surface s = MakeSurface(lerp(ground, frost, ice) * lerp(1.0, iceGain, ice * iceWorld));
    s.emission = frost * (iceGlow * ice * iceWorld);
    s.slope = slope * lerp(1.0 - ice * 0.35, iceRough, ice * iceWorld);
    return s;
}

// Coordenadas de la textura horneada para una direccion del cuerpo (la inversa de PSSphereBake).
float2 BakeUv(float3 n) {
    return float2(atan2(n.z, n.x) * (1.0 / 6.2831853) + 0.5, 0.5 - asin(clamp(n.y, -1.0, 1.0)) * (1.0 / 3.1415927));
}

// La superficie leida de la textura horneada en vez de calcular el ruido: lo que hace rapido el dibujo de
// un planeta que llena la pantalla. bake: capa + 1, ancho, alto. De muy cerca, cuando un pixel es mas fino
// que un texel, se suma un grano barato para que no se vea borroso.
Surface BakedSurface(float3 n, float4 bake, float texel, bool terran, float seed) {
    const float3 uvw = float3(BakeUv(n), bake.x - 1.0);
    const float texelsPerPixel = texel * bake.z * (1.0 / 3.1415927);   // radianes por pixel / radianes por texel
    const float lod = max(log2(max(texelsPerPixel, 1e-4)), 0.0);
    const float4 c = gBakeColor.SampleLevel(gBakeColorSampler, uvw, lod);
    const float2 sl = gBakeSlope.SampleLevel(gBakeSlopeSampler, uvw, lod).xy;
    float3 t1, t2;
    Tangents(n, t1, t2);
    Surface s = MakeSurface(c.rgb * 2.0);
    s.slope = t1 * sl.x + t2 * sl.y;
    if (terran) s.gloss = c.a;
    else s.emission = s.albedo * c.a;
    const float magnify = saturate(1.0 - texelsPerPixel);
    if (magnify > 0.0) {
        const float freq = bake.z * 0.64;   // dos ondulaciones por texel
        const float e = 0.35 / freq;
        const float g0 = Noise(n * freq + seed), g1 = Noise((n + t1 * e) * freq + seed), g2 = Noise((n + t2 * e) * freq + seed);
        s.albedo *= 1.0 + 0.05 * g0 * magnify * (1.0 - s.gloss);
        s.slope += (t1 * (g1 - g0) + t2 * (g2 - g0)) / e * (0.05 / freq) * magnify * (1.0 - s.gloss);   // suave: solo rompe lo liso
    }
    return s;
}

// La superficie leida de la baldosa local, si n cae dentro (devuelve false si no). Como BakedSurface: con
// mipmaps segun cuantos texeles caben en un pixel y, si un pixel es mas fino que un texel, un grano barato.
bool LocalSurface(float3 n, float texel, bool terran, float seed, out Surface s) {
    s = MakeSurface(float3(0, 0, 0));
    const float h = uLocalCenter.w;
    const float cz = dot(n, uLocalCenter.xyz);
    if (cz < 0.05) return false;
    const float2 xy = float2(dot(n, uLocalT1.xyz), dot(n, uLocalT2.xyz)) / cz;
    if (abs(xy.x) > h || abs(xy.y) > h) return false;
    // En la proyeccion gnomonica un texel del plano mide (2h / lado) por cos^2 en la esfera.
    const float texelAngle = 2.0 * h / uLocalT2.w * cz * cz;
    const float texelsPerPixel = texel / texelAngle;
    const float lod = max(log2(max(texelsPerPixel, 1e-4)), 0.0);
    const float3 uvw = float3(xy / h * 0.5 + 0.5, uLocalT1.w);
    const float4 c = gLocalColor.SampleLevel(gLocalColorSampler, uvw, lod);
    const float2 sl = gLocalSlope.SampleLevel(gLocalSlopeSampler, uvw, lod).xy;
    float3 t1, t2;
    Tangents(n, t1, t2);
    s = MakeSurface(c.rgb * 2.0);
    s.slope = t1 * sl.x + t2 * sl.y;
    if (terran) s.gloss = c.a;
    else s.emission = s.albedo * c.a;
    const float magnify = saturate(1.0 - texelsPerPixel);
    if (magnify > 0.0) {
        const float freq = 2.0 / texelAngle;   // dos ondulaciones por texel
        const float e = 0.35 / freq;
        const float g0 = Noise(n * freq + seed), g1 = Noise((n + t1 * e) * freq + seed), g2 = Noise((n + t2 * e) * freq + seed);
        s.albedo *= 1.0 + 0.05 * g0 * magnify * (1.0 - s.gloss);
        s.slope += (t1 * (g1 - g0) + t2 * (g2 - g0)) / e * (0.05 / freq) * magnify * (1.0 - s.gloss);
    }
    return true;
}

float3 RotateByQuat(float4 q, float3 v) {
    return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v);
}

// Celdas de conveccion: distancia al centro mas cercano (x) y al segundo (y). Los centros se mecen
// despacio, asi los granulos hierven sin desplazarse.
float2 StarCells(float3 p, float time, int salt) {
    // Las 27 celdas vecinas: con menos, el segundo centro mas cercano salta y quedan costuras rectas.
    const int3 start = int3(floor(p)) - 1;
    float2 f = float2(9.0, 9.0);
    [loop] for (int k = 0; k < 27; ++k) {
        const int j = (k + 13) % 27;  // primero la celda propia: asi se descartan antes las lejanas
        const int3 c = start + int3(j % 3, (j / 3) % 3, j / 9);
        // Si ni el punto mas proximo donde puede estar su centro mejora lo hallado, no se calcula.
        const float3 away = max(max(float3(c) + 0.14 - p, p - float3(c) - 0.86), 0.0);
        if (dot(away, away) >= f.y * f.y) continue;
        // Un solo calculo de azar por celda que da los tres numeros.
        uint3 q = uint3(c + salt) * 1664525u + 1013904223u;
        q.x += q.y * q.z;
        q.y += q.z * q.x;
        q.z += q.x * q.y;
        q ^= q >> 16;
        q.x += q.y * q.z;
        q.y += q.z * q.x;
        q.z += q.x * q.y;
        const float3 h = float3(q) * (1.0 / 4294967296.0);
        const float3 centre = float3(c) + 0.5 + 0.36 * sin(time * (0.5 + h.zxy) + h * 6.2831853);
        const float d = length(p - centre);
        if (d < f.x) f = float2(d, f.x);
        else if (d < f.y) f.y = d;
    }
    return f;
}

// Fotosfera: granulos (celdas calientes separadas por carriles oscuros) sobre otras celdas mayores,
// grupos de manchas con umbra y penumbra, faculas junto a ellas y hacia el borde, y el oscurecimiento
// del borde, que ademas enrojece.
float3 StarSurface(float3 n, float seed, float detail, float mu, float3 body, float3 hot, float texel) {
    const float t = uTime;
    const float3 flow = float3(t * 0.004, t * -0.003, t * 0.0035);
    const int key = int(seed * 131.0);

    const float currents = Fbm(n * 2.6 - flow + seed * 2.0, 4.0);
    const float3 warp = float3(Fbm(n * 11.0 + flow + seed, 3.0), Fbm(n * 11.0 - flow + seed + 7.3, 3.0), Fbm(n * 11.0 + seed + 13.9, 3.0));

    // Cada tamano de celda se apaga cuando deja de caber en pantalla (menos de unos pocos pixeles).
    float heat = 0.43 + currents * 0.30;
    const float superShow = saturate(1.6 - texel * 16.0 * 3.0);
    if (superShow > 0.0) {
        const float2 s = StarCells(n * 16.0 + warp * 1.3 + seed, t * 0.12, key);
        heat += (smoothstep(0.02, 0.45, s.y - s.x) - 0.55) * 0.22 * superShow;
    }
    const float grainShow = saturate(1.6 - texel * 55.0 * 2.6);
    if (grainShow > 0.0) {
        const float2 g = StarCells(n * 55.0 + warp * 2.2 + seed * 3.0, t * 0.5, key + 101);
        const float lane = smoothstep(0.02, 0.30, g.y - g.x);
        heat += (lane - 0.62) * 0.23 * grainShow + (0.45 - g.x) * 0.12 * grainShow;
    }
    const float fineShow = saturate(1.6 - texel * 150.0 * 2.6);
    if (fineShow > 0.0) heat += Fbm(n * 150.0 + flow * 20.0 + warp * 3.0 + seed, 2.0) * 0.20 * fineShow;
    // Moteado medio, visible tambien de lejos.
    heat += Fbm(n * 28.0 + flow * 6.0 + warp * 1.5 + seed * 4.0, min(detail, 4.0)) * 0.26;

    // Remolinos de plasma: masas calientes y frias arrastradas por el campo magnetico, con hilos
    // brillantes que serpentean dentro de las calientes.
    const float3 curl = float3(Fbm(n * 5.0 + flow * 3.0 + seed + 50.0, 2.0), Fbm(n * 5.0 - flow * 3.0 + seed + 57.0, 2.0), Fbm(n * 5.0 + flow.zxy * 3.0 + seed + 63.0, 2.0));
    const float mass = Fbm(n * 6.5 + curl * 2.8 + seed * 6.0, 4.0);
    heat += mass * 0.36;
    const float threadShow = saturate(1.6 - texel * 14.0 * 5.0);
    const float ridge = pow(saturate(1.0 - abs(Fbm(n * 14.0 + curl * 4.2 - flow * 5.0 + seed + 70.0, 4.0)) * 3.2), 3.0) * threadShow;
    heat += ridge * smoothstep(-0.08, 0.25, mass) * 0.30;
    // Chispas: puntos muy calientes repartidos por la superficie, que se encienden y se apagan.
    const float sparkShow = saturate(1.6 - texel * 38.0 * 3.0);
    const float sparks = smoothstep(0.50, 0.78, Noise(n * 38.0 + curl * 2.0 + float3(0, t * 0.12, 0) + seed)) * sparkShow;
    // Filamentos: cintas largas y oscuras de gas mas frio suspendido sobre la superficie.
    const float rib = 1.0 - smoothstep(0.012, 0.085, abs(Fbm(n * 4.2 + curl * 1.6 + seed + 90.0, 4.0)));
    const float ribbon = rib * smoothstep(0.02, 0.28, Fbm(n * 2.3 + seed + 95.0, 3.0));

    // Manchas: grupos en dos franjas de latitud. Una grande y varias pequenas a su lado, de borde
    // irregular, con la umbra casi negra y la penumbra rayada hacia fuera. Cada grupo, y algunas
    // zonas sin mancha, son regiones activas: de sus dos polos salen arcos de plasma.
    float umbra = 0.0, penumbra = 0.0, filaments = 0.0, plage = 0.0;
    float arcs = 0.0, flare = 0.0, active = 0.0;
    const float3 ragged = n + float3(Fbm(n * 30.0 + seed + 3.0, 3.0), Fbm(n * 30.0 + seed + 9.0, 3.0), Fbm(n * 30.0 + seed + 27.0, 3.0)) * 0.022;
    [loop] for (int group = 0; group < 11; ++group) {
        const float side = (group & 1) != 0 ? 1.0 : -1.0;
        const float y = side * lerp(0.08, 0.52, Hash(int3(key, group, 11)));
        const float lon = Hash(int3(key, group, 23)) * 6.2831853 + t * 0.0015;
        const float ring = sqrt(1.0 - y * y);
        const float3 home = float3(cos(lon) * ring, y, sin(lon) * ring);
        const float big = lerp(0.028, 0.095, pow(Hash(int3(key, group, 37)), 1.6));
        const float field = lerp(0.07, 0.17, Hash(int3(key, group, 83)));  // media separacion de los polos
        const float reach = max(big * 6.0, field * 4.0);
        if (length(n - home) > reach) continue;
        const float around = length(ragged - home) / big;
        if (group < 6) plage = max(plage, exp(-around * around * 0.16));
        const float3 east = float3(-sin(lon), 0.0, cos(lon));

        // Arcos: en el plano de la region, los puntos que ven los dos polos bajo el mismo angulo
        // forman un arco que va de uno a otro, como las lineas de un iman.
        const float3 north = cross(home, east);
        const float turn = (Hash(int3(key, group, 89)) - 0.5) * 2.2;
        const float3 axis = east * cos(turn) + north * sin(turn);
        const float3 across = north * cos(turn) - east * sin(turn);
        const float3 away = n - home;
        const float2 x = float2(dot(away, axis), dot(away, across)) / field + curl.xy * 0.55;
        const float2 a = x + float2(1.0, 0.0), b = x - float2(1.0, 0.0);
        const float angle = atan2(a.x * b.y - a.y * b.x, dot(a, b) + 1e-5);  // nunca 0 entre 0
        const float along = log((dot(a, a) + 0.03) / (dot(b, b) + 0.03));
        const float envelope = exp(-dot(x, x) * 0.34) * (1.0 - smoothstep(reach * 0.75, reach, length(n - home)));
        const float strandShow = saturate(1.5 - texel / field * 9.0);
        const float strand = Noise(float3(cos(angle) * 6.5, sin(angle) * 6.5, along * 0.45 - t * 0.22) + float(group) * 17.3 + seed);
        const float fineStrand = Noise(float3(cos(angle) * 17.0, sin(angle) * 17.0, along * 0.8 - t * 0.35) + float(group) * 31.7);
        const float bundle = lerp(0.20, pow(saturate(strand * 0.8 + fineStrand * 0.45 + 0.45), 3.0), strandShow);
        arcs = max(arcs, bundle * envelope);
        active = max(active, envelope);
        // Fulguraciones junto a los polos.
        const float pole = min(dot(a, a), dot(b, b));
        flare = max(flare, exp(-pole * 3.5) * smoothstep(0.05, 0.55, Noise(n * 75.0 + curl * 3.0 + float3(t * 0.25, 0, 0))) * envelope);
        if (group >= 6) continue;

        [loop] for (int m = 0; m < 4; ++m) {
            const float3 offset = m == 0 ? float3(0, 0, 0)
                : east * ((Hash(int3(key, group * 7 + m, 41)) - 0.5) * big * 6.0) + float3(0, 1, 0) * ((Hash(int3(key, group * 7 + m, 53)) - 0.5) * big * 2.4);
            const float size = big * (m == 0 ? 1.0 : lerp(0.14, 0.45, Hash(int3(key, group * 7 + m, 61))));
            const float3 centre = normalize(home + offset);
            const float3 rel = ragged - centre;
            const float d = length(rel) / size;
            if (d > 1.15) continue;
            const float inPen = 1.0 - smoothstep(0.88, 1.08, d);
            if (inPen > penumbra) {
                penumbra = inPen;
                const float3 radial = rel / max(length(rel), 1e-5);
                filaments = saturate(Noise(radial * 14.0 + centre * 40.0 + d * 0.8) * 0.9 + 0.5);
            }
            umbra = max(umbra, 1.0 - smoothstep(0.36, 0.52, d));
        }
    }
    heat += plage * smoothstep(0.05, 0.35, Fbm(n * 60.0 + seed + 80.0, 3.0)) * lerp(0.42, 0.14, mu);
    // Faculas: red brillante que solo se aprecia de canto.
    const float faculae = smoothstep(0.10, 0.40, Fbm(n * 14.0 + warp + seed + 40.0, 4.0)) * pow(saturate(1.0 - mu), 1.5);
    heat += faculae * 0.45;
    heat += arcs * 0.55 + active * 0.07 + sparks * 0.30;

    // Del plasma frio al caliente. Las estrellas rojas y amarillas tiran a fuego; las azules, no.
    const float blue = saturate((body.b - body.r) * 1.5 + 0.1);
    const float3 deep = body * lerp(float3(0.62, 0.14, 0.01), float3(0.34, 0.56, 0.98), blue);
    const float3 cool = body * lerp(float3(0.98, 0.34, 0.03), float3(0.60, 0.82, 1.15), blue);
    const float3 warm = body * lerp(float3(1.12, 0.68, 0.17), float3(0.86, 1.04, 1.22), blue);
    const float3 peak = lerp(float3(1.18, 0.98, 0.55), hot * float3(1.12, 1.22, 1.32), blue);
    float3 color = lerp(deep, cool, smoothstep(0.08, 0.36, heat));
    color = lerp(color, warm, smoothstep(0.30, 0.64, heat));
    color = lerp(color, peak, smoothstep(0.62, 0.98, heat));

    color = lerp(color, deep * 0.62, ribbon * 0.78 * (1.0 - saturate(arcs * 1.5)));
    const float3 penColor = lerp(deep * 0.55, cool * 0.85, filaments);
    color = lerp(color, penColor, penumbra * 0.90);
    color = lerp(color, deep * 0.12, umbra * 0.95);

    // El borde se oscurece. En una estrella roja o amarilla ademas enrojece; en una azul se queda azul.
    const float m = pow(max(mu, 0.0), 0.60);
    color *= lerp(float3(0.62, 0.46, 0.32), float3(0.46, 0.58, 0.74), blue) + lerp(float3(0.52, 0.58, 0.62), float3(0.50, 0.52, 0.52), blue) * m;

    // Lo que brilla por encima de la superficie: los arcos, las fulguraciones y el filo de gas que
    // se ve de canto en el borde, deshecho en llamas pequenas.
    color += peak * (pow(arcs, 1.5) * (1.0 - umbra * 0.8) * 0.62 + flare * 1.15 + sparks * 0.18);
    const float spicules = saturate(Noise(n * 90.0 + float3(0, t * 0.3, 0) + seed) * 0.9 + Noise(n * 31.0 - flow * 30.0) * 0.7 + 0.55);
    color += lerp(warm, peak, 0.45) * pow(saturate(1.0 - mu), 5.0) * (0.18 + 0.80 * spicules);
    return color;
}

// Protuberancias: arcos de plasma que salen de un punto de la superficie y vuelven a otro. Cada
// arco se calcula en tres dimensiones y se proyecta sobre el cuadro; solo se miran los que tienen
// el pie cerca del borde, que son los que asoman. U, V y W son los ejes de la vista en el cuerpo.
float StarProminences(float2 q, float3 U, float3 V, float3 W, int key, float texel) {
    const float t = uTime;
    float light = 0.0;
    [loop] for (int k = 0; k < 34; ++k) {
        const float3 r = float3(Hash(int3(key, k, 71)), Hash(int3(key, k, 73)), Hash(int3(key, k, 79)));
        const float y = 1.0 - 2.0 * (float(k) + 0.5) / 34.0;
        const float ring = sqrt(1.0 - y * y);
        const float lon = float(k) * 2.39996 + r.x * 0.9 + t * 0.0015;
        const float3 c = float3(cos(lon) * ring, y, sin(lon) * ring);
        const float seen = 1.0 - smoothstep(0.36, 0.60, abs(dot(c, W)));
        if (seen <= 0.0) continue;
        // La mayoria son bajas; unas pocas se alzan mucho. Crecen y menguan despacio.
        const float tall = lerp(0.045, 0.36, r.z * r.z) * (0.82 + 0.18 * sin(t * (0.07 + 0.09 * r.y) + r.x * 6.2831853));
        const float span = lerp(0.04, 0.11, r.y) + tall * 0.35;
        const float2 foot = float2(dot(c, U), dot(c, V));
        if (length(q - foot) > span * 1.7 + tall * 1.3 + 0.07) continue;

        float3 t1, t2;
        Tangents(c, t1, t2);
        const float spin = r.x * 6.2831853 + r.z * 13.0;
        const float3 side = t1 * cos(spin) + t2 * sin(spin);
        float best = 1e9, at = 0.0;
        float2 before = float2(0, 0);
        [loop] for (int s = 0; s <= 14; ++s) {
            const float f = float(s) / 14.0;
            const float bulge = max(sin(f * 3.14159265), 0.0);
            const float sweep = (f * 2.0 - 1.0) * span * (1.0 + 0.8 * bulge);
            const float3 p = (c * cos(sweep) + side * sin(sweep)) * (0.995 + tall * pow(bulge, 0.75));
            const float2 now = float2(dot(p, U), dot(p, V));
            if (s > 0) {
                const float2 seg = now - before;
                const float on = saturate(dot(q - before, seg) / max(dot(seg, seg), 1e-8));
                const float d = length(q - before - seg * on);
                if (d < best) {
                    best = d;
                    at = (float(s - 1) + on) / 14.0;
                }
            }
            before = now;
        }
        // El gas no es un alambre: la distancia se ondula y el arco se abre en varios hilos.
        const float wave = Noise(float3(q * 13.0, t * 0.22 + float(k) * 3.7));
        const float curlFine = Noise(float3(q * 42.0, t * 0.4 + float(k) * 7.1));
        const float width = max(0.0055 + 0.0085 * r.y, texel * 0.9);
        const float d0 = abs(best + wave * 0.006 + curlFine * 0.002) / width;
        const float d1 = abs(best + wave * 0.014 - 0.018 - tall * 0.05) / (width * 0.70);
        const float d2 = abs(best - wave * 0.010 + curlFine * 0.004 - 0.034 - tall * 0.07) / (width * 0.55);
        const float strands = 0.80 * exp(-d0 * d0) + 0.55 * exp(-d1 * d1) + 0.35 * exp(-d2 * d2);
        const float glow = exp(-best / (0.018 + tall * 0.07)) * 0.36;
        // Grumos que corren por el arco, y mas brillo en los pies.
        const float flow = saturate(0.78 + 0.85 * Noise(float3(at * 9.0 - t * 0.55, float(k) * 3.1, best * 45.0))) + 0.45 * (1.0 - sin(saturate(at) * 3.14159265));
        light += (strands + glow) * flow * seen;
    }
    return light;
}

// Halo de plasma pegado al disco, llamas, protuberancias en lazo y rayos que salen hacia el
// espacio. edge es la distancia al centro en radios; plane, u, v y w dan la direccion en pantalla.
// Devuelve luz que se suma a lo que haya detras.
float3 StarHalo(float edge, float2 plane, float3 u, float3 v, float3 w, float4 viewToBody, float seed, float3 body, float texel) {
    const float h = max(edge - 1.0, 0.0);
    if (h >= kStarHalo) return float3(0, 0, 0);
    const float2 toward = plane / max(length(plane), 1e-5);
    const float3 U = RotateByQuat(viewToBody, u), V = RotateByQuat(viewToBody, v), W = RotateByQuat(viewToBody, w);
    const float3 dir = normalize(U * toward.x + V * toward.y);
    const float t = uTime;

    // Llamas: lenguas de plasma retorcidas que suben desde el borde. El ruido va estirado hacia
    // fuera, corre hacia el espacio y lo dobla un segundo ruido que lo arremolina.
    const float3 outflow = float3(0.37, 0.59, 0.71);
    const float3 base = dir * 9.0 + outflow * (h * 7.0 - t * 0.10) + seed;
    const float3 curl = float3(Fbm(base, 2.0), Fbm(base + 5.3, 2.0), Fbm(base + 11.9, 2.0));
    float flame = 0.0, rimGlow = 0.0;
    if (h < 0.30) {  // mas arriba no llega ninguna llama
        const float lick = saturate(Fbm(dir * 24.0 + curl * 3.2 + outflow * (h * 8.0 - t * 0.22) + seed * 2.0, 4.0) * 1.25 + 0.5);
        const float fine = saturate(Fbm(dir * 62.0 + curl * 4.0 + outflow * (h * 18.0 - t * 0.45), 3.0) * 1.4 + 0.5);
        const float tall = saturate(Fbm(dir * 4.5 + seed * 4.0 + float3(t * 0.010, 0, 0), 3.0) * 1.7 + 0.48);
        const float height = 0.024 + 0.125 * tall * tall;
        flame = pow(saturate(lick * 1.75 + fine * 0.45 - 0.55 - h / height * 0.85), 1.4);
        rimGlow = exp(-h / (0.010 + 0.022 * lick * lick)) * (0.45 + 0.85 * fine) * (1.0 - smoothstep(0.22, 0.30, h));
    }

    const float arcs = StarProminences(toward * edge, U, V, W, int(seed * 131.0), texel);

    // Rayos: haces anchos con vetas finas dentro, cada uno de un largo distinto, por los que
    // viajan bocanadas de gas.
    const float broad = saturate(Fbm(dir * 4.0 + seed + float3(0, t * 0.006, 0), 3.0) * 1.8 + 0.42);
    const float thin = saturate(Fbm(dir * 22.0 + curl * 0.6 - seed + float3(t * 0.010, 0, h * 0.7), 3.0) * 2.0 + 0.45);
    const float puffs = 0.78 + 0.44 * saturate(Noise(dir * 11.0 + outflow * (h * 11.0 - t * 0.30)) + 0.5);
    const float rays = pow(broad, 2.2) * (0.25 + 1.2 * thin * thin) * puffs * exp(-h / (0.07 + 0.34 * broad)) * 0.55;
    const float soft = exp(-h * 7.0) * 0.12;
    const float veil = exp(-h * 3.2) * (0.065 + 0.05 * saturate(curl.x + 0.5));

    const float fade = 1.0 - smoothstep(kStarHalo * 0.55, kStarHalo, h);
    const float blue = saturate((body.b - body.r) * 1.5 + 0.1);
    const float3 hot = body * lerp(float3(1.25, 1.00, 0.52), float3(1.05, 1.15, 1.30), blue);
    const float3 near = body * lerp(float3(1.15, 0.70, 0.18), float3(0.80, 0.92, 1.15), blue);
    const float3 far = body * lerp(float3(1.00, 0.40, 0.06), float3(0.48, 0.64, 1.05), blue);
    const float3 red = body * lerp(float3(1.00, 0.17, 0.02), float3(0.38, 0.40, 1.00), blue);

    const float ramp = saturate(exp(-h * 12.0));
    float3 sum = lerp(far, near, ramp) * (rays + soft);
    sum += lerp(red, far, saturate(exp(-h * 5.0))) * veil;
    sum += lerp(near, hot, saturate(flame * 1.1 - 0.15)) * flame * 0.68;
    sum += lerp(near, hot, saturate(exp(-h * 40.0))) * rimGlow * 0.34;
    // Las protuberancias, rojizas donde son tenues y casi blancas en el nucleo.
    const float prom = min(arcs, 1.6) * smoothstep(0.0, 0.012, h);
    sum += lerp(lerp(red, near, saturate(prom * 1.2)), hot, saturate(prom - 0.75)) * prom * 0.80;
    return sum * fade;
}

// El aire iluminado alrededor del disco: una banda que se apaga hacia el espacio y hacia la noche.
// edge es la distancia al centro en radios del cuerpo; dentro del disco cuenta como el borde.
float4 SkyBand(float edge, float2 plane, float3 u, float3 v, float4 viewToBody, float3 sun, float4 atmosphere, float seed, float thickness) {
    const float2 toward = plane / max(length(plane), 1e-5);
    const float3 outward = normalize(u * toward.x + v * toward.y);
    const float3 inBody = RotateByQuat(viewToBody, outward);
    const float wobble = 0.72 + 0.55 * Fbm(inBody * 4.0 + seed + float3(uTime * 0.05, 0, 0), 3.0);  // nunca un aro perfecto
    // El aire se ve de canto como un filo fino que se apaga deprisa hacia el espacio (la densidad cae
    // en exponencial con la altura). En el lado de noche no hay nada; junto a la linea de sombra la
    // luz del sol ha cruzado tanto aire que llega rojiza.
    const float height = max(edge - 1.0, 0.0) / (kAtmosphere * 0.75 * thickness * wobble);
    if (height >= 1.0) return float4(0, 0, 0, 0);
    const bool sunlit = dot(sun, sun) > 0.5;
    const float facing = sunlit ? dot(outward, sun) : 1.0;
    const float day = sunlit ? smoothstep(-0.20, 0.45, facing) : 1.0;
    const float dusk = sunlit ? smoothstep(-0.20, 0.05, facing) * (1.0 - smoothstep(0.05, 0.35, facing)) : 0.0;
    const float falloff = exp(-height * 5.0) * (1.0 - height);
    const float3 hue = lerp(atmosphere.rgb, float3(1.0, 0.48, 0.20) * max(atmosphere.r, max(atmosphere.g, atmosphere.b)), dusk * 0.7);
    return float4(hue * (0.45 + day * 0.7), saturate(falloff * day * atmosphere.a * 1.8));
}

struct PsOut {
    float4 color : SV_Target0;
    float depth : SV_Depth;
};

PsOut PSSphere(VsOut i) {
    const uint base = i.instance * kStride;
    const float4 sphere = asfloat(gSpheresPS.Load4(base));
    const float4 viewToBody = asfloat(gSpheresPS.Load4(base + 16));
    const float4 light = asfloat(gSpheresPS.Load4(base + 32));   // xyz + pixelRadius
    const float4 params = asfloat(gSpheresPS.Load4(base + 48));  // detalle, semilla, tipo
    const float3 colorA = asfloat(gSpheresPS.Load3(base + 64));
    const float3 colorB = asfloat(gSpheresPS.Load3(base + 80));
    const float3 colorC = asfloat(gSpheresPS.Load3(base + 96));
    const float4 atmosphere = asfloat(gSpheresPS.Load4(base + 112));
    const float4 shape = asfloat(gSpheresPS.Load4(base + 128));  // mar, hielo, nubes, relieve
    const float4 light2 = asfloat(gSpheresPS.Load4(base + 144));  // xyz + intensidad
    const float4 tintA = asfloat(gSpheresPS.Load4(base + 160));   // color de la luz + calor del crater
    const float4 tintB = asfloat(gSpheresPS.Load4(base + 176));
    const float4 scar = asfloat(gSpheresPS.Load4(base + 192));    // centro del crater + radio angular
    const float4 composition = asfloat(gSpheresPS.Load4(base + 208));  // oxido, azufre, carbono, estilo de hielo
    const float4 variant = asfloat(gSpheresPS.Load4(base + 224));      // identificador de variante y parametros
    const float4 rings = asfloat(gSpheresPS.Load4(base + 240));        // anillos: radio interior, exterior, opacidad y estilo
    const float4 bake = asfloat(gSpheresPS.Load4(base + 256));         // superficie horneada: capa + 1 (0 = ninguna), ancho, alto

    const float distance = length(sphere.xyz);
    const float3 w = sphere.xyz / distance;
    float3 u, v;
    MakeBasis(w, u, v);

    // Camara en (0, 0, -D), cuadro en z = 0. Distancia del centro al rayo sin restas grandes.
    const float D = distance / sphere.w;
    const float s2 = dot(i.plane, i.plane);
    const float L = sqrt(s2 + D * D);
    const float offset2 = s2 * D * D / (L * L);
    float edge = sqrt(offset2);  // 1 = el borde del cuerpo
    float coverage = saturate((1.0 - edge) * light.w + 0.5);

    const float3 ray = float3(i.plane, D) / L;
    const float h = sqrt(max(1.0 - offset2, 0.0));
    const float3 hit = normalize(float3(i.plane, 0.0) - ray * (s2 / L + h));

    float3 normal = u * hit.x + v * hit.y + w * hit.z;
    const float3 rayView = u * ray.x + v * ray.y + w * ray.z;
    float3 n = normalize(RotateByQuat(viewToBody, normal));
    float3 surfacePoint = normal;

    // Achatado por el giro: en el espacio del cuerpo, comprimir Y convierte el elipsoide en
    // una esfera unidad. El cuadro ya cubre el elipsoide porque el radio es el del ecuador.
    const float flattening = params.w;
    if (flattening > 0.001) {
        const float stretch = 1.0 / (1.0 - flattening);
        float3 origin = RotateByQuat(viewToBody, -w * D);
        float3 direction = RotateByQuat(viewToBody, rayView);
        origin.y *= stretch;
        direction.y *= stretch;
        direction = normalize(direction);

        const float along = dot(origin, direction);
        const float3 closest = origin - direction * along;
        const float miss2 = dot(closest, closest);
        edge = sqrt(miss2);
        coverage = saturate((1.0 - edge) * light.w + 0.5);

        const float3 unitHit = normalize(origin + direction * (-along - sqrt(max(1.0 - miss2, 0.0))));
        const float4 bodyToView = float4(-viewToBody.xyz, viewToBody.w);
        n = unitHit;
        normal = normalize(RotateByQuat(bodyToView, float3(unitHit.x, unitHit.y * stretch, unitHit.z)));
        surfacePoint = RotateByQuat(bodyToView, float3(unitHit.x, unitHit.y / stretch, unitHit.z));
    }

    // El aire se mide desde el elipsoide: desde la esfera del ecuador, un planeta achatado dejaba un
    // hueco. Y va tambien debajo del borde suavizado del disco: si no, en esos pixeles semitransparentes
    // no habria nada detras y quedaria una linea oscura de un pixel entre el planeta y su aire.
    // En un gigante el aire visible es una capa fina sobre las nubes: con el grueso de un mundo
    // rocoso parecia que el planeta se habia separado de su atmosfera.
    const float thickness = int(params.z + 0.5) == 1 ? 0.35 : 1.0;
    const float4 sky = atmosphere.a > 0.0 && coverage < 1.0 ? SkyBand(edge, i.plane, u, v, viewToBody, light.xyz, atmosphere, params.y, thickness) : float4(0, 0, 0, 0);

    // Anillos: donde el rayo corta el plano del ecuador, dentro de la corona. El planeta les hace sombra
    // y ellos se la hacen al planeta (mas abajo, en la luz del sol).
    const bool ringed = int(params.z + 0.5) != 4 && rings.z > 0.0;
    const bool sunny = dot(light.xyz, light.xyz) > 0.5;
    const float3 sunRing = sunny ? normalize(RotateByQuat(viewToBody, light.xyz)) : float3(0, 1, 0);
    float4 ringColor = float4(0, 0, 0, 0);   // color y opacidad
    float ringT = 1e30;                       // distancia desde la camara, en radios
    if (ringed) {
        const float3 eye = RotateByQuat(viewToBody, -w * D);
        const float3 dir = RotateByQuat(viewToBody, rayView);
        const float t = abs(dir.y) > 1e-6 ? -eye.y / dir.y : -1.0;
        const float3 ringPoint = eye + dir * max(t, 0.0);
        const float r = length(ringPoint.xz);
        const float fw = max(fwidth(r), 1e-5);   // fuera de cualquier rama: las derivadas necesitan el cuadro de 2x2
        const float density = t > 0.0 ? RingDensity(r, rings, params.y, fw) : 0.0;
        if (density > 0.0) {
            const int ringStyle = int(rings.w + 0.5);
            const float span = max(rings.y - rings.x, 1e-3);
            const float3 albedo = RingAlbedo(ringStyle, density, lerp(colorB, colorC, 0.6), int(params.z + 0.5) == 1, (r - rings.x) / span, fw / span, params.y);
            // De cara al sol se ve la luz reflejada (un anillo de hielo sigue claro aunque el sol entre
            // rasante: cada particula es una bola iluminada); por detras, solo la que atraviesa lo fino.
            const bool sunSide = (eye.y > 0.0) == (sunRing.y > 0.0);
            float lit = sunny ? (sunSide ? 0.55 + 0.45 * sqrt(abs(sunRing.y)) : 0.10 + 0.90 * density * (1.0 - density)) : 1.0;
            // El polvo fino brilla mucho mas a contraluz (dispersion hacia delante), como los anillos de Jupiter.
            if (sunny && ringStyle == kRingDusty) lit *= 1.0 + 4.0 * pow(saturate(dot(rayView, light.xyz)), 6.0);
            // La sombra del planeta.
            const float along = dot(ringPoint, sunRing);
            const float shadow = sunny && along < 0.0 ? smoothstep(0.96, 1.04, length(ringPoint - sunRing * along)) : 1.0;
            const float3 ambientRing = 0.012 + uAmbient.rgb * 0.10;
            ringColor = float4(albedo * (ambientRing + tintA.rgb * lit * shadow * 0.95), RingAlpha(density, rings.z, dir.y));
            ringT = t;
        }
    }
    // Profundidad del anillo: su punto, en el espacio de la vista.
    const float ringDepth = uNearZ / max(rayView.z * ringT * sphere.w, uNearZ);

    if (coverage <= 0.0) {
        if (sky.a <= 0.0 && ringColor.a <= 0.0) discard;
        PsOut air;
        const float airAlpha = ringColor.a + sky.a * (1.0 - ringColor.a);
        air.color = float4((ringColor.rgb * ringColor.a + sky.rgb * sky.a * (1.0 - ringColor.a)) / max(airAlpha, 1e-4), airAlpha);
        air.depth = ringColor.a >= 0.5 ? ringDepth : 0.0;
        return air;
    }
    const float mu = saturate(dot(normal, -rayView));

    const float detail = params.x, seed = params.y;
    // El tipo 5 (Mercurial) es roca sin aire con la paleta de Mercurio: se dibuja con el sombreador de roca.
    const float rainbow = int(params.z + 0.5) == 5 ? 1.0 : 0.0;
    const int kind = rainbow > 0.5 ? 3 : int(params.z + 0.5);

    const float texel = 1.0 / max(light.w, 1.0);  // un pixel, en radios
    const float3 sunBody = dot(light.xyz, light.xyz) > 0.5 ? normalize(RotateByQuat(viewToBody, light.xyz)) : float3(0, 0, 0);
    gLaminar = kind == 1 ? saturate(variant.y) : 0.0;
    // Los efectos de variante que dependen de la estrella llevan su estilo en composition.w (10 ojo, 11 magma,
    // 12 brillo de dia) y sus parametros de forma en uShape (ajustes en vivo, PlanetColor.h).
    const int styleCode = int(composition.w + 0.5);
    const int styleSlot = clamp(int(variant.x + 0.5), 0, 31) * 2;
    const float4 shapeA = uShape[styleSlot];
    gFrozenLand = styleCode == 16 ? 1.0 : 0.0;
    gSeaWorld = styleCode == 17 ? 1.0 : 0.0;
    // bake.w: bit 1 = rejilla de raices lista; bit 2 = este planeta tiene la baldosa local (LocalCB).
    const int bakeFlags = int(bake.w + 0.5);
    gUseRootGrid = (bakeFlags & 1) != 0 && texel <= kRootGridMaxTexel ? 1.0 : 0.0;
    const bool localTile = (bakeFlags & 2) != 0;
    gCloudTileOn = (bakeFlags & 4) != 0 ? 1.0 : 0.0;
    Surface surface = MakeSurface(float3(0, 0, 0));
    switch (kind) {
        case 0:
        {
            // De cerca, la baldosa local; si no cae dentro, el horneado entero; si no hay, el calculo en vivo.
            bool baked = localTile && LocalSurface(n, texel, true, seed, surface);
            if (!baked && bake.x > 0.5) {
                surface = BakedSurface(n, bake, texel, true, seed);
                baked = true;
            }
            if (baked) {
                // La sombra de las nubes no se hornea: se mueve con el sol.
                if (shape.z > 0.0 && dot(sunBody, sunBody) > 0.5) {
                    const float reach = kCloudHeight / max(dot(sunBody, n), 0.12);
                    const float3 shadowAt = normalize(n + sunBody * reach);
                    float3 shadowUvw;
                    float shadowTexel;
                    float cloudShadow;
                    if (gCloudTileOn > 0.5 && CloudTileUv(shadowAt, shadowUvw, shadowTexel)) cloudShadow = CloudTileRead(shadowUvw).w;
                    else {
                        gSmallClouds = 0.0;
                        cloudShadow = CloudDensity(shadowAt, seed, min(detail, 6.0), shape.z);
                        gSmallClouds = 1.0;
                    }
                    surface.albedo *= 1.0 - lerp(0.88, 0.45, gFrozenLand) * cloudShadow;
                    surface.gloss *= 1.0 - cloudShadow;
                }
            } else {
                surface = Terrestrial(n, seed, detail, colorA, colorB, colorC, shape, texel, sunBody, styleCode == 10 ? float4(shapeA.xyz, 1.0) : float4(0, 0, 0, 0));
            }
            break;
        }
        case 1:
            surface.albedo = GasGiant(n, seed, detail, colorA, colorB, colorC, shape);
            if (styleCode == 12) {
                // Jupiter caliente de dos caras: la bruma azul tapa las bandas y, si pasa de 900 K (variant.w), la
                // cara de dia brilla por su calor, mas cuanto mas cerca del punto bajo la estrella.
                surface.albedo = lerp(surface.albedo, colorB * (0.9 + 0.2 * Fbm(n * 3.0 + seed, 3.0)), saturate(shapeA.z) * 0.6);
                const float dayside = dot(sunBody, sunBody) > 0.5 ? saturate(dot(n, sunBody)) : 0.0;
                surface.emission += colorC * 1.6 * shapeA.x * variant.w * pow(dayside, max(shapeA.y, 0.1));
            }
            break;
        case 2: gLavaSulfur = saturate(composition.y); surface = Lava(n, seed, detail, colorA, colorB, colorC, texel, sunBody, styleCode == 11 ? float4(shapeA.xyz, 1.0) : float4(0, 0, 0, 0)); break;
        case 3:
            if (localTile && LocalSurface(n, texel, false, seed, surface)) {}
            else if (bake.x > 0.5) surface = BakedSurface(n, bake, texel, false, seed);
            else surface = Rock(n, seed, detail, colorA, colorB, colorC, shape, texel, rainbow, composition, variant);
            break;
        default: surface.emission = StarSurface(n, seed, detail, mu, colorB, colorC, texel) * uStarBoost; break;
    }

    // El relieve tuerce la normal: solo lo tangente cuenta, y se lleva a la vista con el giro inverso.
    float3 shading = normal;
    if (dot(surface.slope, surface.slope) > 0.0) {
        const float3 tangent = surface.slope - n * dot(surface.slope, n);
        const float4 bodyToView = float4(-viewToBody.xyz, viewToBody.w);
        shading = normalize(normal - RotateByQuat(bodyToView, tangent));
    }

    // Crater: fondo oscuro, borde levantado y, recien hecho, roca fundida que se apaga.
    if (scar.w > 0.0) {
        const float wobble = 1.0 + 0.28 * Fbm(n * 7.0 + seed, 3.0);
        const float angle = acos(clamp(dot(n, scar.xyz), -1.0, 1.0)) / scar.w * wobble;
        const float bowl = 1.0 - smoothstep(0.72, 1.0, angle);
        const float rim = smoothstep(0.78, 1.0, angle) * (1.0 - smoothstep(1.0, 1.35, angle));
        surface.albedo = lerp(surface.albedo, surface.albedo * 0.22, bowl) + surface.albedo * rim * 0.5;
        const float heat = tintA.w;
        if (heat > 0.0) {
            const float cracks = saturate(1.0 - abs(Fbm(n * 11.0 + seed, 4.0)) * 4.0);
            const float3 molten = lerp(float3(1.0, 0.16, 0.03), float3(1.0, 0.78, 0.36), heat);
            surface.emission += molten * heat * (bowl * (1.2 + cracks * 2.5) + rim * 1.5 + (1.0 - smoothstep(1.0, 2.2, angle)) * cracks * 1.6);
        }
    }

    const bool lit = dot(light.xyz, light.xyz) > 0.5;
    const float facing = lit ? dot(normal, light.xyz) : 1.0;
    const float3 toEye = -rayView;
    const bool airless = kind == 3;
    // Con aire, la luz se reparte y la sombra entra suave. Sin aire, el polvo devuelve la luz como la
    // Luna (Lommel-Seeliger): el disco no se oscurece hacia el borde y la sombra corta en seco; el
    // relieve hace el resto.
    // En los dos casos la luz cae con el coseno hacia la linea de sombra: es lo que hace que un
    // planeta se vea como una bola y no como un disco. Y nada llega a saturar en blanco: el mundo
    // mas claro se queda por debajo de 1, con sitio para que su relieve se distinga.
    const float shade = lit ? dot(shading, light.xyz) : 1.0;
    // Los planetas siempre llevan la iluminacion maxima, sea cual sea la calidad grafica elegida.
    const bool ultra = kind <= 3;
    float diffuse;
    float3 sunlight = tintA.rgb;
    // La sombra de los anillos sobre el planeta: el rayo hacia el sol cruza el plano del ecuador.
    if (ringed && sunny) {
        const float toPlane = abs(sunRing.y) > 1e-4 ? -n.y / sunRing.y : -1.0;
        if (toPlane > 0.0) {
            const float3 crossing = n + sunRing * toPlane;
            sunlight *= 1.0 - 0.85 * RingAlpha(RingDensity(length(crossing.xz), rings, params.y, 0.004), rings.z, sunRing.y);
        }
    }
    // Aire: grueso optico hacia arriba. Con mas camino, mas se apaga y mas se tiñe la luz; el
    // color del aire es el que se dispersa (azul en un mundo como la Tierra), asi que lo que pasa
    // se vuelve rojizo.
    const float tau = ultra && !airless ? atmosphere.a * (kind == 1 ? 0.55 : 0.45) : 0.0;
    const float3 airHue = atmosphere.rgb / max(max(atmosphere.r, max(atmosphere.g, atmosphere.b)), 1e-3);
    const float3 extinction = 0.35 + 0.65 * airHue;
    float3 sunPass = float3(1, 1, 1);
    if (tau > 0.0 && lit) sunPass = exp(-extinction * tau * min(1.0 / max(facing + 0.08, 0.04), 14.0));
    if (airless) {
        const float lambert = saturate(shade);
        const float lommel = 2.0 * lambert / (lambert + max(dot(shading, toEye), 0.05));
        // En ultra, roca rugosa (Oren-Nayar) en lugar del Lambert liso.
        const float base = ultra && lit ? OrenNayar(shading, light.xyz, toEye, 0.75) : lambert;
        // Y el borde no sube: Oren-Nayar devuelve luz de canto, asi que se frena hacia el limbo.
        const float limb = ultra ? 0.62 + 0.38 * pow(saturate(mu), 0.5) : 1.0;
        diffuse = lerp(base, lommel, 0.3) * smoothstep(-0.02, 0.06, facing) * 0.9 * limb;
    } else if (ultra && lit && kind == 0) {
        // Mundo con aire en ultra: suelo rugoso donde no hay agua; la luz que entra la tiñe el aire
        // (sunPass), asi que el atardecer sale solo, sin pintarlo encima.
        const float rough = OrenNayar(shading, light.xyz, toEye, 0.6);
        const float smooth = saturate(shade);
        const float wrap = saturate((facing + 0.06) / 1.06);
        diffuse = lerp(rough, smooth, surface.gloss) * 0.95 + (wrap - saturate(facing)) * 0.25;
        sunlight *= sunPass;
    } else {
        // El aire lleva algo de luz mas alla de la linea de sombra, y alli la tiñe de atardecer.
        const float wrap = saturate((facing + 0.10) / 1.10);
        diffuse = min(pow(wrap, 1.15) * clamp(0.55 + 0.45 * shade / max(facing, 0.2), 0.0, 1.25), 1.0) * 0.92;
        if (lit) {
            const float dusk = (1.0 - smoothstep(-0.05, 0.38, facing)) * saturate(atmosphere.a * 1.6);
            sunlight *= lerp(float3(1.0, 1.0, 1.0), float3(1.0, 0.60, 0.36), dusk);
        }
        // Un gigante es gas hasta donde alcanza la vista: su borde se oscurece.
        if (kind == 1) diffuse *= 0.58 + 0.42 * pow(mu, 0.6);
        if (tau > 0.0) sunlight *= lerp(float3(1, 1, 1), sunPass, 0.6);
    }
    // Dentro de una nebulosa el gas brilla por todos lados: el lado de noche se tiñe de su color en
    // vez de quedar negro.
    // Tenue: la nebulosa ilumina mucho menos que un sol. Lo justo para adivinar el lado de noche.
    const float3 ambient = 0.012 + uAmbient.rgb * 0.10 * (0.75 + 0.25 * mu);
    float3 color = surface.albedo * (ambient + diffuse * sunlight) + surface.emission;
    if (ultra && surface.gloss > 0.0) {
        // Mar en ultra: refleja el cielo segun Fresnel (mas espejo cuanto mas de canto) y el sol
        // deja un brillo de microfacetas (GGX) que se ensancha con el oleaje.
        // Visto desde el espacio el mar es un cristal liso: sin oleaje, con un espejo ancho que lleva
        // el color del cielo (y del sol, hacia donde se refleja) y un nucleo brillante dentro.
        const float fresnel = 0.02 + 0.98 * pow(1.0 - mu, 4.0);
        const float day = lit ? smoothstep(-0.1, 0.3, facing) : 1.0;
        const float3 refl = reflect(rayView, shading);
        const float toSun = lit ? saturate(dot(refl, light.xyz)) : 0.0;
        const float3 warm = lerp(atmosphere.rgb, tintA.rgb, 0.55);
        const float3 skyColor = lerp(atmosphere.rgb, warm, pow(toSun, 3.0)) * atmosphere.a * 0.62 * day + uAmbient.rgb * 0.15;
        color = lerp(color, skyColor, saturate(fresnel * 1.15) * surface.gloss * 0.9);
        if (lit && facing > 0.0) {
            // Tres lobulos de luz: halo amplio y suave, resplandor medio y nucleo del sol. El mar es mas
            // espejo cuanto mas de canto se mira.
            const float mirror = lerp(0.35, 1.0, saturate(fresnel * 6.0));
            const float lobes = pow(toSun, 7.0) * 0.14 + pow(toSun, 48.0) * 0.18 + pow(toSun, 900.0) * 0.45;
            // Cuanta luz llega de verdad: a 1 UA de un sol como el nuestro, 1; lejos, el brillo se apaga
            // (raiz: el ojo no ve el factor entero) y cerca de una estrella potente sube sin quemar.
            const float glintFlux = clamp(sqrt(max(tintB.w, 0.0)), 0.06, 1.6);
            color += lerp(tintA.rgb, tintA.rgb * float3(1.0, 0.82, 0.62), 0.5) * sunPass * lobes * 0.6 * glintFlux * mirror * saturate(facing + 0.1) * surface.gloss;
        }
    } else if (surface.gloss > 0.0 && lit && facing > 0.0) {
        // El sol se refleja en el agua: un brillo concentrado donde el angulo es el justo.
        const float3 halfway = normalize(light.xyz + toEye);
        const float glint = pow(saturate(dot(shading, halfway)), 160.0) * 0.9 + pow(saturate(dot(shading, halfway)), 20.0) * 0.05;
        color += tintA.rgb * glint * surface.gloss * smoothstep(0.0, 0.2, facing);
    }

    // El agua se aclara poco a poco hacia el borde iluminado: el camino por el aire y la luz rasante
    // la vuelven turquesa palido justo donde la estrella pega de canto, con el halo del limbo.
    if (kind == 0 && lit && surface.gloss > 0.0) {
        const float limbWater = pow(saturate(1.0 - mu), 2.2) * smoothstep(-0.05, 0.55, facing);
        const float3 pale = lerp(float3(0.38, 0.72, 0.88), tintA.rgb, 0.25) * (0.65 + 0.45 * saturate(facing));
        const float broad = pow(saturate(1.0 - mu), 1.2) * smoothstep(0.0, 0.6, facing) * 0.25;
        color = lerp(color, pale, saturate(limbWater * 1.0 + broad) * surface.gloss);
    }

    // La tierra se aclara poco a poco hacia el foco de luz: cuanto mas de frente le da la estrella,
    // mas se lava el color (menos saturado, mas claro), como el suelo bajo un sol alto.
    if (kind == 0 && lit) {
        const float noon = smoothstep(0.25, 1.0, facing);
        const float luma = dot(color, float3(0.30, 0.59, 0.11));
        const float3 washed = lerp(color, float3(luma, luma, luma), 0.18) * 1.30 + tintA.rgb * 0.035;
        color = lerp(color, washed, noon * noon * (1.0 - surface.gloss) * 0.9);
    }

    // Segundo sol: una segunda linea de sombra y su propio color.
    float rimFacing = facing;
    if (light2.w > 0.0) {
        const float facing2 = dot(normal, light2.xyz);
        const float shade2 = dot(shading, light2.xyz);
        const float diffuse2 = airless ? saturate(shade2) * smoothstep(-0.02, 0.06, facing2) * 0.9 : pow(saturate((facing2 + 0.10) / 1.10), 1.15) * 0.95;
        color += surface.albedo * diffuse2 * light2.w * tintB.rgb;
        rimFacing = max(rimFacing, facing2 * light2.w);
    }

    // Perspectiva aerea (ultra): entre el suelo y el ojo hay aire. Apaga el suelo y le suma la luz
    // del sol que el aire desvia hacia nosotros, mucho mas hacia el borde, donde el camino es largo.
    // Es lo que quita el aspecto de bola pintada: los colores se lavan hacia el limbo.
    if (tau > 0.0) {
        const float path = min(1.0 / max(mu, 0.05), 6.0);
        const float3 viewPass = exp(-extinction * tau * path * 0.5);
        const float day = lit ? smoothstep(-0.18, 0.35, facing) : 1.0;
        const float cosSun = lit ? dot(rayView, light.xyz) : 0.0;
        const float phase = 0.75 * (1.0 + cosSun * cosSun);
        const float3 inscatter = airHue * 0.12 * (1.0 - viewPass) * day * phase * lerp(float3(1, 1, 1), sunPass, 0.5) * tintA.rgb;
        color = color * viewPass + inscatter;
    }

    // Nubes: capa aparte, a una altura sobre el suelo. Se busca donde el rayo corta esa capa (algo mas
    // grande que el planeta), asi se mueven respecto al terreno al cambiar de punto de vista.
    if (kind == 0 && shape.z > 0.0) {
        const float shell = 1.0 + kCloudHeight;
        const float chord = sqrt(max(shell * shell - offset2, 0.0));
        const float3 shellHit = normalize(float3(i.plane, 0.0) - ray * (s2 / L + chord));
        const float3 shellView = u * shellHit.x + v * shellHit.y + w * shellHit.z;
        const float3 shellBody = normalize(RotateByQuat(viewToBody, shellView));
        const float3 cloudAmbient = ambient * 1.6 + atmosphere.rgb * atmosphere.a * 0.04 + 0.010;
        const float4 cloudColor = CloudLayer(shellBody, shellView, rayView, light.xyz, sunBody, viewToBody, tintA.rgb, sunPass, cloudAmbient, seed, detail, shape.z, texel);
        color = lerp(color, cloudColor.rgb, cloudColor.a);
    }

    const float rim = 1.0 - mu;
    // El aire visto de canto: mas camino, mas luz dispersada. Solo donde le da el sol.
    // El halo se concentra en un filo fino (rim^6) y no en todo el disco (rim^2): asi se nota el aire
    // sin lavar el borde del planeta.
    const float rim3 = rim * rim * rim;
    color += atmosphere.rgb * atmosphere.a * (rim * rim * 0.20 + rim3 * rim3 * 2.6 + rim * 0.04) * saturate(rimFacing * 1.3 + 0.08) * (tau > 0.0 ? 0.8 : 1.0);

    const float3 position = sphere.xyz + surfacePoint * sphere.w;

    PsOut o;
    // El borde del disco se mezcla con su aire, no con el vacio.
    const float alpha = coverage + sky.a * (1.0 - coverage);
    o.color = float4((color * coverage + sky.rgb * sky.a * (1.0 - coverage)) / max(alpha, 1e-4), alpha);
    // Los pixeles casi transparentes del borde no deben tapar lo que se dibuje despues.
    o.depth = coverage >= 0.5 ? uNearZ / max(position.z, uNearZ) : 0.0;
    if (ringColor.a > 0.0) {
        // El anillo va delante o detras del disco segun donde corte el rayo.
        const float planetT = L - s2 / L - h;
        if (ringT < planetT) {
            const float a = ringColor.a + o.color.a * (1.0 - ringColor.a);
            o.color = float4((ringColor.rgb * ringColor.a + o.color.rgb * o.color.a * (1.0 - ringColor.a)) / max(a, 1e-4), a);
            if (ringColor.a >= 0.5) o.depth = ringDepth;
        } else {
            const float a = o.color.a + ringColor.a * (1.0 - o.color.a);
            o.color = float4((o.color.rgb * o.color.a + ringColor.rgb * ringColor.a * (1.0 - o.color.a)) / max(a, 1e-4), a);
            if (coverage < 0.5 && ringColor.a >= 0.5) o.depth = ringDepth;
        }
    }
    return o;
}

// El halo, las protuberancias y los rayos de las estrellas. Se dibuja aparte, despues de la niebla y
// sumando luz: pintado junto con el disco, el fondo de la nebulosa lo tapaba. La profundidad lo
// esconde tras lo que haya delante.
float4 PSStarHalo(VsOut i) : SV_Target0 {
    const uint base = i.instance * kStride;
    const float4 params = asfloat(gSpheresPS.Load4(base + 48));
    if (int(params.z + 0.5) != 4) discard;
    const float4 sphere = asfloat(gSpheresPS.Load4(base));
    const float4 viewToBody = asfloat(gSpheresPS.Load4(base + 16));
    const float pixelRadius = asfloat(gSpheresPS.Load(base + 44));
    const float3 colorB = asfloat(gSpheresPS.Load3(base + 80));

    const float distance = length(sphere.xyz);
    const float3 w = sphere.xyz / distance;
    float3 u, v;
    MakeBasis(w, u, v);
    const float D = distance / sphere.w;
    const float s2 = dot(i.plane, i.plane);
    const float edge = sqrt(s2 * D * D / (s2 + D * D));
    const float outside = 1.0 - saturate((1.0 - edge) * pixelRadius + 0.5);
    if (outside <= 0.0) discard;
    const float3 halo = StarHalo(edge, i.plane, u, v, w, viewToBody, params.y, colorB, 1.0 / max(pixelRadius, 1.0));
    return float4(halo * outside, 1.0);
}

// --- Horneado ---------------------------------------------------------------------------------
// Pinta la superficie de una esfera (uBakeInstance) en su textura equirectangular con las mismas funciones que
// PSSphere, sin luz ni nada que dependa del sol o del tiempo. Lo dibuja SdlGpuBackend por franjas de filas, en
// varios fotogramas, cuando el jugador se acerca (opcion del menu de graficos).
struct BakeIn {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};
struct BakeOut {
    float4 color : SV_Target0;
    float2 slope : SV_Target1;
};

BakeOut PSSphereBake(BakeIn i) {
    const uint base = uBakeInstance * kStride;
    const float4 params = asfloat(gSpheresPS.Load4(base + 48));  // detalle, semilla, tipo
    const float3 colorA = asfloat(gSpheresPS.Load3(base + 64));
    const float3 colorB = asfloat(gSpheresPS.Load3(base + 80));
    const float3 colorC = asfloat(gSpheresPS.Load3(base + 96));
    const float4 shape = asfloat(gSpheresPS.Load4(base + 128));
    const float4 composition = asfloat(gSpheresPS.Load4(base + 208));
    const float4 variant = asfloat(gSpheresPS.Load4(base + 224));
    const float lon = (i.uv.x - 0.5) * 6.2831853, lat = (0.5 - i.uv.y) * 3.1415927;
    const float3 n = float3(cos(lat) * cos(lon), sin(lat), cos(lat) * sin(lon));
    const float seed = params.y;
    const float texel = 3.1415927 / uBakeHeight;
    const float rainbow = int(params.z + 0.5) == 5 ? 1.0 : 0.0;
    const bool terran = int(params.z + 0.5) == 0;
    gFrozenLand = int(composition.w + 0.5) == 16 ? 1.0 : 0.0;
    gSeaWorld = int(composition.w + 0.5) == 17 ? 1.0 : 0.0;
    Surface s;
    if (terran) s = Terrestrial(n, seed, uBakeDetail, colorA, colorB, colorC, shape, texel, float3(0, 0, 0), float4(0, 0, 0, 0));
    else s = Rock(n, seed, uBakeDetail, colorA, colorB, colorC, shape, texel, rainbow, composition, variant);
    float3 t1, t2;
    Tangents(n, t1, t2);
    const float albedoLum = max(dot(s.albedo, float3(0.30, 0.59, 0.11)), 1e-3);
    BakeOut o;
    o.color = float4(saturate(s.albedo * 0.5), terran ? s.gloss :saturate(dot(s.emission, float3(0.30, 0.59, 0.11)) / albedoLum));
    o.slope = float2(dot(s.slope, t1), dot(s.slope, t2));
    return o;
}

// --- Tramos de las raices ---------------------------------------------------------------------------
// Un pixel por hueco de tramo (RootSlot): SdlGpuBackend lo dibuja una vez para el planeta tipo Europa cercano,
// lo descarga y arma la rejilla (RootGrid.cpp). Reutiliza BakeCB: uBakeDetail lleva la semilla.
struct RootSlotOut {
    float4 a : SV_Target0;
    float4 b : SV_Target1;
};

RootSlotOut PSRootSegments(BakeIn i) {
    const uint slot = uint(i.position.y) * kRootSlotWidth + uint(i.position.x);
    RootSlotOut o;
    RootSlot(uBakeDetail, slot, o.a, o.b);
    return o;
}

// --- Baldosa local ----------------------------------------------------------------------------------
// Como PSSphereBake, pero en la baldosa de cerca: cada texel es un punto del plano tangente en uLocalCenter
// (proyeccion gnomonica), asi el horizonte cabe entero y los texeles se afinan al bajar. Lo dibuja
// SdlGpuBackend por franjas en la capa que no se ve, y cambia de capa al terminar.
BakeOut PSSphereLocalBake(BakeIn i) {
    const uint base = uBakeInstance * kStride;
    const float4 params = asfloat(gSpheresPS.Load4(base + 48));
    const float3 colorA = asfloat(gSpheresPS.Load3(base + 64));
    const float3 colorB = asfloat(gSpheresPS.Load3(base + 80));
    const float3 colorC = asfloat(gSpheresPS.Load3(base + 96));
    const float4 shape = asfloat(gSpheresPS.Load4(base + 128));
    const float4 composition = asfloat(gSpheresPS.Load4(base + 208));
    const float4 variant = asfloat(gSpheresPS.Load4(base + 224));
    const float4 bake = asfloat(gSpheresPS.Load4(base + 256));
    const float h = uLocalCenter.w;
    const float2 xy = (i.uv * 2.0 - 1.0) * h;
    const float3 n = normalize(uLocalCenter.xyz + uLocalT1.xyz * xy.x + uLocalT2.xyz * xy.y);
    const float cz = dot(n, uLocalCenter.xyz);
    const float seed = params.y;
    // El mismo pixel y el mismo detalle que el calculo en vivo (PSSphere: 1 / radio en pixeles, constante en todo
    // el planeta), sin bajar del texel de la baldosa: con el texel mas fino se horneaba relieve fino que en vivo
    // no sale, y la roca quedaba mas oscura y granulosa.
    const float pixelRadius = asfloat(gSpheresPS.Load(base + 44));
    const float texel = max(2.0 * h / uLocalT2.w * cz * cz, 1.0 / max(pixelRadius, 1.0));
    const float liveDetail = params.x;
    const float rainbow = int(params.z + 0.5) == 5 ? 1.0 : 0.0;
    const bool terran = int(params.z + 0.5) == 0;
    gFrozenLand = int(composition.w + 0.5) == 16 ? 1.0 : 0.0;
    gSeaWorld = int(composition.w + 0.5) == 17 ? 1.0 : 0.0;
    gUseRootGrid = (int(bake.w + 0.5) & 1) != 0 && texel <= kRootGridMaxTexel ? 1.0 : 0.0;
    Surface s;
    if (terran) s = Terrestrial(n, seed, liveDetail, colorA, colorB, colorC, shape, texel, float3(0, 0, 0), float4(0, 0, 0, 0));
    else s = Rock(n, seed, liveDetail, colorA, colorB, colorC, shape, texel, rainbow, composition, variant);
    float3 t1, t2;
    Tangents(n, t1, t2);
    const float albedoLum = max(dot(s.albedo, float3(0.30, 0.59, 0.11)), 1e-3);
    BakeOut o;
    o.color = float4(saturate(s.albedo * 0.5), terran ? s.gloss : saturate(dot(s.emission, float3(0.30, 0.59, 0.11)) / albedoLum));
    o.slope = float2(dot(s.slope, t1), dot(s.slope, t2));
    return o;
}

// --- Nubes de la baldosa ------------------------------------------------------------------------------
// Lo que CloudLayer y la sombra leerian del ruido, una vez por texel: densidad y cimas (CloudField), cuanto es
// nube pequena y la densidad de la sombra (sin las nubes pequenas, con menos detalle). Lo dibuja SdlGpuBackend
// por franjas, con la hora de cada fotograma (uTime), una y otra vez mientras se ve la baldosa.
float4 PSCloudBake(BakeIn i) : SV_Target0 {
    const uint base = uBakeInstance * kStride;
    const float4 params = asfloat(gSpheresPS.Load4(base + 48));
    const float4 shape = asfloat(gSpheresPS.Load4(base + 128));
    const float2 xy = (i.uv * 2.0 - 1.0) * uCloudCenter.w;
    const float3 n = normalize(uCloudCenter.xyz + uCloudT1.xyz * xy.x + uCloudT2.xyz * xy.y);
    const float seed = params.y, detail = params.x;
    const float2 field = CloudField(n, seed, detail, shape.z);
    const float small = gSmallShare;
    gSmallClouds = 0.0;
    const float shadow = CloudDensity(n, seed, min(detail, 6.0), shape.z);
    gSmallClouds = 1.0;
    return float4(field, small, shadow);
}
