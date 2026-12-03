// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// PlanetColor.h - Paletas de los planetas, variantes de aspecto y colorimetria.
//
// Todo color de astro que salga de su composicion vive aqui: los solidos por composicion (pesos
// continuos de hierro, silicato, carbono, oxido y azufre) y la tabla unica de variantes. Las paletas
// son valores de pantalla (sRGB sin conversion), como el resto del motor. Detalle y objetivos de
// medida en docs/plan-color-planetas.md y docs/plan-variantes-planetas.md.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "epsilon/Astro.h"

namespace eps::astro {

// --- Colorimetria ----------------------------------------------------------------
struct Lab {
    double L = 0, a = 0, b = 0;
};
Lab ToLab(const Vec3f& srgb);  // valor de pantalla, blanco D65
double DeltaE2000(const Lab& x, const Lab& y);
inline double DeltaE2000(const Vec3f& x, const Vec3f& y) { return DeltaE2000(ToLab(x), ToLab(y)); }
constexpr Vec3f Hex(std::uint32_t rgb) {
    return {static_cast<float>((rgb >> 16) & 0xFF) / 255.0f, static_cast<float>((rgb >> 8) & 0xFF) / 255.0f, static_cast<float>(rgb & 0xFF) / 255.0f};
}

// Una fila de paleta: oscuro, medio y claro.
struct Palette {
    Vec3f dark, mid, light;
};

// --- Solidos sin oceano (roca, desierto, luna, hielo, asteroide, cometa) -----------
// Pesos de 0 a 1, continuos en los materiales. Se aplican en este orden sobre el gris basaltico.
struct SolidWeights {
    float iron = 0, silicate = 0, carbon = 0, oxide = 0, sulfur = 0;
};
enum class SolidFamily : std::uint8_t { Basalt, Iron, Silicate, Carbon, Oxide, Sulfur, Count };

SolidWeights SolidWeightsOf(const Materials& m);
Palette SolidPalette(const Materials& m);            // la mezcla de las filas segun los pesos
const Palette& FamilyPalette(SolidFamily family);    // la fila pura
SolidFamily DominantFamily(const Materials& m);      // la de mas peso; Basalt si ninguna pasa de 0,5
const char* FamilyName(SolidFamily family);          // en espanol, sin tildes: sirve de orden

// --- Pigmentos y vetas (docs/plan-color-planetas.md, seccion 5) --------------------
// El color como pista de lo que se puede minar. Cada familia de elementos tiene un color y un patron;
// una veta es un elemento del que el astro tiene mucho mas de lo tipico, y sale de los mismos numeros
// que la mineria. Aqui estan los datos: todavia no se dibujan.
enum class PigmentFamily : std::uint8_t {
    Iron, Sulfur, ChromiumLead, CarbonTitanium, Copper, Nickel, Cobalt, Manganese,
    UraniumThorium, GoldSilver, Platinum, Tungsten, Magnesium, CalciumAluminium, Silicon,
    Count
};
// Como se dibuja la mancha: el color nunca es el unico canal.
enum class VeinPattern : std::uint8_t {
    Grain, Halos, Blotches, Plains, Branches, Dots, Bands, Clouds, Stars, Threads, Sparkles, Hatching, Clumps, Frost, Background
};

struct PigmentInfo {
    PigmentFamily family;
    const char* name;  // lo que lee el jugador
    Vec3f color;       // valor de pantalla, bajo luz blanca
    VeinPattern pattern;
};

std::span<const PigmentInfo> Pigments();  // en el orden de PigmentFamily
const PigmentInfo& PigmentInfoOf(PigmentFamily family);
std::optional<PigmentFamily> PigmentOf(int z);  // nada: ese elemento no tine el suelo
inline constexpr Vec3f kMethanePigment = Hex(0x86D3E0);  // el metano tine la atmosfera, no el suelo

// Una veta cuenta desde VeinThreshold veces lo tipico, y pesa 1 desde kVeinFull veces. El umbral general
// queda por encima de la variacion normal entre astros (hasta unas 5,6 veces): solo se ve lo raro. El
// cromo y el manganeso son tan abundantes que casi nunca llegan tan lejos, asi que los suyos cuentan antes.
inline constexpr double kVeinThreshold = 10.0, kAbundantVeinThreshold = 3.0, kVeinFull = 30.0;
inline constexpr std::size_t kShownVeins = 3;  // familias que se pintan, las de mas peso
double VeinThreshold(int z);
double VeinWeight(int z, double ratio);  // 0 a 1; ratio = fraccion del astro / fraccion tipica
double VeinCoverage(double weight);      // fraccion de la superficie con manchas: 0, o de 0,1 a 0,4

struct Vein {
    PigmentFamily family{};
    int z = 0;           // el mas enriquecido de los elementos de la familia que pasan su umbral
    double ratio = 0;
    double weight = 0;
};
// Hasta kShownVeins familias, de mas a menos peso. body = AllElementsOf, typical = TypicalElementsOf.
std::vector<Vein> VeinsOf(const PeriodicShares& body, const PeriodicShares& typical);
// Las de un planeta, luna o asteroide, con la semilla de sus elementos (ElementSeed).
std::vector<Vein> VeinsOfBody(const BodyData& body, std::uint32_t seed);
// Cuanto suelo se ve desde fuera, de 0 a 1: lo tapan las nubes y una atmosfera densa. Un gigante
// no tiene suelo. El casquete de hielo tapa por zonas y es cosa de quien dibuja.
double VeinVisibility(const BodyData& body);

// --- Variantes ---------------------------------------------------------------------
// Aspecto de un astro concreto, por encima de las familias. Solo cambia el color y el dibujo: los
// materiales (y con ellos la mineria y las partidas) no se tocan. Para anadir una variante basta
// con su valor aqui y su fila en la tabla de PlanetColor.cpp.
// El numero de cada una es el de docs/plan-variantes-planetas.md. No cambiar el orden: el valor viaja a
// la tarjeta.
enum class PlanetVariant : std::uint8_t {
    None,
    BareDarkRock,     // 6, roca desnuda oscura (LHS 3844 b)
    OceanWorld,       // 1, oceano global
    AridWorld,        // 2, mundo arido
    RedDwarfFlora,    // 3, vegetacion de enana roja
    SaltDesert,       // 4, desierto salino
    BasaltDesert,     // 5, desierto basaltico
    CarbonLava,       // 7, lava de carbono
    PaleSaturn,       // 8, Saturno palido
    MagentaGiant,     // 9, gigante joven magenta (GJ 504 b)
    BlackJupiter,     // 10, Jupiter negro (TrES-2 b)
    HazySubNeptune,   // 11, subneptuno brumoso (GJ 1214 b)
    RedBrownDwarf,    // 12, enano pardo rojizo (Makemake)
    VeryRedDwarf,     // 13, enano muy rojo (Sedna)
    RingedGiant,      // 30, gigante anillado como Saturno: flujo laminar y anillos
    RedSpotDwarf,     // 16, enano de la mancha roja (Haumea)
    GroovedMoon,      // 17, hielo acanalado (Ganimedes)
    WhiteMoon,        // 18, luna blanca (Encelado)
    PinkCapMoon,      // 19, casquete rosa (Triton)
    TwoFacedMoon,     // 20, dos caras (Japeto)
    EyeWorld,         // 14, planeta ojo
    MagmaOcean,       // 15, oceano de magma
    TwoFacedJupiter,  // 21, Jupiter de dos caras (HD 189733 b)
    MetalAsteroid,    // 22, asteroide metalico (Psique)
    BasaltAsteroid,   // 23, asteroide basaltico (Vesta)
    SaltAsteroid,     // 24, asteroide de sales (Ceres)
    SeaWorld,         // 25, mundo oceanico: helado por su clase, cubierto de agua y nubes (TOI-1452 b)
    FrozenContinents, // 26, continentes helados: mar y continentes bajo casquetes de hielo (la Antartida)
    Count
};

// Efecto propio en sphere.hlsl. 0 = solo paleta. Los de las lunas y enanos helados cubren el astro de hielo
// con la paleta de la fila (estilo de hielo 5 + efecto - 1 en la tarjeta).
enum class VariantEffect : std::uint8_t {
    None,
    RedSpot,       // una gran mancha rojiza sobre hielo cristalino (Haumea)
    Grooved,       // regiones oscuras y bandas claras de surcos paralelos, crateres claros (Ganimedes)
    WhiteStripes,  // casi blanca, con rayas azuladas paralelas en el polo sur (Encelado)
    PinkCap,       // casquete polar rosado y terreno de piel de melon (Triton)
    TwoFaced,      // un hemisferio oscuro y otro claro, con el borde irregular (Japeto)
    // Los que dependen de donde esta la estrella (estilo 10, 11 y 12 en la tarjeta):
    Eye,           // mar bajo la estrella, anillo de tierra y hielo en la cara de noche (planeta ojo)
    MagmaOcean,    // poca corteza; mas fundido en la cara de dia
    DayGlow,       // gigante caliente: brillo termico en la cara de dia, bandas en bruma
    // Los de los asteroides con nombre, que de cerca son una malla (estilo 13, 14 y 15; mesh.hlsl):
    AsteroidMetal,   // hierro y niquel: brillo de metal (Psique)
    AsteroidBasalt,  // basalto con parches pardo anaranjados y mucho contraste de brillo (Vesta)
    AsteroidSalt,    // oscuro, con un punado de manchas muy blancas en un crater (Ceres)
    // Mundos helados que se dibujan con el sombreador terrestre (mar, nubes y brillo del agua):
    SeaWorld,          // todo agua, con bajios turquesa y nubes (estilo 17 en la tarjeta)
    FrozenContinents,  // continentes cubiertos de hielo, plataformas y banquisa (estilo 16 en la tarjeta)
};
// Los efectos que pasan un mundo helado al sombreador terrestre.
constexpr bool IsSeaEffect(VariantEffect e) { return e == VariantEffect::SeaWorld || e == VariantEffect::FrozenContinents; }
// Los efectos que cubren el astro de hielo con la paleta (lunas y enanos).
constexpr bool IsIceEffect(VariantEffect e) { return e >= VariantEffect::RedSpot && e <= VariantEffect::TwoFaced; }
constexpr bool IsAsteroidEffect(VariantEffect e) { return e >= VariantEffect::AsteroidMetal && e <= VariantEffect::AsteroidSalt; }

// Retoques de parametros que el sombreador ya tiene. Un valor negativo deja el del astro.
struct VariantTweaks {
    float cloudsMin = -1, cloudsMax = -1;  // cobertura de nubes (en un gaseoso: turbulencia)
    float relief = -1;                     // multiplica el relieve; en un gaseoso, la densidad de bandas
    float glow = -1;                       // brillo del aire, con el color claro de la fila
    bool paletteIce = false;               // hielo completo de estilo Pluton, con los colores de la fila
};

// Una fila de la tabla. Colores: oscuro, medio y claro, salvo en los terrestres, que son mar, tierra y
// cumbres; en la lava, corteza, roca y brillo.
struct VariantInfo {
    PlanetVariant id;
    const char* key;      // la palabra de las ordenes de prueba
    const char* name;     // lo que lee el jugador en la ficha
    bool (*when)(const BodyData& body, const StarData& host);
    float chance;         // 1 = siempre que se cumpla; menos = azar propio por astro
    Palette colors;
    float param1, param2; // van a la tarjeta con el identificador. En un gaseoso: param1 = flujo laminar (0 a 1),
                          // param2 = opacidad de los anillos (0 = sin anillos)
    VariantEffect effect;
    VariantTweaks tweaks{};
};

std::span<const VariantInfo> Variants();  // en el orden en que se prueban: lo raro antes
const VariantInfo* InfoOf(PlanetVariant v);  // nullptr = None
std::optional<PlanetVariant> VariantByKey(std::string_view key);
// Azar de una variante en un astro, de 0 a 1. No toca el generador: sale de la semilla.
double VariantRoll(std::uint32_t seed, PlanetVariant v);
// Primera variante de la tabla que se cumple; None si ninguna. Funcion pura.
PlanetVariant ChooseVariant(const BodyData& body, const StarData& host, std::uint32_t seed);

// --- Anillos ---------------------------------------------------------------------
// Como en el sistema solar: todos los gigantes tienen alguno, pero solo unos pocos son anchos y
// brillantes como los de Saturno. Son solo aspecto: no cambian Materials ni el generador.
enum class RingStyle : std::uint8_t {
    Icy,     // anchos y claros, de hielo de agua, con divisiones (Saturno); solo lejos de la estrella
    Narrow,  // unos pocos anillos estrechos y oscuros (Urano, Haumea, Cariclo)
    Dusty,   // polvo fino, tenue y rojizo (Jupiter); lo que queda cerca de la estrella, donde el hielo no dura
};

struct RingInfo {
    float inner = 0, outer = 0;  // en radios del planeta
    float opacity = 0;           // 0 = sin anillos
    RingStyle style = RingStyle::Icy;
    bool Present() const { return opacity > 0.0f; }
};

// Densidad media en g/cm3.
double MeanDensity(const BodyData& body);
// Limite de Roche fluido, en radios del planeta: dentro, la marea deshace una luna de esa densidad de
// particulas (hielo 0,9; roca 2,5) y queda un anillo.
double RocheLimit(const BodyData& body, double particleDensity);
// Si tiene anillos y como son. Cuenta la clase y la masa (mas gravedad, mas lunas que romper), la
// temperatura (el hielo solo dura en el frio), la densidad (el limite de Roche marca el borde exterior)
// y la distancia a la estrella (no pueden salir de una fraccion de la esfera de Hill). El azar sale de
// la semilla. Una variante con anillos propios (param2 en un gaseoso) los impone anchos y de hielo.
RingInfo ChooseRings(const BodyData& body, const StarData& host, std::uint32_t seed, PlanetVariant variant);
const char* RingStyleName(RingStyle style);  // "de hielo", "estrechos", "de polvo"

// --- Ajustes en vivo -----------------------------------------------------------------
// Para afinar las variantes sin compilar. Cada una tiene sus colores, su azar, laminar y anillos (param1 y
// param2 de la fila) y hasta 8 parametros de forma que lee el sombreador, con nombre y valor por defecto
// segun su efecto. Se cambian con la orden "ajuste" o editando el archivo de ajustes (game/assets/
// variantes.txt), que el juego vuelve a leer al guardarlo. Lo que el archivo no dice vale lo de la tabla.
inline constexpr int kVariantParams = 8;    // parametros de forma por variante
inline constexpr int kVariantSlots = 32;    // huecos en los uniformes del sombreador

struct ShapeParam {
    const char* name;   // en la orden y el archivo
    float value;        // por defecto
    const char* help;   // que hace
};
std::span<const ShapeParam> ShapeParamsOf(VariantEffect effect);  // vacio = sin parametros de forma
// Los valores actuales de todas, kVariantSlots x kVariantParams, indexados por PlanetVariant: van al sombreador.
const float* ShapeValues();
// Cambia un valor: colores (tres hex), azar, laminar, anillos o un parametro de forma. false y el motivo si no.
bool SetVariantValue(std::string_view key, std::string_view param, const std::vector<std::string>& values, std::string* error = nullptr);
std::string DescribeVariant(std::string_view key);   // sus valores, una linea por parametro
void ResetVariantTuning();                           // vuelve a la tabla de PlanetColor.cpp
// Leer empieza por la tabla y aplica el archivo (un archivo que no existe no es un error); guardar lo escribe entero.
bool LoadVariantTuning(const std::string& path, std::string* error = nullptr);
bool SaveVariantTuning(const std::string& path, std::string* error = nullptr);
// Donde esta el archivo; lo fija el juego al arrancar.
void SetVariantTuningPath(const std::string& path);
const std::string& VariantTuningPath();

}  // namespace eps::astro
