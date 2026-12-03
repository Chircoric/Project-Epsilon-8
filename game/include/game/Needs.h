// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// Needs.h - El estado del avatar (nutricion y descanso) y los viveres de las naves
// (docs/diseno-mantenimiento-avatar.md, apartados 4 y 7). Las cifras estan en Balance.h.
#pragma once

#include <array>
#include <cstdint>

#include "game/Balance.h"

namespace game {

// Nutricion junta comida y agua; se llena comiendo en el comedor, y el descanso durmiendo en un camarote.
enum class Need : int { Nutrition, Rest, Count };
inline constexpr int kNeedCount = static_cast<int>(Need::Count);

struct Needs {
    std::array<double, kNeedCount> value{100.0, 100.0};  // cada barra, de 0 a 100
    std::array<double, kNeedCount> empty{};              // s jugados que lleva a cero
    double Get(Need need) const { return value[static_cast<std::size_t>(need)]; }
    double EmptyFor(Need need) const { return empty[static_cast<std::size_t>(need)]; }
    void Set(Need need, double points);  // lo recorta a sus limites; por encima de cero se olvida el tiempo en vacio
    void Fill(Need need) { Set(need, 100.0); }
    bool operator==(const Needs&) const = default;
};

// Deja pasar esos segundos jugados: las barras bajan y, ya a cero, se cuenta cuanto llevan.
void Pass(Needs& needs, double seconds, const NeedRules& rules);

// Como va una barra, para avisar. Low: ha perdido el optimo; Poor: descuidado; Bad: se insiste;
// Critical: lleva NeedRules::criticalAfter a cero.
enum class NeedLevel : std::uint8_t { Fine, Low, Poor, Bad, Empty, Critical };
NeedLevel LevelOf(const Needs& needs, Need need, const NeedRules& rules);

enum class Condition : int { Optimal, Normal, Neglected, Critical, Count };
Condition ConditionOf(const Needs& needs, const NeedRules& rules);
// Lo que ese estado suma a cada estadistica de la nave (0,05 = +5 %). El modo de juego solo cambia lo
// negativo: en pacifico no penaliza.
double ConditionBonus(Condition condition, GameModeId mode, const NeedRules& rules);

const char* Name(Need need);            // "Nutrición", "Descanso"
const char* Name(Condition condition);  // "Óptimo"...

// Lo que un avatar esta haciendo para llenar una barra.
enum class Activity : std::uint8_t { None, Eating, Sleeping, Count };
double Duration(Activity activity, const NeedRules& rules);  // s

// Viveres, en kt.
double SupplyReserve(const SupplyRules& rules);                                   // los de una nave nueva
double SupplyUse(const SupplyRules& rules, int people, double shipHours);         // lo que gasta esa gente en ese tiempo
double SupplyMonths(const SupplyRules& rules, int people, double supplies);       // para cuantos meses dan

}  // namespace game
