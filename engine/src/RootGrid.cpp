// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#include "epsilon/RootGrid.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace eps {

namespace {

constexpr float kQuarterPi = 0.78539816f;

// Ejes de cada cara: el que sale de ella (con su signo) y los dos que la recorren (u, v).
struct FaceAxes {
    int axis;
    float sign;
    int u, v;
};
constexpr FaceAxes kFaces[6] = {{0, 1.0f, 1, 2}, {0, -1.0f, 1, 2}, {1, 1.0f, 0, 2}, {1, -1.0f, 0, 2}, {2, 1.0f, 0, 1}, {2, -1.0f, 0, 1}};

int CellIndex(float angle, int n) {
    const int i = static_cast<int>(std::floor((angle / kQuarterPi + 1.0f) * 0.5f * static_cast<float>(n)));
    return std::clamp(i, 0, n - 1);
}

}  // namespace

std::uint32_t RootCellOf(float x, float y, float z, int n) {
    const float ax = std::fabs(x), ay = std::fabs(y), az = std::fabs(z);
    int face;
    float u, v;
    if (ax >= ay && ax >= az) {
        face = x > 0.0f ? 0 : 1;
        u = y / ax;
        v = z / ax;
    } else if (ay >= az) {
        face = y > 0.0f ? 2 : 3;
        u = x / ay;
        v = z / ay;
    } else {
        face = z > 0.0f ? 4 : 5;
        u = x / az;
        v = y / az;
    }
    const int i = CellIndex(std::atan(u), n), j = CellIndex(std::atan(v), n);
    return static_cast<std::uint32_t>((face * n + j) * n + i);
}

float RootReach(float width, float maxTexel) {
    constexpr float kSqrt6 = 2.4494897f;
    // El punto deformado q se aparta de n hasta raiz de 3 veces (0,006 + 0,0015): 0,013 rad.
    return std::max(4.5f * width * kSqrt6, maxTexel * kSqrt6) + 0.014f + 0.002f;
}

std::vector<std::uint32_t> BuildRootGrid(const float* a, const float* b, std::size_t slots, int n, float maxTexel) {
    const std::size_t cells = static_cast<std::size_t>(6 * n * n);
    // Los tramos que existen, compactados.
    std::vector<std::uint32_t> live;
    live.reserve(slots / 2);
    for (std::size_t s = 0; s < slots; ++s)
        if (a[s * 4 + 3] > 0.0f) live.push_back(static_cast<std::uint32_t>(s));

    // Para cada tramo, las celdas de cada cara que su casquete de alcance puede tocar. El casquete va
    // centrado en el punto medio del arco, con radio medio arco mas el alcance. En una cara, los puntos de
    // angulo u constante forman un circulo maximo que pasa por el eje v: el casquete lo corta si la distancia
    // desde su centro es menor que el radio, lo que da un intervalo exacto de angulos u (y lo mismo en v).
    std::vector<std::uint32_t> counts(cells + 1, 0);
    std::vector<std::pair<std::uint32_t, std::uint32_t>> entries;   // (celda, tramo compactado)
    entries.reserve(live.size() * 48);
    for (std::uint32_t k = 0; k < live.size(); ++k) {
        const float* pa = a + live[k] * 4;
        const float* pb = b + live[k] * 4;
        float m[3] = {pa[0] + pb[0], pa[1] + pb[1], pa[2] + pb[2]};
        const float len = std::sqrt(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
        if (len < 1e-6f) continue;
        for (float& c : m) c /= len;
        const float cosAb = std::clamp(pa[0] * pb[0] + pa[1] * pb[1] + pa[2] * pb[2], -1.0f, 1.0f);
        const float radius = 0.5f * std::acos(cosAb) + RootReach(pa[3], maxTexel);
        const float sinR = std::sin(std::min(radius, 1.5f));
        for (int f = 0; f < 6; ++f) {
            const FaceAxes& fa = kFaces[f];
            const float out = m[fa.axis] * fa.sign;
            if (out <= 0.0f) continue;   // un casquete pequeno no llega a una cara que esta de espaldas
            const auto range = [&](int axis, int& lo, int& hi) {
                const float along = m[axis];
                const float rho = std::sqrt(along * along + out * out);
                const float centre = std::atan2(along, out);
                const float spread = rho > sinR ? std::asin(sinR / rho) : 1.5707963f;
                const float from = std::max(centre - spread, -kQuarterPi), to = std::min(centre + spread, kQuarterPi);
                if (from > to) return false;
                lo = CellIndex(from, n);
                hi = CellIndex(to, n);
                return true;
            };
            int i0, i1, j0, j1;
            if (!range(fa.u, i0, i1) || !range(fa.v, j0, j1)) continue;
            for (int j = j0; j <= j1; ++j)
                for (int i = i0; i <= i1; ++i) {
                    const auto cell = static_cast<std::uint32_t>((f * n + j) * n + i);
                    entries.emplace_back(cell, k);
                    ++counts[cell];
                }
        }
    }

    const std::uint32_t header = 4;
    const auto startWord = header;
    const auto indexWord = static_cast<std::uint32_t>(startWord + cells + 1);
    const auto segmentWord = static_cast<std::uint32_t>(indexWord + entries.size());
    std::vector<std::uint32_t> out(segmentWord + live.size() * 8, 0);
    out[0] = static_cast<std::uint32_t>(n);
    out[1] = startWord;
    out[2] = indexWord;
    out[3] = segmentWord;
    // Comienzos de lista (suma acumulada) y relleno.
    std::uint32_t run = 0;
    for (std::size_t c = 0; c < cells; ++c) {
        out[startWord + c] = run;
        run += counts[c];
    }
    out[startWord + cells] = run;
    std::vector<std::uint32_t> fill(out.begin() + startWord, out.begin() + startWord + static_cast<std::ptrdiff_t>(cells));
    for (const auto& [cell, k] : entries) out[indexWord + fill[cell]++] = k;
    for (std::size_t k = 0; k < live.size(); ++k) {
        float seg[8];
        std::copy(a + live[k] * 4, a + live[k] * 4 + 4, seg);
        std::copy(b + live[k] * 4, b + live[k] * 4 + 4, seg + 4);
        std::memcpy(&out[segmentWord + k * 8], seg, sizeof(seg));
    }
    return out;
}

}  // namespace eps
