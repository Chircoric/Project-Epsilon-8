// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// SurfaceMaterials.cpp - Texturas de material del interior, con ruido que se repite sin costura.

#include "game/SurfaceMaterials.h"

#include <algorithm>
#include <cmath>

namespace game {

namespace {

constexpr float kPi = 3.14159265f;

std::uint32_t Mix(std::uint32_t h) {
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;
    return h;
}

float Lattice(int x, int y, std::uint32_t seed) {
    return static_cast<float>(Mix(static_cast<std::uint32_t>(x) * 0x9E3779B1u ^ Mix(static_cast<std::uint32_t>(y) + seed * 0x85EBCA77u)) >> 8) / 16777215.0f;
}

float Smooth(float t) { return t * t * (3.0f - 2.0f * t); }

// Ruido de valor de cellsX x cellsY celdas en toda la textura: el borde derecho empalma con el
// izquierdo y el de abajo con el de arriba. u y v van de 0 a 1.
float Value(float u, float v, int cellsX, int cellsY, std::uint32_t seed) {
    const float x = u * static_cast<float>(cellsX), y = v * static_cast<float>(cellsY);
    const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    const float sx = Smooth(x - static_cast<float>(x0)), sy = Smooth(y - static_cast<float>(y0));
    const auto at = [&](int i, int j) { return Lattice(((i % cellsX) + cellsX) % cellsX, ((j % cellsY) + cellsY) % cellsY, seed); };
    const float top = at(x0, y0) + (at(x0 + 1, y0) - at(x0, y0)) * sx;
    const float bottom = at(x0, y0 + 1) + (at(x0 + 1, y0 + 1) - at(x0, y0 + 1)) * sx;
    return top + (bottom - top) * sy;
}

// Varias capas, cada una con el doble de celdas: sigue repitiendose sin costura.
float Fbm(float u, float v, int cellsX, int cellsY, int octaves, std::uint32_t seed) {
    float sum = 0.0f, amplitude = 0.5f, total = 0.0f;
    for (int k = 0; k < octaves; ++k) {
        sum += Value(u, v, cellsX << k, cellsY << k, seed + static_cast<std::uint32_t>(k) * 101u) * amplitude;
        total += amplitude;
        amplitude *= 0.5f;
    }
    return sum / total;
}

float SmoothStep(float a, float b, float x) { return Smooth(std::clamp((x - a) / (b - a), 0.0f, 1.0f)); }

std::uint32_t Pack(float r, float g, float b) {
    const auto byte = [](float x) { return static_cast<std::uint32_t>(std::clamp(x, 0.0f, 1.0f) * 255.0f + 0.5f); };
    return byte(r) | byte(g) << 8 | byte(b) << 16 | 0xFF000000u;
}

// Lo que cambia pixel a pixel antes de empaquetar: color (gris), rugosidad, metal y altura.
struct Texel {
    float color = 1, rough = 0.5f, metal = 0, height = 0;
};

// Arañazos: rayas finas de un pixel que dan la vuelta por los bordes. mark recibe cada pixel tocado.
template <typename Mark>
void Scratches(int size, int count, float shortest, float longest, std::uint32_t seed, Mark mark) {
    for (int k = 0; k < count; ++k) {
        const auto r = [&](int n) { return static_cast<float>(Mix(seed + static_cast<std::uint32_t>(k) * 7919u + static_cast<std::uint32_t>(n) * 104729u) >> 8) / 16777215.0f; };
        const float x0 = r(0) * static_cast<float>(size), y0 = r(1) * static_cast<float>(size);
        // Casi todos van en la misma direccion, como los de un suelo por el que se camina.
        const float angle = (r(2) < 0.7f ? 0.25f * (r(3) - 0.5f) : r(3) * kPi) + (r(4) < 0.5f ? 0.0f : kPi * 0.5f);
        const float length = (shortest + (longest - shortest) * r(5)) * static_cast<float>(size);
        const float depth = 0.5f + 0.5f * r(6);
        const int steps = static_cast<int>(length);
        for (int s = 0; s < steps; ++s) {
            const int x = static_cast<int>(x0 + std::cos(angle) * static_cast<float>(s));
            const int y = static_cast<int>(y0 + std::sin(angle) * static_cast<float>(s));
            // Se afinan hacia las puntas.
            const float t = static_cast<float>(s) / static_cast<float>(std::max(steps - 1, 1));
            mark(((x % size) + size) % size, ((y % size) + size) % size, depth * std::sin(kPi * t));
        }
    }
}

SurfaceImages Bake(int size, const std::vector<Texel>& texels, float bumpStrength) {
    SurfaceImages out;
    out.size = size;
    const std::size_t n = static_cast<std::size_t>(size) * static_cast<std::size_t>(size);
    out.color.resize(n);
    out.normal.resize(n);
    out.orm.resize(n);
    const auto h = [&](int x, int y) { return texels[static_cast<std::size_t>(((y % size) + size) % size) * static_cast<std::size_t>(size) + static_cast<std::size_t>(((x % size) + size) % size)].height; };
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const std::size_t i = static_cast<std::size_t>(y) * static_cast<std::size_t>(size) + static_cast<std::size_t>(x);
            const Texel& t = texels[i];
            out.color[i] = Pack(t.color, t.color, t.color);
            out.orm[i] = Pack(1.0f, t.rough, t.metal);
            // La V de la imagen crece hacia abajo y el verde de un mapa OpenGL apunta hacia arriba.
            const float dx = (h(x + 1, y) - h(x - 1, y)) * 0.5f * bumpStrength;
            const float dy = (h(x, y + 1) - h(x, y - 1)) * 0.5f * bumpStrength;
            const float inv = 1.0f / std::sqrt(dx * dx + dy * dy + 1.0f);
            out.normal[i] = Pack(0.5f - 0.5f * dx * inv, 0.5f + 0.5f * dy * inv, 0.5f + 0.5f * inv);
        }
    }
    return out;
}

template <typename Fill>
std::vector<Texel> Each(int size, Fill fill) {
    std::vector<Texel> texels(static_cast<std::size_t>(size) * static_cast<std::size_t>(size));
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x)
            texels[static_cast<std::size_t>(y) * static_cast<std::size_t>(size) + static_cast<std::size_t>(x)] =
                fill((static_cast<float>(x) + 0.5f) / static_cast<float>(size), (static_cast<float>(y) + 0.5f) / static_cast<float>(size));
    return texels;
}

// Acrilico satinado sobre chapa: piel de naranja muy fina, un brillo amplio y suave (rugosidad
// alrededor de 0,38) y algun arañazo que deja ver el metal.
SurfaceImages Paint() {
    constexpr int kSize = 512;
    std::vector<Texel> t = Each(kSize, [](float u, float v) {
        Texel e;
        const float peel = Fbm(u, v, 160, 160, 2, 1);
        const float mottle = Fbm(u, v, 4, 4, 4, 2);
        e.height = peel * 0.55f;
        e.color = 0.93f + 0.07f * mottle;
        e.rough = 0.33f + 0.10f * Fbm(u, v, 6, 6, 3, 3) + 0.04f * peel;
        e.metal = 0.0f;
        return e;
    });
    // Pocos y finos: la pintura de una nave en servicio esta cuidada.
    Scratches(kSize, 10, 0.015f, 0.05f, 4, [&](int x, int y, float depth) {
        Texel& e = t[static_cast<std::size_t>(y) * kSize + static_cast<std::size_t>(x)];
        e.height -= 0.3f * depth;
        e.rough = std::min(e.rough, 0.36f - 0.10f * depth);
        e.metal = std::max(e.metal, 0.35f * depth);
    });
    return Bake(kSize, t, 0.25f);
}

// Acero cepillado: rayas finas a lo largo de U, que alargan el brillo de las lamparas.
SurfaceImages Metal() {
    constexpr int kSize = 512;
    const std::vector<Texel> t = Each(kSize, [](float u, float v) {
        Texel e;
        const float streak = Fbm(u, v, 2, 160, 3, 11);
        const float fine = Value(u, v, 6, 512, 12);
        const float mottle = Fbm(u, v, 3, 3, 3, 13);
        e.height = 0.55f * streak + 0.45f * fine;
        e.color = (0.89f + 0.11f * (0.6f * streak + 0.4f * fine)) * (0.95f + 0.05f * mottle);
        e.rough = 0.18f + 0.13f * streak + 0.05f * fine + 0.05f * mottle;
        e.metal = 1.0f;
        return e;
    });
    return Bake(kSize, t, 0.35f);
}

// Chapa del suelo: acero con un recubrimiento gastado de forma suave, sin manchas con borde. El
// desgaste va a escala de metros (una o dos zonas por textura): donde mas se pisa, el recubrimiento
// se aclara y brilla y asoma algo de metal; donde no, queda un velo de polvo mate. Encima, un grano
// fino, picaduras y arañazos cortos que siguen sobre todo el sentido de la marcha.
SurfaceImages Deck() {
    constexpr int kSize = 512;
    std::vector<Texel> t = Each(kSize, [](float u, float v) {
        Texel e;
        const float wear = Fbm(u, v, 2, 2, 3, 22);    // pulido a escala de metros, sin umbral duro
        const float dust = Fbm(u, v, 3, 3, 3, 23);    // velo de polvo, igual de suave
        const float tone = Fbm(u, v, 8, 8, 3, 21);    // variacion leve del recubrimiento
        const float grain = Fbm(u, v, 96, 96, 2, 26); // grano fino de la pintura
        const float pits = Fbm(u, v, 72, 72, 2, 24);
        const float polish = SmoothStep(0.35f, 0.75f, wear);
        const float dirt = SmoothStep(0.40f, 0.80f, dust) * (1.0f - 0.7f * polish);
        e.height = 0.30f * pits + 0.15f * grain;
        e.color = 0.80f + 0.04f * tone + 0.03f * grain + 0.07f * polish - 0.09f * dirt;
        e.rough = 0.52f + 0.04f * tone + 0.04f * grain - 0.14f * polish + 0.10f * dirt;
        e.metal = 0.30f + 0.30f * polish - 0.10f * dirt;
        return e;
    });
    Scratches(kSize, 260, 0.006f, 0.04f, 25, [&](int x, int y, float depth) {
        Texel& e = t[static_cast<std::size_t>(y) * kSize + static_cast<std::size_t>(x)];
        e.height -= 0.25f * depth;
        e.color = std::min(1.0f, e.color + 0.06f * depth);
        e.rough = std::max(0.25f, e.rough - 0.10f * depth);
        e.metal = std::max(e.metal, 0.7f * depth);
    });
    return Bake(kSize, t, 1.0f);
}

// Goma o plastico negro: grano punteado y mate.
SurfaceImages Rubber() {
    constexpr int kSize = 256;
    const std::vector<Texel> t = Each(kSize, [](float u, float v) {
        Texel e;
        const float grain = Fbm(u, v, 96, 96, 2, 31);
        e.height = grain;
        e.color = 0.90f + 0.10f * Fbm(u, v, 8, 8, 3, 32);
        e.rough = 0.68f + 0.12f * grain;
        e.metal = 0.0f;
        return e;
    });
    return Bake(kSize, t, 1.4f);
}

// Tapiceria: un tejido de hilos que pasan por encima y por debajo.
SurfaceImages Fabric() {
    constexpr int kSize = 256;
    constexpr int kThreads = 64;
    const std::vector<Texel> t = Each(kSize, [](float u, float v) {
        Texel e;
        const float tu = u * kThreads, tv = v * kThreads;
        const bool across = ((static_cast<int>(tu) + static_cast<int>(tv)) & 1) != 0;
        const float thread = across ? std::sin(kPi * (tu - std::floor(tu))) : std::sin(kPi * (tv - std::floor(tv)));
        const float fuzz = Fbm(u, v, 128, 128, 2, 41);
        e.height = thread * 0.8f + fuzz * 0.2f;
        e.color = 0.80f + 0.14f * thread + 0.06f * Fbm(u, v, 6, 6, 3, 42);
        e.rough = 0.90f + 0.08f * fuzz;
        e.metal = 0.0f;
        return e;
    });
    return Bake(kSize, t, 1.0f);
}

// Pintura en polvo (armarios electricos, carcasas): un grano fino que se nota de cerca y un brillo
// apagado y ancho, nada de espejo.
SurfaceImages Powder() {
    constexpr int kSize = 512;
    const std::vector<Texel> t = Each(kSize, [](float u, float v) {
        Texel e;
        const float pebble = Fbm(u, v, 128, 128, 2, 51);
        const float mottle = Fbm(u, v, 5, 5, 3, 52);
        e.height = pebble;
        e.color = 0.94f + 0.06f * mottle;
        e.rough = 0.52f + 0.08f * pebble + 0.05f * mottle;
        e.metal = 0.0f;
        return e;
    });
    return Bake(kSize, t, 0.6f);
}

// Cristal: liso y muy brillante, para que las ventanas devuelvan las lamparas.
SurfaceImages Glass() {
    constexpr int kSize = 4;
    const std::vector<Texel> t = Each(kSize, [](float, float) {
        Texel e;
        e.rough = 0.06f;
        return e;
    });
    return Bake(kSize, t, 0.0f);
}

// Cuero: granos irregulares separados por surcos (celdas de Voronoi sin costura), pliegues largos y un
// brillo que se gasta en lo alto del grano.
SurfaceImages Leather() {
    constexpr int kSize = 512;
    // La distancia al borde de la celda: 0 en el surco.
    const auto grain = [](float u, float v, int cells, std::uint32_t seed) {
        const float x = u * static_cast<float>(cells), y = v * static_cast<float>(cells);
        const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
        float first = 9.0f, second = 9.0f;
        for (int j = y0 - 1; j <= y0 + 1; ++j)
            for (int i = x0 - 1; i <= x0 + 1; ++i) {
                const int a = (i + cells) % cells, b = (j + cells) % cells;
                const float d = std::hypot(static_cast<float>(i) + Lattice(a, b, seed) - x, static_cast<float>(j) + Lattice(a, b, seed + 1u) - y);
                if (d < first) second = first, first = d;
                else second = std::min(second, d);
            }
        return second - first;
    };
    const std::vector<Texel> t = Each(kSize, [&](float u, float v) {
        Texel e;
        // Las celdas se deforman con ruido: sin eso se ven como un panal.
        const float wu = u + 0.025f * (Fbm(u, v, 8, 8, 3, 61) - 0.5f), wv = v + 0.025f * (Fbm(u, v, 8, 8, 3, 62) - 0.5f);
        const float big = SmoothStep(0.0f, 0.35f, grain(wu - std::floor(wu), wv - std::floor(wv), 13, 63));
        const float small = SmoothStep(0.0f, 0.30f, grain(wu - std::floor(wu), wv - std::floor(wv), 36, 65));
        const float crease = 1.0f - SmoothStep(0.0f, 0.09f, std::abs(Fbm(u, v, 2, 4, 3, 67) - 0.5f));
        const float mottle = Fbm(u, v, 4, 4, 4, 68);
        e.height = 0.65f * big + 0.35f * small - 0.7f * crease;
        e.color = 0.68f + 0.18f * big + 0.04f * small + 0.12f * mottle - 0.22f * crease;
        e.rough = 0.34f - 0.12f * big * mottle + 0.16f * crease;
        e.metal = 0.0f;
        return e;
    });
    return Bake(kSize, t, 3.0f);
}

std::string Base(const std::string& name) {
    // Blender numera los repetidos ("panel.001"): cuenta el nombre de antes del punto.
    const std::size_t dot = name.find('.');
    return dot == std::string::npos ? name : name.substr(0, dot);
}

}  // namespace

Surface SurfaceOf(const std::string& material, float metallic, float roughness, float emissive) {
    const std::string name = Base(material);
    if (name == "cristal" || name == "vaso") return Surface::Glass;
    if (emissive > 0.0f) return Surface::Plain;
    for (const char* paint : {"casco", "panel", "oscuro", "valvula", "extintor", "tecla", "blanco", "caja", "placa", "etiqueta", "magneto"})
        if (name == paint) return Surface::Paint;
    if (name == "carcasa" || name == "armario") return Surface::Powder;
    for (const char* metal : {"metal", "perno", "rejilla", "cobre"})
        if (name == metal) return Surface::Metal;
    if (name == "chapa" || name == "suelo") return Surface::Deck;
    if (name == "negro") return Surface::Rubber;
    for (const char* cloth : {"tela", "almohada", "sabana"})
        if (name == cloth) return Surface::Fabric;
    if (name.empty()) return Surface::Plain;
    if (metallic >= 0.7f) return Surface::Metal;
    if (roughness >= 0.85f) return Surface::Rubber;
    return Surface::Paint;
}

SurfaceImages MakeSurfaceImages(Surface surface) {
    switch (surface) {
        case Surface::Paint: return Paint();
        case Surface::Metal: return Metal();
        case Surface::Deck: return Deck();
        case Surface::Rubber: return Rubber();
        case Surface::Fabric: return Fabric();
        case Surface::Glass: return Glass();
        case Surface::Powder: return Powder();
        case Surface::Leather: return Leather();
        default: return {};
    }
}

}  // namespace game
