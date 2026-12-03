// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#pragma once

// La Nebulosa Naranja del menu, vista de lejos como por un telescopio: las nubes que la forman.
// El holograma del menu se adapta a ella por pixel en la GPU (post.hlsl, PSHologram).

#include <array>

#include "epsilon/RenderTypes.h"

namespace game {

// Una nube en la pantalla: u de -1 a 1 a lo ancho, v a lo alto (-v arriba), depth la aleja y r es
// su radio en proporcion a la distancia. plasma enciende el borde caliente en el shader.
struct MenuLobe {
    float u, v, depth, r, density;
    eps::Color inner, outer;
    bool plasma;
};

inline const std::array<MenuLobe, 8>& MenuNebulaLobes() {
    static const eps::Color fire{1.6f, 0.66f, 0.17f, 1.0f}, ember{1.10f, 0.32f, 0.10f, 1.0f}, blood{0.66f, 0.13f, 0.10f, 1.0f};
    static const eps::Color wine{0.42f, 0.10f, 0.16f, 1.0f}, plum{0.30f, 0.10f, 0.28f, 1.0f}, dusk{0.14f, 0.05f, 0.14f, 1.0f};
    static const eps::Color violet{0.36f, 0.16f, 0.42f, 1.0f}, ash{0.30f, 0.27f, 0.30f, 1.0f}, smoke{0.13f, 0.12f, 0.14f, 1.0f};
    // De atras hacia adelante: un velo que tine el cielo, nubes moradas y grises arriba y abajo, y
    // la banda diagonal en tres tramos (rojo arriba a la izquierda, incandescente en el centro,
    // brasa abajo), con su borde de plasma.
    static const std::array<MenuLobe, 8> lobes = {{
        {0.15f, -0.20f, 1.2f, 1.30f, 0.60f, plum, dusk, false},
        {0.70f, -0.95f, 0.8f, 0.62f, 0.55f, ash, smoke, false},
        {-0.20f, -1.05f, 0.7f, 0.55f, 0.60f, violet, plum, false},
        {-0.65f, 0.85f, 0.7f, 0.60f, 0.55f, violet, dusk, false},
        {0.10f, 0.95f, 0.6f, 0.55f, 0.50f, ash, smoke, false},
        {-0.45f, -0.66f, 0.3f, 0.62f, 0.62f, blood, wine, true},
        {0.58f, 0.36f, 0.2f, 0.60f, 0.68f, ember, wine, true},
        {0.08f, -0.22f, 0.0f, 0.55f, 0.85f, fire, blood, true},
    }};
    return lobes;
}

}  // namespace game
