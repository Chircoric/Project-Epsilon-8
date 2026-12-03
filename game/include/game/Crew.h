// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// Crew.h - La ficha de quien lleva una nave: cuatro estadisticas, las mismas para el avatar de cada
// jugador y para el sub capitan NPC de cada nave, y lo que cada uno le suma a la nave
// (docs/diseno-mantenimiento-avatar.md, apartado 3). Las cifras estan en Balance.h.
#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace game {

// Audacia sube el dano; Tenacidad, la resistencia del casco; Firmeza, la recarga de los escudos; y
// Adaptabilidad, el manejo (docs/multijugador.md, regla 21).
enum class CrewStat : int { Audacity, Tenacity, Firmness, Adaptability, Count };
inline constexpr int kCrewStatCount = static_cast<int>(CrewStat::Count);

struct CrewSheet {
    std::array<double, kCrewStatCount> value{};  // cada una de 0 a 100
    double Get(CrewStat stat) const { return value[static_cast<std::size_t>(stat)]; }
    void Set(CrewStat stat, double points);  // lo recorta a sus limites; lo que no es un numero queda en 0
    double Mean() const;
    bool operator==(const CrewSheet&) const = default;
};

// Lo que recibe la nave: una parte por estadistica (0,15 = +15 %).
using CrewBonus = std::array<double, kCrewStatCount>;

// Por cuanto se multiplica lo que mejora esa estadistica: 1 sin mejora.
inline double Factor(const CrewBonus& bonus, CrewStat stat) { return 1.0 + bonus[static_cast<std::size_t>(stat)]; }

CrewBonus AvatarBonus(const CrewSheet& sheet);      // el avatar de un jugador: de 0 a +15 % con su entrenamiento
CrewBonus SubcaptainBonus(const CrewSheet& sheet);  // un sub capitan NPC: del +1 al +10 %

enum class CrewRank : int { Recruit, Veteran, Elite, Legend };
CrewRank RankOf(const CrewSheet& sheet);  // por la media de las cuatro

const char* Name(CrewStat stat);    // "Audacia"...
const char* Effect(CrewStat stat);  // "daño"...
const char* Name(CrewRank rank);    // "Recluta"...

struct Subcaptain {
    std::string name;
    CrewSheet sheet;
};

// El sub capitan que sale de esa semilla: cada estadistica, de una campana de Gauss. La misma semilla
// da siempre el mismo.
Subcaptain MakeSubcaptain(std::uint32_t seed);

// Quien lleva el mando de una nave. Owner: su dueno, si va a bordo (si no, el sub capitan).
enum class CommandHolder : std::uint8_t { Owner, Subcaptain, Player, Count };

}  // namespace game
