// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// InteriorModulos.h - Lo que choca y los sitios con nombre de cada modulo del interior de las naves.
//
// Los datos salen del mismo guion de Blender que dibuja los modulos (assets/modelos/interior/
// construir_interior.py), que escribe InteriorModulos.cpp al exportar: lo que se ve y lo que choca
// tienen una sola fuente. Cada faccion tendra su estilo, con sus modulos; de momento, «humano».
//
// Ejes de la cubierta: x (babor -x), y hacia arriba, z hacia popa; metros, con el modulo empezando en
// z = 0 y 4 m de alto de referencia (MakeShipDeck estira lo que pasa de 3 m hasta el techo de cada clase).
#pragma once

#include <span>
#include <string_view>

namespace game {

struct ModuleSolid {
    float x0, y0, z0, x1, y1, z1;  // una caja alineada con los ejes
};

// Un sitio con nombre. «puesto_<asiento>_<Nombre>»: donde se pulsa E (en el suelo). «silla»: el asiento
// del capitan. «aparecer» y «esclusa». «camara_<k>» y «holograma_<i>»: el centro de una pantalla viva,
// con su giro (como DeckScreen::yaw) y su ancho y alto.
struct ModuleMark {
    const char* name;
    float x, y, z, yaw, width, height;
};

struct ModuleLayout {
    const char* style;
    const char* kind;
    std::span<const ModuleSolid> solids;
    std::span<const ModuleMark> marks;
};

// nullptr si ese estilo no tiene ese modulo.
const ModuleLayout* FindModuleLayout(std::string_view style, std::string_view kind);

}  // namespace game
