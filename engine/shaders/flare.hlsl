// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// flare.hlsl - Lo que hace una camara al mirar una estrella (DXIL, Shader Model 6.0).
//
// El brillo que ciega, las puas de difraccion, el trazo horizontal de la lente anamorfica, los aros
// irisados y los reflejos internos del objetivo (fantasmas), que se alinean con el centro de la
// imagen y cambian segun el angulo. Se suma a la escena antes del bloom, y la interfaz va despues.
//
// Las medidas van en alturas de pantalla desde el centro, asi se ve igual a cualquier resolucion.

static const int kMaxStars = 2;  // igual que kMaxStarLights en SdlGpuBackend.cpp

struct VsOut {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    nointerpolation float2 seen : TEXCOORD1;  // que parte de cada estrella no tapa nada
};

// El mismo bloque en las dos etapas: SDL_GPU lo quiere en space1 para vertices y space3 para pixeles.
#define FLARE_FIELDS \
    float4 uView;               /* ancho y alto en pixeles, focal en pixeles, plano cercano */ \
    float4 uStar[kMaxStars];    /* centro en vista (km) y radio (km) */ \
    float4 uTint[kMaxStars];    /* color; a = fuerza del destello, 0 a 1 */ \
    float4 uParams;             /* x = estrellas */

cbuffer FlareVS : register(b0, space1) { FLARE_FIELDS };

Texture2D<float> gDepth : register(t0, space0);
SamplerState gPoint : register(s0, space0);

// Que parte del disco se ve: se tantea la profundidad en puntos repartidos por el. Lo que quede mas
// cerca que la cara de la estrella (un planeta, una roca, el casco, la pared de la nave) la tapa.
float Seen(int k) {
    const float4 star = uStar[k];
    const float2 at = star.xy / star.z * uView.z;
    const float radius = max(star.w / star.z * uView.z, 2.5);
    const float front = uView.w / max(star.z - star.w * 1.05, uView.w) * 1.001;
    float open = 0.0;
    [loop] for (int s = 0; s < 32; ++s) {
        const float a = float(s) * 2.39996;
        const float r = sqrt((float(s) + 0.5) / 32.0) * radius * 0.95;
        const float2 uv = (at + float2(cos(a), sin(a)) * r) / uView.xy + 0.5;
        // Fuera del cuadro no se sabe: cuenta como visible (los planetas los descuenta el motor).
        if (any(uv < 0.0) || any(uv > 1.0)) open += 1.0;
        else open += gDepth.SampleLevel(gPoint, uv, 0) > front ? 0.0 : 1.0;
    }
    return open / 32.0;
}

VsOut VSFlare(uint vertexId : SV_VertexID) {
    const float2 pos = float2(vertexId == 1 ? 3.0 : -1.0, vertexId == 2 ? 3.0 : -1.0);
    VsOut o;
    o.position = float4(pos, 0.0, 1.0);
    o.uv = float2(pos.x * 0.5 + 0.5, 0.5 - pos.y * 0.5);
    o.seen = float2(uParams.x > 0.5 ? Seen(0) : 0.0, uParams.x > 1.5 ? Seen(1) : 0.0);
    return o;
}

cbuffer FlarePS : register(b0, space3) {
    float4 pView;
    float4 pStar[kMaxStars];
    float4 pTint[kMaxStars];
    float4 pParams;
};

float Random(float n) { return frac(sin(n * 127.1 + 311.7) * 43758.5453); }

// Ruido que da la vuelta entera sin costura: count tramos alrededor de la estrella.
float AngleNoise(float angle, float count, float salt) {
    const float x = frac(angle / 6.2831853) * count;
    const float i = floor(x), f = x - i;
    const float s = f * f * (3.0 - 2.0 * f);
    return lerp(Random(i + salt), Random(fmod(i + 1.0, count) + salt), s);
}

// Un aro fino con los colores separados: el rojo por fuera y el azul por dentro.
float3 Iris(float distance, float radius, float width) {
    const float3 x = (distance - radius * float3(1.055, 1.0, 0.945)) / width;
    return exp(-x * x);
}

// Un reflejo del objetivo: un poligono (las laminas del diafragma) o un circulo, algo mas intenso en el
// borde y con el borde de colores. sides = 0 es redondo.
float3 Ghost(float2 q, float size, float sides, float turn) {
    float d = length(q);
    if (sides > 0.5) {
        const float a = atan2(q.y, q.x + 1e-7) + turn;
        const float slice = 6.2831853 / sides;
        d *= cos(floor(0.5 + a / slice) * slice - a) / cos(slice * 0.5) * 1.04;
    }
    const float3 t = d / (size * float3(1.05, 1.0, 0.95));
    const float3 body = 1.0 - smoothstep(0.90, 1.02, t);
    const float3 rim = pow(saturate(t), 5.0);
    const float weave = 0.88 + 0.12 * sin(q.x * 310.0 + q.y * 140.0);
    return body * (0.38 + 0.95 * rim) * weave;
}

float4 PSFlare(VsOut i) : SV_Target0 {
    const float2 p = (i.uv * pView.xy - pView.xy * 0.5) / pView.y;
    float3 light = float3(0, 0, 0);

    const int stars = int(pParams.x);
    for (int k = 0; k < stars; ++k) {
        const float seen = k == 0 ? i.seen.x : i.seen.y;
        const float power = pTint[k].a * seen;
        if (power <= 0.002) continue;
        const float4 star = pStar[k];
        const float2 s = star.xy / star.z * pView.z / pView.y;
        const float disc = star.w / star.z * pView.z / pView.y;
        const float3 tint = pTint[k].rgb;
        const float3 warm = lerp(tint, float3(1, 1, 1), 0.6);

        const float2 rel = p - s;
        const float r = length(rel);
        const float angle = atan2(rel.y, rel.x + 1e-7);
        const float off = length(s);  // cuanto se aparta de donde mira la camara
        const float2 toward = s / max(off, 1e-4);

        // Con la estrella llenando la imagen, la camara se adapta: la superficie se tiene que seguir
        // viendo, asi que el nucleo se apaga y los efectos salen solo por fuera del disco.
        const float big = smoothstep(0.035, 0.22, disc);
        const float blind = power * (1.0 - smoothstep(0.018, 0.085, disc));
        const float outside = lerp(1.0, smoothstep(disc * 1.0, disc * 1.8, r), smoothstep(0.012, 0.05, disc));

        // 1. El brillo que ciega: un nucleo blanco, un resplandor ancho y un velo si se mira de frente.
        const float core = max(disc * 1.15, 0.009 + 0.019 * power);
        light += float3(1, 1, 1) * blind * 6.0 * exp(-r * r / (core * core));
        light += warm * blind * 1.15 * exp(-r / (0.040 + disc * 0.7));
        light += tint * power * (1.0 - big) * (0.24 * exp(-r / 0.17) + 0.055 * exp(-r / 0.60));
        light += warm * blind * 0.07 * exp(-off * off * 3.5);

        // 2. Puas de difraccion: ocho principales, que giran un poco con el angulo, y una corona de
        // rayos finos de largos distintos.
        const float turn = 0.39 + s.x * 0.35 - s.y * 0.22;
        const float blade = pow(abs(cos((angle - turn) * 4.0)), 260.0);
        const float longer = 0.65 + 0.7 * pow(abs(cos((angle - turn) * 2.0)), 8.0);
        const float spikes = blade * exp(-r / ((0.085 + 0.095 * power + disc) * longer)) * 1.1;
        const float needle = pow(AngleNoise(angle - turn * 0.5, 120.0, 3.0), 7.0);
        const float reach = AngleNoise(angle, 37.0, 19.0);
        const float needles = needle * exp(-r / (0.022 + 0.13 * reach * reach + disc * 0.8)) * 1.3;
        light += warm * power * (1.0 - big * 0.75) * (spikes + needles) * outside / (1.0 + r * 5.0);

        // 3. Trazo horizontal de lente anamorfica, azulado.
        const float3 blue = lerp(float3(0.40, 0.62, 1.00), tint, 0.22);
        const float streak = exp(-abs(rel.y) / 0.0016) * exp(-abs(rel.x) / 0.50) * 0.80 + exp(-abs(rel.y) / 0.0085) * exp(-abs(rel.x) / 0.24) * 0.14;
        light += blue * power * (1.0 - big * 0.65) * streak * outside;

        // 4. Aro irisado alrededor de la estrella, mas vivo hacia el centro de la imagen y fuera de el.
        const float askew = smoothstep(0.06, 0.34, off);
        const float side = 0.35 + 0.65 * saturate(0.5 - 0.5 * dot(rel / max(r, 1e-4), toward));
        const float grain = 0.72 + 0.28 * AngleNoise(angle, 90.0, 41.0);
        light += Iris(r, 0.155 + disc, 0.0095) * power * (1.0 - big) * 0.085 * (0.30 + 0.70 * askew) * side * grain;

        // Los reflejos internos solo aparecen si la estrella no cae justo en el centro.
        const float flare = power * (1.0 - big * 0.55);
        const float spread = smoothstep(0.03, 0.20, off);

        // 5. Un gran aro de colores que solo salta a media distancia del centro, y un circulo fino dentro.
        const float window = smoothstep(0.14, 0.42, off) * (1.0 - smoothstep(0.72, 1.05, off));
        const float2 hoop = p - s * 0.16;
        light += Iris(length(hoop), 0.43, 0.030) * flare * window * 0.050;
        light += float3(0.65, 0.80, 0.70) * flare * window * 0.022 * exp(-pow((length(p + s * 0.12) - 0.27) / 0.0022, 2.0));

        // 6. Media luna turquesa al otro lado.
        const float2 moon = p + s * 0.30;
        const float facing = pow(saturate(-dot(moon / max(length(moon), 1e-4), toward)), 5.0);
        light += Iris(length(moon), 0.235, 0.014) * float3(0.30, 0.85, 1.15) * flare * window * facing * 0.20;

        // 7. Fantasmas en la linea que pasa por la estrella y el centro. Cada uno: donde cae, tamano,
        // lados, fuerza, color y a que angulo luce mas.
        static const float4 kPlace[9] = {  // posicion, tamano, lados, fuerza
            float4(0.64, 0.011, 0.0, 0.55), float4(0.44, 0.050, 8.0, 0.095), float4(0.24, 0.027, 8.0, 0.130),
            float4(-0.16, 0.009, 0.0, 0.45), float4(-0.42, 0.082, 0.0, 0.070), float4(-0.58, 0.021, 6.0, 0.140),
            float4(-0.80, 0.044, 6.0, 0.080), float4(-1.10, 0.135, 0.0, 0.042), float4(-1.42, 0.019, 8.0, 0.150)};
        static const float4 kLook[9] = {  // color, angulo en que luce mas
            float4(0.60, 0.95, 1.00, 0.45), float4(1.00, 0.76, 0.34, 0.55), float4(1.00, 0.42, 0.28, 0.35),
            float4(0.50, 1.00, 0.55, 0.60), float4(0.62, 0.34, 1.00, 0.40), float4(1.00, 0.62, 0.30, 0.25),
            float4(0.32, 0.74, 1.00, 0.50), float4(0.38, 0.55, 0.95, 0.65), float4(1.00, 0.55, 0.82, 0.30)};
        [unroll] for (int g = 0; g < 9; ++g) {
            const float4 place = kPlace[g];
            const float4 look = kLook[g];
            const float2 q = p - s * place.x;
            const float size = place.y * (0.78 + 0.55 * off) * (1.0 + disc * 1.6);
            if (dot(q, q) > size * size * 6.0) continue;
            const float at = (off - look.w) / 0.26;
            const float strength = flare * spread * place.w * (0.40 + 1.00 * exp(-at * at));
            // Los puntos pequenos son destellos blandos; el resto, imagenes del diafragma.
            const float3 shape = place.y < 0.015 ? float3(1, 1, 1) * exp(-dot(q, q) / (size * size) * 2.6) : Ghost(q, size, place.z, s.x * 0.8 + float(g));
            light += look.rgb * lerp(float3(1, 1, 1), tint, 0.3) * shape * strength;
        }
    }
    return float4(light, 1.0);
}
