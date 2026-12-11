// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// GroundHeight.h - Altura del suelo bajo la camara, para pisar el planeta.
//
// El relieve de los planetas no existe como altura: sphere.hlsl solo calcula la pendiente de cada punto, que
// tuerce la normal al sombrear. Para chocar con el suelo hace falta la altura, y copiar todo el ruido del shader
// a C++ acabaria dando otro relieve (paso con las raices). Asi que la altura sale de lo que se ve: SdlGpuBackend
// descarga la pendiente de la baldosa local (un mipmap de 256 x 256) y aqui se integra (ecuacion de Poisson).
// La altura es relativa: su media en la rejilla es 0, la superficie de la esfera.
#pragma once

#include <vector>

namespace eps {

// Lo mismo que Tangents en sphere.hlsl: la base en la que la baldosa guarda la pendiente.
void SphereTangents(const float n[3], float t1[3], float t2[3]);

// Integra un gradiente (gx = dh/dx, gy = dh/dy, n x n, fila a fila) con paso step: devuelve h con media 0.
// Arranca de la suma por filas y columnas y la afina con sobrerrelajacion (iterations pasadas).
std::vector<float> IntegrateGradient(const std::vector<float>& gx, const std::vector<float>& gy, int n, float step, int iterations);

// La rejilla de alturas de una baldosa: plano tangente en center (proyeccion gnomonica, como la baldosa).
struct GroundGrid {
    int size = 0;                 // 0 = no hay
    float center[3] = {0, 0, 1};  // coordenadas del cuerpo
    float axisX[3] = {1, 0, 0}, axisY[3] = {0, 1, 0};
    float halfWidth = 1.0f;       // en el plano (tangente del angulo)
    std::vector<float> height;    // fraccion del radio, size x size; fila 0 = y = -halfWidth

    // Altura en la direccion dir (del cuerpo, no hace falta unitaria), interpolada. false si cae fuera.
    bool Sample(const float dir[3], float& height) const;
};

// Arma la rejilla con la pendiente de la baldosa: slope = 2 valores por texel (en la base de SphereTangents de
// cada punto, como la guarda PSSphereLocalBake), size x size, fila 0 = v = 0 (y = -halfWidth).
void BuildGroundGrid(GroundGrid& grid, const float* slope, int size, int iterations = 300);

// Sube o baja grid entera para que coincida con previous donde se solapan (la altura de una rejilla sola es
// relativa a su media: sin esto, saltaria al cambiar de baldosa). Devuelve false si no se solapan.
bool AlignGroundGrid(GroundGrid& grid, const GroundGrid& previous);

}  // namespace eps
