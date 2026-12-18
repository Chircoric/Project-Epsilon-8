// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// Avatar.h - El aspecto de cada jugador cuando va a pie: cuerpo, casco, mochila y colores.
//
// Es un punado de bytes, no un modelo: cada cliente monta la figura con las mismas piezas
// (GameModels.cpp, BuildAvatar). Asi viaja en el saludo y en cada instantanea sin pesar nada, se
// guarda en ajustes.txt y en jugadores/<id>.sav como una linea de texto, y no hay archivos de nadie
// que pasar de un equipo a otro ni licencias que comprobar.
#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace game {

enum class AvatarBuild : std::uint8_t { Medium, Slim, Sturdy, Athletic, Heavy, Count };
enum class AvatarHelmet : std::uint8_t { Visor, Closed, Crest, None, Count };
enum class AvatarPack : std::uint8_t { Backpack, Tanks, Nothing, Count };

// Razas: la humana y las hibridas con rasgos de animal. No son realistas; estan para que cada
// jugador pueda llevar lo que le guste.
enum class AvatarRace : std::uint8_t { Human, Feline, Lupine, Vulpine, Leporid, Saurian, Avian, Cervid, Ursine, Rodent, Tiger, Lion, Crocodile, Count };
enum class AvatarFace : std::uint8_t { Oval, Angular, Round, Long, Heart, Square, Count };
enum class AvatarEyes : std::uint8_t { Almond, Round, Narrow, Slit, Large, Hooded, Count };
// Como los trajes: los nuevos, al final.
enum class AvatarHair : std::uint8_t { Shaved, Short, Bob, Ponytail, Mohawk, Locks, Bun, Long, Braids, Bald, Tousled, Fringe, SlickedBack, Blunt, Afro, Count };
enum class AvatarTrait : std::uint8_t { None, Freckles, Scar, Fangs, SmallHorns, Whiskers, Piercings, Count };
// Las marcas del pelaje. Lista abierta: las nuevas, al final (el numero viaja por la red y se guarda) y su dibujo en
// AvatarMesh.cpp (MakeCoatZoneImage). Tiger y Tabby: rayas de tigre y de gato atigrado (docs/diseno-herramienta-pelaje.md).
enum class AvatarMarks : std::uint8_t { None, Stripes, Spots, Mask, Gradient, Tribal, Glow, Tiger, Tabby, Count };
enum class AvatarHat : std::uint8_t { None, Cap, Beret, WideBrim, Beanie, Bandana, Hood, Count };
// Las nuevas, al final: el numero viaja por la red y se guarda.
enum class AvatarOutfit : std::uint8_t { Flight, Engineer, Command, Civilian, PilotJacket, Science, Underwear, Count };
// Las armaduras se desbloquean jugando; las dos primeras van de serie.
enum class AvatarArmor : std::uint8_t { None, LightVest, Assault, Exo, Void, Alien, Count };
// Pestanas (las cuatro de MakeHuman), arrugas de la piel (la foto joven, de mediana edad o mayor) y cejas.
enum class AvatarLashes : std::uint8_t { None, Fine, Natural, Dense, Thick, Count };
enum class AvatarWrinkles : std::uint8_t { None, Soft, Marked, Count };
enum class AvatarBrows : std::uint8_t { None, Natural, Arched, Straight, Thin, Bushy, Soft, Count };

// Las barras del cuerpo, de 0 a 100 con 50 en medio. Las tres ultimas son la forma de la columna.
// Las nuevas, al final: el orden viaja por la red y se guarda.
enum class AvatarSlider : std::uint8_t {
    Muscle, Fat, Depth,                                  // en general
    Shoulders, Back, Chest, Arms, Neck, Waist, Abdomen,  // tronco
    Hips, Glutes, LegLength, Thighs, Calves,             // cadera y piernas
    Lumbar, Dorsal, NeckForward,                         // columna
    // La cara (pestana Cara): frente y cejas; pomulos y nariz; boca, barbilla y orejas.
    ForeheadHeight, ForeheadSlope, Temples, BrowHeight, BrowAngle, BrowRidge,
    Cheekbones, Cheeks, NoseWidth, NoseLength, NoseBridge, NoseTip, Nostrils,
    Jaw, Chin, ChinHeight, Lips, MouthWidth, EarSize, EarSpread, EarPoint,
    Count
};
inline constexpr int kAvatarSliders = static_cast<int>(AvatarSlider::Count);
inline constexpr int kBuildSliders = static_cast<int>(AvatarSlider::Lumbar);  // las que fija una complexion
inline constexpr int kFaceSlidersFirst = static_cast<int>(AvatarSlider::ForeheadHeight);  // las de la cara, hasta el final
using BodyShape = std::array<std::uint8_t, kAvatarSliders>;
constexpr BodyShape NeutralBody() {
    BodyShape body{};
    for (std::uint8_t& v : body) v = 50;
    return body;
}

inline constexpr int kSkinTones = 8;
inline constexpr int kAvatarMinCm = 160, kAvatarMaxCm = 205;
inline constexpr std::uint32_t kArmorFree = 0b11;  // Ninguna y Chaleco ligero

using Rgb = std::array<std::uint8_t, 3>;

// Un mechon: un punto de la cabeza (at) y hacia donde se empuja el pelo que hay alrededor (push). Todo de 0 a
// 100 con 50 en medio: at es izquierda-derecha, altura y delante-detras; push, lo mismo, y 50 es no empujar.
// radius va de un mechon fino a uno grueso; mirror repite el empuje al otro lado de la cabeza.
// Las medidas reales (cm) las pone AvatarMesh.cpp.
inline constexpr int kHairLocks = 4;
struct HairLock {
    std::uint8_t at[3] = {50, 50, 50};
    std::uint8_t push[3] = {50, 50, 50};
    std::uint8_t radius = 50;
    std::uint8_t mirror = 0;
    bool Active() const { return push[0] != 50 || push[1] != 50 || push[2] != 50; }
    bool operator==(const HairLock&) const = default;
};

// Copiable byte a byte: viaja tal cual en los mensajes de red.
struct AvatarLook {
    AvatarBuild build = AvatarBuild::Medium;
    std::uint8_t heightCm = 180;
    std::uint8_t skin = 2;  // tono de piel, o de pelaje, plumas o escamas segun la raza: 0..kSkinTones-1
    AvatarHelmet helmet = AvatarHelmet::Visor;
    AvatarPack pack = AvatarPack::Backpack;
    Rgb suit{255, 140, 41};  // el traje: naranja Epsilon
    Rgb trim{46, 48, 56};    // hombreras, cinturon y botas
    Rgb visor{89, 217, 255}; // el cristal del casco, que brilla
    AvatarRace race = AvatarRace::Human;
    std::uint8_t gender = 50;  // genero aparente: 0 femenino, 50 androgino, 100 masculino
    AvatarFace face = AvatarFace::Oval;
    AvatarEyes eyes = AvatarEyes::Almond;
    std::uint8_t eyeColor = 0;
    AvatarHair hair = AvatarHair::Short;
    std::uint8_t hairColor = 1;
    AvatarTrait trait = AvatarTrait::None;
    AvatarMarks marks = AvatarMarks::None;
    std::uint8_t markColor = 0;
    AvatarHat hat = AvatarHat::None;
    AvatarOutfit outfit = AvatarOutfit::Flight;
    AvatarArmor armor = AvatarArmor::None;
    BodyShape body = NeutralBody();  // las barras; build es la complexion de la que partieron
    std::array<HairLock, kHairLocks> locks{};  // los mechones movidos a mano (solo con peinados de malla)
    AvatarLashes lashes = AvatarLashes::Natural;
    AvatarWrinkles wrinkles = AvatarWrinkles::None;
    AvatarBrows brows = AvatarBrows::Natural;
    // El pelaje de los hibridos (pestaña del pelo, «PELAJE»), de 0 a 100. furLength: 50 es el largo de la raza, 0 el 70 %
    // de el y 100 el cuadruple (CoatLengthFactor). furClump: cuanto se juntan las hebras en mechones (masificacion). Las tres
    // siguientes, cuantos pelos son distintos del resto: espesos (de guarda: mas largos y gruesos), canosos (punta blanca) y
    // oscuros. coatBlend: el paso de un color a otro (marcas, zonas), de 0 nitido (unos milimetros) a 100 muy difuminado
    // (hasta 1,6 cm fuera del borde y un tercio dentro).
    std::uint8_t furLength = 50;
    std::uint8_t furClump = 30;
    std::uint8_t furThick = 25;
    std::uint8_t furGrizzle = 0;
    std::uint8_t furDark = 15;
    std::uint8_t coatBlend = 45;
    // El color de las marcas, libre (la paleta de AvatarPaint::Marks solo da muestras; markColor queda de las versiones de
    // antes). markWidth: el grosor de las marcas, 50 el de su dibujo, 0 finas, 100 gruesas (unos 6 mm por cada borde).
    // lightTone: la zona clara (vientre, garganta, hocico), 0 sin ella, 50 crema, 100 casi blanca (el tigre).
    Rgb markRgb{25, 22, 20};
    std::uint8_t markWidth = 50;
    std::uint8_t lightTone = 50;
    std::uint8_t Slider(AvatarSlider s) const { return body[static_cast<std::size_t>(s)]; }
    void SetSlider(AvatarSlider s, int value) { body[static_cast<std::size_t>(s)] = static_cast<std::uint8_t>(value < 0 ? 0 : value > 100 ? 100 : value); }
    bool operator==(const AvatarLook&) const = default;
};

// Las muestras de color del editor: ocho por paleta.
inline constexpr int kPaletteSize = 8;
enum class AvatarPaint : int { Suit, Trim, Visor, Eyes, Hair, Marks };
Rgb PaletteColor(AvatarPaint paint, int index);
int PaletteIndex(AvatarPaint paint, const Rgb& color);  // -1 si no es ninguna de la paleta

const char* Name(AvatarBuild build);
const char* Name(AvatarSlider slider);
const char* Name(AvatarHelmet helmet);
const char* Name(AvatarPack pack);
const char* Name(AvatarRace race);
const char* Name(AvatarFace face);
const char* Name(AvatarEyes eyes);
const char* Name(AvatarHair hair);
const char* Name(AvatarTrait trait);
const char* Name(AvatarMarks marks);
const char* Name(AvatarHat hat);
const char* Name(AvatarOutfit outfit);
const char* Name(AvatarArmor armor);
const char* Name(AvatarLashes lashes);
const char* Name(AvatarWrinkles wrinkles);
const char* Name(AvatarBrows brows);
// El nombre de la raza en las piezas de avatar.bin («felino», «canido»...); vacio en la humana.
const char* AvatarRaceId(AvatarRace race);
// El del cuerpo que lleva ese aspecto: con «_h» el de hembra (genero por debajo de 50). El cocodrilo solo tiene uno.
std::string AvatarBodyId(const AvatarLook& look);
bool AvatarRaceHasGender(AvatarRace race);
bool AvatarRaceHasFur(AvatarRace race);  // ni la humana, ni las de escamas o plumas
const char* GenderName(int gender);  // "Femenino", "Andrógino"...
// Piel, pelaje, escamas o plumas: el color base segun la raza.
Rgb SkinTone(int index, AvatarRace race = AvatarRace::Human);
const char* CoatName(AvatarRace race);   // "Piel", "Pelaje", "Escamas" o "Plumaje"
bool ArmorUnlocked(std::uint32_t unlocked, AvatarArmor armor);
// Por cuanto se multiplica el largo del pelaje de la raza: de 0,7 (largo 0) a 1 (50) y 4 (100).
float CoatLengthFactor(const AvatarLook& look);

// Paso entre RGB y tono (0..360), saturacion y brillo (0..1), para las barras del color de las marcas.
void RgbToHsv(const Rgb& c, float& hue, float& saturation, float& value);
Rgb HsvToRgb(float hue, float saturation, float value);

// Lo deja dentro de sus limites: lo que llega por la red o de un archivo tocado a mano no se cree.
AvatarLook Sanitized(AvatarLook look);

// Una complexion es un juego de barras: ponerla las cambia todas menos las de la columna.
void ApplyBuild(AvatarLook& look, AvatarBuild build);
bool IsBuildPreset(const AvatarLook& look);  // false si alguna barra se ha movido de su complexion

// 212 cifras hexadecimales (las 21 barras de la cara y, al final, las seis del pelaje). Las 200, las 158, las 152, las 88, las 52 y las 26 antiguas se siguen leyendo: lo nuevo, de serie, y las
// barras, las de su complexion.
// Decode devuelve false (y no toca out) si el texto no es un aspecto.
std::string EncodeLook(const AvatarLook& look);
bool DecodeLook(const std::string& text, AvatarLook& out);

// Una clave por aspecto distinto: el dibujo guarda un modelo por clave.
std::uint64_t LookKey(const AvatarLook& look);

// Un aspecto al azar pero con sentido, para quien no ha elegido (y para la consola: "aspecto azar").
AvatarLook RandomLook(std::uint32_t seed);

}  // namespace game
