// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// GroundHeight.cpp - Altura del suelo a partir de la pendiente de la baldosa (ver GroundHeight.h).
#include "epsilon/GroundHeight.h"

#include <algorithm>
#include <cmath>

namespace eps {

namespace {

void Normalize(float v[3]) {
    const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 0.0f) {
        v[0] /= l;
        v[1] /= l;
        v[2] /= l;
    }
}

float Dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

void Cross(const float a[3], const float b[3], float out[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

}  // namespace

void SphereTangents(const float n[3], float t1[3], float t2[3]) {
    const float up[3] = {0.0f, 1.0f, 0.0f}, side[3] = {1.0f, 0.0f, 0.0f};
    Cross(n, std::abs(n[1]) < 0.9f ? up : side, t1);
    Normalize(t1);
    Cross(n, t1, t2);
}

std::vector<float> IntegrateGradient(const std::vector<float>& gx, const std::vector<float>& gy, int n, float step, int iterations) {
    std::vector<float> h(static_cast<std::size_t>(n) * n, 0.0f);
    if (n <= 0) return h;
    const auto at = [n](int x, int y) { return static_cast<std::size_t>(y) * n + x; };
    // Diferencia que pide cada arista: la media del gradiente en sus dos puntos (calculadas una vez).
    std::vector<float> ex(static_cast<std::size_t>(n) * n, 0.0f), ey(static_cast<std::size_t>(n) * n, 0.0f);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            if (x + 1 < n) ex[at(x, y)] = 0.5f * step * (gx[at(x, y)] + gx[at(x + 1, y)]);   // h(x+1) - h(x)
            if (y + 1 < n) ey[at(x, y)] = 0.5f * step * (gy[at(x, y)] + gy[at(x, y + 1)]);   // h(y+1) - h(y)
        }
    const auto dx = [&](int x, int y) { return ex[at(x, y)]; };
    const auto dy = [&](int x, int y) { return ey[at(x, y)]; };
    // Arranque: la primera columna por y, y cada fila por x desde ella. Ya es buena; el resto reparte el error.
    for (int y = 1; y < n; ++y) h[at(0, y)] = h[at(0, y - 1)] + dy(0, y - 1);
    for (int y = 0; y < n; ++y)
        for (int x = 1; x < n; ++x) h[at(x, y)] = h[at(x - 1, y)] + dx(x - 1, y);
    // Minimos cuadrados sobre las aristas: cada punto pasa a la media de lo que le piden sus vecinos.
    const float omega = 1.9f;
    for (int it = 0; it < iterations; ++it) {
        // Por dentro, sin mirar bordes: es casi todo el trabajo.
        for (int y = 1; y + 1 < n; ++y) {
            float* row = h.data() + at(0, y);
            const float* up = row - n;
            const float* down = row + n;
            const float* exr = ex.data() + at(0, y);
            const float* eyr = ey.data() + at(0, y);
            const float* eyu = eyr - n;
            for (int x = 1; x + 1 < n; ++x) {
                const float sum = row[x - 1] + exr[x - 1] + row[x + 1] - exr[x] + up[x] + eyu[x] + down[x] - eyr[x];
                row[x] += omega * (sum * 0.25f - row[x]);
            }
        }
        for (int y = 0; y < n; ++y) {
            for (int x = 0; x < n; ++x) {
                if (y > 0 && y + 1 < n && x > 0 && x + 1 < n) continue;   // ya hecho
                float sum = 0.0f;
                int count = 0;
                if (x > 0) { sum += h[at(x - 1, y)] + dx(x - 1, y); ++count; }
                if (x + 1 < n) { sum += h[at(x + 1, y)] - dx(x, y); ++count; }
                if (y > 0) { sum += h[at(x, y - 1)] + dy(x, y - 1); ++count; }
                if (y + 1 < n) { sum += h[at(x, y + 1)] - dy(x, y); ++count; }
                if (count == 0) continue;
                float& v = h[at(x, y)];
                v += omega * (sum / static_cast<float>(count) - v);
            }
        }
    }
    double mean = 0.0;
    for (float v : h) mean += v;
    mean /= static_cast<double>(h.size());
    for (float& v : h) v -= static_cast<float>(mean);
    return h;
}

bool GroundGrid::Sample(const float dir[3], float& out) const {
    if (size < 2 || height.size() != static_cast<std::size_t>(size) * size) return false;
    const float cz = Dot(dir, center);
    if (cz <= 0.0f) return false;
    const float x = Dot(dir, axisX) / cz, y = Dot(dir, axisY) / cz;
    // Los valores son de los centros de los texeles: u = (i + 0,5) / size.
    const float fx = (x / halfWidth * 0.5f + 0.5f) * size - 0.5f;
    const float fy = (y / halfWidth * 0.5f + 0.5f) * size - 0.5f;
    if (fx < 0.0f || fy < 0.0f || fx > size - 1.0f || fy > size - 1.0f) return false;
    const int ix = std::min(static_cast<int>(fx), size - 2), iy = std::min(static_cast<int>(fy), size - 2);
    const float ax = fx - ix, ay = fy - iy;
    const auto h = [&](int i, int j) { return height[static_cast<std::size_t>(j) * size + i]; };
    out = (h(ix, iy) * (1 - ax) + h(ix + 1, iy) * ax) * (1 - ay) + (h(ix, iy + 1) * (1 - ax) + h(ix + 1, iy + 1) * ax) * ay;
    return true;
}

bool AlignGroundGrid(GroundGrid& grid, const GroundGrid& previous) {
    if (grid.size < 2 || previous.size < 2) return false;
    double sum = 0.0;
    int count = 0;
    const int step = std::max(grid.size / 32, 1);
    for (int j = 0; j < grid.size; j += step) {
        for (int i = 0; i < grid.size; i += step) {
            const float x = ((i + 0.5f) / grid.size * 2.0f - 1.0f) * grid.halfWidth;
            const float y = ((j + 0.5f) / grid.size * 2.0f - 1.0f) * grid.halfWidth;
            float d[3];
            for (int k = 0; k < 3; ++k) d[k] = grid.center[k] + grid.axisX[k] * x + grid.axisY[k] * y;
            float old = 0.0f;
            if (!previous.Sample(d, old)) continue;
            sum += old - grid.height[static_cast<std::size_t>(j) * grid.size + i];
            ++count;
        }
    }
    if (count == 0) return false;
    const float offset = static_cast<float>(sum / count);
    for (float& v : grid.height) v += offset;
    return true;
}

void BuildGroundGrid(GroundGrid& grid, const float* slope, int size, int iterations) {
    grid.size = size;
    if (size <= 0 || !slope) {
        grid.size = 0;
        grid.height.clear();
        return;
    }
    const std::size_t count = static_cast<std::size_t>(size) * size;
    std::vector<float> gx(count), gy(count);
    const float step = 2.0f * grid.halfWidth / static_cast<float>(size);
    for (int j = 0; j < size; ++j) {
        for (int i = 0; i < size; ++i) {
            const float x = ((i + 0.5f) / size * 2.0f - 1.0f) * grid.halfWidth;
            const float y = ((j + 0.5f) / size * 2.0f - 1.0f) * grid.halfWidth;
            float n[3];
            for (int k = 0; k < 3; ++k) n[k] = grid.center[k] + grid.axisX[k] * x + grid.axisY[k] * y;
            Normalize(n);
            const float cz = Dot(n, grid.center);
            float t1[3], t2[3];
            SphereTangents(n, t1, t2);
            const std::size_t at = static_cast<std::size_t>(j) * size + i;
            float s[3];
            for (int k = 0; k < 3; ++k) s[k] = t1[k] * slope[2 * at] + t2[k] * slope[2 * at + 1];
            // dh/dx = pendiente . dn/dx, con dn/dx = (eje - n (n . eje)) * cz; s ya es tangente.
            gx[at] = Dot(s, grid.axisX) * cz;
            gy[at] = Dot(s, grid.axisY) * cz;
        }
    }
    grid.height = IntegrateGradient(gx, gy, size, step, iterations);
}

}  // namespace eps
