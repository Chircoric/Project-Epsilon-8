// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// Recorrido.h - El camino del puente al apartamento A (assets/modelos/pasillo/recorrido_residencial.py).
//
// En el casco: una puerta en la pared de popa del piso de arriba de la sala en T, dos modulos del pasillo de
// referencia y el vestibulo de los elevadores residenciales (modelos/recorrido_casco.gltf, en los ejes de la
// cubierta, como puente.gltf). En el anillo: el vestibulo de llegada con las puertas de los apartamentos
// (modelos/galeria_anillo.gltf, en los ejes del apartamento, como apartamento.gltf).
#pragma once

#include <span>

#include "epsilon/Math3D.h"
#include "game/PuenteChoques.h"

namespace game {

// El suelo del recorrido del casco (el del piso de arriba de la sala en T) y la z de su puerta (la cara de fuera de la
// pared de popa de la sala), en los ejes de la cubierta (m).
inline constexpr double kRouteFloor = 5.0, kRouteDoorZ = -489.2;

// Las cajas de choque del recorrido del casco, en los ejes de la cubierta (m). Las escribe el guion en
// RecorridoChoques.cpp.
std::span<const BridgeSolidBox> RouteSolids();

// Donde se llama a cada elevador del vestibulo del casco: en el suelo, ante su puerta.
std::span<const eps::Vec3d> RouteElevatorCalls();

// Donde aparece quien llega al anillo y hacia donde mira, en los ejes del apartamento A (x a lo largo de la
// fachada, y desde el ventanal, z arriba; m): de pie ante los elevadores del vestibulo del anillo, de cara a la
// puerta del apartamento.
inline constexpr double kRingArrivalX = 13.85, kRingArrivalY = 37.0, kRingArrivalZ = 4.65;
// El suelo del vestibulo del anillo (m, ejes del apartamento) y hacia donde se mira al llegar (grados: 0 hacia
// dentro, lejos del ventanal; 180 hacia el ventanal).
inline constexpr double kRingFloor = 3.0, kRingArrivalYaw = 213.0;

// Lo que choca en el anillo: el apartamento A y su vestibulo, en los ejes del cuerpo a pie (x = X del apartamento,
// y arriba, z = Y del apartamento; m). Las escribe assets/modelos/pasillo/anillo_choques.py en AnilloChoques.cpp.
std::span<const BridgeSolidBox> RingSolids();
// Donde se llama a cada elevador del vestibulo del anillo para volver al casco, en los mismos ejes.
std::span<const eps::Vec3d> RingElevatorCalls();

}  // namespace game
