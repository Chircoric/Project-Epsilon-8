// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#include "game/Session.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <cstdio>

#include "epsilon/AstroLayers.h"
#include "game/Armament.h"
#include "game/Recorrido.h"
#include "game/Units.h"

namespace game {

using namespace eps;
using namespace eps::astro;
using Kind = TargetRef::Kind;

namespace {

constexpr int kContactEvery = 15;   // pasos entre lecturas de sensores
constexpr std::size_t kMaxContacts = 24;
constexpr std::size_t kMaxLog = 5;
constexpr double kWreckSeconds = 7.0;  // lo que dura la destruccion antes de la pantalla final
constexpr double kShutdownSeconds = 14.0;  // lo que dura la cinematica de la nave apagada
constexpr double kAlignedAngle = 0.06; // radianes: por debajo, el piloto ya puede acelerar
constexpr double kGravity = 6.674e-20; // km3 / kg / s2
constexpr double kSoftTouch = 1.0;     // km sobre la superficie: la nave mide 1,2 km
constexpr double kStationClearing = 15.0;  // km sin rocas alrededor de una mina en un cumulo
constexpr double kWarpRouteMin = 5.0e4;  // km: por debajo, la ruta sigue a impulso
constexpr double kCurveRouteMin = 1.0e10;  // km: por encima, sale de un sistema y merece una burbuja

std::uint64_t ScanKey(const TargetRef& t) {
    return static_cast<std::uint64_t>(t.kind) << 48 | static_cast<std::uint64_t>(static_cast<std::uint32_t>(t.system)) << 24 | static_cast<std::uint64_t>(static_cast<std::uint32_t>(t.index) & 0xFFFFFFu);
}

std::string Fixed(double value, int decimals = 1) {
    char text[48];
    std::snprintf(text, sizeof(text), "%.*f", decimals, value);
    return text;
}

const Body* FindPlanet(const World& w, int system, int data) {
    for (const int b : w.state[static_cast<std::size_t>(system)].bodies) {
        const Body& body = w.bodies[static_cast<std::size_t>(b)];
        if (body.data == data) return &body;
    }
    return nullptr;
}

const AsteroidBelt* FindBelt(const World& w, int system, int beltData, int* slot = nullptr) {
    const SystemState& state = w.state[static_cast<std::size_t>(system)];
    if (beltData < 0 || static_cast<std::size_t>(beltData) >= state.beltBodies.size()) return nullptr;
    const int body = state.beltBodies[static_cast<std::size_t>(beltData)];
    if (body < 0) return nullptr;
    const int index = w.bodies[static_cast<std::size_t>(body)].belt;
    if (slot) *slot = index;
    return &w.belts[static_cast<std::size_t>(index)];
}

// Velocidad en el mundo de lo que sigue una orbita.
Vec3d BodyVelocity(const World& w, const Body& body, double time) {
    if (body.orbit < 0) return {};
    const KeplerOrbit& orbit = w.orbits[static_cast<std::size_t>(body.orbit)];
    if (orbit.node == kNoNode) return {};
    return w.scene.World(w.scene.Parent(orbit.node)).TransformDirection(OrbitVelocity(orbit, time));
}

// Rejilla de espesor: la niebla cambia de una zona a otra, sin llegar a despejarse.
double NebulaDensity(const Vec3d& absolute) {
    constexpr double kCell = 5.0e10;
    const Vec3d p = absolute * (1.0 / kCell);
    const double a = std::sin(p.x * 1.3 + 0.7) * std::cos(p.z * 0.9 - 1.1);
    const double b = std::sin(p.y * 1.7 + p.z * 0.6) * 0.5;
    return std::clamp(1.0 + 0.45 * a + 0.35 * b, 0.45, 1.8);
}

// El sub capitan que trae de serie la nave con ese id en esa galaxia: no hace falta guardarlo.
Subcaptain VesselSubcaptain(std::uint32_t world, int vessel) {
    return MakeSubcaptain(world ^ (static_cast<std::uint32_t>(vessel) * 0x9E3779B1u) ^ 0x5C4B1A7u);
}

// Los id que la sesion pone a quien aun no es nadie: "local", "local-3"...
bool PlaceholderId(const std::string& id) { return id == "local" || id.rfind("local-", 0) == 0; }

}  // namespace

GameSession::GameSession(Engine& engine, const Balance& rules, std::uint32_t seed, GameModeId mode)
    : engine_(&engine), rules_(rules), world_(rules, seed, mode) {
    bubbles_.emplace_back(seed);
    bubbles_.back().engine = &engine;
    bubble_ = &bubbles_.back();
    fleet_.emplace_back();
    players_.emplace_back();
    Use(0);
    vessel_->id = nextVessel_++;
    vessel_->rules = rules.ship;
    vessel_->ship = MakeShip(rules, vessel_->rules);
    vessel_->owner = pilot_->id;
    vessel_->subcaptain = VesselSubcaptain(seed, vessel_->id);
    vessel_->supplies = SupplyReserve(rules.supplies);
    World& w = engine_->GetWorld();
    world_.anomalies = GenerateAnomalies(w.extents, rules_.anomalies, seed);
    ResizeSpecies(world_.species, w.extents.size());
    w.scene.UpdateWorld(engine_->Jobs());
    pilot_->known.assign(w.state.size(), 0);
    pilot_->known[0] = 1;
    pilot_->visited = pilot_->known;
    PlaceAtStart();
    pilot_->dialogue.Start(MakeTutorial());
}

void GameSession::PlaceAtStart() { PlaceInSystem(0); }

// A medio camino de la estrella de ese sistema, dentro de el.
void GameSession::PlaceInSystem(int system) {
    const World& w = engine_->GetWorld();
    const std::size_t i = static_cast<std::size_t>(system);
    const Vec3d center = w.scene.WorldPosition(w.sectors[i]);
    vessel_->ship.position = center + Vec3d{w.extents[i] * 0.25, 0.0, -w.extents[i] * 0.15};
    const Vec3d toStar = Normalize(center - vessel_->ship.position);
    FaceTo(vessel_->ship, toStar);
    vessel_->ship.moveDirection = toStar;
    vessel_->ship.warpHeading = toStar;
}

void GameSession::Say(const std::string& text, Audience audience) {
    const auto push = [&](PlayerState& p) {
        p.log.push_back(text);
        while (p.log.size() > kMaxLog) p.log.pop_front();
    };
    if (audience == Audience::Player) return push(*pilot_);
    // A la tripulacion de la nave en curso, o a todos.
    const int mine = IndexOf(*vessel_);
    for (PlayerState& p : players_)
        if (audience == Audience::Everyone || p.vessel == mine) push(p);
}

double GameSession::Visibility() const {
    const World& w = engine_->GetWorld();
    return rules_.world.fogDistance / NebulaDensity(vessel_->ship.position + w.origin);
}

// Grandes zonas de un color a otro. Cambia despacio: hay que viajar para notarlo.
float GameSession::NebulaTone() const {
    const Vec3d p = (vessel_->ship.position + engine_->GetWorld().origin) * (1.0 / 1.0e11);
    return static_cast<float>(std::clamp(0.5 + 0.36 * std::sin(p.x * 1.1 + 0.4) * std::cos(p.z * 0.8 - 0.6) + 0.14 * std::sin(p.y * 1.4 + p.z * 0.5), 0.0, 1.0));
}

bool GameSession::KnownSystem(int system) const { return system >= 0 && static_cast<std::size_t>(system) < pilot_->known.size() && pilot_->known[static_cast<std::size_t>(system)]; }

int GameSession::KnownSystems() const {
    int count = 0;
    for (const char k : pilot_->known) count += k ? 1 : 0;
    return count;
}

bool GameSession::Visited(int system) const { return system >= 0 && static_cast<std::size_t>(system) < pilot_->visited.size() && pilot_->visited[static_cast<std::size_t>(system)]; }

int GameSession::VisitedSystems() const {
    int count = 0;
    for (const char v : pilot_->visited) count += v ? 1 : 0;
    return count;
}

std::string GameSession::SystemName(int system) const { return "SYS-" + std::to_string(system); }

std::vector<AtlasRow> GameSession::AtlasRows(int system) const {
    std::vector<AtlasRow> rows;
    const World& w = engine_->GetWorld();
    if (system < 0 || static_cast<std::size_t>(system) >= w.systems.size()) return rows;
    const StarSystemData& data = *w.systems[static_cast<std::size_t>(system)];
    const std::string base = SystemName(system);

    for (int m = 0; m < data.StarCount(); ++m) {
        AtlasRow row;
        row.target = {Kind::Star, system, m};
        row.known = Scanned(row.target);
        row.name = data.StarCount() > 1 ? base + " " + static_cast<char>('A' + m) : base;
        row.detail = row.known ? Info(data.StarAt(m).kind).name : "Sin analizar";
        rows.push_back(row);
    }
    const auto addBody = [&](int index, int depth, int order) {
        const BodyData& body = data.bodies[static_cast<std::size_t>(index)];
        AtlasRow row;
        row.target = {Kind::Planet, system, index};
        row.depth = depth;
        row.known = Scanned(row.target);
        const Body* loaded = FindPlanet(w, system, index);
        row.name = loaded && !loaded->name.empty() ? loaded->name : base + (depth == 0 ? " " + std::string(1, static_cast<char>('b' + order % 24)) : " luna " + std::to_string(order + 1));
        row.detail = row.known ? Name(body.kind) : "Sin analizar";
        rows.push_back(row);
    };
    int planet = 0;
    for (int b = 0; b < static_cast<int>(data.bodies.size()); ++b) {
        const BodyData& body = data.bodies[static_cast<std::size_t>(b)];
        if (body.parent >= 0 || body.destroyed || body.kind == PlanetClass::Comet || body.kind == PlanetClass::Asteroid) continue;
        addBody(b, 0, planet++);
        int moon = 0;
        for (int c = b + 1; c < static_cast<int>(data.bodies.size()); ++c) {
            const BodyData& candidate = data.bodies[static_cast<std::size_t>(c)];
            if (candidate.parent == b && !candidate.destroyed) addBody(c, 1, moon++);
        }
    }
    for (int b = 0; b < static_cast<int>(data.belts.size()); ++b) {
        AtlasRow row;
        row.target = {Kind::Belt, system, b};
        row.known = Scanned(row.target);
        row.name = "Campo " + std::to_string(b + 1);
        row.detail = row.known ? ProfileInfo(data.belts[static_cast<std::size_t>(b)].profile).name : "Sin analizar";
        rows.push_back(row);
    }
    for (const Anomaly& a : world_.anomalies) {
        if (a.system != system || !(a.discovered || a.revealed)) continue;
        AtlasRow row;
        row.target = {Kind::Anomaly, system, a.id};
        row.known = true;
        row.name = a.name;
        row.detail = a.kind == AnomalyKind::Derelict ? (a.emitter ? "Con emisor" : "Vacía") : Name(a.stance);
        if (a.kind == AnomalyKind::AlienStation && a.stationLevel >= 1) row.detail += ", nivel " + std::to_string(a.stationLevel);
        rows.push_back(row);
    }
    for (const Station& s : world_.stations.All()) {
        if (s.site.system != system) continue;
        AtlasRow row;
        row.target = {Kind::Station, system, s.id};
        row.known = true;
        row.name = s.name;
        row.detail = s.kind == StationKind::Main ? "Principal" : "Origami";
        rows.push_back(row);
    }
    return rows;
}

bool GameSession::SetDrive(DriveMode mode) {
    if (!DriveAvailable(vessel_->ship, mode, rules_.drive)) {
        Say(mode == DriveMode::Warp ? "Sin energía negativa: el emisor está en una estructura abandonada."
                                    : "El hiper pide otro emisor de energía negativa, de otra estructura.");
        return false;
    }
    if (Curves(mode) && !CanCurve(vessel_->ship, mode, rules_.drive)) {
        Say("Antimateria insuficiente: formar la burbuja pide " + MassText(FormationCost(vessel_->ship, mode, rules_.drive)) + ".");
        return false;
    }
    vessel_->ship.mode = mode;
    return true;
}

void GameSession::SetThrottle(double value) { vessel_->ship.throttle = std::clamp(value, -1.0, 1.0); }

bool GameSession::SetAutopilot(const TargetRef& target) {
    if (!Resolve(target)) {
        Say("Sin datos de ese objetivo: acérquese más.");
        return false;
    }
    if (vessel_->orbiting && *vessel_->orbiting == target) return true;  // ya esta alli
    vessel_->autopilot = target;
    vessel_->orbiting.reset();
    vessel_->dockPhase = DockPhase::None;
    vessel_->exploring = -1;
    vessel_->fuelWarned = false;
    CancelScan();
    CancelSilhouetteFocus();
    return true;
}

void GameSession::CancelAutopilot() { vessel_->autopilot.reset(); }

std::optional<TargetInfo> GameSession::Resolve(const TargetRef& t) const {
    const World& w = engine_->GetWorld();
    if (t.kind == Kind::None) return std::nullopt;
    if (t.kind != Kind::Station && t.kind != Kind::Anomaly && (t.system < 0 || static_cast<std::size_t>(t.system) >= w.state.size())) return std::nullopt;

    TargetInfo info;
    switch (t.kind) {
        case Kind::Star: {
            const StarSystemData& system = *w.systems[static_cast<std::size_t>(t.system)];
            const SystemState& state = w.state[static_cast<std::size_t>(t.system)];
            if (t.index < 0 || static_cast<std::size_t>(t.index) >= state.starNodes.size()) return std::nullopt;
            const StarData& star = system.StarAt(t.index);
            const StarYield yield = YieldOf(star);
            info.position = w.scene.WorldPosition(state.starNodes[static_cast<std::size_t>(t.index)]);
            if (static_cast<std::size_t>(t.index) < state.starBodies.size()) info.velocity = BodyVelocity(w, w.bodies[static_cast<std::size_t>(state.starBodies[static_cast<std::size_t>(t.index)])], bubble_->simTime);  // una estrella doble se mueve
            info.radius = star.radius;
            info.arrival = yield.orbitRadius;
            info.name = w.bodies[static_cast<std::size_t>(state.starBodies[static_cast<std::size_t>(std::min<std::size_t>(t.index, state.starBodies.size() - 1))])].name;
            info.detail = std::string(Info(star.kind).name) + "  " + PowerText(yield.energyPerHour) + "  blindaje " + std::to_string(yield.requiredTier);
            return info;
        }
        case Kind::Planet: {
            const Body* body = FindPlanet(w, t.system, t.index);
            if (!body) return std::nullopt;
            const BodyData* data = BodyInfo(w, *body);
            info.position = w.scene.WorldPosition(body->node);
            info.velocity = BodyVelocity(w, *body, bubble_->simTime);
            info.radius = body->radius;
            info.arrival = body->radius * 1.6 + 500.0;
            info.name = body->name;
            info.detail = data ? Name(data->kind) : "";
            return info;
        }
        case Kind::Belt: {
            int slot = -1;
            const AsteroidBelt* belt = FindBelt(w, t.system, t.index, &slot);
            if (!belt) return std::nullopt;
            // El cumulo mas cercano: es donde se puede trabajar.
            Vec3d near;
            if (!AsteroidLayer::NearestFamily(w, vessel_->ship.position, bubble_->simTime, near, slot)) return std::nullopt;
            info.position = near;
            info.radius = 220.0;
            info.arrival = 2000.0;
            info.name = w.beltInfo[static_cast<std::size_t>(slot)].name;
            info.detail = std::string("Campo ") + ProfileInfo(belt->profile).name;
            return info;
        }
        case Kind::Station: {
            const Station* s = world_.stations.Find(t.index);
            if (!s) return std::nullopt;
            if (!StationVisible(*s)) return std::nullopt;
            info.position = StationPosition(*s);
            // Va con lo que orbita: sin esto, el piloto automatico nunca la alcanzaria.
            if (s->site.star >= 0) {
                info.velocity = Vec3d{-std::sin(s->angle), 0.0, std::cos(s->angle)} * (rules_.stations.orbitRate / 3600.0 * s->yield.orbitRadius);
            } else if (s->site.body >= 0) {
                if (const Body* body = FindPlanet(w, s->site.system, s->site.body)) info.velocity = BodyVelocity(w, *body, bubble_->simTime);
            } else if (s->site.belt >= 0) {
                if (const AsteroidBelt* belt = FindBelt(w, s->site.system, s->site.belt)) {
                    const std::size_t family = static_cast<std::size_t>(s->site.family) % belt->families.size();
                    info.velocity = w.scene.World(belt->parent).TransformDirection(OrbitVelocity(belt->families[family].orbit, bubble_->simTime));
                }
            }
            info.radius = StationRadius(s->kind);
            info.arrival = 8.0;
            info.name = s->name;
            info.detail = s->kind == StationKind::Main ? "Antimateria" : "Astillero: " + MassText(s->stored.Total()) + " de material";
            return info;
        }
        case Kind::Anomaly: {
            for (const Anomaly& a : world_.anomalies) {
                if (a.id != t.index) continue;
                info.position = AnomalyPosition(a);
                info.velocity = a.velocity;
                info.radius = a.radius;
                info.arrival = a.radius * 3.0;
                info.name = a.name;
                info.detail = a.kind == AnomalyKind::Derelict ? (a.emitter ? "Emisor de energía negativa" : "Vacía") : Name(a.stance);
                if (a.kind == AnomalyKind::AlienStation && a.stationLevel >= 1 && a.stationLevel <= kStationLevels)
                    info.detail += ", nivel " + std::to_string(a.stationLevel) + " (" + kStationLevelNames[a.stationLevel - 1] + ")";
                if (a.maxHull > 0.0 && a.hull < a.maxHull) info.detail += ", casco " + Fixed(100.0 * a.hull / a.maxHull, 0) + " %";
                return info;
            }
            return std::nullopt;
        }
        case Kind::Ship: {
            // Otra nave de la flota, mientras vuele. La propia no es un objetivo.
            for (std::size_t i = 0; i < fleet_.size(); ++i) {
                const Vessel& v = fleet_[i];
                if (v.id != t.index || &v == vessel_ || v.phase != GamePhase::Flying || !Here(v)) continue;  // en otra burbuja no se la ve
                info.position = v.ship.position;
                info.velocity = VelocityOf(v);
                info.radius = v.rules.radius;
                info.arrival = v.rules.radius * 3.0 + 2.0;
                info.name = "Nave " + std::to_string(v.id) + " (" + players_[static_cast<std::size_t>(PrimaryOf(static_cast<int>(i)))].name + ")";
                info.detail = "Aliada, casco " + Fixed(100.0 * v.ship.hull / v.rules.hull, 0) + " %";
                return info;
            }
            return std::nullopt;
        }
        default: return std::nullopt;
    }
}

bool GameSession::InRange(const TargetRef& target, double range) const {
    const std::optional<TargetInfo> info = Resolve(target);
    return info && Length(info->position - vessel_->ship.position) <= range + info->arrival;
}

Vec3d GameSession::AnomalyPosition(const Anomaly& a) const {
    const World& w = engine_->GetWorld();
    return w.scene.WorldPosition(w.sectors[static_cast<std::size_t>(a.system)]) + a.offset;
}

bool GameSession::StationVisible(const Station& s) const {
    const World& w = engine_->GetWorld();
    if (s.site.star >= 0) return true;
    return w.state[static_cast<std::size_t>(s.site.system)].loaded;
}

Vec3d GameSession::StationPosition(const Station& s) const {
    const World& w = engine_->GetWorld();
    const SystemState& state = w.state[static_cast<std::size_t>(s.site.system)];
    if (s.kind == StationKind::Shipyard) {
        // Quieta respecto a su planeta o al sistema. Mientras se despliega va de donde se abrio
        // (launch) a su sitio (offset), apartandose de la nave hacia popa.
        Vec3d base = w.scene.WorldPosition(w.sectors[static_cast<std::size_t>(s.site.system)]);
        if (s.site.body >= 0)
            if (const Body* body = FindPlanet(w, s.site.system, s.site.body)) base = w.scene.WorldPosition(body->node);
        const double slide = ShipyardDeploy(s.deployAge).slide;
        return base + s.launch + (s.site.offset - s.launch) * slide;
    }
    const Vec3d around{std::cos(s.angle), 0.05, std::sin(s.angle)};
    if (s.site.star >= 0) return w.scene.WorldPosition(state.starNodes[static_cast<std::size_t>(s.site.star)]) + around * s.yield.orbitRadius;
    if (s.site.body >= 0) {
        const Body* body = FindPlanet(w, s.site.system, s.site.body);
        if (body) return w.scene.WorldPosition(body->node) + around * (body->radius * 1.35 + 200.0);
    } else if (s.site.belt >= 0) {
        if (const AsteroidBelt* belt = FindBelt(w, s.site.system, s.site.belt)) {
            const std::size_t family = static_cast<std::size_t>(s.site.family) % belt->families.size();
            return FamilyPosition(w.scene, *belt, belt->families[family], bubble_->simTime) + around * 40.0;
        }
    }
    return w.scene.WorldPosition(w.sectors[static_cast<std::size_t>(s.site.system)]);
}

Vec3d GameSession::ShipyardLaunchPosition(const Station& s) const {
    const World& w = engine_->GetWorld();
    Vec3d base = w.scene.WorldPosition(w.sectors[static_cast<std::size_t>(s.site.system)]);
    if (s.site.body >= 0)
        if (const Body* body = FindPlanet(w, s.site.system, s.site.body)) base = w.scene.WorldPosition(body->node);
    return base + s.launch;
}

Quatd GameSession::StationRotation(const Station& s) const {
    if (s.kind == StationKind::Shipyard) return s.attitude;
    if (s.kind != StationKind::Main || s.site.star < 0) return {};
    const World& w = engine_->GetWorld();
    const SystemState& state = w.state[static_cast<std::size_t>(s.site.system)];
    if (static_cast<std::size_t>(s.site.star) >= state.starNodes.size()) return {};
    return TurnedToward({}, w.scene.WorldPosition(state.starNodes[static_cast<std::size_t>(s.site.star)]) - StationPosition(s));
}

// Lo que miden los modelos (GameModels.cpp): la central, su corola.
// La origami: el anillo desplegado, de 1026 m de punta a punta (estacion.gltf).
double GameSession::StationRadius(StationKind kind) { return kind == StationKind::Main ? 0.45 : 0.515; }

// Las escotillas, en metros del modelo (arriba es -Y). La central la lleva encima del deposito, lejos
// de los colectores; la origami, en la esclusa del nudo 1 (atraque_1), en la cara exterior del anillo.
GameSession::DockPort GameSession::Port(const Station& s) const {
    const Mat4d turn = StationRotation(s).ToMatrix();
    Vec3d at, out;
    if (s.kind == StationKind::Shipyard) {
        out = {1.0, 0.0, 0.0};
        at = Vec3d{512.6, 0.0, 0.0} * 0.001;
    } else {
        out = {0.0, -1.0, 0.0};
        at = Vec3d{0.0, -137.0, -240.0} * 0.001;
    }
    return {StationPosition(s) + turn.TransformDirection(at), turn.TransformDirection(out)};
}

namespace {

// Cuaternion del giro cuyas columnas son x, y, z (las imagenes de los ejes).
Quatd FromAxes(const Vec3d& x, const Vec3d& y, const Vec3d& z) {
    const double trace = x.x + y.y + z.z;
    Quatd q;
    if (trace > 0.0) {
        const double s = 0.5 / std::sqrt(trace + 1.0);
        q = {(y.z - z.y) * s, (z.x - x.z) * s, (x.y - y.x) * s, 0.25 / s};
    } else if (x.x > y.y && x.x > z.z) {
        const double s = 2.0 * std::sqrt(1.0 + x.x - y.y - z.z);
        q = {0.25 * s, (y.x + x.y) / s, (z.x + x.z) / s, (y.z - z.y) / s};
    } else if (y.y > z.z) {
        const double s = 2.0 * std::sqrt(1.0 + y.y - x.x - z.z);
        q = {(y.x + x.y) / s, 0.25 * s, (z.y + y.z) / s, (z.x - x.z) / s};
    } else {
        const double s = 2.0 * std::sqrt(1.0 + z.z - x.x - y.y);
        q = {(z.x + x.z) / s, (z.y + y.z) / s, 0.25 * s, (x.y - y.x) / s};
    }
    return q.Normalized();
}

constexpr double kDockTube = 0.12;        // km: largo del ducto desplegado, del costado a la escotilla
constexpr double kDockTubeSeconds = 4.0;  // s reales que tarda en desplegarse

}  // namespace

// Atracada, la nave se pone frente a la escotilla: su compuerta (ShipDesign::dockPort) mira a la
// estacion, la proa queda de lado, y el ducto origami cubre lo que las separa. La compuerta puede
// estar en un costado (la maqueta, +X) o en la panza (la nave glTF, bajo el puente): la nave gira
// hasta que su dockNormal apunta a la escotilla, con la proa en el plano de la estacion.
Quatd GameSession::DockAttitude(const Station& s) const {
    const DockPort port = Port(s);
    const Vec3d toHatch = port.normal * -1.0;  // en el mundo: de la compuerta a la escotilla
    Vec3d forward = Cross(port.normal, Vec3d{0, -1, 0});
    // En la origami, la nave atraca paralela al eje del anillo: tumbada a lo largo de el, sus anillos
    // de curvatura chocarian con el de la estacion.
    if (s.kind == StationKind::Shipyard) forward = StationRotation(s).ToMatrix().TransformDirection(Vec3d{0, -1, 0});
    if (Length(forward) < 1e-6) forward = Cross(port.normal, Vec3d{1, 0, 0});
    forward = Normalize(forward);
    const Vec3d third = Cross(toHatch, forward);
    // Lo mismo en la nave: la compuerta, la proa sin la parte que va hacia la compuerta, y el tercero.
    const Vec3d n = Normalize(DesignOf(vessel_->ship).dockNormal);
    Vec3d f = Vec3d{0, 0, 1} - n * Dot(Vec3d{0, 0, 1}, n);
    if (Length(f) < 1e-6) f = Vec3d{0, 1, 0} - n * Dot(Vec3d{0, 1, 0}, n);
    f = Normalize(f);
    const Vec3d t = Cross(n, f);
    // Cada eje de la nave, llevado al mundo: el de la compuerta va a la escotilla, la proa a forward.
    const auto image = [&](const Vec3d& e) { return toHatch * Dot(n, e) + forward * Dot(f, e) + third * Dot(t, e); };
    return FromAxes(image({1, 0, 0}), image({0, 1, 0}), image({0, 0, 1}));
}

Vec3d GameSession::DockGoal(const Station& s) const {
    const DockPort port = Port(s);
    const Vec3d hatchSide = DockAttitude(s).ToMatrix().TransformDirection(DesignOf(vessel_->ship).dockPort * 0.001);
    return port.position + port.normal * kDockTube - hatchSide - StationPosition(s);
}

GameSession::DockTube GameSession::Tube() const {
    DockTube t;
    const Station* s = DockedStation();
    if (!s || vessel_->dockPhase != DockPhase::Docked || !StationVisible(*s)) return t;
    const DockPort port = Port(*s);
    t.active = true;
    t.stationEnd = port.position;
    t.shipEnd = vessel_->ship.position + vessel_->ship.orientation.ToMatrix().TransformDirection(DesignOf(vessel_->ship).dockPort * 0.001);
    t.extension = std::clamp(vessel_->dockedAge / kDockTubeSeconds, 0.0, 1.0);
    return t;
}

bool GameSession::DeployPower(const TargetRef& target) {
    World& w = engine_->GetWorld();
    const std::optional<TargetInfo> info = Resolve(target);
    if (!info || target.kind != Kind::Star) {
        Say("La estación principal se despliega en estrellas y agujeros negros.");
        return false;
    }
    // La fabrica la origami: plegada a bordo trabaja con la carga de la nave; ya suelta, con el
    // material que se le haya entregado, y tiene que estar en el mismo sistema.
    Station* yard = nullptr;
    if (!vessel_->ship.stationAboard) {
        for (const Station& s : world_.stations.All())
            if (s.kind == StationKind::Shipyard && s.state == StationState::Active && s.site.system == target.system) yard = world_.stations.Find(s.id);
        if (!yard) {
            Say("La estación principal la fabrica la origami: suéltela en este sistema o llévela a bordo.");
            return false;
        }
    }
    Inventory& materials = yard ? yard->stored : vessel_->ship.cargo;
    if (!Scanned(target)) {
        Say("Sin datos de este astro: analícelo con el escáner.");
        return false;
    }
    const StarData& star = w.systems[static_cast<std::size_t>(target.system)]->StarAt(target.index);
    const StarYield yield = YieldOf(star);
    if (vessel_->ship.heatShieldTier < yield.requiredTier) {
        Say("Blindaje insuficiente: esta órbita pide nivel " + std::to_string(yield.requiredTier) + ".");
        return false;
    }
    if (!InRange(target, rules_.stations.deployRange)) {
        Say("Demasiado lejos de la órbita.");
        return false;
    }

    StationSite site;
    site.system = target.system;
    site.star = target.index;
    const bool free = world_.stations.NextIsFree(StationKind::Main);
    std::string error;
    const int id = world_.stations.Deploy(StationKind::Main, site, "Estación principal " + std::to_string(world_.stations.All().size() + 1) + " en " + info->name, yield, materials, &error);
    if (id < 0) {
        Say(error);
        return false;
    }    const Vec3d fromStar = vessel_->ship.position - info->position;
    world_.stations.Find(id)->angle = std::atan2(fromStar.z, fromStar.x);
    world_.stations.Find(id)->owner = pilot_->id;
    Say(std::string(free ? "Estación principal fabricada sin coste: " : "Estación principal fabricada: ") + PowerText(yield.energyPerHour) + " para " + MassRateText(world_.stations.AntimatterFrom(yield.energyPerHour)) + " de antimateria.");
    SaveCheckpoint("Partida guardada");
    return true;
}

// --- Estacion origami --------------------------------------------------------------------------

namespace {
// Como va montada en la nave (estacion.gltf): girada -90 grados sobre X, con su eje en el de la nave,
// y su centro 135,5 m a popa del centro, entre las bodegas y entre los dos anillos de curvatura.
const Quatd kShipyardMount = Quatd::FromAxisAngle({1, 0, 0}, -1.5707963267948966);
constexpr double kShipyardMountAft = 0.1355;  // km
double SmoothStep(double t) {
    t = std::clamp(t, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}
}  // namespace

GameSession::ShipyardPhase GameSession::ShipyardDeploy(double age) {
    ShipyardPhase p;
    p.ring = std::clamp(age / kShipyardOpenSeconds, 0.0, 1.0);
    p.slide = SmoothStep((age - kShipyardOpenSeconds) / kShipyardSlideSeconds);
    p.arms = std::clamp((age - kShipyardOpenSeconds - kShipyardSlideSeconds) / kShipyardArmsSeconds, 0.0, 1.0);
    return p;
}

bool GameSession::CanDeployShipyard(std::string* why) const {
    const auto fail = [&](const char* reason) {
        if (why) *why = reason;
        return false;
    };
    const World& w = engine_->GetWorld();
    if (!vessel_->ship.stationAboard) return fail("La estación origami ya está desplegada.");
    if (vessel_->phase != GamePhase::Flying || AnyOnFoot()) return fail("Ahora no se puede soltar la estación.");
    if (vessel_->dockPhase != DockPhase::None) return fail("Suelte antes la nave de la estación.");
    // La estacion no orbita: se queda quieta junto al planeta. Desde una orbita la nave sale y frena sola.
    if (vessel_->orbiting && vessel_->orbiting->kind == Kind::Station) return fail("Suelte antes la nave de la estación.");
    if (vessel_->ship.mode != DriveMode::Impulse) return fail("Cambie al motor de impulso para soltar la estación.");
    if (!vessel_->orbiting && vessel_->ship.speed > rules_.stations.shipyardDeploySpeed) return fail("Demasiado rápido: frene (Espacio) para soltar la estación.");
    if (vessel_->nearestSystem < 0 || static_cast<std::size_t>(vessel_->nearestSystem) >= w.state.size() || !w.state[static_cast<std::size_t>(vessel_->nearestSystem)].loaded)
        return fail("La estación se despliega dentro de un sistema solar.");
    return true;
}

bool GameSession::DeployShipyard() {
    std::string why;
    if (!CanDeployShipyard(&why)) {
        Say(why);
        return false;
    }
    // Desde una orbita: sale de ella y queda quieta respecto a lo que domina aqui.
    if (vessel_->orbiting) {
        const Vec3d tangent = Cross(vessel_->orbitNormal, vessel_->orbitOffset) * vessel_->orbitRate;
        LeaveOrbit();
        // En reposo respecto al cuerpo: se le quita la velocidad orbital que trae LeaveOrbit.
        vessel_->ship.velocity = vessel_->ship.velocity - tangent;
        HoldPosition();
    }
    const World& w = engine_->GetWorld();
    const Mat4d turn = vessel_->ship.orientation.ToMatrix();
    const Vec3d stowed = vessel_->ship.position + turn.TransformDirection(Vec3d{0, 0, -kShipyardMountAft});
    const Vec3d aft = turn.TransformDirection(Vec3d{0, 0, -1});
    StationSite site;
    site.system = vessel_->nearestSystem;
    // Junto a un planeta se queda con el; si no, quieta en el sistema.
    Vec3d base = w.scene.WorldPosition(w.sectors[static_cast<std::size_t>(vessel_->nearestSystem)]);
    if (vessel_->frame.body >= 0) {
        const Body& body = w.bodies[static_cast<std::size_t>(vessel_->frame.body)];
        if (!body.isStar && body.extra < 0 && body.data >= 0 && body.system == vessel_->nearestSystem) {
            site.body = body.data;
            base = w.scene.WorldPosition(body.node);
        }
    }
    site.offset = stowed + aft * rules_.stations.shipyardSlide - base;
    std::string error;
    const int id = world_.stations.Deploy(StationKind::Shipyard, site, "Estación Origami en " + SystemName(vessel_->nearestSystem), {}, vessel_->ship.cargo, &error);
    if (id < 0) {
        Say(error);
        return false;
    }
    Station* s = world_.stations.Find(id);
    s->owner = pilot_->id;
    s->launch = stowed - base;
    s->attitude = (vessel_->ship.orientation * kShipyardMount).Normalized();
    vessel_->ship.stationAboard = false;
    vessel_->undockGrace = id;  // se abre alrededor de la nave: no choca hasta que se aparte
    Say("Estación origami soltada: se abre alrededor de las bodegas y se aparta a popa.");
    SaveCheckpoint("Partida guardada");
    return true;
}

// --- Drones mineros ----------------------------------------------------------------------------

int GameSession::DronesOut() const {
    int out = 0;
    for (const MiningDrone& d : vessel_->drones) out += d.state != DroneState::Docked ? 1 : 0;
    return out;
}

Vec3d GameSession::DroneBayPosition(int slot) const {
    const ShipDesign& design = DesignOf(vessel_->ship);
    if (slot < 0 || slot >= static_cast<int>(design.slots.size())) return vessel_->ship.position;
    const ModuleSlot& s = design.slots[static_cast<std::size_t>(slot)];
    return vessel_->ship.position + vessel_->ship.orientation.ToMatrix().TransformDirection((s.position + s.normal * 26.0) * 0.001);
}

Vec3d GameSession::DroneBayNormal(int slot) const {
    const ShipDesign& design = DesignOf(vessel_->ship);
    if (slot < 0 || slot >= static_cast<int>(design.slots.size())) return Heading(vessel_->ship);
    return vessel_->ship.orientation.ToMatrix().TransformDirection(design.slots[static_cast<std::size_t>(slot)].normal);
}

std::optional<Vec3d> GameSession::DroneWorkPoint() const {
    if (!vessel_->droneSite) return std::nullopt;
    const std::optional<TargetInfo> info = Resolve(*vessel_->droneSite);
    if (!info) return std::nullopt;
    if (vessel_->droneSite->kind != Kind::Planet) return info->position;
    // En la superficie, del lado por el que llega la nave.
    const Vec3d toShip = vessel_->ship.position - info->position;
    const Vec3d up = Length(toShip) > 1e-9 ? Normalize(toShip) : Vec3d{0, -1, 0};
    return info->position + up * info->radius;
}

void GameSession::SyncDrones() {
    const ShipDesign& design = DesignOf(vessel_->ship);
    std::vector<MiningDrone> kept;
    for (std::size_t i = 0; i < vessel_->ship.loadout.modules.size() && i < design.slots.size(); ++i) {
        if (vessel_->ship.loadout.modules[i] != ShipModuleKind::DroneBay || !SlotWorking(vessel_->ship, static_cast<int>(i))) continue;
        for (int k = 0; k < rules_.drones.perBay; ++k) {
            MiningDrone drone;
            drone.slot = static_cast<int>(i);
            drone.index = k;
            for (const MiningDrone& d : vessel_->drones)
                if (d.slot == drone.slot && d.index == k) drone = d;
            kept.push_back(drone);
        }
    }
    int lost = 0;
    for (const MiningDrone& d : vessel_->drones) {
        bool found = false;
        for (const MiningDrone& k : kept) found = found || (k.slot == d.slot && k.index == d.index);
        if (!found && d.state != DroneState::Docked) ++lost;
    }
    if (lost > 0) Say(lost == 1 ? "Un dron minero se ha quedado sin bahía: perdido." : std::to_string(lost) + " drones mineros se han quedado sin bahía: perdidos.");
    vessel_->drones = std::move(kept);
}

bool GameSession::DeployDrones(const TargetRef& target) {
    World& w = engine_->GetWorld();
    const std::optional<TargetInfo> info = Resolve(target);
    if (!info || (target.kind != Kind::Planet && target.kind != Kind::Belt)) {
        Say("Los drones minan planetas y campos de asteroides.");
        return false;
    }
    if (!Scanned(target)) {
        Say("Sin datos de este astro: analícelo con el escáner.");
        return false;
    }
    SyncDrones();
    if (vessel_->drones.empty()) {
        Say("No hay bahías de drones que funcionen.");
        return false;
    }
    if (vessel_->ship.mode != DriveMode::Impulse) {
        Say("Los drones solo salen con el impulso.");
        return false;
    }
    if (!InRange(target, rules_.drones.range)) {
        Say("Demasiado lejos para los drones: está a " + Fixed(Length(info->position - vessel_->ship.position), 0) + " km y hace falta menos de " + Fixed(rules_.drones.range + info->arrival, 0) + " km.");
        return false;
    }
    Deposit deposit;
    if (target.kind == Kind::Planet) {
        const Body* body = FindPlanet(w, target.system, target.index);
        const BodyData* data = body ? BodyInfo(w, *body) : nullptr;
        if (!data || !DepositOf(*data, deposit)) {
            Say("Aquí no hay nada que extraer.");
            return false;
        }
    } else {
        const AsteroidBelt* belt = FindBelt(w, target.system, target.index);
        if (!belt) return false;
        deposit = DepositOf(belt->profile);
    }
    vessel_->droneSite = target;
    vessel_->droneDeposit = deposit;
    vessel_->dronesFullWarned = false;
    vessel_->droneYield = 0.0;
    if (vessel_->extractZ > 0) {
        const std::optional<astro::PeriodicShares> shares = ElementSharesOf(target);
        const double fraction = shares ? (*shares)[static_cast<std::size_t>(vessel_->extractZ - 1)] : 0.0;
        if (fraction > 0.0) {
            vessel_->droneYield = fraction * rules_.drones.recovery;
            Say("Extracción selectiva: " + std::string(astro::Periodic(vessel_->extractZ).name) + ".");
        } else {
            Say(std::string(astro::Periodic(vessel_->extractZ).name) + " no hay aquí: los drones mineran a granel.");
        }
    }
    Say("Drones mineros hacia " + info->name + ": minan, vuelven y descargan hasta que se les recoja.");
    return true;
}

void GameSession::SetExtractElement(int z) {
    vessel_->extractZ = ElementStock::Valid(z) ? z : 0;
    // Con drones ya trabajando, el cambio vale desde su siguiente carga.
    vessel_->droneYield = 0.0;
    if (vessel_->extractZ > 0 && vessel_->droneSite) {
        const std::optional<astro::PeriodicShares> shares = ElementSharesOf(*vessel_->droneSite);
        if (shares) vessel_->droneYield = (*shares)[static_cast<std::size_t>(vessel_->extractZ - 1)] * rules_.drones.recovery;
    }
}

std::optional<astro::PeriodicShares> GameSession::ElementSharesOf(const TargetRef& t) const {
    const World& w = engine_->GetWorld();
    if (t.system < 0 || static_cast<std::size_t>(t.system) >= w.systems.size() || t.index < 0 || !Scanned(t)) return std::nullopt;
    const astro::StarSystemData& system = *w.systems[static_cast<std::size_t>(t.system)];
    // La misma semilla en todas partes: la tabla periodica del mapa y esto dan lo mismo.
    const std::uint32_t base = static_cast<std::uint32_t>(t.system) * 1000u;
    const std::uint32_t index = static_cast<std::uint32_t>(t.index);
    if (t.kind == Kind::Planet && index < system.bodies.size()) return astro::AllElementsOf(astro::ElementsOf(system.bodies[index].materials), astro::ElementSeed(t.system, t.index));
    if (t.kind == Kind::Star && t.index < system.StarCount()) {
        const astro::StarData& star = system.StarAt(t.index);
        if (star.kind == astro::StarClass::BlackHole) return std::nullopt;
        return astro::AllElementsOf(astro::ElementsOf(star), base + 900u + index);
    }
    if (t.kind == Kind::Belt && index < system.belts.size()) return astro::AllElementsOf(BeltElements(system.belts[index].profile), base + 800u + index);
    return std::nullopt;
}

double GameSession::ElementYieldRate(const TargetRef& t, int z) const {
    if (!ElementStock::Valid(z) || (t.kind != Kind::Planet && t.kind != Kind::Belt)) return 0.0;
    const std::optional<astro::PeriodicShares> shares = ElementSharesOf(t);
    if (!shares) return 0.0;
    const World& w = engine_->GetWorld();
    Deposit deposit;
    if (t.kind == Kind::Planet) {
        const Body* body = FindPlanet(w, t.system, t.index);
        const BodyData* data = body ? BodyInfo(w, *body) : nullptr;
        if (!data || !DepositOf(*data, deposit)) return 0.0;
    } else {
        const AsteroidBelt* belt = FindBelt(w, t.system, t.index);
        if (!belt) return 0.0;
        deposit = DepositOf(belt->profile);
    }
    return ElementYieldPerHour(rules_.drones, deposit.richness, (*shares)[static_cast<std::size_t>(z - 1)]);
}

void GameSession::RecallDrones() {
    const bool out = DronesOut() > 0;
    vessel_->droneSite.reset();
    for (MiningDrone& d : vessel_->drones)
        if (d.state != DroneState::Docked) d.state = DroneState::Returning;
    if (out) Say("Drones mineros: vuelven a sus bahías.");
}

void GameSession::UpdateDrones(double seconds, double hours) {
    SyncDrones();
    if (vessel_->drones.empty()) {
        vessel_->droneSite.reset();
        return;
    }
    const DroneRules& r = rules_.drones;
    const auto unload = [&](MiningDrone& d) {
        if (d.element > 0) {  // extraccion selectiva: va al inventario de elementos (kg) y no ocupa bodega
            vessel_->ship.elements.Add(d.element, d.load * d.yield * 1.0e6);
            d.load = 0.0;
            return;
        }
        const double room = std::max(CargoCapacity(vessel_->ship, vessel_->rules) - vessel_->ship.cargo.Total(), 0.0);
        const double amount = std::min(d.load, room);
        for (std::size_t k = 0; k < vessel_->droneDeposit.share.size(); ++k) vessel_->ship.cargo.Add(static_cast<Resource>(k), amount * vessel_->droneDeposit.share[k]);
        d.load -= amount;
        if (d.load > 1e-9 && !vessel_->dronesFullWarned) {
            Say("Bodega llena: los drones esperan en sus bahías con el mineral.");
            vessel_->dronesFullWarned = true;
        } else if (d.load <= 1e-9) {
            d.load = 0.0;
        }
    };
    // Con otro motor que el impulso se repliegan de golpe: no pueden seguir a la nave.
    if (vessel_->ship.mode != DriveMode::Impulse && DronesOut() > 0) {
        for (MiningDrone& d : vessel_->drones) {
            d.state = DroneState::Docked;
            unload(d);
        }
        vessel_->droneSite.reset();
        Say("Los drones se repliegan a sus bahías antes de acelerar.");
    }
    std::optional<Vec3d> work = DroneWorkPoint();
    if (vessel_->droneSite && (!work || Length(*work - vessel_->ship.position) > r.leash)) {
        vessel_->droneSite.reset();
        work.reset();
        for (MiningDrone& d : vessel_->drones)
            if (d.state != DroneState::Docked) d.state = DroneState::Returning;
        Say("Drones mineros: el sitio queda fuera de alcance; vuelven a la nave.");
    }
    const double room = CargoCapacity(vessel_->ship, vessel_->rules) - vessel_->ship.cargo.Total();
    const auto fly = [&](MiningDrone& d, const Vec3d& goal, double speed) {
        const Vec3d gap = goal - d.position;
        const double distance = Length(gap);
        const double step = speed * seconds;
        if (distance <= std::max(step, 0.02)) {
            d.position = goal;
            return true;
        }
        d.heading = gap * (1.0 / distance);
        d.position += d.heading * step;
        return false;
    };
    for (MiningDrone& d : vessel_->drones) {
        // Cada uno trabaja en su sitio, a unos km de los demas.
        const double a = static_cast<double>(d.slot * 2 + d.index) * 2.399963;
        const Vec3d spot = Vec3d{std::cos(a), 0.25 * std::sin(a * 1.7), std::sin(a)} * 2.5;
        switch (d.state) {
            case DroneState::Docked:
                if (d.load > 0.0) unload(d);
                if (vessel_->droneSite && work && d.load <= 0.0 && (room > 0.0 || vessel_->droneYield > 0.0)) {
                    d.state = DroneState::Outbound;
                    d.position = DroneBayPosition(d.slot);
                    d.heading = DroneBayNormal(d.slot);
                }
                break;
            case DroneState::Outbound:
                if (!work) d.state = DroneState::Returning;
                else if (fly(d, *work + spot, r.speed)) d.state = DroneState::Mining;
                break;
            case DroneState::Mining:
                if (!work) {
                    d.state = DroneState::Returning;
                    break;
                }
                d.position = *work + spot;
                if (d.load <= 0.0) {  // cada carga es de un solo tipo: lo elegido al empezarla
                    d.element = vessel_->droneYield > 0.0 ? vessel_->extractZ : 0;
                    d.yield = vessel_->droneYield;
                }
                d.load +=r.rate * vessel_->droneDeposit.richness * hours;
                if (d.load >= r.hold) {
                    d.load = r.hold;
                    d.state = DroneState::Returning;
                }
                break;
            case DroneState::Returning:
                // Si la nave se mueve, la alcanzan: van algo mas rapido que ella.
                if (fly(d, DroneBayPosition(d.slot), std::max(r.speed, vessel_->ship.speed * 1.5))) {
                    d.state = DroneState::Docked;
                    unload(d);
                }
                break;
        }
    }
}

bool GameSession::Interact(const TargetRef& target) {
    if (target.kind == Kind::Station) {
        Station* s = world_.stations.Find(target.index);
        // Sin enlace hay que ir en persona.
        if (s && s->kind == StationKind::Shipyard) {
            // A la origami se le entrega material: todo el metal y el silicato que pase de la reserva
            // del escudo de arena, que es su municion.
            if (!InRange(target, vessel_->rules.interactRange)) {
                Say("Hay que estar junto a la estación para entregarle material.");
                return false;
            }
            const double metal = vessel_->ship.cargo.Get(Resource::Metal);
            const double silicate = std::max(vessel_->ship.cargo.Get(Resource::Silicate) - vessel_->rules.startSilicate, 0.0);
            if (metal + silicate <= 0.0) {
                Say("No hay metal ni silicato en la bodega para entregar.");
                return false;
            }
            vessel_->ship.cargo.Add(Resource::Metal, -metal);
            vessel_->ship.cargo.Add(Resource::Silicate, -silicate);
            s->stored.Add(Resource::Metal, metal);
            s->stored.Add(Resource::Silicate, silicate);
            Say("Entregado a " + s->name + ": " + MassText(metal) + " de metal y " + MassText(silicate) + " de silicato. Tiene " + MassText(s->stored.Total()) + " para construir.");
            SaveCheckpoint("Partida guardada");
            return true;
        }
        if (!s || (vessel_->ship.relayTier <= 0 && !InRange(target, vessel_->rules.interactRange))) {
            Say("Hay que estar junto a la estación para recoger.");
            return false;
        }
        const double antimatterBefore = vessel_->ship.antimatter, cargoBefore = vessel_->ship.cargo.Total();
        world_.stations.Collect(target.index, vessel_->ship.cargo, CargoCapacity(vessel_->ship, vessel_->rules), vessel_->ship.antimatter, AntimatterCapacity(vessel_->ship, vessel_->rules));
        ++pilot_->collected;
        Say("Recogido: " + MassText(vessel_->ship.cargo.Total() - cargoBefore) + " de carga y " + MassText(vessel_->ship.antimatter - antimatterBefore) + " de antimateria.");
        SaveCheckpoint("Partida guardada");
        return true;
    }
    if (target.kind == Kind::Anomaly) {
        for (Anomaly& a : world_.anomalies) {
            if (a.id != target.index) continue;
            if (a.kind != AnomalyKind::Derelict) {
                Say("No responde.");
                return false;
            }
            if (!InRange(target, vessel_->rules.interactRange)) {
                Say("Demasiado lejos de la estructura.");
                return false;
            }
            if (!a.emitter) {
                Say("Ya no queda nada dentro.");
                return false;
            }
            vessel_->exploring = a.id;
            Say("Explorando " + a.name + ".");
            return true;
        }
    }
    Say("Nada con lo que interactuar.");
    return false;
}

bool GameSession::UpgradeStation(int id, ModuleKind module) {
    std::string error;
    if (!world_.stations.AddOrUpgradeModule(id, module, vessel_->ship.cargo, &error)) {
        Say(error);
        return false;
    }
    Say(std::string(Name(module)) + " instalado.");
    return true;
}

double GameSession::ScanRange() const {
    // Cada antena de sensores montada suma alcance.
    return rules_.scanner.range * (1.0 + rules_.scanner.rangePerTier * (vessel_->ship.scannerTier - 1)) * (1.0 + kSensorBoost * WorkingModules(vessel_->ship, ShipModuleKind::SensorArray));
}

double GameSession::PassiveRange() const { return vessel_->rules.sensorRange * (Visibility() / rules_.world.fogDistance); }

double GameSession::PassiveBodyRange() const {
    const ShipRules& r = vessel_->rules;
    const double tier = 1.0 + r.passiveBodyPerTier * (vessel_->ship.scannerTier - 1);
    const double antennas = 1.0 + kSensorBoost * WorkingModules(vessel_->ship, ShipModuleKind::SensorArray);
    return std::max(r.passiveBodyRange * tier * antennas * (Visibility() / rules_.world.fogDistance), PassiveRange());
}

bool GameSession::StartScan() {
    if (Scanning()) return false;
    if (!CanScan()) {
        Say("El barrido exige la nave quieta: pulse Espacio o entre en órbita.");
        return false;
    }
    if (vessel_->ship.energy < rules_.scanner.energy) {
        Say("Energía insuficiente para el barrido.");
        return false;
    }
    vessel_->ship.energy -= rules_.scanner.energy;
    vessel_->scanProgress = 0.0;
    Say("Barrido de microondas y ultravioleta en curso.");
    return true;
}

void GameSession::CancelScan() { vessel_->scanProgress = -1.0; }

// En una orbita asistida la nave no enciende nada: para el escaner, es tan estable como estar quieta.
bool GameSession::CanScan() const { return !vessel_->autopilot && vessel_->ship.throttle == 0.0 && (vessel_->orbiting || vessel_->ship.speed <= 1.0); }

bool GameSession::Scanned(const TargetRef& t) const {
    if (t.kind != Kind::Star && t.kind != Kind::Planet && t.kind != Kind::Belt) return true;
    return pilot_->scanned.count(ScanKey(t)) != 0;
}

void GameSession::MarkScanned(int system) {
    const StarSystemData& data = *engine_->GetWorld().systems[static_cast<std::size_t>(system)];
    for (int m = 0; m < data.StarCount(); ++m) pilot_->scanned.insert(ScanKey({Kind::Star, system, m}));
    for (std::size_t b = 0; b < data.bodies.size(); ++b) pilot_->scanned.insert(ScanKey({Kind::Planet, system, static_cast<int>(b)}));
    for (std::size_t b = 0; b < data.belts.size(); ++b) pilot_->scanned.insert(ScanKey({Kind::Belt, system, static_cast<int>(b)}));
}

void GameSession::MarkKnown(int system) {
    if (system < 0 || static_cast<std::size_t>(system) >= pilot_->known.size()) return;
    pilot_->known[static_cast<std::size_t>(system)] = 1;
    MarkScanned(system);
}

void GameSession::SetCreative(bool on) {
    vessel_->creative = on;
    if (!on) {
        Say("Modo creativo desactivado.");
        return;
    }
    vessel_->ship.emitters = std::max(vessel_->ship.emitters, 8);
    vessel_->ship.scannerTier = std::max(vessel_->ship.scannerTier, 5);
    vessel_->ship.heatShieldTier = std::max(vessel_->ship.heatShieldTier, 5);
    vessel_->ship.handlingTier = std::max(vessel_->ship.handlingTier, 3);
    vessel_->ship.relayTier = std::max(vessel_->ship.relayTier, 1);
    vessel_->ship.computerTier = std::max(vessel_->ship.computerTier, rules_.combat.maxTier);
    for (WeaponMount& m : vessel_->ship.weapons) m.tier = std::max(m.tier, rules_.combat.maxTier);
    DefenseState& d = vessel_->ship.defense;
    for (int& t : d.shieldTier) t = std::max(t, rules_.combat.maxTier);  // el Amor incluido, para probarlo
    for (int& t : d.coolantTier) t = std::max(t, rules_.combat.maxTier);
    for (int k = 0; k < static_cast<int>(ShieldKind::Count); ++k) d.charge[static_cast<std::size_t>(k)] = ShieldCapacity(rules_.defense, static_cast<ShieldKind>(k), d.shieldTier[static_cast<std::size_t>(k)]);
    for (std::size_t s = 0; s < pilot_->known.size(); ++s) MarkKnown(static_cast<int>(s));
    Say("Modo creativo: nave invulnerable, todo sin fin y todos los sistemas localizados.");
}

double GameSession::SystemAlert(int system) const {
    return system >= 0 && static_cast<std::size_t>(system) < world_.species.alert.size() ? world_.species.alert[static_cast<std::size_t>(system)] : 0.0;
}

int GameSession::SpawnAnomaly(AnomalyKind kind, Stance stance, double km, int level, int shipClass) {
    const World& w = engine_->GetWorld();
    const int system = vessel_->nearestSystem;
    if (system < 0 || static_cast<std::size_t>(system) >= w.sectors.size()) return -1;
    Anomaly a;
    for (const Anomaly& o : world_.anomalies) a.id = std::max(a.id, o.id + 1);
    a.kind = kind;
    a.stance = kind == AnomalyKind::Derelict ? Stance::None : stance;
    a.system = system;
    a.offset = vessel_->ship.position + Heading(vessel_->ship) * std::max(km, 1.0) - w.scene.WorldPosition(w.sectors[static_cast<std::size_t>(system)]);
    a.home = a.offset;
    a.radius = kind == AnomalyKind::Derelict ? 12.0 : kind == AnomalyKind::AlienStation ? 2.5 : (stance == Stance::Hostile ? 0.5 : 0.7);
    a.emitter = kind == AnomalyKind::Derelict;
    a.cold = kind == AnomalyKind::Derelict;
    a.discovered = a.revealed = true;
    a.name = std::string(kind == AnomalyKind::Derelict ? "Estructura abandonada" : kind == AnomalyKind::AlienStation ? (stance == Stance::Hostile ? "Bastion hostil" : "Estacion neutral")
                                                                                                                  : (stance == Stance::Hostile ? "Nave hostil" : "Nave neutral")) + " " + std::to_string(a.id);
    if (kind == AnomalyKind::AlienStation) a.stationLevel = level;
    if (kind == AnomalyKind::AlienStation && level == kArmorPlanetLevel) {
        // Con su radio de Jupiter: se pone a km de su superficie, no de su centro.
        a.offset += Heading(vessel_->ship) * rules_.anomalies.armorPlanetRadius;
        a.home = a.offset;
        a.discovered = false;  // como el de verdad: avisa al entrar en su percepcion
        MakeArmorPlanet(a, rules_.anomalies);
    } else {
        InitCombat(a, rules_.anomalies);
    }
    if (kind == AnomalyKind::AlienShip && shipClass >= 0 && shipClass < kShipClassCount) {
        a.shipClass = static_cast<ShipClassId>(shipClass);
        a.variant = ShipVariant::Normal;
        a.maxHull = a.hull = ClassOf(a).hull * rules_.anomalies.referenceHull;
        InitShield(a, rules_.anomalies);
    }
    ApplyBoost(a, RevengeBoost(world_.species, rules_.alert));  // tras una revancha, las nuevas tambien vienen reforzadas
    world_.anomalies.push_back(a);
    UpdateContacts();
    return a.id;
}

// Lo que alcanza el barrido en este sistema: estrellas, planetas y campos.
void GameSession::ScanBodies(double range, int& found) {
    const World& w = engine_->GetWorld();
    const int system = vessel_->nearestSystem;
    const StarSystemData& data = *w.systems[static_cast<std::size_t>(system)];
    const auto consider = [&](const TargetRef& t) {
        if (Scanned(t)) return;
        const std::optional<TargetInfo> info = Resolve(t);
        if (!info || Length(info->position - vessel_->ship.position) > range) return;
        pilot_->scanned.insert(ScanKey(t));
        ++found;
    };
    for (int m = 0; m < data.StarCount(); ++m) consider({Kind::Star, system, m});
    for (std::size_t b = 0; b < data.bodies.size(); ++b) {
        const BodyData& body = data.bodies[b];
        if (!body.destroyed && body.kind != PlanetClass::Comet && body.kind != PlanetClass::Asteroid) consider({Kind::Planet, system, static_cast<int>(b)});
    }
    for (std::size_t b = 0; b < data.belts.size(); ++b) consider({Kind::Belt, system, static_cast<int>(b)});
}

void GameSession::UpdateScan(double realSeconds) {
    if (!Scanning()) return;
    if (!CanScan()) {
        Say("Barrido perdido: la nave se ha movido.");
        CancelScan();
        return;
    }
    vessel_->scanProgress += realSeconds / rules_.scanner.seconds;
    if (vessel_->scanProgress < 1.0) return;
    CancelScan();

    const double range = ScanRange();
    World& w = engine_->GetWorld();
    const double systemRange = rules_.scanner.systemRange * (1.0 + rules_.scanner.rangePerTier * (vessel_->ship.scannerTier - 1));
    int systems = 0;
    for (std::size_t s = 0; s < pilot_->known.size(); ++s) {
        if (pilot_->known[s] || Length(w.scene.WorldPosition(w.sectors[s]) - vessel_->ship.position) > systemRange) continue;
        pilot_->known[s] = 1;
        ++systems;
    }
    int bodies = 0;
    ScanBodies(rules_.scanner.bodyRange * (1.0 + rules_.scanner.rangePerTier * (vessel_->ship.scannerTier - 1)), bodies);
    // Lo frio al alcance ya no lo revela el barrido: se ve como silueta y hay que buscarla y enfocarla.
    // El barrido solo dice cuantas hay, para que se sepa que merece la pena mirar alrededor.
    int found = 0, weak = 0, strongest = 0;
    for (const Silhouette& s : Silhouettes()) {
        if (s.weak) {
            ++weak;
            strongest = std::max(strongest, s.needTier);
        } else {
            ++found;
        }
    }
    ++vessel_->scansDone;
    ListenForEcho(range);
    vessel_->lastScan = found > 0 ? "Barrido completo: " + std::to_string(found) + (found == 1 ? " silueta" : " siluetas") + " al alcance. Mire alrededor y haga clic encima para enfocarla."
                                  : "Barrido completo: ninguna silueta en este radio.";
    if (weak > 0) vessel_->lastScan += " Señal débil: pide escáner de nivel " + std::to_string(strongest) + ".";
    if (vessel_->echo.active) {
        const double au = astro::kAstronomicalUnit;
        const std::string course = ", rumbo " + Fixed(vessel_->echo.bearing, 0) + "°, elevación " + (vessel_->echo.elevation >= 0.0 ? "+" : "") + Fixed(vessel_->echo.elevation, 0) + "°.";
        vessel_->lastScan += vessel_->echo.exact ? " Eco frío exacto a " + Fixed(vessel_->echo.distance / au, 1) + " UA" + course
                                 : " Eco frío a ~" + Fixed(vessel_->echo.distance / au, 1) + " UA (±" + Fixed(vessel_->echo.error / au, 1) + ")" + course;
    }
    if (vessel_->echo.weak > 0) vessel_->lastScan += " Señal débil más allá del alcance: nivel " + std::to_string(vessel_->echo.needTier) + ".";
    if (bodies > 0) vessel_->lastScan += " Astros analizados: " + std::to_string(bodies) + ".";
    if (systems > 0) vessel_->lastScan += " Sistemas localizados: " + std::to_string(systems) + ".";
    Say(vessel_->lastScan);
    if (systems + bodies > 0) saveWanted_ = true;
    bubble_->steps = 0;  // que aparezca en sensores ya
}

double GameSession::EchoRange() const { return ScanRange() * rules_.scanner.echoFactor; }

bool GameSession::EchoGuaranteed() const { return pilot_->dialogue.Tag() == kStructureStep; }

std::optional<Vec3d> GameSession::EchoPosition() const {
    const World& w = engine_->GetWorld();
    if (!vessel_->echo.active || vessel_->echo.system < 0 || static_cast<std::size_t>(vessel_->echo.system) >= w.sectors.size()) return std::nullopt;
    return w.scene.WorldPosition(w.sectors[static_cast<std::size_t>(vessel_->echo.system)]) + vessel_->echo.offset;
}

// Tras un barrido: lo frio y sin revelar que queda fuera del alcance pero dentro del eco. Si su firma
// no pasa del nivel, da el rumbo y la distancia de lo mas cercano, con un error que baja con el nivel;
// si la pasa, solo avisa de una senal debil. En el paso de la estructura del tutorial, la pista es
// exacta y llega aunque el eco no alcance.
void GameSession::ListenForEcho(double range) {
    vessel_->echo = {};
    vessel_->echoTarget = -1;
    const World& w = engine_->GetWorld();
    const int system = vessel_->nearestSystem;
    if (system < 0 || static_cast<std::size_t>(system) >= w.sectors.size()) return;
    const bool guaranteed = EchoGuaranteed();
    const double reach = EchoRange();
    const Anomaly* nearest = nullptr;
    double nearestDistance = 0.0;
    for (const Anomaly& a : world_.anomalies) {
        if (a.system != system || !a.cold || a.revealed) continue;
        const double d = Length(AnomalyPosition(a) - vessel_->ship.position);
        if (d <= range) continue;  // eso ya lo ha visto, o es senal debil, el barrido normal
        const bool heard = d <= reach;
        if (a.signature > vessel_->ship.scannerTier) {
            if (!heard) continue;
            ++vessel_->echo.weak;  // la regla de la firma: sin rumbo, solo el aviso
            vessel_->echo.needTier = std::max(vessel_->echo.needTier, a.signature);
            continue;
        }
        if (!heard && !guaranteed) continue;
        if (!nearest || d < nearestDistance) {
            nearest = &a;
            nearestDistance = d;
        }
    }
    if (!nearest) return;

    const Vec3d truth = AnomalyPosition(*nearest) - vessel_->ship.position;
    Vec3d direction = truth * (1.0 / nearestDistance);
    double distance = nearestDistance;
    if (!guaranteed) {
        // Un error fijo para cada barrido: sale de la semilla, la anomalia y la cuenta de barridos.
        const auto unit = [&](std::uint32_t salt) {
            std::uint32_t x = world_.seed * 2654435761u ^ static_cast<std::uint32_t>(nearest->id) * 40503u ^ static_cast<std::uint32_t>(vessel_->scansDone) * 97u ^ salt;
            x ^= x >> 16;
            x *= 0x7feb352du;
            x ^= x >> 15;
            x *= 0x846ca68bu;
            x ^= x >> 16;
            return static_cast<double>(x) / 4294967296.0;
        };
        const double scale = std::pow(rules_.scanner.echoErrorPerTier, std::max(vessel_->ship.scannerTier - 1, 0));
        const double bearingError = rules_.scanner.echoBearingError * scale * kPi / 180.0;
        const double distanceError = rules_.scanner.echoDistanceError * scale;
        // Se gira el rumbo un angulo de hasta bearingError alrededor de un eje perpendicular cualquiera.
        const Vec3d helper = std::abs(direction.y) < 0.9 ? Vec3d{0, 1, 0} : Vec3d{1, 0, 0};
        const Vec3d side = Normalize(Cross(direction, helper)), up = Cross(side, direction);
        const double spin = unit(0x1u) * 2.0 * kPi, tilt = unit(0x2u) * bearingError;
        const Vec3d axis = side * std::cos(spin) + up * std::sin(spin);
        direction = Normalize(direction * std::cos(tilt) + Cross(axis, direction) * std::sin(tilt));
        distance *= 1.0 + distanceError * (2.0 * unit(0x3u) - 1.0);
        vessel_->echo.error = distance * std::hypot(distanceError, bearingError);
    }
    const Vec3d center = w.scene.WorldPosition(w.sectors[static_cast<std::size_t>(system)]);
    vessel_->echo.active = true;
    vessel_->echo.exact = guaranteed;
    vessel_->echo.system = system;
    vessel_->echo.offset = vessel_->ship.position + direction * distance - center;
    vessel_->echo.distance = distance;
    vessel_->echo.bearing = std::fmod(std::atan2(direction.z, direction.x) * 180.0 / kPi + 360.0, 360.0);
    vessel_->echo.elevation = std::asin(std::clamp(direction.y, -1.0, 1.0)) * 180.0 / kPi;
    vessel_->echoTarget = nearest->id;
}

// ---- Radar manual: siluetas, enfoque y puntos de interes ----

namespace {

// La distancia como se dice en voz alta: en UA si es de sistema, en km si no.
std::string ReachText(double km) {
    const double au = astro::kAstronomicalUnit;
    if (km >= au * 0.1) return Fixed(km / au, 1) + " UA";
    if (km >= 1.0e4) return Fixed(km / 1.0e6, 2) + " millones de km";
    return Fixed(km, 0) + " km";
}

}  // namespace

std::vector<Silhouette> GameSession::Silhouettes() const {
    std::vector<Silhouette> out;
    if (vessel_->phase != GamePhase::Flying) return out;
    const double range = ScanRange();
    const double sharp = std::min(rules_.scanner.silhouetteSharp, range * 0.5);
    for (const Anomaly& a : world_.anomalies) {
        if (!a.cold || a.revealed || a.system != vessel_->nearestSystem) continue;
        const Vec3d position = AnomalyPosition(a);
        const double distance = Length(position - vessel_->ship.position);
        if (distance > range) continue;
        Silhouette s;
        s.id = a.id;
        s.position = position;
        s.distance = distance;
        s.radius = a.radius;
        // De nitida (a silhouetteSharp o menos) a casi nada (en el borde del alcance), en escala
        // logaritmica, como el radar: de 1 millon de km a 6 UA la diferencia es de casi tres decadas.
        s.clarity = distance <= sharp ? 1.0 : std::clamp(1.0 - std::log(distance / sharp) / std::log(range / sharp), 0.0, 1.0);
        s.weak = a.signature > vessel_->ship.scannerTier;
        s.needTier = a.signature;
        out.push_back(s);
    }
    return out;
}

std::optional<Vec3d> GameSession::SilhouetteFocusPosition() const {
    for (const Anomaly& a : world_.anomalies)
        if (a.id == vessel_->silhouetteFocus) return AnomalyPosition(a);
    return std::nullopt;
}

bool GameSession::StartSilhouetteFocus(int anomalyId) {
    if (vessel_->phase != GamePhase::Flying) return false;
    if (anomalyId < 0) {
        const bool was = SilhouetteFocusing();
        CancelSilhouetteFocus();
        return was;
    }
    if (vessel_->silhouetteFocus == anomalyId) return false;  // ya se esta enfocando
    const Anomaly* found = nullptr;
    for (const Anomaly& a : world_.anomalies)
        if (a.id == anomalyId) found = &a;
    if (!found || !found->cold || found->revealed || found->system != vessel_->nearestSystem) {
        Say("Ahí no hay ninguna silueta que enfocar.");
        return false;
    }
    const double distance = Length(AnomalyPosition(*found) - vessel_->ship.position);
    if (distance > ScanRange()) {
        Say("La silueta está fuera del alcance del escáner.");
        return false;
    }
    if (found->signature > vessel_->ship.scannerTier) {
        Say("Silueta demasiado débil para enfocarla: pide escáner de nivel " + std::to_string(found->signature) + ".");
        return false;
    }
    if (vessel_->ship.energy < rules_.scanner.focusEnergy) {
        Say("Energía insuficiente para enfocar la silueta.");
        return false;
    }
    vessel_->ship.energy -= rules_.scanner.focusEnergy;
    vessel_->silhouetteFocus = anomalyId;
    vessel_->silhouetteProgress = 0.0;
    Say("Enfocando la silueta a " + ReachText(distance) + ".");
    return true;
}

void GameSession::CancelSilhouetteFocus() {
    vessel_->silhouetteFocus = -1;
    vessel_->silhouetteProgress = 0.0;
}

// El enfoque dura segundos reales, como el barrido, pero no pide la nave quieta: basta con que la
// silueta siga ahi y no se vaya demasiado lejos. Al terminar, la anomalia queda declarada punto de
// interes: revelada, en los sensores y con su pista del eco borrada.
void GameSession::UpdateSilhouetteFocus(double realSeconds) {
    if (!SilhouetteFocusing()) return;
    Anomaly* target = nullptr;
    for (Anomaly& a : world_.anomalies)
        if (a.id == vessel_->silhouetteFocus) target = &a;
    if (!target || target->revealed || target->system != vessel_->nearestSystem) {
        CancelSilhouetteFocus();
        return;
    }
    const double distance = Length(AnomalyPosition(*target) - vessel_->ship.position);
    if (distance > ScanRange() * rules_.scanner.focusSlack) {
        Say("Enfoque perdido: la silueta ha salido del alcance.");
        CancelSilhouetteFocus();
        return;
    }
    vessel_->silhouetteProgress += realSeconds / std::max(rules_.scanner.focusSeconds, 1e-3);
    if (vessel_->silhouetteProgress < 1.0) return;
    CancelSilhouetteFocus();
    target->revealed = true;
    vessel_->interest = target->id;
    ++vessel_->interestCount;
    Say("Punto de interés: " + target->name + " a " + ReachText(distance) + ". Fijado como objetivo.");
    saveWanted_ = true;
    bubble_->steps = 0;  // que aparezca en sensores ya
}

int GameSession::RevealedStructures() const {
    int count = 0;
    for (const Anomaly& a : world_.anomalies) count += a.kind == AnomalyKind::Derelict && a.revealed ? 1 : 0;
    return count;
}

// Un momento que merece guardarse: lo dice en el registro y pide al juego que escriba la partida.
// Ya no guarda nada a lo que volver: al perder la nave el mundo sigue como esta (ver Respawn).
void GameSession::SaveCheckpoint(const std::string& reason) {
    if (vessel_->phase != GamePhase::Flying || reason.empty()) return;
    Say(reason + ".");
    saveWanted_ = true;
}

bool GameSession::TakeSaveRequest() {
    const bool wanted = saveWanted_;
    saveWanted_ = false;
    return wanted;
}

bool GameSession::TakeSaveDeletion() {
    const bool lost = saveLost_;
    saveLost_ = false;
    return lost;
}

SaveData GameSession::Snapshot() const {
    SaveData d;
    WorldSave& w = d.world;
    w.seed = world_.seed;
    w.mode = world_.mode;
    w.simTime = WorldTime();
    w.stations = world_.stations.All();
    w.nextStation = world_.stations.NextId();
    w.anomalies = world_.anomalies;
    w.species = world_.species;

    // Todas las naves van en el mundo.
    for (const Vessel& from : fleet_) {
        ShipSave v;
        v.id = from.id;
        v.ship = from.ship;
        v.absolutePosition = from.ship.position + bubbles_[static_cast<std::size_t>(from.bubble)].engine->GetWorld().origin;  // cada nave, en el mundo de su burbuja
        v.homeStation = from.homeStation;
        v.clock = bubbles_[static_cast<std::size_t>(from.bubble)].simTime;
        // Con la nave recien perdida se guarda todo como esta y esta marca: al cargar, reaparece.
        v.lost = from.phase != GamePhase::Flying && from.phase != GamePhase::Away;
        v.away = from.phase == GamePhase::Away;
        // El dueño y el sub capitan de serie no hace falta guardarlos: salen solos al cargar.
        if (!PlaceholderId(from.owner)) v.owner = from.owner;
        v.commander = from.commander;
        v.delegate = from.delegate;
        const Subcaptain born = VesselSubcaptain(world_.seed, from.id);
        if (from.subcaptain.name != born.name || !(from.subcaptain.sheet == born.sheet)) v.subcaptain = from.subcaptain;
        if (from.supplies != SupplyReserve(rules_.supplies)) v.supplies = from.supplies;  // entera, sale sola
        if (from.orbiting) {
            v.orbitKind = static_cast<int>(from.orbiting->kind);
            v.orbitSystem = from.orbiting->system;
            v.orbitIndex = from.orbiting->index;
            v.orbitOffset = from.orbitOffset;
            v.orbitNormal = from.orbitNormal;
            v.orbitRate = from.orbitRate;
            v.docked = from.dockPhase == DockPhase::Docked;  // a pie tambien: al cargar se empieza a bordo
        }
        w.ships.push_back(std::move(v));
    }

    // El jugador es el de la nave del foco. Los de las demas naves se piden con SnapshotPlayer.
    d.player = SnapshotPlayer(focusPlayer_);
    return d;
}

PlayerSave GameSession::SnapshotPlayer(int index) const {
    const PlayerState& from = players_[static_cast<std::size_t>(index)];
    PlayerSave p;
    p.id = from.id;
    p.name = from.name;
    p.ship = fleet_[static_cast<std::size_t>(from.vessel)].id;
    p.tutorialStep = from.dialogue.Active() ? from.dialogue.Step() : 1000000;  // terminado o apagado
    p.cursorUsed = from.cursorUsed;
    p.analysisUsed = from.analysisUsed;
    p.collected = from.collected;
    p.kills = from.kills;
    p.look = from.look;
    p.sheet = from.sheet;
    p.needs = from.needs;
    p.knownSystems = from.known;
    p.visitedSystems = from.visited;
    p.scanned.assign(from.scanned.begin(), from.scanned.end());
    return p;
}

bool GameSession::Restore(const SaveData& d, std::string* error) {
    if (d.world.seed != world_.seed) {
        if (error) *error = "la partida es de otra galaxia";
        return false;
    }
    const ShipSave* mine = d.Ship();
    if (!mine) {
        if (error) *error = "la partida no tiene ninguna nave";
        return false;
    }
    // Se carga sobre la primera burbuja, la del motor que recibio la sesion.
    for (Vessel& v : fleet_) v.bubble = 0;
    UsePlayer(focusPlayer_);
    const World& w = engine_->GetWorld();

    // El mundo.
    world_.mode = d.world.mode;
    world_.stations.Restore(d.world.stations, d.world.nextStation);
    world_.anomalies = d.world.anomalies;
    for (Anomaly& a : world_.anomalies) {
        if (a.kind != AnomalyKind::Derelict && a.maxHull <= 0.0) InitCombat(a, rules_.anomalies);  // partida anterior al combate
        else if (a.kind != AnomalyKind::Derelict && a.shieldMax <= 0.0) InitShield(a, rules_.anomalies);  // anterior a los escudos
    }
    // Una partida anterior a la fase F no tiene el planeta coraza de su galaxia: se le anade. Uno ya
    // destruido sigue en la lista (con casco 0), asi que no vuelve.
    if (std::none_of(world_.anomalies.begin(), world_.anomalies.end(), [](const Anomaly& a) { return IsArmorPlanet(a); })) {
        int id = 1;
        for (const Anomaly& a : world_.anomalies) id = std::max(id, a.id + 1);
        Anomaly planet;
        if (PlaceArmorPlanet(w.extents, rules_.anomalies, world_.seed, id, planet)) world_.anomalies.push_back(planet);
    }
    world_.species = d.world.species;
    ResizeSpecies(world_.species, w.extents.size());
    bubble_->lostPieces.clear();
    bubble_->wrecks.clear();
    bubble_->projectiles.clear();
    bubble_->steps = 0;

    // Las naves: una por cada una del mundo, con un jugador en blanco. El foco, en la de quien carga.
    const bool cinematic = pilot_->cinematic, firstPerson = pilot_->firstPerson;
    fleet_.clear();
    players_.clear();
    focus_ = 0;
    nextVessel_ = 1;
    for (std::size_t i = 0; i < d.world.ships.size(); ++i) {
        fleet_.emplace_back();
        players_.emplace_back();
        players_.back().vessel = static_cast<int>(i);  // un jugador por nave; los demas entran con AddPlayer
        if (&d.world.ships[i] == mine) focus_ = static_cast<int>(i);
        nextVessel_ = std::max(nextVessel_, d.world.ships[i].id + 1);
    }
    for (std::size_t i = 0; i < d.world.ships.size(); ++i) {
        Use(static_cast<int>(i));
        RestoreVessel(d.world.ships[i]);
    }

    // El jugador que carga; los de las demas naves saben lo mismo que el, hasta que carguen lo suyo.
    focusPlayer_ = focus_;
    UsePlayer(focusPlayer_);
    if (vessel_->phase == GamePhase::Away) vessel_->phase = GamePhase::Flying;  // quien carga, esta
    for (std::size_t i = 0; i < players_.size(); ++i) players_[i].connected = fleet_[i].phase != GamePhase::Away;
    pilot_->id = d.player.id;
    pilot_->name = d.player.name;
    pilot_->analysisUsed = d.player.analysisUsed;
    pilot_->kills = d.player.kills;
    pilot_->look = Sanitized(d.player.look);
    pilot_->sheet = d.player.sheet;
    pilot_->needs = d.player.needs;
    pilot_->collected = d.player.collected;
    pilot_->known = d.player.knownSystems;
    pilot_->known.resize(w.state.size(), 0);
    pilot_->known[0] = 1;
    pilot_->visited = d.player.visitedSystems;
    pilot_->visited.resize(w.state.size(), 0);
    pilot_->visited[0] = 1;
    pilot_->scanned = std::set<std::uint64_t>(d.player.scanned.begin(), d.player.scanned.end());
    pilot_->cursorUsed = d.player.cursorUsed;
    pilot_->cinematic = cinematic;
    pilot_->firstPerson = firstPerson;
    pilot_->dialogue.Start(MakeTutorial());
    pilot_->dialogue.Resume(d.player.tutorialStep);
    for (std::size_t i = 0; i < players_.size(); ++i) {
        if (static_cast<int>(i) == focus_) continue;
        PlayerState& other = players_[i];
        other.id = "local-" + std::to_string(fleet_[i].id);
        other.name = "Piloto " + std::to_string(fleet_[i].id);
        other.known = pilot_->known;
        other.visited = pilot_->visited;
        other.scanned = pilot_->scanned;
        other.cursorUsed = other.analysisUsed = true;
    }
    // Una nave sin dueño guardado es de quien la lleva ahora.
    for (std::size_t i = 0; i < fleet_.size(); ++i)
        if (fleet_[i].owner.empty()) fleet_[i].owner = players_[i].id;
    // Todas empiezan en la burbuja de quien carga, con su reloj; las que esten en otro sistema se
    // separan ahora, cada una con el reloj con que se guardo.
    for (Bubble& b : bubbles_) {
        b.active = &b == bubble_;
        b.system = -1;
        b.projectiles.clear();
        b.lostPieces.clear();
        b.wrecks.clear();
    }
    const int home = vessel_->bubble;
    for (Vessel& v : fleet_) v.bubble = home;
    bubble_->system = fleet_.size() > 1 ? eps::NearestSystem(w, vessel_->ship.position) : -1;
    bubble_->simTime = mine->clock;
    Regroup();
    for (std::size_t i = 0; i < fleet_.size(); ++i) {
        Bubble& b = bubbles_[static_cast<std::size_t>(fleet_[i].bubble)];
        if (CountIn(fleet_[i].bubble) == 1) b.simTime = d.world.ships[i].clock;
    }
    UsePlayer(focusPlayer_);

    // Las que se guardaron perdidas reaparecen ahora.
    for (std::size_t i = 0; i < d.world.ships.size(); ++i) {
        if (!d.world.ships[i].lost) continue;
        Use(static_cast<int>(i));
        if (ModeInfo(world_.mode).permadeath && static_cast<int>(i) == focus_) ResetCampaign();
        else Respawn();
    }
    UsePlayer(focusPlayer_);
    return true;
}

// Deja la nave en curso como dice el guardado.
void GameSession::RestoreVessel(const ShipSave& v) {
    const World& w = engine_->GetWorld();
    vessel_->id = v.id;
    vessel_->rules = rules_.ship;  // la clase no va en el guardado: todas salen de la de serie
    vessel_->ship = v.ship;
    vessel_->ship.position = v.absolutePosition - w.origin;
    vessel_->ship.aim = vessel_->ship.orientation;
    vessel_->ship.angularRate = {};
    if (vessel_->ship.weapons.empty()) vessel_->ship.weapons = DefaultWeapons(vessel_->rules);
    vessel_->ship.loadout.starter = false;  // lo montado es lo que dice la partida
    RefitToDesign();  // modulos y piezas a la nave cargada; sus torretas salen de los modulos
    // Lo demas empieza de cero: los drones en sus bahias, sin pista del escaner, sin ruta.
    vessel_->phase = GamePhase::Flying;
    if (v.orbitKind != 0) {
        TargetRef orbit;
        orbit.kind = static_cast<Kind>(v.orbitKind);
        orbit.system = v.orbitSystem;
        orbit.index = v.orbitIndex;
        vessel_->orbiting = orbit;
        vessel_->orbitOffset = v.orbitOffset;
        vessel_->orbitNormal = v.orbitNormal;
        vessel_->orbitRate = v.orbitRate;
    }
    vessel_->dockPhase = v.docked && vessel_->orbiting && vessel_->orbiting->kind == Kind::Station ? DockPhase::Docked : DockPhase::None;
    vessel_->homeStation = v.homeStation;
    vessel_->owner = v.owner;  // vacio: Restore pone a quien la lleva
    vessel_->commander = v.commander;
    vessel_->delegate = v.delegate;
    vessel_->commandOffer.clear();
    vessel_->subcaptain = v.subcaptain ? *v.subcaptain : VesselSubcaptain(world_.seed, v.id);
    vessel_->supplies = v.supplies ? std::max(*v.supplies, 0.0) : SupplyReserve(rules_.supplies);
    vessel_->suppliesWarned = 0;
    vessel_->nearestSystem = eps::NearestSystem(w, vessel_->ship.position);
    if (v.away) vessel_->phase = GamePhase::Away;  // su jugador no estaba: sigue fuera hasta que entre
}

void GameSession::ContinueAfterDefeat() {
    if (vessel_->phase != GamePhase::GameOver) return;
    if (ModeInfo(world_.mode).permadeath) {
        vessel_->phase = GamePhase::Flying;
        vessel_->wreckAge = 0;
        ResetCampaign();
        return;
    }
    Respawn();
}

// Tras perder la nave, fuera del modo realista. El mundo no vuelve atras: estaciones, anomalias, reloj
// y lo descubierto siguen como estan, porque puede haber mas naves en el (docs/multijugador.md). La
// nave reaparece reparada y atracada en la ultima estacion propia donde atraco, o en el punto de
// partida si no atraco en ninguna, y pierde la parte de la bodega que diga el modo. Lo que llevaba
// montado y se perdio en combate, se queda perdido.
void GameSession::Respawn() {
    const GameMode& mode = ModeInfo(world_.mode);
    ShipState& s = vessel_->ship;
    s.speed = 0;
    s.velocity = {};
    s.warpSpeed = 0;
    s.holding = true;
    s.throttle = 0;
    s.warpCharge = 0;
    s.angularRate = {};
    s.aim = s.orientation;
    s.hull = vessel_->rules.hull;
    s.zones = IntactHull();
    std::fill(s.pieces.begin(), s.pieces.end(), 1.0);
    SyncModuleWeapons();  // las torretas de las piezas repuestas vuelven a contar
    s.energy = vessel_->rules.energy;
    s.antimatter = std::max(s.antimatter, vessel_->rules.startAntimatter);  // que pueda volver a salir
    s.defense.heat = 0.0;
    // Los emisores ya estan en el motor; la bodega es lo que se pierde.
    if (mode.cargoLoss > 0.0) {
        for (const Resource r : {Resource::Metal, Resource::Silicate, Resource::Ice, Resource::Gas, Resource::StellarMatter}) s.cargo.Add(r, -s.cargo.Get(r) * mode.cargoLoss);
    }
    vessel_->phase = GamePhase::Flying;
    vessel_->wreckAge = 0;
    vessel_->failedZone = -1;
    vessel_->zoneHeat = {};
    vessel_->hullHits.clear();
    vessel_->frame = {};
    vessel_->autopilot.reset();
    vessel_->orbiting.reset();
    vessel_->tracking.reset();
    vessel_->dockPhase = DockPhase::None;
    vessel_->dockWanted = -1;
    vessel_->exploring = -1;
    vessel_->drones.clear();
    vessel_->droneSite.reset();
    vessel_->droneYield = 0.0;
    vessel_->supplies = SupplyReserve(rules_.supplies);  // la nave vuelve repuesta
    vessel_->suppliesWarned = 0;
    CancelScan();
    CancelSilhouetteFocus();
    BoardAll();
    bubble_->lostPieces.clear();
    bubble_->wrecks.clear();
    bubble_->projectiles.clear();

    const Station* home = world_.stations.Find(vessel_->homeStation);
    PlaceInSystem(home ? home->site.system : 0);
    vessel_->respawnPending = home != nullptr;
    if (!home) Say("De vuelta en el punto de partida: no hay estación propia en la que hayas atracado.");
    else if (!FinishRespawn()) Say("De vuelta en el sistema de " + home->name + ".");
}

// Atraca la nave que reaparece en su estacion. Si el sistema de la estacion aun no esta cargado, no
// puede: Step lo vuelve a intentar hasta que lo este.
bool GameSession::FinishRespawn() {
    const Station* home = world_.stations.Find(vessel_->homeStation);
    if (!home || vessel_->phase != GamePhase::Flying) {
        vessel_->respawnPending = false;
        return false;
    }
    const TargetRef ref{Kind::Station, home->site.system, home->id};
    const std::optional<TargetInfo> info = Resolve(ref);
    if (!info) return false;
    vessel_->respawnPending = false;
    JumpTo(ref, info->arrival);
    Dock(ref, true);
    Say("De vuelta en " + home->name + ".");
    return true;
}

// Modo realista: no queda nada. Nave nueva, sin estaciones, y las anomalias vuelven a su sitio.
void GameSession::ResetCampaign() {
    const World& w = engine_->GetWorld();
    vessel_->ship = MakeShip(rules_, vessel_->rules);
    bubble_->lostPieces.clear();
    bubble_->wrecks.clear();
    vessel_->hullHits.clear();
    vessel_->failedZone = -1;
    vessel_->zoneHeat = {};
    world_.stations = StationNetwork(rules_.stations);
    world_.anomalies = GenerateAnomalies(w.extents, rules_.anomalies, world_.seed);
    vessel_->echo = {};
    vessel_->echoTarget = -1;
    world_.species = SpeciesState{};
    ResizeSpecies(world_.species, w.extents.size());
    vessel_->drones.clear();
    vessel_->droneSite.reset();
    vessel_->droneYield = 0.0;
    bubble_->projectiles.clear();
    pilot_->kills = 0;
    pilot_->collected = 0;
    pilot_->sheet = {};
    pilot_->needs = {};
    pilot_->activity = Activity::None;
    pilot_->warned = {};
    vessel_->supplies = SupplyReserve(rules_.supplies);
    vessel_->suppliesWarned = 0;
    vessel_->commander = CommandHolder::Owner;
    vessel_->delegate.clear();
    vessel_->commandOffer.clear();
    pilot_->known.assign(pilot_->known.size(), 0);
    pilot_->known[0] = 1;
    pilot_->visited = pilot_->known;
    pilot_->scanned.clear();
    PlaceAtStart();
    vessel_->autopilot.reset();
    vessel_->orbiting.reset();
    vessel_->dockPhase = DockPhase::None;
    BoardAll();
    vessel_->exploring = -1;
    vessel_->homeStation = -1;
    vessel_->respawnPending = false;
    Say("Otra tripulación, otro intento.");
}

// Anota una nave muerta para que se dibuje como se rompe. No decide nada de la partida: la semilla
// sale de fx, y los restos de una misma nave no se apilan.
void GameSession::RecordWreck(Wreck wreck) {
    std::vector<Wreck>& all = bubble_->wrecks;
    if (wreck.vessel >= 0) all.erase(std::remove_if(all.begin(), all.end(), [&](const Wreck& w) { return w.vessel == wreck.vessel; }), all.end());
    wreck.id = bubble_->nextWreck++;
    wreck.seed = static_cast<std::uint32_t>(bubble_->fx());
    wreck.age = 0;
    const double spin = Length(wreck.angular);
    if (spin > rules_.destruction.maxSpin) wreck.angular = wreck.angular * (rules_.destruction.maxSpin / spin);
    all.push_back(wreck);
    const std::size_t most = static_cast<std::size_t>(std::max(rules_.destruction.maxWrecks, 1));
    if (all.size() > most) all.erase(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(all.size() - most));
}

// Las anomalias sin casco se retiran del mundo; antes queda anotado como murio cada una.
void GameSession::ReapAnomalies() {
    for (const Anomaly& a : world_.anomalies) {
        if (a.maxHull <= 0.0 || a.hull > 0.0) continue;
        Wreck wreck;
        wreck.model = AlienModelOf(a);
        if (wreck.model < 0) continue;  // sin maqueta por piezas (un planeta coraza)
        wreck.absolute = AnomalyPosition(a) + engine_->GetWorld().origin;
        wreck.velocity = a.velocity;
        wreck.orientation = Quatd::FromAxisAngle({0, 1, 0}, static_cast<double>(a.yaw));
        const ZoneLayout* layout = ZonesOf(a);
        // Revienta desde el ultimo golpe del jugador, si fue el quien la mato; si no, desde su nucleo.
        if (pilot_->lastStrike.anomaly == a.id && pilot_->strikeAge < 1.0) wreck.origin = pilot_->lastStrike.point;
        else if (layout) wreck.origin = layout->centers[static_cast<std::size_t>(HullZone::Core)];
        wreck.zones = a.zones;
        wreck.size = layout ? Length(layout->extent) * 0.001 : a.radius;
        RecordWreck(wreck);
    }
    world_.anomalies.erase(std::remove_if(world_.anomalies.begin(), world_.anomalies.end(), [](const Anomaly& a) { return a.maxHull > 0.0 && a.hull <= 0.0; }), world_.anomalies.end());
}

void GameSession::LoseShip() {
    {
        // Como muere, para dibujarlo: desde la zona roja que ha fallado o, si no, desde el nucleo.
        Wreck wreck;
        wreck.vessel = vessel_->id;
        wreck.absolute = vessel_->ship.position + engine_->GetWorld().origin;
        wreck.orientation = vessel_->ship.orientation;
        wreck.angular = vessel_->ship.angularRate;
        const int from = vessel_->failedZone >= 0 ? vessel_->failedZone : static_cast<int>(HullZone::Core);
        wreck.origin = CustomZoneLayout() ? CustomZoneLayout()->centers[static_cast<std::size_t>(from)] : ZoneInfo(from).center;
        wreck.zones = vessel_->ship.zones;
        wreck.size = vessel_->rules.radius;
        RecordWreck(wreck);
    }
    vessel_->phase = GamePhase::Exploding;
    vessel_->wreckAge = 0;
    vessel_->wreckPosition = vessel_->ship.position;
    vessel_->autopilot.reset();
    vessel_->tracking.reset();
    vessel_->orbiting.reset();
    vessel_->dockPhase = DockPhase::None;
    vessel_->dockWanted = -1;
    BoardAll();
    vessel_->exploring = -1;
    CancelScan();
    CancelSilhouetteFocus();
    vessel_->ship.speed = 0;
    vessel_->ship.velocity = {};
    vessel_->ship.warpSpeed = 0;
    vessel_->ship.throttle = 0;
    Say(vessel_->lossReason.empty() ? "Casco destruido." : vessel_->lossReason);
    if (ModeInfo(world_.mode).permadeath) saveLost_ = true;
}

bool GameSession::JumpTo(const TargetRef& target, double distance) {
    const std::optional<TargetInfo> info = Resolve(target);
    if (!info) return false;
    const Vec3d away = Length(vessel_->ship.position - info->position) > 1.0 ? Normalize(vessel_->ship.position - info->position) : Vec3d{0, 0, -1};
    vessel_->ship.position = info->position + away * distance;
    vessel_->autopilot.reset();
    vessel_->dockPhase = DockPhase::None;
    const Vec3d look = away * -1.0;
    FaceTo(vessel_->ship, look);
    vessel_->ship.moveDirection = look;
    vessel_->ship.warpHeading = look;
    EnterOrbit(target, *info, distance);
    return true;
}

void GameSession::Steer(const ShipControls& c, double realSeconds) {
    if (!vessel_->autopilot && (c.turnYaw != 0.0f || c.turnPitch != 0.0f || c.turnRoll != 0.0f)) {
        // Sobre los ejes de la camara: lo que se ve a la derecha queda a la derecha, sin importar
        // desde donde se mire la nave ni como este girada.
        const Quatd turn = Quatd::FromAxisAngle({0, 1, 0}, static_cast<double>(c.turnYaw)) * Quatd::FromAxisAngle({1, 0, 0}, -static_cast<double>(c.turnPitch)) * Quatd::FromAxisAngle({0, 0, 1}, -static_cast<double>(c.turnRoll));
        vessel_->ship.aim = (vessel_->ship.aim * c.view * turn * c.view.Conjugate()).Normalized();
        LimitAim(vessel_->ship, vessel_->rules.aimLead);
    }
    vessel_->ship.throttle = std::clamp(vessel_->ship.throttle + c.throttleChange * realSeconds, -1.0, 1.0);
    if (c.manualBrake) HoldPosition();
}

void GameSession::HoldPosition() {
    vessel_->ship.throttle = 0.0;
    vessel_->ship.holding = true;
    if (vessel_->autopilot) CancelAutopilot();
}

double GameSession::ObjectMass(const Body& b) const {
    const World& w = engine_->GetWorld();
    if (b.isStar) return w.systems[static_cast<std::size_t>(b.system)]->StarAt(b.member).mass;
    const BodyData* data = BodyInfo(w, b);
    return data ? data->mass : 0.0;
}

// Una luna va con su planeta, y este con su estrella.
Vec3d GameSession::WorldVelocity(const Body& b) const {
    const World& w = engine_->GetWorld();
    Vec3d velocity = BodyVelocity(w, b, bubble_->simTime);
    if (b.parent >= 0) velocity += BodyVelocity(w, w.bodies[static_cast<std::size_t>(b.parent)], bubble_->simTime);
    return velocity;
}

void GameSession::RefreshFrame(LocalFrame& f) const {
    const World& w = engine_->GetWorld();
    if (f.body >= 0) {
        const Body& b = w.bodies[static_cast<std::size_t>(f.body)];
        if (!Alive(b)) {
            f = {};
            return;
        }
        f.position = w.scene.WorldPosition(b.node);
        f.velocity = WorldVelocity(b);
    } else if (f.belt >= 0) {
        const AsteroidBelt& belt = w.belts[static_cast<std::size_t>(f.belt)];
        const AsteroidFamily& family = belt.families[static_cast<std::size_t>(f.family)];
        f.position = FamilyPosition(w.scene, belt, family, bubble_->simTime);
        f.velocity = family.fixed ? Vec3d{} : w.scene.World(belt.parent).TransformDirection(OrbitVelocity(family.orbit, bubble_->simTime));
    }
}

// Conica por tramos: dentro de la zona de influencia de un cuerpo solo cuenta su gravedad, y la
// nave se mueve respecto a el. Asi una nave quieta junto a un planeta viaja con el planeta, sin
// tener que perseguirlo, y al cruzar de una zona a otra su velocidad real no cambia.
void GameSession::UpdateFrame() {
    const World& w = engine_->GetWorld();
    const std::size_t system = static_cast<std::size_t>(vessel_->nearestSystem);
    const SystemState& state = w.state[system];
    LocalFrame best;
    best.reach = 1.0e300;

    if (state.loaded) {
        for (const int index : state.bodies) {
            const Body& b = w.bodies[static_cast<std::size_t>(index)];
            if (!Alive(b) || b.kind == PlanetClass::Belt) continue;
            const double mass = ObjectMass(b);
            if (mass <= 0.0) continue;
            const Vec3d center = w.scene.WorldPosition(b.node);
            const Body* host = b.parent >= 0 ? &w.bodies[static_cast<std::size_t>(b.parent)] : (state.starBody >= 0 ? &w.bodies[static_cast<std::size_t>(state.starBody)] : nullptr);
            if (!host || !Alive(*host)) continue;
            const double hostMass = ObjectMass(*host);
            const double reach = std::max(Length(center - w.scene.WorldPosition(host->node)) * std::pow(mass / std::max(hostMass, 1.0), 0.4), b.radius * 5.0);
            if (b.kind == PlanetClass::Asteroid || b.kind == PlanetClass::Comet) continue;  // apenas atraen
            if (Length(vessel_->ship.position - center) >= reach || reach >= best.reach) continue;
            best = {};
            best.body = index;
            best.mu = kGravity * mass;
            best.radius = b.radius;
            best.reach = reach;
        }
    }
    if (best.body < 0) {
        // Un cumulo de asteroides no atrae, pero la nave debe poder viajar con el.
        for (std::size_t bi = 0; bi < w.belts.size() && best.belt < 0; ++bi) {
            const AsteroidBelt& belt = w.belts[bi];
            if (!belt.used || belt.parent == kNoNode) continue;
            const double fromCenter = Length(vessel_->ship.position - w.scene.WorldPosition(belt.parent));
            if (fromCenter > belt.outer * 1.4 + 1000.0) continue;
            for (std::size_t f = 0; f < belt.families.size(); ++f) {
                const AsteroidFamily& family = belt.families[f];
                if (Length(vessel_->ship.position - FamilyPosition(w.scene, belt, family, bubble_->simTime)) < family.radius * 1.3) {
                    best = {};
                    best.belt = static_cast<int>(bi);
                    best.family = static_cast<int>(f);
                    best.radius = family.radius;
                    best.reach = family.radius * 1.3;
                    break;
                }
            }
        }
    }
    if (best.body < 0 && best.belt < 0) {
        best = {};
        double nearest = w.extents[system] * 3.0;
        for (const int index : state.starBodies) {
            const Body& b = w.bodies[static_cast<std::size_t>(index)];
            const double distance = Length(vessel_->ship.position - w.scene.WorldPosition(b.node));
            if (distance >= nearest) continue;
            nearest = distance;
            best.body = index;
            best.mu = kGravity * ObjectMass(b);
            best.radius = b.radius;
            best.reach = w.extents[system] * 3.0;
        }
    }
    RefreshFrame(best);

    // La velocidad real se conserva: solo cambia respecto a quien se mide.
    if (best.body != vessel_->frame.body || best.belt != vessel_->frame.belt || best.family != vessel_->frame.family) vessel_->ship.velocity += vessel_->frame.velocity - best.velocity;
    vessel_->frame = best;
}

std::string GameSession::DominantName() const {
    const World& w = engine_->GetWorld();
    if (vessel_->frame.body >= 0) return w.bodies[static_cast<std::size_t>(vessel_->frame.body)].name;
    if (vessel_->frame.belt >= 0) return w.beltInfo[static_cast<std::size_t>(vessel_->frame.belt)].name;
    return "";
}

// Radio de Schwarzschild entre distancia: mide cuanto se frena el tiempo en un pozo gravitatorio.
double GameSession::GravityWell() const {
    if (vessel_->frame.body < 0 || vessel_->frame.mu <= 0.0) return 0.0;
    const World& w = engine_->GetWorld();
    const Body& b = w.bodies[static_cast<std::size_t>(vessel_->frame.body)];
    const double radius = std::max(Length(vessel_->ship.position - vessel_->frame.position), b.radius);
    const double rs = 2.0 * vessel_->frame.mu / (kLightSpeed * kLightSpeed);
    const bool hole = b.isStar && w.systems[static_cast<std::size_t>(b.system)]->StarAt(b.member).kind == StarClass::BlackHole;
    return rs * (hole ? 1.0 : rules_.world.gravityBoost) / radius;
}

double GameSession::OrbitMu(const TargetRef& target) const {
    const World& w = engine_->GetWorld();
    if (target.kind == Kind::Planet) {
        if (const Body* body = FindPlanet(w, target.system, target.index)) return kGravity * ObjectMass(*body);
    } else if (target.kind == Kind::Star) {
        return kGravity * w.systems[static_cast<std::size_t>(target.system)]->StarAt(target.index).mass;
    }
    return 0.0;
}

// Orbita circular asistida: la nave da vueltas sola, sin gastar nada y sin decaer.
void GameSession::EnterOrbit(const TargetRef& target, const TargetInfo& info, double radius) {
    const Vec3d offset = vessel_->ship.position - info.position;
    const double distance = Length(offset);
    const Vec3d side = distance > 1.0 ? offset * (1.0 / distance) : Vec3d{0, 0, -1};
    Vec3d normal = Cross(side, vessel_->ship.velocity + vessel_->ship.warpHeading * 0.001);
    if (Length(normal) < 1e-6) normal = Cross(side, Heading(vessel_->ship));
    if (Length(normal) < 1e-6) normal = Cross(side, std::abs(side.y) < 0.9 ? Vec3d{0, 1, 0} : Vec3d{1, 0, 0});
    vessel_->orbitNormal = Normalize(normal);
    vessel_->orbitOffset = side * radius;
    const double mu = OrbitMu(target);
    vessel_->orbitRate = mu > 0.0 ? std::sqrt(mu / (radius * radius * radius)) : 0.0;
    vessel_->orbiting = target;
    vessel_->autopilot.reset();
    vessel_->routePhase = RoutePhase::None;
    vessel_->ship.velocity = {};
    vessel_->ship.warpSpeed = 0;
    vessel_->ship.warpCharge = 0;
    vessel_->ship.throttle = 0;
    vessel_->ship.holding = false;
    vessel_->ship.mode = DriveMode::Impulse;
    vessel_->ship.speed = vessel_->orbitRate * radius;
}

// Al encender el motor sale con la velocidad que llevaba en la orbita.
void GameSession::LeaveOrbit() {
    const TargetRef orbit = *vessel_->orbiting;
    if (const std::optional<TargetInfo> info = Resolve(*vessel_->orbiting)) {
        const Vec3d tangent = Cross(vessel_->orbitNormal, vessel_->orbitOffset) * vessel_->orbitRate;
        vessel_->ship.velocity = tangent + info->velocity - vessel_->frame.velocity;
    }
    // Junto a una estacion que la lleva consigo, sale quieta respecto a ella: si conservase la velocidad
    // de la orbita, la estacion se le escaparia al tocar el mando.
    vessel_->orbiting.reset();
    if (const std::optional<TargetRef> carrier = CarrierFrame())
        if (const std::optional<TargetInfo> near = Resolve(*carrier)) vessel_->ship.velocity = CarrierMatch(*carrier, *near);
    vessel_->orbiting = orbit;
    // Recien soltada, la proa aun toca la escotilla: esa estacion no choca hasta que se aparte.
    if (vessel_->dockPhase != DockPhase::None && vessel_->orbiting->kind == Kind::Station) vessel_->undockGrace = vessel_->orbiting->index;
    vessel_->orbiting.reset();
    vessel_->ship.holding = false;
    if (vessel_->dockPhase != DockPhase::None) Say("Amarras sueltas.");
    vessel_->dockPhase = DockPhase::None;
}

// ---- Atraque ---------------------------------------------------------------------------------

const Station* GameSession::DockedStation() const {
    return vessel_->dockPhase != DockPhase::None && vessel_->orbiting && vessel_->orbiting->kind == Kind::Station ? world_.stations.Find(vessel_->orbiting->index) : nullptr;
}

bool GameSession::Dock(const TargetRef& target, bool instant) {
    if (vessel_->phase != GamePhase::Flying || AnyOnFoot()) return false;
    if (target.kind != Kind::Station || !world_.stations.Find(target.index) || !Resolve(target)) {
        Say("Solo se puede atracar en una estación propia.");
        return false;
    }
    if (vessel_->orbiting && *vessel_->orbiting == target && vessel_->dockPhase != DockPhase::None) return true;
    if (InRange(target, vessel_->rules.interactRange) && vessel_->ship.warpSpeed <= rules_.drive.impulseSpeed) {
        BeginDock(target);
        if (instant) {
            const Station* s = world_.stations.Find(target.index);
            vessel_->orbitOffset = DockGoal(*s);
            vessel_->ship.orientation = vessel_->ship.aim = DockAttitude(*s);
            vessel_->ship.angularRate = {};
            vessel_->dockPhase = DockPhase::Docked;
        }
        return true;
    }
    vessel_->dockWanted = target.index;
    if (SetAutopilot(target)) return true;
    vessel_->dockWanted = -1;
    return false;
}

void GameSession::BeginDock(const TargetRef& target) {
    const std::optional<TargetInfo> info = Resolve(target);
    if (!info) return;
    vessel_->autopilot.reset();
    vessel_->exploring = -1;
    CancelScan();
    CancelSilhouetteFocus();
    EnterOrbit(target, *info, std::max(Length(vessel_->ship.position - info->position), info->radius + vessel_->rules.bow));
    vessel_->orbitRate = 0.0;
    vessel_->dockedAge = 0.0;
    vessel_->dockPhase = DockPhase::Approaching;
    vessel_->dockWanted = -1;
    Say("Haz de atraque enganchado.");
}

void GameSession::Undock() {
    if (AnyOnFoot()) return Say("Hay tripulación a pie en la estación: la nave no suelta amarras.");
    if (vessel_->dockPhase == DockPhase::None || !vessel_->orbiting) return;
    LeaveOrbit();
}

// El haz acerca la nave sin que importe lo que lleve: no se puede rebotar ni pasar de largo. Primero
// la rodea, sin atravesarla, hasta ponerla frente a la escotilla; despues la mete en linea recta,
// con la proa por delante. Atracada, la sigue aunque la estacion gire.
void GameSession::StepDock(double realSeconds) {
    if (vessel_->dockPhase == DockPhase::None) return;
    const Station* s = DockedStation();
    if (!s || !StationVisible(*s)) return;
    const DockPort port = Port(*s);
    const Vec3d goal = DockGoal(*s);
    // De costado: el haz la gira hasta que su compuerta de estribor mira a la escotilla.
    vessel_->ship.aim = DockAttitude(*s);
    if (vessel_->dockPhase == DockPhase::Docked) {
        vessel_->orbitOffset = goal;
        vessel_->ship.orientation = vessel_->ship.aim;
        vessel_->ship.angularRate = {};
        vessel_->dockedAge += realSeconds;
        return;
    }
    const double keep = std::exp(-realSeconds / vessel_->rules.dockTime);
    const Vec3d corridor = goal + port.normal * vessel_->rules.dockCorridor;
    const Vec3d fromGoal = vessel_->orbitOffset - goal;
    const double along = Dot(fromGoal, port.normal);
    const double aside = Length(fromGoal - port.normal * along);
    if (along > -0.01 && aside < 0.03) {
        // En el pasillo: recta hacia la escotilla.
        vessel_->orbitOffset = goal + fromGoal * keep;
    } else {
        // Alrededor: el angulo y la altura bajan a la vez, sin pasar nunca mas cerca que el pasillo.
        const double radius = Length(vessel_->orbitOffset), target = Length(corridor);
        const Vec3d from = vessel_->orbitOffset * (1.0 / std::max(radius, 1e-9)), to = Normalize(corridor);
        const double angle = std::acos(std::clamp(Dot(from, to), -1.0, 1.0));
        Vec3d axis = Cross(from, to);
        if (Length(axis) < 1e-9) axis = Cross(from, std::abs(from.y) < 0.9 ? Vec3d{0, 1, 0} : Vec3d{1, 0, 0});
        const double turn = angle < 0.002 ? angle : angle * (1.0 - keep);
        const Vec3d direction = Quatd::FromAxisAngle(Normalize(axis), turn).ToMatrix().TransformDirection(from);
        const double reach = target + (radius - target) * keep;
        vessel_->orbitOffset = angle < 0.002 && std::abs(reach - target) < 0.01 ? corridor : direction * std::max(reach, std::min(radius, target));
    }
    if (Length(vessel_->orbitOffset - goal) > 0.01) return;
    vessel_->orbitOffset = goal;
    vessel_->dockPhase = DockPhase::Docked;
    Say("Atracada en " + s->name + ".");
    saveWanted_ = true;
}

// Junto a una estacion la nave no corre: cuanto mas cerca, mas se le recorta la velocidad respecto a
// ella. Sin mando, los estabilizadores frenan la deriva: se queda a su lado en vez de alejarse.
void GameSession::LimitNearStations(double realSeconds) {
    const ShipRules& r = vessel_->rules;
    for (const Station& s : world_.stations.All()) {
        if (s.site.system != vessel_->nearestSystem || !StationVisible(s)) continue;
        const Vec3d at = StationPosition(s);
        const double distance = Length(at - vessel_->ship.position);
        if (distance > rules_.world.stationNear) continue;
        const std::optional<TargetInfo> info = Resolve({Kind::Station, s.site.system, s.id});
        if (!info) continue;
        const Vec3d matched = info->velocity - vessel_->frame.velocity;
        Vec3d relative = vessel_->ship.velocity - matched;
        // En la zona de atraque, casi parada; mas lejos, acercarse va despacio y alejarse, menos.
        const bool closing = Dot(relative, at - vessel_->ship.position) > 0.0;
        const bool zone = distance < r.dockZone;
        const double top = StationTop(distance, closing);
        if (!vessel_->approach || distance < vessel_->approach->distance) vessel_->approach = ApproachInfo{s.name, distance, top, zone};
        if (vessel_->ship.throttle == 0.0) relative = relative * std::exp(-realSeconds / vessel_->rules.driftDamping);
        const double speed = Length(relative);
        vessel_->ship.velocity = matched + (speed > top ? relative * (top / speed) : relative);
        vessel_->ship.warpSpeed = std::min(vessel_->ship.warpSpeed, top);
    }
}

// Los topes se piensan en segundos reales, que es lo que ve el jugador: el tiempo se frena al
// acercarse (UpdateFocus), y sin esto la nave se arrastraria. Al lado va a tiempo real y mandan los
// propulsores finos. Devuelve km/s simulados.
double GameSession::StationTop(double distance, bool closing) const {
    const ShipRules& r = vessel_->rules;
    const double rate = std::max(world_.timeScale * bubble_->timeFocus, 1e-6);
    double real = 0.0;  // km por segundo real
    if (distance < r.maneuverRange) real = closing ? std::max(distance / r.maneuverTime, r.maneuverMinimum) : std::max(distance / r.maneuverLeave, r.maneuverLeaveMinimum);
    else real = distance / (closing ? r.approachTime : r.recedeTime);
    return real / rate;
}

std::optional<TargetRef> GameSession::CarrierFrame() const {
    if (vessel_->autopilot) return std::nullopt;
    const int own = StationFrame();
    if (own >= 0) return TargetRef{Kind::Station, vessel_->nearestSystem, own};
    std::optional<TargetRef> best;
    double nearest = rules_.world.stationCarry;
    for (const Anomaly& a : world_.anomalies) {
        if (a.kind != AnomalyKind::AlienStation || a.system != vessel_->nearestSystem) continue;
        if (a.maxHull > 0.0 && a.hull <= 0.0) continue;
        const double distance = Length(AnomalyPosition(a) - vessel_->ship.position);
        if (distance < nearest) {
            nearest = distance;
            best = TargetRef{Kind::Anomaly, a.system, a.id};
        }
    }
    return best;
}

Vec3d GameSession::CarrierMatch(const TargetRef& carrier, const TargetInfo& info) const {
    return carrier.kind == Kind::Station ? info.velocity - vessel_->frame.velocity : Vec3d{};
}

int GameSession::StationFrame() const {
    int best = -1;
    double nearest = rules_.world.stationNear;
    for (const Station& s : world_.stations.All()) {
        if (s.site.system != vessel_->nearestSystem || !StationVisible(s)) continue;
        // Una origami que aun se aparta de la nave no la lleva consigo: se iria con ella.
        if (s.kind == StationKind::Shipyard && ShipyardDeploy(s.deployAge).slide < 1.0) continue;
        const double distance = Length(StationPosition(s) - vessel_->ship.position);
        if (distance < nearest) {
            nearest = distance;
            best = s.id;
        }
    }
    return best;
}

// ---- A pie -----------------------------------------------------------------------------------

bool GameSession::Disembark() {
    const Station* s = DockedStation();
    if (!s || !Docked() || (pilot_->onFoot && !pilot_->aboard)) {
        Say("Hay que estar atracada para bajar.", Audience::Player);
        return false;
    }
    // La cubierta y su gente se montan cuando baja el primero; los demas bajan a la misma.
    if (!AnyOnFoot()) {
        bubble_->deckKind = s->kind;
        bubble_->deck = MakeDeck(bubble_->deckKind);
        bubble_->crew = MakeCrew(bubble_->deck, body_, rules_.foot.crew, bubble_->fx);
    }
    pilot_->avatar = {};
    pilot_->avatar.position = bubble_->deck.spawn;
    pilot_->avatar.yaw = 1.5707963;  // de espaldas a la esclusa
    pilot_->onFoot = true;
    pilot_->aboard = false;
    Say("A pie en " + s->name + ".", Audience::Player);
    return true;
}

// ---- Por dentro de la nave ----

const DeckPlan& GameSession::InteriorOf(int vessel) const {
    const ShipRules& r = fleet_[static_cast<std::size_t>(std::clamp(vessel, 0, static_cast<int>(fleet_.size()) - 1))].rules;
    const double length = ShipClassOf(r.classId, r.variant).length;
    const int key = static_cast<int>(r.classId) * 1000 + static_cast<int>(length * 50.0);  // tramos de 20 m
    auto found = interiors_.find(key);
    if (found == interiors_.end()) found = interiors_.emplace(key, MakeShipDeck(static_cast<int>(r.classId), length)).first;
    return found->second;
}

bool GameSession::WalkAboard() {
    if (pilot_->onFoot) return false;
    if (vessel_->phase != GamePhase::Flying) {
        Say("Con la nave así no se puede andar por dentro.", Audience::Player);
        return false;
    }
    const DeckPlan& deck = InteriorOf(IndexOf(*vessel_));
    pilot_->avatar = {};
    pilot_->avatar.position = deck.spawn;
    pilot_->avatar.yaw = 3.14159265;  // mirando a proa, al ventanal
    pilot_->onFoot = true;
    pilot_->aboard = true;
    pilot_->station = -1;
    pilot_->activity = Activity::None;
    Say("Te levantas de los mandos. La nave sigue con su rumbo.", Audience::Player);
    return true;
}

const DeckConsole* GameSession::NearConsole() const {
    if (!Aboard()) return nullptr;
    return ConsoleNear(Deck(), pilot_->avatar.position, rules_.foot.boardRange);
}

int GameSession::NearStation() const {
    if (!Aboard() || pilot_->station >= 0) return -1;
    constexpr double kReach = 1.6;  // m de la silla: los puestos estan a 3,3 m unos de otros
    const DeckPlan& deck = Deck();
    int best = -1;
    double nearest = kReach;
    for (std::size_t i = 0; i < deck.stations.size(); ++i) {
        const Vec3d to = deck.stations[i].position - pilot_->avatar.position;
        const double flat = std::hypot(to.x, to.z);
        if (std::abs(to.y) < 0.6 && flat < nearest) {
            nearest = flat;
            best = static_cast<int>(i);
        }
    }
    return best;
}

bool GameSession::NearAirlock() const {
    if (!Aboard() || !Docked()) return false;
    Vec3d to = Deck().airlock - pilot_->avatar.position;
    to.y = 0.0;
    return Length(to) <= rules_.foot.boardRange;
}

void GameSession::SetLook(int player, const AvatarLook& look) {
    if (player < 0 || player >= static_cast<int>(players_.size())) return;
    players_[static_cast<std::size_t>(player)].look = Sanitized(look);
}

bool GameSession::CanBoard() const {
    if (!pilot_->onFoot) return false;
    if (pilot_->aboard) return NearConsole() != nullptr || NearAirlock();
    Vec3d to = bubble_->deck.airlock - pilot_->avatar.position;
    to.y = 0.0;
    return Length(to) <= rules_.foot.boardRange;
}

const DeckPlan& GameSession::RingDeck() {
    static const DeckPlan ring = MakeRingDeck();
    return ring;
}

bool GameSession::Board(bool anywhere) {
    if (!pilot_->onFoot) return false;
    // Comiendo o durmiendo, E lo deja; ir a los mandos (anywhere) tambien, y sigue.
    if (pilot_->activity != Activity::None) {
        Say(pilot_->activity == Activity::Eating ? "Dejas la comida a medias." : "Te levantas de la cama.", Audience::Player);
        pilot_->activity = Activity::None;
        if (!anywhere) return true;
    }
    if (pilot_->aboard) {
        // Dentro de la nave: una consola ocupa su puesto; la esclusa, atracada, baja a la estacion. Sentado en un puesto
        // del puente, E levanta; junto a una silla libre de consola, se releva a su tripulante.
        if (pilot_->station >= 0 && anywhere) pilot_->station = -1;  // a los mandos desde donde sea: se levanta sin mas
        if (pilot_->inRing && anywhere) pilot_->inRing = false;      // y desde el anillo, igual
        if (pilot_->station >= 0) {
            const DeckStation& st = Deck().stations[static_cast<std::size_t>(pilot_->station)];
            pilot_->station = -1;
            // de pie, detras de la silla (en el lado del pasillo)
            pilot_->avatar.position = st.position - Vec3d{std::sin(st.face), 0.0, std::cos(st.face)} * 0.75 + Vec3d{0.0, 0.01, 0.0};
            pilot_->avatar.velocity = {};
            Say("Te levantas del puesto. Su tripulante volvera enseguida.", Audience::Player);
            return true;
        }
        const DeckConsole* console = NearConsole();
        if (!console && !anywhere) {
            if (const DeckSpot* spot = NearSpot(); spot && spot->kind == SpotKind::Elevator) {
                // El recorrido (Recorrido.h): del casco al vestibulo del anillo y de vuelta, ante el primer elevador.
                pilot_->inRing = !pilot_->inRing;
                pilot_->avatar.velocity = {};
                pilot_->avatar.pitch = 0.0;
                if (pilot_->inRing) {
                    pilot_->avatar.position = RingDeck().spawn + Vec3d{0.0, 0.01, 0.0};
                    pilot_->avatar.yaw = kRingArrivalYaw * std::numbers::pi / 180.0;
                    Say("El elevador te lleva al anillo, al vestibulo de tu apartamento.", Audience::Player);
                } else {
                    const Vec3d call = RouteElevatorCalls().front();
                    pilot_->avatar.position = call + Vec3d{0.0, 0.01, 0.0};
                    pilot_->avatar.yaw = std::numbers::pi;  // de espaldas al elevador, hacia el pasillo y el puente
                    Say("El elevador te devuelve al casco, junto al pasillo del puente.", Audience::Player);
                }
                return true;
            }
            if (const DeckSpot* spot = NearSpot()) return StartActivity(spot->kind == SpotKind::Meal ? Activity::Eating : Activity::Sleeping, false).ok;
            if (const int k = NearStation(); k >= 0) {
                for (const PlayerState& p : players_)
                    if (&p != pilot_ && p.onFoot && p.aboard && p.vessel == pilot_->vessel && p.station == k) {
                        Say("Ese puesto ya lo lleva otro.", Audience::Player);
                        return false;
                    }
                const DeckStation& st = Deck().stations[static_cast<std::size_t>(k)];
                pilot_->station = k;
                // los ojos a la altura de quien se sienta (unos 1,2 m), metido hacia el pupitre como la silla
                pilot_->avatar.position = st.position + Vec3d{std::sin(st.face), 0.0, std::cos(st.face)} * 0.3 - Vec3d{0.0, 0.45, 0.0};
                pilot_->avatar.yaw = st.face;
                pilot_->avatar.pitch = 0.0;
                pilot_->avatar.velocity = {};
                Say("Relevas al tripulante del puesto. E para levantarte.", Audience::Player);
                return true;
            }
        }
        if (!console && NearAirlock()) return Disembark();
        int me = focusPlayer_;  // quien da la orden: el jugador en curso
        for (std::size_t i = 0; i < players_.size(); ++i)
            if (&players_[i] == pilot_) me = static_cast<int>(i);
        if (!console && !anywhere) {
            Say("Acércate a una consola: pilotaje en el puente, armas a babor del puente, ingeniería junto al reactor.", Audience::Player);
            return false;
        }
        if (console && console->seat != static_cast<int>(Seat::Pilot)) {
            const Seat seat = static_cast<Seat>(console->seat);
            if ((pilot_->seats & SeatBit(seat)) == 0 && !TakeSeat(me, seat)) {
                Say("La consola de " + console->name + " ya la lleva otro.", Audience::Player);
                return false;
            }
            if (seat == Seat::Tactical) {
                // Artilleria: se sale a la vista de la nave, con sus armas y escudos a mano.
                pilot_->onFoot = false;
                pilot_->aboard = false;
                Say("En la consola de " + console->name + ": vista de nave. X para volver a andar.", Audience::Player);
                return true;
            }
            Say("En la consola de " + console->name + ".", Audience::Player);
            return true;  // se queda de pie junto a ella: el puesto es suyo
        }
        if (console && (pilot_->seats & SeatBit(Seat::Pilot)) == 0) TakeSeat(me, Seat::Pilot);
        pilot_->onFoot = false;
        pilot_->aboard = false;
        Say(console ? "A los mandos." : "De vuelta a tu puesto.", Audience::Player);
        return true;
    }
    if (!anywhere && !CanBoard()) {
        Say("La esclusa está lejos.", Audience::Player);
        return false;
    }
    pilot_->onFoot = false;
    if (!AnyOnFoot()) bubble_->crew.clear();  // la cubierta se recoge cuando sube el ultimo
    Say("De vuelta a bordo.", Audience::Player);
    return true;
}

// Alguien de la tripulacion de la nave en curso esta a pie en la estacion. Mientras sea asi, la nave no
// suelta amarras. Quien anda por dentro de la nave no cuenta: va con ella.
bool GameSession::AnyOnFoot() const {
    const int mine = IndexOf(*vessel_);
    for (const PlayerState& p : players_)
        if (p.vessel == mine && p.onFoot && !p.aboard) return true;
    return false;
}

bool GameSession::AnyWalking() const {
    const int mine = IndexOf(*vessel_);
    for (const PlayerState& p : players_)
        if (p.vessel == mine && p.onFoot) return true;
    return false;
}

// Todos a bordo, sin pasar por la esclusa: la nave se ha perdido o se ha quedado sin estacion.
void GameSession::BoardAll() {
    const int mine = IndexOf(*vessel_);
    bool any = false;
    for (PlayerState& p : players_) {
        if (p.vessel != mine || !p.onFoot) continue;
        any = any || !p.aboard;
        p.onFoot = false;
        p.aboard = false;
        p.inRing = false;
    }
    if (any) bubble_->crew.clear();
}

// Los que estan a pie andan cada uno con su mando; la gente de la estacion, una vez por paso.
void GameSession::StepCrewOnFoot(double realSeconds) {
    const int mine = IndexOf(*vessel_);
    for (PlayerState& p : players_) {
        if (p.vessel != mine || !p.onFoot) continue;
        if (p.activity == Activity::Sleeping) continue;  // acostado: ni mira ni anda
        p.avatar.yaw += p.footInput.yaw;
        p.avatar.pitch = std::clamp(p.avatar.pitch + p.footInput.pitch, -1.45, 1.45);
        if (p.station >= 0) {
            if (!p.aboard) p.station = -1;
            continue;  // sentado en un puesto: mira, pero no anda
        }
        // Comiendo no se anda, pero la gravedad sigue: quien empezo en el aire cae.
        const eps::HumanoidInput move = p.activity == Activity::None ? p.footInput.move : eps::HumanoidInput{};
        if (realSeconds > 0.0) StepHumanoid(p.avatar, move, DeckOf(p).area, body_, rules_.foot.gravity, realSeconds);
    }
    if (realSeconds <= 0.0 || !AnyOnFoot()) return;
    for (Person& p : bubble_->crew) StepPerson(p, bubble_->deck, body_, rules_.foot.gravity, realSeconds, bubble_->fx);
}

bool GameSession::EnterOrbitHere() {
    const World& w = engine_->GetWorld();
    if (vessel_->orbiting) return true;
    if (const std::optional<TargetRef> carrier = CarrierFrame())
        if (const std::optional<TargetInfo> near = Resolve(*carrier); near && Length(near->position - vessel_->ship.position) < rules_.world.stationCarry) {
            Say("Junto a " + near->name + " no se orbita: la estación lleva la nave consigo.");
            return false;
        }
    if (vessel_->frame.body < 0 || vessel_->ship.warpSpeed > rules_.drive.impulseSpeed) {
        Say("Aquí no hay nada que orbitar.");
        return false;
    }
    const Body& b = w.bodies[static_cast<std::size_t>(vessel_->frame.body)];
    TargetRef target;
    target.system = b.system;
    target.kind = b.isStar ? Kind::Star : Kind::Planet;
    target.index = b.isStar ? b.member : b.data;
    const std::optional<TargetInfo> info = Resolve(target);
    if (!info) return false;
    const double radius = Length(vessel_->ship.position - info->position);
    if (radius < b.radius * 1.05) {
        Say("Demasiado bajo para orbitar.");
        return false;
    }
    // Pasar a la velocidad circular cuesta energia.
    const double circular = std::sqrt(vessel_->frame.mu / radius);
    vessel_->ship.energy = std::max(vessel_->ship.energy - std::abs(circular - Length(vessel_->ship.velocity)) * 0.05, 0.0);
    EnterOrbit(target, *info, radius);
    Say("Órbita estable alrededor de " + info->name + ".");
    return true;
}

// La ruta: orientarse, formar la burbuja, viajar, frenar y entrar en orbita, rodeando lo que se
// cruce. Devuelve lo que debe hacer el motor en este paso.
DriveInput GameSession::FlyRoute(double seconds, Vec3d& wanted) {
    DriveInput order;
    const std::optional<TargetInfo> info = Resolve(*vessel_->autopilot);
    if (!info) {
        Say("Objetivo perdido.");
        vessel_->autopilot.reset();
        vessel_->routePhase = RoutePhase::None;
        return order;
    }
    const Vec3d toTarget = info->position - vessel_->ship.position;
    const double distance = Length(toTarget);
    const double remaining = distance - info->arrival;
    vessel_->routeDistance = remaining;
    if (remaining <= std::max(vessel_->ship.speed * seconds * 1.5, 3.0)) {
        const TargetRef arrived = *vessel_->autopilot;
        if (arrived.kind == Kind::Station && vessel_->dockWanted == arrived.index) {
            BeginDock(arrived);
            return order;
        }
        Say("En órbita de " + info->name + ".");
        EnterOrbit(arrived, *info, std::max(std::min(distance, info->arrival), info->radius * 1.05));
        return order;
    }

    Vec3d direction = toTarget * (1.0 / std::max(distance, 1e-6));
    const Vec3d matched = info->velocity - vessel_->frame.velocity;  // viaja con el objetivo: asi lo alcanza
    Vec3d carried = matched;
    // La burbuja reacciona con retraso, y fuera pasa mas tiempo que a bordo. Con este margen frena
    // sin pasarse nunca: cada factor e de distancia lleva unos segundos, pero llega entera.
    const double response = rules_.drive.warpBrake * 4.0 * vessel_->exteriorFactor;
    double warpLimit = remaining / std::max(response, seconds * 1.5);
    const double handling = 1.0 + vessel_->rules.handlingBonus * vessel_->ship.handlingTier;
    const double accel = rules_.drive.impulseAccel * handling;
    double cruise = std::min(rules_.drive.impulseSpeed, std::sqrt(2.0 * accel * std::max(remaining, 0.0)) * 0.8);

    // Lo primero que se cruce en el camino se rodea, por la tangente a una altura segura.
    const World& w = engine_->GetWorld();
    const Body* obstacle = nullptr;
    double nearest = remaining, shell = 0, open = 1.0e300;
    for (const Body& b : w.bodies) {
        if (!Alive(b) || b.kind == PlanetClass::Belt || b.radius < 50.0) continue;
        const Vec3d center = w.scene.WorldPosition(b.node);
        const Vec3d offset = vessel_->ship.position - center;
        const double safe = (b.isStar ? b.radius * vessel_->rules.heatReach : b.radius * vessel_->rules.clearance) + 100.0;
        open = std::min(open, Length(offset) - safe);  // cerca de una masa no se corre, aunque no estorbe
        if (Length(center - info->position) < 1.0) continue;
        const double along = -Dot(offset, direction);
        if (along <= 0.0 || along >= nearest) continue;
        if (Length(offset + direction * along) >= safe) continue;
        obstacle = &b;
        nearest = along;
        shell = safe;
    }
    bool rounding = false;
    warpLimit = std::min(warpLimit, std::max(open, 0.0) / std::max(response, seconds * 1.5) + rules_.drive.impulseSpeed);
    if (obstacle) {
        const Vec3d offset = vessel_->ship.position - w.scene.WorldPosition(obstacle->node);
        const double height = Length(offset);
        const Vec3d normal = offset * (1.0 / std::max(height, 1e-6));
        Vec3d side = direction - normal * Dot(direction, normal);
        if (Length(side) < 1e-3) side = Heading(vessel_->ship) - normal * Dot(Heading(vessel_->ship), normal);
        if (Length(side) < 1e-3) side = Cross(normal, std::abs(normal.y) < 0.9 ? Vec3d{0, 1, 0} : Vec3d{1, 0, 0});
        side = Normalize(side);
        if (height > shell) {
            const double sine = shell / height;
            direction = normal * -std::sqrt(1.0 - sine * sine) + side * sine;
        } else {
            direction = Normalize(side + normal * ((shell - height) / shell * 2.0));
        }
        // Tan despacio como haga falta para que el casco pueda trazar la curva.
        const double turn = vessel_->rules.turnRate * handling;
        const double curve = turn * shell / std::max(world_.timeScale * vessel_->exteriorFactor, 1.0);
        const double approach = std::max(height - shell, 0.0) / std::max(response, seconds * 1.5);
        warpLimit = std::min(warpLimit, approach + curve);
        cruise = std::min(cruise, approach + curve);
        carried = WorldVelocity(*obstacle) - vessel_->frame.velocity;
        rounding = height < shell * 3.0;
    }
    AimAt(vessel_->ship, direction);
    const bool aligned = AimError(vessel_->ship) <= kAlignedAngle * 3.0;
    const double facing = std::max(Dot(Heading(vessel_->ship), direction), 0.0);  // ya avanza mientras gira

    // Lejos, crucero. Entre estrellas, burbuja. Cerca, el motor normal.
    const bool bubble = remaining > kWarpRouteMin && !rounding;
    if (bubble) {
        const DriveMode curve = HyperUnlocked(vessel_->ship, rules_.drive) ? DriveMode::Hyper : DriveMode::Warp;
        const bool far = remaining > kCurveRouteMin;
        const bool curving = far && CanCurve(vessel_->ship, curve, rules_.drive);
        if (far && !curving && !vessel_->fuelWarned) {
            vessel_->fuelWarned = true;
            Say(HybridUnlocked(vessel_->ship) ?"Sin antimateria para la burbuja: la ruta sigue en crucero." : "Sin motor híbrido: la ruta sigue en crucero.");
        }
        vessel_->ship.mode = curving ? curve : DriveMode::Cruise;
        vessel_->ship.throttle = 1.0;
        // El crucero arranca al momento: hasta estar alineada, nada de correr hacia donde no toca.
        order.warpLimit = aligned ? std::max(warpLimit, 1.0) : 1.0;
        wanted = carried + direction * (vessel_->ship.warpSpeed > rules_.drive.impulseSpeed ? 0.0 : cruise * facing);
        vessel_->routePhase = !aligned ? RoutePhase::Aligning : vessel_->ship.warpSpeed > warpLimit * 1.02 ? RoutePhase::Braking : RoutePhase::Cruising;
    } else {
        vessel_->ship.mode = DriveMode::Impulse;
        vessel_->ship.throttle = 0.0;
        wanted = carried + direction * (cruise * facing);
        vessel_->routePhase = rounding ? RoutePhase::Rounding : !aligned ? RoutePhase::Aligning : RoutePhase::Braking;
    }
    order.wanted = &wanted;
    return order;
}

RouteReport GameSession::Route() const {
    RouteReport r;
    if (!vessel_->autopilot) return r;
    r.phase = vessel_->routePhase;
    r.distance = vessel_->routeDistance;
    if (const std::optional<TargetInfo> info = Resolve(*vessel_->autopilot)) r.target = info->name;
    const double rate = vessel_->ship.speed * world_.timeScale * vessel_->exteriorFactor;
    r.seconds = rate > 1.0 ? vessel_->routeDistance / rate : 0.0;
    return r;
}

// La orbita que lleva ahora: la que seguiria si apagase todo.
OrbitReport GameSession::OrbitNow() const {
    OrbitReport o;
    if (vessel_->orbiting) {
        const std::optional<TargetInfo> info = Resolve(*vessel_->orbiting);
        if (!info) return o;
        const double height = Length(vessel_->orbitOffset) - info->radius;
        o.valid = true;
        o.locked = true;
        o.body = info->name;
        o.periapsis = o.apoapsis = height;
        o.period = vessel_->orbitRate > 0.0 ? 2.0 * kPi / vessel_->orbitRate : 0.0;
        return o;
    }
    if (vessel_->frame.mu <= 0.0 || vessel_->ship.holding) return o;
    const Vec3d r = vessel_->ship.position - vessel_->frame.position;
    const double radius = Length(r), speed2 = Dot(vessel_->ship.velocity, vessel_->ship.velocity);
    const double energy = speed2 * 0.5 - vessel_->frame.mu / radius;
    const Vec3d h = Cross(r, vessel_->ship.velocity);
    const double p = Dot(h, h) / vessel_->frame.mu;
    o.valid = true;
    o.body = DominantName();
    if (energy >= 0.0) {
        o.escaping = true;
        return o;
    }
    const double a = -vessel_->frame.mu / (2.0 * energy);
    const double e = std::sqrt(std::max(1.0 - p / a, 0.0));
    o.periapsis = a * (1.0 - e) - vessel_->frame.radius;
    o.apoapsis = a * (1.0 + e) - vessel_->frame.radius;
    o.period = 2.0 * kPi * std::sqrt(a * a * a / vessel_->frame.mu);
    return o;
}

// Una explosion, un combate o un choque inminente no pueden pasar a 60 veces la velocidad real.
void GameSession::UpdateFocus(double realSeconds) {
    const World& w = engine_->GetWorld();
    double wanted = 1.0;
    if (AnyOnFoot()) {
        wanted = 1.0 / std::max(world_.timeScale, 1.0);  // una persona vive a tiempo real
    } else if (vessel_->phase != GamePhase::Flying) {
        wanted = rules_.world.wreckTime;
    } else {
        if (vessel_->warning && vessel_->warning->seconds < 8.0) wanted = rules_.world.dangerTime;
        if (Overheated()) wanted = rules_.world.dangerTime;  // da tiempo a salir de donde quema
        if (ModeInfo(world_.mode).hostilesAttack) {
            const Vec3d sector = w.scene.WorldPosition(w.sectors[static_cast<std::size_t>(vessel_->nearestSystem)]);
            for (const Anomaly& a : world_.anomalies) {
                if (a.system != vessel_->nearestSystem || a.stance != Stance::Hostile || a.hull <= 0.0) continue;
                if (Length(sector + a.offset - vessel_->ship.position) < std::max(rules_.anomalies.hostileWeaponRange * 2.0, Scaled(rules_.combat, a.weapon, a.weaponTier).range * 1.3)) wanted = rules_.world.dangerTime;
            }
        }
        // Un proyectil en vuelo cerca de la nave tambien pide tiempo para reaccionar, sea quien sea el que dispara.
        for (const Projectile& p : bubble_->projectiles) {
            if (!p.dead && Length(p.position - vessel_->ship.position) < rules_.combat.defenseRange * 4.0) wanted = rules_.world.dangerTime;
        }
        // Junto a una estacion, mas despacio; pegada a ella, a tiempo real, para arrimarse a la escotilla.
        const double real = 1.0 / std::max(world_.timeScale, 1.0);
        for (const Station& s : world_.stations.All()) {
            if (s.site.system != vessel_->nearestSystem || !StationVisible(s)) continue;
            const double d = Length(StationPosition(s) - vessel_->ship.position), fine = vessel_->rules.maneuverRange;
            if (d >= rules_.world.stationNear) continue;
            double near = rules_.world.stationTime;
            if (d < fine && vessel_->dockPhase != DockPhase::Docked) near = real;  // atracada no hay que maniobrar
            else if (d < fine * 10.0) near = real * std::pow(rules_.world.stationTime / real, std::log10(d / fine));
            wanted = std::min(wanted, std::max(near, real));
        }
    }
    vessel_->timeFocus += (wanted - vessel_->timeFocus) * (1.0 - std::exp(-realSeconds / 0.35));
}

std::optional<CollisionWarning> GameSession::FindWarning() const {
    if (vessel_->phase != GamePhase::Flying || vessel_->orbiting || vessel_->autopilot) return std::nullopt;  // la ruta ya se ocupa
    const World& w = engine_->GetWorld();
    const double rate = std::max(world_.timeScale * bubble_->timeFocus * vessel_->exteriorFactor, 1.0);
    std::optional<CollisionWarning> out;
    double soonest = 30.0;  // segundos reales
    const Vec3d velocity = vessel_->ship.velocity + vessel_->ship.warpHeading * vessel_->ship.warpSpeed;
    for (const Body& b : w.bodies) {
        if (!Alive(b) || b.kind == PlanetClass::Belt) continue;
        const double limit = b.radius * (b.isStar ? vessel_->rules.heatReach * 0.5 : 1.0);
        const Vec3d offset = vessel_->ship.position - w.scene.WorldPosition(b.node);
        const Vec3d relative = velocity + vessel_->frame.velocity - WorldVelocity(b);
        const double speed = Length(relative);
        if (speed < 0.05) continue;
        const Vec3d direction = relative * (1.0 / speed);
        const double along = -Dot(offset, direction);
        if (along <= 0.0) continue;
        const double miss = Length(offset + direction * along);
        if (miss >= limit) continue;
        const double seconds = (along - std::sqrt(limit * limit - miss * miss)) / (speed * rate);
        if (seconds >= soonest) continue;
        soonest = std::max(seconds, 0.0);
        out = CollisionWarning{b.name, soonest, b.isStar};
    }
    return out;
}

std::vector<Vec3d> GameSession::PredictedPath() const {
    std::vector<Vec3d> path;
    constexpr int kPoints = 96;
    if (vessel_->orbiting) {
        const std::optional<TargetInfo> info = Resolve(*vessel_->orbiting);
        if (!info || vessel_->orbitRate <= 0.0) return path;
        const Vec3d side = Cross(vessel_->orbitNormal, vessel_->orbitOffset);
        // La nave esta aqui y la camara con ella: los puntos se aprietan junto a la nave.
        constexpr int kHalf = 180;
        for (int i = -kHalf; i <= kHalf; ++i) {
            const double t = static_cast<double>(i) / kHalf;
            const double a = kPi * t * t * t;
            path.push_back(info->position + vessel_->orbitOffset * std::cos(a) + side * std::sin(a));
        }
        return path;
    }
    if (vessel_->autopilot) {
        const std::optional<TargetInfo> info = Resolve(*vessel_->autopilot);
        if (!info) return path;
        path.push_back(vessel_->ship.position);
        path.push_back(info->position + Normalize(vessel_->ship.position - info->position) * info->arrival);
        // La orbita de llegada.
        const Vec3d in = Normalize(vessel_->ship.position - info->position);
        const Vec3d other = Normalize(Cross(in, std::abs(in.y) < 0.9 ? Vec3d{0, 1, 0} : Vec3d{1, 0, 0}));
        for (int i = 0; i <= kPoints; ++i) {
            const double a = 2.0 * kPi * i / kPoints;
            path.push_back(info->position + (in * std::cos(a) + other * std::sin(a)) * info->arrival);
        }
        return path;
    }
    if (vessel_->ship.holding || vessel_->ship.speed < 0.5 || vessel_->ship.warpSpeed > rules_.drive.impulseSpeed) return path;

    // Inercia y gravedad, un buen trozo por delante.
    Vec3d r = vessel_->ship.position - vessel_->frame.position, v = vessel_->ship.velocity;
    double period = 4.0 * 3600.0;
    if (vessel_->frame.mu > 0.0) {
        const double radius = Length(r);
        period = std::min(period * 6.0, 2.0 * kPi * std::sqrt(radius * radius * radius / vessel_->frame.mu));
    }
    // El paso empieza en un par de km, porque la camara esta a un par de km, y crece con lo recorrido:
    // lejos, un tramo largo sigue pareciendo curvo. Salto de rana: la orbita se cierra sola.
    const auto pull = [&](const Vec3d& at) {
        const double d = Length(at);
        return vessel_->frame.mu > 0.0 ? at * (-vessel_->frame.mu / (d * d * d)) : Vec3d{};
    };
    double elapsed = 0;
    for (int i = 0; i < kPoints * 10 && elapsed < period; ++i) {
        const double radius = Length(r), speed = std::max(Length(v), 1e-3);
        if (radius < vessel_->frame.radius) break;
        path.push_back(vessel_->frame.position + r);
        const double dt = std::min(std::max(elapsed * 0.03, 2.0 / speed), std::min(radius * 0.02 / speed, period / 120.0));
        const Vec3d before = pull(r);
        r += v * dt + before * (0.5 * dt * dt);
        v += (before + pull(r)) * (0.5 * dt);
        elapsed += dt;
    }
    return path;
}

// Una copia de la nave vuela sola los proximos segundos: con el mando puesto, girando hacia donde
// apunta y con la gravedad de aqui. Junto a una estacion, en su marco y con sus topes.
std::vector<Vec3d> GameSession::ManeuverPath(double realSeconds) const {
    std::vector<Vec3d> path;
    if (vessel_->phase != GamePhase::Flying || vessel_->orbiting || AnyOnFoot() || realSeconds <= 0.0) return path;
    constexpr int kSteps = 160;
    const double dt = realSeconds / kSteps;
    const double rate = world_.timeScale * bubble_->timeFocus;
    ShipState s = vessel_->ship;
    Vec3d origin = vessel_->frame.position, matched;
    std::optional<TargetRef> carrier = CarrierFrame();
    if (carrier) {
        if (const std::optional<TargetInfo> info = Resolve(*carrier)) {
            origin = info->position;
            matched = CarrierMatch(*carrier, *info);
        } else {
            carrier.reset();
        }
    }
    const bool anchor = carrier.has_value(), ownStation = anchor && carrier->kind == Kind::Station;
    s.position = vessel_->ship.position - origin;
    s.velocity = vessel_->ship.velocity - matched;
    path.push_back(vessel_->ship.position);
    for (int i = 0; i < kSteps; ++i) {
        StepHeading(s, vessel_->rules, dt);
        DriveInput order;
        const double d = std::max(Length(s.position), 1.0);
        if (!anchor && vessel_->frame.mu > 0.0) order.gravity = s.position * (-vessel_->frame.mu / (d * d * d));
        order.dragScale = anchor || (vessel_->frame.body >= 0 && !engine_->GetWorld().bodies[static_cast<std::size_t>(vessel_->frame.body)].isStar) ? 0.0 : 1.0;
        StepDrive(s, rules_, dt * rate, dt * rate * vessel_->exteriorFactor, dt, order);
        if (ownStation) {
            const double distance = Length(s.position);
            const double top = StationTop(distance, Dot(s.velocity, s.position) < 0.0);
            if (s.throttle == 0.0) s.velocity = s.velocity * std::exp(-dt / vessel_->rules.driftDamping);
            const double speed = Length(s.velocity);
            if (speed > top) s.velocity = s.velocity * (top / speed);
        } else if (!anchor && vessel_->frame.body >= 0 && Length(s.position) < vessel_->frame.radius) {
            break;
        }
        path.push_back(origin + s.position);
    }
    return path;
}

void GameSession::LoseShipTo(const std::string& reason) {
    if (vessel_->phase != GamePhase::Flying) return;
    vessel_->lossReason = reason;
    vessel_->warning.reset();
    LoseShip();
}

// Un cuerpo no se atraviesa. Por debajo de cierta velocidad, el golpe abolla el casco; por encima,
// la nave se deshace. Lo que se lleva por dentro se pierde: nunca se impide alejarse.
void GameSession::Impact(const std::string& name, const Vec3d& normal, const Vec3d& bodyVelocity, bool star) {
    const Vec3d world = vessel_->ship.velocity + vessel_->ship.warpHeading * vessel_->ship.warpSpeed + vessel_->frame.velocity;
    const double closing = -Dot(world - bodyVelocity, normal);
    if (closing <= 0.0) return;

    const GameMode& mode = ModeInfo(world_.mode);
    if (mode.damage > 0.0 && !vessel_->creative) {  // en creativo choca igual, pero sin dano
        if (star) return LoseShipTo("Nave vaporizada en " + name + ".");
        if (closing >= vessel_->rules.shatterSpeed) return LoseShipTo("Nave pulverizada contra " + name + ".");
        const double share = closing / vessel_->rules.shatterSpeed;
        const double taken = vessel_->rules.hull * share * share * mode.damage / Factor(VesselBonus(IndexOf(*vessel_)), CrewStat::Tenacity);
        vessel_->ship.hull = std::max(vessel_->ship.hull - taken, 0.0);
        Say("Impacto contra " + name + ".");
        WoundHull(taken, normal * -1.0, true);  // el golpe llega por el lado que da al cuerpo
    }
    // Se queda en la superficie, con lo que no iba hacia dentro.
    vessel_->ship.warpSpeed = 0.0;
    vessel_->ship.warpCharge = 0.0;
    const double left = -Dot(vessel_->ship.velocity + vessel_->frame.velocity - bodyVelocity, normal);
    if (left > 0.0) vessel_->ship.velocity += normal * left;
}

// from es donde estaba antes de este paso: a gran velocidad un paso puede saltarse un planeta
// entero, asi que se comprueba todo el tramo recorrido y no solo el final.
void GameSession::KeepOutOfBodies(const Vec3d& from) {
    const World& w = engine_->GetWorld();
    const Vec3d travel = vessel_->ship.position - from;
    const double length = Length(travel);
    double first = 2.0;
    Vec3d hit, hitCenter;
    const Body* struck = nullptr;
    for (const Body& b : w.bodies) {
        if (!Alive(b) || b.kind == PlanetClass::Belt) continue;
        const Vec3d center = w.scene.WorldPosition(b.node);
        const double limit = b.radius + kSoftTouch;
        const Vec3d offset = vessel_->ship.position - center;
        const double distance = Length(offset);
        if (distance < limit && distance > 0.0) {
            vessel_->ship.position = center + offset * (limit / distance);
            Impact(b.name, offset * (1.0 / distance), WorldVelocity(b), b.isStar);
            continue;
        }
        if (length < limit * 0.1) continue;
        const Vec3d start = from - center;
        const double half = Dot(start, travel), squared = Dot(start, start) - limit * limit;
        const double inside = half * half - length * length * squared;
        if (squared <= 0.0 || half >= 0.0 || inside <= 0.0) continue;
        const double t = (-half - std::sqrt(inside)) / (length * length);
        if (t < first && t <= 1.0) {
            first = t;
            hit = from + travel * t;
            hitCenter = center;
            struck = &b;
        }
    }
    if (struck) {
        vessel_->ship.position = hit;
        Impact(struck->name, Normalize(hit - hitCenter), WorldVelocity(*struck), struck->isStar);
    }
}

// Naves, bastiones, estructuras y estaciones propias tambien son solidos. Se barre el tramo
// recorrido, como con los astros. Embestir una nave o un bastion le hace el mismo dano que recibe
// el casco propio; atracando, la estacion deja pasar a la nave.
void GameSession::KeepOutOfStructures(const Vec3d& from) {
    const Vec3d travel = vessel_->ship.position - from;
    const double squared = std::max(Dot(travel, travel), 1e-12);
    struct Solid { Vec3d center, velocity; double radius; std::string name; int anomaly; int vessel; };
    std::vector<Solid> solids;
    for (const Anomaly& a : world_.anomalies) {
        if (a.system != vessel_->nearestSystem || (a.maxHull > 0.0 && a.hull <= 0.0)) continue;
        solids.push_back({AnomalyPosition(a), a.velocity, a.radius, a.name, a.id, -1});
    }
    // Las demas naves de la flota tambien son solidas: chocar con una dana a las dos.
    for (std::size_t i = 0; i < fleet_.size(); ++i) {
        const Vessel& v = fleet_[i];
        if (&v == vessel_ || v.phase != GamePhase::Flying || !Here(v)) continue;
        solids.push_back({v.ship.position, VelocityOf(v), v.rules.radius, "la nave " + std::to_string(v.id), -1, static_cast<int>(i)});
    }
    // Las estaciones propias son pequenas al lado de la nave (1,2 km): cuenta su eslora entera, de
    // proa a popa, y no una esfera que no dejaria arrimarse a la escotilla.
    if (vessel_->dockPhase == DockPhase::None) {
        const Vec3d heading = Heading(vessel_->ship);
        const double half = vessel_->rules.bow;
        for (const Station& s : world_.stations.All()) {
            if (s.site.system != vessel_->nearestSystem || !StationVisible(s)) continue;
            const std::optional<TargetInfo> info = Resolve({Kind::Station, s.site.system, s.id});
            if (!info) continue;
            double limit = info->radius + vessel_->rules.beam;
            const double along = std::clamp(Dot(info->position - vessel_->ship.position, heading), -half, half);
            Vec3d nearest = vessel_->ship.position + heading * along;
            Vec3d away = nearest - info->position;
            double gap = Length(away);
            if (s.kind == StationKind::Shipyard) {
                // Un anillo hueco: cuenta la distancia de la eslora al tubo, no a una esfera. Se puede
                // pasar por dentro.
                constexpr double kRing = 0.47, kTube = 0.045;  // km: radio de los nudos y su grueso
                const Vec3d axis = StationRotation(s).ToMatrix().TransformDirection(Vec3d{0, -1, 0});
                limit = kTube + vessel_->rules.beam * 0.5;
                gap = 1e300;
                for (int k = 0; k <= 16; ++k) {
                    const Vec3d p = vessel_->ship.position + heading * (half * (static_cast<double>(k) / 8.0 - 1.0));
                    const Vec3d v = p - info->position;
                    const Vec3d radial = v - axis * Dot(v, axis);
                    const double r = Length(radial);
                    if (r < 1e-9) continue;
                    const Vec3d onRing = info->position + radial * (kRing / r);
                    const double d = Length(p - onRing);
                    if (d < gap) {
                        gap = d;
                        nearest = p;
                        away = p - onRing;
                    }
                }
            }
            if (s.id == vessel_->undockGrace) {
                if (gap > limit + 0.05) vessel_->undockGrace = -1;  // ya se ha apartado
                continue;
            }
            if (gap >= limit) continue;
            const Vec3d normal = gap > 1e-9 ? away * (1.0 / gap) : heading * -1.0;
            vessel_->ship.position += normal * (limit - gap);
            Impact(s.name, normal, info->velocity, false);
            return;
        }
    }
    for (const Solid& s : solids) {
        const double limit = s.radius + vessel_->rules.radius;
        const double along = std::clamp(Dot(s.center - from, travel) / squared, 0.0, 1.0);
        const Vec3d closest = from + travel * along;
        if (Length(closest - s.center) >= limit) continue;
        // El primer punto del tramo que toca la esfera.
        const Vec3d start = from - s.center;
        const double b = Dot(start, travel), c = Dot(start, start) - limit * limit;
        const double inside = b * b - squared * c;
        const double t = c <= 0.0 ? 0.0 : std::clamp((-b - std::sqrt(std::max(inside, 0.0))) / squared, 0.0, 1.0);
        Vec3d away = from + travel * t - s.center;
        if (Length(away) < 1e-9) away = Heading(vessel_->ship) * -1.0;
        const Vec3d normal = Normalize(away);
        vessel_->ship.position = s.center + normal * limit;
        const Vec3d world = vessel_->ship.velocity + vessel_->ship.warpHeading * vessel_->ship.warpSpeed + vessel_->frame.velocity;
        const double closing = -Dot(world - s.velocity, normal);
        if (s.anomaly >= 0 && closing > 0.0) {
            if (Anomaly* a = FindAnomaly(s.anomaly); a && a->maxHull > 0.0) {
                const double share = closing / vessel_->rules.shatterSpeed;
                DamageAnomaly(*a, DamageType::Kinetic, vessel_->rules.hull * share * share, 0);
            }
        }
        if (s.vessel >= 0 && closing > 0.0) {
            // La otra recibe el mismo golpe, por el lado contrario.
            const Vec3d mine = world;
            const std::string name = "la nave " + std::to_string(vessel_->id);
            const Using other(*this, s.vessel);
            Impact(name, normal * -1.0, mine, false);
        }
        Impact(s.name, normal, s.velocity, false);
        ReapAnomalies();
        return;
    }
}

// Las rocas sueltas del anillo (BeltField): las mismas que se dibujan, en orbitas circulares.
void GameSession::CheckFieldRocks(const Vec3d& from) {
    const World& w = engine_->GetWorld();
    const Vec3d travel = vessel_->ship.position - from;
    const double reach = Length(travel) + 40.0;
    const bool plasma = vessel_->ship.defense.field == ShieldKind::Plasma && FieldActive();
    std::vector<BeltFieldRock> rocks;
    for (const AsteroidBelt& belt : w.belts) {
        if (!belt.used || belt.parent == kNoNode || belt.mu <= 0.0 || belt.families.empty() || belt.families.front().fixed) continue;
        rocks.clear();
        BeltField(belt, w.scene.World(belt.parent), w.scene.WorldPosition(belt.parent), vessel_->ship.position, reach, bubble_->simTime, BeltRockTier(belt), rocks);
        const double squared = std::max(Dot(travel, travel), 1e-9);
        for (const BeltFieldRock& rock : rocks) {
            if (plasma && static_cast<double>(rock.radius) < rules_.defense.plasmaRock) continue;  // se vaporiza sin notarlo
            const double along = std::clamp(Dot(rock.position - from, travel) / squared, 0.0, 1.0);
            const Vec3d away = from + travel * along - rock.position;
            const double limit = static_cast<double>(rock.radius) + kSoftTouch * 0.6;
            if (Dot(away, away) >= limit * limit) continue;
            const Vec3d normal = Length(away) > 1e-6 ? Normalize(away) : Normalize(from - rock.position);
            vessel_->ship.position = rock.position + normal * limit;
            Impact("un asteroide", normal, rock.velocity, false);
            return;
        }
    }
}

// Las rocas del cumulo en el que esta la nave. Se generan solo aqui, y salen de su semilla.
void GameSession::CheckRocks(const Vec3d& from) {
    if (vessel_->frame.belt < 0) return;
    const World& w = engine_->GetWorld();
    const AsteroidFamily& family = w.belts[static_cast<std::size_t>(vessel_->frame.belt)].families[static_cast<std::size_t>(vessel_->frame.family)];
    if (bubble_->rocks.size() > 32 && bubble_->rocks.find(family.seed) == bubble_->rocks.end()) bubble_->rocks.clear();
    std::vector<AsteroidRock>& rocks = bubble_->rocks[family.seed];
    if (rocks.empty()) rocks = GenerateRocks(family);
    // Una mina ya ha despejado lo que tenia alrededor: ahi se maniobra sin rocas.
    for (const Station& s : world_.stations.All()) {
        if (s.site.system != vessel_->nearestSystem || !StationVisible(s)) continue;
        const Vec3d at = StationPosition(s) - vessel_->frame.position;
        if (Length(at) > static_cast<double>(family.radius) + kStationClearing) continue;
        for (std::size_t i = 0; i < rocks.size(); ++i)
            if (Length(Vec3d(rocks[i].offset) - at) < kStationClearing + static_cast<double>(rocks[i].radius)) engine_->GetWorld().deadRocks[family.seed].insert(static_cast<int>(i));
    }
    const auto dead = w.deadRocks.find(family.seed);
    const Vec3d travel = vessel_->ship.position - from;
    const double squared = std::max(Dot(travel, travel), 1e-9);
    for (std::size_t i = 0; i < rocks.size(); ++i) {
        const AsteroidRock& rock = rocks[i];
        if (dead != w.deadRocks.end() && dead->second.count(static_cast<int>(i)) != 0) continue;
        const Vec3d center = vessel_->frame.position + Vec3d(rock.offset);
        const double along = std::clamp(Dot(center - from, travel) / squared, 0.0, 1.0);
        const Vec3d closest = from + travel * along;
        const double limit = static_cast<double>(rock.radius) + kSoftTouch * 0.6;
        const Vec3d away = closest - center;
        if (Dot(away, away) >= limit * limit) continue;
        // El plasma vaporiza las rocas pequenas al instante: la nave sigue sin notarlas.
        if (static_cast<double>(rock.radius) < rules_.defense.plasmaRock && vessel_->ship.defense.field == ShieldKind::Plasma && FieldActive()) {
            engine_->GetWorld().deadRocks[family.seed].insert(static_cast<int>(i));
            DefenseState& d = vessel_->ship.defense;
            const std::size_t k = static_cast<std::size_t>(ShieldKind::Plasma);
            d.charge[k] = std::max(d.charge[k] - static_cast<double>(rock.radius) * 100.0, 0.0);
            d.heat = std::min(d.heat + static_cast<double>(rock.radius) * 10.0, rules_.thermal.maximum);
            Say("Asteroide vaporizado por el plasma.");
            continue;
        }
        const Vec3d normal = Length(away) > 1e-6 ? Normalize(away) : Normalize(from - center);
        vessel_->ship.position = center + normal * limit;
        Impact("un asteroide", normal, vessel_->frame.velocity, false);
        return;
    }
}

void GameSession::UpdateAnomalies(double seconds) {
    const World& w = engine_->GetWorld();
    const GameMode& mode = ModeInfo(world_.mode);
    // La alerta baja con el tiempo; al acabar una rendicion, la flota vuelve reforzada.
    DecayAlertUntil(world_.species, bubble_->simTime, bubble_->simTime - seconds, rules_.alert);
    if (EndSurrender(world_.species, world_.anomalies, bubble_->simTime, rules_.alert)) Say("La flota alienígena vuelve al combate, un 50 % más fuerte.", Audience::Everyone);
    const bool surrender = Surrendered(world_.species, bubble_->simTime);
    for (Anomaly& a : world_.anomalies) {
        const Vec3d sector = w.scene.WorldPosition(w.sectors[static_cast<std::size_t>(a.system)]);
        // Cada anomalia atiende a la nave en vuelo que tiene mas cerca: a ella persigue, a ella dispara
        // y a su tripulacion van los avisos.
        int nearest = -1;
        double distance = 1.0e300;
        for (std::size_t i = 0; i < fleet_.size(); ++i) {
            if (fleet_[i].phase != GamePhase::Flying || !Here(fleet_[i])) continue;
            const double d = Length(fleet_[i].ship.position - sector - a.offset);
            if (d < distance) {
                distance = d;
                nearest = static_cast<int>(i);
            }
        }
        if (nearest < 0 || distance > rules_.anomalies.activeRange) continue;
        const Using target(*this, nearest);
        const Vec3d ship = vessel_->ship.position - sector;
        const double close = Visibility() * 1.5;
        // El plasma hace brillar la nave: los hostiles la ven desde mucho mas lejos.
        const double sight = vessel_->ship.defense.field == ShieldKind::Plasma && FieldActive() ? rules_.defense.plasmaSight : 1.0;
        // El planeta coraza mide como Jupiter: lo que cuenta es la distancia a su superficie.
        const bool planet = IsArmorPlanet(a);
        const double gap = planet ? std::max(distance - a.radius, 0.0) : distance;
        // Apagada (sin espina o sin corazon), sigue a la deriva con la velocidad que llevaba.
        if (a.disabled) a.offset += a.velocity * seconds;
        else if (surrender && a.kind == AnomalyKind::AlienShip) {
            // Rendicion temporal: la flota se detiene.
            a.pursuing = false;
            a.velocity = a.velocity * std::exp(-seconds / 4.0);
            a.offset += a.velocity * seconds;
        } else StepAnomaly(a, ship, rules_.anomalies, seconds, bubble_->rng, mode.hostilesAttack, sight);
        a.cooldown = std::max(a.cooldown - seconds, 0.0);
        if (mode.hostilesAttack && !surrender && a.armed && !a.disabled && a.stance == Stance::Hostile && a.hull > 0.0) {
            const WeaponRules spec = Scaled(rules_.combat, a.weapon, a.weaponTier);
            // El planeta coraza dispara a todo lo que entra en su rango de percepcion.
            const double reach = planet ? rules_.anomalies.armorPlanetSight : spec.range;
            if (gap < reach) vessel_->combatAge = 0.0;  // con un hostil a tiro, esta en combate aunque aun no le hayan dado
            if (gap < reach && a.cooldown <= 0.0) {
                if (!a.discovered) Say("Bajo ataque: " + a.name + ".");
                FireAlien(a, sector + a.offset);
            }
        }
        if (gap < vessel_->rules.identifyRange || (planet && gap < rules_.anomalies.armorPlanetSight)) {
            if (planet && !a.discovered && a.hull > 0.0) Say("¡Un planeta coraza! Estás dentro de su rango de percepción: huye cuanto antes.");
            a.discovered = true;
        }
        if (gap < close) a.revealed = true;  // a esta distancia se ve a simple vista
    }
}

Anomaly* GameSession::FindAnomaly(int id) {
    for (Anomaly& a : world_.anomalies)
        if (a.id == id) return &a;
    return nullptr;
}

const Anomaly* GameSession::FindAnomaly(int id) const {
    for (const Anomaly& a : world_.anomalies)
        if (a.id == id) return &a;
    return nullptr;
}

// ---- Combate -------------------------------------------------------------------------------

Vec3d GameSession::ShipVelocity() const { return VelocityOf(*vessel_); }

// La de cualquier nave de la flota. Si sigue a otra nave no se pregunta por ella: dos que se siguieran
// la una a la otra no acabarian nunca.
Vec3d GameSession::VelocityOf(const Vessel& v) const {
    if (v.orbiting && v.orbiting->kind != Kind::Ship) {
        if (const std::optional<TargetInfo> info = Resolve(*v.orbiting)) return info->velocity + v.ship.moveDirection * v.ship.speed;
    }
    return v.ship.velocity + v.frame.velocity + v.ship.warpHeading * v.ship.warpSpeed;
}

int GameSession::IndexOf(const Vessel& v) const {
    for (std::size_t i = 0; i < fleet_.size(); ++i)
        if (&fleet_[i] == &v) return static_cast<int>(i);
    return 0;
}

int GameSession::IndexOfId(int id) const {
    for (std::size_t i = 0; i < fleet_.size(); ++i)
        if (fleet_[i].id == id) return static_cast<int>(i);
    return -1;
}

bool GameSession::SetFocus(int index) {
    if (index < 0 || index >= static_cast<int>(fleet_.size())) return false;
    return SetFocusPlayer(PrimaryOf(index));
}

bool GameSession::SetFocusPlayer(int player) {
    if (player < 0 || player >= static_cast<int>(players_.size())) return false;
    focusPlayer_ = player;
    focus_ = players_[static_cast<std::size_t>(player)].vessel;
    UsePlayer(player);
    return true;
}

void GameSession::Use(int index) { UsePlayer(PrimaryOf(index)); }

void GameSession::UsePlayer(int player) {
    pilot_ = &players_[static_cast<std::size_t>(player)];
    vessel_ = &fleet_[static_cast<std::size_t>(pilot_->vessel)];
    bubble_ = &bubbles_[static_cast<std::size_t>(vessel_->bubble)];
    engine_ = bubble_->engine;
}

// Quien ocupa ese puesto en esa nave, o -1 si esta libre.
int GameSession::HolderOf(int vessel, Seat seat) const {
    for (std::size_t p = 0; p < players_.size(); ++p)
        if (players_[p].vessel == vessel && (players_[p].seats & SeatBit(seat)) != 0) return static_cast<int>(p);
    return -1;
}

// El jugador que habla por la nave cuando no importa cual: el piloto, o el primero que vaya a bordo.
int GameSession::PrimaryOf(int vessel) const {
    const int pilot = HolderOf(vessel, Seat::Pilot);
    if (pilot >= 0) return pilot;
    for (std::size_t p = 0; p < players_.size(); ++p)
        if (players_[p].vessel == vessel) return static_cast<int>(p);
    return 0;
}

// Otro jugador en una nave que ya tiene tripulacion. Se queda con los puestos de quien mas tenga, menos
// el primero de ese: con dos, uno pilota y el otro lleva todo lo demas. Sabe lo que sabe la tripulacion.
int GameSession::AddPlayer(const std::string& name, int vesselId) {
    const int vessel = vesselId > 0 ? IndexOfId(vesselId) : focus_;
    if (vessel < 0) return -1;
    const std::size_t guideIndex = static_cast<std::size_t>(PrimaryOf(vessel));
    players_.emplace_back();
    PlayerState& guide = players_[guideIndex];
    PlayerState& p = players_.back();
    const int index = static_cast<int>(players_.size()) - 1;
    p.id = "local-j" + std::to_string(index + 1);
    p.name = name.empty() ? "Jugador " + std::to_string(index + 1) : name;
    p.vessel = vessel;
    p.seats = 0;
    p.known = guide.known;
    p.visited = guide.visited;
    p.scanned = guide.scanned;
    p.cursorUsed = p.analysisUsed = true;
    // El reparto de puestos.
    PlayerState* richest = nullptr;
    int most = 1;
    for (PlayerState& other : players_) {
        if (&other == &p || other.vessel != vessel) continue;
        int held = 0;
        for (int s = 0; s < static_cast<int>(Seat::Count); ++s) held += (other.seats >> s) & 1u;
        if (held > most) {
            most = held;
            richest = &other;
        }
    }
    if (richest) {
        bool first = true;
        for (int s = 0; s < static_cast<int>(Seat::Count); ++s) {
            const unsigned bit = 1u << s;
            if ((richest->seats & bit) == 0) continue;
            if (first) {
                first = false;  // ese se lo queda
                continue;
            }
            richest->seats &= ~bit;
            p.seats |= bit;
        }
    }
    // Si a bordo no habia nadie conectado, los puestos estan todos libres y la nave, fuera del mundo:
    // el que entra los ocupa y la nave vuelve.
    bool alone = true;
    for (const PlayerState& other : players_) alone = alone && (&other == &p || other.vessel != vessel || !other.connected);
    if (alone) {
        p.seats = kAllSeats;
        Vessel& ship = fleet_[static_cast<std::size_t>(vessel)];
        ship.leaving = false;
        if (ship.phase == GamePhase::Away) ship.phase = GamePhase::Flying;
    }
    UsePlayer(focusPlayer_);
    return index;
}

// Ocupa un puesto libre de su nave.
bool GameSession::TakeSeat(int player, Seat seat) {
    if (player < 0 || player >= static_cast<int>(players_.size()) || seat == Seat::Count) return false;
    PlayerState& p = players_[static_cast<std::size_t>(player)];
    const int holder = HolderOf(p.vessel, seat);
    if (holder == player) return true;
    if (holder >= 0) return false;
    p.seats |= SeatBit(seat);
    return true;
}

bool GameSession::LeaveSeat(int player, Seat seat) {
    if (player < 0 || player >= static_cast<int>(players_.size()) || seat == Seat::Count) return false;
    PlayerState& p = players_[static_cast<std::size_t>(player)];
    if ((p.seats & SeatBit(seat)) == 0) return false;
    p.seats &= ~SeatBit(seat);
    return true;
}

// Lo que descubre uno a bordo lo sabe toda la tripulacion: se juntan sistemas y astros analizados.
void GameSession::SyncCrew(int vessel) {
    std::vector<PlayerState*> crew;
    for (PlayerState& p : players_)
        if (p.vessel == vessel) crew.push_back(&p);
    if (crew.size() < 2) return;
    PlayerState& all = *crew.front();
    for (std::size_t i = 1; i < crew.size(); ++i) {
        PlayerState& p = *crew[i];
        for (std::size_t s = 0; s < all.known.size() && s < p.known.size(); ++s) {
            all.known[s] = all.known[s] || p.known[s];
            all.visited[s] = all.visited[s] || p.visited[s];
        }
        all.scanned.insert(p.scanned.begin(), p.scanned.end());
    }
    for (std::size_t i = 1; i < crew.size(); ++i) {
        PlayerState& p = *crew[i];
        if (p.known != all.known) p.known = all.known;
        if (p.visited != all.visited) p.visited = all.visited;
        if (p.scanned.size() != all.scanned.size()) p.scanned = all.scanned;
    }
}

const char* Name(Seat seat) {
    switch (seat) {
        case Seat::Pilot: return "pilotaje";
        case Seat::Tactical: return "armas y escudos";
        case Seat::Engineering: return "ingeniería";
        default: return "ninguno";
    }
}

// El puesto que hace falta para dar una orden. Count: cualquiera puede.
Seat SeatOf(CommandType type) {
    using T = CommandType;
    switch (type) {
        case T::SetDrive: case T::SetThrottle: case T::HoldPosition: case T::Autopilot: case T::CancelAutopilot:
        case T::Orbit: case T::Dock: case T::Undock: case T::Aim: case T::Track: case T::StopTracking:
            return Seat::Pilot;
        case T::Fire: case T::FireAll: case T::FireModule: case T::SetShield: case T::ShieldOn: case T::CycleShield:
            return Seat::Tactical;
        case T::DeployPower: case T::DeployShipyard: case T::Interact: case T::UpgradeStation: case T::DeployDrones:
        case T::RecallDrones: case T::ExtractElement: case T::StartScan: case T::CancelScan: case T::FocusSilhouette: case T::Coolant:
        case T::InstallModule: case T::MoveModule: case T::ImpulseEngine: case T::Blueprint: case T::Missiles: case T::PointDefense:
            return Seat::Engineering;
        default: return Seat::Count;  // bajar a pie, subir, el tutorial, la camara: cosas de cada uno
    }
}

// Otra nave en la flota, a km de la del foco, a su costado y parada, con un jugador nuevo que sabe lo
// mismo que el del foco. Devuelve su id.
int GameSession::AddVessel(double km, int classId, int variant) {
    fleet_.emplace_back();
    players_.emplace_back();
    // Tras crecer los vectores: las referencias se toman ya con las direcciones definitivas.
    const Vessel& origin = fleet_[static_cast<std::size_t>(focus_)];
    const PlayerState& guide = players_[static_cast<std::size_t>(focusPlayer_)];
    const Vec3d side = origin.ship.orientation.ToMatrix().TransformDirection(Vec3d{1, 0, 0});
    Vessel& v = fleet_.back();
    v.id = nextVessel_++;
    v.rules = classId >= 0 && classId < kShipClassCount
                  ? RulesForClass(rules_.ship, static_cast<ShipClassId>(classId), static_cast<ShipVariant>(std::clamp(variant, 0, kShipVariantCount - 1)))
                  : rules_.ship;
    v.ship = MakeShip(rules_, v.rules);
    v.ship.design = origin.ship.design;  // el de serie, salvo que la nave de origen lleve uno propio
    FitToDesign(v.ship);
    v.ship.position = origin.ship.position + side * std::max(km, v.rules.radius * 4.0);
    v.ship.orientation = v.ship.aim = origin.ship.orientation;
    v.ship.moveDirection = v.ship.warpHeading = Heading(origin.ship);
    v.nearestSystem = origin.nearestSystem;
    v.timeFocus = origin.timeFocus;
    v.bubble = origin.bubble;
    PlayerState& p = players_.back();
    p.vessel = static_cast<int>(fleet_.size()) - 1;
    p.id = "local-" + std::to_string(v.id);
    p.name = "Piloto " + std::to_string(v.id);
    v.owner = p.id;
    v.subcaptain = VesselSubcaptain(world_.seed, v.id);
    v.supplies = SupplyReserve(rules_.supplies);
    p.known = guide.known;
    p.visited = guide.visited;
    p.scanned = guide.scanned;
    p.cursorUsed = p.analysisUsed = true;
    // Las dos comparten burbuja: la de este sistema. La que salga de el se llevara otra (Regroup).
    bubbles_[static_cast<std::size_t>(origin.bubble)].system = origin.nearestSystem;
    UsePlayer(focusPlayer_);  // emplace_back no mueve las demas, pero la nave en curso se vuelve a fijar por si acaso
    return v.id;
}

// Sin fabrica de motores no se pueden abrir mas burbujas: entonces, con varias naves, ninguna sale del
// sistema donde estan (el limite de la fase 3a). Con fabrica, la que sale se lleva su burbuja (Regroup).
void GameSession::LeashToFleet() {
    if (engineFactory_ || bubble_->system < 0 || CountIn(vessel_->bubble) < 2) return;
    const World& w = engine_->GetWorld();
    const std::size_t s = static_cast<std::size_t>(bubble_->system);
    const Vec3d center = w.scene.WorldPosition(w.sectors[s]);
    const double limit = w.extents[s] * 1.5;
    const Vec3d out = vessel_->ship.position - center;
    const double distance = Length(out);
    if (distance <= limit) {
        if (distance < limit * 0.95) vessel_->leashWarned = false;
        return;
    }
    const Vec3d normal = out * (1.0 / distance);
    vessel_->ship.position = center + normal * limit;
    vessel_->ship.warpSpeed = 0.0;
    vessel_->ship.warpCharge = 0.0;
    vessel_->ship.throttle = 0.0;
    const double leaving = Dot(vessel_->ship.velocity, normal);
    if (leaving > 0.0) vessel_->ship.velocity += normal * -leaving;
    if (vessel_->autopilot) CancelAutopilot();
    if (!vessel_->leashWarned) Say("Con varias naves en la partida, ninguna puede salir todavía de este sistema.");
    vessel_->leashWarned = true;
}

// Los astros del sistema que tiran de un proyectil. Los asteroides y cometas apenas atraen.
std::vector<GravitySource> GameSession::GravitySources() const {
    std::vector<GravitySource> out;
    const World& w = engine_->GetWorld();
    const SystemState& state = w.state[static_cast<std::size_t>(vessel_->nearestSystem)];
    if (!state.loaded) return out;
    std::vector<int> seen;
    const auto add = [&](int index) {
        if (index < 0 || std::find(seen.begin(), seen.end(), index) != seen.end()) return;
        seen.push_back(index);
        const Body& b = w.bodies[static_cast<std::size_t>(index)];
        if (!Alive(b) || b.kind == PlanetClass::Belt || b.kind == PlanetClass::Asteroid || b.kind == PlanetClass::Comet) return;
        const double mass = ObjectMass(b);
        if (mass > 0.0) out.push_back({w.scene.WorldPosition(b.node), kGravity * mass, b.radius});
    };
    for (const int index : state.bodies) add(index);
    add(state.starBody);
    for (const int index : state.starBodies) add(index);
    return out;
}

int GameSession::WeaponTier(WeaponKind kind) const {
    int tier = 1;
    for (const WeaponMount& m : vessel_->ship.weapons)
        if (m.kind == kind) tier = std::max(tier, m.tier);
    return tier;
}

double GameSession::WeaponRange(WeaponKind kind) const { return Scaled(rules_.combat, kind, WeaponTier(kind)).range; }

double GameSession::WeaponCooldown(WeaponKind kind) const {
    double soonest = 1e300;
    for (const WeaponMount& m : vessel_->ship.weapons)
        if (m.kind == kind) soonest = std::min(soonest, m.cooldown);
    return soonest;
}

void GameSession::TrackTarget(const TargetRef& target) {
    if (!Solution(target, WeaponKind::Spinal)) {
        Say("Sin solución de tiro para alinear.");
        return;
    }
    if (vessel_->autopilot) CancelAutopilot();
    vessel_->tracking = target;
}

bool GameSession::WeaponReady(WeaponKind kind) const {
    for (const WeaponMount& m : vessel_->ship.weapons)
        if (m.kind == kind && m.cooldown <= 0.0) return true;
    return false;
}

std::optional<FiringSolution> GameSession::Solution(const TargetRef& target, WeaponKind kind) const {
    if (target.kind != Kind::Anomaly) return std::nullopt;
    const Anomaly* a = FindAnomaly(target.index);
    if (!a || a->maxHull <= 0.0 || a->hull <= 0.0) return std::nullopt;
    const WeaponRules spec = Scaled(rules_.combat, kind, WeaponTier(kind));
    const FiringSolution s = Solve(vessel_->ship.position, ShipVelocity(), AnomalyPosition(*a), a->velocity, spec.speed, kind == WeaponKind::Spinal, GravitySources(), vessel_->ship.computerTier, rules_.combat);
    if (!s.valid) return std::nullopt;
    return s;
}

bool GameSession::AimAtSolution(const TargetRef& target, WeaponKind kind) {
    const std::optional<FiringSolution> s = Solution(target, kind);
    if (!s) return false;
    AimAt(vessel_->ship, s->direction);
    LimitAim(vessel_->ship, vessel_->rules.aimLead);
    return true;
}

bool GameSession::Fire(WeaponKind kind, const TargetRef& target) {
    if (vessel_->phase != GamePhase::Flying || AnyOnFoot()) return false;
    const std::string name = Name(kind);
    const Anomaly* a = target.kind == Kind::Anomaly ? FindAnomaly(target.index) : nullptr;
    if (!a || a->maxHull <= 0.0 || a->hull <= 0.0) {
        Say("Sin blanco: fija una nave o un bastión.");
        return false;
    }
    if (vessel_->ship.warpSpeed > rules_.drive.impulseSpeed) {
        Say("No se puede disparar con la burbuja formada.");
        return false;
    }
    if (Overheated()) {
        Say(name + ": sobrecalentada, espera a que baje el calor.");
        return false;
    }
    WeaponMount* mount = nullptr;
    bool mounted = false;
    for (WeaponMount& m : vessel_->ship.weapons) {
        if (m.kind != kind) continue;
        mounted = true;
        if (m.cooldown <= 0.0) {
            mount = &m;
            break;
        }
    }
    if (!mounted) {
        Say(name + ": no está montada.");
        return false;
    }
    if (!mount) {
        Say(name + ": recargando.");
        return false;
    }
    const WeaponRules spec = Scaled(rules_.combat, kind, mount->tier);
    if (Length(AnomalyPosition(*a) - vessel_->ship.position) > spec.range) {
        Say(name + ": fuera de alcance (" + Fixed(spec.range / 1000.0, 0) + " mil km).");
        return false;
    }
    if (vessel_->ship.energy < spec.energy || vessel_->ship.antimatter < spec.antimatter || vessel_->ship.cargo.Get(Resource::Metal) < spec.metal) {
        Say(name + ": sin " + (vessel_->ship.energy < spec.energy ? "energía" : vessel_->ship.antimatter < spec.antimatter ? "antimateria" : "metal") + " para disparar.");
        return false;
    }
    const std::optional<FiringSolution> s = Solution(target, kind);
    if (!s) {
        Say(name + ": sin solución de tiro.");
        return false;
    }

    Vec3d direction = s->direction;
    if (kind == WeaponKind::Spinal) direction = Heading(vessel_->ship);  // fijo al casco
    else if (kind == WeaponKind::Turret) direction = Scatter(direction, AimError(rules_.combat, vessel_->ship.computerTier) * AimSpread(vessel_->ship.zones), bubble_->rng);  // el puente apunta

    vessel_->combatAge = 0.0;  // ha disparado: esta en combate
    vessel_->ship.energy -= spec.energy;
    vessel_->ship.antimatter -= spec.antimatter;
    vessel_->ship.cargo.Add(Resource::Metal, -spec.metal);
    mount->cooldown = spec.cooldown;
    vessel_->ship.defense.heat = std::min(vessel_->ship.defense.heat + rules_.thermal.weaponHeat[static_cast<int>(kind)], rules_.thermal.maximum);
    const Vec3d shooter = ShipVelocity();
    for (int i = 0; i < spec.count; ++i) {
        Projectile p;
        p.kind = kind;
        p.type = spec.type;
        p.team = 0;
        p.owner = 0;
        p.ship = vessel_->id;
        p.target = a->id;
        p.damage = spec.damage * Factor(VesselBonus(IndexOf(*vessel_)), CrewStat::Audacity);
        p.proximity = spec.proximity;
        p.life = spec.life;
        p.guided = spec.turn > 0.0;
        p.beam = kind == WeaponKind::Spinal;
        p.cruise = spec.speed;
        p.turn = spec.turn;
        const Vec3d dir = spec.count > 1 ? Scatter(direction, 0.03, bubble_->rng) : direction;
        // Una torreta de modulo dispara desde su ranura; las de serie, desde el borde del casco.
        const ShipDesign& design = DesignOf(vessel_->ship);
        if (mount->slot >= 0 && mount->slot < static_cast<int>(design.slots.size()))
            p.position = vessel_->ship.position + vessel_->ship.orientation.ToMatrix().TransformDirection(design.slots[static_cast<std::size_t>(mount->slot)].position * 0.001) + dir * 0.03;
        else p.position = vessel_->ship.position + dir * (vessel_->rules.radius + 0.1);
        p.origin = p.position;
        p.velocity = p.beam ? dir * spec.speed : shooter + dir * (p.guided ? spec.speed * 0.3 : spec.speed);
        bubble_->projectiles.push_back(p);
    }
    return true;
}

int GameSession::FireAll(const TargetRef& target) {
    int fired = 0;
    for (int k = 0; k < static_cast<int>(WeaponKind::Count); ++k) {
        const WeaponKind kind = static_cast<WeaponKind>(k);
        if (!WeaponReady(kind)) continue;
        const std::optional<FiringSolution> s = Solution(target, kind);
        if (!s || s->flightTime * Scaled(rules_.combat, kind, 1).speed > WeaponRange(kind) * 1.2) continue;
        const Anomaly* a = FindAnomaly(target.index);
        if (!a || Length(AnomalyPosition(*a) - vessel_->ship.position) > WeaponRange(kind)) continue;
        if (kind == WeaponKind::Spinal && std::acos(std::clamp(Dot(Heading(vessel_->ship), s->direction), -1.0, 1.0)) * Length(AnomalyPosition(*a) - vessel_->ship.position) > Scaled(rules_.combat, kind, 1).proximity) continue;
        if (Fire(kind, target)) ++fired;
    }
    // Las armas humanas de los modulos: las que esten listas y tengan blanco a tiro.
    for (std::size_t i = 0; i < vessel_->ship.loadout.modules.size(); ++i)
        if (IsHumanWeapon(vessel_->ship.loadout.modules[i]) && FireModule(static_cast<int>(i), target, nullptr, true)) ++fired;
    return fired;
}

void GameSession::FireAlien(Anomaly& a, const Vec3d& position) {
    const WeaponRules spec = Scaled(rules_.combat, a.weapon, a.weaponTier);
    const FiringSolution s = Solve(position, a.velocity, vessel_->ship.position, ShipVelocity(), spec.speed, a.weapon == WeaponKind::Spinal, GravitySources(), a.computerTier, rules_.combat);
    a.cooldown = spec.cooldown * (1.0 + rules_.combat.jitter * Uniform(bubble_->rng, -1.0, 1.0));
    if (!s.valid) return;
    const bool guided = spec.turn > 0.0;
    Projectile p;
    p.kind = a.weapon;
    p.type = spec.type;
    p.team = TeamOf(a);
    p.owner = a.id;
    p.target = 0;  // una nave de jugador
    p.ship = vessel_->id;  // esta
    p.damage = spec.damage * a.boost;  // la revancha tras una rendicion
    p.proximity = spec.proximity;
    p.life = spec.life;
    p.guided = guided;
    p.beam = a.weapon == WeaponKind::Spinal;
    p.cruise = spec.speed;
    p.turn = spec.turn;
    // El escudo electromagnetico confunde sus sensores: fallan mas, incluso el haz.
    const bool jammed = vessel_->ship.defense.field == ShieldKind::EM && FieldActive();
    const double error = AimError(rules_.combat, a.computerTier) * (jammed ? rules_.defense.emJamming : 1.0);
    const Vec3d dir = guided || (p.beam && !jammed) ? s.direction : Scatter(s.direction, error, bubble_->rng);
    p.position = position + dir * (a.radius + 0.5);
    p.origin = p.position;
    p.velocity = p.beam ? dir * spec.speed : a.velocity + dir * (guided ? spec.speed * 0.3 : spec.speed);
    bubble_->projectiles.push_back(p);
}

// ---- Estaciones en combate -----------------------------------------------------------------

// Una estacion se simula en la burbuja donde hay una nave en vuelo en su sistema (como su produccion).
bool GameSession::StationHosted(const Station& s) const {
    if (!Vulnerable(s.state) || !StationVisible(s)) return false;
    for (const Vessel& v : fleet_)
        if (v.phase == GamePhase::Flying && Here(v) && v.nearestSystem == s.site.system) return true;
    return false;
}

bool GameSession::OwnerPresent(const Station& s) const {
    if (s.owner.empty()) return true;
    for (const PlayerState& p : players_)
        if (p.connected && p.id == s.owner) return true;
    return false;
}

void GameSession::HurtStation(Station& s, double amount, const std::string& source) {
    const double scale = ModeInfo(world_.mode).damage;
    if (scale <= 0.0) return;
    const bool shielded = s.shield > 0.0;
    const StationHit hit = world_.stations.Hurt(s.id, amount * scale, OwnerPresent(s));
    if (hit.destroyed) Say(s.name + " destruida por " + source + ". Quedan sus escombros.", Audience::Everyone);
    else if (shielded && s.shield <= 0.0) Say(s.name + ": escudo agotado, bajo ataque de " + source + ".", Audience::Everyone);
}

// Un hostil dispara a una estacion: la misma balistica que contra una nave, sin guiado.
void GameSession::FireAtStation(Anomaly& a, const Vec3d& at, const Vec3d& velocity) {
    const WeaponRules spec = Scaled(rules_.combat, a.weapon, a.weaponTier);
    const Vec3d from = AnomalyPosition(a);
    const bool beam = a.weapon == WeaponKind::Spinal;
    const FiringSolution sol = Solve(from, a.velocity, at, velocity, spec.speed, beam, GravitySources(), a.computerTier, rules_.combat);
    a.stationCooldown = spec.cooldown * (1.0 + rules_.combat.jitter * Uniform(bubble_->stationRng, -1.0, 1.0));
    if (!sol.valid) return;
    Projectile p;
    p.kind = a.weapon;
    p.type = spec.type;
    p.team = TeamOf(a);
    p.owner = a.id;
    p.target = -1;
    p.damage = spec.damage * a.boost;
    p.proximity = spec.proximity;
    p.life = spec.life;
    p.beam = beam;
    p.cruise = spec.speed;
    const Vec3d dir = beam ? sol.direction : Scatter(sol.direction, AimError(rules_.combat, a.computerTier), bubble_->stationRng);
    p.position = from + dir * (a.radius + 0.5);
    p.origin = p.position;
    p.velocity = beam ? dir * spec.speed : a.velocity + dir * spec.speed;
    bubble_->projectiles.push_back(p);
}

// Las torretas de serie de una estacion disparan una salva a un hostil: armas de nave con el triple de dano.
void GameSession::StationVolley(Station& s, const Vec3d& at, const Vec3d& velocity, const Anomaly& target) {
    const StationRules& r = rules_.stations;
    const WeaponRules spec = Scaled(rules_.combat, WeaponKind::Turret, 1);
    const FiringSolution sol = Solve(at, velocity, AnomalyPosition(target), target.velocity, spec.speed, false, GravitySources(), 1, rules_.combat);
    s.cooldown = spec.cooldown * (1.0 + rules_.combat.jitter * Uniform(bubble_->stationRng, -1.0, 1.0));
    if (!sol.valid) return;
    const int turrets = world_.stations.Turrets(s);
    const int salvo = std::min(turrets, 8);  // en 8 proyectiles: mas torretas pesan mas, no cuestan mas
    for (int k = 0; k < salvo; ++k) {
        Projectile p;
        p.kind = WeaponKind::Turret;
        p.type = spec.type;
        p.team = 0;
        p.station = s.id;
        p.target = -1;
        p.damage = spec.damage * r.weaponDamage * turrets / salvo;
        p.proximity = spec.proximity;
        p.life = spec.life * r.rangeFactor;
        p.cruise = spec.speed;
        const Vec3d dir = Scatter(sol.direction, AimError(rules_.combat, 1), bubble_->stationRng);
        p.position = at + dir * (r.hitRadius + 0.5);
        p.origin = p.position;
        p.velocity = velocity + dir * spec.speed;  // sale con lo que ella lleva: va en su orbita
        bubble_->projectiles.push_back(p);
    }
}

void GameSession::UpdateStations(double seconds) {
    if (replica_ || world_.stations.All().empty()) return;
    struct Site { int id; Vec3d at, velocity; };
    std::vector<Site> sites;
    for (const Station& cs : world_.stations.All()) {
        if (!StationHosted(cs)) continue;
        const std::optional<TargetInfo> info = Resolve({Kind::Station, cs.site.system, cs.id});
        if (!info) continue;
        Station& s = *world_.stations.Find(cs.id);
        s.cooldown = std::max(s.cooldown - seconds, 0.0);
        sites.push_back({s.id, info->position, info->velocity});
    }
    if (sites.empty()) return;
    const GameMode& mode = ModeInfo(world_.mode);
    const bool aliensFire = mode.hostilesAttack && !Surrendered(world_.species, bubble_->simTime);
    const WeaponRules turret = Scaled(rules_.combat, WeaponKind::Turret, 1);
    for (Anomaly& a : world_.anomalies) {
        if (a.hull <= 0.0 || a.maxHull <= 0.0 || a.stance != Stance::Hostile || a.disabled) continue;
        const Vec3d where = AnomalyPosition(a);
        // Los hostiles armados atacan a la estacion que tengan a tiro, mas cerca primero.
        a.stationCooldown = std::max(a.stationCooldown - seconds, 0.0);
        if (aliensFire && a.armed && a.stationCooldown <= 0.0) {
            const WeaponRules spec = Scaled(rules_.combat, a.weapon, a.weaponTier);
            const Site* best = nullptr;
            double nearest = spec.range;
            for (const Site& site : sites) {
                const double d = Length(site.at - where);
                if (d < nearest) {
                    nearest = d;
                    best = &site;
                }
            }
            if (best) FireAtStation(a, best->at, best->velocity);
        }
        // Y cada estacion con las torretas listas dispara al hostil que tenga a tiro.
        for (const Site& site : sites) {
            Station& s = *world_.stations.Find(site.id);
            if (s.cooldown > 0.0 || !Vulnerable(s.state)) continue;
            if (Length(site.at - where) <= turret.range * rules_.stations.rangeFactor) StationVolley(s, site.at, site.velocity, a);
        }
    }
}

// Todo dano de armas a la nave pasa por aqui: primero el campo, luego los conos y al final el casco.
void GameSession::Hurt(DamageType type, double amount, const std::string& source, const Vec3d& toward, int attacker, const ZoneImpact* impact) {
    const GameMode& mode = ModeInfo(world_.mode);
    if (mode.damage <= 0.0 || vessel_->phase != GamePhase::Flying) return;
    vessel_->combatAge = 0.0;  // le han dado: esta en combate
    DefenseState& d = vessel_->ship.defense;
    const bool frontal = Dot(Heading(vessel_->ship), toward) > 0.0;
    const HitResult hit = AbsorbHit(d, rules_.defense, type, amount, frontal, FieldActive(), vessel_->ship.cargo.Get(Resource::Silicate));
    vessel_->ship.cargo.Add(Resource::Silicate, -hit.silicate);
    if (d.field != ShieldKind::Dust && d.field != ShieldKind::Love) d.heat = std::min(d.heat + hit.field * rules_.thermal.absorbHeat, rules_.thermal.maximum);  // la arena se traga ese calor
    if (d.field == ShieldKind::Love && hit.field > 0.0) {
        vessel_->ship.hull = std::min(vessel_->ship.hull + hit.field * rules_.defense.loveHeal, vessel_->rules.hull);
        vessel_->ship.energy = std::min(vessel_->ship.energy + hit.field * (1.0 - rules_.defense.loveHeal), vessel_->rules.energy);
        if (hit.reflected > 0.0) {
            if (Anomaly* a = FindAnomaly(attacker)) DamageAnomaly(*a, type, hit.reflected, 0);
        }
    }
    // La Tenacidad de quien manda resta casco perdido: con +15 % de resistencia, una parte de 1,15.
    const double taken = hit.hull * mode.damage / Factor(VesselBonus(IndexOf(*vessel_)), CrewStat::Tenacity);
    vessel_->ship.hull = std::max(vessel_->ship.hull - taken, 0.0);
    if (impact) WoundAt(taken, *impact);
    else WoundHull(taken, toward);
    // Una rafaga ocupa una sola linea del registro.
    const std::string lead = std::string("Impactos de ") + source + ": ";
    if (pilot_->log.empty() || pilot_->log.back().rfind(lead, 0) != 0) {
        vessel_->hitStreak = 0;
        vessel_->hitDamage = 0.0;
        vessel_->hitShield = 0.0;
    } else {
        const int mine = IndexOf(*vessel_);
        for (PlayerState& p : players_)
            if (p.vessel == mine && !p.log.empty() && p.log.back().rfind(lead, 0) == 0) p.log.pop_back();
    }
    ++vessel_->hitStreak;
    vessel_->hitDamage += taken;
    vessel_->hitShield += hit.field + hit.plates;
    std::string line = lead + std::to_string(vessel_->hitStreak) + " (" + Name(type) + "), -" + Fixed(vessel_->hitDamage, 0) + " de casco";
    if (vessel_->hitShield >= 0.5) line += ", " + Fixed(vessel_->hitShield, 0) + " parados por los escudos";
    Say(line + ".");
    if (vessel_->ship.hull <= 0.0) vessel_->lossReason = "Nave destruida por " + source + ".";
}

// El golpe cae en la zona de ese lado. No cambia el casco total: eso ya lo ha hecho quien llama.
// Un golpe directo en una zona roja hace mas dano: es donde mas duele.
void GameSession::WoundHull(double amount, const Vec3d& worldFrom, bool blunt) {
    if (amount <= 0.0 || vessel_->rules.hull <= 0.0) return;
    vessel_->directedLoss += amount;
    const Vec3d local = Normalize(vessel_->ship.orientation.Conjugate().ToMatrix().TransformDirection(worldFrom) + Vec3d{0, 0, 1e-9});
    const int zone = ZoneHitFrom(local, std::uniform_real_distribution<double>(0.0, 1.0)(bubble_->rng));
    RecordHit(zone, local, amount / vessel_->rules.hull, blunt);
    const double critical = ZoneInfo(zone).red != RedZone::None ? kCriticalHit : 1.0;
    WoundZone(zone, amount * critical / (vessel_->rules.hull * kZoneToughness));
}

// El golpe cae en la zona que encuentra su trayectoria, y su crater en ese punto.
void GameSession::WoundAt(double amount, const ZoneImpact& impact) {
    if (amount <= 0.0 || vessel_->rules.hull <= 0.0) return;
    vessel_->directedLoss += amount;
    RecordHit(impact.zone, impact.from, amount / vessel_->rules.hull, false, &impact.point);
    const double critical = ZoneInfo(impact.zone).red != RedZone::None ? kCriticalHit : 1.0;
    const double fraction = amount * critical / (vessel_->rules.hull * kZoneToughness);
    WoundPiece(impact.zone, impact.point, fraction / ZoneHardness(vessel_->ship, impact.zone));
    WoundZone(impact.zone, fraction);
}

int GameSession::ShootHull(const Vec3d& start, const Vec3d& end, double hullAmount) {
    const ZoneImpact impact = ProjectileImpact(start, end);
    if (hullAmount > 0.0) {
        vessel_->ship.hull = std::max(vessel_->ship.hull - hullAmount, 0.0);
        WoundAt(hullAmount, impact);
    }
    return impact.zone;
}

void GameSession::RecordHit(int zone, const Vec3d& localFrom, double intensity, bool blunt, const Vec3d* point) {
    if (intensity <= 0.0) return;
    HullHit h;
    if (point) {
        h.located = true;
        h.point = *point;
    }
    h.id = vessel_->nextHit++;
    h.zone = zone;
    h.from = localFrom;
    h.intensity = intensity;
    h.blunt = blunt;
    h.time = bubble_->simTime;
    h.absolute = vessel_->ship.position + engine_->GetWorld().origin;
    h.velocity = vessel_->ship.velocity + vessel_->ship.warpHeading * vessel_->ship.warpSpeed + vessel_->frame.velocity;
    h.orientation = vessel_->ship.orientation;
    vessel_->hullHits.push_back(h);
    // Se guardan los ultimos: un casco con mas agujeros que estos ya no se distingue.
    constexpr std::size_t kMaxHits = 48;
    if (vessel_->hullHits.size() > kMaxHits) vessel_->hullHits.erase(vessel_->hullHits.begin());
}

void GameSession::SpreadWound(double amount) {
    if (amount <= 0.0 || vessel_->rules.hull <= 0.0) return;
    for (int z = 0; z < kHullZoneCount; ++z) WoundZone(z, amount / vessel_->rules.hull);
}

// Una zona periferica que llega a 0 se suelta: sale despedida hacia fuera, girando, y se pierde.
// Lo que sobra del golpe, o lo que entra por el hueco de una zona ya perdida, sigue hacia dentro.
// Una zona roja a 0 apaga la nave o la hace estallar.
void GameSession::WoundZone(int zone, double fraction) {
    if (zone < 0 || zone >= kHullZoneCount || fraction <= 0.0) return;
    fraction /= ZoneHardness(vessel_->ship, zone);  // placas y refuerzos montados en ella
    const HullZoneInfo& info = ZoneInfo(zone);
    double& integrity = vessel_->ship.zones[static_cast<std::size_t>(zone)];
    if (ZoneLost(vessel_->ship.zones, zone)) {
        WoundZone(info.inner, fraction * kInnerShare);
        return;
    }
    const double excess = fraction - integrity;
    const bool wasStanding = integrity > 0.0;
    integrity = std::max(integrity - fraction, 0.0);
    vessel_->zoneHeat[static_cast<std::size_t>(zone)] = std::min(vessel_->zoneHeat[static_cast<std::size_t>(zone)] + 0.3 + fraction * 4.0, 1.0);
    if (integrity > 0.0 || vessel_->ship.hull <= 0.0) return;

    if (info.red != RedZone::None) {
        if (wasStanding) FailRedZone(zone);
        return;
    }
    if (!info.losable || !wasStanding) return;

    const auto toWorld = vessel_->ship.orientation.ToMatrix();
    const Vec3d out = Normalize(toWorld.TransformDirection(info.center + Vec3d{0, 0, 1e-3}));
    std::uniform_real_distribution<double> unit(-1.0, 1.0);
    const Vec3d pivot = CustomZoneLayout() ? CustomZoneLayout()->centers[static_cast<std::size_t>(zone)] : info.center;
    LostPiece piece;
    piece.zone = zone;
    piece.pivot = pivot;
    piece.absolute = vessel_->ship.position + toWorld.TransformDirection(pivot * 0.001) + engine_->GetWorld().origin;
    // Se lleva la velocidad de la nave y un empujon de unas decenas de m/s hacia fuera.
    piece.velocity = vessel_->ship.velocity + vessel_->ship.warpHeading * vessel_->ship.warpSpeed + vessel_->frame.velocity + (out + Vec3d{unit(bubble_->fx), unit(bubble_->fx), unit(bubble_->fx)} * 0.3) * 0.03;
    piece.orientation = vessel_->ship.orientation;
    piece.spinAxis = Normalize(Vec3d{unit(bubble_->fx), unit(bubble_->fx), unit(bubble_->fx)} + Vec3d{0, 0, 1e-3});
    piece.spin = 0.15 + 0.35 * std::fabs(unit(bubble_->fx));
    bubble_->lostPieces.push_back(piece);
    Say(std::string("Se ha desprendido ") + (info.masculine ? "el " : "la ") + info.name + ": solo se repone atracando en una estación propia.");

    // Con una bodega se va lo que llevaba: su parte de cada material.
    if (zone >= static_cast<int>(HullZone::Hold1) && zone <= static_cast<int>(HullZone::Hold6)) {
        const double share = 1.0 / static_cast<double>(HoldsLeft(vessel_->ship.zones) + 1);
        for (const Resource r : {Resource::Metal, Resource::Silicate, Resource::Ice, Resource::Gas, Resource::StellarMatter}) vessel_->ship.cargo.Add(r, -vessel_->ship.cargo.Get(r) * share);
    }
    if (zone == static_cast<int>(HullZone::WarpRing)) Say("Sin anillo no hay curvatura: solo queda el impulso.");
    LoseModules(zone, -1);
    if (excess > 0.0) WoundZone(info.inner, excess * kInnerShare);
}

void GameSession::FailRedZone(int zone) {
    if (vessel_->phase != GamePhase::Flying || vessel_->creative || ModeInfo(world_.mode).damage <= 0.0) return;
    vessel_->failedZone = zone;
    switch (static_cast<HullZone>(zone)) {
        case HullZone::Core:
            vessel_->lossReason = "El núcleo perdió la contención: la nave estalló desde dentro.";
            vessel_->warning.reset();
            LoseShip();
            break;
        case HullZone::Bridge: ShutDownShip("Puente destruido: la nave se quedó sin mando y se apagó."); break;
        default: ShutDownShip("Espina partida: la energía ya no llega a ningún sistema y la nave se apagó."); break;
    }
}

// Se apaga: sin motores ni luces, a la deriva y girando despacio. La pantalla final llega tras la
// cinematica (kShutdownSeconds).
void GameSession::ShutDownShip(const std::string& reason) {
    vessel_->lossReason = reason;
    vessel_->warning.reset();
    vessel_->phase = GamePhase::Adrift;
    vessel_->wreckAge = 0;
    vessel_->wreckPosition = vessel_->ship.position;
    std::uniform_real_distribution<double> unit(-1.0, 1.0);
    vessel_->driftVelocity = Heading(vessel_->ship) * 0.04 + Vec3d{unit(bubble_->rng), unit(bubble_->rng), unit(bubble_->rng)} * 0.01;
    vessel_->ship.angularRate = Normalize(Vec3d{unit(bubble_->rng), unit(bubble_->rng), unit(bubble_->rng)} + Vec3d{0, 1e-3, 0}) * 0.035;
    vessel_->autopilot.reset();
    vessel_->tracking.reset();
    vessel_->orbiting.reset();
    vessel_->dockPhase = DockPhase::None;
    vessel_->dockWanted = -1;
    BoardAll();
    vessel_->exploring = -1;
    CancelScan();
    CancelSilhouetteFocus();
    vessel_->ship.speed = 0;
    vessel_->ship.velocity = {};
    vessel_->ship.warpSpeed = 0;
    vessel_->ship.warpCharge = 0;
    vessel_->ship.throttle = 0;
    vessel_->ship.energy = 0;
    Say(reason);
    if (ModeInfo(world_.mode).permadeath) saveLost_ = true;
}

// La pieza de esa zona mas cercana al impacto se lleva su parte. Una pieza pequena (una antena, un
// mastil) se rompe antes que la zona entera; a 0 se suelta sola.
void GameSession::WoundPiece(int zone, const Vec3d& point, double fraction) {
    const ShipDesign& design = DesignOf(vessel_->ship);
    if (design.pieces.empty() || vessel_->ship.pieces.size() != design.pieces.size() || fraction <= 0.0) return;
    int best = -1;
    double nearest = 1e300;
    for (std::size_t i = 0; i < design.pieces.size(); ++i) {
        const DesignPiece& p = design.pieces[i];
        if (p.zone != zone || PieceLost(vessel_->ship, static_cast<int>(i))) continue;
        const double gap = PieceDistance(p, point);
        if (gap < nearest) {
            nearest = gap;
            best = static_cast<int>(i);
        }
    }
    if (best < 0) return;
    // Lo que aguanta va con su tamano frente al de la zona.
    double zoneSize = 1.0;
    for (const DesignPiece& p : design.pieces)
        if (p.zone == zone) zoneSize = std::max(zoneSize, p.radius);
    const double share = std::clamp(design.pieces[static_cast<std::size_t>(best)].radius / zoneSize, 0.12, 1.0);
    double& integrity = vessel_->ship.pieces[static_cast<std::size_t>(best)];
    integrity = std::max(integrity - fraction * 0.6 / share, 0.0);
    if (integrity <= 0.0 && !ZoneLost(vessel_->ship.zones, zone) && vessel_->ship.hull > 0.0) DetachPiece(best);
}

void GameSession::DetachPiece(int index) {
    const ShipDesign& design = DesignOf(vessel_->ship);
    if (index < 0 || index >= static_cast<int>(design.pieces.size())) return;
    const DesignPiece& p = design.pieces[static_cast<std::size_t>(index)];
    if (index < static_cast<int>(vessel_->ship.pieces.size())) vessel_->ship.pieces[static_cast<std::size_t>(index)] = 0.0;
    const auto toWorld = vessel_->ship.orientation.ToMatrix();
    std::uniform_real_distribution<double> unit(-1.0, 1.0);
    LostPiece piece;
    piece.zone = p.zone;
    piece.piece = index;
    piece.pivot = p.center;
    piece.absolute = vessel_->ship.position + toWorld.TransformDirection(p.center * 0.001) + engine_->GetWorld().origin;
    const Vec3d out = Normalize(toWorld.TransformDirection(p.center) + Vec3d{0, 0, 1e-6});
    piece.velocity = vessel_->ship.velocity + vessel_->ship.warpHeading * vessel_->ship.warpSpeed + vessel_->frame.velocity + (out + Vec3d{unit(bubble_->fx), unit(bubble_->fx), unit(bubble_->fx)} * 0.4) * 0.025;
    piece.orientation = vessel_->ship.orientation;
    piece.spinAxis = Normalize(Vec3d{unit(bubble_->fx), unit(bubble_->fx), unit(bubble_->fx)} + Vec3d{0, 0, 1e-3});
    piece.spin = 0.2 + 0.6 * std::fabs(unit(bubble_->fx));
    bubble_->lostPieces.push_back(piece);
    Say("Arrancada: " + PrettyName(p.name) + ".");
    LoseModules(-1, index);
}

// Un modulo cuya zona se pierde, o cuya pieza de montaje se suelta, se va con ella.
void GameSession::LoseModules(int zone, int piece) {
    const ShipDesign& design = DesignOf(vessel_->ship);
    bool changed = false;
    vessel_->ship.loadout.starter = false;  // lo perdido no vuelve solo
    for (std::size_t i = 0; i < vessel_->ship.loadout.modules.size() && i < design.slots.size(); ++i) {
        ShipModuleKind& m = vessel_->ship.loadout.modules[i];
        if (m == ShipModuleKind::None) continue;
        const ModuleSlot& s = design.slots[i];
        if ((zone >= 0 && s.zone == zone) || (piece >= 0 && s.piece == piece)) {
            Say(std::string("Perdido: ") + ModuleSpec(m).name + " (" + PrettyName(s.name) + ").");
            m = ShipModuleKind::None;
            if (i < vessel_->ship.loadout.ammo.size()) vessel_->ship.loadout.ammo[i] = 0;  // los misiles se van con la bahia
            changed = true;
        }
    }
    if (changed) SyncModuleWeapons();
}

// Cada torreta montada como modulo es un arma mas, con su recarga, al nivel de la torreta de serie.
void GameSession::SyncModuleWeapons() {
    int tier = vessel_->rules.weaponTier;
    for (const WeaponMount& m : vessel_->ship.weapons)
        if (m.slot < 0 && m.kind == WeaponKind::Turret) tier = m.tier;
    std::vector<WeaponMount> kept;
    for (const WeaponMount& m : vessel_->ship.weapons)
        if (m.slot < 0) kept.push_back(m);
    for (std::size_t i = 0; i < vessel_->ship.loadout.modules.size(); ++i) {
        if (vessel_->ship.loadout.modules[i] != ShipModuleKind::Turret || !SlotWorking(vessel_->ship, static_cast<int>(i))) continue;
        double cooldown = 0.0;
        for (const WeaponMount& m : vessel_->ship.weapons)
            if (m.slot == static_cast<int>(i)) cooldown = m.cooldown;
        kept.push_back({WeaponKind::Turret, tier, cooldown, static_cast<int>(i)});
    }
    vessel_->ship.weapons = std::move(kept);
}

void GameSession::RefitToDesign() {
    FitToDesign(vessel_->ship);
    SyncModuleWeapons();
}

bool GameSession::InstallModule(int slot, ShipModuleKind kind, std::string* why) {
    const auto fail = [&](const std::string& reason) {
        if (why) *why = reason;
        return false;
    };
    if (!CanRefit()) return fail("Los módulos se cambian atracado en una estación propia.");
    vessel_->ship.loadout.starter = false;  // desde aqui manda el jugador
    FitToDesign(vessel_->ship);
    const ShipDesign& design = DesignOf(vessel_->ship);
    if (slot < 0 || slot >= static_cast<int>(design.slots.size())) return fail("Esa ranura no existe.");
    const ModuleSlot& s = design.slots[static_cast<std::size_t>(slot)];
    if (kind != ShipModuleKind::None && ModuleSpec(kind).slot != s.kind) return fail(std::string(ModuleSpec(kind).name) + (s.kind == SlotKind::External ? " va por dentro, no en una ranura exterior." : " va por fuera, no en una bahía interior."));
    if (ZoneLost(vessel_->ship.zones, s.zone) || PieceLost(vessel_->ship, s.piece)) return fail("Esa parte del casco no está: hay que repararla antes.");
    ShipModuleKind& current = vessel_->ship.loadout.modules[static_cast<std::size_t>(slot)];
    if (current == kind) return fail("Ya está montado.");
    const ArmamentRules& arm = rules_.armament;
    const ShipModuleSpec& spec = ModuleSpec(kind);
    const bool free = vessel_->creative;  // en creativo no cuesta nada

    // Las bahias de drones de serie se cambian de hueco (MoveModule) pero no se sacan de la nave; si se ha
    // perdido alguna, volver a montarla es gratis hasta tener las de serie.
    int bays = 0;
    for (const ShipModuleKind m : vessel_->ship.loadout.modules) bays += m == ShipModuleKind::DroneBay ? 1 : 0;
    if (current == ShipModuleKind::DroneBay && kind != ShipModuleKind::DroneBay && bays <= vessel_->ship.loadout.starterBays)
        return fail("Las bahías de drones de serie no se sacan de la nave: cámbialas de hueco con «mover».");
    const bool starterBay = kind == ShipModuleKind::DroneBay && bays < vessel_->ship.loadout.starterBays;

    // Armas humanas: la clase de la nave las admite, el plano esta fabricado y hay elementos.
    const HumanWeaponSpec* weapon = HumanWeaponOf(arm, kind);
    if (weapon) {
        int spinal = 0;
        for (std::size_t j = 0; j < vessel_->ship.loadout.modules.size(); ++j) {
            const HumanWeaponSpec* other = j == static_cast<std::size_t>(slot) ? nullptr : HumanWeaponOf(arm, vessel_->ship.loadout.modules[j]);
            spinal += other && other->type == ArmType::RailSpinal ? 1 : 0;
        }
        std::string reason;
        if (!MountAllowed(arm, *weapon, vessel_->rules.classId, vessel_->rules.variant, spinal, &reason, s.heavyBase)) return fail(reason);
        if (!free && !HasBlueprint(vessel_->ship.loadout, BlueprintId(*weapon))) return fail(BlueprintName(BlueprintId(*weapon)) + ": se fabrica en la estación origami.");
        if (!free) {
            const std::string missing = MissingElements(vessel_->ship.elements, weapon->elements, 4);
            if (!missing.empty()) return fail("Faltan elementos: " + missing + ".");
        }
    }

    const double needMetal = starterBay ? 0.0 : spec.metal, needSilicate = starterBay ? 0.0 : spec.silicate;
    if (!free && kind != ShipModuleKind::None && (vessel_->ship.cargo.Get(Resource::Metal) < needMetal || vessel_->ship.cargo.Get(Resource::Silicate) < needSilicate))
        return fail(std::string("Faltan materiales: ") + spec.name + " pide " + MassText(needMetal) + " de metal y " + MassText(needSilicate) + " de silicato.");
    // Lo que se quita devuelve la mitad (tambien los elementos de un arma).
    if (!free && current != ShipModuleKind::None) {
        const ShipModuleSpec& old = ModuleSpec(current);
        vessel_->ship.cargo.Add(Resource::Metal, old.metal * arm.refund);
        vessel_->ship.cargo.Add(Resource::Silicate, old.silicate * arm.refund);
        if (const HumanWeaponSpec* oldWeapon = HumanWeaponOf(arm, current)) RefundElements(vessel_->ship.elements, oldWeapon->elements, 4, arm.refund);
    }
    if (!free) {
        vessel_->ship.cargo.Add(Resource::Metal, -needMetal);
        vessel_->ship.cargo.Add(Resource::Silicate, -needSilicate);
        if (weapon) PayElements(vessel_->ship.elements, weapon->elements, 4);
    }
    current = kind;
    vessel_->ship.loadout.ammo[static_cast<std::size_t>(slot)] = 0;  // los misiles de lo que estaba no pasan a lo nuevo
    vessel_->ship.loadout.cooldown[static_cast<std::size_t>(slot)] = 0.0;
    SyncModuleWeapons();
    Say(kind == ShipModuleKind::None ? "Desmontado: " + PrettyName(s.name) + "." : std::string("Montado: ") + spec.name + " en " + PrettyName(s.name) + ".");
    return true;
}

bool GameSession::MoveModule(int from, int to, std::string* why) {
    const auto fail = [&](const std::string& reason) {
        if (why) *why = reason;
        return false;
    };
    if (!CanRefit()) return fail("Los módulos se cambian atracado en una estación propia.");
    FitToDesign(vessel_->ship);
    const ShipDesign& design = DesignOf(vessel_->ship);
    const int count = static_cast<int>(design.slots.size());
    if (from < 0 || from >= count || to < 0 || to >= count) return fail("Esa ranura no existe.");
    if (from == to) return fail("Ya está ahí.");
    ShipModuleKind& source = vessel_->ship.loadout.modules[static_cast<std::size_t>(from)];
    ShipModuleKind& target = vessel_->ship.loadout.modules[static_cast<std::size_t>(to)];
    if (source != ShipModuleKind::DroneBay) return fail("Solo se mueven gratis las bahías de drones de serie; lo demás se desmonta y se vuelve a montar.");
    if (design.slots[static_cast<std::size_t>(to)].kind != SlotKind::External) return fail("Una bahía de drones va por fuera.");
    if (target != ShipModuleKind::None) return fail("Ese hueco está ocupado.");
    if (ZoneLost(vessel_->ship.zones, design.slots[static_cast<std::size_t>(to)].zone) || PieceLost(vessel_->ship, design.slots[static_cast<std::size_t>(to)].piece)) return fail("Esa parte del casco no está: hay que repararla antes.");
    if (DronesOut() > 0) return fail("Hay drones fuera: espera a que vuelvan.");
    vessel_->ship.loadout.starter = false;
    source = ShipModuleKind::None;
    target = ShipModuleKind::DroneBay;
    SyncDrones();  // los drones atracados pasan a la bahia nueva
    Say("Bahía de drones movida: " + PrettyName(design.slots[static_cast<std::size_t>(from)].name) + " a " + PrettyName(design.slots[static_cast<std::size_t>(to)].name) + ".");
    return true;
}

bool GameSession::FabricateBlueprint(int id, std::string* why) {
    const auto fail = [&](const std::string& reason) {
        if (why) *why = reason;
        return false;
    };
    if (id < 0 || id >= kBlueprintCount) return fail("Ese plano no existe.");
    if (HasBlueprint(vessel_->ship.loadout, id)) return fail("Ya está fabricado.");
    const Station* yard = DockedStation();
    if (!vessel_->creative && !(yard && yard->kind == StationKind::Shipyard)) return fail("Los planos se fabrican atracada en la estación origami.");
    const double energy = BlueprintEnergy(rules_.armament, id), metal = BlueprintMetal(rules_.armament, id);
    if (!vessel_->creative && (vessel_->ship.energy < energy || vessel_->ship.cargo.Get(Resource::Metal) < metal))
        return fail(BlueprintName(id) + " pide " + Fixed(energy, 0) + " EJ y " + MassText(metal) + " de metal.");
    if (!vessel_->creative) {
        vessel_->ship.energy -= energy;
        vessel_->ship.cargo.Add(Resource::Metal, -metal);
    }
    GrantBlueprint(vessel_->ship.loadout, id);
    Say(BlueprintName(id) + " fabricado.");
    return true;
}

int GameSession::ManufactureMissiles(int slot, int count, std::string* why) {
    const auto fail = [&](const std::string& reason) {
        if (why) *why = reason;
        return 0;
    };
    if (!CanRefit()) return fail("Los misiles se fabrican atracada en una estación propia.");
    FitToDesign(vessel_->ship);
    if (slot < 0 || slot >= static_cast<int>(vessel_->ship.loadout.modules.size())) return fail("Esa ranura no existe.");
    const HumanWeaponSpec* w = HumanWeaponOf(rules_.armament, vessel_->ship.loadout.modules[static_cast<std::size_t>(slot)]);
    if (!w || w->capacity <= 0) return fail("Esa ranura no lleva una bahía de misiles.");
    if (!SlotWorking(vessel_->ship, slot)) return fail("Esa bahía está dañada.");
    int& ammo = vessel_->ship.loadout.ammo[static_cast<std::size_t>(slot)];
    const int room = MissileRoom(*w, ammo);
    if (room <= 0) return fail("La bahía ya está llena.");
    int n = count <= 0 ? room : std::min(count, room);
    // Se fabrican los que alcancen: el limite es lo que haya de energia, de metal o del elemento mas escaso.
    if (!vessel_->creative) {
        const MissileCost one = MissileBatch(*w, 1);
        while (n > 0) {
            const MissileCost c = MissileBatch(*w, n);
            if (vessel_->ship.energy >= c.energy && vessel_->ship.cargo.Get(Resource::Metal) >= c.metal && MissingElements(vessel_->ship.elements, w->missile, 3, n).empty()) break;
            --n;
        }
        if (n <= 0) {
            const std::string missing = MissingElements(vessel_->ship.elements, w->missile, 3, 1);
            if (!missing.empty()) return fail("Faltan elementos para un misil: " + missing + ".");
            return fail(std::string("Un misil pide ") + Fixed(one.energy, 1) + " EJ y " + MassText(one.metal) + " de metal.");
        }
        const MissileCost c = MissileBatch(*w, n);
        vessel_->ship.energy -= c.energy;
        vessel_->ship.cargo.Add(Resource::Metal, -c.metal);
        PayElements(vessel_->ship.elements, w->missile, 3, n);
    }
    ammo += n;
    Say(std::to_string(n) + (n == 1 ? " misil fabricado" : " misiles fabricados") + " para " + PrettyName(DesignOf(vessel_->ship).slots[static_cast<std::size_t>(slot)].name) + ".");
    return n;
}

bool GameSession::SetPointDefense(int points, std::string* why) {
    const auto fail = [&](const std::string& reason) {
        if (why) *why = reason;
        return false;
    };
    if (!CanRefit()) return fail("La defensa puntual se monta atracada en una estación propia.");
    const int capacity = PointDefenseCapacity();
    if (points < 0 || points > capacity) return fail("Esta nave tiene " + std::to_string(capacity) + " puntos de defensa.");
    const int delta = points - vessel_->ship.loadout.pointDefense;
    if (delta == 0) return fail("Ya están montados.");
    const double metal = delta * rules_.armament.pointMass;
    if (!vessel_->creative && delta > 0 && vessel_->ship.cargo.Get(Resource::Metal) < metal) return fail("Faltan materiales: " + MassText(metal) + " de metal.");
    if (!vessel_->creative) vessel_->ship.cargo.Add(Resource::Metal, delta > 0 ? -metal : -metal * rules_.armament.refund);  // quitar devuelve la mitad
    vessel_->ship.loadout.pointDefense = points;
    Say("Defensa puntual: " + std::to_string(points) + " de " + std::to_string(capacity) + " puntos.");
    return true;
}

int GameSession::PointDefenseCapacity() const { return DefensePoints(rules_.armament, vessel_->rules.classId, vessel_->rules.variant); }

double GameSession::PointDefenseRate() const {
    int platforms = 0;
    for (std::size_t i = 0; i < vessel_->ship.loadout.modules.size(); ++i)
        platforms += vessel_->ship.loadout.modules[i] == ShipModuleKind::PointDefensePlatform && SlotWorking(vessel_->ship, static_cast<int>(i)) ? 1 : 0;
    return game::PointDefenseRate(rules_.armament, vessel_->ship.loadout.pointDefense, platforms);
}

bool GameSession::FireModule(int slot, const TargetRef& target, std::string* why, bool quiet) {
    const auto fail = [&](const std::string& reason) {
        if (why) *why = reason;
        if (!quiet) Say(reason);
        return false;
    };
    if (vessel_->phase != GamePhase::Flying || AnyOnFoot()) return false;
    if (slot < 0 || slot >= static_cast<int>(vessel_->ship.loadout.modules.size())) return fail("Esa ranura no existe.");
    const HumanWeaponSpec* w = HumanWeaponOf(rules_.armament, vessel_->ship.loadout.modules[static_cast<std::size_t>(slot)]);
    if (!w) return fail("Esa ranura no lleva un arma humana.");
    const std::string name = w->name;
    if (!SlotWorking(vessel_->ship, slot)) return fail(name + ": dañada.");
    const Anomaly* a = target.kind == Kind::Anomaly ? FindAnomaly(target.index) : nullptr;
    if (!a || a->maxHull <= 0.0 || a->hull <= 0.0) return fail("Sin blanco: fija una nave o un bastión.");
    if (vessel_->ship.warpSpeed > rules_.drive.impulseSpeed) return fail("No se puede disparar con la burbuja formada.");
    if (Overheated()) return fail(name + ": sobrecalentada, espera a que baje el calor.");
    double& cooldown = vessel_->ship.loadout.cooldown[static_cast<std::size_t>(slot)];
    int& ammo = vessel_->ship.loadout.ammo[static_cast<std::size_t>(slot)];
    if (cooldown > 0.0) return fail(name + ": recargando.");
    if (w->capacity > 0 && ammo <= 0) return fail(name + ": sin misiles; se fabrican atracada.");
    if (Length(AnomalyPosition(*a) - vessel_->ship.position) > w->range) return fail(name + ": fuera de alcance (" + Fixed(w->range / 1000.0, 0) + " mil km).");
    if (vessel_->ship.energy < w->energy) return fail(name + ": sin energía para disparar.");
    const FiringSolution s = Solve(vessel_->ship.position, ShipVelocity(), AnomalyPosition(*a), a->velocity, w->speed, false, GravitySources(), vessel_->ship.computerTier, rules_.combat);
    if (!s.valid) return fail(name + ": sin solución de tiro.");

    Vec3d direction = s.direction;
    if (w->type == ArmType::RailSpinal) {
        // Fija al eje: dispara por donde mira el casco, y solo si el blanco esta en la mira.
        const double miss = std::acos(std::clamp(Dot(Heading(vessel_->ship), s.direction), -1.0, 1.0)) * Length(AnomalyPosition(*a) - vessel_->ship.position);
        if (miss > w->proximity) return fail(name + ": el blanco no está en el eje; gira la nave.");
        direction = Heading(vessel_->ship);
    }
    if (w->turn <= 0.0) direction = Scatter(direction, AimError(rules_.combat, vessel_->ship.computerTier) * w->aimError * (w->type == ArmType::RailSpinal ? 1.0 : AimSpread(vessel_->ship.zones)), bubble_->rng);

    vessel_->combatAge = 0.0;
    vessel_->ship.energy -= w->energy;
    cooldown = w->cooldown;
    if (w->capacity > 0) --ammo;
    vessel_->ship.defense.heat = std::min(vessel_->ship.defense.heat + w->heat, rules_.thermal.maximum);
    Projectile p;
    p.kind = w->turn > 0.0 ? WeaponKind::Missile : WeaponKind::Turret;
    p.type = w->damageType;
    p.team = 0;
    p.owner = 0;
    p.ship = vessel_->id;
    p.target = a->id;
    p.damage = w->damage * Factor(VesselBonus(IndexOf(*vessel_)), CrewStat::Audacity);
    p.proximity = w->proximity;
    p.life = w->life;
    p.guided = w->turn > 0.0;
    p.cruise = w->speed;
    p.turn = w->turn;
    const ShipDesign& design = DesignOf(vessel_->ship);
    p.position = vessel_->ship.position + vessel_->ship.orientation.ToMatrix().TransformDirection(design.slots[static_cast<std::size_t>(slot)].position * 0.001) + direction * 0.03;
    p.origin = p.position;
    p.velocity = ShipVelocity() + direction * (p.guided ? w->speed * 0.3 : w->speed);
    bubble_->projectiles.push_back(p);
    return true;
}

bool GameSession::SetImpulseEngine(int tier, std::string* why) {
    const auto fail = [&](const std::string& reason) {
        if (why) *why = reason;
        return false;
    };
    if (!CanRefit()) return fail("El motor se cambia atracado en una estación propia.");
    if (tier < 1 || tier > kImpulseEngineCount) return fail("Ese motor no existe.");
    if (tier == vessel_->ship.loadout.engine) return fail("Ya lleva ese motor.");
    const ImpulseEngineSpec& next = ImpulseEngine(tier);
    const ImpulseEngineSpec& old = ImpulseEngine(vessel_->ship.loadout.engine);
    const double metal = vessel_->creative ? 0.0 : next.metal - old.metal * 0.5, silicate = vessel_->creative ? 0.0 : next.silicate - old.silicate * 0.5;
    if (vessel_->ship.cargo.Get(Resource::Metal) < metal || vessel_->ship.cargo.Get(Resource::Silicate) < silicate)
        return fail(std::string("Faltan materiales: ") + next.name + " pide " + Fixed(std::max(metal, 0.0), 0) + " kt de metal y " + Fixed(std::max(silicate, 0.0), 0) + " de silicato.");
    vessel_->ship.cargo.Add(Resource::Metal, -metal);
    vessel_->ship.cargo.Add(Resource::Silicate, -silicate);
    vessel_->ship.loadout.engine = tier;
    Say(std::string("Motor de impulso: ") + next.name + ".");
    return true;
}

void GameSession::DamageZone(int zone, double hullAmount, const Vec3d* from) {
    if (zone < 0 || zone >= kHullZoneCount || hullAmount <= 0.0) return;
    vessel_->ship.hull = std::max(vessel_->ship.hull - hullAmount, 0.0);
    vessel_->directedLoss += hullAmount;
    if (from) RecordHit(zone, Normalize(*from + Vec3d{0, 0, 1e-9}), hullAmount / vessel_->rules.hull, false);
    WoundZone(zone, hullAmount / (vessel_->rules.hull * kZoneToughness));
}

void GameSession::UpdateLostPieces(double seconds, double realSeconds) {
    for (Vessel& v : fleet_) {
        if (!Here(v)) continue;
        for (int z = 0; z < kHullZoneCount; ++z) v.zoneHeat[static_cast<std::size_t>(z)] *= std::exp(-realSeconds / 6.0);
        for (HullHit& h : v.hullHits) h.age += realSeconds;
    }
    for (Anomaly& a : world_.anomalies)
        for (double& h : a.zoneHeat) h *= std::exp(-realSeconds / 6.0);
    for (LostPiece& p : bubble_->lostPieces) {
        p.absolute += p.velocity * seconds;
        p.orientation = Quatd::FromAxisAngle(p.spinAxis, p.spin * seconds) * p.orientation;
        p.age += realSeconds;
    }
    for (Wreck& w : bubble_->wrecks) {
        w.absolute += w.velocity * seconds + w.drift * realSeconds;
        w.age += realSeconds;
    }
    bubble_->wrecks.erase(std::remove_if(bubble_->wrecks.begin(), bubble_->wrecks.end(), [&](const Wreck& w) { return w.age > rules_.destruction.wreckMemory; }), bubble_->wrecks.end());
    // Pasado un rato, o lejos de la nave que se mira, ya no se ve: se olvida.
    const Vec3d ship = vessel_->ship.position + engine_->GetWorld().origin;
    bubble_->lostPieces.erase(std::remove_if(bubble_->lostPieces.begin(), bubble_->lostPieces.end(), [&](const LostPiece& p) { return p.age > 120.0 || Length(p.absolute - ship) > 2.0e4; }), bubble_->lostPieces.end());
}

// Un impacto en una nave o un bastion. Si estaba en calma, ahora deja de estarlo.
void GameSession::Strike(Anomaly& a, const Projectile& p, const ZoneImpact* impact) { DamageAnomaly(a, p.type, p.damage, p.team, impact); }

void GameSession::DamageAnomaly(Anomaly& a, DamageType type, double amount, int team, const ZoneImpact* impact) {
    if (a.hull <= 0.0) return;
    // Primero cambia de bando: una neutral atacada pasa a su modelo hostil, y en el caen las zonas.
    if (team == 0 && a.stance != Stance::Hostile) {
        a.stance = Stance::Hostile;
        Say(a.name + " responde al fuego.");
    }
    const double taken = ShieldAnomaly(a, rules_.defense, type, amount);
    a.hull -= taken;
    // Atacar sube la alerta de la region, en proporcion al dano (en cascos de fragata ligera).
    if (team == 0) RaiseAlert(world_.species, a.system, rules_.alert.attackRaise * std::max(taken, 0.0) / rules_.anomalies.referenceHull, bubble_->simTime, rules_.alert);
    const ZoneLayout* layout = ZonesOf(a);
    if (impact && layout && taken > 0.0 && a.maxHull > 0.0) {
        if (team == 0) {
            ++pilot_->lastStrike.serial;
            pilot_->lastStrike.anomaly = a.id;
            pilot_->lastStrike.zone = impact->zone;
            pilot_->lastStrike.point = impact->point;
            pilot_->strikeAge = 0.0;
            TrackStrike();
        }
        if (a.hull > 0.0) {
            // Las mismas cuentas que en la nave: una zona aguanta kZoneToughness de su casco entero.
            const double critical = ZoneInfo(impact->zone).red != RedZone::None ? kCriticalHit : 1.0;
            WoundAnomaly(a, impact->zone, taken * critical / (a.maxHull * kZoneToughness), team);
        }
    }
    if (a.hull > 0.0) return;
    a.hull = 0.0;
    if (team != 0) return;
    ++pilot_->kills;
    const double loot = a.kind == AnomalyKind::AlienStation ? rules_.anomalies.stationLoot : rules_.anomalies.shipLoot;
    vessel_->ship.cargo.Add(Resource::Metal, loot);
    Say(a.name + " destruida. Restos: +" + MassText(loot) + " de metal.");
    OnAlienDestroyed(a);
}

// Lo que pasa en la especie al perder una nave o una estacion a manos del jugador.
void GameSession::OnAlienDestroyed(const Anomaly& a) {
    const int level = a.kind == AnomalyKind::AlienStation ? a.stationLevel : 0;
    if (level == kHangarLevel) {
        // Un hangar militar: la alerta llega a los sistemas de alrededor, no solo a su region.
        const World& w = engine_->GetWorld();
        std::vector<Vec3d> positions;
        positions.reserve(w.sectors.size());
        for (const auto& sector : w.sectors) positions.push_back(w.scene.WorldPosition(sector));
        RaiseAlert(world_.species, a.system, DestroyRaise(rules_.alert, level), bubble_->simTime, rules_.alert, &positions, rules_.alert.hangarSpread);
        Say("La destrucción del hangar militar extiende la alerta a " + std::to_string(rules_.alert.hangarSpread) + " sistemas.");
    } else {
        RaiseAlert(world_.species, a.system, DestroyRaise(rules_.alert, level), bubble_->simTime, rules_.alert);
    }
    if (TriggersSurrender(a)) {
        BeginSurrender(world_.species, bubble_->simTime, rules_.alert);
        Say("La flota alienígena se detiene: rendición temporal. Cuando vuelva, lo hará más fuerte.", Audience::Everyone);
    }
}

// Como WoundZone en la nave: una zona periferica a 0 se suelta y sale girando; lo que sobra, y lo que
// entra por el hueco de una zona ya perdida o que su modelo no tiene, sigue hacia la zona de dentro.
void GameSession::WoundAnomaly(Anomaly& a, int zone, double fraction, int team) {
    const ZoneLayout* layout = ZonesOf(a);
    if (!layout || zone < 0 || zone >= kHullZoneCount || fraction <= 0.0 || a.hull <= 0.0) return;
    const HullZoneInfo& info = ZoneInfo(zone);
    const std::size_t z = static_cast<std::size_t>(zone);
    if (!ZonePresent(*layout, zone)) {
        WoundAnomaly(a, info.inner, fraction, team);
        return;
    }
    double& integrity = a.zones[z];
    if (ZoneLost(a.zones, zone)) {
        WoundAnomaly(a, info.inner, fraction * kInnerShare, team);
        return;
    }
    const double excess = fraction - integrity;
    const bool wasStanding = integrity > 0.0;
    integrity = std::max(integrity - fraction, 0.0);
    a.zoneHeat[z] = std::min(a.zoneHeat[z] + 0.3 + fraction * 4.0, 1.0);
    if (integrity > 0.0) return;

    if (info.red != RedZone::None) {
        if (wasStanding) FailAnomalyZone(a, zone, team);
        return;
    }
    if (!info.losable || !wasStanding) return;

    const Quatd turn = Quatd::FromAxisAngle({0, 1, 0}, static_cast<double>(a.yaw));
    const Vec3d pivot = layout->centers[z];
    const Vec3d out = Normalize(turn.ToMatrix().TransformDirection(pivot + Vec3d{0, 0, 1e-3}));
    std::uniform_real_distribution<double> unit(-1.0, 1.0);
    LostPiece piece;
    piece.zone = zone;
    piece.model = AlienModelOf(a);
    piece.pivot = pivot;
    piece.absolute = AnomalyPosition(a) + turn.ToMatrix().TransformDirection(pivot * 0.001) + engine_->GetWorld().origin;
    piece.velocity = a.velocity + (out + Vec3d{unit(bubble_->fx), unit(bubble_->fx), unit(bubble_->fx)} * 0.3) * 0.03;
    piece.orientation = turn;
    piece.spinAxis = Normalize(Vec3d{unit(bubble_->fx), unit(bubble_->fx), unit(bubble_->fx)} + Vec3d{0, 0, 1e-3});
    piece.spin = 0.15 + 0.35 * std::fabs(unit(bubble_->fx));
    bubble_->lostPieces.push_back(piece);
    if (team == 0) Say(a.name + " pierde " + ZoneLabel(layout, zone, true) + ".");
    if (excess > 0.0) WoundAnomaly(a, info.inner, excess * kInnerShare, team);
}

// El nucleo a 0 la hace estallar; la espina o el puente (en un bastion, su corazon) la dejan apagada.
void GameSession::FailAnomalyZone(Anomaly& a, int zone, int team) {
    const ZoneLayout* layout = ZonesOf(a);
    if (ZoneInfo(zone).red == RedZone::Explode) {
        if (team == 0) Say(a.name + ": " + ZoneLabel(layout, zone, true) + " revienta.");
        a.hull = 0.0;  // DamageAnomaly, que es quien llega aqui, hace las cuentas de la destruccion
        return;
    }
    if (a.disabled) return;
    a.disabled = true;
    a.pursuing = false;
    if (team == 0) Say(a.name + " queda apagada: ha perdido " + ZoneLabel(layout, zone, true) + ".");
}

int GameSession::ShootAnomaly(int id, const Vec3d& start, const Vec3d& end, double hullAmount) {
    Anomaly* a = FindAnomaly(id);
    if (!a || a->hull <= 0.0) return -1;
    if (a->stance != Stance::Hostile) {
        a->stance = Stance::Hostile;
        Say(a->name + " responde al fuego.");
    }
    const ZoneLayout* layout = ZonesOf(*a);
    if (!layout) return -1;
    const ZoneImpact impact = ProjectileImpact(*layout, start, end);
    HitAnomalyUnshielded(*a, impact, hullAmount);
    return impact.zone;
}

bool GameSession::StrikeAnomaly(int id, DamageType type, double amount) {
    Anomaly* a = FindAnomaly(id);
    if (!a || a->hull <= 0.0) return false;
    DamageAnomaly(*a, type, amount, 0);
    return true;
}

bool GameSession::DamageAnomalyZone(int id, int zone, double hullAmount) {
    Anomaly* a = FindAnomaly(id);
    if (!a || a->hull <= 0.0 || zone < 0 || zone >= kHullZoneCount || hullAmount <= 0.0) return false;
    if (a->stance != Stance::Hostile) {
        a->stance = Stance::Hostile;
        Say(a->name + " responde al fuego.");
    }
    const ZoneLayout* layout = ZonesOf(*a);
    if (!layout) return false;
    ZoneImpact impact;
    impact.zone = zone;
    impact.point = layout->centers[static_cast<std::size_t>(zone)];
    impact.from = Normalize(impact.point + Vec3d{0, 0, 1e-6});
    HitAnomalyUnshielded(*a, impact, hullAmount);
    return true;
}

// Sin escudos: lo que se pide es lo que llega al casco.
void GameSession::HitAnomalyUnshielded(Anomaly& a, const ZoneImpact& impact, double hullAmount) {
    if (hullAmount <= 0.0) return;
    const double shield = a.shieldCharge;
    a.shieldCharge = 0.0;
    DamageAnomaly(a, DamageType::Kinetic, hullAmount, 0, &impact);
    a.shieldCharge = shield;
}

void GameSession::SetCinematic(bool on) {
    if (on == pilot_->cinematic) return;
    pilot_->cinematic = on;
    Say(on ? "Modo cinemática: la cámara seguirá cada impacto en el blanco." : "Modo cinemática desactivado.");
}

bool GameSession::CinematicView() const {
    return pilot_->cinematic && pilot_->lastStrike.serial > 0 && pilot_->strikeAge < rules_.cinematic.seconds && vessel_->phase == GamePhase::Flying && !pilot_->onFoot;
}

void GameSession::TrackStrike() {
    const Anomaly* a = pilot_->lastStrike.anomaly >= 0 ? FindAnomaly(pilot_->lastStrike.anomaly) : nullptr;
    if (!a) return;
    pilot_->lastStrike.target = AnomalyPosition(*a) + engine_->GetWorld().origin;
    pilot_->lastStrike.yaw = static_cast<double>(a->yaw);
    if (const ZoneLayout* layout = ZonesOf(*a)) pilot_->lastStrike.size = Length(layout->extent) * 0.001;
}

// Gira sobre Y (rumbo) y luego sobre X (cabeceo): +Z acaba en forward y no hay alabeo.
Quatd CameraLooking(const Vec3d& forward) {
    const double length = Length(forward);
    const Vec3d d = length > 1e-12 ? forward * (1.0 / length) : Vec3d{0, 0, 1};
    const double heading = std::atan2(d.x, d.z);
    const double pitch = std::atan2(-d.y, std::sqrt(d.x * d.x + d.z * d.z));
    return (Quatd::FromAxisAngle({0, 1, 0}, heading) * Quatd::FromAxisAngle({1, 0, 0}, pitch)).Normalized();
}

// La camara, a un lado del golpe y algo por encima, da vueltas despacio alrededor del blanco.
bool GameSession::CinematicShot(Vec3d& eye, Quatd& look) const {
    if (!CinematicView()) return false;
    const CinematicRules& r = rules_.cinematic;
    const Vec3d target = pilot_->lastStrike.target - engine_->GetWorld().origin;
    const Quatd turn = Quatd::FromAxisAngle({0, 1, 0}, pilot_->lastStrike.yaw);
    const Vec3d hit = target + turn.ToMatrix().TransformDirection(pilot_->lastStrike.point * 0.001);
    // Empieza del lado del golpe; si dio en el centro, del lado de la nave.
    Vec3d side = hit - target;
    side.y = 0.0;
    if (Length(side) < 1e-6) {
        side = vessel_->ship.position - target;
        side.y = 0.0;
    }
    if (Length(side) < 1e-9) side = Vec3d{1, 0, 0};
    const Vec3d around = Quatd::FromAxisAngle({0, 1, 0}, pilot_->strikeAge * r.orbitRate).ToMatrix().TransformDirection(Normalize(side));
    const double distance = std::max(pilot_->lastStrike.size * r.distance, r.minimum);
    eye = hit + around * distance + Vec3d{0, -distance * 0.35, 0};  // arriba es -Y
    look = CameraLooking(hit - eye);
    return true;
}

void GameSession::UpdateCombat(double seconds) {
    for (Vessel& v : fleet_) {
        if (v.phase != GamePhase::Flying || !Here(v)) continue;
        for (WeaponMount& m : v.ship.weapons) m.cooldown = std::max(m.cooldown - seconds, 0.0);
        for (double& c : v.ship.loadout.cooldown) c = std::max(c - seconds, 0.0);
    }
    if (bubble_->projectiles.empty()) {
        ReapAnomalies();  // una anomalia sin casco se retira aunque no vuele nada
        return;
    }
    const GameMode& mode = ModeInfo(world_.mode);

    // Las torretas derriban misiles y drones que se acerquen: las de los jugadores y las de los hostiles.
    // Y la defensa puntual de cada nave (puntos y plataformas, Armament.h), que se suma a sus torretas.
    struct Defender { Vec3d position; int team; double rate; int vessel; };  // rate: probabilidad por segundo
    std::vector<Defender> defenders;
    for (std::size_t i = 0; i < fleet_.size(); ++i) {
        if (fleet_[i].phase != GamePhase::Flying || !Here(fleet_[i])) continue;
        const Using mine(*this, static_cast<int>(i));
        int tier = 0;
        for (const WeaponMount& m : vessel_->ship.weapons)
            if (m.kind == WeaponKind::Turret) tier = std::max(tier, m.tier);
        const double rate = rules_.combat.defenseRate * tier + PointDefenseRate();
        if (rate > 0.0) defenders.push_back({vessel_->ship.position, 0, rate, static_cast<int>(i)});
    }
    for (const Anomaly& a : world_.anomalies) {
        if (!mode.hostilesAttack || !a.armed || a.disabled || a.hull <= 0.0 || a.weapon != WeaponKind::Turret || a.stance != Stance::Hostile) continue;
        defenders.push_back({AnomalyPosition(a), TeamOf(a), rules_.combat.defenseRate * a.weaponTier, -1});
    }
    for (Projectile& p : bubble_->projectiles) {
        if (!p.guided || p.dead) continue;
        for (const Defender& d : defenders) {
            if (d.team == p.team || Length(p.position - d.position) > rules_.combat.defenseRange) continue;
            if (Uniform(bubble_->rng, 0.0, 1.0) < 1.0 - std::exp(-d.rate * seconds)) {
                p.dead = true;
                if (d.vessel >= 0) {
                    const Using mine(*this, d.vessel);
                    Say(std::string(Name(p.kind)) + " enemigo derribado.");
                }
                break;
            }
        }
    }
    StepProjectiles(seconds);
}

// Cada proyectil avanza en tramos cortos y se comprueba todo el recorrido: uno rapido no atraviesa nada.
void GameSession::StepProjectiles(double seconds) {
    if (bubble_->projectiles.empty() || seconds <= 0.0) {
        ReapAnomalies();  // una anomalia sin casco se retira aunque no vuele nada
        return;
    }
    const std::vector<GravitySource> sources = GravitySources();
    const int parts = std::clamp(static_cast<int>(std::ceil(seconds / 0.25)), 1, 120);
    const double dt = seconds / parts;
    // Las naves en vuelo: pueden recibir un proyectil enemigo. Entre naves de jugadores no hay fuego.
    struct Hull { int index; int id; Vec3d velocity; };
    std::vector<Hull> hulls;
    for (std::size_t i = 0; i < fleet_.size(); ++i)
        if (fleet_[i].phase == GamePhase::Flying && Here(fleet_[i])) hulls.push_back({static_cast<int>(i), fleet_[i].id, VelocityOf(fleet_[i])});

    // Las naves y las anomalias ya se movieron este paso: aqui se retrocede hasta el principio de el.
    std::vector<Anomaly*> targets;
    std::vector<Vec3d> ends;
    for (Anomaly& a : world_.anomalies) {
        if (a.maxHull <= 0.0 || a.hull <= 0.0) continue;
        targets.push_back(&a);
        ends.push_back(AnomalyPosition(a));
    }
    // Las estaciones de este sistema: las alcanza el fuego de los hostiles (el de los jugadores y el de
    // sus propias torretas es amigo). Quietas durante el paso.
    struct StationBody { int id; Vec3d at, velocity; double radius; };
    std::vector<StationBody> bodies;
    if (!replica_ && std::any_of(bubble_->projectiles.begin(), bubble_->projectiles.end(), [](const Projectile& p) { return p.team != 0 && !p.dead; }))
        for (const Station& s : world_.stations.All()) {
            if (!StationHosted(s)) continue;
            if (const std::optional<TargetInfo> info = Resolve({Kind::Station, s.site.system, s.id}))
                bodies.push_back({s.id, info->position, info->velocity, std::max(rules_.stations.hitRadius, info->radius)});
        }
    for (int part = 1; part <= parts; ++part) {
        const double back = seconds - part * dt;  // lo que falta para el final del paso
        for (Projectile& p : bubble_->projectiles) {
            if (p.dead) continue;
            Vec3d tp, tv;
            bool have = false;
            if (p.guided && p.target == 0) {
                for (const Hull& h : hulls) {
                    if (h.id != p.ship) continue;
                    tp = fleet_[static_cast<std::size_t>(h.index)].ship.position - h.velocity * back;
                    tv = h.velocity;
                    have = true;
                    break;
                }
            } else if (p.guided && p.target > 0) {
                for (std::size_t i = 0; i < targets.size(); ++i) {
                    if (targets[i]->id != p.target || targets[i]->hull <= 0.0) continue;
                    tp = ends[i] - targets[i]->velocity * back;
                    tv = targets[i]->velocity;
                    have = true;
                    break;
                }
            }
            const Vec3d from = p.position;
            StepProjectile(p, sources, rules_.combat, dt, have ? &tp : nullptr, have ? &tv : nullptr);
            p.age += dt;
            const auto finish = [&](bool hit) {
                p.dead = true;
                bubble_->impacts.push_back({p.position, p.origin, p.type, p.beam, hit, 0.0});
            };
            if (p.life <= 0.0) {
                if (p.beam) finish(false);  // el haz se ve aunque no de en nada
                else p.dead = true;
                continue;
            }
            for (const GravitySource& s : sources) {
                if (!p.dead && SegmentNear(from, p.position, s.position, s.radius)) finish(true);  // se estrella
            }
            if (p.dead) continue;
            if (p.team != 0) {
                for (const Hull& h : hulls) {
                    const Vessel& v = fleet_[static_cast<std::size_t>(h.index)];
                    if (v.phase != GamePhase::Flying || !SegmentNear(from, p.position, v.ship.position - h.velocity * back, v.rules.radius + p.proximity)) continue;
                    const Using struck(*this, h.index);
                    const Anomaly* owner = FindAnomaly(p.owner);
                    const Vec3d relative = p.velocity - h.velocity;
                    const Vec3d toward = Length(relative) > 1e-9 ? relative * (-1.0 / Length(relative)) : Normalize(p.origin - vessel_->ship.position);
                    // Donde da de verdad: el tramo recorrido en este paso, visto desde la nave (que tambien
                    // se ha movido), en metros del modelo. La trayectoria decide la zona, no el atacante.
                    const Vec3d center = vessel_->ship.position - h.velocity * back;
                    const auto toModel = vessel_->ship.orientation.Conjugate().ToMatrix();
                    const Vec3d start = toModel.TransformDirection(from - (center - h.velocity * dt)) * 1000.0;
                    const Vec3d end = toModel.TransformDirection(p.position - center) * 1000.0;
                    const ZoneImpact impact = ProjectileImpact(start, end);
                    Hurt(p.type, p.damage, owner ? owner->name : std::string("fuego enemigo"), toward, p.owner, &impact);
                    finish(true);
                    break;
                }
                if (p.dead) continue;
                for (const StationBody& b : bodies) {
                    Station* s = world_.stations.Find(b.id);
                    if (!s || !Vulnerable(s->state) || !SegmentNear(from, p.position, b.at - b.velocity * back, b.radius + p.proximity)) continue;
                    const Anomaly* owner = FindAnomaly(p.owner);
                    HurtStation(*s, p.damage, owner ? owner->name : std::string("fuego enemigo"));
                    finish(true);
                    break;
                }
                if (p.dead) continue;
            }
            for (std::size_t i = 0; i < targets.size(); ++i) {
                Anomaly& a = *targets[i];
                if (a.hull <= 0.0 || TeamOf(a) == p.team || a.id == p.owner) continue;
                if (SegmentNear(from, p.position, ends[i] - a.velocity * back, a.radius + p.proximity)) {
                    // El golpe es de la nave que disparo: suyas son la baja, el botin y los avisos.
                    const int shooter = p.team == 0 ? IndexOfId(p.ship) : -1;
                    const Using mine(*this, shooter >= 0 ? shooter : IndexOf(*vessel_));
                    // Donde da de verdad, como en la nave: el tramo de este paso visto desde la anomalia,
                    // en metros de su modelo.
                    if (const ZoneLayout* layout = ZonesOf(a)) {
                        const Vec3d center = ends[i] - a.velocity * back;
                        const auto toModel = Quatd::FromAxisAngle({0, 1, 0}, static_cast<double>(a.yaw)).Conjugate().ToMatrix();
                        const Vec3d start = toModel.TransformDirection(from - (center - a.velocity * dt)) * 1000.0;
                        const Vec3d end = toModel.TransformDirection(p.position - center) * 1000.0;
                        const ZoneImpact impact = ProjectileImpact(*layout, start, end);
                        Strike(a, p, &impact);
                    } else {
                        Strike(a, p);
                    }
                    finish(true);
                    break;
                }
            }
        }
    }
    bubble_->projectiles.erase(std::remove_if(bubble_->projectiles.begin(), bubble_->projectiles.end(), [](const Projectile& p) { return p.dead; }), bubble_->projectiles.end());
    ReapAnomalies();
}

// Entrar en la orbita de una estrella demasiado caliente para el blindaje quema el casco.
void GameSession::UpdateHeat(double seconds) {
    const World& w = engine_->GetWorld();
    vessel_->inHeatZone = false;
    const std::size_t s = static_cast<std::size_t>(vessel_->nearestSystem);
    const SystemState& state = w.state[s];
    const StarSystemData& system = *w.systems[s];
    const double damage = ModeInfo(world_.mode).damage;
    for (std::size_t m = 0; m < state.starNodes.size(); ++m) {
        const StarData& star = system.StarAt(static_cast<int>(m));
        const StarYield yield = YieldOf(star);
        const double distance = Length(w.scene.WorldPosition(state.starNodes[m]) - vessel_->ship.position);
        if (vessel_->ship.heatShieldTier < yield.requiredTier && distance < yield.orbitRadius * 1.5) {
            vessel_->inHeatZone = true;
            vessel_->ship.hull = std::max(vessel_->ship.hull - damage * 300.0 * (yield.requiredTier - vessel_->ship.heatShieldTier) * seconds / 3600.0, 0.0);
        }
        if (star.kind == StarClass::BlackHole) continue;

        // El calor sube con la cuarta potencia al acercarse: lejos no se nota y cerca evapora.
        const double reach = star.radius * std::max(vessel_->rules.heatReach - 0.5 * (vessel_->ship.heatShieldTier - yield.requiredTier), 1.4);
        if (distance < reach) {
            vessel_->inHeatZone = true;
            const double ratio = reach / std::max(distance, 1.0);
            vessel_->ship.hull = std::max(vessel_->ship.hull - damage * vessel_->rules.heatBurn * (ratio * ratio * ratio * ratio - 1.0) * seconds, 0.0);
            if (vessel_->ship.hull <= 0.0) vessel_->lossReason = "Nave evaporada por el calor de " + w.bodies[static_cast<std::size_t>(state.starBodies[std::min(m, state.starBodies.size() - 1)])].name + ".";
        }
    }
}

// ---- Escudos y calor ---------------------------------------------------------------------

bool GameSession::SetShield(ShieldKind kind) {
    DefenseState& d = vessel_->ship.defense;
    if (!IsField(kind) || d.shieldTier[static_cast<std::size_t>(kind)] <= 0) {
        Say(std::string("Escudo ") + Name(kind) + ": no lo tienes.");
        return false;
    }
    const bool changed = d.field != kind || !d.fieldOn;
    d.field = kind;
    d.fieldOn = true;
    if (changed) Say(std::string("Escudo: ") + Name(kind) + ".");
    return true;
}

void GameSession::SetShieldOn(bool on) {
    if (vessel_->ship.defense.fieldOn == on) return;
    vessel_->ship.defense.fieldOn = on;
    Say(on ? std::string("Escudo: ") + Name(vessel_->ship.defense.field) + "." : std::string("Escudos apagados."));
}

ShieldKind GameSession::CycleShield() {
    DefenseState& d = vessel_->ship.defense;
    const int count = static_cast<int>(ShieldKind::Count);
    if (!d.fieldOn) {
        for (int k = 0; k < count; ++k)
            if (IsField(static_cast<ShieldKind>(k)) && d.shieldTier[static_cast<std::size_t>(k)] > 0) {
                SetShield(static_cast<ShieldKind>(k));
                return d.field;
            }
        return d.field;
    }
    for (int k = static_cast<int>(d.field) + 1; k < count; ++k)
        if (IsField(static_cast<ShieldKind>(k)) && d.shieldTier[static_cast<std::size_t>(k)] > 0) {
            SetShield(static_cast<ShieldKind>(k));
            return d.field;
        }
    SetShieldOn(false);
    return d.field;
}

bool GameSession::FieldActive() const {
    const DefenseState& d = vessel_->ship.defense;
    const std::size_t f = static_cast<std::size_t>(d.field);
    if (!d.fieldOn || !IsField(d.field) || d.shieldTier[f] <= 0) return false;
    if (d.field == ShieldKind::Love) return true;  // ni calor ni energia: es otra fisica
    if (Overheated()) return false;
    if (d.field == ShieldKind::Dust && vessel_->ship.cargo.Get(Resource::Silicate) <= 0.0) return false;
    return rules_.defense.shields[f].energy <= 0.0 || vessel_->ship.energy > 0.0;
}

bool GameSession::Overheated() const { return game::Overheated(vessel_->ship.defense, rules_.thermal); }

void GameSession::SetCoolant(CoolantKind kind, bool on) { vessel_->ship.defense.coolantOn[static_cast<std::size_t>(kind)] = on; }

// proper son segundos a bordo: los sistemas de la nave van con su reloj, no con el de fuera.
void GameSession::UpdateThermal(double proper, double realSeconds) {
    DefenseState& d = vessel_->ship.defense;
    const ThermalRules& t = rules_.thermal;
    const DefenseRules& r = rules_.defense;
    const GameMode& mode = ModeInfo(world_.mode);
    const World& w = engine_->GetWorld();
    const double density = NebulaDensity(vessel_->ship.position + w.origin);
    const double hours = proper / 3600.0;
    double heatIn = 0.0;

    // El campo encendido gasta, calienta y se recarga.
    const std::size_t f = static_cast<std::size_t>(d.field);
    if (FieldActive() && d.field != ShieldKind::Love) {
        const ShieldRules& s = r.shields[f];
        vessel_->ship.energy = std::max(vessel_->ship.energy - s.energy * hours, 0.0);
        if (d.field == ShieldKind::Dust) vessel_->ship.cargo.Add(Resource::Silicate, -std::min(r.dustUpkeep * hours, vessel_->ship.cargo.Get(Resource::Silicate)));
        heatIn += s.heat * proper;
        const double regen = ShieldRegen(r, d.field, d.shieldTier[f]) * Factor(VesselBonus(IndexOf(*vessel_)), CrewStat::Firmness);
        d.charge[f] = std::min(d.charge[f] + regen * proper, ShieldCapacity(r, d.field, d.shieldTier[f]));
    }

    // Curvatura: calienta al formarse la burbuja y, mientras dura, segun la velocidad.
    const bool curving = Curves(vessel_->ship.mode);
    if (curving) heatIn += t.formHeat * std::max(vessel_->ship.warpCharge - vessel_->lastWarpCharge, 0.0);
    vessel_->lastWarpCharge = curving ? vessel_->ship.warpCharge : 0.0;
    const bool stable = curving && vessel_->ship.warpCharge >= 1.0 && vessel_->ship.warpSpeed > 0.0;
    const double tens = vessel_->ship.warpSpeed / (10.0 * kLightSpeed);
    if (stable) heatIn += t.warpHeat * std::sqrt(tens) * proper;

    // Presion de ariete: por encima de c, el gas golpea la proa. Los conos la aguantan; sin ellos, el casco.
    const std::size_t a = static_cast<std::size_t>(ShieldKind::Ablative);
    vessel_->ramming = stable && vessel_->ship.warpSpeed > kLightSpeed;
    if (vessel_->ramming) {
        double ram = r.ramPressure * density * std::sqrt(tens) * realSeconds;
        const double plates = std::min(ram, d.charge[a]);
        d.charge[a] -= plates;
        ram -= plates;
        if (ram > 0.0 && mode.damage > 0.0) {
            vessel_->ship.hull = std::max(vessel_->ship.hull - ram * mode.damage, 0.0);
            if (!vessel_->ramWarned) Say("Presión de ariete: sin conos ablativos, la curvatura castiga el casco.");
            vessel_->ramWarned = true;
            if (vessel_->ship.hull <= 0.0) vessel_->lossReason = "Nave aplastada por la presión de ariete.";
        }
    } else {
        vessel_->ramWarned = false;
        // El gas de la nebulosa lija las placas, tanto mas cuanto mas rapido.
        if (!vessel_->orbiting) d.charge[a] = std::max(d.charge[a] - r.ablativeWear * density * std::min(vessel_->ship.speed / kLightSpeed, 1.0) * proper, 0.0);
    }
    // Las placas de los conos van montadas en la proa: con ella danada caben menos, y sin ella ninguna.
    const double plateCap = ShieldCapacity(r, ShieldKind::Ablative, d.shieldTier[a]) * std::max(Zone(vessel_->ship.zones, HullZone::Bow), 0.0);
    d.charge[a] = std::min(d.charge[a], plateCap);
    vessel_->ship.massFactor = 1.0 + (plateCap > 0.0 ? r.ablativeMass * d.charge[a] / plateCap : 0.0);

    // Junto a una estrella los radiadores apenas sueltan calor, y en su zona de calor entra mas.
    vessel_->radiators = 1.0;
    const SystemState& state = w.state[static_cast<std::size_t>(vessel_->nearestSystem)];
    const StarSystemData& system = *w.systems[static_cast<std::size_t>(vessel_->nearestSystem)];
    for (std::size_t m = 0; m < state.starNodes.size(); ++m) {
        const StarData& star = system.StarAt(static_cast<int>(m));
        if (star.kind == StarClass::BlackHole) continue;
        const double reach = star.radius * t.starReach;
        const double distance = Length(w.scene.WorldPosition(state.starNodes[m]) - vessel_->ship.position);
        if (distance < reach) vessel_->radiators = std::min(vessel_->radiators, (distance / reach) * (distance / reach));
    }
    vessel_->radiators *= RadiatorOutput(vessel_->ship.zones) * (1.0 + kRadiatorBoost * WorkingModules(vessel_->ship, ShipModuleKind::Radiator));  // rotos sueltan menos; las aletas, mas
    if (vessel_->inHeatZone) heatIn += t.starHeat * proper;

    // En una estacion propia: agua del hielo de la bodega y placas nuevas con metal.
    const bool atStation = vessel_->orbiting && vessel_->orbiting->kind == Kind::Station && world_.stations.Find(vessel_->orbiting->index) != nullptr;
    if (atStation) {
        const double water = std::min({t.stationRefill * hours, t.waterTank - d.water, vessel_->ship.cargo.Get(Resource::Ice)});
        d.water += water;
        vessel_->ship.cargo.Add(Resource::Ice, -water);
        const double plates = std::min({r.plateRepair * hours, plateCap - d.charge[a], vessel_->ship.cargo.Get(Resource::Metal) / r.plateMetal});
        if (plates > 0.0) {
            d.charge[a] += plates;
            vessel_->ship.cargo.Add(Resource::Metal, -plates * r.plateMetal);
        }
    }

    // Con la nave fria y energia de sobra, se licua nitrogeno del gas de la bodega.
    if (d.coolantTier[2] > 0 && d.nitrogen < t.nitrogenTank && d.heat < t.limit * t.coolStart && vessel_->ship.energy > vessel_->rules.energy * 0.3) {
        const double make = std::min({t.nitrogenMake * hours, t.nitrogenTank - d.nitrogen, vessel_->ship.cargo.Get(Resource::Gas), vessel_->ship.energy / t.nitrogenEnergy});
        if (make > 0.0) {
            d.nitrogen += make;
            vessel_->ship.cargo.Add(Resource::Gas, -make);
            vessel_->ship.energy -= make * t.nitrogenEnergy;
        }
    }

    const CoolingResult cool = StepCooling(d, t, proper, heatIn, vessel_->radiators, vessel_->ship.cargo.Get(Resource::Ice));
    vessel_->ship.cargo.Add(Resource::Ice, -cool.iceUsed);

    if (Overheated()) {
        if (mode.damage > 0.0) {
            vessel_->ship.hull = std::max(vessel_->ship.hull - t.overheatBurn * (d.heat - t.limit) * proper * mode.damage, 0.0);
            if (vessel_->ship.hull <= 0.0) vessel_->lossReason = "Nave fundida por su propio calor.";
        }
        if (!vessel_->overheatWarned) Say("Sobrecalentamiento: escudos y armas fuera de servicio.");
        vessel_->overheatWarned = true;
    } else if (vessel_->overheatWarned && d.heat < t.limit * 0.9) {
        vessel_->overheatWarned = false;
        Say("El calor baja del límite: escudos y armas de vuelta.");
    }
}

void GameSession::UpdateRepair(double seconds) {
    if (!vessel_->orbiting || vessel_->orbiting->kind != Kind::Station) return;
    const Station* s = world_.stations.Find(vessel_->orbiting->index);
    // Atracada, se repara en cualquier estacion propia.
    if (!s || (s->kind != StationKind::Main && !Docked())) return;
    vessel_->ship.hull = std::min(vessel_->ship.hull + vessel_->rules.repairPerHour * seconds / 3600.0, vessel_->rules.hull);
    // Las zonas se reparan al mismo ritmo. Una pieza perdida solo se rehace atracada: hace falta el muelle.
    const double rate = vessel_->rules.repairPerHour * seconds / 3600.0 / (vessel_->rules.hull * kZoneToughness);
    for (int z = 0; z < kHullZoneCount; ++z) {
        double& integrity = vessel_->ship.zones[static_cast<std::size_t>(z)];
        if (integrity >= 1.0 || (ZoneLost(vessel_->ship.zones, z) && !Docked())) continue;
        const bool rebuilt = ZoneLost(vessel_->ship.zones, z);
        integrity = std::min(integrity + rate, 1.0);
        if (rebuilt) Say(std::string("Reconstruida en el muelle: ") + ZoneInfo(z).name + ".");
        // Una zona como nueva ya no tiene crateres.
        if (integrity >= 1.0) vessel_->hullHits.erase(std::remove_if(vessel_->hullHits.begin(), vessel_->hullHits.end(), [z](const HullHit& h) { return h.zone == z; }), vessel_->hullHits.end());
    }
    // Las piezas igual: una arrancada solo se rehace en el muelle.
    bool rebuilt = false;
    for (std::size_t i = 0; i < vessel_->ship.pieces.size(); ++i) {
        double& integrity = vessel_->ship.pieces[i];
        if (integrity >= 1.0 || (integrity <= 0.0 && !Docked())) continue;
        rebuilt = rebuilt || integrity <= 0.0;
        integrity = std::min(integrity + rate * 2.0, 1.0);
    }
    if (rebuilt) {
        Say("Piezas arrancadas, rehechas en el muelle.");
        SyncModuleWeapons();
    }
}

void GameSession::UpdateExploration(double hours) {
    if (vessel_->exploring < 0) return;
    for (Anomaly& a : world_.anomalies) {
        if (a.id != vessel_->exploring) continue;
        if (!Explore(a, rules_.anomalies, hours)) {
            if (!a.emitter) vessel_->exploring = -1;
            continue;
        }
        ++vessel_->ship.emitters;
        if (vessel_->ship.emitters == 1) Say("Emisor de energía negativa recuperado: curvatura Híbrida disponible.");
        else if (vessel_->ship.emitters == rules_.drive.hyperEmitters) Say("Segundo emisor de energía negativa: motor Hiper disponible.");
        else Say("Otro emisor de energía negativa: el hiper llega ahora a " + Fixed(HyperFactor(vessel_->ship, rules_.drive), 0) + " c.");
        vessel_->exploring = -1;
        SaveCheckpoint("Partida guardada");
    }
}

// La lista se rehace de vez en cuando, pero lo que se pinta debe estar donde esta ahora: un
// cumulo de asteroides recorre cientos de km entre dos lecturas, y el origen del mundo se mueve.
void GameSession::RefreshContacts() {
    for (Contact& c : vessel_->contacts) {
        if (const std::optional<TargetInfo> info = Resolve(c.target)) {
            c.position = info->position;
            c.distance = Length(info->position - vessel_->ship.position);
        }
    }
}

void GameSession::UpdateContacts() {
    World& w = engine_->GetWorld();
    vessel_->contacts.clear();
    // La pista sobra en cuanto se revela lo que señalaba o se sale de su sistema.
    if (vessel_->echo.active) {
        bool stale = vessel_->echo.system != vessel_->nearestSystem;
        for (const Anomaly& a : world_.anomalies) stale = stale || (a.id == vessel_->echoTarget && a.revealed);
        if (stale) {
            vessel_->echo.active = false;
            vessel_->echoTarget = -1;
        }
    }
    // Lo que se visita ya se conoce, aunque nadie lo haya barrido.
    for (std::size_t s = 0; s < pilot_->known.size(); ++s) {
        if (Length(w.scene.WorldPosition(w.sectors[s]) - vessel_->ship.position) >= w.extents[s] * 1.5) continue;
        pilot_->known[s] = 1;
        pilot_->visited[s] = 1;
    }
    // Dos niveles. De cerca (PassiveRange) se notan naves, estructuras y anomalias, con la regla de
    // siempre: lo frio no aparece sin barrido. De lejos (PassiveBodyRange) solo se notan los cuerpos
    // grandes, como eco de masa: una senal sin identificar que el barrido convierte en nombre.
    const double sensors = PassiveRange();
    const double bodies = PassiveBodyRange();
    const double identify = vessel_->rules.identifyRange * (Visibility() / rules_.world.fogDistance);
    constexpr double kAlways = 1.0e300;

    std::vector<Contact> found;
    const auto add = [&](const TargetRef& target, Stance stance, double range, bool known = true) {
        const std::optional<TargetInfo> info = Resolve(target);
        if (!info) return;
        const double distance = Length(info->position - vessel_->ship.position);
        if (distance > range) return;
        Contact c;
        c.target = target;
        c.position = info->position;
        c.distance = distance;
        const bool astro = target.kind == Kind::Planet || target.kind == Kind::Belt;
        if (target.kind == Kind::Star) c.identified = known;
        else c.identified = astro ? Scanned(target) : distance < identify || target.kind == Kind::Station || target.kind == Kind::Ship;
        c.coarse = !c.identified && (target.kind == Kind::Star || (astro && distance > sensors));
        c.stance = c.identified ? stance : Stance::None;
        c.name = c.identified ? info->name : "Señal sin identificar";
        c.detail = c.identified ? info->detail : c.coarse ? "Masa grande a escala de sistema" : "";
        found.push_back(std::move(c));
    };

    for (std::size_t s = 0; s < w.state.size(); ++s) {
        // Una estrella se nota mucho antes que lo demas. La de un sistema conocido se sabe siempre;
        // la de uno sin localizar, solo como eco de masa y desde mucho mas cerca.
        const bool known = pilot_->known[s] != 0;
        for (int m = 0; m < static_cast<int>(w.state[s].starNodes.size()); ++m) {
            add({Kind::Star, static_cast<int>(s), m}, Stance::None, known ? kAlways : bodies * vessel_->rules.passiveStarFactor, known);
        }
        if (!known || !w.state[s].loaded) continue;
        const StarSystemData& system = *w.systems[s];
        for (std::size_t b = 0; b < system.bodies.size(); ++b) {
            const BodyData& body = system.bodies[b];
            if (body.destroyed || body.parent >= 0 || body.kind == PlanetClass::Comet || body.kind == PlanetClass::Asteroid) continue;
            const TargetRef planet{Kind::Planet, static_cast<int>(s), static_cast<int>(b)};
            const bool massive = body.mass >= vessel_->rules.passiveBodyMass;
            add(planet, Stance::None, Scanned(planet) ? kAlways : massive ? bodies : sensors);
        }
        for (std::size_t b = 0; b < system.belts.size(); ++b) {
            const TargetRef belt{Kind::Belt, static_cast<int>(s), static_cast<int>(b)};
            add(belt, Stance::None, Scanned(belt) ? kAlways : bodies);
        }
    }
    for (const Station& s : world_.stations.All()) add({Kind::Station, s.site.system, s.id}, Stance::None, kAlways);
    for (const Vessel& v : fleet_)
        if (&v != vessel_ && Here(v)) add({Kind::Ship, v.nearestSystem, v.id}, Stance::None, kAlways);  // las naves de la flota se saben siempre
    for (const Anomaly& a : world_.anomalies) {
        // Lo frio solo existe para los sensores despues de un barrido.
        if (a.cold && !a.revealed) continue;
        add({Kind::Anomaly, a.system, a.id}, a.stance, a.revealed ? kAlways : sensors);
    }

    vessel_->contacts = KeepRelevantContacts(std::move(found), vessel_->nearestSystem, kMaxContacts);
}

// Relevancia, para que el tope no se coma lo que importa: primero lo que puede disparar o acercarse,
// luego el sistema en que se esta (sus estrellas y estaciones, sus astros conocidos, sus ecos de
// masa) y al final lo de otros sistemas. Dentro de cada grupo, lo mas cercano.
int ContactRelevance(const Contact& c, int currentSystem) {
    const Kind kind = c.target.kind;
    const bool here = c.target.system == currentSystem;
    if (kind == Kind::Anomaly || kind == Kind::Ship) return 0;
    if (here && !c.coarse) return kind == Kind::Star || kind == Kind::Station ? 1 : 2;
    if (here) return 3;
    return kind == Kind::Star ? 4 : 5;
}

std::vector<Contact> KeepRelevantContacts(std::vector<Contact> all, int currentSystem, std::size_t limit) {
    std::stable_sort(all.begin(), all.end(), [currentSystem](const Contact& a, const Contact& b) {
        const int ra = ContactRelevance(a, currentSystem), rb = ContactRelevance(b, currentSystem);
        return ra != rb ? ra < rb : a.distance < b.distance;
    });
    if (all.size() > limit) all.resize(limit);
    // Se muestran de cerca a lejos.
    std::stable_sort(all.begin(), all.end(), [](const Contact& a, const Contact& b) { return a.distance < b.distance; });
    return all;
}

// ---- El paso ----
// Step reparte el trabajo en tramos, segun de quien es cada cosa (docs/multijugador.md, fase 1.4). Hoy
// hay una nave y una burbuja; con varias, los tramos de nave se repetiran por cada una.
//   BeginBubble    el reloj: cuanto tiempo real, propio y exterior dura este paso
//   StepVessel     la nave obedece el mando y se mueve
//   AdvanceBubble  el mundo avanza: origen, orbitas, estaciones
//   SettleVessel   la nave se asienta en el mundo ya movido: marco, choques, avisos
//   (el trabajo de la nave y lo que se mueve en la burbuja: drones, barrido, anomalias, combate)
//   FinishVessel   calor, reparacion, sensores y, si no queda casco, la perdida
void GameSession::Step(double realSeconds, const ShipControls& controls, float focalPixels) {
    // La copia de un cliente no simula: manda su mando y mantiene su mundo cargado.
    if (replica_) {
        if (remote_.controls) remote_.controls(controls);
        replicaSeconds_ += realSeconds;  // el mundo se mueve en PresentReplica, con la instantanea nueva
        return;
    }
    // El mando es el del jugador del foco; los demas siguen con lo que tengan ordenado.
    std::vector<ShipControls> all(players_.size());
    all[static_cast<std::size_t>(focusPlayer_)] = controls;
    StepPlayers(realSeconds, all, focalPixels);
}

void GameSession::StepAll(double realSeconds, const std::vector<ShipControls>& controls, float focalPixels) {
    // Un mando por nave: es el de quien la pilota.
    std::vector<ShipControls> all(players_.size());
    for (std::size_t i = 0; i < fleet_.size() && i < controls.size(); ++i) all[static_cast<std::size_t>(PrimaryOf(static_cast<int>(i)))] = controls[i];
    StepPlayers(realSeconds, all, focalPixels);
}

void GameSession::StepPlayers(double realSeconds, const std::vector<ShipControls>& controls, float focalPixels) {
    // Pase lo que pase, al salir la nave y el jugador en curso vuelven a ser los del foco.
    struct Back {
        GameSession& s;
        ~Back() { s.UsePlayer(s.focusPlayer_); }
    } back{*this};
    // Cada burbuja avanza por su cuenta, con su reloj y su motor. Luego, las naves que han salido de una
    // o han entrado en el sistema de otra cambian de burbuja.
    for (std::size_t b = 0; b < bubbles_.size(); ++b)
        if (bubbles_[b].active && ActiveIn(static_cast<int>(b)) > 0) StepBubble(static_cast<int>(b), realSeconds, controls, focalPixels);
    Regroup();
}

void GameSession::StepBubble(int index, double realSeconds, const std::vector<ShipControls>& controls, float focalPixels) {
    const std::size_t count = fleet_.size();
    std::vector<std::size_t> ships;  // las naves de esta burbuja
    for (std::size_t i = 0; i < count; ++i)
        if (fleet_[i].bubble == index && fleet_[i].phase != GamePhase::Away) ships.push_back(i);
    if (ships.empty()) return;  // solo quedan naves ausentes: su mundo espera
    const int eye = EyeOf(index);
    std::vector<VesselStep> t(count);
    std::vector<StepClock> k(count);
    const auto use = [&](std::size_t i) { Use(static_cast<int>(i)); };
    static const ShipControls none;
    const auto input = [&](int player) -> const ShipControls& { return player >= 0 && static_cast<std::size_t>(player) < controls.size() ? controls[static_cast<std::size_t>(player)] : none; };

    // Modo cinematica: durante la toma de un impacto todo va mas despacio, pero solo si la estan
    // viendo todos los que comparten la burbuja. La toma dura en tiempo real.
    bool everyoneWatching = true;
    for (std::size_t p = 0; p < players_.size(); ++p) {
        if (fleet_[static_cast<std::size_t>(players_[p].vessel)].bubble != index) continue;
        UsePlayer(static_cast<int>(p));
        pilot_->strikeAge += realSeconds;
        everyoneWatching = everyoneWatching && CinematicView();
    }
    const double played = realSeconds;  // el cuerpo cuenta lo jugado de verdad, sin camara lenta
    if (everyoneWatching) realSeconds *= rules_.cinematic.timeFactor;

    // El reloj de la burbuja (docs/multijugador.md, 2.3): manda la nave que mas despacio quiere ir, en
    // el foco y en la dilatacion. Con una sola nave es el reloj de siempre.
    double focus = 1.0e300, exterior = 1.0e300;
    for (const std::size_t i : ships) {
        use(i);
        if (vessel_->respawnPending) FinishRespawn();
        PrepareVessel(realSeconds, t[i]);
        focus = std::min(focus, vessel_->timeFocus);
        exterior = std::min(exterior, vessel_->exteriorFactor);
    }
    bubble_->timeFocus = focus;
    const double base = realSeconds * world_.timeScale * focus;
    const double seconds = base * exterior;
    bubble_->simTime += seconds;
    ++bubble_->steps;
    for (const std::size_t i : ships) {
        k[i].real = realSeconds;
        // A bordo de la que dilata mas que la burbuja pasa menos tiempo: no acelera el mundo de las demas.
        k[i].proper = fleet_[i].exteriorFactor == exterior ? base : seconds / fleet_[i].exteriorFactor;
        k[i].seconds = seconds;
        k[i].hours = seconds / 3600.0;
    }
    Use(eye);
    UpdateLostPieces(seconds, realSeconds);
    // Quien manda cada nave y lo que su ficha le suma al manejo (el resto se mira donde se usa).
    for (const std::size_t i : ships) {
        CheckCommand(static_cast<int>(i));
        fleet_[i].ship.crewHandling = Factor(VesselBonus(static_cast<int>(i)), CrewStat::Adaptability);
    }

    std::vector<double> aboard(count, 0.0);  // el reloj de a bordo de cada nave antes de avanzar
    for (const std::size_t i : ships) aboard[i] = fleet_[i].ship.shipHours;

    for (const std::size_t i : ships) {
        // Cada jugador de a bordo: su tutorial y, si va a pie, su mando de andar.
        for (std::size_t p = 0; p < players_.size(); ++p) {
            if (players_[p].vessel != static_cast<int>(i)) continue;
            UsePlayer(static_cast<int>(p));
            pilot_->dialogue.Update(*this, realSeconds);
            pilot_->footInput = input(static_cast<int>(p)).foot;
        }
        use(i);
        vessel_->approach.reset();
        // El casco que se pierda en este paso sin pasar por WoundHull se reparte al final entre todas las zonas.
        t[i].hullStart = vessel_->ship.hull;
        vessel_->directedLoss = 0.0;
        // La nave la lleva quien ocupa el puesto de piloto; si esta libre, nadie.
        StepVessel(input(HolderOf(static_cast<int>(i), Seat::Pilot)), k[i], t[i]);
    }

    // Los viveres, con el reloj de a bordo; el cuerpo de cada jugador, con lo jugado.
    for (const std::size_t i : ships) {
        use(i);
        StepSupplies(fleet_[i].ship.shipHours - aboard[i]);
        for (std::size_t p = 0; p < players_.size(); ++p) {
            if (players_[p].vessel != static_cast<int>(i)) continue;
            UsePlayer(static_cast<int>(p));
            StepNeeds(played);
        }
    }

    AdvanceBubble(index, realSeconds, seconds, t, focalPixels);

    std::vector<char> alive(count, 0);
    bool anyone = false;
    for (const std::size_t i : ships) {
        use(i);
        alive[i] = SettleVessel(k[i], t[i]) ? 1 : 0;  // perdida o recien perdida: para ella nada mas se mueve
        anyone = anyone || alive[i];
    }
    for (const std::size_t i : ships) {
        if (!alive[i]) continue;
        use(i);
        UpdateExploration(k[i].hours);
        UpdateDrones(k[i].seconds, k[i].hours);
        UpdateScan(k[i].real);  // el barrido dura segundos reales: no se acelera con el tiempo del juego
        UpdateSilhouetteFocus(k[i].real);  // el enfoque de una silueta, igual
    }
    // Lo que se mueve en la burbuja. Sin ninguna nave en vuelo, se queda quieto, como siempre.
    if (anyone) {
        Use(eye);
        UpdateAnomalies(seconds);
        UpdateStations(seconds);
        UpdateCombat(seconds);
    }
    for (const std::size_t i : ships) {
        if (!alive[i]) continue;
        for (std::size_t p = 0; p < players_.size(); ++p) {
            if (players_[p].vessel != static_cast<int>(i)) continue;
            UsePlayer(static_cast<int>(p));
            TrackStrike();
        }
        use(i);
        FinishVessel(k[i], t[i]);
        SyncCrew(static_cast<int>(i));
    }
    // La nave a la que no le queda nadie conectado sale del mundo cuando lleva un rato sin combate.
    for (const std::size_t i : ships) {
        Vessel& v = fleet_[i];
        v.combatAge += realSeconds;
        if (!v.leaving || v.phase != GamePhase::Flying || v.combatAge < rules_.world.logoutCalm) continue;
        use(i);
        CancelScan();
        CancelSilhouetteFocus();
        vessel_->drones.clear();
        vessel_->droneSite.reset();
        vessel_->autopilot.reset();
        vessel_->tracking.reset();
        vessel_->contacts.clear();
        vessel_->phase = GamePhase::Away;
        vessel_->leaving = false;
    }
}

// Lo que una nave pide al reloj antes de que avance: cuanto dilata, cuanto quiere frenar el tiempo, y
// donde esta la estacion junto a la que vuela.
void GameSession::PrepareVessel(double realSeconds, VesselStep& t) {
    // A bordo pasa el tiempo del jugador; fuera, mas deprisa cuanto mas rapido va y mas hondo esta
    // en un pozo gravitatorio.
    vessel_->exteriorFactor = ExteriorRate(vessel_->orbiting ? 0.0 : vessel_->ship.speed, GravityWell(), rules_.world.maxTimeFactor);
    UpdateFocus(realSeconds);
    // La estacion junto a la que vuela, donde estaba antes de que avance el reloj: una mina de un
    // cinturon se mueve con bubble_->simTime, y medirla despues dejaria a la nave atras en cada paso.
    t.anchorCandidate = vessel_->phase == GamePhase::Flying ? CarrierFrame() : std::nullopt;
    t.anchorStart = {};
    if (t.anchorCandidate) {
        if (const std::optional<TargetInfo> info = Resolve(*t.anchorCandidate)) t.anchorStart = info->position;
        else t.anchorCandidate.reset();
    }
}

void GameSession::StepVessel(const ShipControls& controls, const StepClock& k, VesselStep& t) {
    const World& w = engine_->GetWorld();
    if (vessel_->phase == GamePhase::Exploding) {
        vessel_->wreckAge += k.real;
        if (vessel_->wreckAge >= kWreckSeconds) vessel_->phase = GamePhase::GameOver;
    }
    // Apagada, va a la deriva y gira despacio, tambien detras de la pantalla final.
    if (vessel_->phase == GamePhase::Adrift || (vessel_->phase == GamePhase::GameOver && ShutDown())) {
        // Apagada no estalla: cuando la tripulacion ya ha salido en las capsulas, se parte.
        const double breakAt = rules_.destruction.driftBreakSeconds;
        const bool breaks = vessel_->wreckAge < breakAt && vessel_->wreckAge + k.real >= breakAt;
        vessel_->wreckAge += k.real;
        vessel_->wreckPosition += vessel_->driftVelocity * k.real;
        vessel_->ship.position = vessel_->wreckPosition;
        const double spin = Length(vessel_->ship.angularRate);
        if (spin > 0.0) vessel_->ship.orientation = (Quatd::FromAxisAngle(vessel_->ship.angularRate, spin * k.real) * vessel_->ship.orientation).Normalized();
        vessel_->ship.aim = vessel_->ship.orientation;
        if (breaks) {
            Wreck wreck;
            wreck.vessel = vessel_->id;
            wreck.absolute = vessel_->ship.position + engine_->GetWorld().origin;
            wreck.drift = vessel_->driftVelocity;
            wreck.orientation = vessel_->ship.orientation;
            wreck.angular = vessel_->ship.angularRate;
            const int from = vessel_->failedZone >= 0 ? vessel_->failedZone : static_cast<int>(HullZone::Spine);
            wreck.origin = CustomZoneLayout() ? CustomZoneLayout()->centers[static_cast<std::size_t>(from)] : ZoneInfo(from).center;
            wreck.zones = vessel_->ship.zones;
            wreck.energy = rules_.destruction.driftBreakEnergy;
            wreck.size = vessel_->rules.radius;
            RecordWreck(wreck);
        }
        if (vessel_->phase == GamePhase::Adrift && vessel_->wreckAge >= kShutdownSeconds) vessel_->phase = GamePhase::GameOver;
    }
    t.flying = vessel_->phase == GamePhase::Flying;
    t.before = vessel_->ship.position;
    t.frameBefore = vessel_->frame.position;
    t.hadFrame = vessel_->frame.body >= 0 || vessel_->frame.belt >= 0;
    // Junto a una estacion propia la nave vuela en el marco de la estacion (ver StationFrame).

    if (t.flying) {
        const bool steering = controls.turnYaw != 0.0f || controls.turnPitch != 0.0f || controls.turnRoll != 0.0f || controls.throttleChange != 0.0;
        if (vessel_->autopilot && steering) CancelAutopilot();
        if (AnyWalking()) StepCrewOnFoot(k.real);
        if (!AnyOnFoot() && vessel_->orbiting && (vessel_->ship.throttle != 0.0 || controls.throttleChange != 0.0)) LeaveOrbit();
        // A menos de stationCarry de una estacion, la estacion manda: la nave deja la orbita del astro,
        // queda quieta respecto a ella y va con ella (LeaveOrbit, CarrierFrame).
        if (vessel_->orbiting && vessel_->orbiting->kind != Kind::Station && !AnyOnFoot())
            if (const std::optional<TargetRef> carrier = CarrierFrame())
                if (const std::optional<TargetInfo> near = Resolve(*carrier); near && Length(near->position - vessel_->ship.position) < rules_.world.stationCarry) {
                    LeaveOrbit();
                    Say(near->name + " lleva la nave consigo.");
                }

        Steer(controls, k.real);
        // Sin gas, los propulsores de maniobra callan y solo gira el giroscopio.
        const bool noGas = vessel_->ship.cargo.Get(Resource::Gas) <= 0.0;
        if (noGas && !vessel_->gasWarned) Say("Sin gas para los propulsores de maniobra: solo gira el giroscopio, mucho más despacio.");
        vessel_->gasWarned = noGas;
        StepDock(k.real);
        if (vessel_->tracking && (controls.turnYaw != 0.0f || controls.turnPitch != 0.0f || controls.turnRoll != 0.0f || vessel_->autopilot || !AimAtSolution(*vessel_->tracking, WeaponKind::Spinal))) vessel_->tracking.reset();
        StepHeading(vessel_->ship, vessel_->rules, k.real);
        if (vessel_->orbiting) {
            if (!Resolve(*vessel_->orbiting)) {
                vessel_->orbiting.reset();
                vessel_->dockPhase = DockPhase::None;
                BoardAll();
            } else {
                // Una orbita asistida es una circunferencia exacta: no decae ni gasta.
                const double angle = vessel_->orbitRate * k.seconds;
                const Vec3d side = Cross(vessel_->orbitNormal, vessel_->orbitOffset);
                vessel_->orbitOffset = vessel_->orbitOffset * std::cos(angle) + side * std::sin(angle);
                vessel_->ship.speed = vessel_->orbitRate * Length(vessel_->orbitOffset);
                vessel_->ship.moveDirection = Length(side) > 0.0 ? Normalize(side) : Heading(vessel_->ship);
                vessel_->ship.shipHours += k.proper / 3600.0;
                StepReactor(vessel_->ship, rules_, k.proper);
            }
        } else {
            Vec3d wanted;
            DriveInput order;
            if (vessel_->autopilot) order = FlyRoute(k.seconds, wanted);
            if (!vessel_->orbiting) {
                if (vessel_->exploring >= 0 && vessel_->ship.speed > 1.0) vessel_->exploring = -1;

                // Un paso largo cerca de un cuerpo se saldria de la orbita: se divide.
                int parts = 1;
                const double radius = std::max(Length(vessel_->ship.position - vessel_->frame.position), 1.0);
                if (vessel_->frame.mu > 0.0 && vessel_->ship.warpSpeed <= rules_.drive.impulseSpeed) {
                    const double period = 2.0 * kPi * std::sqrt(radius * radius * radius / vessel_->frame.mu);
                    parts = std::clamp(static_cast<int>(std::ceil(k.seconds / (period * 0.01))), 1, 64);
                }
                // Cerca de un planeta, la niebla no debe sacarla de orbita.
                order.dragScale = vessel_->frame.body >= 0 && !w.bodies[static_cast<std::size_t>(vessel_->frame.body)].isStar ? 0.0 : 1.0;
                const bool stable = Curves(vessel_->ship.mode) && vessel_->ship.warpCharge >= 1.0;
                // En el marco de una estacion la nave se mueve respecto a ella y sin la gravedad del
                // astro, que la estacion compensa: al soltarse no se queda atras ni cae.
                Vec3d matched;
                if (!vessel_->autopilot) t.anchor = t.anchorCandidate;
                const std::optional<TargetInfo> carrierInfo = t.anchor ? Resolve(*t.anchor) : std::nullopt;
                if (!carrierInfo) t.anchor.reset();
                if (t.anchor) {
                    t.anchorBefore = t.anchorStart;
                    matched = CarrierMatch(*t.anchor, *carrierInfo);
                    vessel_->ship.velocity = vessel_->ship.velocity - matched;
                    order.dragScale = 0.0;
                    parts = 1;
                }
                for (int i = 0; i < parts; ++i) {
                    const Vec3d at = vessel_->ship.position - vessel_->frame.position;
                    const double d = std::max(Length(at), 1.0);
                    order.gravity = vessel_->frame.mu > 0.0 && !t.anchor ? at * (-vessel_->frame.mu / (d * d * d)) : Vec3d{};
                    StepDrive(vessel_->ship, rules_, k.proper / parts, k.seconds / parts, k.real / parts, order);
                }
                vessel_->ship.velocity += matched;
                if (t.anchor) t.anchorOffset = vessel_->ship.position - t.anchorBefore;
                if (stable && vessel_->ship.antimatter <= 0.0) Say("Sin antimateria: la burbuja se colapsa.");
            }
        }
    }
}

void GameSession::AdvanceBubble(int index, double realSeconds, double seconds, std::vector<VesselStep>& t, float focalPixels) {
    World& w = engine_->GetWorld();
    // Los planetas que alguna nave de la burbuja orbita no se descargan.
    bubble_->pins.clear();
    for (const Vessel& v : fleet_) {
        if (v.bubble != index || !v.orbiting || v.orbiting->kind != Kind::Planet) continue;
        if (const Body* body = FindPlanet(w, v.orbiting->system, v.orbiting->index)) bubble_->pins.push_back(static_cast<int>(body - w.bodies.data()));
    }
    // El origen del mundo y lo que el motor carga siguen a una nave: la del foco si esta aqui.
    Vessel& eye = fleet_[static_cast<std::size_t>(EyeOf(index))];
    Vec3d position = eye.ship.position;
    engine_->Recenter(position);
    const Vec3d shift = position - eye.ship.position;
    for (std::size_t i = 0; i < fleet_.size(); ++i) {
        Vessel& v = fleet_[i];
        if (v.bubble != index) continue;
        t[i].shift = shift;
        v.ship.position += shift;
        v.wreckPosition += shift;
        for (MiningDrone& d : v.drones) d.position += shift;
    }
    eye.ship.position = position;  // exacta: es la que el motor ha dejado junto al origen
    for (Projectile& p : bubble_->projectiles) {
        p.position += shift;
        p.origin += shift;
    }
    for (ImpactFlash& f : bubble_->impacts) {
        f.position += shift;
        f.origin += shift;
        f.age += realSeconds;
    }
    bubble_->impacts.erase(std::remove_if(bubble_->impacts.begin(), bubble_->impacts.end(), [](const ImpactFlash& f) { return f.age > 0.6; }), bubble_->impacts.end());

    engine_->Advance(eye.ship.position, focalPixels, bubble_->simTime, bubble_->pins, realSeconds);

    for (Vessel& v : fleet_)
        if (v.bubble == index) v.nearestSystem = eps::NearestSystem(w, v.ship.position);
    // Por sello de tiempo: cada estacion produce hasta el reloj de la burbuja que tiene una nave en su
    // sistema; las de sistemas donde no hay nadie, hasta el de cualquiera (docs/multijugador.md, 2.3).
    const auto hosted = [&](int system) {
        for (const Vessel& v : fleet_)
            if (v.nearestSystem == system && v.phase == GamePhase::Flying) return v.bubble;
        return -1;
    };
    if (!replica_) world_.stations.ProduceUntil(bubble_->simTime, bubble_->simTime - seconds, [&](const Station& s) {
        const int host = hosted(s.site.system);
        return host < 0 || host == index;
    });
    if (fleet_[static_cast<std::size_t>(focus_)].bubble == index) world_.stations.Age(realSeconds);
}

// ---- Servidor y cliente ----

// Lo que ve un jugador: el mundo y la burbuja donde esta su nave.
SnapshotData GameSession::MakeSnapshot(int player) const {
    SnapshotData d;
    const PlayerState& me = players_[static_cast<std::size_t>(player)];
    const int bubble = fleet_[static_cast<std::size_t>(me.vessel)].bubble;
    const Bubble& b = bubbles_[static_cast<std::size_t>(bubble)];
    d.seed = world_.seed;
    d.mode = world_.mode;
    d.timeScale = world_.timeScale;
    d.origin = b.engine->GetWorld().origin;
    d.simTime = b.simTime;
    d.timeFocus = b.timeFocus;
    d.steps = b.steps;
    d.projectiles = b.projectiles;
    d.impacts = b.impacts;
    d.lostPieces = b.lostPieces;
    d.wrecks = b.wrecks;
    d.deckKind = b.deckKind;
    d.crew = b.crew;
    d.stations = world_.stations.All();
    d.nextStation = world_.stations.NextId();
    d.anomalies = world_.anomalies;
    d.species = world_.species;
    for (const Vessel& v : fleet_)
        if (v.bubble == bubble && (v.phase != GamePhase::Away || &v == &fleet_[static_cast<std::size_t>(me.vessel)])) d.vessels.push_back(v);
    for (std::size_t p = 0; p < players_.size(); ++p) {
        const PlayerState& from = players_[p];
        const Vessel& ship = fleet_[static_cast<std::size_t>(from.vessel)];
        if (ship.bubble != bubble || (ship.phase == GamePhase::Away && static_cast<int>(p) != player)) continue;
        if (static_cast<int>(p) == player) d.me = static_cast<int>(d.players.size());
        PlayerWire w;
        w.id = from.id;
        w.name = from.name;
        w.vesselId = ship.id;
        w.seats = from.seats;
        w.dialogue = from.dialogue.GetState();
        w.analysisUsed = from.analysisUsed;
        w.cursorUsed = from.cursorUsed;
        w.collected = from.collected;
        w.kills = from.kills;
        w.log = from.log;
        w.known = from.known;
        w.visited = from.visited;
        w.scanned = from.scanned;
        w.onFoot = from.onFoot;
        w.aboard = from.aboard;
        w.inRing = from.inRing;
        w.avatar = from.avatar;
        w.look = from.look;
        w.sheet = from.sheet;
        w.needs = from.needs;
        w.activity = from.activity;
        w.activityLeft = from.activityLeft;
        w.apartmentLight = from.apartmentLight;
        w.apartmentBlindOpen = from.apartmentBlindOpen;
        w.connected = from.connected;
        w.lastStrike = from.lastStrike;
        w.strikeAge = from.strikeAge;
        w.cinematic = from.cinematic;
        d.players.push_back(std::move(w));
    }
    return d;
}

// Deja esta sesion, que es la copia de un cliente, como dice la instantanea. Las posiciones llegan en
// el mundo del servidor: se pasan al de aqui con la diferencia entre los dos origenes.
void GameSession::ApplySnapshot(const SnapshotData& d) {
    if (d.vessels.empty() || d.players.empty() || d.me < 0 || d.me >= static_cast<int>(d.players.size())) return;
    Bubble& b = bubbles_.front();
    for (std::size_t i = 0; i < bubbles_.size(); ++i) bubbles_[i].active = i == 0;
    const Vec3d shift = d.origin - b.engine->GetWorld().origin;

    world_.mode = d.mode;
    world_.timeScale = d.timeScale;
    world_.stations.Restore(d.stations, d.nextStation);
    world_.anomalies = d.anomalies;
    world_.species = d.species;

    b.simTime = d.simTime;
    b.timeFocus = d.timeFocus;
    b.steps = d.steps;
    b.projectiles = d.projectiles;
    b.impacts = d.impacts;
    b.lostPieces = d.lostPieces;
    b.wrecks = d.wrecks;
    b.crew = d.crew;
    for (Projectile& p : b.projectiles) {
        p.position += shift;
        p.origin += shift;
    }
    for (ImpactFlash& f : b.impacts) {
        f.position += shift;
        f.origin += shift;
    }

    fleet_.resize(d.vessels.size());
    for (std::size_t i = 0; i < d.vessels.size(); ++i) {
        Vessel& v = fleet_[i];
        v = d.vessels[i];
        v.bubble = 0;
        v.ship.position += shift;
        v.wreckPosition += shift;
        v.frame.position += shift;
        for (MiningDrone& drone : v.drones) drone.position += shift;
        for (Contact& c : v.contacts) c.position += shift;
    }
    nextVessel_ = 1;
    for (const Vessel& v : fleet_) nextVessel_ = std::max(nextVessel_, v.id + 1);

    bool anyOnFoot = false;
    players_.resize(d.players.size());
    for (std::size_t p = 0; p < d.players.size(); ++p) {
        const PlayerWire& w = d.players[p];
        PlayerState& to = players_[p];
        const bool firstPerson = to.firstPerson;  // la vista a pie es cosa de cada cliente
        to.id = w.id;
        to.name = w.name;
        to.vessel = std::max(IndexOfId(w.vesselId), 0);
        to.seats = w.seats;
        // El tutorial: los pasos son los mismos aqui que alli; viaja solo por donde va. Apagado o
        // terminado en el servidor, apagado aqui.
        if (w.dialogue.active) {
            if (to.dialogue.StepCount() == 0) to.dialogue.Start(MakeTutorial());
            to.dialogue.SetState(w.dialogue);
        } else if (to.dialogue.Active()) {
            to.dialogue.Stop();
        }
        to.analysisUsed = w.analysisUsed;
        to.cursorUsed = w.cursorUsed;
        to.collected = w.collected;
        to.kills = w.kills;
        to.log = w.log;
        to.known = w.known;
        to.visited = w.visited;
        to.scanned = w.scanned;
        to.onFoot = w.onFoot;
        to.aboard = w.aboard;
        to.inRing = w.inRing;
        to.avatar = w.avatar;
        to.look = Sanitized(w.look);
        to.sheet = w.sheet;
        to.needs = w.needs;
        to.activity = w.activity;
        to.activityLeft = w.activityLeft;
        to.apartmentLight = w.apartmentLight;
        to.apartmentBlindOpen = w.apartmentBlindOpen;
        to.connected = w.connected;
        to.lastStrike = w.lastStrike;
        to.strikeAge = w.strikeAge;
        to.cinematic = w.cinematic;
        to.firstPerson = firstPerson;
        anyOnFoot = anyOnFoot || (w.onFoot && !w.aboard);
    }
    // La cubierta sale de su tipo: no viaja.
    if (anyOnFoot && (b.deck.boxes.empty() || b.deckKind != d.deckKind)) b.deck = MakeDeck(d.deckKind);
    b.deckKind = d.deckKind;

    focusPlayer_ = d.me;
    focus_ = players_[static_cast<std::size_t>(d.me)].vessel;
    UsePlayer(focusPlayer_);
}

// Lo unico que hace una replica por su cuenta: llevar el origen y los sistemas cargados de su motor a
// donde esta su nave, en la fecha que dijo el servidor, para poder dibujar el mundo.
void GameSession::ReplicaFrame(double realSeconds, float focalPixels) {
    UsePlayer(focusPlayer_);
    std::vector<VesselStep> t(fleet_.size());
    AdvanceBubble(vessel_->bubble, realSeconds, 0.0, t, focalPixels);
    UsePlayer(focusPlayer_);
}

void GameSession::PresentReplica(float focalPixels) {
    if (!replica_) return;
    const double seconds = replicaSeconds_;
    replicaSeconds_ = 0.0;
    ReplicaFrame(seconds, focalPixels);
}

// ---- Burbujas ----

int GameSession::CountIn(int bubble) const {
    int count = 0;
    for (const Vessel& v : fleet_) count += v.bubble == bubble ? 1 : 0;
    return count;
}

int GameSession::BubbleCount() const {
    int count = 0;
    for (std::size_t b = 0; b < bubbles_.size(); ++b) count += bubbles_[b].active && CountIn(static_cast<int>(b)) > 0 ? 1 : 0;
    return count;
}

double GameSession::WorldTime() const {
    double latest = 0.0;
    for (std::size_t b = 0; b < bubbles_.size(); ++b)
        if (bubbles_[b].active && CountIn(static_cast<int>(b)) > 0) latest = std::max(latest, bubbles_[b].simTime);
    return latest;
}

int GameSession::EyeOf(int bubble) const {
    const Vessel& focus = fleet_[static_cast<std::size_t>(focus_)];
    if (focus.bubble == bubble && focus.phase != GamePhase::Away) return focus_;
    int any = -1;
    for (std::size_t i = 0; i < fleet_.size(); ++i) {
        if (fleet_[i].bubble != bubble) continue;
        if (fleet_[i].phase != GamePhase::Away) return static_cast<int>(i);
        any = static_cast<int>(i);
    }
    return any;  // solo quedan ausentes, o -1 si no hay ninguna
}

int GameSession::ActiveIn(int bubble) const {
    int count = 0;
    for (const Vessel& v : fleet_) count += v.bubble == bubble && v.phase != GamePhase::Away ? 1 : 0;
    return count;
}

int GameSession::AboardConnected(int vessel) const {
    int count = 0;
    for (const PlayerState& p : players_) count += p.vessel == vessel && p.connected ? 1 : 0;
    return count;
}

bool GameSession::InCombat(int vessel) const { return fleet_[static_cast<std::size_t>(vessel)].combatAge < rules_.world.logoutCalm; }

// ---- Ficha y mando (docs/diseno-mantenimiento-avatar.md, apartado 3) ----

std::size_t GameSession::IndexOfPlayer(const PlayerState& p) const {
    for (std::size_t i = 0; i < players_.size(); ++i)
        if (&players_[i] == &p) return i;
    return 0;
}

void GameSession::Rename(int player, const std::string& id) {
    PlayerState& p = players_[static_cast<std::size_t>(player)];
    if (p.id == id) return;
    for (Vessel& v : fleet_) {
        if (v.owner == p.id) v.owner = id;
        if (v.delegate == p.id) v.delegate = id;
        if (v.commandOffer == p.id) v.commandOffer = id;
    }
    p.id = id;
}

int GameSession::PlayerById(const std::string& id) const {
    for (std::size_t i = 0; i < players_.size(); ++i)
        if (players_[i].id == id) return static_cast<int>(i);
    return -1;
}

bool GameSession::PresentAboard(const std::string& id, int vessel) const {
    const int p = PlayerById(id);
    return p >= 0 && players_[static_cast<std::size_t>(p)].vessel == vessel && players_[static_cast<std::size_t>(p)].connected;
}

int GameSession::CommanderOf(int vessel) const {
    const Vessel& v = fleet_[static_cast<std::size_t>(vessel)];
    if (v.commander == CommandHolder::Subcaptain) return -1;
    if (v.commander == CommandHolder::Player && PresentAboard(v.delegate, vessel)) return PlayerById(v.delegate);
    return PresentAboard(v.owner, vessel) ? PlayerById(v.owner) : -1;
}

CrewBonus GameSession::VesselBonus(int vessel) const {
    const int commander = CommanderOf(vessel);
    if (commander < 0) return SubcaptainBonus(fleet_[static_cast<std::size_t>(vessel)].subcaptain.sheet);  // un NPC no tiene estado
    CrewBonus bonus = AvatarBonus(players_[static_cast<std::size_t>(commander)].sheet);
    const double state = ConditionBonus(ConditionOfPlayer(commander), world_.mode, rules_.needs);
    for (double& b : bonus) b += state;
    return bonus;
}

std::vector<int> GameSession::CrewAboard(int vessel) const {
    std::vector<int> mates;
    for (std::size_t i = 0; i < players_.size(); ++i) {
        const PlayerState& p = players_[i];
        if (p.vessel == vessel && p.connected && p.id != fleet_[static_cast<std::size_t>(vessel)].owner) mates.push_back(static_cast<int>(i));
    }
    return mates;
}

void GameSession::CheckCommand(int vessel) {
    Vessel& v = fleet_[static_cast<std::size_t>(vessel)];
    if (!v.commandOffer.empty() && !PresentAboard(v.commandOffer, vessel)) v.commandOffer.clear();
    if (v.commander != CommandHolder::Player || PresentAboard(v.delegate, vessel)) return;
    v.commander = CommandHolder::Owner;
    v.delegate.clear();
    Vessel* const current = vessel_;
    vessel_ = &v;  // el aviso es para la tripulacion de esa nave; la burbuja en curso no cambia
    Say("Quien tenía el mando ya no está: vuelve al dueño de la nave.");
    vessel_ = current;
}

// El dueño cede el mando entero, a uno solo, o lo recupera: nunca en combate. A otro jugador hay que
// ofrecerselo, y manda cuando acepta.
CommandResult GameSession::GiveCommand(CommandHolder holder, int mate) {
    CommandResult r;
    const int vessel = IndexOf(*vessel_);
    const auto refuse = [&](const std::string& why) {
        r.why = why;
        Say(why, Audience::Player);
        return r;
    };
    if (pilot_->id != vessel_->owner) return refuse("Solo el dueño de la nave puede ceder el mando.");
    if (InCombat(vessel)) return refuse("En combate no se puede ceder ni recuperar el mando.");
    if (holder == CommandHolder::Player) {
        const std::vector<int> mates = CrewAboard(vessel);
        if (mate < 0 || mate >= static_cast<int>(mates.size())) return refuse("No hay nadie a bordo a quien ofrecer el mando.");
        const PlayerState& other = players_[static_cast<std::size_t>(mates[static_cast<std::size_t>(mate)])];
        vessel_->commandOffer = other.id;
        Say(pilot_->name + " ofrece el mando a " + other.name + ".");
    } else {
        const bool changed = vessel_->commander != holder;
        const bool offered = !vessel_->commandOffer.empty();
        vessel_->commander = holder;
        vessel_->delegate.clear();
        vessel_->commandOffer.clear();
        if (changed && holder == CommandHolder::Subcaptain) Say("El sub capitán " + vessel_->subcaptain.name + " toma el mando.");
        else if (changed) Say(pilot_->name + " recupera el mando.");
        else if (offered) Say(pilot_->name + " retira la oferta del mando.");
    }
    r.ok = true;
    return r;
}

CommandResult GameSession::AnswerCommand(bool accept) {
    CommandResult r;
    const auto refuse = [&](const std::string& why) {
        r.why = why;
        Say(why, Audience::Player);
        return r;
    };
    if (vessel_->commandOffer.empty() || vessel_->commandOffer != pilot_->id) return refuse("Nadie te ha ofrecido el mando.");
    if (accept) {
        if (InCombat(IndexOf(*vessel_))) return refuse("En combate no se puede tomar el mando.");
        vessel_->commander = CommandHolder::Player;
        vessel_->delegate = pilot_->id;
        Say(pilot_->name + " toma el mando.");
    } else {
        Say(pilot_->name + " rechaza el mando.");
    }
    vessel_->commandOffer.clear();
    r.ok = true;
    return r;
}

// ---- Nutricion, descanso y viveres (docs/diseno-mantenimiento-avatar.md, apartados 4 y 7) ----

namespace {

bool HasSpot(const DeckPlan& deck, SpotKind kind) {
    return std::any_of(deck.spots.begin(), deck.spots.end(), [kind](const DeckSpot& s) { return s.kind == kind; });
}

std::string NeedWarning(Need need, NeedLevel level, double emptyFor, const NeedRules& rules) {
    const bool food = need == Need::Nutrition;
    switch (level) {
        case NeedLevel::Low: return food ? "Empiezas a tener hambre." : "Empiezas a tener sueño.";
        case NeedLevel::Poor: return food ? "Tienes hambre: estás descuidado. Come en el comedor." : "Tienes sueño: estás descuidado. Duerme en un camarote.";
        case NeedLevel::Bad: return food ? "Mucha hambre: ve a comer." : "Mucho sueño: ve a dormir.";
        case NeedLevel::Empty: {
            const int minutes = std::max(static_cast<int>(std::ceil((rules.criticalAfter - emptyFor) / 60.0)), 1);
            return std::string(food ? "Nutrición" : "Descanso") + " a cero: en " + std::to_string(minutes) + " min tu estado será crítico.";
        }
        case NeedLevel::Critical: return food ? "Estado crítico: come ya." : "Estado crítico: duerme ya.";
        default: return {};
    }
}

}  // namespace

const DeckSpot* GameSession::NearSpot() const {
    if (!Aboard() || pilot_->station >= 0) return nullptr;
    return SpotNear(Deck(), pilot_->avatar.position, rules_.needs.spotRange);
}

bool GameSession::CanEat(std::string* why) const {
    const auto no = [why](const char* reason) {
        if (why) *why = reason;
        return false;
    };
    if (!Aboard()) return no("Para comer hay que estar dentro de la nave.");
    if (!HasSpot(Deck(), SpotKind::Meal)) return no("Esta nave no tiene comedor.");
    if (vessel_->phase != GamePhase::Flying) return no("Con la nave así no se puede comer.");
    if (InCombat(IndexOf(*vessel_))) return no("En combate no se puede comer.");
    if (vessel_->supplies <= 0.0 && !vessel_->creative) return no("Sin víveres: las expendedoras están vacías.");
    return true;
}

// Se duerme atracada, con la nave detenida y sin peligro, o con otra persona a los mandos.
bool GameSession::SafeToSleep() const {
    if (vessel_->dockPhase == DockPhase::Docked) return true;
    const int mine = IndexOf(*vessel_);
    for (const PlayerState& p : players_)
        if (&p != pilot_ && p.vessel == mine && p.connected && !p.onFoot && (p.seats & SeatBit(Seat::Pilot)) != 0) return true;
    const ShipState& s = vessel_->ship;
    const bool stopped = !vessel_->autopilot && s.warpSpeed <= 0.0 && (vessel_->orbiting || s.speed < rules_.needs.stoppedSpeed);
    const bool danger = vessel_->warning || vessel_->inHeatZone || s.defense.heat > rules_.thermal.limit;
    return stopped && !danger;
}

bool GameSession::CanSleep(std::string* why) const {
    const auto no = [why](const char* reason) {
        if (why) *why = reason;
        return false;
    };
    if (!Aboard()) return no("Para dormir hay que estar dentro de la nave.");
    if (!HasSpot(Deck(), SpotKind::Bed)) return no("Esta nave no tiene camarotes.");
    if (vessel_->phase != GamePhase::Flying) return no("Con la nave así no se puede dormir.");
    if (InCombat(IndexOf(*vessel_))) return no("En combate no se puede dormir.");
    if (!SafeToSleep()) return no("Para dormir, la nave tiene que estar atracada o detenida y sin peligro, o llevar a otro a los mandos.");
    return true;
}

CommandResult GameSession::StartActivity(Activity activity, bool anywhere) {
    CommandResult r;
    const bool eating = activity == Activity::Eating;
    std::string why;
    bool can = eating ? CanEat(&why) : CanSleep(&why);
    if (can && !anywhere) {
        const DeckSpot* spot = NearSpot();
        can = spot && spot->kind == (eating ? SpotKind::Meal : SpotKind::Bed);
        if (!can) why = eating ? "Acércate a la barra del comedor." : "Acércate a la cama de un camarote.";
    }
    if (!can) {
        r.why = why;
        Say(why, Audience::Player);
        return r;
    }
    pilot_->activity = activity;
    pilot_->activityLeft = Duration(activity, rules_.needs);
    pilot_->station = -1;
    pilot_->avatar.velocity = {};
    Say(eating ? "Pides una ración con su bebida." : "Te acuestas. E para levantarte.", Audience::Player);
    r.ok = true;
    return r;
}

// El cuerpo del jugador en curso, en su nave. Solo cuenta lo jugado: ni desconectado, ni con la nave
// perdida, ni en combate.
void GameSession::StepNeeds(double seconds) {
    PlayerState& p = *pilot_;
    if (!p.connected || vessel_->phase != GamePhase::Flying) {
        p.activity = Activity::None;
        return;
    }
    const NeedRules& rules = rules_.needs;
    if (p.activity != Activity::None) {
        const bool eating = p.activity == Activity::Eating;
        std::string why;
        if (!p.onFoot || !p.aboard) {
            p.activity = Activity::None;
        } else if (eating ? !CanEat(&why) : !CanSleep(&why)) {
            p.activity = Activity::None;
            Say((eating ? "Dejas la comida. " : "Te despiertas. ") + why, Audience::Player);
        }
    }
    if (InCombat(IndexOf(*vessel_))) return;
    Pass(p.needs, seconds, rules);
    if (p.activity != Activity::None) {
        p.activityLeft -= seconds;
        if (p.activityLeft <= 0.0) {
            const bool eating = p.activity == Activity::Eating;
            p.needs.Fill(eating ? Need::Nutrition : Need::Rest);
            p.activity = Activity::None;
            p.activityLeft = 0.0;
            Say(eating ? "Has comido: nutrición al máximo." : "Has dormido: descanso al máximo.", Audience::Player);
        }
    }
    // Avisos: uno al cruzar cada marca y, desde la insistente, uno cada cierto tiempo.
    for (std::size_t i = 0; i < p.warned.size(); ++i) {
        const Need need = static_cast<Need>(i);
        const NeedLevel level = LevelOf(p.needs, need, rules);
        bool say = level > p.warned[i];
        if (level != p.warned[i]) {
            p.remind[i] = 0.0;
        } else if (level >= NeedLevel::Bad) {
            p.remind[i] += seconds;
            say = p.remind[i] >= (level == NeedLevel::Bad ? rules.insistentEvery : rules.urgentEvery);
            if (say) p.remind[i] = 0.0;
        }
        p.warned[i] = level;
        if (say) Say(NeedWarning(need, level, p.needs.EmptyFor(need), rules), Audience::Player);
    }
}

// Lo que come el personal de la nave en curso en esas horas de a bordo. Atracada, repone la reserva:
// por ahora en cualquier estacion propia, hasta que exista el modulo Habitat.
void GameSession::StepSupplies(double shipHours) {
    Vessel& v = *vessel_;
    if (v.phase != GamePhase::Flying) return;
    const SupplyRules& rules = rules_.supplies;
    if (v.dockPhase == DockPhase::Docked) {
        const double full = SupplyReserve(rules);
        if (SupplyMonths(rules, rules.shipCrew, full - v.supplies) > 0.01) Say("Atracada: la reserva de víveres se repone.");
        v.supplies = std::max(v.supplies, full);
        v.suppliesWarned = 0;
        return;
    }
    if (!v.creative) v.supplies = std::max(v.supplies - SupplyUse(rules, rules.shipCrew, shipHours), 0.0);
    const double months = SupplyMonths(rules, rules.shipCrew, v.supplies);
    const int stage = v.supplies <= 0.0 ? 3 : months < rules.warnMonths[1] ? 2 : months < rules.warnMonths[0] ? 1 : 0;
    if (stage > v.suppliesWarned) {
        if (stage == 3) Say("Sin víveres: las expendedoras están vacías. Atraca para reponerlos.");
        else Say("Quedan víveres para menos de " + std::to_string(static_cast<int>(rules.warnMonths[static_cast<std::size_t>(stage - 1)])) + (stage == 2 ? " mes." : " meses.") + " Se reponen al atracar.");
    }
    v.suppliesWarned = stage;
}

void GameSession::RestorePlayer(int player, const PlayerSave& saved) {
    if (player < 0 || player >= static_cast<int>(players_.size())) return;
    const World& w = bubbles_.front().engine->GetWorld();
    PlayerState& p = players_[static_cast<std::size_t>(player)];
    Rename(player, SafePlayerId(saved.id));
    p.name = saved.name;
    p.analysisUsed = saved.analysisUsed;
    p.cursorUsed = saved.cursorUsed;
    p.kills = saved.kills;
    p.look = Sanitized(saved.look);
    p.sheet = saved.sheet;
    p.needs = saved.needs;
    p.activity = Activity::None;
    p.warned = {};
    p.collected = saved.collected;
    p.known = saved.knownSystems;
    p.known.resize(w.state.size(), 0);
    p.known[0] = 1;
    p.visited = saved.visitedSystems;
    p.visited.resize(w.state.size(), 0);
    p.visited[0] = 1;
    p.scanned = std::set<std::uint64_t>(saved.scanned.begin(), saved.scanned.end());
    if (p.dialogue.StepCount() == 0) p.dialogue.Start(MakeTutorial());
    p.dialogue.Resume(saved.tutorialStep);
}

bool GameSession::RestoreWorld(const WorldSave& world, std::string* error) {
    SaveData data;
    data.world = world;
    if (!data.world.ships.empty()) data.player.ship = data.world.ships.front().id;
    if (!Restore(data, error)) return false;
    // Nadie ha entrado todavia: ninguna nave esta en el mundo y ningun jugador tiene dueño.
    for (std::size_t i = 0; i < fleet_.size(); ++i) {
        if (fleet_[i].phase == GamePhase::Flying) fleet_[i].phase = GamePhase::Away;
        players_[i].connected = false;
        players_[i].seats = 0;
        Rename(static_cast<int>(i), "local-" + std::to_string(fleet_[i].id));
        players_[i].dialogue.Stop();
    }
    return true;
}

void GameSession::PlayerLeft(int player) {
    if (player < 0 || player >= static_cast<int>(players_.size())) return;
    PlayerState& p = players_[static_cast<std::size_t>(player)];
    if (!p.connected) return;
    p.connected = false;
    p.seats = 0;
    p.activity = Activity::None;
    const int vessel = p.vessel;
    PlayerState* last = nullptr;
    for (PlayerState& other : players_)
        if (other.vessel == vessel && other.connected) last = &other;
    if (AboardConnected(vessel) == 1) last->seats = kAllSeats;  // el que queda solo lo lleva todo
    CheckCommand(vessel);
    if (AboardConnected(vessel) > 0) return;
    // No queda nadie: la nave se para y espera. Saldra del mundo cuando deje de estar en combate.
    const Using ship(*this, vessel);
    if (p.onFoot) BoardAll();
    if (vessel_->phase == GamePhase::Flying) {
        HoldPosition();
        vessel_->leaving = true;
    }
}

void GameSession::PlayerBack(int player) {
    if (player < 0 || player >= static_cast<int>(players_.size())) return;
    PlayerState& p = players_[static_cast<std::size_t>(player)];
    if (p.connected) return;
    p.connected = true;
    Vessel& v = fleet_[static_cast<std::size_t>(p.vessel)];
    v.leaving = false;
    if (v.phase == GamePhase::Away) v.phase = GamePhase::Flying;  // reaparece donde estaba
    // Los puestos que sigan libres son suyos.
    for (int s = 0; s < static_cast<int>(Seat::Count); ++s)
        if (HolderOf(p.vessel, static_cast<Seat>(s)) < 0) p.seats |= 1u << s;
    UsePlayer(focusPlayer_);
}

// Una burbuja para una nave que se va: reutiliza una vacia o crea su motor, con el reloj de la que deja.
// El motor se pone ya donde esta la nave, para que al usarlo tenga cargado lo que hay alrededor.
int GameSession::OpenBubble(const Bubble& from, const Vec3d& absolute) {
    int index = -1;
    for (std::size_t b = 0; b < bubbles_.size() && index < 0; ++b)
        if (!bubbles_[b].active && bubbles_[b].engine) index = static_cast<int>(b);
    if (index < 0) {
        if (!engineFactory_) return -1;
        std::unique_ptr<eps::Engine> made = engineFactory_();
        if (!made) return -1;
        bubbles_.emplace_back(world_.seed + static_cast<std::uint32_t>(bubbles_.size()) * 7919u);
        bubbles_.back().owned = std::move(made);
        bubbles_.back().engine = bubbles_.back().owned.get();
        index = static_cast<int>(bubbles_.size()) - 1;
    }
    Bubble& b = bubbles_[static_cast<std::size_t>(index)];
    b.active = true;
    b.system = -1;
    b.simTime = from.simTime;
    b.timeFocus = from.timeFocus;
    b.steps = 0;
    b.projectiles.clear();
    b.impacts.clear();
    b.lostPieces.clear();
    b.wrecks.clear();
    World& w = b.engine->GetWorld();
    Vec3d eye = absolute - w.origin;
    for (int i = 0; i < 8; ++i) {
        b.engine->Recenter(eye);
        b.engine->Advance(eye, 800.0f, b.simTime, {}, 0.0);
    }
    return index;
}

// Pasa una nave a otra burbuja: mismo sitio del universo, en las coordenadas del otro mundo.
void GameSession::Transfer(int vessel, int bubble) {
    Vessel& v = fleet_[static_cast<std::size_t>(vessel)];
    if (v.bubble == bubble) return;
    const Vec3d shift = bubbles_[static_cast<std::size_t>(v.bubble)].engine->GetWorld().origin - bubbles_[static_cast<std::size_t>(bubble)].engine->GetWorld().origin;
    v.ship.position += shift;
    v.wreckPosition += shift;
    for (MiningDrone& d : v.drones) d.position += shift;
    v.frame = {};
    // Lo que tenia fijado en otra nave ya no esta a su lado.
    const auto drop = [](std::optional<TargetRef>& ref) {
        if (ref && ref->kind == Kind::Ship) ref.reset();
    };
    drop(v.orbiting);
    drop(v.autopilot);
    drop(v.tracking);
    v.contacts.clear();
    v.bubble = bubble;
}

// Tras el paso: la nave que sale del sistema de una burbuja con mas naves se lleva la suya, y la que
// llega sola al sistema donde hay otra burbuja entra en ella y adopta su reloj (reglas 3 a 5 del 2.3).
void GameSession::Regroup() {
    const auto distanceTo = [&](const Vessel& v, int system) {
        const World& w = bubbles_[static_cast<std::size_t>(v.bubble)].engine->GetWorld();
        return Length(v.ship.position - w.scene.WorldPosition(w.sectors[static_cast<std::size_t>(system)])) / w.extents[static_cast<std::size_t>(system)];
    };
    for (std::size_t i = 0; i < fleet_.size(); ++i) {
        Vessel& v = fleet_[i];
        if (v.phase != GamePhase::Flying) continue;
        const int here = v.bubble;
        Bubble& mine = bubbles_[static_cast<std::size_t>(here)];
        const int members = CountIn(here);
        if (members >= 2) {
            // Sale: a 1,5 radios del sistema.
            if (mine.system < 0 || distanceTo(v, mine.system) <= 1.5) continue;
            const int opened = OpenBubble(mine, v.ship.position + mine.engine->GetWorld().origin);
            if (opened < 0) continue;  // sin fabrica: la frena LeashToFleet
            Transfer(static_cast<int>(i), opened);
            if (CountIn(here) < 2) mine.system = -1;
            continue;
        }
        // Va sola: si entra (a 1,4 radios) en el sistema donde hay otra burbuja, se une a ella. Entra la
        // que llega, no la que estaba: es la que adopta el reloj de la otra. Si llegan a la vez, o las dos
        // estaban ya, entra la de numero mas alto.
        for (std::size_t b = 0; b < bubbles_.size(); ++b) {
            if (static_cast<int>(b) == here || !bubbles_[b].active) continue;
            const int eye = EyeOf(static_cast<int>(b));
            if (eye < 0) continue;
            const Vessel& host = fleet_[static_cast<std::size_t>(eye)];
            const int system = bubbles_[b].system >= 0 ? bubbles_[b].system : host.nearestSystem;
            if (v.nearestSystem != system || distanceTo(v, system) >= 1.4 || distanceTo(host, system) >= 1.4) continue;
            const bool hostWasHere = host.settled == system, wasHere = v.settled == system;
            if (hostWasHere == wasHere ? eye > static_cast<int>(i) : wasHere) continue;  // es la otra la que entra
            Transfer(static_cast<int>(i), static_cast<int>(b));
            bubbles_[b].system = system;
            mine.active = false;  // vacia: su motor queda para la siguiente
            mine.system = -1;
            break;
        }
    }
    // En que sistema queda asentada cada una: dentro de 1,4 radios, y hasta 1,5 si ya lo estaba.
    for (Vessel& v : fleet_) {
        if (v.phase != GamePhase::Flying) continue;
        const double d = distanceTo(v, v.nearestSystem);
        v.settled = d < 1.4 || (v.settled == v.nearestSystem && d <= 1.5) ? v.nearestSystem : -1;
    }
    UsePlayer(focusPlayer_);
}

bool GameSession::SettleVessel(const StepClock& k, VesselStep& t) {
    // La nave viaja con el cuerpo que domina aqui: en su marco, este no se mueve.
    RefreshFrame(vessel_->frame);
    Vec3d carried = t.hadFrame && (vessel_->frame.body >= 0 || vessel_->frame.belt >= 0) ? vessel_->frame.position - (t.frameBefore + t.shift) : Vec3d{};
    if (t.anchor) {
        if (const std::optional<TargetInfo> info = Resolve(*t.anchor)) {
            // La estacion lleva a la nave consigo, se mueva como se mueva.
            const Vec3d now = info->position;
            carried = now - (t.anchorBefore + t.shift);
            vessel_->ship.position = now + t.anchorOffset - carried;  // se suma abajo
        }
    }
    // Los drones fuera vuelan en el mismo marco que la nave: van con el planeta o el cumulo.
    for (MiningDrone& d : vessel_->drones)
        if (d.state != DroneState::Docked) d.position += carried;
    if (!t.flying) {
        vessel_->wreckPosition += carried;  // los restos siguen al planeta, no se quedan atras
        if (bubble_->steps % kContactEvery == 1) UpdateContacts();
        else RefreshContacts();
        return false;
    }
    if (!vessel_->orbiting) vessel_->ship.position += carried;
    UpdateFrame();
    // Con la nave ya llevada por la estacion: antes, la distancia saldria contra donde va a estar.
    if (!vessel_->orbiting && !vessel_->autopilot) LimitNearStations(k.real);

    if (!vessel_->orbiting) {
        KeepOutOfBodies(t.before + t.shift + carried);
        CheckRocks(t.before + t.shift + carried);
        if (vessel_->phase == GamePhase::Flying && vessel_->frame.belt < 0 && vessel_->ship.warpSpeed <= rules_.drive.impulseSpeed) CheckFieldRocks(t.before + t.shift + carried);
        if (vessel_->phase == GamePhase::Flying) KeepOutOfStructures(t.before + t.shift + carried);
    }
    if (vessel_->phase != GamePhase::Flying) return false;
    LeashToFleet();
    vessel_->warning = FindWarning();

    vessel_->ship.energy = std::min(vessel_->ship.energy, vessel_->rules.energy);
    return true;
}

void GameSession::FinishVessel(const StepClock& k, VesselStep& t) {
    // Donde ha atracado es donde reaparecera si pierde la nave.
    if (vessel_->dockPhase == DockPhase::Docked && vessel_->orbiting) vessel_->homeStation = vessel_->orbiting->index;
    // Orbitas y anomalias acaban de moverse: la nave va con su objetivo en este mismo paso.
    if (vessel_->orbiting) {
        if (const std::optional<TargetInfo> info = Resolve(*vessel_->orbiting)) vessel_->ship.position = info->position + vessel_->orbitOffset;
    }

    UpdateHeat(k.proper);
    UpdateThermal(k.proper, k.real);
    UpdateRepair(k.seconds);
    if (bubble_->steps % kContactEvery == 1) UpdateContacts();
    else RefreshContacts();
    SpreadWound(t.hullStart - vessel_->ship.hull - vessel_->directedLoss);  // calor, presion de ariete: sin direccion

    if (vessel_->creative) {
        vessel_->ship.zones = IntactHull();
        vessel_->hullHits.clear();
        vessel_->ship.hull = vessel_->rules.hull;
        vessel_->ship.energy = vessel_->rules.energy;
        vessel_->ship.antimatter = AntimatterCapacity(vessel_->ship, vessel_->rules);
        for (const Resource r : {Resource::Metal, Resource::Silicate, Resource::Ice, Resource::Gas, Resource::StellarMatter})
            if (vessel_->ship.cargo.Get(r) < 2000.0) vessel_->ship.cargo.Add(r, 2000.0 - vessel_->ship.cargo.Get(r));
        // Depositos y placas llenos. El calor sigue contando, para poder probarlo.
        DefenseState& d = vessel_->ship.defense;
        d.water = rules_.thermal.waterTank;
        d.nitrogen = rules_.thermal.nitrogenTank;
        const std::size_t a = static_cast<std::size_t>(ShieldKind::Ablative);
        d.charge[a] = ShieldCapacity(rules_.defense, ShieldKind::Ablative, d.shieldTier[a]);
    }
    if (vessel_->ship.hull <= 0.0) LoseShip();
}

int GameSession::StepFixed(double realSeconds, const ShipControls& c, float focalPixels) {
    if (replica_) {
        Step(realSeconds, c, focalPixels);
        return 0;
    }
    // Los giros son incrementos: se suman hasta que un paso los gaste. Lo demas es el ultimo valor.
    ShipControls& k = fixedControls_;
    k.turnYaw += c.turnYaw;
    k.turnPitch += c.turnPitch;
    k.turnRoll += c.turnRoll;
    k.foot.yaw += c.foot.yaw;
    k.foot.pitch += c.foot.pitch;
    k.foot.move = c.foot.move;
    k.view = c.view;
    k.throttleChange = c.throttleChange;
    k.manualBrake = k.manualBrake || c.manualBrake;

    // Con un tiron largo no se intenta recuperar todo: como mucho, ocho pasos de golpe.
    fixedPending_ = std::min(fixedPending_ + std::max(realSeconds, 0.0), kFixedStep * 8.0);
    int steps = 0;
    while (fixedPending_ >= kFixedStep) {
        fixedPending_ -= kFixedStep;
        Step(kFixedStep, k, focalPixels);
        ++steps;
        k.turnYaw = k.turnPitch = k.turnRoll = 0.0f;
        k.foot.yaw = k.foot.pitch = 0.0;
        k.manualBrake = false;
    }
    return steps;
}

// La orden de un jugador. Si no ocupa el puesto que hace falta, no se cumple, y se le dice por que.
CommandResult GameSession::ApplyAs(int player, const ShipCommand& command) {
    if (player < 0 || player >= static_cast<int>(players_.size())) return {};
    struct Back {
        GameSession& s;
        Vessel* vessel;
        PlayerState* pilot;
        ~Back() {
            s.vessel_ = vessel;
            s.pilot_ = pilot;
        }
    } back{*this, vessel_, pilot_};
    UsePlayer(player);
    const Seat seat = SeatOf(command.type);
    if (seat != Seat::Count && (pilot_->seats & SeatBit(seat)) == 0) {
        CommandResult refused;
        const int holder = HolderOf(pilot_->vessel, seat);
        refused.why = holder >= 0 ? std::string("Eso es del puesto de ") + Name(seat) + ", que lleva " + players_[static_cast<std::size_t>(holder)].name + "."
                                  : std::string("Eso es del puesto de ") + Name(seat) + ", que está libre: ocúpalo primero.";
        Say(refused.why, Audience::Player);
        return refused;
    }
    return Execute(command);
}

CommandResult GameSession::Apply(const ShipCommand& command) {
    // En la copia de un cliente la orden viaja al servidor; si no se cumple, lo dira el registro.
    if (replica_) {
        if (remote_.command) remote_.command(command);
        CommandResult sent;
        sent.ok = true;
        return sent;
    }
    return ApplyAs(focusPlayer_, command);
}

// Una orden a una nave, venga de quien venga: la da quien ocupe el puesto que hace falta.
CommandResult GameSession::ApplyTo(int vesselId, const ShipCommand& command) {
    const int index = IndexOfId(vesselId);
    if (index < 0) return {};
    const Seat seat = SeatOf(command.type);
    const int holder = seat == Seat::Count ? -1 : HolderOf(index, seat);
    if (holder >= 0) return ApplyAs(holder, command);
    const Using other(*this, index);
    return Execute(command);
}

CommandResult GameSession::Execute(const ShipCommand& c) {
    using T = CommandType;
    CommandResult r;
    // Una orden puede venir de fuera: lo que no es un valor de su enumeracion se rechaza.
    const auto within = [&](int count) { return c.value >= 0 && c.value < count; };
    switch (c.type) {
        case T::SetDrive: r.ok = within(4) && SetDrive(static_cast<DriveMode>(c.value)); break;
        case T::SetThrottle:
            SetThrottle(c.amount);
            r.ok = true;
            break;
        case T::HoldPosition:
            HoldPosition();
            r.ok = true;
            break;
        case T::Autopilot: r.ok = SetAutopilot(c.target); break;
        case T::CancelAutopilot:
            CancelAutopilot();
            r.ok = true;
            break;
        case T::Orbit: r.ok = EnterOrbitHere(); break;
        case T::DeployPower: r.ok = DeployPower(c.target); break;
        case T::DeployShipyard: r.ok = DeployShipyard(); break;
        case T::Interact: r.ok = Interact(c.target); break;
        case T::UpgradeStation: r.ok = c.index >= static_cast<int>(ModuleKind::Generator) && UpgradeStation(c.value, static_cast<ModuleKind>(c.index)); break;
        case T::DeployDrones: r.ok = DeployDrones(c.target); break;
        case T::RecallDrones:
            RecallDrones();
            r.ok = true;
            break;
        case T::ExtractElement:
            SetExtractElement(c.value);
            r.count = vessel_->extractZ;
            r.ok = true;
            break;
        case T::StartScan: r.ok = StartScan(); break;
        case T::FocusSilhouette: r.ok = StartSilhouetteFocus(c.value); break;
        case T::CancelScan:
            CancelScan();
            r.ok = true;
            break;
        case T::Fire: r.ok = within(static_cast<int>(WeaponKind::Count)) && Fire(static_cast<WeaponKind>(c.value), c.target); break;
        case T::FireAll:
            r.count = FireAll(c.target);
            r.ok = r.count > 0;
            break;
        case T::FireModule: r.ok = FireModule(c.value, c.target, &r.why); break;
        case T::Aim: r.ok = within(static_cast<int>(WeaponKind::Count)) && AimAtSolution(c.target, static_cast<WeaponKind>(c.value)); break;
        case T::Track:
            TrackTarget(c.target);
            r.ok = vessel_->tracking.has_value();
            break;
        case T::StopTracking:
            StopTracking();
            r.ok = true;
            break;
        case T::SetShield: r.ok = within(static_cast<int>(ShieldKind::Count)) && SetShield(static_cast<ShieldKind>(c.value)); break;
        case T::ShieldOn:
            SetShieldOn(c.value != 0);
            r.ok = true;
            break;
        case T::CycleShield:
            r.count = static_cast<int>(CycleShield());
            r.ok = true;
            break;
        case T::Coolant:
            if (!within(static_cast<int>(CoolantKind::Count))) break;
            SetCoolant(static_cast<CoolantKind>(c.value), c.index != 0);
            r.ok = true;
            break;
        case T::Dock: r.ok = Dock(c.target, c.value != 0); break;
        case T::Undock:
            Undock();
            r.ok = true;
            break;
        case T::Disembark: r.ok = Disembark(); break;
        case T::Board: r.ok = Board(c.value != 0); break;
        case T::Eat: r = StartActivity(Activity::Eating, c.value != 0); break;
        case T::Sleep: r = StartActivity(Activity::Sleeping, c.value != 0); break;
        case T::WalkAboard: r.ok = WalkAboard(); break;
        case T::InstallModule:
            if (within(static_cast<int>(ShipModuleKind::Count))) r.ok = InstallModule(c.index, static_cast<ShipModuleKind>(c.value), &r.why);
            else r.why = "Tipo desconocido";
            break;
        case T::MoveModule: r.ok = MoveModule(c.value, c.index, &r.why); break;
        case T::ImpulseEngine: r.ok = SetImpulseEngine(c.value, &r.why); break;
        case T::Blueprint: r.ok = FabricateBlueprint(c.value, &r.why); break;
        case T::Missiles:
            r.count = ManufactureMissiles(c.value, c.index, &r.why);
            r.ok = r.count > 0;
            break;
        case T::PointDefense: r.ok = SetPointDefense(c.value, &r.why); break;
        case T::Continue:
            r.ok = vessel_->phase == GamePhase::GameOver;
            ContinueAfterDefeat();
            break;
        case T::NextDialogue:
            pilot_->dialogue.Next();
            r.ok = true;
            break;
        case T::ReplayTip:
            pilot_->dialogue.Replay();
            r.ok = true;
            break;
        case T::AnalysisUsed:
            MarkAnalysisUsed();
            r.ok = true;
            break;
        case T::CursorUsed:
            MarkCursorUsed();
            r.ok = true;
            break;
        case T::Cinematic:
            SetCinematic(c.value != 0);
            r.ok = true;
            break;
        case T::GiveCommand:
            if (within(static_cast<int>(CommandHolder::Count))) r = GiveCommand(static_cast<CommandHolder>(c.value), c.index);
            break;
        case T::AnswerCommand:
            if (within(2)) r = AnswerCommand(c.value != 0);
            break;
        case T::Count: break;
    }
    return r;
}

}  // namespace game
