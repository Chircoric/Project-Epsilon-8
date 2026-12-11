// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#include "game/Avatar.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace game {

namespace {

constexpr int kOldLookBytes = 13;  // el aspecto de antes: cuerpo, casco, mochila y colores
constexpr int kRaceLookBytes = 26;  // y despues raza, cara, pelo, marcas y equipo
constexpr int kBarsLookBytes = kRaceLookBytes + kFaceSlidersFirst;  // y las barras del cuerpo
constexpr int kLockBytes = 8;  // por mechon: dos veces tres cifras, el tamaño y la simetria
constexpr int kLocksLookBytes = kBarsLookBytes + kHairLocks * kLockBytes;  // y los mechones
constexpr int kBrowsLookBytes = kLocksLookBytes + 3;  // y pestanas, arrugas y cejas
constexpr int kFaceLookBytes = kBrowsLookBytes + kAvatarSliders - kFaceSlidersFirst;  // y las barras de la cara
constexpr int kFurLookBytes = kFaceLookBytes + 6;  // y el pelaje: largo, masificacion, pelos espesos, canosos y oscuros, transicion
constexpr int kLookBytes = kFurLookBytes + 5;  // y las marcas: color libre, grosor y zona clara

// Las barras de cada complexion, hasta la columna, en el orden de AvatarSlider: musculo, grasa,
// profundidad, hombros, espalda, pecho, brazos, cuello, cintura, abdomen, cadera, gluteos, largo de
// piernas, muslos y pantorrillas.
constexpr std::uint8_t kPresets[static_cast<int>(AvatarBuild::Count)][kBuildSliders] = {
    {50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50},  // media
    {40, 25, 40, 45, 45, 50, 40, 45, 40, 40, 45, 45, 55, 40, 45},  // esbelta
    {70, 65, 65, 70, 65, 50, 65, 60, 60, 60, 55, 50, 45, 60, 60},  // robusta
    {80, 35, 50, 65, 70, 50, 62, 55, 40, 30, 48, 60, 50, 55, 60},  // atletica
    {40, 90, 70, 55, 50, 55, 62, 60, 80, 80, 70, 65, 48, 70, 60},  // corpulenta
};

void Bytes(const AvatarLook& l, std::uint8_t out[kLookBytes]) {
    const std::uint8_t b[kRaceLookBytes] = {static_cast<std::uint8_t>(l.build), l.heightCm, l.skin, static_cast<std::uint8_t>(l.helmet), static_cast<std::uint8_t>(l.pack),
                                        l.suit[0], l.suit[1], l.suit[2], l.trim[0], l.trim[1], l.trim[2], l.visor[0], l.visor[1],
                                        static_cast<std::uint8_t>(l.race), l.gender, static_cast<std::uint8_t>(l.face), static_cast<std::uint8_t>(l.eyes), l.eyeColor,
                                        static_cast<std::uint8_t>(l.hair), l.hairColor, static_cast<std::uint8_t>(l.trait), static_cast<std::uint8_t>(l.marks), l.markColor,
                                        static_cast<std::uint8_t>(l.hat), static_cast<std::uint8_t>(l.outfit), static_cast<std::uint8_t>(l.armor)};
    std::copy(b, b + kRaceLookBytes, out);
    std::copy(l.body.begin(), l.body.begin() + kFaceSlidersFirst, out + kRaceLookBytes);
    std::copy(l.body.begin() + kFaceSlidersFirst, l.body.end(), out + kBrowsLookBytes);
    std::uint8_t* at = out + kBarsLookBytes;
    for (const HairLock& k : l.locks) {
        std::copy(k.at, k.at + 3, at);
        std::copy(k.push, k.push + 3, at + 3);
        at[6] = k.radius;
        at[7] = k.mirror;
        at += kLockBytes;
    }
    out[kLocksLookBytes] = static_cast<std::uint8_t>(l.lashes);
    out[kLocksLookBytes + 1] = static_cast<std::uint8_t>(l.wrinkles);
    out[kLocksLookBytes + 2] = static_cast<std::uint8_t>(l.brows);
    const std::uint8_t fur[6] = {l.furLength, l.furClump, l.furThick, l.furGrizzle, l.furDark, l.coatBlend};
    std::copy(fur, fur + 6, out + kFaceLookBytes);
    const std::uint8_t marks[5] = {l.markRgb[0], l.markRgb[1], l.markRgb[2], l.markWidth, l.lightTone};
    std::copy(marks, marks + 5, out + kFurLookBytes);
}

template <class E>
const char* Pick(E value, std::initializer_list<const char*> names) {
    const auto i = static_cast<std::size_t>(value);
    return i < names.size() ? names.begin()[i] : names.begin()[0];
}

}  // namespace

const char* Name(AvatarBuild v) { return Pick(v, {"Media", "Esbelta", "Robusta", "Atlética", "Corpulenta"}); }
const char* Name(AvatarSlider v) {
    return Pick(v, {"Musculatura", "Grasa", "Profundidad", "Hombros", "Espalda", "Pecho", "Brazos", "Cuello", "Cintura", "Abdomen", "Cadera", "Glúteos", "Largo de piernas", "Muslos",
                    "Pantorrillas", "Curva lumbar", "Curva dorsal", "Cuello adelantado", "Alto de la frente", "Frente inclinada", "Sienes",
                    "Altura de las cejas", "Ángulo de las cejas", "Arco de las cejas", "Pómulos", "Mejillas", "Ancho de la nariz", "Largo de la nariz",
                    "Puente de la nariz", "Punta de la nariz", "Aletas de la nariz", "Mandíbula", "Barbilla saliente", "Alto de la barbilla", "Labios",
                    "Ancho de la boca", "Tamaño de las orejas", "Orejas separadas", "Orejas en punta"});
}
const char* Name(AvatarHelmet v) { return Pick(v, {"Visor", "Casco cerrado", "Casco con cresta", "Sin casco"}); }
const char* Name(AvatarPack v) { return Pick(v, {"Mochila", "Tanques", "Nada"}); }
const char* Name(AvatarRace v) { return Pick(v, {"Humana", "Felina", "Lupina", "Vulpina", "Lepórida", "Sauria", "Aviar", "Cérvida", "Úrsida", "Roedora", "Tigre", "Leonina", "Cocodrilo"}); }
const char* Name(AvatarFace v) { return Pick(v, {"Ovalada", "Angulosa", "Redonda", "Alargada", "De corazón", "Cuadrada"}); }
const char* Name(AvatarEyes v) { return Pick(v, {"Almendrados", "Redondos", "Rasgados", "Pupila de rendija", "Grandes", "Caídos"}); }
const char* Name(AvatarHair v) { return Pick(v, {"Rapado", "Corto", "Melena corta", "Coleta", "Cresta", "Rastas", "Moño", "Largo", "Trenza", "Calvo", "Revuelto", "Flequillo", "Hacia atrás", "Melena recta", "Afro"}); }
const char* Name(AvatarTrait v) { return Pick(v, {"Ninguno", "Pecas", "Cicatriz", "Colmillos", "Cuernos pequeños", "Bigotes", "Pendientes"}); }
const char* Name(AvatarMarks v) { return Pick(v, {"Ninguna", "Rayas", "Manchas", "Antifaz", "Degradado", "Tribales", "Luminiscentes", "Tigre", "Atigrado"}); }
const char* Name(AvatarHat v) { return Pick(v, {"Ninguno", "Gorra", "Boina", "Sombrero de ala", "Gorro de lana", "Pañuelo", "Capucha"}); }
const char* Name(AvatarOutfit v) { return Pick(v, {"Traje de vuelo", "Mono de ingeniería", "Uniforme de mando", "Ropa de calle", "Cazadora de piloto", "Bata de laboratorio", "Ropa interior"}); }
const char* Name(AvatarArmor v) { return Pick(v, {"Ninguna", "Chaleco ligero", "Placas de asalto", "Exoesqueleto", "Armadura de vacío", "Armadura alienígena"}); }
const char* Name(AvatarLashes v) { return Pick(v, {"Sin pestañas", "Finas", "Naturales", "Densas", "Espesas"}); }
const char* Name(AvatarWrinkles v) { return Pick(v, {"Sin arrugas", "Suaves", "Marcadas"}); }
const char* Name(AvatarBrows v) { return Pick(v, {"Sin cejas", "Naturales", "Arqueadas", "Rectas", "Finas", "Pobladas", "Suaves"}); }

const char* GenderName(int gender) {
    if (gender < 20) return "Femenino";
    if (gender < 40) return "Más bien femenino";
    if (gender <= 60) return "Andrógino";
    if (gender <= 80) return "Más bien masculino";
    return "Masculino";
}

const char* AvatarRaceId(AvatarRace race) {
    return Pick(race, {"", "felino", "canido", "vulpino", "leporido", "saurio", "aviar", "cervido", "ursido", "roedor", "tigre", "leon", "cocodrilo"});
}

bool AvatarRaceHasGender(AvatarRace race) { return race != AvatarRace::Crocodile; }

bool AvatarRaceHasFur(AvatarRace race) {
    return race != AvatarRace::Human && race != AvatarRace::Saurian && race != AvatarRace::Avian && race != AvatarRace::Crocodile;
}

std::string AvatarBodyId(const AvatarLook& look) {
    std::string id = AvatarRaceId(look.race);
    if (!id.empty() && AvatarRaceHasGender(look.race) && look.gender < 50) id += "_h";
    return id;
}

const char* CoatName(AvatarRace race) {
    switch (race) {
        case AvatarRace::Human: return "Piel";
        case AvatarRace::Saurian:
        case AvatarRace::Crocodile: return "Escamas";
        case AvatarRace::Avian: return "Plumaje";
        default: return "Pelaje";
    }
}

float CoatLengthFactor(const AvatarLook& look) {
    // Por debajo del de la raza, de 0,7 a 1 (antes llegaba a 0,25: tan corto parecia piel pintada).
    const float value = static_cast<float>(std::min<int>(look.furLength, 100));
    return value < 50.0f ? 0.7f + 0.3f * value / 50.0f : std::exp2((value - 50.0f) / 25.0f);
}

bool ArmorUnlocked(std::uint32_t unlocked, AvatarArmor armor) { return ((unlocked | kArmorFree) >> static_cast<int>(armor) & 1u) != 0; }

Rgb SkinTone(int index, AvatarRace race) {
    const int i = std::clamp(index, 0, kSkinTones - 1);
    static constexpr Rgb kSkin[kSkinTones] = {{250, 214, 186}, {236, 188, 150}, {219, 173, 138}, {190, 140, 100},
                                              {158, 108, 72},  {120, 80, 52},   {86, 58, 40},    {150, 170, 190}};  // la ultima, palida azulada
    static constexpr Rgb kFur[kSkinTones] = {{240, 232, 220}, {214, 160, 90}, {190, 100, 40}, {130, 90, 60}, {90, 70, 55}, {160, 160, 165}, {40, 36, 34}, {120, 150, 200}};
    static constexpr Rgb kScales[kSkinTones] = {{90, 150, 80}, {60, 110, 70}, {150, 160, 70}, {200, 120, 50}, {170, 50, 40}, {60, 90, 150}, {40, 40, 50}, {210, 200, 170}};
    static constexpr Rgb kFeathers[kSkinTones] = {{245, 245, 240}, {60, 60, 70}, {150, 100, 60}, {210, 170, 60}, {200, 70, 50}, {60, 130, 200}, {70, 150, 90}, {120, 70, 150}};
    switch (race) {
        case AvatarRace::Human: return kSkin[i];
        case AvatarRace::Saurian:
        case AvatarRace::Crocodile: return kScales[i];
        case AvatarRace::Avian: return kFeathers[i];
        default: return kFur[i];
    }
}

void ApplyBuild(AvatarLook& look, AvatarBuild build) {
    look.build = static_cast<int>(build) < static_cast<int>(AvatarBuild::Count) ? build : AvatarBuild::Medium;
    std::copy_n(kPresets[static_cast<int>(look.build)], kBuildSliders, look.body.begin());
}

bool IsBuildPreset(const AvatarLook& look) {
    const int i = static_cast<int>(look.build);
    return i < static_cast<int>(AvatarBuild::Count) && std::equal(kPresets[i], kPresets[i] + kBuildSliders, look.body.begin());
}

AvatarLook Sanitized(AvatarLook l) {
    const auto below = [](auto value, auto count) { return static_cast<int>(value) < static_cast<int>(count) ? value : decltype(value){}; };
    l.build = below(l.build, AvatarBuild::Count);
    l.helmet = below(l.helmet, AvatarHelmet::Count);
    l.pack = below(l.pack, AvatarPack::Count);
    l.race = below(l.race, AvatarRace::Count);
    l.face = below(l.face, AvatarFace::Count);
    l.eyes = below(l.eyes, AvatarEyes::Count);
    l.hair = below(l.hair, AvatarHair::Count);
    l.trait = below(l.trait, AvatarTrait::Count);
    l.marks = below(l.marks, AvatarMarks::Count);
    l.hat = below(l.hat, AvatarHat::Count);
    l.outfit = below(l.outfit, AvatarOutfit::Count);
    l.armor = below(l.armor, AvatarArmor::Count);
    if (static_cast<int>(l.lashes) >= static_cast<int>(AvatarLashes::Count)) l.lashes = AvatarLashes::Natural;
    l.wrinkles = below(l.wrinkles, AvatarWrinkles::Count);
    if (static_cast<int>(l.brows) >= static_cast<int>(AvatarBrows::Count)) l.brows = AvatarBrows::Natural;
    l.heightCm = static_cast<std::uint8_t>(std::clamp(static_cast<int>(l.heightCm), kAvatarMinCm, kAvatarMaxCm));
    l.skin = static_cast<std::uint8_t>(std::min(static_cast<int>(l.skin), kSkinTones - 1));
    l.gender = static_cast<std::uint8_t>(std::min(static_cast<int>(l.gender), 100));
    l.eyeColor = static_cast<std::uint8_t>(std::min(static_cast<int>(l.eyeColor), kPaletteSize - 1));
    l.hairColor = static_cast<std::uint8_t>(std::min(static_cast<int>(l.hairColor), kPaletteSize - 1));
    l.markColor = static_cast<std::uint8_t>(std::min(static_cast<int>(l.markColor), kPaletteSize - 1));
    for (std::uint8_t& v : l.body) v = static_cast<std::uint8_t>(std::min(static_cast<int>(v), 100));
    for (HairLock& k : l.locks) {
        for (std::uint8_t& v : k.at) v = static_cast<std::uint8_t>(std::min(static_cast<int>(v), 100));
        for (std::uint8_t& v : k.push) v = static_cast<std::uint8_t>(std::min(static_cast<int>(v), 100));
        k.radius = static_cast<std::uint8_t>(std::min(static_cast<int>(k.radius), 100));
        k.mirror = static_cast<std::uint8_t>(std::min(static_cast<int>(k.mirror), 1));
    }
    for (std::uint8_t* v : {&l.furLength, &l.furClump, &l.furThick, &l.furGrizzle, &l.furDark}) *v = static_cast<std::uint8_t>(std::min(static_cast<int>(*v), 100));
    l.coatBlend = static_cast<std::uint8_t>(std::min(static_cast<int>(l.coatBlend), 100));
    l.markWidth = static_cast<std::uint8_t>(std::min(static_cast<int>(l.markWidth), 100));
    l.lightTone = static_cast<std::uint8_t>(std::min(static_cast<int>(l.lightTone), 100));
    l.visor[2] = 255;  // ver EncodeLook
    return l;
}

// El visor solo guarda rojo y verde: el azul se deduce (un cristal siempre tira a frio).
std::string EncodeLook(const AvatarLook& look) {
    static const char* kHex = "0123456789abcdef";
    std::uint8_t b[kLookBytes];
    Bytes(look, b);
    std::string text;
    for (const std::uint8_t v : b) {
        text += kHex[v >> 4];
        text += kHex[v & 15];
    }
    return text;
}

bool DecodeLook(const std::string& text, AvatarLook& out) {
    const int count = static_cast<int>(text.size()) / 2;
    if (text.size() % 2 != 0 || (count != kLookBytes && count != kFurLookBytes && count != kFaceLookBytes && count != kBrowsLookBytes && count != kLocksLookBytes && count != kBarsLookBytes && count != kRaceLookBytes && count != kOldLookBytes)) return false;
    std::uint8_t b[kLookBytes];
    for (int i = 0; i < count; ++i) {
        int v = 0;
        for (int k = 0; k < 2; ++k) {
            const char c = text[static_cast<std::size_t>(i * 2 + k)];
            int digit = -1;
            if (c >= '0' && c <= '9') digit = c - '0';
            else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
            if (digit < 0) return false;
            v = v * 16 + digit;
        }
        b[i] = static_cast<std::uint8_t>(v);
    }
    AvatarLook l;
    l.build = static_cast<AvatarBuild>(b[0]);
    l.heightCm = b[1];
    l.skin = b[2];
    l.helmet = static_cast<AvatarHelmet>(b[3]);
    l.pack = static_cast<AvatarPack>(b[4]);
    l.suit = {b[5], b[6], b[7]};
    l.trim = {b[8], b[9], b[10]};
    l.visor = {b[11], b[12], 255};
    if (count >= kRaceLookBytes) {
        l.race = static_cast<AvatarRace>(b[13]);
        l.gender = b[14];
        l.face = static_cast<AvatarFace>(b[15]);
        l.eyes = static_cast<AvatarEyes>(b[16]);
        l.eyeColor = b[17];
        l.hair = static_cast<AvatarHair>(b[18]);
        l.hairColor = b[19];
        l.trait = static_cast<AvatarTrait>(b[20]);
        l.marks = static_cast<AvatarMarks>(b[21]);
        l.markColor = b[22];
        l.hat = static_cast<AvatarHat>(b[23]);
        l.outfit = static_cast<AvatarOutfit>(b[24]);
        l.armor = static_cast<AvatarArmor>(b[25]);
    }
    if (count >= kBarsLookBytes)
        std::copy(b + kRaceLookBytes, b + kBarsLookBytes, l.body.begin());
    else
        ApplyBuild(l, l.build);  // de antes de las barras: las de su complexion
    if (count >= kLocksLookBytes) {
        const std::uint8_t* at = b + kBarsLookBytes;
        for (HairLock& k : l.locks) {
            std::copy(at, at + 3, k.at);
            std::copy(at + 3, at + 6, k.push);
            k.radius = at[6];
            k.mirror = at[7];
            at += kLockBytes;
        }
    }
    if (count >= kFaceLookBytes) std::copy(b + kBrowsLookBytes, b + kFaceLookBytes, l.body.begin() + kFaceSlidersFirst);
    if (count >= kFurLookBytes) {  // de antes no lo hay: el de serie
        l.furLength = b[kFaceLookBytes];
        l.furClump = b[kFaceLookBytes + 1];
        l.furThick = b[kFaceLookBytes + 2];
        l.furGrizzle = b[kFaceLookBytes + 3];
        l.furDark = b[kFaceLookBytes + 4];
        l.coatBlend = b[kFaceLookBytes + 5];
    }
    if (count == kLookBytes) {
        l.markRgb = {b[kFurLookBytes], b[kFurLookBytes + 1], b[kFurLookBytes + 2]};
        l.markWidth = b[kFurLookBytes + 3];
        l.lightTone = b[kFurLookBytes + 4];
    } else {
        l.markRgb = PaletteColor(AvatarPaint::Marks, std::min(static_cast<int>(l.markColor), kPaletteSize - 1));  // el de la paleta de antes
    }
    if (count >= kBrowsLookBytes) {  // de antes no hay: pestanas y cejas naturales, sin arrugas
        l.lashes = static_cast<AvatarLashes>(b[kLocksLookBytes]);
        l.wrinkles = static_cast<AvatarWrinkles>(b[kLocksLookBytes + 1]);
        l.brows = static_cast<AvatarBrows>(b[kLocksLookBytes + 2]);
    }
    out = Sanitized(l);
    return true;
}

std::uint64_t LookKey(const AvatarLook& look) {
    std::uint8_t b[kLookBytes];
    Bytes(Sanitized(look), b);
    std::uint64_t key = 1469598103934665603ull;  // FNV-1a
    for (const std::uint8_t v : b) key = (key ^ v) * 1099511628211ull;
    return key;
}

Rgb PaletteColor(AvatarPaint paint, int index) {
    // Colores con nombre: lo que llevaria una tripulacion de verdad, no ruido.
    static constexpr Rgb kSuits[kPaletteSize] = {{255, 140, 41}, {60, 110, 170}, {200, 60, 50}, {230, 230, 225}, {70, 120, 80}, {120, 90, 160}, {40, 40, 46}, {220, 190, 60}};
    static constexpr Rgb kTrims[kPaletteSize] = {{46, 48, 56}, {200, 200, 205}, {120, 80, 40}, {25, 25, 30}, {255, 140, 41}, {150, 30, 30}, {30, 70, 120}, {180, 150, 90}};
    static constexpr Rgb kVisors[kPaletteSize] = {{89, 217, 255}, {255, 190, 255}, {120, 255, 255}, {255, 90, 255}, {255, 255, 255}, {60, 120, 255}, {255, 60, 255}, {180, 255, 255}};
    static constexpr Rgb kEyes[kPaletteSize] = {{90, 60, 35}, {60, 120, 190}, {70, 140, 80}, {150, 150, 160}, {200, 160, 40}, {170, 40, 40}, {150, 80, 200}, {80, 230, 230}};
    static constexpr Rgb kHair[kPaletteSize] = {{25, 20, 18}, {80, 50, 30}, {160, 110, 60}, {230, 200, 130}, {170, 60, 30}, {220, 220, 225}, {60, 110, 220}, {220, 80, 160}};
    static constexpr Rgb kMarks[kPaletteSize] = {{25, 22, 20}, {245, 240, 230}, {120, 70, 40}, {200, 60, 40}, {255, 170, 40}, {60, 200, 220}, {150, 90, 230}, {90, 220, 120}};
    const int i = std::clamp(index, 0, kPaletteSize - 1);
    switch (paint) {
        case AvatarPaint::Suit: return kSuits[i];
        case AvatarPaint::Trim: return kTrims[i];
        case AvatarPaint::Visor: return kVisors[i];
        case AvatarPaint::Eyes: return kEyes[i];
        case AvatarPaint::Hair: return kHair[i];
        default: return kMarks[i];
    }
}

void RgbToHsv(const Rgb& c, float& hue, float& saturation, float& value) {
    const float r = c[0] / 255.0f, g = c[1] / 255.0f, b = c[2] / 255.0f;
    const float hi = std::max({r, g, b}), lo = std::min({r, g, b}), d = hi - lo;
    value = hi;
    saturation = hi > 0.0f ? d / hi : 0.0f;
    if (d <= 0.0f) hue = 0.0f;
    else if (hi == r) hue = 60.0f * std::fmod((g - b) / d + 6.0f, 6.0f);
    else if (hi == g) hue = 60.0f * ((b - r) / d + 2.0f);
    else hue = 60.0f * ((r - g) / d + 4.0f);
}

Rgb HsvToRgb(float hue, float saturation, float value) {
    const float h = std::fmod(std::fmod(hue, 360.0f) + 360.0f, 360.0f) / 60.0f, s = std::clamp(saturation, 0.0f, 1.0f), v = std::clamp(value, 0.0f, 1.0f);
    const float c = v * s, x = c * (1.0f - std::fabs(std::fmod(h, 2.0f) - 1.0f)), m = v - c;
    float r = 0.0f, g = 0.0f, b = 0.0f;
    switch (static_cast<int>(h)) {
        case 0: r = c, g = x; break;
        case 1: r = x, g = c; break;
        case 2: g = c, b = x; break;
        case 3: g = x, b = c; break;
        case 4: r = x, b = c; break;
        default: r = c, b = x; break;
    }
    const auto byte = [&](float t) { return static_cast<std::uint8_t>(std::lround(std::clamp(t + m, 0.0f, 1.0f) * 255.0f)); };
    return {byte(r), byte(g), byte(b)};
}

int PaletteIndex(AvatarPaint paint, const Rgb& color) {
    for (int i = 0; i < kPaletteSize; ++i) {
        Rgb c = PaletteColor(paint, i);
        if (paint == AvatarPaint::Visor) c[2] = 255;
        if (c == color) return i;
    }
    return -1;
}

AvatarLook RandomLook(std::uint32_t seed) {
    std::mt19937 rng(seed);
    const auto pick = [&](int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); };
    const auto count = [](auto e) { return static_cast<int>(e); };
    AvatarLook l;
    ApplyBuild(l, static_cast<AvatarBuild>(pick(count(AvatarBuild::Count))));
    l.heightCm = static_cast<std::uint8_t>(kAvatarMinCm + pick(kAvatarMaxCm - kAvatarMinCm + 1));
    l.skin = static_cast<std::uint8_t>(pick(kSkinTones));
    l.helmet = static_cast<AvatarHelmet>(pick(count(AvatarHelmet::Count)));
    l.pack = static_cast<AvatarPack>(pick(count(AvatarPack::Count)));
    l.suit = PaletteColor(AvatarPaint::Suit, pick(kPaletteSize));
    l.trim = PaletteColor(AvatarPaint::Trim, pick(kPaletteSize));
    l.visor = PaletteColor(AvatarPaint::Visor, pick(kPaletteSize));
    // La mitad, humanos; la otra mitad, de cualquier raza hibrida.
    l.race = pick(2) == 0 ? AvatarRace::Human : static_cast<AvatarRace>(1 + pick(count(AvatarRace::Count) - 1));
    l.gender = static_cast<std::uint8_t>(pick(101));
    l.face = static_cast<AvatarFace>(pick(count(AvatarFace::Count)));
    l.eyes = static_cast<AvatarEyes>(pick(count(AvatarEyes::Count)));
    l.eyeColor = static_cast<std::uint8_t>(pick(kPaletteSize));
    l.hair = static_cast<AvatarHair>(pick(count(AvatarHair::Count)));
    l.hairColor = static_cast<std::uint8_t>(pick(kPaletteSize));
    l.trait = pick(2) == 0 ? AvatarTrait::None : static_cast<AvatarTrait>(pick(count(AvatarTrait::Count)));
    l.marks = pick(2) == 0 ? AvatarMarks::None : static_cast<AvatarMarks>(pick(count(AvatarMarks::Count)));
    l.markColor = static_cast<std::uint8_t>(pick(kPaletteSize));
    l.markRgb = PaletteColor(AvatarPaint::Marks, l.markColor);
    l.hat = pick(3) == 0 ? static_cast<AvatarHat>(pick(count(AvatarHat::Count))) : AvatarHat::None;
    l.outfit = static_cast<AvatarOutfit>(pick(count(AvatarOutfit::Underwear)));  // nadie al azar sale en ropa interior
    l.armor = pick(3) == 0 ? AvatarArmor::LightVest : AvatarArmor::None;  // al azar, solo lo de serie
    // Cada cual a su manera: unos puntos arriba o abajo de su complexion, y la columna casi recta.
    for (std::uint8_t& v : l.body) v = static_cast<std::uint8_t>(std::clamp(v + pick(21) - 10, 0, 100));
    l.lashes = static_cast<AvatarLashes>(1 + pick(count(AvatarLashes::Count) - 1));
    l.wrinkles = pick(3) == 0 ? static_cast<AvatarWrinkles>(1 + pick(2)) : AvatarWrinkles::None;
    l.brows = static_cast<AvatarBrows>(1 + pick(count(AvatarBrows::Count) - 1));
    // El pelaje: casi siempre cerca del largo de la raza; unos pocos, largo o muy corto.
    l.furLength = static_cast<std::uint8_t>(pick(5) == 0 ? pick(101) : 40 + pick(21));
    l.furClump = static_cast<std::uint8_t>(10 + pick(61));
    l.furThick = static_cast<std::uint8_t>(pick(61));
    l.furGrizzle = static_cast<std::uint8_t>(pick(4) == 0 ? pick(71) : 0);
    l.furDark = static_cast<std::uint8_t>(pick(51));
    l.coatBlend = static_cast<std::uint8_t>(pick(4) == 0 ? pick(11) : 25 + pick(61));
    l.markWidth = static_cast<std::uint8_t>(35 + pick(31));
    l.lightTone = static_cast<std::uint8_t>(l.marks == AvatarMarks::Tiger ? 70 + pick(31) : 30 + pick(41));
    return Sanitized(l);
}

}  // namespace game
