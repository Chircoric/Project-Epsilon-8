// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// Mesh.h - Datos de una malla. No sabe nada de la GPU ni de como se cargo.
//
// Vive en el nucleo porque es el contrato entre quien produce mallas (modulo de modelos) y
// quien las dibuja (backend). Unidad: la que use la malla; la instancia indica su escala.
#pragma once

#include <cstdint>
#include <vector>

#include "epsilon/Math3D.h"

namespace eps {

struct MeshVertex {
    Vec3f position;
    Vec3f normal;
    float u = 0, v = 0;
    float u2 = 0, v2 = 0;  // segunda UV, sin repetir: la del mapa horneado (relieve fino, oclusion, aristas)
    // Piel por huesos (Skeleton.h): hasta 4 huesos por vertice, indices y pesos en un byte cada uno (los pesos suman
    // 255). boneWeights = 0: sin piel, el vertice no se mueve. mesh.hlsl la aplica si la instancia trae paleta.
    std::uint32_t boneIndices = 0;
    std::uint32_t boneWeights = 0;
};

// Una matriz de hueso para la GPU: 3 filas de 4 (la fila de abajo, 0 0 0 1, no se manda). x' = fila0 . (x, y, z, 1).
// Es hueso en el mundo x inversa de su pose de reposo: lleva un vertice de la malla en reposo a su sitio animado.
// Huesos que la GPU admite en la paleta de una instancia.
inline constexpr int kMaxSkinBones = 128;

struct BoneMatrix {
    float r[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
};
inline BoneMatrix ToBoneMatrix(const Mat4f& m) {
    BoneMatrix b;
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 4; ++col) b.r[row][col] = m.m[col][row];
    return b;
}


// El cierre de los parpados de un vertice (cuanto baja en Y y avanza en Z al cerrar) en un float, para v2:
// dos medios flotantes. mesh.hlsl lo deshace solo en las instancias con blinkSeed > 0.
float PackBlink(float dy, float dz);
// Lo mismo para dos numeros cualesquiera (las capas de pelaje llevan en v2 la densidad y el largo).
inline float PackHalves(float a, float b) { return PackBlink(a, b); }
// Cuanto cierra los parpados un tripulante en el instante t (s), de 0 a 1: un parpadeo cada 2 a 6 s, de
// 0,2 s, distinto segun la semilla.
float BlinkAmount(double t, float seed);
// Pruebas: con 0 a 1, todos los tripulantes se quedan con los parpados asi; con un negativo, parpadean solos.
void ForceBlink(float amount);

struct MeshData {
    std::vector<MeshVertex> vertices;
    std::vector<std::uint32_t> indices;  // tres por triangulo
    // Con censorBlur > 0 la malla es piel a la vista: el backend la dibuja y despues cambia por una copia
    // muy desenfocada los pixeles visibles segun el peso de cada vertice, que va en u2 (0 nitido, 1
    // tapado del todo). censorBlur es el radio del desenfoque, en unidades de la malla.
    float censorBlur = 0;
};

// Mayor distancia de un vertice al origen de la malla.
inline float MeshRadius(const MeshData& mesh) {
    float best = 0;
    for (const MeshVertex& v : mesh.vertices) best = std::max(best, Dot(v.position, v.position));
    return std::sqrt(best);
}

}  // namespace eps
