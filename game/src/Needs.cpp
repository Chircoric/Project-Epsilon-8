// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#include "game/Needs.h"

#include <algorithm>
#include <cmath>

namespace game {

namespace {

// Margen para que el redondeo de sumar muchos pasos pequeños no retrase una marca.
constexpr double kSlack = 1.0e-6;

}  // namespace

void Needs::Set(Need need, double points) {
    const std::size_t i = static_cast<std::size_t>(need);
    value[i] = std::isfinite(points) ? std::clamp(points, 0.0, 100.0) : 0.0;
    if (value[i] > 0.0) empty[i] = 0.0;
}

void Pass(Needs& needs, double seconds, const NeedRules& rules) {
    if (!(seconds > 0.0)) return;
    for (std::size_t i = 0; i < needs.value.size(); ++i) {
        const double rate = 100.0 / rules.duration[i];  // puntos por segundo
        const double left = needs.value[i] / rate;      // s que le quedan
        if (seconds < left - kSlack) {
            needs.value[i] -= seconds * rate;
        } else {
            needs.value[i] = 0.0;
            needs.empty[i] += std::max(seconds - left, 0.0);
        }
    }
}

NeedLevel LevelOf(const Needs& needs, Need need, const NeedRules& rules) {
    const double v = needs.Get(need);
    if (v <= 0.0) return needs.EmptyFor(need) >= rules.criticalAfter - kSlack ? NeedLevel::Critical : NeedLevel::Empty;
    if (v <= rules.insistent) return NeedLevel::Bad;
    if (v < rules.neglected) return NeedLevel::Poor;
    return v <= rules.optimal ? NeedLevel::Low : NeedLevel::Fine;
}

Condition ConditionOf(const Needs& needs, const NeedRules& rules) {
    NeedLevel worst = NeedLevel::Fine;
    for (int i = 0; i < kNeedCount; ++i) worst = std::max(worst, LevelOf(needs, static_cast<Need>(i), rules));
    if (worst == NeedLevel::Critical) return Condition::Critical;
    if (worst >= NeedLevel::Poor) return Condition::Neglected;
    return worst == NeedLevel::Low ? Condition::Normal : Condition::Optimal;
}

double ConditionBonus(Condition condition, GameModeId mode, const NeedRules& rules) {
    const double bonus = rules.bonus[static_cast<std::size_t>(condition)];
    return bonus < 0.0 ? bonus * rules.penalty[static_cast<std::size_t>(mode)] : bonus;
}

const char* Name(Need need) { return need == Need::Nutrition ? "Nutrición" : "Descanso"; }

const char* Name(Condition condition) {
    static const char* const names[] = {"Óptimo", "Normal", "Descuidado", "Crítico"};
    return names[std::clamp(static_cast<int>(condition), 0, static_cast<int>(Condition::Count) - 1)];
}

double Duration(Activity activity, const NeedRules& rules) {
    return activity == Activity::Eating ? rules.eatSeconds : activity == Activity::Sleeping ? rules.sleepSeconds : 0.0;
}

double SupplyReserve(const SupplyRules& rules) { return rules.perPersonMonth * rules.shipCrew * rules.reserveMonths; }

double SupplyUse(const SupplyRules& rules, int people, double shipHours) {
    return rules.perPersonMonth * people * std::max(shipHours, 0.0) / rules.monthHours;
}

double SupplyMonths(const SupplyRules& rules, int people, double supplies) {
    const double month = rules.perPersonMonth * people;
    return month > 0.0 ? std::max(supplies, 0.0) / month : 0.0;
}

}  // namespace game
