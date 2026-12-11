// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// post.hlsl - Etapa final de la imagen (DXIL, Shader Model 6.0).
//
//   Escena HDR > bloom > composicion a 8 bits > efectos del juego > interfaz > pantalla.
//
// La curva de tono deja intacto casi todo lo que vale menos de 1 y comprime solo lo que brilla
// mas: los planetas se ven igual que antes y las estrellas pueden saturar sin recortarse.

struct VsOut {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

VsOut VSPost(uint vertexId : SV_VertexID) {
    const float2 pos = float2(vertexId == 1 ? 3.0 : -1.0, vertexId == 2 ? 3.0 : -1.0);
    VsOut o;
    o.position = float4(pos, 0.0, 1.0);
    o.uv = float2(pos.x * 0.5 + 0.5, 0.5 - pos.y * 0.5);
    return o;
}

Texture2D<float4> gSource : register(t0, space2);
SamplerState gLinear : register(s0, space2);
Texture2D<float4> gBloom : register(t1, space2);
SamplerState gLinear2 : register(s1, space2);

cbuffer BloomCB : register(b0, space3) {
    float2 uTexel;       // tamano de un pixel de la fuente
    float uThreshold;    // < 0 = sin umbral
    float uStrength;
};

float3 Prefilter(float3 c) {
    if (uThreshold < 0.0) return c;
    const float brightest = max(c.r, max(c.g, c.b));
    const float soft = saturate((brightest - uThreshold * 0.7) / max(uThreshold * 0.6, 1e-4));
    // Limite: un solo pixel de 1000 no debe parpadear al moverse.
    return min(c, float3(16.0, 16.0, 16.0)) * soft * soft;
}

float4 PSBloomDown(VsOut i) : SV_Target0 {
    // 13 muestras de Jimenez (2014): al reducir no aparecen cuadros ni parpadeos.
    const float2 t = uTexel;
    float3 sum = gSource.SampleLevel(gLinear, i.uv, 0).rgb * 0.125;
    sum += (gSource.SampleLevel(gLinear, i.uv + t * float2(-1, -1), 0).rgb + gSource.SampleLevel(gLinear, i.uv + t * float2(1, -1), 0).rgb +
            gSource.SampleLevel(gLinear, i.uv + t * float2(-1, 1), 0).rgb + gSource.SampleLevel(gLinear, i.uv + t * float2(1, 1), 0).rgb) * 0.125;
    sum += (gSource.SampleLevel(gLinear, i.uv + t * float2(-2, 0), 0).rgb + gSource.SampleLevel(gLinear, i.uv + t * float2(2, 0), 0).rgb +
            gSource.SampleLevel(gLinear, i.uv + t * float2(0, -2), 0).rgb + gSource.SampleLevel(gLinear, i.uv + t * float2(0, 2), 0).rgb) * 0.0625;
    sum += (gSource.SampleLevel(gLinear, i.uv + t * float2(-2, -2), 0).rgb + gSource.SampleLevel(gLinear, i.uv + t * float2(2, -2), 0).rgb +
            gSource.SampleLevel(gLinear, i.uv + t * float2(-2, 2), 0).rgb + gSource.SampleLevel(gLinear, i.uv + t * float2(2, 2), 0).rgb) * 0.03125;
    return float4(Prefilter(sum), 1.0);
}

float4 PSBloomUp(VsOut i) : SV_Target0 {
    const float2 t = uTexel;
    float3 sum = gSource.SampleLevel(gLinear, i.uv, 0).rgb * 4.0;
    sum += (gSource.SampleLevel(gLinear, i.uv + t * float2(-1, 0), 0).rgb + gSource.SampleLevel(gLinear, i.uv + t * float2(1, 0), 0).rgb +
            gSource.SampleLevel(gLinear, i.uv + t * float2(0, -1), 0).rgb + gSource.SampleLevel(gLinear, i.uv + t * float2(0, 1), 0).rgb) * 2.0;
    sum += gSource.SampleLevel(gLinear, i.uv + t * float2(-1, -1), 0).rgb + gSource.SampleLevel(gLinear, i.uv + t * float2(1, -1), 0).rgb +
           gSource.SampleLevel(gLinear, i.uv + t * float2(-1, 1), 0).rgb + gSource.SampleLevel(gLinear, i.uv + t * float2(1, 1), 0).rgb;
    return float4(sum / 16.0 * uStrength, 1.0);
}

float4 PSCopy(VsOut i) : SV_Target0 {
    return gSource.SampleLevel(gLinear, i.uv, 0);
}

// Vista con fondo transparente (el tripulante del editor): la mezcla deja el color multiplicado por
// su cobertura; la interfaz lo pega como color puro con su alfa, asi que aqui se divide. Sin esto,
// el pelo suave que sobresale del contorno saldria oscuro.
float4 PSUnpremultiply(VsOut i) : SV_Target0 {
    const float4 c = gSource.Load(int3(i.position.xy, 0));
    return c.a > 1.0e-4 ? float4(c.rgb / c.a, c.a) : float4(0.0, 0.0, 0.0, 0.0);
}

// La nube se calcula a media resolucion y con un punto de partida al azar en cada pixel. Al
// ampliarla se mezcla con sus vecinas para que no quede grano ni trama, pero no a traves del
// borde de lo opaco: alli la transparencia cambia de golpe y la vecina no cuenta.
// gBloom lleva aqui la profundidad de la escena a resolucion completa (Z invertida: 0 = cielo).
// Cada texel de la nube se calculo con la profundidad de su centro; solo cuentan los de una
// profundidad parecida a la de este pixel. Sin esto, en el contorno de un planeta los pixeles de
// cielo cogian la nube del planeta (casi sin niebla) y dejaban un borde negro.
float DepthKey(float d) { return d > 0.0 ? -log(d) : 40.0; }

float4 PSNebulaUpsample(VsOut i) : SV_Target0 {
    float w, h;
    gSource.GetDimensions(w, h);
    const float2 size = float2(w, h);
    const float key = DepthKey(gBloom.SampleLevel(gLinear2, i.uv, 0).r);
    const float2 at = i.uv * size - 0.5;
    const int2 base = int2(floor(at));
    float4 sum = float4(0, 0, 0, 0);
    float total = 0.0;
    [unroll] for (int y = -2; y <= 3; ++y) {
        [unroll] for (int x = -2; x <= 3; ++x) {
            const int2 texel = clamp(base + int2(x, y), int2(0, 0), int2(size) - 1);
            const float2 centerUv = (float2(texel) + 0.5) / size;
            const float4 s = gSource.Load(int3(texel, 0));
            const float2 d = float2(texel) - at;
            const float same = DepthKey(gBloom.SampleLevel(gLinear2, centerUv, 0).r) - key;
            // Casi plano en 4 x 4 texeles: asi entra el patron de Bayer completo de la nube.
            const float weight = exp(-dot(d, d) / 9.0) * exp(-min(abs(same) * 6.0, 60.0)) + 1e-12;
            sum += s * weight;
            total += weight;
        }
    }
    return sum / total;
}

// Censura: la piel a la vista, a media resolucion y multiplicada por la mascara (gBloom, canal B),
// para desenfocarla sin que se cuele el fondo ni lo que haya delante.
float4 PSCensorSource(VsOut i) : SV_Target0 {
    uint w, h;
    gSource.GetDimensions(w, h);
    const int2 last = int2(w, h) - 1;
    const int2 base = int2(i.position.xy) * 2;
    float4 sum = float4(0, 0, 0, 0);
    [unroll] for (int y = 0; y < 2; ++y) {
        [unroll] for (int x = 0; x < 2; ++x) {
            const int3 at = int3(min(base + int2(x, y), last), 0);
            const float skin = step(0.5, gBloom.Load(at).b);
            sum += float4(gSource.Load(at).rgb * skin, skin);
        }
    }
    return sum * 0.25;
}

// Cambia los pixeles marcados por la media de la piel de alrededor en un circulo del radio que pide la
// mascara (gBloom). gSource es la imagen de PSCensorSource con sus reducciones: cada muestra sale de la
// reduccion cuyo texel mide como el hueco entre muestras, asi el resultado es liso con cualquier radio.
static const int kCensorSamples = 40;

float4 PSCensorBlur(VsOut i) : SV_Target0 {
    const float4 mask = gBloom.Load(int3(i.position.xy, 0));
    if (mask.r < 1.0 / 512.0) discard;
    float w, h;
    gSource.GetDimensions(w, h);
    const float radius = max(mask.g * h, 1.0);  // en texeles de la primera reduccion
    const float lod = max(log2(radius * 0.30), 0.0);
    const float2 texel = 1.0 / float2(w, h);
    float4 sum = float4(0, 0, 0, 0);
    [unroll] for (int k = 0; k < kCensorSamples; ++k) {
        // Espiral aurea: las muestras llenan el circulo por igual; las de fuera pesan menos.
        const float q = (k + 0.5) / kCensorSamples;
        const float angle = k * 2.39996323;
        const float2 offset = float2(cos(angle), sin(angle)) * sqrt(q) * radius;
        sum += gSource.SampleLevel(gLinear, i.uv + offset * texel, lod) * exp(-2.0 * q);
    }
    return float4(sum.rgb / max(sum.a, 1e-5), saturate(mask.r));
}

cbuffer CompositeCB : register(b0, space3) {
    float uBloomStrength;
    float uExposure;
    float uVignette;
    float uAberration;
    float uGrain;
    float uTime;
    float2 uCompositePad;
};

// Lo oscuro y lo medio quedan intactos (la nebulosa tenue no se hunde en negro); a partir de 0,6
// la luz se comprime poco a poco hacia 1, canal a canal, asi que lo muy brillante se apaga hacia
// el blanco en vez de saturar en un color chillon o quemarse de golpe.
float3 ToneMap(float3 c) {
    const float k = 0.60;
    const float3 over = max(c - k, 0.0);
    return min(c, k) + (1.0 - k) * (1.0 - exp(-over / (1.0 - k)));
}

float Noise(float2 p) {
    return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453);
}

float4 PSComposite(VsOut i) : SV_Target0 {
    const float2 centered = i.uv - 0.5;
    const float corner = dot(centered, centered) * 2.0;

    float3 color;
    if (uAberration > 0.0) {
        // Las lentes separan los colores hacia las esquinas.
        const float2 shift = centered * corner * uAberration * 2.0;
        color.r = gSource.SampleLevel(gLinear, i.uv + shift, 0).r;
        color.g = gSource.SampleLevel(gLinear, i.uv, 0).g;
        color.b = gSource.SampleLevel(gLinear, i.uv - shift, 0).b;
    } else {
        color = gSource.SampleLevel(gLinear, i.uv, 0).rgb;
    }

    if (uBloomStrength > 0.0) color += gBloom.SampleLevel(gLinear2, i.uv, 0).rgb * uBloomStrength;
    color = ToneMap(color * uExposure);
    color *= 1.0 - uVignette * smoothstep(0.1, 1.0, corner);
    if (uGrain > 0.0) color += (Noise(i.position.xy + frac(uTime) * 91.7) - 0.5) * uGrain;
    return float4(color, 1.0);
}

// Holograma adaptativo: la interfaz se dibuja aparte (gBloom, con el color ya multiplicado por su
// opacidad) y aqui se mezcla con la escena pixel a pixel, como un cursor invertido.
//  - El fondo del menu se oscurece un poco entero, y algo mas en un halo alrededor de la interfaz:
//    una sombra suave que despega las letras del gas.
//  - Lo decorativo (lineas, marcos, rellenos: lo poco opaco) va en rojo anaranjado intenso.
//  - Las letras (lo opaco) se adaptan a lo que tienen detras: sobre el nucleo amarillo se vuelven
//    granate oscuro, sobre el gas rojo se encienden en un rosa claro y sobre el cielo, morado o
//    gris conservan su color, algo mas brillante.
// Lo oscuro de la interfaz (placas, sombra del visor) no cambia. Sale con la mezcla de la nube:
// color sumado y lo de detras atenuado por el alfa que se devuelve.
static const float kDim = 0.12;     // oscurecimiento de todo el fondo del menu
static const float kShadow = 0.55;  // fuerza de la sombra alrededor de la interfaz

float4 PSHologram(VsOut i) : SV_Target0 {
    float w, hgt;
    gBloom.GetDimensions(w, hgt);
    const float scale = w / 1600.0;

    // Sombra: cuanta interfaz que emite luz hay alrededor, en dos anillos (3 y 7 pixeles).
    float shadow = 0.0;
    float plate = 1.0;  // la menor opacidad alrededor: alta si el pixel esta sobre una placa de la interfaz
    [unroll] for (int k = 0; k < 8; ++k) {
        const float ang = k * 0.785398;
        const float2 dir = float2(cos(ang), sin(ang)) / float2(w, hgt) * scale;
        const float4 near = gBloom.SampleLevel(gLinear2, i.uv + dir * 3.0, 0);
        const float4 far = gBloom.SampleLevel(gLinear2, i.uv + dir * 7.0, 0);
        plate = min(plate, far.a);
        shadow += near.a * saturate(max(near.r, max(near.g, near.b)) / max(near.a, 1e-3) * 2.0 - 0.4) * 0.09;
        shadow += far.a * saturate(max(far.r, max(far.g, far.b)) / max(far.a, 1e-3) * 2.0 - 0.4) * 0.035;
    }
    const float behind = (1.0 - kDim) * (1.0 - kShadow * saturate(shadow));

    const float4 h = gBloom.SampleLevel(gLinear2, i.uv, 0);
    if (h.a < 1.0 / 512.0) return float4(0.0, 0.0, 0.0, behind);
    float3 c = h.rgb / h.a;

    // Lo que se ve detras, desenfocado en un circulo de unos 20 pixeles: asi el color cambia por
    // zonas suaves y un boton relleno no se mancha con cada hebra de gas.
    float sw, sh;
    gSource.GetDimensions(sw, sh);
    const float2 r = 20.0 / float2(sw, sh) * (sw / 1600.0);
    float3 sum = gSource.SampleLevel(gLinear, i.uv, 0).rgb;
    [unroll] for (int j = 0; j < 8; ++j) {
        const float ang = j * 0.785398 + 0.39;
        sum += gSource.SampleLevel(gLinear, i.uv + float2(cos(ang), sin(ang)) * r, 0).rgb;
    }
    const float3 s = ToneMap(sum / 9.0 * uExposure);

    const float peak = max(s.r, max(s.g, s.b));
    const float warm = saturate((s.r - max(s.g * 0.85, s.b)) / max(peak, 1e-3) * 1.8);  // cuanto tira a rojo
    // Amarillo y blanco tienen mucho verde; el rojo y el naranja, poco. (La escena aun no lleva el
    // bloom, que en el nucleo suma bastante: por eso el umbral es bajo.)
    const float brightRaw = smoothstep(0.26, 0.48, s.g);
    // Sobre una placa propia el fondo ya no cuenta: las letras de un boton no se adaptan al gas.
    const float free = 1.0 - smoothstep(0.22, 0.42, plate);
    const float bright = brightRaw * free;
    const float redMid = warm * smoothstep(0.08, 0.28, peak) * (1.0 - brightRaw) * free;

    const float glow = max(c.r, max(c.g, c.b));
    const float emit = smoothstep(0.22, 0.50, glow);       // solo lo que emite luz se adapta
    const float text = smoothstep(0.38, 0.70, h.a);        // letras y trazos gruesos: lo opaco
    const float deco = emit * (1.0 - text);                // lineas finas, marcos y rellenos

    // Decoracion en rojo anaranjado intenso; los blancos de las letras, con tinte rojizo.
    c = lerp(c, float3(1.0, 0.36, 0.12) * max(glow, 0.85), deco);
    c = lerp(c, c * float3(1.0, 0.66, 0.58), saturate((min(c.r, min(c.g, c.b)) - 0.55) * 3.0));

    const float3 hot = float3(1.0, 0.70, 0.60);      // claro, con el tinte rojo del visor
    const float3 dark = float3(0.16, 0.025, 0.02);   // granate muy oscuro, no negro
    float3 o = lerp(c, hot, redMid * emit * text);
    o = lerp(o, dark, bright * emit);
    // Sobre el cielo oscuro las letras y lineas suben un poco de brillo y de opacidad.
    const float sky = (1.0 - bright) * (1.0 - redMid) * emit;
    o = min(o * (1.0 + 0.30 * sky), 1.0);
    // La silueta oscura necesita mas cuerpo que la luz para verse sobre el amarillo.
    const float a = saturate(h.a * (1.0 + (bright * 2.2 + redMid * 0.9) * emit + 0.30 * sky));
    return float4(o * a, (1.0 - a) * behind);
}
