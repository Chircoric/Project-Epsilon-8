// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#include "game/OnFoot.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

#include "epsilon/Astro.h"
#include "game/BridgeDeck.h"
#include "game/InteriorModulos.h"
#include "game/PuenteChoques.h"
#include "game/Recorrido.h"

namespace game {

using eps::astro::Uniform;
using eps::Color;
using eps::Vec3d;

namespace {

constexpr double kHalfX = 30.0, kHalfZ = 20.0, kHigh = 9.0, kWall = 0.5;  // m: un hangar de 60 por 40

const Color kFloor{0.30f, 0.32f, 0.36f, 1.0f}, kPlate{0.46f, 0.48f, 0.52f, 1.0f}, kRail{0.62f, 0.50f, 0.26f, 1.0f};
const Color kLamp{1.0f, 0.92f, 0.72f, 1.0f}, kDoor{0.35f, 0.85f, 1.0f, 1.0f};

void Add(DeckPlan& d, const Vec3d& center, const Vec3d& size, const Color& color, float emissive = 0.0f, bool solid = true) {
    d.boxes.push_back({center, size, color, emissive, solid});
    if (solid) d.area.solids.push_back({center - size * 0.5, center + size * 0.5});
}

void AddCrate(DeckPlan& d, double x, double z, double side, const Color& color) { Add(d, {x, side * 0.5, z}, {side, side, side}, color, 0.05f); }

}  // namespace

DeckPlan MakeDeck(StationKind kind) {
    DeckPlan d;
    (void)kind;  // por ahora solo hay la cubierta de la central
    const Color wall{0.30f, 0.36f, 0.44f, 1.0f};

    // La caja del hangar. Es opaca y cerrada: dentro no se ve la estacion ni el espacio.
    Add(d, {0, -kWall * 0.5, 0}, {kHalfX * 2.0 + kWall * 2.0, kWall, kHalfZ * 2.0 + kWall * 2.0}, kFloor, 0.08f);
    Add(d, {0, kHigh + kWall * 0.5, 0}, {kHalfX * 2.0 + kWall * 2.0, kWall, kHalfZ * 2.0 + kWall * 2.0}, wall, 0.08f);
    Add(d, {-kHalfX - kWall * 0.5, kHigh * 0.5, 0}, {kWall, kHigh, kHalfZ * 2.0}, wall, 0.1f);
    Add(d, {kHalfX + kWall * 0.5, kHigh * 0.5, 0}, {kWall, kHigh, kHalfZ * 2.0}, wall, 0.1f);
    Add(d, {0, kHigh * 0.5, -kHalfZ - kWall * 0.5}, {kHalfX * 2.0, kHigh, kWall}, wall, 0.1f);
    Add(d, {0, kHigh * 0.5, kHalfZ + kWall * 0.5}, {kHalfX * 2.0, kHigh, kWall}, wall, 0.1f);

    // Luces del techo y marcas del suelo.
    for (int i = -2; i <= 2; ++i) Add(d, {i * 11.0, kHigh - 0.1, 0}, {7.0, 0.1, 1.0}, kLamp, 1.1f, false);
    for (int i = -2; i <= 2; ++i) Add(d, {i * 11.0, 0.01, 8.0}, {6.0, 0.02, 0.2}, kRail, 0.4f, false);
    Add(d, {-10.0, 0.01, 0}, {0.3, 0.02, 12.0}, kRail, 0.4f, false);

    // Columnas: dan algo que rodear y sentido de la escala.
    for (const double x : {-16.0, 0.0, 16.0}) {
        Add(d, {x, kHigh * 0.5, -11.0}, {1.2, kHigh, 1.2}, kPlate, 0.1f);
        Add(d, {x, kHigh * 0.5, 7.0}, {1.2, kHigh, 1.2}, kPlate, 0.1f);
    }

    // Una galeria a tres metros, con su escalera de peldanos bajos.
    constexpr double kGallery = 3.0, kStep = 0.3, kRun = 0.45;
    const int steps = static_cast<int>(kGallery / kStep);
    Add(d, {6.0, kGallery - 0.15, 16.0}, {48.0, 0.3, 8.0}, kPlate, 0.1f);
    for (int i = 0; i < steps - 1; ++i) {
        const double top = kStep * (i + 1);
        Add(d, {-18.0 - kRun * (steps - 1 - i), top * 0.5, 15.0}, {kRun, top, 3.0}, kPlate, 0.1f);
    }
    Add(d, {6.0, kGallery + 0.55, 12.0}, {48.0, 1.1, 0.1}, kRail, 0.2f, true);

    // La esclusa de la nave.
    Add(d, {-kHalfX + 0.1, 1.5, 0}, {0.2, 3.0, 3.0}, kDoor, 2.0f, false);
    Add(d, {-kHalfX + 0.15, 3.3, 0}, {0.3, 0.3, 3.8}, kRail, 0.5f, false);
    d.spawn = {-kHalfX + 3.0, 0.01, 0};
    d.airlock = {-kHalfX + 0.5, 0, 0};

    // El nucleo de la central: una columna de luz antimateria.
    Add(d, {14.0, kHigh * 0.5, -3.0}, {4.0, kHigh, 4.0}, Color{0.55f, 0.35f, 1.0f, 1.0f}, 2.2f);
    Add(d, {14.0, 0.6, -3.0}, {6.0, 1.2, 6.0}, kPlate, 0.1f);
    AddCrate(d, -6.0, -9.0, 1.6, kPlate);
    AddCrate(d, -3.8, -9.0, 1.6, kPlate);
    return d;
}

DeckPlan MakeRingDeck() {
    DeckPlan d;
    for (const BridgeSolidBox& b : RingSolids()) d.area.solids.push_back({{b.x0, b.y0, b.z0}, {b.x1, b.y1, b.z1}});
    for (const Vec3d& at : RingElevatorCalls()) d.spots.push_back({at, SpotKind::Elevator});
    d.spawn = {kRingArrivalX, kRingFloor, kRingArrivalY};
    d.chair = d.spawn;
    d.airlock = {1e6, 0.0, 1e6};
    return d;
}

DeckPlan MakeShipDeck(int shipClass, double lengthKm) {
    DeckPlan d;
    d.name = "Interior de la nave";
    d.style = "humano";
    const int cls = std::clamp(shipClass, 0, 9);
    // Tramos de pasillo de 12 m, cada uno con una sala a cada lado. Ni mas de los que caben en la eslora.
    const int byLength = static_cast<int>(lengthKm * 1000.0 / 20.0);
    const int segments = std::clamp(std::min(1 + cls, std::max(byLength, 1)), 1, 10);
    constexpr double kSegment = 12.0, kReference = 4.0, kKeep = 3.0;
    const double high = std::clamp(3.2 + 0.5 * cls, 3.2, 8.0);
    const double hallEnd = segments * kSegment;
    // El puente grande (BridgeDeck.h) va tras el ventanal de la cupula, y los tramos empiezan en su pared de
    // popa: la cubierta entera queda a proa del modelo (deck.origin), no en su centro.
    const auto Z = [&](double z) { return z + kBridgeRear + kBridgeVestibule; };  // tras la sala en T de popa
    d.height = high;

    // Los modulos de proa a popa (construir_interior.py): el puente, los tramos de pasillo (el primero,
    // con la esclusa a babor) con una sala a cada lado, e ingenieria. Las salas se modelan a estribor y
    // se espejan a babor; la primera es el camarote del capitan y luego se alternan camarotes con un
    // comedor, una enfermeria y un almacen, mientras haya sitio.
    for (int i = 0; i < segments; ++i) {
        d.modules.push_back({i == 0 ? "esclusa" : "tramo", Z(kSegment * i)});
        static const char* const kRooms[] = {"camarote", "comedor", "camarote", "enfermeria", "camarote", "almacen"};
        for (const double side : {1.0, -1.0}) {
            if (i == 0 && side < 0) continue;  // la esclusa
            const int slot = 2 * i + (side > 0 ? 0 : 1) - 1;
            d.modules.push_back({slot < 0 ? "camarote" : kRooms[slot % 6], Z(kSegment * i), side < 0});
        }
    }
    d.modules.push_back({"ingenieria", Z(hallEnd)});

    // Cada modulo trae sus cajas de choque y sus sitios con nombre. Lo que pasa de 3 m se estira hasta
    // el techo de la clase, como el modelo.
    const double stretch = (high - kKeep) / (kReference - kKeep);
    const auto up = [&](double y) { return y > kKeep ? kKeep + (y - kKeep) * stretch : y; };
    const Color panel{0.40f, 0.43f, 0.48f, 1.0f};
    // El trozo de la interfaz (en fracciones de la pantalla) que muestra cada holograma de la silla.
    static const std::array<std::array<float, 4>, 5> kHologramUv{{
        {0.000f, 0.000f, 0.285f, 0.540f},  // la nave
        {0.000f, 0.540f, 0.285f, 0.830f},  // la bodega
        {0.350f, 0.665f, 0.995f, 0.945f},  // radar, soles y estructura
        {0.715f, 0.000f, 0.995f, 0.490f},  // sensores y objetivo
        {0.300f, 0.000f, 0.700f, 0.200f},  // rumbo
    }};
    // Donde se come (ante la barra del comedor) y donde se duerme (junto a la cama del camarote), en las
    // medidas de la sala de estribor de construir_interior.py.
    for (const DeckModule& m : d.modules) {
        const double sx = m.mirror ? -1.0 : 1.0;
        if (m.kind == "comedor") d.spots.push_back({{sx * 8.5, 0.0, m.z + 6.0}, SpotKind::Meal});
        if (m.kind == "camarote") d.spots.push_back({{sx * 7.1, 0.0, m.z + 8.5}, SpotKind::Bed});
    }
    for (const DeckModule& m : d.modules) {
        const ModuleLayout* layout = FindModuleLayout(d.style, m.kind);
        if (!layout) continue;
        const double sx = m.mirror ? -1.0 : 1.0;
        for (const ModuleSolid& s : layout->solids) {
            const Vec3d a{sx * s.x0, up(s.y0), s.z0 + m.z}, b{sx * s.x1, up(s.y1), s.z1 + m.z};
            const Vec3d lo{std::min(a.x, b.x), a.y, a.z}, hi{std::max(a.x, b.x), b.y, b.z};
            Add(d, (lo + hi) * 0.5, hi - lo, panel, 0.1f);
        }
        for (const ModuleMark& k : layout->marks) {
            const std::string name = k.name;
            const Vec3d at{sx * k.x, up(k.y), k.z + m.z};
            const double yaw = sx * k.yaw;
            if (name == "silla") d.chair = at;
            else if (name == "aparecer") d.spawn = at;
            else if (name == "esclusa") d.airlock = at;
            else if (name.rfind("puesto_", 0) == 0 && name.size() > 9) d.consoles.push_back({at, name[7] - '0', name.substr(9)});
            else if (name.rfind("camara_", 0) == 0) d.screens.push_back({at, yaw, k.width, k.height, std::atoi(name.c_str() + 7), {0.0f, 0.0f, 1.0f, 1.0f}, false});
            else if (name.rfind("holograma_", 0) == 0) {
                const int i = std::clamp(std::atoi(name.c_str() + 10), 0, static_cast<int>(kHologramUv.size()) - 1);
                d.screens.push_back({at, yaw, k.width, k.height, -1, kHologramUv[static_cast<std::size_t>(i)], true});
            }
        }
    }
    // El puente es el de BridgeDeck.h: la silla en su plataforma, los puestos en las terrazas, los hologramas y las
    // camaras en sus sitios. Pilotaje y armas son de aqui; ingenieria viene de su modulo.
    AddBridgeSolids(d);
    // El recorrido al anillo (Recorrido.h) va sobre el primer tramo, con el suelo a 5 m: cabe si el techo de los tramos,
    // estirado con la clase, queda por debajo. En las naves mas altas la puerta del piso de arriba queda cerrada.
    d.route = up(4.4) <= kRouteFloor - 0.12;
    if (d.route) {
        for (const BridgeSolidBox& b : RouteSolids()) d.area.solids.push_back({{b.x0, b.y0, b.z0}, {b.x1, b.y1, b.z1}});
        for (const Vec3d& at : RouteElevatorCalls()) d.spots.push_back({at, SpotKind::Elevator});
    } else {
        d.area.solids.push_back({{-1.1, kRouteFloor, kRouteDoorZ}, {1.1, kRouteFloor + 2.8, kRouteDoorZ + 0.3}});
    }
    {
        const BridgeLayout& bridge = GetBridgeLayout();
        d.chair = bridge.chair;
        d.spawn = bridge.spawn;
        d.consoles.push_back({bridge.pilotage, 0, "Pilotaje"});
        d.consoles.push_back({bridge.weapons, 1, "Armas y escudos"});
        for (std::size_t i = 0; i < bridge.holograms.size(); ++i) {
            const BridgeScreenMark& h = bridge.holograms[i];
            d.screens.push_back({{h.x, h.y, h.z}, h.yaw, h.width, h.height, -1, kHologramUv[i], true});
        }
        for (std::size_t i = 0; i < bridge.cameras.size(); ++i) {
            const BridgeScreenMark& c = bridge.cameras[i];
            d.screens.push_back({{c.x, c.y, c.z}, c.yaw, c.width, c.height, static_cast<int>(i), {0.0f, 0.0f, 1.0f, 1.0f}, false});
        }
        // Los puestos con silla de las gradas y de los artilleros (PuenteChoques.cpp): en cada uno, un tripulante.
        for (const BridgeSeat& s : BridgeSeats()) d.stations.push_back({{s.x, s.y, s.z}, s.face});
    }
    // Los puestos por su numero: pilotaje, armas y escudos, ingenieria.
    std::sort(d.consoles.begin(), d.consoles.end(), [](const DeckConsole& a, const DeckConsole& b) { return a.seat < b.seat; });
    return d;
}

const DeckConsole* ConsoleNear(const DeckPlan& deck, const Vec3d& at, double range) {
    const DeckConsole* best = nullptr;
    double nearest = range;
    for (const DeckConsole& c : deck.consoles) {
        Vec3d to = c.position - at;
        to.y = 0.0;
        const double distance = std::sqrt(to.x * to.x + to.z * to.z);
        if (distance <= nearest) {
            nearest = distance;
            best = &c;
        }
    }
    return best;
}

const DeckSpot* SpotNear(const DeckPlan& deck, const Vec3d& at, double range) {
    const DeckSpot* best = nullptr;
    double nearest = range;
    for (const DeckSpot& spot : deck.spots) {
        const double distance = std::hypot(spot.position.x - at.x, spot.position.z - at.z);
        if (std::abs(spot.position.y - at.y) < 1.5 && distance <= nearest) {
            nearest = distance;
            best = &spot;
        }
    }
    return best;
}

std::vector<Person> MakeCrew(const DeckPlan& deck, const eps::HumanoidRules& rules, int count, std::mt19937& rng) {
    static const char* const names[] = {"Técnica Ibarra", "Operario Sol", "Ingeniera Vega", "Capataz Ruiz", "Mecánico Paz"};
    std::vector<Person> crew;
    for (int i = 0; i < count; ++i) {
        Person p;
        p.name = names[i % 5];
        for (int attempt = 0; attempt < 40; ++attempt) {
            const Vec3d at{Uniform(rng, -kHalfX + 4.0, kHalfX - 2.0), 0.02, Uniform(rng, -kHalfZ + 2.0, 10.0)};
            p.body.position = at;
            if (eps::HumanoidFits(at, deck.area, rules)) break;
        }
        p.goal = p.body.position;
        p.body.yaw = Uniform(rng, 0.0, 6.28);
        p.wait = Uniform(rng, 0.0, 4.0);
        crew.push_back(p);
    }
    return crew;
}

void StepPerson(Person& p, const DeckPlan& deck, const eps::HumanoidRules& rules, double gravity, double dt, std::mt19937& rng) {
    eps::HumanoidInput input;
    if (p.wait > 0.0) {
        p.wait -= dt;
    } else {
        Vec3d to = p.goal - p.body.position;
        to.y = 0.0;
        if (eps::Length(to) < 0.6 || p.walked > 25.0) {
            // Busca otro sitio libre, y si lleva mucho sin llegar se rinde: algo le estorba.
            for (int attempt = 0; attempt < 12; ++attempt) {
                const Vec3d at{Uniform(rng, -kHalfX + 4.0, kHalfX - 2.0), 0.02, Uniform(rng, -kHalfZ + 2.0, 10.0)};
                if (!eps::HumanoidFits(at, deck.area, rules)) continue;
                p.goal = at;
                break;
            }
            p.wait = Uniform(rng, 1.0, 6.0);
            p.walked = 0.0;
        } else {
            p.walked += dt;
            p.body.yaw = std::atan2(to.x, to.z);
            input.forward = 1.0;
        }
    }
    eps::StepHumanoid(p.body, input, deck.area, rules, gravity, dt);
}

}  // namespace game
