// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// FurCards.h - Las tarjetas de pelo puestas a mano (editor de tarjetas, pestaña PELO Y MARCAS > TARJETAS).
//
// El pelaje se genera solo (GameModels.cpp, AddFurTufts), pero hay formas que se encuentran probando: una tarjeta aqui, otra
// alla, mas larga, mas ancha, mas erguida. Cada tarjeta es un mechon (el mismo que los generados: una tumbada y otra de pie,
// cruzadas) colocado sobre la piel con su direccion, largo, ancho, opacidad, separacion de la piel, caida y abombado. Con
// la simetria activa, cada tarjeta nueva y cada cambio llevan su gemela reflejada en X. Las tarjetas viven en la figura de
// 1,80 m (se escalan con la altura de cada tripulante) y se guardan en un texto (tarjetas_pelaje.txt) que el juego lee
// al arrancar. Valen para todos los felinos; las otras razas las tendran cuando se generalice el pelaje.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "epsilon/Math3D.h"

namespace game {

struct FurCard {
    int id = 0;                         // identificador estable (1, 2, ...); 0, la tarjeta no esta puesta
    int twin = 0;                       // el id de su gemela simetrica, o 0
    eps::Vec3f position{0.0f, 0.0f, 0.0f};  // sobre la piel, en la figura de 1,80 m (m; -Y es arriba, +Z delante)
    float yaw = 0.0f;                   // giro de la direccion sobre la piel, en grados: 0 hacia abajo, positivo hacia la derecha de la figura
    float length = 0.06f;               // m
    float width = 0.030f;               // m
    float opacity = 1.0f;               // 0,1 a 1
    float lift = 0.45f;                 // 0 a 1: pegada a la piel .. erguida
    float sag = 0.35f;                  // 0 a 1: cuanto cae por su peso
    float bulge = 0.50f;                // 0 a 1: abombado de lado a lado
    int variant = 0;                    // 0 al azar; de 1 a kFurCardVariants, la variante de la imagen
    // Formas organicas (GameModels.cpp, EmitLock): el mechon no es una tira recta.
    float curl = 0.0f;                  // -1 a 1: se curva hacia un lado a lo largo (en C)
    float wave = 0.0f;                  // -1 a 1: vaiven en S
    float twist = 0.0f;                 // -1 a 1: la cara del mechon gira sobre su eje hasta la punta
    float flick = 0.25f;                // 0 a 1: la punta se levanta y se vuelve hacia fuera
    float taper = 0.5f;                 // 0 a 1: cuanto se estrecha la malla hacia la punta
    int style = 1;                      // 0 la imagen de mechones del pelaje; 1 el mechon detallado (MakeFurLockImage)
};

// Formas de partida para el editor (Forma: < >): cambian todos los valores de forma, no el sitio, la direccion ni la opacidad.
inline constexpr int kFurCardPresets = 6;
const char* FurCardPresetName(int preset);
void ApplyFurCardPreset(FurCard& card, int preset);

inline constexpr float kFurCardMinLength = 0.010f, kFurCardMaxLength = 0.200f;
inline constexpr float kFurCardMinWidth = 0.006f, kFurCardMaxWidth = 0.100f;

// La tarjeta reflejada en X (la gemela): posicion y direccion espejadas.
FurCard MirrorFurCard(const FurCard& card);

// El conjunto. Cada cambio sube la revision (entra en AvatarModelKey: los modelos se rehacen).
const std::vector<FurCard>& FurCards();
std::uint64_t FurCardsRevision();
const FurCard* FindFurCard(int id);
// Pone una tarjeta (su id lo da el conjunto); con symmetric y fuera del plano central, su gemela tambien. Devuelve el id.
int AddFurCard(FurCard card, bool symmetric);
// Cambia sus valores (no su id ni su vinculo). Con symmetric, la gemela copia los mismos valores reflejados (y se crea si
// no la tenia, salvo en el plano central). false si no existe.
bool EditFurCard(int id, const FurCard& values, bool symmetric);
// Con symmetric, quita tambien a su gemela.
bool RemoveFurCard(int id, bool symmetric);
void ClearFurCards();
// Texto: una tarjeta por linea. Devuelven false si no se pudo.
bool SaveFurCards(const std::string& path);
bool LoadFurCards(const std::string& path);

// El estado del editor (no se guarda): lo ensena la interfaz y lo cambian los botones y el raton.
struct FurCardEditor {
    bool active = false;     // la pagina TARJETAS esta abierta: el modelo del editor guarda su piel para poder apuntar
    bool symmetry = true;    // lo que se pone o cambia lleva su gemela
    int selected = 0;        // el id de la tarjeta elegida (0, ninguna)
    FurCard brush;           // los valores con que se pone la siguiente (y que muestran las barras si no hay ninguna elegida)
    bool markers = true;     // marca donde estan las tarjetas
    int panel = 0;           // que barras se ven: 0 medidas, 1 curvas
    int preset = 0;          // la ultima forma de partida elegida
    // La camara del editor (la imagen es pequeña: se acerca a la cabeza y se gira a mano).
    float viewYaw = 25.0f;    // grados; 0, de frente
    float viewZoom = 3.2f;    // aumentos
    float viewFocus = 0.90f;  // a que altura de la figura mira (0 los pies .. 1 la coronilla)
};
FurCardEditor& FurCardEdit();

// La piel del felino del editor, para apuntar con el raton (la rellena GameModels.cpp si FurCardEdit().active). En el espacio del
// modelo (ya escalado por la altura: scale = altura / 1,80 m).
void SetFurPickMesh(std::vector<eps::Vec3f> positions, std::vector<std::uint32_t> indices, float scale);
// El primer punto de la piel que toca el rayo (origen y direccion en el espacio del modelo). Devuelve la posicion
// (en la figura de 1,80 m) y la normal; false si no toca.
bool PickFurSkin(const eps::Vec3f& origin, const eps::Vec3f& direction, eps::Vec3f& position, eps::Vec3f& normal);
// La tarjeta mas cercana al rayo (por su raiz), hasta maxDistance m de la figura; 0 si ninguna.
int PickFurCard(const eps::Vec3f& origin, const eps::Vec3f& direction, float maxDistance);

}  // namespace game
