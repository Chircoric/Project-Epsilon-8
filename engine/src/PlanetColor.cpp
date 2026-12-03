// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// PlanetColor.cpp - Paletas por composicion, tabla de variantes y colorimetria.
#include "epsilon/PlanetColor.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace eps::astro {
namespace {

double Smooth(double e0, double e1, double x) {
    const double t = std::clamp((x - e0) / (e1 - e0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

Vec3f Lerp(const Vec3f& a, const Vec3f& b, float t) { return a + (b - a) * t; }
Palette Lerp(const Palette& a, const Palette& b, float t) { return {Lerp(a.dark, b.dark, t), Lerp(a.mid, b.mid, t), Lerp(a.light, b.light, t)}; }

// Seccion 4.1 del plan de color: meta del suelo ya dibujado, bajo luz blanca. Basalto, ferroso, silicato y
// carbonaceo llevan un tono propio algo mas marcado (misma claridad): gris frio, pardo rojizo, crema y sepia.
constexpr std::array<Palette, static_cast<std::size_t>(SolidFamily::Count)> kFamilies = {{
    {Hex(0x353F44), Hex(0x6C797F), Hex(0x9CA9B0)},  // gris basaltico (Luna), algo frio
    {Hex(0x412D23), Hex(0x715649), Hex(0x9F8274)},  // ferroso, pardo rojizo
    {Hex(0x726656), Hex(0xAC9D88), Hex(0xD9CAB4)},  // silicato claro, crema
    {Hex(0x231C18), Hex(0x413833), Hex(0x635954)},  // carbonaceo, sepia
    {Hex(0x4D2B1C), Hex(0xA85730), Hex(0xE69E66)},  // oxido (el de antes)
    {Hex(0x7A5A1E), Hex(0xCFA83A), Hex(0xF0DE86)},  // azufrado (Io)
}};
constexpr const char* kFamilyNames[] = {"basalto", "ferroso", "silicato", "carbonaceo", "oxido", "azufrado"};

// La tabla de variantes. Orden = prioridad: la primera que se cumple manda, asi que lo raro va
// antes que lo comun. Colores: oscuro, medio y claro, en valores de pantalla.
double Earths(const BodyData& b) { return b.mass / kEarthMass; }
bool Gaseous(const BodyData& b) { return b.kind == PlanetClass::GasGiant || b.kind == PlanetClass::HotJupiter; }
// Luna helada: con hielo en buena parte de la superficie o mucha agua y hielos en su masa.
bool IcyMoon(const BodyData& b) { return b.kind == PlanetClass::Moon && (b.materials.iceCap >= 0.5 || b.materials.water + b.materials.ices >= 0.3); }

// No es constante: los ajustes en vivo (mas abajo) cambian sus colores, su azar y param1 y param2.
VariantInfo kVariants[] = {
    // Terrestres (mar, tierra, cumbres).
    // Planeta ojo: acoplado a su estrella, con el mar bajo ella, un anillo de tierra y la cara de noche helada.
    // Terrestres y helados (estos pasan a dibujarse como terrestres); la mitad de los que cumplen.
    {PlanetVariant::EyeWorld, "planeta-ojo", "Planeta ojo",
     [](const BodyData& b, const StarData&) { return (b.kind == PlanetClass::Terran || b.kind == PlanetClass::Ice) && b.tidallyLocked; },
     0.5f, {Hex(0x1E4F8A), Hex(0x7C8A66), Hex(0xDCE6EE)}, 0.0f, 0.0f, VariantEffect::Eye},
    {PlanetVariant::RedDwarfFlora, "flora-roja", "Vegetacion de enana roja",
     [](const BodyData& b, const StarData& host) { return b.kind == PlanetClass::Terran && b.materials.life && host.temperature < 4000.0; },
     1.0f, {Hex(0x12243F), Hex(0x6A2C44), Hex(0x8A7466)}, 0.0f, 0.0f, VariantEffect::None},
    {PlanetVariant::OceanWorld, "oceano-global", "Oceano global",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::Terran && b.materials.ocean >= 0.82; },
     1.0f, {Hex(0x0F2F6E), Hex(0x5F7A4A), Hex(0x8E9478)}, 0.0f, 0.0f, VariantEffect::None, {.cloudsMin = 0.5f}},
    {PlanetVariant::AridWorld, "mundo-arido", "Mundo arido",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::Terran && b.materials.ocean <= 0.40; },
     1.0f, {Hex(0x1F4A6B), Hex(0xA9825A), Hex(0xC9B08A)}, 0.0f, 0.0f, VariantEffect::None},
    // Desiertos.
    {PlanetVariant::SaltDesert, "desierto-salino", "Desierto salino",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::Desert && b.materials.rust < 0.62 && b.materials.water >= 0.008; },
     1.0f, {Hex(0xB9A995), Hex(0xE3DACB), Hex(0xF7F3EA)}, 0.0f, 0.0f, VariantEffect::None},
    {PlanetVariant::BasaltDesert, "desierto-basaltico", "Desierto basaltico",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::Desert && b.materials.iron >= 0.58 && b.materials.rust < 0.58; },
     1.0f, {Hex(0x1E1B1A), Hex(0x3E3631), Hex(0x8A6A4E)}, 0.0f, 0.0f, VariantEffect::None},
    // Rocas.
    {PlanetVariant::BareDarkRock, "roca-oscura", "Roca desnuda oscura",
     [](const BodyData& b, const StarData&) {
         const Materials& m = b.materials;
         return b.kind == PlanetClass::Rock && b.tidallyLocked && m.pressure <= 1.0e-6 && m.carbon < 0.15 && m.iron < 0.45;
     },
     1.0f, {Hex(0x262422), Hex(0x44403B), Hex(0x6A645C)}, 0.0f, 0.0f, VariantEffect::None},
    // Lava (corteza, roca, brillo).
    {PlanetVariant::CarbonLava, "lava-carbono", "Lava de carbono",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::Lava && b.materials.carbon >= 0.42; },
     1.0f, {Hex(0x0D0C0D), Hex(0x242021), Hex(0xC23A10)}, 0.0f, 0.0f, VariantEffect::None},
    // Oceano de magma: tan caliente que apenas queda corteza, y menos aun bajo la estrella (licencia de juego).
    {PlanetVariant::MagmaOcean, "oceano-magma", "Oceano de magma",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::Lava && b.temperature >= 1000.0; },
     1.0f, {Hex(0x1A0A06), Hex(0xF0701E), Hex(0xFFC75A)}, 0.0f, 0.0f, VariantEffect::MagmaOcean},
    // Gaseosos.
    {PlanetVariant::BlackJupiter, "jupiter-negro", "Jupiter negro",
     [](const BodyData& b, const StarData&) { return Gaseous(b) && b.temperature >= 900.0 && b.materials.carbon >= 0.5; },
     1.0f, {Hex(0x08060A), Hex(0x161016), Hex(0x3A1C18)}, 0.0f, 0.0f, VariantEffect::None, {.glow = 0.55f}},
    // Jupiter de dos caras (HD 189733 b): azul de bruma, y por encima de 900 K un brillo rojizo en la cara de dia.
    // Todos los demas jupiteres calientes; las bandas, en bruma (laminar).
    {PlanetVariant::TwoFacedJupiter, "jupiter-dos-caras", "Jupiter de dos caras",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::HotJupiter; },
     1.0f, {Hex(0x0C1024), Hex(0x1C3F8C), Hex(0x8A2A10)}, 0.6f, 0.0f, VariantEffect::DayGlow},
    {PlanetVariant::MagentaGiant, "gigante-magenta", "Gigante joven magenta",
     [](const BodyData& b, const StarData&) { return Gaseous(b) && Earths(b) > 1000.0 && b.temperature < 90.0; },
     1.0f, {Hex(0x3A1830), Hex(0x7C3560), Hex(0xB86A8E)}, 0.0f, 0.0f, VariantEffect::None},
    // Como Saturno: bandas lisas y paralelas (flujo laminar, param1) y anillos (param2 = su opacidad).
    // Gigantes de masa parecida a la suya y bastante frios para que el hielo de los anillos dure (menos de
    // 150 K); la mitad de los que cumplen.
    {PlanetVariant::RingedGiant, "gigante-anillado", "Gigante anillado",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::GasGiant && Earths(b) >= 40.0 && Earths(b) <= 400.0 && b.temperature < 150.0; },
     0.5f, {Hex(0x8A6A3C), Hex(0xC8A262), Hex(0xEAD9A8)}, 0.9f, 1.0f, VariantEffect::None, {.relief = 1.6f}},
    {PlanetVariant::PaleSaturn, "saturno-palido", "Saturno palido",
     [](const BodyData& b, const StarData&) { return Gaseous(b) && Earths(b) < 150.0; },
     1.0f, {Hex(0xA8895F), Hex(0xDEC493), Hex(0xF3E6C4)}, 0.0f, 0.0f, VariantEffect::None, {.relief = 0.75f}},
    {PlanetVariant::HazySubNeptune, "subneptuno-brumoso", "Subneptuno brumoso",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::IceGiant && Earths(b) < 12.0; },
     1.0f, {Hex(0x8E9A94), Hex(0xB7BEB2), Hex(0xD8D6C6)}, 0.0f, 0.0f, VariantEffect::None, {.cloudsMax = 0.05f, .relief = 0.5f}},
    // Enanos helados: la 13 va antes que la 12.
    {PlanetVariant::VeryRedDwarf, "enano-muy-rojo", "Enano muy rojo",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::Ice && Earths(b) < 0.2 && b.temperature < 45.0; },
     1.0f, {Hex(0x3A120C), Hex(0x7A2A18), Hex(0xA84A2E)}, 0.0f, 0.0f, VariantEffect::None, {.paletteIce = true}},
    {PlanetVariant::RedBrownDwarf, "enano-pardo", "Enano pardo rojizo",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::Ice && Earths(b) < 0.06 && b.materials.methane >= 0.25; },
     1.0f, {Hex(0x6E3E2A), Hex(0xA8694A), Hex(0xD9B49A)}, 0.0f, 0.0f, VariantEffect::None, {.paletteIce = true}},
    // Un tercio de los demas enanos pequenos: la mancha roja de Haumea (sin su forma alargada).
    {PlanetVariant::RedSpotDwarf, "enano-mancha-roja", "Enano de la mancha roja",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::Ice && Earths(b) < 0.06; },
     1.0f / 3.0f, {Hex(0xB8C0C6), Hex(0xE8ECEF), Hex(0x8E3B2A)}, 0.0f, 0.0f, VariantEffect::RedSpot},
    // Mundos helados grandes que se dibujan como terrestres (licencia de juego, como el planeta ojo): un tercio,
    // todo agua con nubes (TOI-1452 b); otro tercio, continentes bajo el hielo (la Antartida). El resto queda
    // como hielo de estilo Pluton o Europa (sphere.hlsl, Rock).
    {PlanetVariant::SeaWorld, "mundo-oceanico", "Mundo oceanico",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::Ice && Earths(b) >= 0.1; },
     1.0f / 3.0f, {Hex(0x2AA4DC), Hex(0x4FA88C), Hex(0xDCE6EE)}, 0.0f, 0.0f, VariantEffect::SeaWorld, {.cloudsMin = 0.45f}},
    {PlanetVariant::FrozenContinents, "continentes-helados", "Continentes helados",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::Ice && Earths(b) >= 0.1; },
     0.5f, {Hex(0x0F2F6E), Hex(0xA8C4DC), Hex(0xF4F7FA)}, 0.0f, 0.0f, VariantEffect::FrozenContinents, {.cloudsMin = 0.35f}},
    // Lunas heladas, de lo mas raro a lo mas comun. Los colores: oscuro, medio y claro, salvo donde se dice.
    {PlanetVariant::TwoFacedMoon, "luna-dos-caras", "Dos caras",
     [](const BodyData& b, const StarData&) { return IcyMoon(b) && b.materials.carbon >= 0.30 && b.radius >= 500.0 && b.radius <= 1500.0; },
     0.5f, {Hex(0x2A1E17), Hex(0x6A5A4C), Hex(0xCFC9BE)}, 0.0f, 0.0f, VariantEffect::TwoFaced},
    {PlanetVariant::PinkCapMoon, "casquete-rosa", "Casquete rosa",   // claro = el casquete
     [](const BodyData& b, const StarData&) { return IcyMoon(b) && b.temperature < 55.0; },
     0.25f, {Hex(0x9AA89A), Hex(0xCFC8C0), Hex(0xD9A89A)}, 0.0f, 0.0f, VariantEffect::PinkCap},
    {PlanetVariant::WhiteMoon, "luna-blanca", "Luna blanca",         // claro = las rayas del polo sur
     [](const BodyData& b, const StarData&) { return IcyMoon(b) && b.radius < 350.0; },
     0.4f, {Hex(0xC9DCE4), Hex(0xE9EEF2), Hex(0x8FC4D6)}, 0.0f, 0.0f, VariantEffect::WhiteStripes},
    {PlanetVariant::GroovedMoon, "hielo-acanalado", "Hielo acanalado",
     [](const BodyData& b, const StarData&) { return IcyMoon(b) && b.radius > 1800.0; },
     0.5f, {Hex(0x5E544A), Hex(0xA79C8E), Hex(0xD8D4CC)}, 0.0f, 0.0f, VariantEffect::Grooved},
    // Asteroides con nombre (lote 4). Lo raro antes: metalicos, luego los de sales, luego los rocosos.
    {PlanetVariant::MetalAsteroid, "asteroide-metalico", "Asteroide metalico",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::Asteroid && b.materials.iron >= 0.8; },
     1.0f, {Hex(0x4A4744), Hex(0x77716A), Hex(0xB4ACA0)}, 0.0f, 0.0f, VariantEffect::AsteroidMetal},
    {PlanetVariant::SaltAsteroid, "asteroide-sales", "Asteroide de sales",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::Asteroid && b.materials.carbon >= 0.6; },
     0.25f, {Hex(0x2E2C2B), Hex(0x4A4743), Hex(0xE8EEF0)}, 0.0f, 0.0f, VariantEffect::AsteroidSalt},
    {PlanetVariant::BasaltAsteroid, "asteroide-basaltico", "Asteroide basaltico",
     [](const BodyData& b, const StarData&) { return b.kind == PlanetClass::Asteroid && b.materials.iron < 0.8 && b.materials.carbon < 0.3; },
     0.3f, {Hex(0x55504A), Hex(0x8F877C), Hex(0xC9BFB0)}, 0.0f, 0.0f, VariantEffect::AsteroidBasalt},
};

}  // namespace

// --- Colorimetria ----------------------------------------------------------------
Lab ToLab(const Vec3f& srgb) {
    const auto lin = [](double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
    const double r = lin(std::clamp(static_cast<double>(srgb.x), 0.0, 1.0));
    const double g = lin(std::clamp(static_cast<double>(srgb.y), 0.0, 1.0));
    const double b = lin(std::clamp(static_cast<double>(srgb.z), 0.0, 1.0));
    const double X = (0.4124564 * r + 0.3575761 * g + 0.1804375 * b) / 0.95047;
    const double Y = 0.2126729 * r + 0.7151522 * g + 0.0721750 * b;
    const double Z = (0.0193339 * r + 0.1191920 * g + 0.9503041 * b) / 1.08883;
    const auto f = [](double t) { return t > 216.0 / 24389.0 ? std::cbrt(t) : (24389.0 / 27.0 * t + 16.0) / 116.0; };
    const double fx = f(X), fy = f(Y), fz = f(Z);
    return {116.0 * fy - 16.0, 500.0 * (fx - fy), 200.0 * (fy - fz)};
}

// Sharma, Wu y Dalal (2005).
double DeltaE2000(const Lab& x, const Lab& y) {
    constexpr double kDeg = 3.14159265358979323846 / 180.0;
    const double c1 = std::hypot(x.a, x.b), c2 = std::hypot(y.a, y.b);
    const double cm = (c1 + c2) / 2.0;
    const double g = 0.5 * (1.0 - std::sqrt(std::pow(cm, 7) / (std::pow(cm, 7) + std::pow(25.0, 7))));
    const double a1 = x.a * (1.0 + g), a2 = y.a * (1.0 + g);
    const double C1 = std::hypot(a1, x.b), C2 = std::hypot(a2, y.b);
    const auto hue = [&](double b, double a) {
        if (a == 0.0 && b == 0.0) return 0.0;
        const double h = std::atan2(b, a) / kDeg;
        return h < 0.0 ? h + 360.0 : h;
    };
    const double h1 = hue(x.b, a1), h2 = hue(y.b, a2);
    const double dL = y.L - x.L, dC = C2 - C1;
    double dh = 0.0;
    if (C1 * C2 != 0.0) {
        dh = h2 - h1;
        if (dh > 180.0) dh -= 360.0;
        else if (dh < -180.0) dh += 360.0;
    }
    const double dH = 2.0 * std::sqrt(C1 * C2) * std::sin(dh / 2.0 * kDeg);
    const double Lm = (x.L + y.L) / 2.0, Cm = (C1 + C2) / 2.0;
    double hm = h1 + h2;
    if (C1 * C2 != 0.0) {
        if (std::abs(h1 - h2) <= 180.0) hm = (h1 + h2) / 2.0;
        else hm = h1 + h2 < 360.0 ? (h1 + h2 + 360.0) / 2.0 : (h1 + h2 - 360.0) / 2.0;
    }
    const double T = 1.0 - 0.17 * std::cos((hm - 30.0) * kDeg) + 0.24 * std::cos(2.0 * hm * kDeg) + 0.32 * std::cos((3.0 * hm + 6.0) * kDeg) - 0.20 * std::cos((4.0 * hm - 63.0) * kDeg);
    const double dTheta = 30.0 * std::exp(-std::pow((hm - 275.0) / 25.0, 2.0));
    const double Rc = 2.0 * std::sqrt(std::pow(Cm, 7) / (std::pow(Cm, 7) + std::pow(25.0, 7)));
    const double Sl = 1.0 + 0.015 * std::pow(Lm - 50.0, 2.0) / std::sqrt(20.0 + std::pow(Lm - 50.0, 2.0));
    const double Sc = 1.0 + 0.045 * Cm, Sh = 1.0 + 0.015 * Cm * T;
    const double Rt = -std::sin(2.0 * dTheta * kDeg) * Rc;
    return std::sqrt(std::pow(dL / Sl, 2.0) + std::pow(dC / Sc, 2.0) + std::pow(dH / Sh, 2.0) + Rt * (dC / Sc) * (dH / Sh));
}

// --- Solidos ---------------------------------------------------------------------
SolidWeights SolidWeightsOf(const Materials& m) {
    SolidWeights w;
    w.iron = static_cast<float>(Smooth(0.35, 0.55, m.iron));
    w.silicate = static_cast<float>(std::max(0.0, std::min((1.0 - Smooth(0.12, 0.25, m.iron)) * (1.0 - m.carbon / 0.2), 1.0)));  // max: sin -0
    w.carbon = static_cast<float>(Smooth(0.12, 0.32, m.carbon));
    w.oxide = static_cast<float>(Smooth(0.18, 0.45, m.rust));
    w.sulfur = static_cast<float>(Smooth(0.15, 0.50, m.sulfur));
    return w;
}

const Palette& FamilyPalette(SolidFamily family) { return kFamilies[static_cast<std::size_t>(family)]; }
const char* FamilyName(SolidFamily family) { return kFamilyNames[static_cast<std::size_t>(family)]; }

Palette SolidPalette(const Materials& m) {
    const SolidWeights w = SolidWeightsOf(m);
    Palette p = FamilyPalette(SolidFamily::Basalt);
    p = Lerp(p, FamilyPalette(SolidFamily::Iron), w.iron);
    p = Lerp(p, FamilyPalette(SolidFamily::Silicate), w.silicate);
    p = Lerp(p, FamilyPalette(SolidFamily::Carbon), w.carbon);
    p = Lerp(p, FamilyPalette(SolidFamily::Oxide), w.oxide);
    return Lerp(p, FamilyPalette(SolidFamily::Sulfur), w.sulfur);
}

SolidFamily DominantFamily(const Materials& m) {
    const SolidWeights w = SolidWeightsOf(m);
    // Lo que queda de cada capa tras las que se pintan encima.
    const float layer[] = {w.iron, w.silicate, w.carbon, w.oxide, w.sulfur};
    float share[6];
    float above = 1.0f;
    for (int i = 4; i >= 0; --i) {
        share[i + 1] = layer[i] * above;
        above *= 1.0f - layer[i];
    }
    share[0] = above;
    const int best = static_cast<int>(std::max_element(share, share + 6) - share);
    return static_cast<SolidFamily>(best);
}

// --- Pigmentos y vetas -------------------------------------------------------------
namespace {

// Tabla de la seccion 5 del plan de color, en el orden de PigmentFamily. Entre dos familias hay al
// menos dE2000 14.
constexpr std::array<PigmentInfo, static_cast<std::size_t>(PigmentFamily::Count)> kPigments = {{
    {PigmentFamily::Iron, "Hierro", Hex(0xA8492A), VeinPattern::Grain},
    {PigmentFamily::Sulfur, "Azufre", Hex(0xEBE05A), VeinPattern::Halos},
    {PigmentFamily::ChromiumLead, "Cromo y plomo", Hex(0xE8761C), VeinPattern::Blotches},
    {PigmentFamily::CarbonTitanium, "Carbono y titanio", Hex(0x2E2B29), VeinPattern::Plains},
    {PigmentFamily::Copper, "Cobre", Hex(0x12998F), VeinPattern::Branches},
    {PigmentFamily::Nickel, "Níquel", Hex(0x4FA64C), VeinPattern::Dots},
    {PigmentFamily::Cobalt, "Cobalto", Hex(0x2C4DB0), VeinPattern::Bands},
    {PigmentFamily::Manganese, "Manganeso", Hex(0x8B4CA8), VeinPattern::Clouds},
    {PigmentFamily::UraniumThorium, "Uranio y torio", Hex(0x9FE330), VeinPattern::Stars},
    {PigmentFamily::GoldSilver, "Oro y plata", Hex(0xBE8A1C), VeinPattern::Threads},
    {PigmentFamily::Platinum, "Grupo del platino", Hex(0xC6D6F0), VeinPattern::Sparkles},
    {PigmentFamily::Tungsten, "Wolframio y afines", Hex(0x647A96), VeinPattern::Hatching},
    {PigmentFamily::Magnesium, "Magnesio", Hex(0x6F7436), VeinPattern::Clumps},
    {PigmentFamily::CalciumAluminium, "Calcio y aluminio", Hex(0xF4EDD6), VeinPattern::Frost},
    {PigmentFamily::Silicon, "Silicio", Hex(0x9E9384), VeinPattern::Background},
}};

}  // namespace

std::span<const PigmentInfo> Pigments() { return kPigments; }
const PigmentInfo& PigmentInfoOf(PigmentFamily family) { return kPigments[static_cast<std::size_t>(family)]; }

std::optional<PigmentFamily> PigmentOf(int z) {
    using F = PigmentFamily;
    // Los lantanidos no tienen color: son quince, y con ellos el violeta salia en casi cualquier mundo.
    switch (z) {
        case 26: return F::Iron;
        case 16: return F::Sulfur;
        case 24: case 82: return F::ChromiumLead;
        case 6: case 22: return F::CarbonTitanium;
        case 29: return F::Copper;
        case 28: return F::Nickel;
        case 27: return F::Cobalt;
        case 25: return F::Manganese;
        case 90: case 92: return F::UraniumThorium;
        case 47: case 79: return F::GoldSilver;
        case 45: case 46: case 76: case 77: case 78: return F::Platinum;
        case 41: case 42: case 73: case 74: case 75: return F::Tungsten;
        case 12: return F::Magnesium;
        case 13: case 20: return F::CalciumAluminium;
        case 14: return F::Silicon;
        default: return std::nullopt;
    }
}

double VeinThreshold(int z) { return z == 24 || z == 25 ? kAbundantVeinThreshold : kVeinThreshold; }

double VeinWeight(int z, double ratio) {
    if (!(ratio >= VeinThreshold(z))) return 0.0;
    return std::clamp(std::log10(ratio) / std::log10(kVeinFull), 0.0, 1.0);
}

double VeinCoverage(double weight) { return weight > 0.0 ? 0.1 + 0.3 * std::min(weight, 1.0) : 0.0; }

std::vector<Vein> VeinsOf(const PeriodicShares& body, const PeriodicShares& typical) {
    // Cada familia pesa lo que su elemento mas enriquecido, contando solo los que pasan su umbral: el
    // plomo que no llega al suyo no le quita la veta al cromo.
    std::array<Vein, static_cast<std::size_t>(PigmentFamily::Count)> best{};
    for (int z = 1; z <= kPeriodicCount; ++z) {
        const std::optional<PigmentFamily> family = PigmentOf(z);
        const std::size_t i = static_cast<std::size_t>(z - 1);
        if (!family || typical[i] <= 0.0) continue;
        const double ratio = body[i] / typical[i];
        Vein& v = best[static_cast<std::size_t>(*family)];
        const double weight = VeinWeight(z, ratio);
        if (weight > 0.0 && ratio > v.ratio) v = {*family, z, ratio, weight};
    }
    std::vector<Vein> out;
    for (const Vein& v : best)
        if (v.weight > 0.0) out.push_back(v);
    // De mas a menos: el peso llega a su tope en kVeinFull, asi que entonces decide el enriquecimiento.
    std::stable_sort(out.begin(), out.end(), [](const Vein& a, const Vein& b) { return a.weight != b.weight ? a.weight > b.weight : a.ratio > b.ratio; });
    if (out.size() > kShownVeins) out.resize(kShownVeins);
    return out;
}

std::vector<Vein> VeinsOfBody(const BodyData& body, std::uint32_t seed) {
    const Composition main = ElementsOf(body.materials);
    return VeinsOf(AllElementsOf(main, seed), TypicalElementsOf(main));
}

double VeinVisibility(const BodyData& body) {
    if (body.kind == PlanetClass::GasGiant || body.kind == PlanetClass::HotJupiter || body.kind == PlanetClass::IceGiant) return 0.0;
    const double clouds = std::clamp(body.materials.clouds, 0.0, 1.0);
    const double air = std::clamp(body.materials.pressure / 10.0, 0.0, 1.0);  // 10 bar ya no dejan ver nada
    return (1.0 - clouds) * (1.0 - air);
}

// --- Variantes -------------------------------------------------------------------
std::span<const VariantInfo> Variants() { return kVariants; }

const VariantInfo* InfoOf(PlanetVariant v) {
    for (const VariantInfo& info : kVariants)
        if (info.id == v) return &info;
    return nullptr;
}

std::optional<PlanetVariant> VariantByKey(std::string_view key) {
    if (key == "ninguna") return PlanetVariant::None;
    for (const VariantInfo& info : kVariants)
        if (key == info.key) return info.id;
    return std::nullopt;
}

double VariantRoll(std::uint32_t seed, PlanetVariant v) {
    // splitmix64: un hash propio, para no tocar el mt19937 del generador.
    std::uint64_t z = (static_cast<std::uint64_t>(seed) << 8 | static_cast<std::uint64_t>(v)) + 0x9E3779B97F4A7C15ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    z ^= z >> 31;
    return static_cast<double>(z >> 11) * (1.0 / 9007199254740992.0);
}

PlanetVariant ChooseVariant(const BodyData& body, const StarData& host, std::uint32_t seed) {
    for (const VariantInfo& info : kVariants) {
        if (!info.when(body, host)) continue;
        if (info.chance < 1.0f && VariantRoll(seed, info.id) >= info.chance) continue;
        return info.id;
    }
    return PlanetVariant::None;
}

// --- Anillos -----------------------------------------------------------------------
namespace {

// Otro hash de la semilla, con sal distinta de la de las variantes (que van por debajo de 0x80).
double RingRoll(std::uint32_t seed, int salt) {
    return VariantRoll(seed, static_cast<PlanetVariant>(0x80 + salt));
}

double Mix(double a, double b, double t) { return a + (b - a) * t; }

}  // namespace

double MeanDensity(const BodyData& body) {
    if (body.radius <= 0.0) return 0.0;
    const double cm = body.radius * 1.0e5;
    return body.mass * 1000.0 / (4.0 / 3.0 * kPi * cm * cm * cm);
}

double RocheLimit(const BodyData& body, double particleDensity) {
    return 2.44 * std::cbrt(std::max(MeanDensity(body), 0.05) / particleDensity);
}

const char* RingStyleName(RingStyle style) {
    switch (style) {
        case RingStyle::Icy: return "de hielo";
        case RingStyle::Narrow: return "estrechos";
        default: return "de polvo";
    }
}

RingInfo ChooseRings(const BodyData& body, const StarData& host, std::uint32_t seed, PlanetVariant variant) {
    using PC = PlanetClass;
    RingInfo ring;
    if (body.destroyed || body.radius <= 0.0) return ring;
    const double earths = body.mass / kEarthMass;
    const double gravity = earths / std::pow(body.radius / kEarthRadius, 2.0);  // en g
    // El hielo de agua solo aguanta lejos de la estrella; mas cerca no queda mas que polvo y roca.
    const bool cold = body.temperature < 150.0;
    const VariantInfo* info = InfoOf(variant);
    const bool gaseous = body.kind == PC::GasGiant || body.kind == PC::HotJupiter || body.kind == PC::IceGiant;
    const bool forced = info && gaseous && info->param2 > 0.0f;

    // Probabilidad de tener alguno y de que sean anchos y de hielo, por clase.
    double chance = 0.0, broad = 0.0;
    switch (body.kind) {
        case PC::GasGiant: chance = cold ? 0.85 : 0.35; broad = cold ? 0.12 : 0.0; break;   // los anchos, sobre todo con la variante del gigante anillado
        case PC::HotJupiter: chance = 0.05; break;                   // la estrella los barre o los evapora
        case PC::IceGiant: chance = 0.75; broad = cold ? 0.10 : 0.0; break;
        case PC::Terran: case PC::Rock: case PC::Desert: case PC::Mercurial:
            // Un rocoso solo los tiene un tiempo, al romperse una luna: mas facil cuanta mas gravedad.
            chance = 0.015 + 0.015 * std::min(gravity, 2.0); broad = cold ? 0.5 : 0.0; break;
        case PC::Ice: chance = earths < 0.05 ? 0.05 : 0.02; break;  // enanos como Haumea
        case PC::Moon: chance = 0.004; break;
        case PC::Lava: chance = 0.01; break;
        default: return ring;                                         // asteroides, cometas, cinturones
    }
    if (!forced && RingRoll(seed, 0) >= chance) return ring;

    // Estilo: anchos de hielo, estrechos u hollin y polvo. Sin frio no hay hielo.
    if (forced || (cold && RingRoll(seed, 1) < broad)) ring.style = RingStyle::Icy;
    else if (body.kind == PC::IceGiant || body.kind == PC::Ice || (cold && RingRoll(seed, 2) < 0.5)) ring.style = RingStyle::Narrow;
    else ring.style = RingStyle::Dusty;

    // Borde exterior: el limite de Roche para la densidad de sus particulas.
    const double roche = RocheLimit(body, ring.style == RingStyle::Dusty ? 2.5 : 0.9);
    double inner = 0.0, outer = 0.0, opacity = 0.0;
    const double a = RingRoll(seed, 3), b = RingRoll(seed, 4), c = RingRoll(seed, 5);
    switch (ring.style) {
        case RingStyle::Icy:
            inner = Mix(1.15, 1.35, a);
            outer = roche * Mix(0.82, 1.0, b);
            // Mas masa, mas material: los de un gigante tapan; los de un rocoso, menos.
            opacity = gaseous ? Mix(0.55, 1.0, c) * std::clamp(0.6 + earths / 250.0, 0.6, 1.0) : Mix(0.25, 0.55, c);
            break;
        case RingStyle::Narrow:
            inner = Mix(1.45, std::max(1.5, roche * 0.85), a);
            outer = inner + Mix(0.06, 0.28, b);
            opacity = Mix(0.35, 0.70, c);
            break;
        case RingStyle::Dusty:
            inner = Mix(1.25, 1.55, a);
            outer = std::max(inner + 0.2, roche * Mix(0.65, 0.95, b));
            opacity = Mix(0.10, 0.28, c);
            break;
    }
    outer = std::min({outer, roche, 3.4});   // fuera del limite de Roche se formarian lunas, no anillos
    if (outer - inner < 0.05) return ring;
    // Lejos de su esfera de Hill o la estrella se los lleva: un gigante muy pegado a ella no los conserva.
    if (body.parent < 0 && body.orbit.semiMajorAxis > 0.0 && host.mass > 0.0) {
        const double hill = body.orbit.semiMajorAxis * std::cbrt(body.mass / (3.0 * host.mass));
        if (outer * body.radius > 0.25 * hill) return ring;
    }
    if (forced) opacity = std::max(opacity, static_cast<double>(info->param2));
    ring.inner = static_cast<float>(inner);
    ring.outer = static_cast<float>(outer);
    ring.opacity = static_cast<float>(std::min(opacity, 1.0));
    return ring;
}

// --- Ajustes en vivo -------------------------------------------------------------------
namespace {

static_assert(static_cast<int>(PlanetVariant::Count) <= kVariantSlots, "faltan huecos para las variantes en el sombreador");

// Los parametros de forma de cada efecto, en el orden en que los lee sphere.hlsl (IceVariant). Los
// valores por defecto son los que daban el aspecto aprobado. Los tres ultimos son comunes.
constexpr ShapeParam kRedSpot[] = {
    {"mancha-min", 0.45f, "radio minimo de la mancha, en radianes"},
    {"mancha-max", 0.62f, "radio maximo de la mancha, en radianes"},
    {"mancha-fuerza", 0.70f, "densidad de la pintura roja (claro): mas alto, mas saturada"},
    {"mancha-borde", 0.55f, "cuanto se retuerce su borde"},
    {"vetas", 0.35f, "densidad del lavado frio (oscuro) en vetas sobre el hielo"},
    {"arruga", 0.30f, "arruga de roca que queda, de 0 a 1"},
    {"crateres", 0.60f, "cuanto se ven los crateres y el relieve, de 0 a 1"},
    {"grano", 0.10f, "grano de cemento: poros y relieve fino que rompen el brillo liso"},
};
constexpr ShapeParam kGrooved[] = {
    {"oscuro", 0.16f, "umbral del terreno oscuro: mas alto, mas oscuro"},
    {"calles", 14.0f, "numero de calles claras con surcos (hasta 24)"},
    {"calle-min", 0.04f, "anchura minima de una calle, en radianes"},
    {"calle-max", 0.14f, "anchura maxima de una calle, en radianes"},
    {"surcos", 12.5f, "surcos a lo ancho de una calle"},
    {"arruga", 0.30f, "arruga de roca que queda, de 0 a 1"},
    {"crateres", 0.95f, "cuanto se ven los crateres en lo oscuro (en lo claro, un 58 %)"},
    {"grano", 0.10f, "grano de cemento: poros y relieve fino que rompen el brillo liso"},
};
constexpr ShapeParam kWhiteStripes[] = {
    {"norte", 0.15f, "latitud (seno) donde empieza el hielo viejo con crateres"},
    {"fracturas", 0.55f, "cuanto se notan las fracturas"},
    {"rayas", 4.0f, "rayas del polo sur (hasta 8)"},
    {"rayas-sep", 0.11f, "separacion entre rayas"},
    {"polo", 0.62f, "hasta donde llega la zona del polo sur (seno de la latitud)"},
    {"arruga", 0.30f, "arruga de roca que queda, de 0 a 1"},
    {"crateres", 0.75f, "cuanto se ven los crateres del norte (en las llanuras, un 24 %)"},
    {"grano", 0.10f, "grano de cemento: poros y relieve fino que rompen el brillo liso"},
};
constexpr ShapeParam kPinkCap[] = {
    {"casquete", 0.10f, "umbral del casquete: mas bajo, mas grande"},
    {"casquete-borde", 0.35f, "cuanto se retuerce su borde"},
    {"hoyuelos", 14.0f, "escala de la piel de melon: mas alto, hoyuelos mas pequenos"},
    {"hoyuelos-relieve", 0.004f, "relieve de los hoyuelos"},
    {"viento", 0.50f, "fuerza de las rayas oscuras del casquete"},
    {"arruga", 0.30f, "arruga de roca que queda, de 0 a 1"},
    {"crateres", 0.45f, "cuanto se ven los crateres (en el casquete, la mitad)"},
    {"grano", 0.10f, "grano de cemento: poros y relieve fino que rompen el brillo liso"},
};
constexpr ShapeParam kTwoFaced[] = {
    {"cara-oscura", 0.16f, "umbral de la cara oscura: mas alto, menos oscuro"},
    {"borde", 0.30f, "cuanto se retuerce el borde entre las dos caras"},
    {"manchas", 0.68f, "umbral de las manchas oscuras del borde: mas alto, menos"},
    {"cresta", 0.003f, "altura de la cresta del ecuador"},
    {"cresta-ancho", 0.022f, "anchura de la cresta, en radianes"},
    {"arruga", 0.30f, "arruga de roca que queda, de 0 a 1"},
    {"crateres", 0.95f, "cuanto se ven los crateres"},
    {"grano", 0.10f, "grano de cemento: poros y relieve fino que rompen el brillo liso"},
};

// Los que dependen de la estrella (lote 3). d es el coseno del angulo al punto bajo la estrella: 1 debajo
// de ella, 0 en la linea del amanecer, -1 en el centro de la cara de noche.
constexpr ShapeParam kEye[] = {
    {"mar", 0.75f, "borde del mar bajo la estrella (d): mas bajo, mar mas grande"},
    {"hielo", 0.35f, "borde del hielo de la cara de noche (d): mas alto, mas hielo"},
    {"borde", 0.12f, "cuanto se retuercen las costas y el borde del hielo"},
};
constexpr ShapeParam kMagma[] = {
    {"fundido", 0.11f, "cuanto esta fundido en la cara de noche (distancia a la grieta)"},
    {"dia", 0.14f, "cuanto mas fundido esta bajo la estrella"},
    {"brillo", 0.80f, "brillo de la roca fundida"},
};
constexpr ShapeParam kDayGlow[] = {
    {"brillo", 1.40f, "brillo termico de la cara de dia (por el calor del astro: nada a 900 K, todo a 1500 K)"},
    {"foco", 1.50f, "cuanto se concentra el brillo bajo la estrella"},
    {"bruma", 0.90f, "cuanto tapa la bruma las bandas, de 0 a 1"},
};

// Asteroides con nombre (lote 4): de cerca son una malla y los pinta mesh.hlsl (AsteroidSurface).
constexpr ShapeParam kAstMetal[] = {
    {"metal", 0.45f, "cuanto es metal, de 0 a 1"},
    {"rugosidad", 0.65f, "rugosidad del metal: mas baja, brillo mas fino"},
    {"vetas", 0.35f, "contraste de las vetas oscuras y claras"},
};
constexpr ShapeParam kAstBasalt[] = {
    {"parches", 0.30f, "cuanto ocupan los parches pardo anaranjados, de 0 a 1"},
    {"contraste", 0.55f, "contraste de brillo entre zonas oscuras y claras"},
    {"escala", 3.0f, "tamano de las zonas: mas alto, mas pequenas"},
};
constexpr ShapeParam kAstSalt[] = {
    {"motas", 0.10f, "cuantas manchas blancas hay dentro del crater, de 0 a 1"},
    {"crater", 0.22f, "radio de la zona de las manchas, en radianes"},
    {"brillo", 1.00f, "brillo de las sales"},
};

struct Tuning {
    std::vector<VariantInfo> defaults;                 // la tabla tal como esta en el codigo
    float shape[kVariantSlots][kVariantParams]{};
    std::string path;
};

void ResetShape(Tuning& t) {
    for (auto& row : t.shape) std::fill(std::begin(row), std::end(row), 0.0f);
    for (const VariantInfo& v : kVariants) {
        const std::span<const ShapeParam> params = ShapeParamsOf(v.effect);
        for (std::size_t k = 0; k < params.size(); ++k) t.shape[static_cast<std::size_t>(v.id)][k] = params[k].value;
    }
}

Tuning& State() {
    static Tuning t = [] {
        Tuning s;
        s.defaults.assign(std::begin(kVariants), std::end(kVariants));
        ResetShape(s);
        return s;
    }();
    return t;
}

VariantInfo* Find(std::string_view key) {
    for (VariantInfo& v : kVariants)
        if (key == v.key) return &v;
    return nullptr;
}

std::string HexOf(const Vec3f& c) {
    const auto byte = [](float x) { return static_cast<unsigned>(std::lround(std::clamp(x, 0.0f, 1.0f) * 255.0f)); };
    char text[8];
    std::snprintf(text, sizeof(text), "%02X%02X%02X", byte(c.x), byte(c.y), byte(c.z));
    return text;
}

std::string Number(float x) {
    char text[32];
    std::snprintf(text, sizeof(text), "%g", static_cast<double>(x));
    return text;
}

bool Fail(std::string* error, std::string text) {
    if (error) *error = std::move(text);
    return false;
}

}  // namespace

std::span<const ShapeParam> ShapeParamsOf(VariantEffect effect) {
    switch (effect) {
        case VariantEffect::RedSpot: return kRedSpot;
        case VariantEffect::Grooved: return kGrooved;
        case VariantEffect::WhiteStripes: return kWhiteStripes;
        case VariantEffect::PinkCap: return kPinkCap;
        case VariantEffect::TwoFaced: return kTwoFaced;
        case VariantEffect::Eye: return kEye;
        case VariantEffect::MagmaOcean: return kMagma;
        case VariantEffect::DayGlow: return kDayGlow;
        case VariantEffect::AsteroidMetal: return kAstMetal;
        case VariantEffect::AsteroidBasalt: return kAstBasalt;
        case VariantEffect::AsteroidSalt: return kAstSalt;
        default: return {};
    }
}

const float* ShapeValues() { return &State().shape[0][0]; }

bool SetVariantValue(std::string_view key, std::string_view param, const std::vector<std::string>& values, std::string* error) {
    Tuning& t = State();
    VariantInfo* v = Find(key);
    if (!v) return Fail(error, "No conozco la variante " + std::string(key));
    const auto number = [&](std::size_t i, float& out) {
        if (i >= values.size()) return false;
        char* end = nullptr;
        out = std::strtof(values[i].c_str(), &end);
        return end && *end == '\0' && end != values[i].c_str();
    };
    if (param == "colores") {
        if (values.size() != 3) return Fail(error, "colores: hacen falta tres, en hexadecimal (oscuro medio claro)");
        Vec3f c[3];
        for (std::size_t i = 0; i < 3; ++i) {
            char* end = nullptr;
            const unsigned long hex = std::strtoul(values[i].c_str(), &end, 16);
            if (!end || *end != '\0' || values[i].size() != 6) return Fail(error, "colores: " + values[i] + " no es un hexadecimal de seis cifras");
            c[i] = Hex(static_cast<std::uint32_t>(hex));
        }
        v->colors = {c[0], c[1], c[2]};
        return true;
    }
    float x = 0.0f;
    if (!number(0, x)) return Fail(error, std::string(param) + ": hace falta un numero");
    if (param == "azar") { v->chance = std::clamp(x, 0.0f, 1.0f); return true; }
    if (param == "laminar") { v->param1 = x; return true; }
    if (param == "anillos") { v->param2 = x; return true; }
    const std::span<const ShapeParam> params = ShapeParamsOf(v->effect);
    for (std::size_t k = 0; k < params.size(); ++k)
        if (param == params[k].name) { t.shape[static_cast<std::size_t>(v->id)][k] = x; return true; }
    std::string known = "colores, azar, laminar, anillos";
    for (const ShapeParam& p : params) known += std::string(", ") + p.name;
    return Fail(error, std::string(key) + " no tiene el parametro " + std::string(param) + " (tiene: " + known + ")");
}

std::string DescribeVariant(std::string_view key) {
    const VariantInfo* v = Find(key);
    if (!v) return "No conozco la variante " + std::string(key);
    std::string text = std::string(v->key) + " (" + v->name + ")\n";
    text += "  colores " + HexOf(v->colors.dark) + " " + HexOf(v->colors.mid) + " " + HexOf(v->colors.light) + "\n";
    text += "  azar " + Number(v->chance) + "\n";
    if (v->param1 != 0.0f || v->param2 != 0.0f) text += "  laminar " + Number(v->param1) + "\n  anillos " + Number(v->param2) + "\n";
    const std::span<const ShapeParam> params = ShapeParamsOf(v->effect);
    for (std::size_t k = 0; k < params.size(); ++k)
        text += "  " + std::string(params[k].name) + " " + Number(State().shape[static_cast<std::size_t>(v->id)][k]) + "   (" + params[k].help + ")\n";
    return text;
}

void ResetVariantTuning() {
    Tuning& t = State();
    std::copy(t.defaults.begin(), t.defaults.end(), std::begin(kVariants));
    ResetShape(t);
}

bool LoadVariantTuning(const std::string& path, std::string* error) {
    ResetVariantTuning();
    std::ifstream in(path);
    if (!in) return true;  // sin archivo, la tabla
    std::string line, problems;
    int number = 0;
    while (std::getline(in, line)) {
        ++number;
        if (const std::size_t hash = line.find('#'); hash != std::string::npos) line.resize(hash);
        std::istringstream words(line);
        std::string key, param, word;
        if (!(words >> key >> param)) continue;
        std::vector<std::string> values;
        while (words >> word) values.push_back(word);
        std::string why;
        if (!SetVariantValue(key, param, values, &why)) problems += "linea " + std::to_string(number) + ": " + why + "\n";
    }
    if (!problems.empty()) return Fail(error, problems);
    return true;
}

bool SaveVariantTuning(const std::string& path, std::string* error) {
    std::ofstream out(path, std::ios::trunc);
    if (!out) return Fail(error, "No se pudo escribir " + path);
    out << "# variantes.txt - Ajustes de las variantes de planetas (docs/plan-variantes-planetas.md).\n"
           "# Una linea por valor: <variante> <parametro> <valores>. Lo que no aparece vale lo de la tabla de\n"
           "# engine/src/PlanetColor.cpp. El juego lo vuelve a leer al guardarlo; la orden \"ajuste\" lo cambia en\n"
           "# vivo y \"ajuste guardar\" lo reescribe entero. colores: oscuro, medio y claro, en hexadecimal.\n";
    for (const VariantInfo& v : kVariants) {
        out << "\n# " << v.name << "\n";
        std::istringstream lines(DescribeVariant(v.key));
        std::string line;
        std::getline(lines, line);  // la cabecera
        while (std::getline(lines, line)) {
            const std::size_t help = line.find("   (");
            out << v.key << " " << line.substr(2, help == std::string::npos ? std::string::npos : help - 2);
            if (help != std::string::npos) out << "   # " << line.substr(help + 4, line.size() - help - 5);
            out << "\n";
        }
    }
    if (!out) return Fail(error, "No se pudo escribir " + path);
    return true;
}

void SetVariantTuningPath(const std::string& path) { State().path = path; }
const std::string& VariantTuningPath() { return State().path; }

}  // namespace eps::astro
