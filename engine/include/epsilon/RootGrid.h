// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// RootGrid.h - Rejilla de los tramos de las raices de Europa (sphere.hlsl, EuropaRoots).
//
// Las raices son unos 50 000 tramos de arco sobre la esfera. Recorrerlos todos en cada pixel es lo que hundia
// los FPS de cerca. La tarjeta los calcula una vez (PSRootSegments) y aqui se reparten en las celdas de un
// cubo proyectado sobre la esfera (angulo igual en cada cara): cada celda guarda la lista de los tramos que
// pueden pintar alguno de sus pixeles. sphere.hlsl (EuropaRootsGrid) lee la lista de la celda de su pixel.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace eps {

// Lo mismo que RootCellOf en sphere.hlsl: la celda de una direccion (no hace falta que sea unitaria).
// Cara: 0 +X, 1 -X, 2 +Y, 3 -Y, 4 +Z, 5 -Z; dentro, (cara * n + j) * n + i.
std::uint32_t RootCellOf(float x, float y, float z, int cellsPerEdge);

// Cuanto puede pintar un tramo de ancho w lejos de su eje, en radianes (RootSegment en sphere.hlsl: hasta
// raiz de 6 veces el halo, de 4,5 w, o raiz de 6 veces el pixel), mas lo que el punto deformado q puede
// apartarse de la normal n y un margen.
float RootReach(float width, float maxTexel);

// Construye el contenido del buffer de la rejilla, en palabras de 32 bits:
//   [0] celdas por arista, [1] donde empiezan los comienzos de lista, [2] donde empiezan los indices,
//   [3] donde empiezan los tramos;
//   comienzos: 6 n^2 + 1 enteros (la lista de la celda c va de comienzo[c] a comienzo[c + 1]);
//   indices: el tramo de cada entrada;
//   tramos: 8 floats cada uno (a.xyz, ancho; b.xyz, fuerza con signo: positiva = tronco).
// a y b traen 4 floats por hueco, como salen de PSRootSegments; los huecos de ancho 0 se saltan.
// maxTexel: el pixel mas grande (en radianes) con que se va a leer la rejilla.
std::vector<std::uint32_t> BuildRootGrid(const float* a, const float* b, std::size_t slots, int cellsPerEdge, float maxTexel);

}  // namespace eps
