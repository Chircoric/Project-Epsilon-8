// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// RecorridoChoques.cpp - GENERADO por assets/modelos/pasillo/recorrido_residencial.py: no se edita a mano.
// Lo que choca del recorrido del casco (puerta de la sala en T, pasillo y vestibulo de elevadores) y donde se
// llama a cada elevador, en los ejes de la cubierta (m).
#include "game/Recorrido.h"

#include <array>

namespace game {

namespace {

constexpr std::array<BridgeSolidBox, 62> kSolids{{
    {-7.200, 5.000, -473.000, -5.500, 8.600, -472.800},  // rc_elevadores_elev_muro_fondo_0
    {-4.100, 5.000, -473.000, -2.300, 8.600, -472.800},  // rc_elevadores_elev_muro_fondo_1
    {-0.900, 5.000, -473.000, 0.900, 8.600, -472.800},  // rc_elevadores_elev_muro_fondo_2
    {2.300, 5.000, -473.000, 4.100, 8.600, -472.800},  // rc_elevadores_elev_muro_fondo_3
    {5.500, 5.000, -473.000, 7.200, 8.600, -472.800},  // rc_elevadores_elev_muro_fondo_4
    {-5.500, 7.400, -473.000, -4.100, 8.600, -472.800},  // rc_elevadores_elev_muro_fondo_dintel0
    {-2.300, 7.400, -473.000, -0.900, 8.600, -472.800},  // rc_elevadores_elev_muro_fondo_dintel1
    {0.900, 7.400, -473.000, 2.300, 8.600, -472.800},  // rc_elevadores_elev_muro_fondo_dintel2
    {4.100, 7.400, -473.000, 5.500, 8.600, -472.800},  // rc_elevadores_elev_muro_fondo_dintel3
    {-7.200, 5.000, -482.000, -7.000, 8.600, -473.000},  // rc_elevadores_elev_muro_babor_0
    {7.000, 5.000, -482.000, 7.200, 8.600, -473.000},  // rc_elevadores_elev_muro_estribor_0
    {-7.200, 4.880, -482.200, 7.200, 5.000, -472.800},  // rc_elevadores_elev_suelo
    {-7.200, 8.600, -482.200, 7.200, 8.720, -472.800},  // rc_elevadores_elev_techo
    {-7.200, 5.000, -482.200, -1.950, 8.600, -482.000},  // rc_elevadores_elev_boca_jamba_b
    {1.950, 5.000, -482.200, 7.200, 8.600, -482.000},  // rc_elevadores_elev_boca_jamba_e
    {-1.950, 8.450, -482.200, 1.950, 8.600, -482.000},  // rc_elevadores_elev_boca_dintel
    {-5.530, 5.000, -472.800, -4.796, 7.400, -472.755},  // rc_elevadores_elev_elevador_0_hoja_b
    {-4.804, 5.000, -472.800, -4.070, 7.400, -472.755},  // rc_elevadores_elev_elevador_0_hoja_e
    {-6.400, 4.800, -472.800, -5.800, 8.600, -470.350},  // rc_elevadores_elev_elevador_0_hueco_b
    {-3.800, 4.800, -472.800, -3.200, 8.600, -470.350},  // rc_elevadores_elev_elevador_0_hueco_e
    {-5.810, 4.860, -472.680, -5.750, 7.800, -470.780},  // rc_elevadores_elev_elevador_0_cabina_b
    {-3.850, 4.860, -472.680, -3.790, 7.800, -470.780},  // rc_elevadores_elev_elevador_0_cabina_e
    {-5.750, 4.860, -470.840, -3.850, 7.800, -470.780},  // rc_elevadores_elev_elevador_0_cabina_fondo
    {-5.750, 4.860, -472.680, -3.850, 5.000, -470.840},  // rc_elevadores_elev_elevador_0_cabina_suelo
    {-2.330, 5.000, -472.800, -1.596, 7.400, -472.755},  // rc_elevadores_elev_elevador_1_hoja_b
    {-1.604, 5.000, -472.800, -0.870, 7.400, -472.755},  // rc_elevadores_elev_elevador_1_hoja_e
    {-3.200, 4.800, -472.800, -2.600, 8.600, -470.350},  // rc_elevadores_elev_elevador_1_hueco_b
    {-0.600, 4.800, -472.800, 0.000, 8.600, -470.350},  // rc_elevadores_elev_elevador_1_hueco_e
    {-2.610, 4.860, -472.680, -2.550, 7.800, -470.780},  // rc_elevadores_elev_elevador_1_cabina_b
    {-0.650, 4.860, -472.680, -0.590, 7.800, -470.780},  // rc_elevadores_elev_elevador_1_cabina_e
    {-2.550, 4.860, -470.840, -0.650, 7.800, -470.780},  // rc_elevadores_elev_elevador_1_cabina_fondo
    {-2.550, 4.860, -472.680, -0.650, 5.000, -470.840},  // rc_elevadores_elev_elevador_1_cabina_suelo
    {0.870, 5.000, -472.800, 1.604, 7.400, -472.755},  // rc_elevadores_elev_elevador_2_hoja_b
    {1.596, 5.000, -472.800, 2.330, 7.400, -472.755},  // rc_elevadores_elev_elevador_2_hoja_e
    {0.000, 4.800, -472.800, 0.600, 8.600, -470.350},  // rc_elevadores_elev_elevador_2_hueco_b
    {2.600, 4.800, -472.800, 3.200, 8.600, -470.350},  // rc_elevadores_elev_elevador_2_hueco_e
    {0.590, 4.860, -472.680, 0.650, 7.800, -470.780},  // rc_elevadores_elev_elevador_2_cabina_b
    {2.550, 4.860, -472.680, 2.610, 7.800, -470.780},  // rc_elevadores_elev_elevador_2_cabina_e
    {0.650, 4.860, -470.840, 2.550, 7.800, -470.780},  // rc_elevadores_elev_elevador_2_cabina_fondo
    {0.650, 4.860, -472.680, 2.550, 5.000, -470.840},  // rc_elevadores_elev_elevador_2_cabina_suelo
    {4.070, 5.000, -472.800, 4.804, 7.400, -472.755},  // rc_elevadores_elev_elevador_3_hoja_b
    {4.796, 5.000, -472.800, 5.530, 7.400, -472.755},  // rc_elevadores_elev_elevador_3_hoja_e
    {3.200, 4.800, -472.800, 3.800, 8.600, -470.350},  // rc_elevadores_elev_elevador_3_hueco_b
    {5.800, 4.800, -472.800, 6.400, 8.600, -470.350},  // rc_elevadores_elev_elevador_3_hueco_e
    {3.790, 4.860, -472.680, 3.850, 7.800, -470.780},  // rc_elevadores_elev_elevador_3_cabina_b
    {5.750, 4.860, -472.680, 5.810, 7.800, -470.780},  // rc_elevadores_elev_elevador_3_cabina_e
    {3.850, 4.860, -470.840, 5.750, 7.800, -470.780},  // rc_elevadores_elev_elevador_3_cabina_fondo
    {3.850, 4.860, -472.680, 5.750, 5.000, -470.840},  // rc_elevadores_elev_elevador_3_cabina_suelo
    {-1.250, 5.000, -479.050, 1.250, 5.530, -476.550},  // rc_elevadores_elev_banco
    {-0.420, 5.000, -478.130, 0.420, 8.600, -477.470},  // rc_elevadores_elev_columna
    {-2.000, 4.600, -488.200, 2.000, 5.000, -486.200},  // rc_modulo_0_suelo
    {1.620, 5.000, -488.200, 2.450, 8.000, -486.200},  // rc_modulo_0_pared_estribor
    {-2.450, 5.000, -488.200, -1.620, 8.000, -486.200},  // rc_modulo_0_pared_babor
    {-2.000, 8.050, -488.200, 2.000, 8.800, -486.200},  // rc_modulo_0_techo
    {-2.000, 4.600, -486.200, 2.000, 5.000, -484.200},  // rc_modulo_1_suelo
    {1.620, 5.000, -486.200, 2.450, 8.000, -484.200},  // rc_modulo_1_pared_estribor
    {-2.450, 5.000, -486.200, -1.620, 8.000, -484.200},  // rc_modulo_1_pared_babor
    {-2.000, 8.050, -486.200, 2.000, 8.800, -484.200},  // rc_modulo_1_techo
    {-2.000, 4.600, -489.200, 2.000, 5.000, -488.200},  // rc_puerta_sala_suelo
    {-2.450, 5.000, -489.200, -1.100, 8.000, -488.200},  // rc_puerta_sala_jamba_b
    {1.100, 5.000, -489.200, 2.450, 8.000, -488.200},  // rc_puerta_sala_jamba_e
    {-2.000, 7.800, -489.200, 2.000, 8.800, -488.200},  // rc_puerta_sala_techo
}};

constexpr std::array<eps::Vec3d, 4> kCalls{{
    {-4.800, 5.000, -473.800},
    {-1.600, 5.000, -473.800},
    {1.600, 5.000, -473.800},
    {4.800, 5.000, -473.800},
}};

}  // namespace

std::span<const BridgeSolidBox> RouteSolids() { return kSolids; }

std::span<const eps::Vec3d> RouteElevatorCalls() { return kCalls; }

}  // namespace game
