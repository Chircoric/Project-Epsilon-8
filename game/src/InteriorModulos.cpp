// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// InteriorModulos.cpp - GENERADO por assets/modelos/interior/construir_interior.py: no se edita a mano.
// Las cajas de choque y los sitios con nombre de cada modulo del interior (estilo humano).
#include "game/InteriorModulos.h"

#include <array>

namespace game {

namespace {

const std::array<ModuleSolid, 4> k_almacen_solids{{
    {10.0f, 0.0f, 0.0f, 10.4f, 4.0f, 12.0f},
    {9.0f, 0.0f, 1.5f, 10.0f, 2.4f, 10.5f},
    {4.9f, 0.0f, 2.9f, 6.1f, 2.4f, 4.1f},
    {4.9f, 0.0f, 7.9f, 6.1f, 1.2f, 9.1f},
}};
const std::array<ModuleMark, 0> k_almacen_marks{{
}};

const std::array<ModuleSolid, 4> k_camarote_solids{{
    {7.8f, 0.0f, 7.3f, 9.8f, 0.6f, 9.7f},
    {8.9f, 0.0f, 2.8f, 9.9f, 2.6f, 4.2f},
    {10.0f, 0.0f, 0.0f, 10.4f, 4.0f, 12.0f},
    {9.7f, 1.18f, 8.38f, 10.0f, 2.42f, 9.62f},
}};
const std::array<ModuleMark, 0> k_camarote_marks{{
}};

const std::array<ModuleSolid, 8> k_comedor_solids{{
    {10.0f, 0.0f, 0.0f, 10.4f, 4.0f, 12.0f},
    {9.7f, 1.18f, 4.38f, 10.0f, 2.42f, 5.62f},
    {9.7f, 1.18f, 6.38f, 10.0f, 2.42f, 7.62f},
    {5.3f, 0.0f, 3.5f, 6.7f, 0.75f, 8.5f},
    {4.725f, 0.0f, 3.5f, 5.175f, 0.46f, 8.5f},
    {6.825f, 0.0f, 3.5f, 7.275f, 0.46f, 8.5f},
    {9.2f, 0.0f, 2.0f, 10.0f, 1.06f, 10.0f},
    {2.6f, 0.0f, 0.6f, 3.4f, 1.9f, 1.4f},
}};
const std::array<ModuleMark, 0> k_comedor_marks{{
}};

const std::array<ModuleSolid, 6> k_enfermeria_solids{{
    {10.0f, 0.0f, 0.0f, 10.4f, 4.0f, 12.0f},
    {9.7f, 1.18f, 0.38f, 10.0f, 2.42f, 1.62f},
    {9.7f, 1.18f, 10.38f, 10.0f, 2.42f, 11.62f},
    {7.6f, 0.0f, 2.5f, 9.8f, 0.8f, 3.5f},
    {7.6f, 0.0f, 8.5f, 9.8f, 0.8f, 9.5f},
    {9.2f, 0.0f, 4.9f, 10.0f, 2.2f, 7.1f},
}};
const std::array<ModuleMark, 0> k_enfermeria_marks{{
}};

const std::array<ModuleSolid, 7> k_esclusa_solids{{
    {-10.4f, -0.4f, 0.0f, 10.4f, 0.0f, 12.0f},
    {-10.4f, 4.0f, 0.0f, 10.4f, 4.4f, 12.0f},
    {-10.4f, 0.0f, 0.0f, -10.0f, 4.0f, 12.0f},
    {-2.2f, 0.0f, 0.0f, -1.8f, 4.0f, 4.9f},
    {-2.2f, 0.0f, 7.1f, -1.8f, 4.0f, 12.0f},
    {1.8f, 0.0f, 0.0f, 2.2f, 4.0f, 4.9f},
    {1.8f, 0.0f, 7.1f, 2.2f, 4.0f, 12.0f},
}};
const std::array<ModuleMark, 7> k_esclusa_marks{{
    {"explosion_cortocircuito_0", -1.645f, 1.3f, 10.7f, 1.571f, 0.0f, 0.0f},
    {"explosion_fuego_1", -1.745f, 2.3f, 3.0f, 1.571f, 0.0f, 0.0f},
    {"explosion_cortocircuito_2", 1.645f, 1.3f, 1.3f, -1.571f, 0.0f, 0.0f},
    {"explosion_fuego_3", 1.745f, 2.3f, 9.0f, -1.571f, 0.0f, 0.0f},
    {"explosion_vapor_4", -0.38f, 3.6f, 2.5f, 0.0f, 0.0f, 0.0f},
    {"explosion_vapor_5", 0.38f, 3.6f, 9.5f, 0.0f, 0.0f, 0.0f},
    {"esclusa", -9.4f, 0.0f, 6.0f, 0.0f, 0.0f, 0.0f},
}};

const std::array<ModuleSolid, 22> k_ingenieria_solids{{
    {-10.4f, -0.4f, 0.0f, 10.4f, 0.0f, 16.0f},
    {-10.4f, 4.0f, 0.0f, 10.4f, 4.4f, 16.0f},
    {-10.4f, 0.0f, 0.0f, -10.0f, 4.0f, 16.0f},
    {-10.0f, 1.18f, 0.38f, -9.7f, 2.42f, 1.62f},
    {-10.0f, 1.18f, 14.38f, -9.7f, 2.42f, 15.62f},
    {10.0f, 0.0f, 0.0f, 10.4f, 4.0f, 16.0f},
    {9.7f, 1.18f, 0.38f, 10.0f, 2.42f, 1.62f},
    {9.7f, 1.18f, 14.38f, 10.0f, 2.42f, 15.62f},
    {-10.0f, 0.0f, 16.0f, 10.0f, 4.0f, 16.4f},
    {-10.0f, 0.0f, -0.2f, -1.1f, 4.0f, 0.2f},
    {1.1f, 0.0f, -0.2f, 10.0f, 4.0f, 0.2f},
    {-1.3f, 0.0f, 7.5f, 1.3f, 4.0f, 10.1f},
    {-2.2f, 0.0f, 6.6f, 2.2f, 1.0f, 11.0f},
    {-2.2f, 3.0f, 6.6f, 2.2f, 4.0f, 11.0f},
    {-9.8f, 0.0f, 5.8f, -8.2f, 4.0f, 11.8f},
    {8.2f, 0.0f, 5.8f, 9.8f, 4.0f, 11.8f},
    {-6.2f, 0.0f, 3.2f, -3.8f, 0.9f, 4.8f},
    {-6.4f, 0.0f, 14.0f, -4.4f, 1.9f, 14.8f},
    {4.95f, 0.0f, 14.225f, 6.05f, 2.0f, 14.975f},
    {-10.0f, 0.0f, 2.6f, -9.0f, 2.4f, 5.0f},
    {9.0f, 0.0f, 2.6f, 10.0f, 2.4f, 5.0f},
    {4.2f, 0.0f, 4.15f, 5.8f, 1.25f, 5.05f},
}};
const std::array<ModuleMark, 6> k_ingenieria_marks{{
    {"puesto_2_Ingeniería", 5.0f, 0.0f, 3.2f, 0.0f, 0.0f, 0.0f},
    {"explosion_fuego_0", 0.0f, 1.6f, 7.35f, 3.142f, 0.0f, 0.0f},
    {"explosion_vapor_1", -9.38f, 2.75f, 6.0f, 1.571f, 0.0f, 0.0f},
    {"explosion_vapor_2", -9.38f, 2.75f, 12.0f, 1.571f, 0.0f, 0.0f},
    {"explosion_vapor_3", 9.38f, 2.75f, 6.0f, -1.571f, 0.0f, 0.0f},
    {"explosion_vapor_4", 9.38f, 2.75f, 12.0f, -1.571f, 0.0f, 0.0f},
}};

const std::array<ModuleSolid, 37> k_puente_solids{{
    {-10.0f, -1.6f, -18.0f, 10.0f, -1.2f, -12.0f},
    {-10.0f, -1.6f, -12.0f, 10.0f, -0.6f, -7.0f},
    {-10.4f, -0.4f, -7.0f, 10.4f, 0.0f, 0.0f},
    {-10.0f, -1.6f, -18.4f, 10.0f, 4.0f, -18.0f},
    {-10.4f, 4.0f, -18.0f, 10.4f, 4.4f, 0.0f},
    {-1.5f, -1.6f, -12.45f, 1.5f, -0.9f, -12.0f},
    {-1.5f, -1.6f, -7.45f, 1.5f, -0.3f, -7.0f},
    {-9.5f, -1.6f, -12.45f, -7.5f, -0.9f, -12.0f},
    {-9.5f, -1.6f, -7.45f, -7.5f, -0.3f, -7.0f},
    {7.5f, -1.6f, -12.45f, 9.5f, -0.9f, -12.0f},
    {7.5f, -1.6f, -7.45f, 9.5f, -0.3f, -7.0f},
    {-10.4f, -1.6f, -18.0f, -10.0f, 4.0f, 0.0f},
    {10.0f, -1.6f, -18.0f, 10.4f, 4.0f, 0.0f},
    {-10.0f, 0.0f, -0.2f, -1.1f, 4.0f, 0.2f},
    {1.1f, 0.0f, -0.2f, 10.0f, 4.0f, 0.2f},
    {-4.2f, -1.2f, -17.05f, -1.8f, 0.05f, -16.15f},
    {1.8f, -1.2f, -17.05f, 4.2f, 0.05f, -16.15f},
    {-7.3f, -0.6f, -11.05f, -5.7f, 0.65f, -10.15f},
    {5.7f, -0.6f, -11.05f, 7.3f, 0.65f, -10.15f},
    {-1.6f, 0.0f, -6.6f, 1.6f, 0.3f, -3.4f},
    {-0.45f, 0.3f, -5.45f, 0.45f, 1.3f, -4.55f},
    {-5.05f, 0.0f, -4.5f, -4.95f, 4.0f, -3.3f},
    {-5.05f, 0.0f, -1.3f, -4.95f, 4.0f, 0.0f},
    {-10.0f, 0.0f, -4.55f, -5.0f, 4.0f, -4.45f},
    {-9.2f, 0.0f, -1.45f, -7.2f, 0.78f, -0.55f},
    {-9.9f, 0.0f, -4.0f, -9.3f, 2.0f, -2.4f},
    {4.95f, 0.0f, -4.5f, 5.05f, 4.0f, -3.3f},
    {4.95f, 0.0f, -1.3f, 5.05f, 4.0f, 0.0f},
    {5.0f, 0.0f, -4.55f, 10.0f, 4.0f, -4.45f},
    {7.2f, 0.0f, -1.45f, 9.2f, 0.78f, -0.55f},
    {9.3f, 0.0f, -4.0f, 9.9f, 2.0f, -2.4f},
    {-7.45f, -0.6f, -11.97f, -1.55f, 0.5f, -11.87f},
    {1.55f, -0.6f, -11.97f, 7.45f, 0.5f, -11.87f},
    {-7.45f, 0.0f, -6.97f, -1.55f, 1.1f, -6.87f},
    {1.55f, 0.0f, -6.97f, 7.45f, 1.1f, -6.87f},
    {-10.0f, 0.0f, -6.9f, -9.3f, 1.2f, -4.7f},
    {9.3f, 0.0f, -6.9f, 10.0f, 1.2f, -4.7f},
}};
const std::array<ModuleMark, 24> k_puente_marks{{
    {"puesto_1_Armas y escudos", -6.5f, -0.6f, -9.0f, 0.0f, 0.0f, 0.0f},
    {"silla", 0.0f, 0.3f, -5.0f, 0.0f, 0.0f, 0.0f},
    {"puesto_0_Pilotaje", 0.0f, 0.0f, -2.7f, 0.0f, 0.0f, 0.0f},
    {"aparecer", 0.0f, 0.01f, -2.0f, 0.0f, 0.0f, 0.0f},
    {"holograma_0", -1.363f, 1.25f, -5.496f, 1.222f, 0.62f, 0.68f},
    {"holograma_1", -0.932f, 1.05f, -6.111f, 0.698f, 0.62f, 0.36f},
    {"holograma_2", 0.0f, 0.9f, -6.45f, 0.0f, 1.1f, 0.36f},
    {"holograma_3", 0.932f, 1.15f, -6.111f, -0.698f, 0.62f, 0.62f},
    {"holograma_4", 1.363f, 1.25f, -5.496f, -1.222f, 0.62f, 0.31f},
    {"camara_0", -1.45f, 3.3f, -12.85f, 0.183f, 1.25f, 0.7f},
    {"camara_1", 0.0f, 3.3f, -12.85f, 0.0f, 1.25f, 0.7f},
    {"camara_2", 1.45f, 3.3f, -12.85f, -0.183f, 1.25f, 0.7f},
    {"explosion_chispa_0", -3.0f, 0.85f, -16.98f, 0.0f, 0.0f, 0.0f},
    {"explosion_chispa_1", 3.0f, 0.85f, -16.98f, 0.0f, 0.0f, 0.0f},
    {"explosion_chispa_2", -6.5f, 1.45f, -10.98f, 0.0f, 0.0f, 0.0f},
    {"explosion_chispa_3", 6.5f, 1.45f, -10.98f, 0.0f, 0.0f, 0.0f},
    {"explosion_cortocircuito_4", -9.7f, 1.6f, -5.8f, 1.571f, 0.0f, 0.0f},
    {"explosion_fuego_5", -5.0f, 3.9f, -12.0f, 0.0f, 0.0f, 0.0f},
    {"explosion_vapor_6", -8.5f, 3.7f, -8.85f, 0.0f, 0.0f, 0.0f},
    {"explosion_chispa_7", -2.45f, 3.65f, -9.0f, 0.0f, 0.0f, 0.0f},
    {"explosion_cortocircuito_8", 9.7f, 1.6f, -5.8f, -1.571f, 0.0f, 0.0f},
    {"explosion_fuego_9", 5.0f, 3.9f, -12.0f, 0.0f, 0.0f, 0.0f},
    {"explosion_vapor_10", 8.5f, 3.7f, -8.85f, 0.0f, 0.0f, 0.0f},
    {"explosion_chispa_11", 2.45f, 3.65f, -9.0f, 0.0f, 0.0f, 0.0f},
}};

const std::array<ModuleSolid, 8> k_tramo_solids{{
    {-10.4f, -0.4f, 0.0f, 10.4f, 0.0f, 12.0f},
    {-10.4f, 4.0f, 0.0f, 10.4f, 4.4f, 12.0f},
    {-2.2f, 0.0f, 0.0f, -1.8f, 4.0f, 4.9f},
    {-2.2f, 0.0f, 7.1f, -1.8f, 4.0f, 12.0f},
    {-10.0f, 0.0f, -0.2f, -2.0f, 4.0f, 0.2f},
    {1.8f, 0.0f, 0.0f, 2.2f, 4.0f, 4.9f},
    {1.8f, 0.0f, 7.1f, 2.2f, 4.0f, 12.0f},
    {2.0f, 0.0f, -0.2f, 10.0f, 4.0f, 0.2f},
}};
const std::array<ModuleMark, 6> k_tramo_marks{{
    {"explosion_cortocircuito_0", -1.645f, 1.3f, 10.7f, 1.571f, 0.0f, 0.0f},
    {"explosion_fuego_1", -1.745f, 2.3f, 3.0f, 1.571f, 0.0f, 0.0f},
    {"explosion_cortocircuito_2", 1.645f, 1.3f, 1.3f, -1.571f, 0.0f, 0.0f},
    {"explosion_fuego_3", 1.745f, 2.3f, 9.0f, -1.571f, 0.0f, 0.0f},
    {"explosion_vapor_4", -0.38f, 3.6f, 2.5f, 0.0f, 0.0f, 0.0f},
    {"explosion_vapor_5", 0.38f, 3.6f, 9.5f, 0.0f, 0.0f, 0.0f},
}};

const std::array<ModuleLayout, 8> kLayouts{{
    {"humano", "almacen", k_almacen_solids, k_almacen_marks},
    {"humano", "camarote", k_camarote_solids, k_camarote_marks},
    {"humano", "comedor", k_comedor_solids, k_comedor_marks},
    {"humano", "enfermeria", k_enfermeria_solids, k_enfermeria_marks},
    {"humano", "esclusa", k_esclusa_solids, k_esclusa_marks},
    {"humano", "ingenieria", k_ingenieria_solids, k_ingenieria_marks},
    {"humano", "puente", k_puente_solids, k_puente_marks},
    {"humano", "tramo", k_tramo_solids, k_tramo_marks},
}};

}  // namespace

const ModuleLayout* FindModuleLayout(std::string_view style, std::string_view kind) {
    for (const ModuleLayout& m : kLayouts)
        if (m.style == style && m.kind == kind) return &m;
    return nullptr;
}

}  // namespace game
