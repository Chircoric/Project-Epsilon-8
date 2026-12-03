// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// BridgeDeck.h - El puente grande de la nave: 40 m de ancho y 11,2 m de alto, con el ventanal que coincide
// con el de la cupula de nave.gltf (medidas en docs/interior_ventanal.md), y la esclusa triple al exterior.
//
// Lo que se ve sale de modelos/puente.gltf (assets/modelos/puente/construir_puente.py); aqui queda lo que no
// depende del modelo: las paredes, el suelo, el ventanal y la esclusa, con las mismas cifras que el guion, y una
// version de cajas para cuando no hay glTF. Los muebles (gradas, isla, puestos) chocan con las cajas que el guion
// escribe en PuenteChoques.cpp. Va en los ejes de la cubierta, en metros: x (estribor = +x), y hacia arriba con el suelo
// del puente en 0, z hacia popa. Respecto al modelo de la nave: x_cubierta = -x_glTF, z_cubierta = z_glTF
// e y_cubierta = y_glTF - kBridgeFloorGltf.
#pragma once

#include <array>
#include <string>
#include <vector>

#include "epsilon/Math3D.h"
#include "epsilon/Mesh.h"
#include "epsilon/RenderTypes.h"
#include "game/SurfaceMaterials.h"

namespace game {

struct DeckPlan;

inline constexpr double kBridgeFloorGltf = 51.0;  // m: altura del suelo del puente en el modelo (y del glTF)
inline constexpr double kBridgeHalfWidth = 27.1;  // m: el puente mide 54,2 m de ancho: su cristal llega a los montantes de x = +-27,1 de la nave
inline constexpr double kBridgeHeight = 11.2;     // m: del suelo al techo, lo que mide el cristal
inline constexpr double kBridgeRear = -498.0;     // m (z): la pared de popa del puente; detras, la sala en T
// m: de la pared de popa del puente al primer tramo del pasillo de la nave: la sala en T de dos pisos (con los tuneles a
// las esclusas), que va en puente.gltf y en PuenteChoques.cpp (construir_puente.py, VEST_LEN).
inline constexpr double kBridgeVestibule = 14.4;
inline constexpr double kLockZ = -505.0;          // m (z): el eje de la esclusa triple
inline constexpr double kLockOuterX = 38.0;       // m (x): la cara interior de la compuerta exterior

// La z del cristal del ventanal, a la altura up sobre el suelo (0 a kBridgeHeight) y en x. El cristal es una
// media elipse abierta por popa que se inclina hacia dentro al subir (unos 51 grados respecto a la vertical).
double BridgeGlassZ(double x, double up);

// Una pieza del puente: malla en los ejes del motor (arriba es -Y) y de pies en la cubierta, su color y su
// superficie. Las que se llaman «lampara...» alumbran de verdad.
struct BridgePiece {
    std::string name;
    eps::MeshData mesh;
    eps::Color color;
    float emissive = 0.0f;
    Surface surface = Surface::Paint;
};

std::vector<BridgePiece> MakeBridgeShell();

// Los sitios con nombre del puente, en la cubierta (m): la silla en lo alto de la plataforma, el sitio donde se
// pulsa E en cada puesto (en el suelo de su terraza, frente al pupitre), donde se aparece, los cinco
// hologramas en arco ante la silla y las tres pantallas de las camaras de la nave en las paredes.
struct BridgeScreenMark {
    double x, y, z, yaw, width, height;  // yaw 0 mira a popa (+z)
};
struct BridgeLayout {
    eps::Vec3d chair, spawn, pilotage, weapons;
    std::array<BridgeScreenMark, 5> holograms;
    std::array<BridgeScreenMark, 3> cameras;  // babor, popa, estribor
};
const BridgeLayout& GetBridgeLayout();

// Lo que choca: suelo, paredes, parapeto del ventanal, los muebles de PuenteChoques.cpp y la esclusa. Pone
// ademas deck.origin, deck.bridge y deck.eva.
void AddBridgeSolids(DeckPlan& deck);

}  // namespace game
