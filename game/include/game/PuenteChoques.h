// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// PuenteChoques.h - Lo que choca de los muebles del puente grande y sus sitios con nombre. Los datos los escribe
// assets/modelos/puente/construir_puente.py en game/src/PuenteChoques.cpp, junto con el glTF que se ve: el
// anfiteatro de gradas hexagonales, la isla del capitan (con su sala de mantenimiento), la escalera y la pasarela,
// el foso del pilotaje, los puestos, las sillas y las barandillas. Las paredes, el suelo, el ventanal y la esclusa
// los pone BridgeDeck.cpp.
#pragma once

#include <span>

#include "epsilon/Math3D.h"

namespace game {

// Una caja alineada en los ejes de la cubierta, en metros: x (estribor +x), y hacia arriba con el suelo del
// puente en 0, z hacia popa.
struct BridgeSolidBox {
    double x0, y0, z0, x1, y1, z1;
};

std::span<const BridgeSolidBox> BridgeFurnitureSolids();

// Una silla de puesto: donde esta su pie (en el suelo de su grada, x y z de la cubierta) y hacia donde mira quien
// se sienta, de cara al pupitre (face: el mismo angulo que HumanoidState::yaw, 0 hacia +z). kind 0, un puesto de
// las gradas; 1, un artillero de la isla. Las dibuja el juego con las piezas silla_puesto_* de puente.gltf.
struct BridgeSeat {
    double x, y, z, face;
    int kind;
};

std::span<const BridgeSeat> BridgeSeats();

// Los sitios del guion, en los mismos ejes: la silla del capitan (donde se sienta), donde se aparece, y los
// puestos de pilotaje y de armas (donde se pulsa E, de pie en su suelo).
struct BridgeFurnitureSpots {
    eps::Vec3d chair, spawn, pilotage, weapons;
};

const BridgeFurnitureSpots& BridgeSpots();

}  // namespace game
