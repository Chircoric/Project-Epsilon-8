// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#include "game/Crew.h"

#include <algorithm>
#include <cmath>
#include <random>

#include "game/Balance.h"

namespace game {

void CrewSheet::Set(CrewStat stat, double points) {
    value[static_cast<std::size_t>(stat)] = std::isfinite(points) ? std::clamp(points, kCrewStatMin, kCrewStatMax) : kCrewStatMin;
}

double CrewSheet::Mean() const {
    double sum = 0.0;
    for (const double v : value) sum += v;
    return sum / kCrewStatCount;
}

CrewBonus AvatarBonus(const CrewSheet& sheet) {
    CrewBonus bonus{};
    for (std::size_t i = 0; i < bonus.size(); ++i) bonus[i] = kAvatarTrainingGain * sheet.value[i] / kCrewStatMax;
    return bonus;
}

CrewBonus SubcaptainBonus(const CrewSheet& sheet) {
    CrewBonus bonus{};
    for (std::size_t i = 0; i < bonus.size(); ++i) bonus[i] = kSubcaptainBase + kSubcaptainGain * sheet.value[i] / kCrewStatMax;
    return bonus;
}

CrewRank RankOf(const CrewSheet& sheet) {
    const double mean = sheet.Mean();
    if (mean > kRankLegend) return CrewRank::Legend;
    if (mean >= kRankElite) return CrewRank::Elite;
    if (mean >= kRankVeteran) return CrewRank::Veteran;
    return CrewRank::Recruit;
}

const char* Name(CrewStat stat) {
    static const char* const names[] = {"Audacia", "Tenacidad", "Firmeza", "Adaptabilidad"};
    return names[static_cast<int>(stat)];
}

const char* Effect(CrewStat stat) {
    static const char* const effects[] = {"daño", "resistencia", "escudos", "manejo"};
    return effects[static_cast<int>(stat)];
}

const char* Name(CrewRank rank) {
    static const char* const names[] = {"Recluta", "Veterano", "Élite", "Leyenda"};
    return names[static_cast<int>(rank)];
}

Subcaptain MakeSubcaptain(std::uint32_t seed) {
    static const char* const names[] = {"Vega",    "Salas",   "Ibarra", "Quintana", "Rojas",  "Duarte",  "Ferrer", "Lagos",
                                        "Montes",  "Navarro", "Ocampo", "Prieto",   "Serrano", "Toledo", "Urrutia", "Zamora"};
    // Las distribuciones de la biblioteca cambian de un compilador a otro; mt19937, no.
    std::mt19937 rng(seed);
    const auto uniform = [&] { return (static_cast<double>(rng()) + 0.5) / 4294967296.0; };
    Subcaptain out;
    out.name = names[rng() % (sizeof(names) / sizeof(names[0]))];
    for (int i = 0; i < kCrewStatCount; ++i) {
        const double radius = std::sqrt(-2.0 * std::log(uniform()));
        const double angle = 6.283185307179586 * uniform();
        out.sheet.Set(static_cast<CrewStat>(i), std::round(kCrewStatMean + kCrewStatSigma * radius * std::cos(angle)));
    }
    return out;
}

}  // namespace game
