// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#include "game/GameLayer.h"
#include "game/AvatarMesh.h"
#include "game/Balance.h"

#include <array>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string_view>

#include "epsilon/FrameBuilder.h"
#include "game/MenuNebula.h"
#include "game/Settings.h"

namespace game {

using namespace eps;

namespace {

constexpr float kMetre = 0.001f;
constexpr double kModelRange = 3.0e4;  // km: mas lejos, un modelo ni llega a un pixel
// Ids de dibujo de lo que va con la nave (la origami plegada, su andamio, las bahias y los drones
// posados): van dentro de la burbuja, como el casco. Los drones en vuelo, de kFlyingDrone en adelante.
constexpr std::uint32_t kCarriedIds = 0x10000u, kCarriedOrigami = kCarriedIds, kScaffoldId = kCarriedIds + 1u, kBayIds = kCarriedIds + 16u;
constexpr std::uint32_t kFlyingDrone = 0x8000u;
// La origami en la nave: girada -90 grados sobre X (su eje, el de la nave) y 135,5 m a popa del
// centro, entre las bodegas (como en Session.cpp y construir_estacion.py).
const Quatd kOrigamiMount = Quatd::FromAxisAngle({1, 0, 0}, -1.5707963267948966);
constexpr double kOrigamiAft = 0.1355;  // km
constexpr int kDustMotes = 260;
constexpr double kDustBox = 60.0;      // km: el polvo solo existe alrededor de la nave
constexpr int kCloudCells = 3;
constexpr double kAstronomicalUnit = 1.496e8;  // km

std::uint32_t Hash(std::int64_t x, std::int64_t y, std::int64_t z) {
    std::uint64_t h = static_cast<std::uint64_t>(x) * 73856093ull ^ static_cast<std::uint64_t>(y) * 19349663ull ^ static_cast<std::uint64_t>(z) * 83492791ull;
    h ^= h >> 33;
    h *= 0xff51afd7ed558ccdull;
    h ^= h >> 33;
    return static_cast<std::uint32_t>(h);
}

float Unit(std::uint32_t h, int shift) { return static_cast<float>((h >> shift) & 0xFFu) / 255.0f; }

void ApplyLight(MeshInstance& m, const SceneLight& light) {
    m.lightDirection = light.direction;
    m.lightColor = light.color;
    m.light2Direction = light.direction2;
    m.light2Color = light.color2;
    m.ambient = light.ambient;
    m.ambientColor = light.ambientColor;
}

}  // namespace

std::array<Color, 4> NebulaRamp() {
    return {Color{0.30f, 0.035f, 0.03f, 1.0f}, Color{0.36f, 0.13f, 0.03f, 1.0f}, Color{0.34f, 0.25f, 0.07f, 1.0f}, Color{0.17f, 0.17f, 0.18f, 1.0f}};
}

Color NebulaColor(float tone) {
    const std::array<Color, 4> ramp = NebulaRamp();
    const float at = std::clamp(tone, 0.0f, 1.0f) * 3.0f;
    const int k = std::min(static_cast<int>(at), 2);
    const float t = at - static_cast<float>(k);
    const Color& a = ramp[static_cast<std::size_t>(k)];
    const Color& b = ramp[static_cast<std::size_t>(k) + 1];
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1.0f};
}

// Lejos de todo, la niebla reparte una luz suave. Cerca de una estrella o de un agujero negro
// manda una sola fuente: el lado iluminado se quema y las sombras se vuelven negras.
SceneLight GameLayer::LightAt(const Mat4f& viewRotation, const Vec3d& position) const {
    const World& w = session_.GetWorld();
    const std::size_t system = static_cast<std::size_t>(session_.NearestSystem());
    const astro::StarSystemData& data = *w.systems[system];
    const SystemState& state = w.state[system];
    const double reach = session_.Visibility() * 5000.0;  // lo que deja pasar la niebla (unas 12 UA)

    struct Source {
        Vec3d to{0, 0, 1};
        Color color{0, 0, 0, 0};
        float power = 0;
    };
    Source best, second;
    for (std::size_t m = 0; m < state.starNodes.size(); ++m) {
        const astro::StarData& star = data.StarAt(static_cast<int>(m));
        const bool hole = star.kind == astro::StarClass::BlackHole;
        const Vec3d to = w.scene.WorldPosition(state.starNodes[m]) - position;
        const double distance = std::max(Length(to), 1.0);
        const double flux = hole ? std::pow(star.radius * 3000.0 / distance, 2.0) : star.luminosity / std::pow(distance / kAstronomicalUnit, 2.0);
        // El ojo (y una camara) ven la luz en escala casi logaritmica: se usa la raiz del flujo. A 1 UA
        // de un sol la nave queda bien iluminada, con sombras duras; a 5 UA aun se nota el sol; a
        // 20 UA casi todo es la luz suave de la nebulosa.
        const float power = static_cast<float>((hole ? 1.5 : 1.15) * (1.0 - std::exp(-(hole ? flux * 0.035 : std::sqrt(flux) * 1.6))) * (hole ? 1.0 : std::exp(-distance / reach)));
        const Vec3f tint = hole ? Vec3f{1.0f, 0.62f, 0.32f} : astro::BlackbodyColor(star.temperature);
        const Source source{to, {tint.x * power, tint.y * power, tint.z * power, 1.0f}, power};
        if (power > best.power) {
            second = best;
            best = source;
        } else if (power > second.power) {
            second = source;
        }
    }

    // Eclipse: un planeta o una luna entre la nave y su estrella le quita la luz directa, con una
    // penumbra del ancho aparente de la estrella. Entonces solo queda lo que devuelven la niebla
    // y el propio planeta.
    const float unblocked = best.power;  // la nebulosa de alrededor sigue iluminada aunque la nave no
    if (best.power > 0.0f) {
        const Vec3d toStar = Normalize(best.to);
        const double starDistance = Length(best.to);
        for (const int index : state.bodies) {
            const Body& b = w.bodies[static_cast<std::size_t>(index)];
            if (!Alive(b) || b.radius < 100.0) continue;
            const Vec3d to = w.scene.WorldPosition(b.node) - position;
            const double along = Dot(to, toStar);
            if (along <= 0.0 || along >= starDistance) continue;
            const double miss = Length(to - toStar * along);
            if (miss > b.radius * 1.5) continue;
            // Angulos vistos desde la nave: el del planeta y el de la estrella (para la penumbra).
            const double planet = std::asin(std::min(b.radius / std::max(Length(to), b.radius), 1.0));
            const double gap = std::atan2(miss, along);
            const double sun = std::max(0.0047 * kAstronomicalUnit / starDistance, 0.002);
            const double covered = std::clamp((planet + sun - gap) / (2.0 * sun), 0.0, 1.0);
            const float keep = static_cast<float>(1.0 - covered * covered * (3.0 - 2.0 * covered));
            best.power *= keep;
            best.color = {best.color.r * keep, best.color.g * keep, best.color.b * keep, 1.0f};
        }
    }

    // Un planeta cercano devuelve la luz de su estrella con su propio color.
    for (const int index : state.bodies) {
        const Body& b = w.bodies[static_cast<std::size_t>(index)];
        if (!Alive(b) || b.renderable < 0 || b.radius < 100.0) continue;
        const Vec3d to = w.scene.WorldPosition(b.node) - position;
        const double ratio = b.radius / std::max(Length(to), 1.0);
        if (ratio < 0.06) continue;
        const int surface = w.renderables[static_cast<std::size_t>(b.renderable)].surface;
        if (surface < 0) continue;
        // Se ve su lado de dia si la estrella queda a nuestra espalda respecto al planeta.
        const float lit = 0.5f - 0.5f * static_cast<float>(Dot(Normalize(best.to), Normalize(to)));
        const float power = static_cast<float>(std::min(ratio * 1.1, 0.9)) * lit * std::max(best.power, 0.25f);
        if (power <= second.power) continue;
        const Color tint = LookTint(w.surfaceStore[static_cast<std::size_t>(surface)]);
        second = {to, {tint.r * power, tint.g * power, tint.b * power, 1.0f}, power};
    }

    SceneLight light;
    light.direction = Normalize(viewRotation.TransformDirection(Vec3f(best.to)));
    light.color = best.color;
    light.direction2 = Normalize(viewRotation.TransformDirection(Vec3f(second.to)));
    light.color2 = second.color;
    // Cerca de un sol el ambiente casi desaparece (sombras negras, como en el vacio); lejos, la
    // nebulosa pone una luz suave que nunca llega a ser plana del todo.
    // Se mide con la luz sin eclipsar: a la sombra de un planeta el ambiente no sube, la nave queda
    // a oscuras salvo lo que devuelven la niebla y el planeta.
    light.ambient = 0.12f + 0.43f * std::exp(-unblocked * 2.2f);
    if (unblocked > 0.0f) light.ambient *= 0.45f + 0.55f * best.power / unblocked;  // en la sombra, algo menos

    // La luz ambiente es la de la niebla: lleva su color.
    const Color fog = NebulaColor(session_.NebulaTone());
    const float top = std::max(std::max(fog.r, fog.g), fog.b);
    light.ambientColor = {0.45f + 0.55f * fog.r / top, 0.45f + 0.55f * fog.g / top, 0.45f + 0.55f * fog.b / top, 1.0f};
    return light;
}

// Las estrellas de este sistema dispersan su luz en la niebla, y de cerca muestran su corona.
void GameLayer::CollectStarLights(const FrameContext& c, FramePacket& out) const {
    const World& w = session_.GetWorld();
    const std::size_t system = static_cast<std::size_t>(session_.NearestSystem());
    const astro::StarSystemData& data = *w.systems[system];
    const SystemState& state = w.state[system];
    for (std::size_t m = 0; m < state.starNodes.size(); ++m) {
        const astro::StarData& star = data.StarAt(static_cast<int>(m));
        const bool hole = star.kind == astro::StarClass::BlackHole;
        const Vec3d rel = w.scene.WorldPosition(state.starNodes[m]) - c.cameraPosition;
        const double distance = std::max(Length(rel), 1.0);
        const double size = hole ? star.radius * 12.0 : star.radius;
        const Vec3f tint = hole ? Vec3f{1.0f, 0.62f, 0.32f} : astro::BlackbodyColor(star.temperature);
        StarLight light;
        light.viewCenter = c.viewRotation.TransformDirection(Vec3f(rel));
        light.radius = static_cast<float>(star.radius);
        light.color = {tint.x, tint.y, tint.z, 1.0f};
        light.strength = static_cast<float>(std::min(1.2 * std::pow(size / distance, 0.8), 1.5));
        light.seed = static_cast<float>(system * 7u + m * 3u) * 0.137f;
        light.corona = hole ? 0.0f : 1.0f;
        out.starLights.push_back(light);
    }
    std::sort(out.starLights.begin(), out.starLights.end(), [](const StarLight& a, const StarLight& b) { return a.strength > b.strength; });
}
// Los planetas con aire que mas ocupan en pantalla.
void GameLayer::CollectAtmospheres(const FrameContext& c, FramePacket& out) const {
    const World& w = session_.GetWorld();
    const std::size_t system = static_cast<std::size_t>(session_.NearestSystem());
    const SystemState& state = w.state[system];
    const Vec3d sun = w.scene.WorldPosition(w.sectors[system]);
    struct Found {
        AtmosphereLight air;
        double size = 0;
    };
    std::vector<Found> found;
    std::vector<std::pair<double, Vec4f>> blockers;
    for (const int index : state.bodies) {
        const Body& b = w.bodies[static_cast<std::size_t>(index)];
        if (!Alive(b) || b.renderable < 0 || b.kind == astro::PlanetClass::Belt) continue;
        {
            // Todo cuerpo grande y cercano tapa la luz del sol, tenga aire o no.
            const Vec3d rel = w.scene.WorldPosition(b.node) - c.cameraPosition;
            const double size = b.radius / std::max(Length(rel), 1.0);
            if (size > 0.002 && b.radius > 100.0) {
                const Vec3f v = c.viewRotation.TransformDirection(Vec3f(rel));
                blockers.push_back({size, Vec4f{v.x, v.y, v.z, static_cast<float>(b.radius)}});
            }
        }
        const int surface = w.renderables[static_cast<std::size_t>(b.renderable)].surface;
        if (surface < 0) continue;
        const Color air = w.surfaceStore[static_cast<std::size_t>(surface)].atmosphere;
        if (air.a <= 0.0f) continue;
        const Vec3d center = w.scene.WorldPosition(b.node);
        const Vec3d rel = center - c.cameraPosition;
        const double size = b.radius / std::max(Length(rel), 1.0);
        if (size < 0.004) continue;
        Found f;
        f.size = size;
        f.air.viewCenter = c.viewRotation.TransformDirection(Vec3f(rel));
        f.air.radius = static_cast<float>(b.radius);
        f.air.color = air;
        f.air.sunDirection = Normalize(c.viewRotation.TransformDirection(Vec3f(sun - center)));
        f.air.seed = static_cast<float>(index % 64) * 0.73f;
        const Renderable& drawn = w.renderables[static_cast<std::size_t>(b.renderable)];
        const Vec3f pole = BodyOrientation(drawn, session_.SimTime()).ToMatrix().TransformDirection(Vec3f{0, 1, 0});
        f.air.pole = Normalize(c.viewRotation.TransformDirection(pole));
        f.air.flattening = w.surfaceStore[static_cast<std::size_t>(surface)].flattening;
        // Un gigante no tiene suelo: su aire visible es una bruma fina sobre las nubes, no un halo.
        if (w.surfaceStore[static_cast<std::size_t>(surface)].kind == SurfaceKind::Gas) f.air.color.a *= 0.4f;
        found.push_back(f);
    }
    std::sort(found.begin(), found.end(), [](const Found& a, const Found& b) { return a.size > b.size; });
    for (const Found& f : found) out.atmospheres.push_back(f.air);
    std::sort(blockers.begin(), blockers.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& b : blockers) out.lightBlockers.push_back(b.second);
}

int GameLayer::RotorOfPart(const std::string& name) {
    if (name.rfind("rotor", 0) != 0) return 0;
    std::size_t i = 5;
    int rotor = 0;
    while (i < name.size() && name[i] >= '0' && name[i] <= '9') rotor = rotor * 10 + (name[i++] - '0');
    return i > 5 && i < name.size() && name[i] == '_' ? rotor : 0;
}

GameLayer::Lamp GameLayer::LampOfPart(const std::string& name, int index) {
    Lamp lamp;
    const auto has = [&](const char* word) { return name.find(word) != std::string::npos; };
    if (has("soporte") || has("mastil") || has("base")) return lamp;  // lo que sostiene la lampara
    lamp.phase = static_cast<float>((index * 37) % 100) * 0.0137f;
    if (has("baliza")) {
        lamp.kind = LampKind::Strobe;
        lamp.color = {1.7f, 1.65f, 1.55f, 1.0f};  // mas fuerte quema de blanco el casco de al lado
        lamp.range = 90.0f;
    } else if (has("luz_babor") || has("luz_estribor")) {
        lamp.kind = LampKind::Navigation;
        lamp.color = has("babor") ? Color{1.5f, 0.16f, 0.12f, 1.0f} : Color{0.14f, 1.4f, 0.33f, 1.0f};
        lamp.range = 75.0f;
        lamp.phase = 0.0f;  // las dos de navegacion laten a la vez
    } else if (name.size() > 6 && name.compare(name.size() - 6, 6, "_luces") == 0 && !has("anillo")) {
        lamp.kind = LampKind::Work;
        lamp.color = {1.1f, 0.9f, 0.62f, 1.0f};
        lamp.range = has("bahia") ? 85.0f : 65.0f;
    }
    return lamp;
}

float GameLayer::LampBlink(const Lamp& lamp, double seconds) {
    const double t = seconds + lamp.phase;
    switch (lamp.kind) {
        case LampKind::Strobe: {
            // Destello doble cada 1,6 s; entre medias, un rescoldo tenue.
            const double cycle = std::fmod(t, 1.6);
            return cycle < 0.09 || (cycle > 0.24 && cycle < 0.33) ? 1.0f : 0.06f;
        }
        case LampKind::Navigation: {
            // Latido lento: encendida algo mas de medio segundo, apagandose suave.
            const double cycle = std::fmod(t, 1.2) / 1.2;
            return cycle < 0.55 ? 1.0f : static_cast<float>(0.25 + 0.75 * std::exp(-(cycle - 0.55) * 9.0));
        }
        case LampKind::Work: return 1.0f;
        default: return 1.0f;
    }
}

Quatf GameLayer::SpinOf(int spin, double phase) {
    if (spin == 0) return Quatf{};
    // Giran en sentidos opuestos: el par de uno anula el del otro y el casco no se tuerce.
    const double sign = spin % 2 == 1 ? 1.0 : -1.0;
    return Quatf::FromAxisAngle({0, 0, 1}, static_cast<float>(std::fmod(sign * phase, 6.283185307179586)));
}

// Los anillos giran para dar 1 g en su cara interior: w = sqrt(g / r), una vuelta cada ~36 s en un
// anillo de 330 m. Danados giran mas despacio; con la nave apagada se van parando; uno que se ha
// soltado conserva el giro que llevaba.
void GameLayer::UpdateRings(const FrameContext& c) {
    const double dt = lastTime_ < 0.0 ? 0.0 : std::clamp(c.time - lastTime_, 0.0, 0.25);
    lastTime_ = c.time;
    const ZoneLayout* layout = CustomZoneLayout();
    const double radius = layout ? layout->ringRadius : 230.0;
    const double full = std::sqrt(9.81 / std::max(radius, 1.0));
    const HullZones& zones = session_.Ship().zones;
    const int ring = static_cast<int>(HullZone::WarpRing);
    const bool powered = session_.Phase() == GamePhase::Flying;
    const double target = powered ? full * std::sqrt(std::clamp(zones[static_cast<std::size_t>(ring)], 0.0, 1.0)) : 0.0;
    if (ringRate_ < 0.0) ringRate_ = target;
    else if (!ZoneLost(zones, ring)) ringRate_ += (target - ringRate_) * (1.0 - std::exp(-dt / (powered ? 8.0 : 40.0)));
    ringPhase_ = std::fmod(ringPhase_ + ringRate_ * dt, 6.283185307179586 * 64.0);
}

// El apartamento A: ventana k = 1 de la fila 1 del rotor 1 (ventanas_anillo.py: 204 por vuelta). En Blender el
// apartamento va con su X a lo largo de la tangente, su Y a lo largo del eje y su Z hacia el eje; cargado, el glTF
// queda (x, -z, y) de Blender, asi que de los ejes del apartamento a los del modelo de la nave solo hay un giro
// alrededor del eje (+Z del modelo) y su origen.
namespace {
constexpr double kApartmentAngle = 6.283185307179586 / 204.0;
}

Quatd GameLayer::ApartmentRotation(double time) const {
    const double phase = ringPhase_ + std::max(ringRate_, 0.0) * std::clamp(time - lastTime_, 0.0, 1.0);
    const Quatd turn = Quatd::Cast(SpinOf(RotorOfPart("rotor1_anillo_banda"), phase));
    return session_.Ship().orientation * turn * Quatd::FromAxisAngle({0, 0, 1}, -1.5707963267948966 - kApartmentAngle);
}

Vec3d GameLayer::ApartmentPoint(const Vec3d& metres, double time) const {
    const double c = std::cos(kApartmentAngle), s = std::sin(kApartmentAngle);
    // Origen en Blender: 328,05 m hacia fuera, 5 m atras en la tangente y 14,68 m a lo largo del eje.
    const Vec3d origin = Vec3d{c, -s, 0.0} * 328.05 - Vec3d{-s, -c, 0.0} * 5.0 + Vec3d{0.0, 0.0, 14.68};
    const double phase = ringPhase_ + std::max(ringRate_, 0.0) * std::clamp(time - lastTime_, 0.0, 1.0);
    const Quatd turn = Quatd::Cast(SpinOf(RotorOfPart("rotor1_anillo_banda"), phase));
    const Vec3d local = origin + Quatd::FromAxisAngle({0, 0, 1}, -1.5707963267948966 - kApartmentAngle).ToMatrix().TransformDirection(metres);
    return session_.Ship().position + (session_.Ship().orientation * turn).ToMatrix().TransformDirection(local * kMetre);
}

namespace {
// Piezas del glTF que no se dibujan nunca: ni montadas en el casco, ni sueltas, ni en los restos.
// La pieza sigue en el modelo y en su zona, asi que el choque y el casco por zonas no cambian.
bool HiddenPart(const ModelPart& p) { return p.name == "proa_escudo"; }
}  // namespace

void GameLayer::DrawModel(const FrameContext& c, FramePacket& out, const ModelAsset& model, const Vec3d& position, const Quatd& rotation, int modules, std::uint32_t id, double assembly, const Vec3d* origin,
                          const std::vector<PartMotion>* motion, PartFilter filter, const Anomaly* anomaly) const {
    const Vec3d rel = position - c.cameraPosition;
    // Lo que mide como un planeta (el planeta coraza) se ve desde mucho mas lejos.
    if (Length(rel) > kModelRange + (anomaly ? anomaly->radius * 40.0 : 0.0)) return;
    const Quatf toWorld = Quatf::Cast(rotation);
    const Mat4f matrix = toWorld.ToMatrix();
    const Quatf toView = c.camera.Orientation().Conjugate() * toWorld;

    // La propia nave lleva su casco por zonas: lo perdido no se dibuja y lo danado lo ensena el shader.
    const bool ownShip = assets_.ship && &model == assets_.ship.get() && partZones_.size() == model.parts.size();
    // Las naves y bastiones alienigenas, igual, con las zonas de su maqueta.
    const int alien = !ownShip && anomaly ? AlienModelOf(*anomaly) : -1;
    const std::vector<int>* alienZones = alien >= 0 && assets_.alienPartZones[static_cast<std::size_t>(alien)].size() == model.parts.size() ? &assets_.alienPartZones[static_cast<std::size_t>(alien)] : nullptr;
    const HullZones* zoneState = ownShip ? &session_.Ship().zones : alienZones ? &anomaly->zones : nullptr;
    const HullZones* zoneHeat = ownShip ? &session_.ZoneHeat() : alienZones ? &anomaly->zoneHeat : nullptr;
    const float powered = anomaly && anomaly->disabled ? 0.06f : 1.0f;  // apagada: sus luces se van
    // Cerca de la luz, la luz de la nave viene de hacia donde avanza (ShipLight).
    const SceneLight light = ownShip ? ShipLight(c, LightAt(c, position)) : LightAt(c, position);
    const ShipState& ship = session_.Ship();

    std::uint32_t part = 0;
    const float parts = static_cast<float>(std::max<std::size_t>(model.parts.size(), 1));
    const bool shutters = ownShip && session_.WindowShuttersClosed();
    const bool tufted = std::any_of(model.parts.begin(), model.parts.end(), [](const ModelPart& q) { return IsFurTuftCoat(q.coat) && q.coatMix.b < 63.5f; });  // el de textura, con todas sus capas
    for (const ModelPart& p : model.parts) {
        ++part;
        // Las piezas mod_N solo aparecen con N modulos instalados.
        if (modules >= 0 && p.name.rfind("mod_", 0) == 0 && std::atoi(p.name.c_str() + 4) > modules) continue;
        const int zone = ownShip ? partZones_[part - 1] : alienZones ? (*alienZones)[part - 1] : -1;
        if (zone >= 0 && ZoneLost(*zoneState, zone)) continue;
        if (ownShip && PieceLost(ship, static_cast<int>(part) - 1)) continue;  // arrancada sola
        if (HiddenPart(p)) continue;
        // Puertas de acero de los ventanales del anillo: solo en combate.
        if (ownShip && !shutters && p.name.find("_anillo_blindaje") != std::string::npos) continue;
        if (filter != PartFilter::All && (p.name.rfind("andamio_", 0) == 0) != (filter == PartFilter::OnlyScaffold)) continue;
        // Una animacion mueve la parte entera: su centro y su giro.
        Vec3f partPosition = p.position;
        Quatf partRotation = p.rotation;
        if (motion && part - 1 < motion->size()) {
            const PartMotion& moved = (*motion)[part - 1];
            partPosition = moved.rotation.ToMatrix().TransformDirection(p.position) + moved.offset;
            partRotation = moved.rotation * p.rotation;
        }
        // Los anillos giran sobre el eje de la nave, que pasa por el origen del modelo.
        const int spin = ownShip && part - 1 < partSpin_.size() ? partSpin_[part - 1] : 0;
        const Quatf turn = SpinOf(spin);
        Vec3f at = Vec3f(rel) + matrix.TransformDirection(turn.ToMatrix().TransformDirection(partPosition) * kMetre);

        // Despliegue: cada pieza sale de la nave, viaja y encaja en su sitio, una tras otra.
        float placed = 1.0f;
        if (assembly < 1.0) {
            placed = std::clamp((static_cast<float>(assembly) * 1.6f - static_cast<float>(part - 1) / parts * 0.6f), 0.0f, 1.0f);
            if (placed <= 0.0f) continue;
            placed = placed * placed * (3.0f - 2.0f * placed);
            if (origin) at = Vec3f(*origin - c.cameraPosition) + (at - Vec3f(*origin - c.cameraPosition)) * placed;
        }
        // Lamparas: alumbran alrededor aunque la propia lampara quede fuera de la pantalla.
        float lampGlow = 1.0f;
        if (ownShip && part - 1 < partLamp_.size() && partLamp_[part - 1].kind != LampKind::None) {
            const Lamp& lamp = partLamp_[part - 1];
            lampGlow = LampBlink(lamp, c.time);
            float power = lampGlow * shipLights_;
            if (zone >= 0) power *= static_cast<float>(std::clamp(ship.zones[static_cast<std::size_t>(zone)] * 1.6, 0.0, 1.0));
            if (power > 0.01f) {
                PointLight l;
                l.viewPosition = c.viewRotation.TransformDirection(at);
                l.range = lamp.range * kMetre;
                l.color = {lamp.color.r * power, lamp.color.g * power, lamp.color.b * power, 1.0f};
                out.pointLights.push_back(l);
                // Las balizas y las de navegacion llevan un halo en la niebla.
                if (lamp.kind != LampKind::Work && l.viewPosition.z > 0.05f) {
                    SpriteInstance s;
                    s.viewPosition = l.viewPosition;
                    s.pixelRadius = std::max((lamp.kind == LampKind::Strobe ? 16.0f : 10.0f) * kMetre / l.viewPosition.z * c.camera.FocalPx(), 2.0f);
                    s.tint = {lamp.color.r * power * 0.35f, lamp.color.g * power * 0.35f, lamp.color.b * power * 0.35f, 1.0f};
                    s.id = 0x7D000000u + part;
                    s.texture = glow_;
                    s.blend = BlendMode::Additive;
                    out.sprites.push_back(s);
                }
            }
        }
        const float radius = p.radius * kMetre * p.scale;
        if (!c.frustum.SphereVisible(at, radius * 1.2f)) continue;
        // Capas de pelaje (ModelPart::coat, altura > 0): cuantas segun lo grande que se ve; lejos, solo la base. Con los
        // mechones a la vista (desde la mitad de las capas), la mitad.
        if (p.coat.r > 0.5f && p.coat.r < 2.5f && p.coat.g > 0.0f) {
            const float metres = std::max(Length(at) / kMetre, 0.05f);
            // Las intermedias del pelaje de textura (tipo + 0,25), solo de cerca.
            if (p.coat.r - std::floor(p.coat.r) > 0.1f && FurLayersFor(c.camera.FocalPx() / metres) < kFurLayers) continue;
            if (!FurLayerShown(static_cast<int>(std::lround(p.coat.g * kFurLayers)), FurShellsShown(FurLayersFor(c.camera.FocalPx() / metres), tufted))) continue;
        }
        // Los mechones tumbados (tira con altura 1): solo mientras se ven al menos la mitad de las capas.
        if (p.coat.r > 2.5f && p.coat.g > 0.0f) {
            const float metres = std::max(Length(at) / kMetre, 0.05f);
            if (FurLayersFor(c.camera.FocalPx() / metres) < kFurLayers / 2) continue;
        }
        MeshInstance m;
        m.viewPosition = c.viewRotation.TransformDirection(at);
        m.scale = p.scale * kMetre * (0.35f + 0.65f * placed);
        m.rotation = toView * Quatf::FromAxisAngle({0.3f, 1.0f, 0.2f}, (1.0f - placed) * 3.0f) * turn * partRotation;
        ApplyLight(m, light);
        m.color = p.color;
        m.emissive = (p.emissive + (1.0f - placed) * 1.4f) * powered;
        m.id = 0x70000000u + id * 256u + part;
        m.mesh = p.mesh;
        m.texture = p.texture;
        m.soft = p.soft;
        // El pelaje tapa la censura mientras se ve al menos la mitad de sus capas; de lejos, el desenfoque.
        m.furCovered = p.furCover && FurLayersFor(c.camera.FocalPx() / std::max(Length(at) / kMetre, 0.05f)) >= kFurLayers / 2;
        m.blinkSeed = p.blink ? static_cast<float>(id) : 0.0f;  // cada persona, su parpadeo
        m.eyeSeed = p.livingEye ? static_cast<float>(id) : 0.0f;  // y su mirada, con la misma semilla
        if (p.livingEye) {
            m.surfaceA = {0.0f, p.eyeSclera.r, p.eyeSclera.g, p.eyeSclera.b};
            m.surfaceC = {0.0f, p.eyeShape.r, p.eyeShape.g, p.eyeShape.b};
        }
        m.bake = surfaceDetail_ ? p.bake : 0;
        if (p.coat.r > 0.0f) {
            // Pelaje: el hueco del horneado lleva el mapa de color de la raza (con cualquier calidad), y la humedad de ahora.
            m.bake = p.bake;
            m.surfaceC = {p.coat.r, p.coat.g, p.coat.b, AvatarWetness()};
            m.surfaceB = {AvatarFurSheen(), p.coatMix.r, p.coatMix.g, p.coatMix.b};  // brillo de la hebra (opcion de graficos) y el pelaje del aspecto
            m.surfaceA = {p.coatMark.a, p.coatMark.r, p.coatMark.g, p.coatMark.b};  // a: grosor de las marcas y zona clara (GameModels.cpp)
        }
        // Sin texturas de material (calidad Baja y Media), el interior se ve liso, como antes.
        if (!surfaceDetail_ && m.texture != 0 && std::find(assets_.surfaces.begin(), assets_.surfaces.end(), m.texture) != assets_.surfaces.end()) m.texture = 0;
        // La propia nave va dentro de la burbuja, y con ella lo que lleva encima: la lente no la deforma.
        m.foreground = id == 0 || id >= kCarriedIds;
        if (zone >= 0 && hullDetail_ > 0) {
            const std::size_t z = static_cast<std::size_t>(zone);
            m.damage = static_cast<float>(1.0 - (*zoneState)[z]);
            m.damageHeat = static_cast<float>((*zoneHeat)[z]);
            // Sin crateres clavados (solo la nave los lleva): en un alienigena, como mucho las abolladuras.
            m.damageDetail = ownShip ? hullDetail_ : std::min(hullDetail_, 2);
            m.damageSeed = static_cast<float>(part * 7u % 64u);
            // Lo que brilla por si mismo se apaga con el dano: luces y anillo de campo.
            m.emissive *= static_cast<float>(std::clamp((*zoneState)[z] * 1.6, 0.0, 1.0));
        }
        if (ownShip) {
            // El motor de impulso montado cambia el color y la fuerza del escape.
            if (ship.loadout.engine > 1 && p.emissive > 0.0f && (p.name.find("escape") != std::string::npos || p.name.find("tobera") != std::string::npos)) {
                const ImpulseEngineSpec& engine = ImpulseEngine(ship.loadout.engine);
                m.color = {engine.glow[0], engine.glow[1], engine.glow[2], 1.0f};
                m.emissive *= 1.0f + 0.45f * static_cast<float>(ship.loadout.engine - 1);
            }
            m.emissive *= shipLights_ * lampGlow;
            // El ventanal del apartamento de un jugador: con su luz y la persiana abierta brilla mas que los
            // vecinos; si no, es cristal oscuro.
            constexpr std::string_view kWindow = "rotor1_anillo_ventana_jugador_";
            if (p.name.size() > kWindow.size() && p.name.compare(0, kWindow.size(), kWindow) == 0) {
                const int player = std::atoi(p.name.c_str() + kWindow.size()) - 1;
                const bool lit = player >= 0 && player < session_.PlayerCount() && session_.PlayerAt(player).apartmentLight && session_.PlayerAt(player).apartmentBlindOpen;
                if (lit) m.emissive *= static_cast<float>(kApartmentWindowGlow);
                else {
                    m.emissive = 0.0f;
                    m.color = {0.02f, 0.025f, 0.03f, 1.0f};
                }
            }
            if (hullDetail_ >= 3) PartCraters(p, zone, spin, m, out);
        }
        if (IsFurTuftCoat(p.coat) && m.soft) out.meshes.push_back(SplitFurTuft(m));  // la parte maciza (AvatarMesh.h)
        out.meshes.push_back(m);
    }
}

// Lo que se ha soltado del casco: cada zona perdida se aleja girando con sus piezas.
void GameLayer::DrawLostPieces(const FrameContext& c, FramePacket& out) const {
    const Vec3d origin = session_.GetWorld().origin;
    for (const GameSession::LostPiece& piece : session_.LostPieces()) {
        // De la nave o de una maqueta alienigena, cada una con el reparto de zonas de sus piezas.
        const bool alien = piece.model >= 0 && piece.model < kAlienModelCount;
        const ModelAsset* model = alien ? AlienModelAsset(assets_, static_cast<AlienModel>(piece.model)).get() : assets_.ship.get();
        const std::vector<int>& zonesOf = alien ? assets_.alienPartZones[static_cast<std::size_t>(piece.model)] : partZones_;
        if (!model || zonesOf.size() != model->parts.size()) continue;
        const Vec3d center = piece.absolute - origin;
        const Vec3d rel = center - c.cameraPosition;
        if (Length(rel) > kModelRange) continue;
        const SceneLight light = LightAt(c, center);
        const Quatf toWorld = Quatf::Cast(piece.orientation);
        const Mat4f matrix = toWorld.ToMatrix();
        const Quatf toView = c.camera.Orientation().Conjugate() * toWorld;
        const Vec3f zoneCenter = Vec3f(piece.pivot) * kMetre;
        // Se enfria al alejarse: el primer momento aun brilla al rojo.
        const float heat = static_cast<float>(std::exp(-piece.age / 8.0));
        std::uint32_t index = 0;
        for (const ModelPart& p : model->parts) {
            ++index;
            if (HiddenPart(p)) continue;
            // Una pieza arrancada sola, o todas las de su zona.
            if (piece.piece >= 0 ? static_cast<int>(index) - 1 != piece.piece : zonesOf[index - 1] != piece.zone) continue;
            // Un anillo suelto sigue girando por inercia.
            const Quatf turn = SpinOf(!alien && index - 1 < partSpin_.size() ? partSpin_[index - 1] : 0);
            const Vec3f at = Vec3f(rel) + matrix.TransformDirection(turn.ToMatrix().TransformDirection(p.position) * kMetre - zoneCenter);
            const float radius = p.radius * kMetre * p.scale;
            if (!c.frustum.SphereVisible(at, radius * 1.2f)) continue;
            MeshInstance m;
            m.viewPosition = c.viewRotation.TransformDirection(at);
            m.scale = p.scale * kMetre;
            m.rotation = toView * turn * p.rotation;
            ApplyLight(m, light);
            m.color = p.color;
            m.emissive = 0.0f;  // sin energia: sus luces ya no brillan
            m.id = 0x77000000u + static_cast<std::uint32_t>(piece.model + 1) * 0x10000u + static_cast<std::uint32_t>(piece.zone) * 256u + index;
            m.mesh = p.mesh;
            m.texture = p.texture;
            m.soft = p.soft;
            if (hullDetail_ > 0) {
                m.damage = 0.85f;
                m.damageHeat = heat;
                m.damageDetail = std::min(hullDetail_, 2);  // sin agujeros: ya es un trozo suelto
                m.damageSeed = static_cast<float>(index * 7u % 64u);
            }
            out.meshes.push_back(m);
        }
    }
}

// Nubes en una rejilla fija del mundo: al avanzar, unas se quedan atras y aparecen otras.
void GameLayer::DrawClouds(const FrameContext& c, FramePacket& out) const {
    // Telescopio (menu): la Nebulosa Naranja vista de lejos, como en el menu de Epsilon 0. Una banda
    // diagonal de gas incandescente, de arriba a la izquierda a abajo a la derecha, con el centro
    // naranja y amarillo, bordes rojos y nubes moradas y oscuras alrededor que llenan la pantalla.
    // Cada nube se situa en la pantalla (u de -1 a 1 a lo ancho, v a lo alto, -v arriba) a una
    // distancia fija; la vista tiene +Z al frente y -Y arriba, con 90 grados de ancho.
    if (telescope_) {
        if (telescopeImage_) return;  // el fondo es una imagen: no hay nubes que calcular
        constexpr float kDistance = 4.0e7f;  // km: solo cuenta la proporcion
        const float aspect = c.camera.Height() > 0 ? static_cast<float>(c.camera.Height()) / static_cast<float>(c.camera.Width()) : 0.5625f;
        // La tabla de nubes es la misma con la que el HUD estima el brillo del fondo.
        const auto& lobes = MenuNebulaLobes();
        for (std::size_t i = 0; i < lobes.size(); ++i) {
            const MenuLobe& l = lobes[i];
            const float z = kDistance * (1.0f + l.depth * 0.5f);
            const Vec3f view(l.u * z, l.v * z * aspect, z);
            NebulaInstance n;
            n.viewCenter = view;
            n.radius = kDistance * l.r;
            n.inner = l.inner;
            n.outer = l.outer;
            n.density = l.density;
            n.seed = static_cast<float>(i * 13 + 5) + (l.plasma ? 1000.0f : 0.0f);  // 1000: borde de plasma
            n.distance = Length(view);
            out.nebulae.push_back(n);
        }        return;
    }
    const World& w = const_cast<GameSession&>(session_).GetWorld();
    const double cell = session_.Visibility() * 1.6;
    const Vec3d absolute = c.cameraPosition + w.origin;
    const auto index = [cell](double v) { return static_cast<std::int64_t>(std::floor(v / cell)); };
    const std::int64_t cx = index(absolute.x), cy = index(absolute.y), cz = index(absolute.z);

    struct Candidate {
        Vec3d position;
        float radius, seed, distance;
    };
    std::vector<Candidate> near;
    for (std::int64_t x = cx - 1; x <= cx + 1; ++x)
        for (std::int64_t y = cy - 1; y <= cy + 1; ++y)
            for (std::int64_t z = cz - 1; z <= cz + 1; ++z) {
                const std::uint32_t h = Hash(x, y, z);
                const Vec3d center = Vec3d{(static_cast<double>(x) + Unit(h, 0)) * cell, (static_cast<double>(y) + Unit(h, 8)) * cell, (static_cast<double>(z) + Unit(h, 16)) * cell};
                const Vec3d rel = center - absolute;
                near.push_back({rel + c.cameraPosition, static_cast<float>(cell) * (0.55f + 0.4f * Unit(h, 24)), static_cast<float>(h % 64u), static_cast<float>(Length(rel))});
            }
    std::sort(near.begin(), near.end(), [](const Candidate& a, const Candidate& b) { return a.distance < b.distance; });

    for (int i = 0; i < kCloudCells && i < static_cast<int>(near.size()); ++i) {
        const Candidate& n = near[static_cast<std::size_t>(i)];
        const Vec3f rel(n.position - c.cameraPosition);
        // Cada nube tiene su punto de la paleta, cerca del de la zona.
        const Color tone = NebulaColor(session_.NebulaTone() + (n.seed / 64.0f - 0.5f) * 0.6f);
        const Color bright{tone.r * 2.4f, tone.g * 2.4f, tone.b * 2.4f, 1.0f};
        NebulaInstance v;
        v.viewCenter = c.viewRotation.TransformDirection(rel);
        v.radius = n.radius;
        v.inner = bright;
        v.outer = tone;
        v.density = 0.8f;
        v.seed = n.seed;
        v.distance = n.distance;
        out.nebulae.push_back(v);
    }
}

// Motas fijas en el espacio que se envuelven alrededor de la nave. La estela crece con la velocidad.
void GameLayer::DrawDust(const FrameContext& c, FramePacket& out) const {
    const ShipState& ship = session_.Ship();
    const Vec3d heading = ship.moveDirection;
    const double streakKm = std::min(ship.speed * 0.012, kDustBox * 0.6);

    const float focal = c.camera.FocalPx();
    const Color fog = NebulaColor(session_.NebulaTone());
    for (int i = 0; i < kDustMotes; ++i) {
        const std::uint32_t h = Hash(i, i * 7 + 3, i * 13 + 5);
        Vec3d p{Unit(h, 0) * kDustBox * 2.0, Unit(h, 8) * kDustBox * 2.0, Unit(h, 16) * kDustBox * 2.0};
        const Vec3d world = c.cameraPosition + session_.GetWorld().origin;
        const auto wrap = [](double v, double base) {
            const double size = kDustBox * 2.0;
            double r = std::fmod(v - base, size);
            if (r < 0.0) r += size;
            return r - kDustBox;
        };
        const Vec3d rel{wrap(p.x, world.x), wrap(p.y, world.y), wrap(p.z, world.z)};
        const Vec3f view = c.viewRotation.TransformDirection(Vec3f(rel));
        if (view.z <= 0.5f) continue;

        const float fade = std::min(1.0f - static_cast<float>(Length(rel) / (kDustBox * 1.7)), 1.0f);
        if (fade <= 0.02f) continue;
        Color tint{fog.r * 2.5f + 0.25f, fog.g * 2.5f + 0.25f, fog.b * 2.5f + 0.25f, fade * 0.55f};
        if (streakKm > 0.3) {
            // La cola suele quedar detras de la camara: se recorta justo delante de ella.
            Vec3f tail = c.viewRotation.TransformDirection(Vec3f(rel - heading * streakKm));
            if (tail.z < 0.5f) tail = view + (tail - view) * ((view.z - 0.5f) / (view.z - tail.z));
            out.lines.push_back({view, tail, tint});
        } else {
            SpriteInstance s;
            s.viewPosition = view;
            s.pixelRadius = std::max(0.05f / view.z * focal, 1.1f);
            s.tint = tint;
            s.id = 0x71000000u + static_cast<std::uint32_t>(i);
            s.texture = glow_;
            s.blend = BlendMode::Additive;
            out.sprites.push_back(s);
        }
    }
}

// La nave se desmantela: cada pieza sale por su lado, girando, entre explosiones sucesivas.
void GameLayer::DrawWreck(const FrameContext& c, FramePacket& out) const {
    const double age = session_.WreckAge();
    const Vec3d center = session_.WreckPosition();
    const SceneLight light = LightAt(c, center);
    const Vec3d rel = center - c.cameraPosition;
    const Mat4f matrix = Quatf::Cast(wreckRotation_).ToMatrix();
    const Quatf toView = c.camera.Orientation().Conjugate() * Quatf::Cast(wreckRotation_);
    const float focal = c.camera.FocalPx();
    const float heat = static_cast<float>(std::exp(-age * 0.8));

    std::uint32_t index = 0;
    const bool zoned = partZones_.size() == assets_.ship->parts.size();
    for (const ModelPart& p : assets_.ship->parts) {
        ++index;
        if (HiddenPart(p)) continue;
        if (zoned && partZones_[index - 1] >= 0 && ZoneLost(session_.Ship().zones, partZones_[index - 1])) continue;  // ya se habia soltado
        const std::uint32_t h = Hash(index, 17, 91);
        // Las piezas tardan en soltarse: primero se abre la popa, y el resto la sigue.
        const float release = Unit(h, 0) * 2.2f;
        const float free = std::max(static_cast<float>(age) - release, 0.0f);
        const Quatf turn = SpinOf(index - 1 < partSpin_.size() ? partSpin_[index - 1] : 0);
        const Vec3f local = turn.ToMatrix().TransformDirection(p.position) * kMetre;
        const Vec3f away = Normalize(local + Vec3f{Unit(h, 8) - 0.5f, Unit(h, 16) - 0.5f, Unit(h, 24) - 0.5f} * 0.5f);
        const Vec3f at = Vec3f(rel) + matrix.TransformDirection(local + away * (free * (0.12f + 0.20f * Unit(h, 4))));
        const float radius = p.radius * kMetre * p.scale;
        if (!c.frustum.SphereVisible(at, radius * 1.2f)) continue;

        const Quatf tumble = Quatf::FromAxisAngle(Normalize(Vec3f{Unit(h, 2) - 0.5f, Unit(h, 10) - 0.5f, Unit(h, 18) - 0.2f}), free * (0.2f + Unit(h, 6)));
        MeshInstance m;
        m.viewPosition = c.viewRotation.TransformDirection(at);
        m.scale = p.scale * kMetre;
        m.rotation = toView * tumble * turn * p.rotation;
        ApplyLight(m, light);
        m.color = {p.color.r * (0.45f + heat), p.color.g * (0.35f + heat * 0.6f), p.color.b * (0.30f + heat * 0.3f), 1.0f};
        m.emissive = heat * 1.4f * Unit(h, 12);
        m.id = 0x72000000u + index;
        m.mesh = p.mesh;
        m.texture = p.texture;
        m.soft = p.soft;
        out.meshes.push_back(m);
    }

    const auto flash = [&](const Vec3f& where, float km, const Color& tint, std::uint32_t id) {
        const Vec3f view = c.viewRotation.TransformDirection(where);
        if (view.z <= 0.05f) return;
        SpriteInstance s;
        s.viewPosition = view;
        s.pixelRadius = km / view.z * focal;
        s.tint = tint;
        s.id = 0x73000000u + id;
        s.texture = glow_;
        s.blend = BlendMode::Additive;
        s.fogReach = 50.0f;
        out.sprites.push_back(s);
    };

    // Estallidos a lo largo del casco, cada uno con su momento.
    for (std::uint32_t i = 0; i < 14; ++i) {
        const std::uint32_t h = Hash(i, 3, 41);
        const float born = Unit(h, 0) * 4.0f;
        const float life = static_cast<float>(age) - born;
        if (life < 0.0f || life > 1.3f) continue;
        const float fade = 1.0f - life / 1.3f;
        const Vec3f local{(Unit(h, 8) - 0.5f) * 0.6f, (Unit(h, 16) - 0.5f) * 0.4f, (Unit(h, 24) - 0.5f) * 1.2f};
        const float bright = 5.0f * fade * fade;
        flash(Vec3f(rel) + matrix.TransformDirection(local), 0.3f + life * 0.7f, {bright, bright * 0.62f, bright * 0.25f, 1.0f}, i);
    }
    // La explosion final, cuando cede el reactor.
    const float final = static_cast<float>(age) - 4.2f;
    if (final > 0.0f && final < 2.8f) {
        const float fade = std::exp(-final * 2.2f);
        flash(Vec3f(rel), 1.2f + final * 3.0f, {9.0f * fade, 7.0f * fade, 4.0f * fade, 1.0f}, 100);
    }

    NebulaInstance cloud;
    cloud.viewCenter = c.viewRotation.TransformDirection(Vec3f(rel));
    cloud.radius = 0.9f + static_cast<float>(age) * 0.7f;
    const float glow = 0.5f + 3.0f * heat;
    cloud.inner = {1.0f * glow, 0.5f * glow, 0.14f * glow, 1.0f};
    cloud.outer = {0.25f, 0.10f, 0.05f, 1.0f};
    cloud.density = 2.4f * std::max(1.0f - static_cast<float>(age) / 9.0f, 0.0f);
    cloud.seed = 7.0f;
    cloud.distance = Length(Vec3f(rel));
    out.nebulae.push_back(cloud);
}

// Al formarse la curvatura, el espacio se pliega delante de la nave. Es la misma lente del
// agujero negro: dobla de verdad lo que hay detras, y la burbuja crece y se traga la vista.
void GameLayer::DrawWarpLens(const FrameContext& c, FramePacket& out) const {
    const ShipState& ship = session_.Ship();
    const double charge = ship.warpCharge;
    if (charge <= 0.01 || charge >= 0.995) return;
    const float focal = c.camera.FocalPx();
    const float grown = static_cast<float>(charge * charge * charge);
    const Vec3f rel = Vec3f(ship.position + Heading(ship) * 26.0 - c.cameraPosition);

    BlackHoleInstance h;
    h.viewCenter = c.viewRotation.TransformDirection(rel);
    if (h.viewCenter.z <= 1.0f) return;
    h.schwarzschildRadius = 0.03f + 10.0f * grown;  // crece hasta tragarse la pantalla
    h.viewAxis = Normalize(c.viewRotation.TransformDirection(Vec3f(Heading(ship))));
    h.spin = 0.0f;
    h.discInner = 2.4f;
    h.discOuter = 7.0f;
    h.discBrightness = 0.0f;  // sin disco: solo la curvatura del espacio
    h.seed = 3.0f;
    h.reach = 60.0f;
    h.distance = Length(rel);
    h.pixelRadius = h.reach * h.schwarzschildRadius / h.distance * focal;
    out.blackHoles.push_back(h);
}

// Los pulsos del barrido (tres anillos que salen de la nave) estan apagados por ahora. Para
// volver a verlos, poner esto a true.
constexpr bool kScanPulseVisible = false;

// El barrido se ve como una onda que sale de la nave, en dos frecuencias.
void GameLayer::DrawScanPulse(const FrameContext& c, FramePacket& out) const {
    if (!kScanPulseVisible || !session_.Scanning()) return;
    const float focal = c.camera.FocalPx();
    const Vec3f rel(session_.Ship().position - c.cameraPosition);
    const Vec3f view = c.viewRotation.TransformDirection(rel);
    if (view.z <= 0.1f) return;
    const float clock = static_cast<float>(c.time);
    for (int i = 0; i < 3; ++i) {
        const float phase = std::fmod(clock * 0.45f + static_cast<float>(i) / 3.0f, 1.0f);
        const float fade = (1.0f - phase) * (1.0f - phase) * 0.9f;
        SpriteInstance s;
        s.viewPosition = view;
        s.pixelRadius = (0.8f + phase * 30.0f) / view.z * focal;
        s.tint = i % 2 == 0 ? Color{0.75f * fade, 0.35f * fade, 1.2f * fade, 1.0f} : Color{1.2f * fade, 0.62f * fade, 0.16f * fade, 1.0f};
        s.id = 0x74000000u + static_cast<std::uint32_t>(i);
        s.texture = ring_;
        s.blend = BlendMode::Additive;
        out.sprites.push_back(s);
    }
}

// --- Dano en 3D: solo con la calidad maxima ---------------------------------------------------

namespace {

constexpr float kCraterMinimum = 10.0f;  // m: radio del golpe mas pequeno
constexpr float kCraterGrowth = 220.0f;  // m por raiz de la parte del casco que se lleva

float Rand(std::uint32_t seed, std::uint32_t salt) { return Unit(Hash(seed, salt, 977), 0) * (255.0f / 256.0f) + Unit(Hash(seed, salt, 31), 8) / 256.0f; }

// Giro que lleva +Z a direction, con un alabeo alrededor de ella.
Quatf AlongZ(const Vec3f& direction, float roll) {
    const Vec3f z{0, 0, 1};
    const Vec3f d = Normalize(direction);
    const Vec3f axis = Cross(z, d);
    const float s = Length(axis), cosine = std::clamp(Dot(z, d), -1.0f, 1.0f);
    const Quatf turn = s > 1e-6f ? Quatf::FromAxisAngle(axis * (1.0f / s), std::atan2(s, cosine)) : (cosine > 0.0f ? Quatf{} : Quatf::FromAxisAngle({1, 0, 0}, 3.14159265f));
    return Quatf::FromAxisAngle(d, roll) * turn;
}

Vec3d ToDouble(const Vec3f& v) { return {v.x, v.y, v.z}; }

// Dos ejes perpendiculares a n.
void Tangents(const Vec3f& n, Vec3f& t1, Vec3f& t2) {
    t1 = Normalize(Cross(n, std::fabs(n.y) < 0.9f ? Vec3f{0, 1, 0} : Vec3f{1, 0, 0}));
    t2 = Cross(n, t1);
}

}  // namespace

// Rayo contra los triangulos de las piezas que siguen en la nave, en metros del modelo.
float GameLayer::HullReach(const Vec3f& direction) const {
    // Un rayo desde lejos hacia el centro: lo primero que toca es lo que mas sobresale por ese lado.
    constexpr float kFar = 5000.0f;
    const Vec3f d = Normalize(direction + Vec3f{0, 0, 1e-9f});
    Vec3f hit, normal;
    int zone = -1;
    float distance = 0.0f;
    if (!RayShip(d * kFar, d * -1.0f, -1, hit, normal, zone, nullptr, &distance)) return 0.0f;
    return std::max(kFar - distance, 0.0f);
}

bool GameLayer::RayShip(const Vec3f& origin, const Vec3f& direction, int onlyZone, Vec3f& hit, Vec3f& normal, int& zone, int* spinOut, float* distanceOut) const {
    if (!assets_.ship) return false;
    const ShipState& ship = session_.Ship();
    float best = 1e30f;
    for (std::size_t i = 0; i < assets_.ship->parts.size() && i < partZones_.size(); ++i) {
        const ModelPart& p = assets_.ship->parts[i];
        const int z = partZones_[i];
        if (!p.collision || z < 0 || ZoneLost(ship.zones, z) || PieceLost(ship, static_cast<int>(i)) || (onlyZone >= 0 && z != onlyZone)) continue;
        // Una pieza que gira se mira en el marco de su rotor: ahi quedan su malla y el crater.
        const int spin = i < partSpin_.size() ? partSpin_[i] : 0;
        const Mat4f unspin = SpinOf(spin).Conjugate().ToMatrix();
        const Vec3f so = unspin.TransformDirection(origin), sd = unspin.TransformDirection(direction);
        const Mat4f back = p.rotation.Conjugate().ToMatrix();
        const float scale = std::max(p.scale, 1e-6f);
        const Vec3f o = back.TransformDirection(so - p.position) * (1.0f / scale);
        const Vec3f d = back.TransformDirection(sd);
        // Fuera de su esfera, ni se mira.
        const Vec3f toCenter = o * -1.0f;
        const float along = Dot(toCenter, d);
        if (Dot(toCenter, toCenter) - along * along > p.radius * p.radius * 1.1f) continue;
        const MeshData& mesh = *p.collision;
        for (std::size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
            const Vec3f a = mesh.vertices[mesh.indices[t]].position, b = mesh.vertices[mesh.indices[t + 1]].position, cc = mesh.vertices[mesh.indices[t + 2]].position;
            const Vec3f e1 = b - a, e2 = cc - a;
            const Vec3f pv = Cross(d, e2);
            const float det = Dot(e1, pv);
            if (std::fabs(det) < 1e-9f) continue;
            const float inv = 1.0f / det;
            const Vec3f tv = o - a;
            const float u = Dot(tv, pv) * inv;
            if (u < 0.0f || u > 1.0f) continue;
            const Vec3f qv = Cross(tv, e1);
            const float v = Dot(d, qv) * inv;
            if (v < 0.0f || u + v > 1.0f) continue;
            const float distance = Dot(e2, qv) * inv * scale;
            if (distance <= 0.0f || distance >= best) continue;
            best = distance;
            zone = z;
            hit = so + sd * distance;
            Vec3f n = Normalize(p.rotation.ToMatrix().TransformDirection(Cross(e1, e2)));
            if (Dot(n, sd) > 0.0f) n = n * -1.0f;
            normal = n;
            if (spinOut) *spinOut = spin;
            if (distanceOut) *distanceOut = distance;
        }
    }
    return best < 1e29f;
}

// Cada golpe nuevo se clava una vez en el casco: un rayo desde donde vino hasta la zona que recibio.
void GameLayer::SyncCraters() const {
    const auto& hits = session_.HullHits();
    for (auto it = craters_.begin(); it != craters_.end();) {
        const bool alive = std::any_of(hits.begin(), hits.end(), [&](const GameSession::HullHit& h) { return h.id == it->first; });
        it = alive ? std::next(it) : craters_.erase(it);
    }
    for (const GameSession::HullHit& h : hits) {
        if (craters_.count(h.id)) continue;
        Crater crater;
        crater.seed = static_cast<std::uint32_t>(h.id) * 2654435761u;
        const Vec3f from = Normalize(Vec3f(h.from) + Vec3f{0, 0, 1e-6f});
        // Cerca del centro de la zona, pero no siempre en el mismo punto. El centro del anillo es su
        // hueco: ahi se apunta al tramo del lado por el que llego el golpe.
        const Vec3f jitter{Rand(crater.seed, 1) - 0.5f, Rand(crater.seed, 2) - 0.5f, Rand(crater.seed, 3) - 0.5f};
        Vec3f target = Vec3f(ZoneInfo(h.zone).center);
        float spread = 80.0f;
        if (h.zone == static_cast<int>(HullZone::WarpRing)) {
            const float across = std::sqrt(from.x * from.x + from.y * from.y);
            const Vec3f side = across > 1e-3f ? Vec3f{from.x / across, from.y / across, 0.0f} : Vec3f{Rand(crater.seed, 4) - 0.5f, Rand(crater.seed, 5) - 0.5f, 0.0f};
            const ZoneLayout* layout = CustomZoneLayout();
            target = target + Normalize(side + Vec3f{0, 0, 1e-6f}) * (layout ? static_cast<float>(layout->ringRadius) : 230.0f);
            spread = 24.0f;
        }
        target = target + jitter * spread;
        // Un proyectil sabe donde dio: su trayectoria sigue hasta la superficie real del modelo.
        if (h.located) target = Vec3f(h.point);
        const Vec3f origin = target + from * 3000.0f;
        const Vec3f direction = Normalize(target - origin);
        Vec3f point, normal;
        int zone = -1, spin = 0;
        // Con la trayectoria, lo primero que encuentra en el modelo de verdad; sin ella, la zona que recibio.
        const bool found = h.located ? RayShip(origin, direction, -1, point, normal, zone, &spin) || RayShip(origin, direction, h.zone, point, normal, zone, &spin)
                                     : RayShip(origin, direction, h.zone, point, normal, zone, &spin) || RayShip(origin, direction, -1, point, normal, zone, &spin);
        if (found) {
            const float intensity = static_cast<float>(h.intensity);
            crater.valid = true;
            crater.zone = zone;
            crater.spin = spin;
            crater.phase = ringPhase_;
            crater.center = point;
            crater.normal = normal;
            crater.radius = (kCraterMinimum + kCraterGrowth * std::sqrt(intensity)) * (h.blunt ? 1.4f : 1.0f);
            crater.depth = std::clamp(0.35f + 4.0f * intensity, 0.35f, 1.0f) * (h.blunt ? 0.45f : 1.0f);
        }
        craters_[h.id] = crater;
    }
}

// Los crateres que tocan esta pieza, en sus propias unidades: los cuatro mas grandes.
void GameLayer::PartCraters(const ModelPart& p, int zone, int spin, MeshInstance& m, FramePacket& out) const {
    if (zone < 0 || craters_.empty()) return;
    struct Near {
        const Crater* crater;
        float heat, size;
    };
    std::vector<Near> near;
    const float reach = p.radius * p.scale;
    for (const GameSession::HullHit& h : session_.HullHits()) {
        const auto found = craters_.find(h.id);
        if (found == craters_.end() || !found->second.valid || ZoneLost(session_.Ship().zones, found->second.zone)) continue;
        const Crater& k = found->second;
        // Un crater del anillo esta en el marco del rotor: no toca lo que va fijo, ni al reves.
        if (k.spin != spin) continue;
        if (Length(k.center - p.position) > reach + k.radius * 1.35f) continue;
        near.push_back({&k, static_cast<float>(std::exp(-h.age / 12.0)), k.radius * k.depth});
    }
    if (near.empty()) return;
    std::sort(near.begin(), near.end(), [](const Near& a, const Near& b) { return a.size > b.size; });
    const Mat4f back = p.rotation.Conjugate().ToMatrix();
    const float inv = 1.0f / std::max(p.scale, 1e-6f);
    m.craterFirst = static_cast<std::uint32_t>(out.craters.size());
    m.craterCount = static_cast<std::uint32_t>(std::min<std::size_t>(near.size(), kMaxMeshCraters));
    m.doubleSided = true;
    for (std::uint32_t i = 0; i < m.craterCount; ++i) {
        const Crater& k = *near[i].crater;
        MeshCrater mc;
        mc.center = back.TransformDirection(k.center - p.position) * inv;
        mc.radius = k.radius * inv;
        mc.depth = k.depth;
        mc.heat = near[i].heat;
        mc.seed = static_cast<float>(k.seed % 97u);
        out.craters.push_back(mc);
    }
}

// Lo que asoma de cada crater: vigas en I dobladas y chapas abiertas como petalos, al rojo al
// principio. Va pegado a la nave, con su giro.
void GameLayer::DrawCraterDetail(const FrameContext& c, FramePacket& out, const Vec3d& position, const Quatd& rotation, const SceneLight& light) const {
    if (assets_.girder == kNoMesh) return;
    const Vec3d rel = position - c.cameraPosition;
    const Quatf toWorld = Quatf::Cast(rotation);
    const Mat4f matrix = toWorld.ToMatrix();
    const Quatf toView = c.camera.Orientation().Conjugate() * toWorld;
    const Color steel{0.30f, 0.30f, 0.33f, 1.0f}, hot{1.0f, 0.42f, 0.14f, 1.0f};
    std::uint32_t index = 0;
    for (const GameSession::HullHit& h : session_.HullHits()) {
        const auto found = craters_.find(h.id);
        if (found == craters_.end() || !found->second.valid || ZoneLost(session_.Ship().zones, found->second.zone)) continue;
        const Crater& k = found->second;
        const float heat = static_cast<float>(std::exp(-h.age / 10.0));
        // Lo que asoma de un crater del anillo gira con el.
        const Mat4f turn = SpinOf(k.spin).ToMatrix();
        const Vec3f center = turn.TransformDirection(k.center), normal = turn.TransformDirection(k.normal);
        Vec3f t1, t2;
        Tangents(normal, t1, t2);
        const bool hole = k.depth > 0.4f;
        const int count = 2 + static_cast<int>(k.depth * 6.0f) + (hole ? 3 : 0);
        for (int j = 0; j < count; ++j) {
            const std::uint32_t s = k.seed + static_cast<std::uint32_t>(j) * 7919u;
            const float angle = Rand(s, 11) * 6.2831853f;
            const Vec3f around = t1 * std::cos(angle) + t2 * std::sin(angle);
            const bool petal = hole && j % 3 == 2;
            // Las vigas nacen en el fondo y asoman por el borde; las chapas se abren desde el labio.
            const float ring = petal ? 0.45f + 0.25f * Rand(s, 12) : 0.2f + 0.55f * Rand(s, 12);
            const Vec3f base = center + around * (k.radius * ring) - normal * (k.radius * (petal ? 0.05f : 0.15f));
            const Vec3f out1 = petal ? around * 0.9f + normal * 0.5f : normal * (0.7f + 0.3f * Rand(s, 13)) + around * (0.25f + 0.6f * Rand(s, 14));
            const Vec3f tilt{Rand(s, 15) - 0.5f, Rand(s, 16) - 0.5f, Rand(s, 17) - 0.5f};
            const Vec3f direction = Normalize(out1 + tilt * 0.35f);
            const float length = k.radius * (petal ? 0.3f + 0.15f * Rand(s, 18) : 0.22f + 0.35f * Rand(s, 18));
            const Vec3f at = Vec3f(rel) + matrix.TransformDirection(base * kMetre);
            if (!c.frustum.SphereVisible(at, length * kMetre)) continue;
            MeshInstance m;
            m.viewPosition = c.viewRotation.TransformDirection(at);
            m.scale = length * kMetre;
            m.rotation = toView * AlongZ(direction, Rand(s, 19) * 6.2831853f);
            ApplyLight(m, light);
            const float glow = heat * (0.4f + 0.6f * Rand(s, 20));
            m.color = {steel.r + (hot.r - steel.r) * glow * 0.6f, steel.g + (hot.g - steel.g) * glow * 0.6f, steel.b + (hot.b - steel.b) * glow * 0.6f, 1.0f};
            m.emissive = glow * 1.2f;
            m.damage = 0.55f;
            m.damageHeat = heat;
            m.damageDetail = 2;
            m.damageSeed = static_cast<float>(s % 64u);
            m.mesh = petal ? assets_.plate : assets_.girder;
            m.id = 0x78000000u + (index++ & 0xFFFFFFu);
            out.meshes.push_back(m);
        }
    }
}

// Escombros: lo que cada golpe arranca sale despedido del crater y se queda atras, girando. Las
// chispas y el gas que escapa por un agujero duran unos segundos.
void GameLayer::DrawDebris(const FrameContext& c, FramePacket& out) const {
    const Vec3d origin = session_.GetWorld().origin;
    const double now = session_.SimTime();
    const float focal = c.camera.FocalPx();
    std::uint32_t index = 0, sparkIndex = 0;
    for (const GameSession::HullHit& h : session_.HullHits()) {
        if (h.age > 40.0) continue;
        const auto found = craters_.find(h.id);
        if (found == craters_.end() || !found->second.valid) continue;
        const Crater& k = found->second;
        const auto turn = h.orientation.ToMatrix();
        // En el anillo, el crater estaba donde lo tenia el giro en el momento del golpe.
        const Mat4f spun = SpinOf(k.spin, k.phase).ToMatrix();
        const Vec3d normal = Normalize(turn.TransformDirection(ToDouble(spun.TransformDirection(k.normal))));
        // Donde estaba el crater en el momento del golpe, y como se ha movido la nave desde entonces.
        const Vec3d start = h.absolute + turn.TransformDirection(ToDouble(spun.TransformDirection(k.center)) * 0.001) - origin + h.velocity * (now - h.time);
        const float age = static_cast<float>(h.age);
        const float intensity = static_cast<float>(h.intensity);
        const SceneLight light = LightAt(c, start);
        const int chunks = std::min(8 + static_cast<int>(50.0f * std::sqrt(intensity)), 32);
        const float shrink = std::clamp(1.0f - (age - 25.0f) / 15.0f, 0.0f, 1.0f);
        for (int j = 0; j < chunks && shrink > 0.0f && !h.blunt; ++j) {
            const std::uint32_t s = k.seed + static_cast<std::uint32_t>(j) * 104729u;
            const Vec3d spread{Rand(s, 21) - 0.5, Rand(s, 22) - 0.5, Rand(s, 23) - 0.5};
            const Vec3d direction = Normalize(normal * 1.1 + spread * 1.6);
            const double speed = 0.008 + 0.05 * Rand(s, 24);  // km/s
            const Vec3d at = start + direction * (speed * age) - c.cameraPosition;
            // Casi todo son trozos de uno a pocos metros; alguno llega a la decena. La nave mide 1,1 km.
            const float r = Rand(s, 25);
            const float size = (1.0f + 3.0f * r + 6.0f * r * r * r * r) * (0.8f + 1.5f * intensity) * shrink;
            const Vec3f view = c.viewRotation.TransformDirection(Vec3f(at));
            if (!c.frustum.SphereVisible(Vec3f(at), size * kMetre)) continue;
            MeshInstance m;
            m.viewPosition = view;
            m.scale = size * kMetre;
            const Vec3f axis = Normalize(Vec3f{Rand(s, 26) - 0.5f, Rand(s, 27) - 0.5f, Rand(s, 28) - 0.5f} + Vec3f{0, 0, 1e-3f});
            m.rotation = c.camera.Orientation().Conjugate() * Quatf::FromAxisAngle(axis, age * (0.5f + 2.5f * Rand(s, 29)) + Rand(s, 30) * 6.28f);
            ApplyLight(m, light);
            const float glow = std::exp(-age / 2.5f) * (0.5f + Rand(s, 31));
            m.color = {0.32f + 0.6f * glow, 0.30f + 0.2f * glow, 0.32f, 1.0f};
            m.emissive = glow * 1.5f;
            const int kind = j % 4;
            m.mesh = kind == 0 ? assets_.girder : kind == 1 ? assets_.plate : kind == 2 || assets_.debris.empty() ? assets_.shard : assets_.debris[s % assets_.debris.size()];
            m.id = 0x79000000u + (index++ & 0xFFFFFFu);
            out.meshes.push_back(m);
        }

        // Chispas al principio, y en un agujero, el aire que escapa en un chorro blanco.
        const auto glowAt = [&](const Vec3d& where, float km, const Color& tint) {
            const Vec3f view = c.viewRotation.TransformDirection(Vec3f(where - c.cameraPosition));
            if (view.z <= 0.05f) return;
            SpriteInstance sp;
            sp.viewPosition = view;
            sp.pixelRadius = std::max(km / view.z * focal, 1.5f);
            sp.tint = tint;
            sp.id = 0x7A000000u + (sparkIndex++ & 0xFFFFFFu);
            sp.texture = glow_;
            sp.blend = BlendMode::Additive;
            sp.fogReach = 50.0f;
            out.sprites.push_back(sp);
        };
        if (age < 2.5f) {
            for (int j = 0; j < 10; ++j) {
                const std::uint32_t s = k.seed + static_cast<std::uint32_t>(j) * 31337u;
                const Vec3d direction = Normalize(normal + Vec3d{Rand(s, 41) - 0.5, Rand(s, 42) - 0.5, Rand(s, 43) - 0.5} * 1.8);
                const float fade = 1.0f - age / 2.5f;
                glowAt(start + direction * (0.15 * age * (0.5 + Rand(s, 44))), 0.006f, Color{3.0f * fade, 1.6f * fade, 0.5f * fade, 1.0f});
            }
            glowAt(start, k.radius * kMetre * (1.0f + age), Color{2.4f * (1.0f - age / 2.5f), 1.0f * (1.0f - age / 2.5f), 0.3f * (1.0f - age / 2.5f), 1.0f});
        }
        if (k.depth > 0.4f && age < 9.0f && !h.blunt) {
            const float fade = 1.0f - age / 9.0f;
            for (int j = 0; j < 4; ++j) {
                const float t = std::fmod(age * 1.3f + static_cast<float>(j) * 0.25f, 1.0f);
                glowAt(start + normal * (0.01 + static_cast<double>(t * k.radius) * 0.0015), k.radius * kMetre * (0.3f + t * 0.9f), Color{0.55f * fade * (1.0f - t), 0.62f * fade * (1.0f - t), 0.75f * fade * (1.0f - t), 1.0f});
            }
        }
    }
}

// Nave apagada: las luces parpadean y mueren, y va a la deriva girando. Solo queda la baliza.
void GameLayer::DrawAdrift(const FrameContext& c, FramePacket& out) const {
    const float age = static_cast<float>(session_.WreckAge());
    float lights = 0.0f;
    if (age < 0.4f) lights = 1.0f;
    else if (age < 3.2f) lights = (Unit(Hash(static_cast<std::int64_t>(age * 14.0f), 5, 9), 0) > 0.45f ? 1.0f : 0.1f) * (1.0f - (age - 0.4f) / 2.8f);
    shipLights_ = lights;
    const ShipState& ship = session_.Ship();
    DrawModel(c, out, *assets_.ship, ship.position, ship.orientation, -1, 0);
    DrawModules(c, out, ship.position, ship.orientation, LightAt(c, ship.position));
    shipLights_ = 1.0f;
    if (hullDetail_ >= 3) {
        DrawCraterDetail(c, out, ship.position, ship.orientation, LightAt(c, ship.position));
        DrawDebris(c, out);
    }
    // La baliza de socorro, en lo alto del puente: un destello rojo cada segundo y medio.
    if (age > 4.0f && std::fmod(age, 1.5f) < 0.18f) {
        // Sobre el puente: el de la maqueta, o el centro del puente de la nave cargada, un poco por encima.
        const Vec3d beacon = CustomZoneLayout() ? ZoneInfo(static_cast<int>(HullZone::Bridge)).center + Vec3d{0, -60, 0} : Vec3d{0, -110, 360};
        const Vec3f view = c.viewRotation.TransformDirection(Vec3f(ship.position - c.cameraPosition) + Vec3f(ship.orientation.ToMatrix().TransformDirection(beacon * 0.001)));
        if (view.z > 0.05f) {
            SpriteInstance s;
            s.viewPosition = view;
            s.pixelRadius = std::max(0.05f / view.z * c.camera.FocalPx(), 4.0f);
            s.tint = {4.0f, 0.3f, 0.2f, 1.0f};
            s.id = 0x7B000000u;
            s.texture = glow_;
            s.blend = BlendMode::Additive;
            s.fogReach = 1.0e9f;
            out.sprites.push_back(s);
        }
    }
}

// --- Destruccion de naves (detallada y maxima) --------------------------------------------------
// La sesion anota cada nave que muere (Wreck); aqui se reparte en cuerpos y se dibuja. Con el
// nivel simple nada de esto se ejecuta.

namespace {

// Giro que lleva +Z a esa direccion (unitaria).
Quatf ZTo(const Vec3f& v) {
    const Vec3f axis = Cross(Vec3f{0, 0, 1}, v);
    const float s = Length(axis);
    if (s < 1e-5f) return v.z > 0.0f ? Quatf{} : Quatf::FromAxisAngle({1, 0, 0}, 3.14159265f);
    return Quatf::FromAxisAngle(axis * (1.0f / s), std::atan2(s, v.z));
}

float Frac(float v) { return v - std::floor(v); }

}  // namespace

// El fogonazo, los estallidos y la nube de una nave que revienta. Con poca energia (una nave
// apagada que se parte) apenas hay fogonazo: quedan los estallidos sueltos y algo de humo.
void GameLayer::DrawBlast(const FrameContext& c, FramePacket& out, const Vec3d& center, const Wreck& w) const {
    const float age = static_cast<float>(w.age);
    if (age > 12.0f) return;
    const float energy = static_cast<float>(std::clamp(w.energy, 0.0, 1.5));
    const float size = static_cast<float>(w.size / 0.56);  // la nave del jugador mide 0,56 km de radio
    const float power = 0.4f + 0.6f * energy;
    const Vec3f rel(center - c.cameraPosition);
    const Mat4f matrix = Quatf::Cast(w.orientation).ToMatrix();
    const float focal = c.camera.FocalPx();
    std::uint32_t id = 0x5D000000u + (static_cast<std::uint32_t>(w.id) & 0xFFu) * 0x10000u;
    const auto flash = [&](const Vec3f& where, float km, const Color& tint) {
        ++id;
        const Vec3f view = c.viewRotation.TransformDirection(where);
        if (view.z <= 0.05f) return;
        SpriteInstance s;
        s.viewPosition = view;
        s.pixelRadius = km / view.z * focal;
        s.tint = tint;
        s.id = id;
        s.texture = glow_;
        s.blend = BlendMode::Additive;
        s.fogReach = 50.0f;
        out.sprites.push_back(s);
    };
    const Vec3f origin = rel + matrix.TransformDirection(Vec3f(w.origin) * kMetre);
    if (age < 2.8f) {
        const float fade = std::exp(-age * 2.2f) * energy;
        flash(origin, (0.5f + age * 3.0f) * size * power, {9.0f * fade, 7.0f * fade, 4.0f * fade, 1.0f});
    }
    const std::uint32_t bursts = 4u + static_cast<std::uint32_t>(10.0f * energy);
    for (std::uint32_t i = 0; i < bursts; ++i) {
        const std::uint32_t h = Hash(i, w.seed & 0xFFFFu, 41);
        const float life = age - Unit(h, 0) * 3.5f;
        if (life < 0.0f || life > 1.3f) continue;
        const float fade = 1.0f - life / 1.3f;
        const Vec3f local{(Unit(h, 8) - 0.5f) * 0.6f * size, (Unit(h, 16) - 0.5f) * 0.4f * size, (Unit(h, 24) - 0.5f) * 1.2f * size};
        const float bright = 5.0f * fade * fade * power;
        flash(rel + matrix.TransformDirection(local), (0.3f + life * 0.7f) * size * power, {bright, bright * 0.62f, bright * 0.25f, 1.0f});
    }
    const float density = 2.4f * energy * std::max(1.0f - age / 9.0f, 0.0f);
    if (density > 0.02f) {
        const float glow = 0.5f + 3.0f * std::exp(-age * 0.8f);
        NebulaInstance cloud;
        cloud.viewCenter = c.viewRotation.TransformDirection(origin);
        cloud.radius = (0.5f + age * 0.7f) * size * power;
        cloud.inner = {1.0f * glow, 0.5f * glow, 0.14f * glow, 1.0f};
        cloud.outer = {0.25f, 0.10f, 0.05f, 1.0f};
        cloud.density = density;
        cloud.seed = static_cast<float>(w.seed % 64u);
        cloud.distance = Length(origin);
        out.nebulae.push_back(cloud);
    }
}

// Los restos de cada nave muerta, en cuerpos que se separan girando (ShipWreck.h). Los mas grandes
// ensenan por el corte lo que llevaban dentro: pisos y vigas. Con el nivel maximo, ademas, fuego,
// chispas, fugas de plasma y explosiones secundarias.
void GameLayer::DrawWrecks(const FrameContext& c, FramePacket& out) const {
    wreckBodies_ = 0;
    if (destruction_ <= 0) {
        if (!wreckPlans_.empty()) wreckPlans_.clear();
        return;
    }
    const DestructionProfile& profile = Destruction(destruction_);
    const DestructionRules& rules = session_.Rules().destruction;
    const std::vector<Wreck>& wrecks = session_.Wrecks();
    for (auto it = wreckPlans_.begin(); it != wreckPlans_.end();) {
        const bool alive = std::any_of(wrecks.begin(), wrecks.end(), [&](const Wreck& w) { return w.id == it->first; });
        it = alive ? std::next(it) : wreckPlans_.erase(it);
    }
    const Vec3d worldOrigin = session_.GetWorld().origin;
    const int focusVessel = session_.VesselAt(session_.Focus()).id;
    const float focal = c.camera.FocalPx();
    const Quatf toCamera = c.camera.Orientation().Conjugate();
    const std::size_t first = wrecks.size() > static_cast<std::size_t>(profile.wrecks) ? wrecks.size() - static_cast<std::size_t>(profile.wrecks) : 0;
    for (std::size_t n = first; n < wrecks.size(); ++n) {
        const Wreck& w = wrecks[n];
        if (w.age >= static_cast<double>(profile.life)) continue;
        const bool alien = w.model >= 0;
        if (alien && w.model >= kAlienModelCount) continue;
        const ModelAsset* model = alien ? AlienModelAsset(assets_, static_cast<AlienModel>(w.model)).get() : assets_.ship.get();
        if (!model) continue;
        const std::vector<int>& zonesOf = alien ? assets_.alienPartZones[static_cast<std::size_t>(w.model)] : partZones_;
        const bool zoned = zonesOf.size() == model->parts.size();
        // Los restos de la nave que se lleva van donde la sesion la tiene: siguen al planeta que la arrastra.
        const bool own = !alien && w.vessel == focusVessel;
        const Vec3d center = own ? session_.WreckPosition() : w.absolute - worldOrigin;
        const Vec3d rel = center - c.cameraPosition;
        if (Length(rel) > kModelRange) continue;

        auto found = wreckPlans_.find(w.id);
        if (found == wreckPlans_.end() || found->second.level != destruction_) {
            WreckCache cache;
            cache.level = destruction_;
            cache.ringPhase = ringPhase_;
            std::vector<WreckPart> parts(model->parts.size());
            for (std::size_t i = 0; i < parts.size(); ++i) {
                const ModelPart& p = model->parts[i];
                const int spin = !alien && i < partSpin_.size() ? partSpin_[i] : 0;
                parts[i].position = ToDouble(SpinOf(spin, cache.ringPhase).ToMatrix().TransformDirection(p.position));
                parts[i].radius = static_cast<double>(p.radius * p.scale);
                parts[i].zone = zoned ? zonesOf[i] : -1;
                parts[i].gone = HiddenPart(p) || (own && PieceLost(session_.Ship(), static_cast<int>(i)));
            }
            cache.plan = PlanWreck(parts, w, profile.bodies, rules);
            // Los que ensenan el interior: los mas grandes.
            std::vector<int> order(cache.plan.bodies.size());
            for (std::size_t b = 0; b < order.size(); ++b) order[b] = static_cast<int>(b);
            std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return cache.plan.bodies[static_cast<std::size_t>(a)].radius > cache.plan.bodies[static_cast<std::size_t>(b)].radius; });
            for (std::size_t k = 0; k < order.size() && static_cast<int>(k) < profile.opened; ++k)
                if (cache.plan.bodies[static_cast<std::size_t>(order[k])].radius > 20.0) cache.opened.push_back(order[k]);
            found = wreckPlans_.insert_or_assign(w.id, std::move(cache)).first;
        }
        const WreckCache& cache = found->second;
        const WreckPlan& plan = cache.plan;
        if (plan.bodies.empty()) continue;
        wreckBodies_ += plan.bodies.size();

        const SceneLight light = LightAt(c, center);
        const float age = static_cast<float>(w.age);
        const float energy = static_cast<float>(std::clamp(w.energy, 0.0, 1.5));
        // Una nave de una sola pieza no puede partirse: arde entera y se consume antes, entre mas escombros.
        const bool single = plan.bodies.size() == 1;
        const float life = single ? profile.life * 0.5f : profile.life;
        const float fade = std::clamp((life - age) / 2.0f, 0.0f, 1.0f);
        const std::uint32_t tag = (static_cast<std::uint32_t>(w.id) & 0xFFu) * 0x10000u;

        wreckPlaced_.clear();
        for (const WreckBody& body : plan.bodies) {
            const WreckPose pose = PoseOf(w, body, w.age);
            WreckPlaced placed;
            placed.offset = pose.offset;
            placed.turn = pose.rotation.ToMatrix();
            placed.rotation = Quatf::Cast(pose.rotation);
            placed.free = static_cast<float>(pose.free);
            // Al rojo al soltarse, y se enfria; antes, el calor le va llegando con el frente.
            placed.heat = pose.free > 0.0 ? std::exp(-placed.free / 6.0f) * (0.5f + 0.5f * energy) : 0.5f * static_cast<float>(std::clamp(w.age / std::max(body.release, 0.05), 0.0, 1.0));
            if (single) placed.heat = 1.0f;
            wreckPlaced_.push_back(placed);
        }
        const auto worldOf = [&](std::size_t b, const Vec3d& local) { return rel + (wreckPlaced_[b].offset + wreckPlaced_[b].turn.TransformDirection(local)) * 0.001; };

        if (fade > 0.0f) {
            for (std::size_t i = 0; i < model->parts.size(); ++i) {
                const int b = plan.bodyOfPart[i];
                if (b < 0) continue;
                const ModelPart& p = model->parts[i];
                const WreckBody& body = plan.bodies[static_cast<std::size_t>(b)];
                const WreckPlaced& placed = wreckPlaced_[static_cast<std::size_t>(b)];
                const Quatf turn = SpinOf(!alien && i < partSpin_.size() ? partSpin_[i] : 0, cache.ringPhase);
                const Vec3d inModel = ToDouble(turn.ToMatrix().TransformDirection(p.position));
                const Vec3f at(worldOf(static_cast<std::size_t>(b), inModel - body.center));
                // Lo que estaba junto al origen de la explosion queda quemado y al rojo; lo de lejos conserva
                // el aspecto que tenia: la nave se reconoce en sus trozos.
                const float nearCut = std::exp(-static_cast<float>(Length(inModel - w.origin) / (150.0 * std::max(w.size / 0.56, 0.2))));
                if (!c.frustum.SphereVisible(at, p.radius * kMetre * p.scale * 1.2f)) continue;
                MeshInstance m;
                m.viewPosition = c.viewRotation.TransformDirection(at);
                m.scale = p.scale * kMetre * fade;
                m.rotation = toCamera * placed.rotation * turn * p.rotation;
                ApplyLight(m, light);
                m.color = p.color;
                m.id = 0x5A000000u + tag + static_cast<std::uint32_t>(i + 1);
                m.mesh = p.mesh;
                m.texture = p.texture;
                m.soft = p.soft;
                m.doubleSided = true;  // un trozo suelto se ve tambien por dentro
                if (hullDetail_ > 0) {
                    const double whole = zoned && zonesOf[i] >= 0 ? w.zones[static_cast<std::size_t>(zonesOf[i])] : 0.5;
                    m.damage = single ? 1.0f : std::clamp(std::max(static_cast<float>(1.0 - whole), 0.7f * nearCut * (0.5f + 0.5f * energy)), 0.0f, 1.0f);
                    m.damageHeat = single ? 1.0f : placed.heat * (0.1f + 0.9f * nearCut);
                    m.damageDetail = std::min(hullDetail_, 2);
                    m.damageSeed = static_cast<float>((i + 1) * 7u % 64u);
                } else {
                    // Sin el dano del shader: al menos se ennegrece y brilla mientras esta caliente.
                    const float burnt = single ? 1.0f : nearCut, hot = placed.heat * burnt;
                    m.color = {p.color.r * (1.0f - 0.5f * burnt) + 0.6f * hot, p.color.g * (1.0f - 0.55f * burnt) + 0.25f * hot, p.color.b * (1.0f - 0.6f * burnt) + 0.05f * hot, 1.0f};
                    m.emissive = hot * 0.8f;
                }
                out.meshes.push_back(m);
            }
        }

        // El interior, por el lado del corte (el que mira al origen de la explosion): pisos apilados y
        // vigas que los atraviesan, arrancados y al rojo. Solo cuando el cuerpo ya se ha separado.
        std::uint32_t inside = 0;
        for (const int b : cache.opened) {
            const std::size_t bi = static_cast<std::size_t>(b);
            const WreckBody& body = plan.bodies[bi];
            const WreckPlaced& placed = wreckPlaced_[bi];
            inside += 64u;
            if (placed.free <= 0.0f || fade <= 0.0f || assets_.unitBox == kNoMesh) continue;
            const Vec3d toCut = w.origin - body.center;
            const Vec3d cut = Length(toCut) > 1.0 ? Normalize(toCut) : Vec3d{0, 0, -1};
            const Vec3d half{std::max(body.half.x, 6.0), std::max(body.half.y, 6.0), std::max(body.half.z, 6.0)};
            const double support = std::fabs(cut.x) * half.x + std::fabs(cut.y) * half.y + std::fabs(cut.z) * half.z;
            // Todo va pegado a la cara del corte: metido en el casco y asomando solo unos metros.
            const Vec3d flat{cut.x, 0.0, cut.z};
            const Vec3d along = Length(flat) > 0.2 ? Normalize(flat) : Vec3d{0, 0, 1};  // hacia el corte, en horizontal
            const Vec3d side{along.z, 0.0, -along.x};                                    // a lo ancho de la cara
            const double across = std::fabs(side.x) * half.x + std::fabs(side.z) * half.z;
            const float width = static_cast<float>(std::clamp(across * 1.5, 8.0, 320.0));
            const float depth = static_cast<float>(std::clamp(support * 0.5, 6.0, 45.0));
            const Vec3d face = cut * support;
            const float grow = std::min(placed.free / 0.4f, 1.0f) * fade;
            const std::uint32_t seed = w.seed + static_cast<std::uint32_t>(b) * 7919u;
            const auto piece = [&](const Vec3d& local, const Quatf& turn, float lengthM, float sx, float sy, MeshId mesh, const Color& base, float shine, std::uint32_t k) {
                const Vec3f at(worldOf(bi, local));
                if (!c.frustum.SphereVisible(at, lengthM * kMetre)) return;
                MeshInstance m;
                m.viewPosition = c.viewRotation.TransformDirection(at);
                m.scale = lengthM * kMetre * grow;
                m.stretchX = sx;
                m.stretchY = sy;
                m.rotation = toCamera * placed.rotation * turn;
                ApplyLight(m, light);
                const float glow = placed.heat * (0.5f + 0.7f * Rand(seed, 200u + k)) * shine;
                m.color = {base.r + 0.6f * glow, base.g + 0.2f * glow, base.b + 0.03f * glow, 1.0f};
                m.emissive = glow;
                m.id = 0x5B000000u + tag + inside + k;
                m.mesh = mesh;
                out.meshes.push_back(m);
            };
            // Pisos: repisas a lo ancho de la cara, una sobre otra (el eje Y del modelo), cada una recortada
            // y algo torcida, como arrancada. La caja mide 1 a lo largo de +Z: se tumba a lo ancho.
            const Quatf sideways = ZTo(Vec3f(side));
            for (int d = 0; d < profile.decks; ++d) {
                const std::uint32_t k = static_cast<std::uint32_t>(d);
                const double level = profile.decks > 1 ? (static_cast<double>(d) / (profile.decks - 1) - 0.5) * 1.1 * half.y : 0.0;
                const float trim = 0.6f + 0.4f * Rand(seed, 10u + k), reach = depth * (0.6f + 0.4f * Rand(seed, 20u + k));
                const Vec3d spot = face - along * (static_cast<double>(reach) * 0.3) + side * ((Rand(seed, 30u + k) - 0.5) * across * 0.3) + Vec3d{0, level, 0};
                const Quatf bend = Quatf::FromAxisAngle(Normalize(Vec3f{Rand(seed, 50u + k) - 0.5f, 0.1f, Rand(seed, 60u + k) - 0.5f}), (Rand(seed, 70u + k) - 0.5f) * 0.16f);
                const float length = width * trim;
                piece(spot, bend * sideways, length, reach / length, std::max(1.4f, static_cast<float>(half.y) * 0.02f) / length, assets_.unitBox, Color{0.17f, 0.18f, 0.20f, 1.0f}, 0.45f, k);
            }
            // Vigas: unas de pie, de piso a piso, y otras tumbadas que asoman por el corte.
            const Quatf upright = Quatf::FromAxisAngle({1, 0, 0}, 1.5707963f);  // +Z de la viga hacia -Y
            const Quatf across2 = ZTo(Vec3f(along));
            for (int g = 0; g < profile.girders && assets_.girder != kNoMesh; ++g) {
                const std::uint32_t k = 32u + static_cast<std::uint32_t>(g);
                const Vec3d spot = face + side * ((Rand(seed, 80u + k) - 0.5) * static_cast<double>(width) * 0.85);
                const Quatf lean = Quatf::FromAxisAngle(Normalize(Vec3f{Rand(seed, 100u + k) - 0.5f, Rand(seed, 110u + k) - 0.5f, 0.2f}), (Rand(seed, 120u + k) - 0.5f) * 0.35f);
                if (g % 3 == 2) {
                    const float length = depth * (0.9f + 0.7f * Rand(seed, 130u + k));
                    piece(spot + Vec3d{0, (Rand(seed, 140u + k) - 0.5) * half.y, 0} - along * (static_cast<double>(length) * 0.75), lean * across2, length, 0.4f, 0.4f, assets_.girder, Color{0.30f, 0.28f, 0.26f, 1.0f}, 0.9f, k);
                } else {
                    const float length = static_cast<float>(std::clamp(half.y * (1.0 + 0.3 * Rand(seed, 130u + k)), 6.0, 130.0));
                    piece(spot - along * (static_cast<double>(depth) * 0.15 * Rand(seed, 150u + k)) + Vec3d{0, static_cast<double>(length) * 0.5, 0}, lean * upright, length, 0.3f, 0.3f, assets_.girder, Color{0.30f, 0.28f, 0.26f, 1.0f}, 0.9f, k);
                }
            }
        }

        // Escombros sueltos: lo que la explosion arranca y arroja en todas direcciones.
        const int bits = std::min(single ? profile.debris * 2 : profile.debris, 192);
        const float shrink = std::clamp((life - age) / 3.0f, 0.0f, 1.0f);
        const Mat4d whole = w.orientation.ToMatrix();
        const double reach = w.size * 1000.0;  // m
        for (int j = 0; j < bits && shrink > 0.0f; ++j) {
            const std::uint32_t s = w.seed + static_cast<std::uint32_t>(j) * 104729u;
            const Vec3d direction = Normalize(Vec3d{Rand(s, 21) - 0.5, Rand(s, 22) - 0.5, Rand(s, 23) - 0.5} + Vec3d{0, 0, 1e-4});
            const float r = Rand(s, 25);
            const double speed = (25.0 + 240.0 * static_cast<double>(Rand(s, 24))) * (0.3 + 0.7 * static_cast<double>(energy));  // m/s
            const Vec3d start = whole.TransformDirection(w.origin + Vec3d{Rand(s, 32) - 0.5, Rand(s, 33) - 0.5, Rand(s, 34) - 0.5} * (reach * 0.5));
            const Vec3f at(rel + (start + direction * (speed * w.age)) * 0.001);
            const float sizeM = (2.0f + 7.0f * r + 12.0f * r * r * r * r) * static_cast<float>(std::clamp(w.size / 0.56, 0.3, 2.0)) * shrink;
            if (!c.frustum.SphereVisible(at, sizeM * kMetre)) continue;
            MeshInstance m;
            m.viewPosition = c.viewRotation.TransformDirection(at);
            m.scale = sizeM * kMetre;
            const Vec3f axis = Normalize(Vec3f{Rand(s, 26) - 0.5f, Rand(s, 27) - 0.5f, Rand(s, 28) - 0.5f} + Vec3f{0, 0, 1e-3f});
            m.rotation = toCamera * Quatf::FromAxisAngle(axis, age * (0.5f + 2.5f * Rand(s, 29)) + Rand(s, 30) * 6.28f);
            ApplyLight(m, light);
            const float glow = std::exp(-age / 3.0f) * (0.5f + Rand(s, 31));
            m.color = {0.32f + 0.6f * glow, 0.30f + 0.2f * glow, 0.32f, 1.0f};
            m.emissive = glow * 1.5f;
            const int kind = j % 4;
            m.mesh = kind == 0 ? assets_.girder : kind == 1 ? assets_.plate : kind == 2 || assets_.debris.empty() ? assets_.shard : assets_.debris[s % assets_.debris.size()];
            m.id = 0x5B008000u + tag + static_cast<std::uint32_t>(j);
            out.meshes.push_back(m);
        }

        DrawBlast(c, out, center, w);

        // Fuego: solo con el nivel maximo. Cada cuerpo suelto arde por dentro y suelta chispas; algunos
        // estallan un momento despues, y los del nucleo, las gondolas y el anillo pierden plasma.
        if (!profile.fire) continue;
        std::uint32_t sparkId = 0x5D008000u + tag;
        const auto glowAt = [&](const Vec3d& where, float km, const Color& tint) {
            ++sparkId;
            const Vec3f view = c.viewRotation.TransformDirection(Vec3f(where));
            if (view.z <= 0.05f) return;
            SpriteInstance sp;
            sp.viewPosition = view;
            sp.pixelRadius = std::max(km / view.z * focal, 1.5f);
            sp.tint = tint;
            sp.id = sparkId;
            sp.texture = glow_;
            sp.blend = BlendMode::Additive;
            sp.fogReach = 50.0f;
            out.sprites.push_back(sp);
        };
        const std::size_t burning = std::min<std::size_t>(plan.bodies.size(), 24);
        for (std::size_t b = 0; b < burning; ++b) {
            const WreckBody& body = plan.bodies[b];
            const WreckPlaced& placed = wreckPlaced_[b];
            if (placed.free <= 0.0f || fade <= 0.0f) {
                sparkId += 12u;
                continue;
            }
            const std::uint32_t s = w.seed + static_cast<std::uint32_t>(b) * 31337u;
            const Vec3d at = worldOf(b, Vec3d{});
            const float radius = static_cast<float>(body.radius) * kMetre;
            const float embers = std::exp(-placed.free / 9.0f) * fade;
            const float flicker = 0.7f + 0.3f * std::sin(age * (9.0f + 6.0f * Rand(s, 1)) + Rand(s, 2) * 6.28f);
            glowAt(at, radius * (0.28f + 0.12f * flicker), Color{2.0f * embers * flicker, 0.8f * embers * flicker, 0.2f * embers * flicker, 1.0f});
            for (std::uint32_t j = 0; j < 4; ++j) {
                const float phase = age * (0.7f + 0.5f * Rand(s, 10u + j)) + Rand(s, 20u + j);
                const float t = Frac(phase);
                const std::uint32_t round = s + static_cast<std::uint32_t>(std::floor(phase)) * 977u + j;
                const Vec3d direction = Normalize(Vec3d{Rand(round, 3) - 0.5, Rand(round, 4) - 0.5, Rand(round, 5) - 0.5} + Vec3d{0, 0, 1e-4});
                glowAt(at + direction * (static_cast<double>(radius) * 0.4 + 0.09 * static_cast<double>(t)), 0.004f + 0.003f * (1.0f - t), Color{3.0f * embers * (1.0f - t), 1.6f * embers * (1.0f - t), 0.5f * embers * (1.0f - t), 1.0f});
            }
            // Explosion secundaria: lo que quedaba dentro (municion, depositos) revienta al poco de soltarse.
            float burst = -1.0f;
            if (Rand(s, 40) < 0.45f) burst = placed.free - (0.4f + 3.0f * Rand(s, 41));
            if (burst >= 0.0f && burst < 0.9f) {
                const float k = (1.0f - burst / 0.9f) * (1.0f - burst / 0.9f);
                glowAt(at, radius * (1.0f + 2.2f * burst), Color{6.0f * k, 4.0f * k, 1.5f * k, 1.0f});
                if (static_cast<int>(out.pointLights.size()) < kMaxPointLights) {
                    PointLight l;
                    l.viewPosition = c.viewRotation.TransformDirection(Vec3f(at));
                    l.range = radius * 6.0f + 0.1f;
                    l.color = {3.0f * k, 2.0f * k, 0.8f * k, 1.0f};
                    out.pointLights.push_back(l);
                }
            } else {
                ++sparkId;
            }
            // Fuga de plasma: un chorro azulado que sale de los cuerpos con maquinaria de potencia.
            const bool plasma = body.zone == static_cast<int>(HullZone::Core) || body.zone == static_cast<int>(HullZone::PortNacelle) || body.zone == static_cast<int>(HullZone::StarboardNacelle) || body.zone == static_cast<int>(HullZone::WarpRing);
            if (plasma && placed.free < 14.0f) {
                const Vec3d jet = placed.turn.TransformDirection(body.spinAxis);
                const float leak = std::exp(-placed.free / 6.0f) * fade;
                for (std::uint32_t j = 0; j < 5; ++j) {
                    const float t = Frac(age * 1.4f + static_cast<float>(j) * 0.2f);
                    glowAt(at + jet * (static_cast<double>(radius) * (0.3 + 2.2 * static_cast<double>(t))), radius * (0.10f + 0.28f * t), Color{0.7f * leak * (1.0f - t), 1.0f * leak * (1.0f - t), 2.2f * leak * (1.0f - t), 1.0f});
                }
            } else {
                sparkId += 5u;
            }
        }
    }
}

// Las capsulas de escape de una nave apagada: salen del puente una tras otra, a un lado y a otro,
// y se alejan con el motor encendido. Solo se ven; quien sobrevive lo decide la partida.
void GameLayer::DrawEscapePods(const FrameContext& c, FramePacket& out) const {
    const DestructionRules& r = session_.Rules().destruction;
    const double now = session_.WreckAge();
    if (assets_.pod == kNoMesh || now < r.podLaunchSeconds) return;
    const ShipState& ship = session_.Ship();
    const double rate = Length(ship.angularRate);
    const Vec3d axis = rate > 1e-12 ? ship.angularRate * (1.0 / rate) : Vec3d{0, 1, 0};
    const int bridgeZone = static_cast<int>(HullZone::Bridge);
    const Vec3d bridge = CustomZoneLayout() ? CustomZoneLayout()->centers[static_cast<std::size_t>(bridgeZone)] : ZoneInfo(bridgeZone).center;
    const SceneLight light = LightAt(c, ship.position);
    const float focal = c.camera.FocalPx();
    for (int i = 0; i < r.pods; ++i) {
        const double t = now - r.podLaunchSeconds - static_cast<double>(i) * r.podInterval;
        if (t < 0.0 || t > 25.0) continue;
        // La nave tal como estaba cuando salio esta capsula: desde entonces ha seguido girando.
        const Quatd then = (Quatd::FromAxisAngle(axis, -rate * t) * ship.orientation).Normalized();
        const auto turn = then.ToMatrix();
        const double side = i % 2 == 0 ? 1.0 : -1.0;
        const double row = static_cast<double>(i / 2);
        const Vec3d start = bridge + Vec3d{side * 35.0, -12.0, -40.0 * row};
        const Vec3d heading = Normalize(turn.TransformDirection(Vec3d{side, -0.45, 0.25 - 0.2 * row}));
        const double run = r.podSpeed * t + 0.5 * r.podThrust * t * t;  // m
        const Vec3d at = ship.position + turn.TransformDirection(start * 0.001) + heading * (run * 0.001);
        const Vec3f view = c.viewRotation.TransformDirection(Vec3f(at - c.cameraPosition));
        MeshInstance m;
        m.viewPosition = view;
        m.scale = 7.0f * kMetre;  // 14 m de largo y 7 de diametro
        m.rotation = c.camera.Orientation().Conjugate() * Quatf::Cast(CameraLooking(heading));
        ApplyLight(m, light);
        m.color = {0.82f, 0.80f, 0.74f, 1.0f};
        m.emissive = 0.06f;
        m.id = 0x5B00F000u + static_cast<std::uint32_t>(i);
        m.mesh = assets_.pod;
        out.meshes.push_back(m);
        // El motor: un punto azulado y su estela.
        const float burn = static_cast<float>(std::min(t / 0.5, 1.0));
        const Vec3f tail = c.viewRotation.TransformDirection(Vec3f(at - heading * 0.009 - c.cameraPosition));
        if (tail.z > 0.05f) {
            SpriteInstance s;
            s.viewPosition = tail;
            s.pixelRadius = std::max(0.014f / tail.z * focal, 2.5f);
            s.tint = {1.4f * burn, 2.0f * burn, 3.0f * burn, 1.0f};
            s.id = 0x5D00F000u + static_cast<std::uint32_t>(i);
            s.texture = glow_;
            s.blend = BlendMode::Additive;
            s.fogReach = 1.0e9f;
            out.sprites.push_back(s);
            const double trail = std::min(run, 60.0 + (r.podSpeed + r.podThrust * t) * 0.5) * 0.001;
            const Vec3f end = c.viewRotation.TransformDirection(Vec3f(at - heading * trail - c.cameraPosition));
            if (end.z > 0.05f) out.lines.push_back({tail, end, Color{0.5f * burn, 0.75f * burn, 1.2f * burn, 0.6f}});
        }
    }
}

// --- Modulos y mejoras visibles -----------------------------------------------------------------

namespace {

// Giro que lleva +Y a up y deja +Z lo mas cerca posible de forward.
Quatf UpAndForward(const Vec3f& up, const Vec3f& forward) {
    const Vec3f y{0, 1, 0};
    const Vec3f u = Normalize(up);
    const Vec3f axis = Cross(y, u);
    const float s = Length(axis), cosine = std::clamp(Dot(y, u), -1.0f, 1.0f);
    const Quatf lift = s > 1e-6f ? Quatf::FromAxisAngle(axis * (1.0f / s), std::atan2(s, cosine)) : (cosine > 0.0f ? Quatf{} : Quatf::FromAxisAngle({1, 0, 0}, 3.14159265f));
    const Vec3f f0 = lift.ToMatrix().TransformDirection(Vec3f{0, 0, 1});
    Vec3f f = forward - u * Dot(forward, u);
    if (Length(f) < 1e-4f) return lift;
    f = Normalize(f);
    const float roll = std::atan2(Dot(Cross(f0, f), u), Dot(f0, f));
    return Quatf::FromAxisAngle(u, roll) * lift;
}

}  // namespace

// --- Luz relativista, estela, propulsores de maniobra y ducto de atraque -------------------------

// Cerca de la luz y mas alla, la luz de las estrellas se amontona delante (aberracion) y se vuelve
// azul (Doppler): la nave queda iluminada desde hacia donde avanza, y por detras solo llega un rojo
// tenue. Por debajo de 0,2 c no cambia nada; a partir de c, del todo.
SceneLight GameLayer::ShipLight(const FrameContext& c, SceneLight light) const {
    const ShipState& ship = session_.Ship();
    const double beta = ship.speed / kLightSpeed;
    const float t = static_cast<float>(std::clamp((beta - 0.2) / 0.8, 0.0, 1.0));
    if (t <= 0.0f) return light;
    const float w = t * t * (3.0f - 2.0f * t);
    const Vec3f ahead = Normalize(c.viewRotation.TransformDirection(Vec3f(ship.moveDirection)));
    light.direction = Normalize(light.direction * (1.0f - w) + ahead * w + Vec3f{0, 0, 1e-6f});
    const float bright = 1.0f + 2.5f * w;
    const auto mix = [&](float a, float b) { return a * (1.0f - w) + b * w; };
    light.color = {mix(light.color.r, 0.75f * bright), mix(light.color.g, 0.9f * bright), mix(light.color.b, 1.35f * bright), 1.0f};
    light.direction2 = ahead * -1.0f;
    light.color2 = {mix(light.color2.r, 0.35f), mix(light.color2.g, 0.06f), mix(light.color2.b, 0.04f), 1.0f};
    light.ambient *= 1.0f - 0.7f * w;
    return light;
}

// Estela del motor de impulso: sale de cada escape hacia atras y cambia con el motor montado. El
// ionico de serie deja un chorro azul tenue y largo; el de alto flujo, mas denso y cian; el de plasma,
// pulsos violetas que se alejan; el de fusion, un nucleo blanco con discos de choque y un penacho largo.
void GameLayer::DrawExhaust(const FrameContext& c, FramePacket& out) const {
    const ShipState& ship = session_.Ship();
    const double push = ship.warpSpeed <= session_.Rules().drive.impulseSpeed ? std::max(ship.throttle, 0.0) : 0.0;
    if (push <= 0.01 || !assets_.ship || partZones_.size() != assets_.ship->parts.size()) return;
    const int tier = std::clamp(ship.loadout.engine, 1, kImpulseEngineCount);
    const ImpulseEngineSpec& engine = ImpulseEngine(tier);
    const float focal = c.camera.FocalPx();
    const Mat4f matrix = Quatf::Cast(ship.orientation).ToMatrix();
    const Vec3f back = Normalize(matrix.TransformDirection(Vec3f{0, 0, -1}));
    const Vec3f rel(ship.position - c.cameraPosition);
    const float lengths[] = {260.0f, 380.0f, 520.0f, 760.0f};
    const float density[] = {0.35f, 0.65f, 0.8f, 1.0f};
    // La estela crece con el empuje y con la velocidad que ya lleva; sin gas el chorro es mas corto y tenue.
    const bool hasGas = session_.Ship().cargo.Get(Resource::Gas) > 0.0;
    const float gasShrink = hasGas ? 1.0f : 0.5f;
    const float speedShare = static_cast<float>(std::clamp(ship.speed / (session_.Rules().drive.impulseSpeed * engine.speed), 0.0, 1.0));
    const float length = lengths[tier - 1] * static_cast<float>(0.4 + 0.6 * push) * (0.8f + 0.4f * speedShare) * gasShrink;
    const float time = static_cast<float>(c.time);
    std::uint32_t id = 0;
    const auto glow = [&](const Vec3f& at, float metres, const Color& tint) {
        const Vec3f view = c.viewRotation.TransformDirection(at);
        if (view.z <= 0.05f) return;
        SpriteInstance s;
        s.viewPosition = view;
        s.pixelRadius = std::max(metres * kMetre / view.z * focal, 1.0f);
        s.tint = tint;
        s.id = 0x7D000000u + id++;
        s.texture = glow_;
        s.blend = BlendMode::Additive;
        s.fogReach = 50.0f;
        out.sprites.push_back(s);
    };
    for (std::size_t i = 0; i < assets_.ship->parts.size(); ++i) {
        const ModelPart& p = assets_.ship->parts[i];
        if (p.name.find("escape") == std::string::npos) continue;
        if (ZoneLost(ship.zones, partZones_[i]) || PieceLost(ship, static_cast<int>(i))) continue;
        const float radius = p.radius * p.scale * 0.7f;
        const Vec3f nozzle = rel + matrix.TransformDirection(p.position * kMetre) + back * (radius * kMetre * 0.4f);
        const float strength = static_cast<float>(push) * density[tier - 1] * gasShrink * std::clamp(static_cast<float>(Zone(ship.zones, static_cast<HullZone>(partZones_[i]))) * 1.4f, 0.2f, 1.0f);
        constexpr int kSteps = 16;
        for (int k = 0; k < kSteps; ++k) {
            const float u = (static_cast<float>(k) + 0.5f) / kSteps;
            const float along = u * length;
            float bright = std::exp(-u * 3.0f) * strength;
            if (tier == 3) bright *= 0.45f + 0.55f * std::max(std::sin(along * 0.05f - time * 18.0f), 0.0f);  // pulsos que se alejan
            const float spread = radius * (0.7f + (tier == 1 ? 0.6f : 1.4f) * u);
            const Color tint{engine.glow[0] * bright * 1.6f, engine.glow[1] * bright * 1.6f, engine.glow[2] * bright * 1.6f, 1.0f};
            glow(nozzle + back * (along * kMetre), spread * 1.3f, tint);
        }
        // Fusion: nucleo blanco y discos de choque cada vez mas tenues.
        if (tier >= 3) {
            glow(nozzle, radius * 1.1f, Color{2.5f * strength, 2.4f * strength, 2.2f * strength, 1.0f});
            for (int d = 1; d <= (tier == 4 ? 5 : 3); ++d) {
                const float fade = strength * std::exp(-static_cast<float>(d) * 0.45f);
                glow(nozzle + back * (static_cast<float>(d) * radius * 2.2f * kMetre), radius * 0.55f, Color{2.2f * fade, 2.0f * fade, 1.7f * fade, 1.0f});
            }
        }
    }
}

// Propulsores de maniobra: toberas de iones enrasadas a babor, estribor, arriba y abajo, en la proa
// y en la popa. Al girar se encienden las que dan par hacia donde gira, con un soplo azul corto. Sin
// gas (la nave gira con el giroscopio) no se ve nada.
void GameLayer::DrawThrusters(const FrameContext& c, FramePacket& out, const SceneLight&) const {
    const ShipState& ship = session_.Ship();
    const Quatf toWorld = Quatf::Cast(ship.orientation);
    const Mat4f matrix = toWorld.ToMatrix();
    const Vec3f rel(ship.position - c.cameraPosition);
    const Vec3f alpha = toWorld.Conjugate().ToMatrix().TransformDirection(Vec3f(ship.angularPush));
    const float push = std::clamp(Length(alpha) / 0.05f, 0.0f, 1.0f);
    const ZoneLayout* layout = CustomZoneLayout();
    const float reach = layout ? static_cast<float>(layout->extent.z) : 540.0f;
    const float focal = c.camera.FocalPx();
    const float time = static_cast<float>(c.time);
    const Vec3f sides[4] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
    std::uint32_t id = 0;
    for (int end = 0; end < 2; ++end) {
        const Vec3f target{0, 0, (end == 0 ? 0.62f : -0.62f) * reach};
        for (int k = 0; k < 4; ++k) {
            Vec3f at, normal;
            if (!UpgradeMount(600 + end * 4 + k, -1, target, sides[k], at, normal)) continue;
            // Empuja hacia dentro (contra su normal): da par r x (-n).
            const Vec3f torque = Cross(at, normal * -1.0f);
            const float fire = Length(torque) > 1e-3f && push > 0.0f ? std::clamp(Dot(Normalize(torque), Normalize(alpha + Vec3f{0, 0, 1e-9f})), 0.0f, 1.0f) * push : 0.0f;
            // Las toberas van enrasadas en el casco: no se dibuja pieza, solo el soplo al encenderse.
            const Vec3f where = rel + matrix.TransformDirection(at * kMetre);
            ++id;
            if (fire < 0.05f) continue;
            const Vec3f outward = Normalize(matrix.TransformDirection(normal));
            // Rendija: punto brillante en la boca y un chorro fino de iones que se abre y se apaga.
            {
                const Vec3f mouth = c.viewRotation.TransformDirection(where);
                if (mouth.z > 0.05f) {
                    SpriteInstance s;
                    s.viewPosition = mouth;
                    s.pixelRadius = std::max(9.0f * kMetre / mouth.z * focal, 1.5f);
                    s.tint = {1.6f * fire, 1.9f * fire, 2.6f * fire, 1.0f};
                    s.id = 0x7E800000u + id * 8u + 7u;
                    s.texture = glow_;
                    s.blend = BlendMode::Additive;
                    s.fogReach = 50.0f;
                    out.sprites.push_back(s);
                }
            }
            for (int j = 0; j < 6; ++j) {
                const float flicker = 0.75f + 0.25f * std::sin(time * 40.0f + static_cast<float>(j * 3 + k));
                const float d = (14.0f + 30.0f * static_cast<float>(j)) * (0.5f + fire);
                const Vec3f view = c.viewRotation.TransformDirection(where + outward * (d * kMetre));
                if (view.z <= 0.05f) continue;
                const float b = fire * flicker * std::exp(-static_cast<float>(j) * 0.6f);
                SpriteInstance s;
                s.viewPosition = view;
                s.pixelRadius = std::max((10.0f + 8.0f * static_cast<float>(j)) * kMetre / view.z * focal, 1.5f);
                s.tint = {1.0f * b, 1.25f * b, 2.4f * b, 1.0f};
                s.id = 0x7E800000u + id * 8u + static_cast<std::uint32_t>(j);
                s.texture = glow_;
                s.blend = BlendMode::Additive;
                s.fogReach = 50.0f;
                out.sprites.push_back(s);
            }
        }
    }
}

// Ducto de atraque origami: anillos octogonales que se despliegan desde la compuerta de la nave hasta
// la escotilla. Cada anillo va girado respecto al anterior y los paneles que los unen se pliegan en
// zigzag, como un tubo de Kresling: plegado ocupa casi nada y al estirarse se abre en facetas.
void GameLayer::DrawDockTube(const FrameContext& c, FramePacket& out) const {
    const GameSession::DockTube tube = session_.Tube();
    if (!tube.active || tube.extension <= 0.0 || assets_.unitBox == kNoMesh) return;
    const Vec3d axis = tube.stationEnd - tube.shipEnd;
    const double length = Length(axis);
    if (length < 1e-6) return;
    const Vec3d dir = axis * (1.0 / length);
    Vec3d u = Cross(dir, Vec3d{0, 1, 0});
    if (Length(u) < 1e-6) u = Cross(dir, Vec3d{1, 0, 0});
    u = Normalize(u);
    const Vec3d v = Cross(dir, u);
    const double ext = tube.extension * tube.extension * (3.0 - 2.0 * tube.extension);
    const SceneLight light = LightAt(c, tube.shipEnd);
    const Quatf toView = c.camera.Orientation().Conjugate();
    constexpr int kRings = 12, kSides = 8;
    constexpr double kRadius = 0.022;  // km
    std::uint32_t id = 0;
    const auto bar = [&](const Vec3d& a, const Vec3d& b, double width, double thick, const Color& color, float emissive) {
        const Vec3d mid = (a + b) * 0.5;
        const double len = Length(b - a);
        if (len < 1e-7) return;
        const Vec3f rel(mid - c.cameraPosition);
        if (!c.frustum.SphereVisible(rel, static_cast<float>(len))) return;
        MeshInstance m;
        m.viewPosition = c.viewRotation.TransformDirection(rel);
        m.scale = static_cast<float>(len);
        m.stretchX = static_cast<float>(width / len);
        m.stretchY = static_cast<float>(thick / len);
        // Caja de lado 1 a lo largo de su Z, con su X hacia fuera del tubo para que las facetas se vean.
        const Vec3f along = Normalize(Vec3f(b - a));
        const Vec3f outward = Normalize(Vec3f(mid - (tube.shipEnd + dir * Dot(mid - tube.shipEnd, dir))) + Vec3f{0, 0, 1e-6f});
        const float roll = std::atan2(Dot(Cross(AlongZ(along, 0.0f).ToMatrix().TransformDirection(Vec3f{0, 1, 0}), outward), along), Dot(AlongZ(along, 0.0f).ToMatrix().TransformDirection(Vec3f{0, 1, 0}), outward));
        m.rotation = toView * AlongZ(along, roll);
        ApplyLight(m, light);
        m.color = color;
        m.emissive = emissive;
        m.mesh = assets_.unitBox;
        m.id = 0x7F000000u + id++;
        out.meshes.push_back(m);
    };
    const auto vertex = [&](int ring, int side) {
        // Desplegado de la nave a la estacion: solo la parte ya abierta.
        const double along = length * ext * static_cast<double>(ring) / kRings;
        const double twist = static_cast<double>(ring) * (3.14159265 / kSides) * (1.0 - 0.5 * ext);
        const double r = kRadius * (ring % 2 == 0 ? 1.0 : 0.84 + 0.1 * (1.0 - ext));
        const double a = static_cast<double>(side) * 2.0 * 3.14159265 / kSides + twist;
        return tube.shipEnd + dir * along + (u * std::cos(a) + v * std::sin(a)) * r;
    };
    const Color frame{0.35f, 0.37f, 0.42f, 1.0f}, panel{0.82f, 0.84f, 0.88f, 1.0f};
    for (int ring = 0; ring <= kRings; ++ring) {
        for (int side = 0; side < kSides; ++side) {
            const Vec3d a = vertex(ring, side), b = vertex(ring, (side + 1) % kSides);
            bar(a, b, 0.0025, 0.0025, frame, ring % 3 == 0 ? 0.9f : 0.15f);  // un anillo de luces cada tres
            if (ring == kRings) continue;
            // Las facetas: dos triangulos por lado, en zigzag entre este anillo y el siguiente.
            const Vec3d c0 = vertex(ring + 1, side), c1 = vertex(ring + 1, (side + 1) % kSides);
            bar(a, c1, Length(b - a) * 0.6, 0.0008, panel, 0.0f);
            bar(b, c1, 0.0012, 0.0012, frame, 0.0f);
            (void)c0;
        }
    }
    // Collar en la escotilla cuando llega.
    if (tube.extension >= 0.999) {
        for (int side = 0; side < kSides; ++side) {
            const double a0 = side * 2.0 * 3.14159265 / kSides, a1 = (side + 1) * 2.0 * 3.14159265 / kSides;
            const Vec3d p0 = tube.stationEnd + (u * std::cos(a0) + v * std::sin(a0)) * kRadius * 1.25;
            const Vec3d p1 = tube.stationEnd + (u * std::cos(a1) + v * std::sin(a1)) * kRadius * 1.25;
            bar(p0, p1, 0.005, 0.004, Color{0.3f, 0.9f, 0.5f, 1.0f}, 1.5f);
        }
    }
}

// Donde va cada mejora visible: un rayo desde fuera la posa sobre la superficie de verdad de la
// zona, sea la maqueta o un .glb. Se calcula una vez por sitio.
bool GameLayer::UpgradeMount(int key, int zone, const Vec3f& target, const Vec3f& from, Vec3f& at, Vec3f& normal) const {
    const auto found = upgradeMounts_.find(key);
    if (found != upgradeMounts_.end()) {
        at = found->second.first;
        normal = found->second.second;
        return true;
    }
    int hitZone = -1;
    const Vec3f origin = target + from * 4000.0f;
    if (!RayShip(origin, from * -1.0f, zone, at, normal, hitZone)) return false;
    upgradeMounts_[key] = {at, normal};
    return true;
}

// Los modulos exteriores montados, en sus ranuras, y las mejoras que se ven: antenas del escaner en
// la espina, cupulas del computador en el puente, propulsores de maniobra y escudo termico en la proa.
void GameLayer::DrawModules(const FrameContext& c, FramePacket& out, const Vec3d& position, const Quatd& rotation, const SceneLight& light) const {
    const ShipState& ship = session_.Ship();
    const Vec3d rel = position - c.cameraPosition;
    if (Length(rel) > kModelRange) return;
    const Quatf toWorld = Quatf::Cast(rotation);
    const Mat4f matrix = toWorld.ToMatrix();
    const Quatf toView = c.camera.Orientation().Conjugate() * toWorld;
    const Color metal{0.62f, 0.64f, 0.68f, 1.0f}, dark{0.30f, 0.31f, 0.34f, 1.0f};
    std::uint32_t index = 0;
    const auto place = [&](MeshId mesh, const Vec3f& at, const Vec3f& up, float scale, const Color& color, float emissive) {
        if (mesh == kNoMesh) return;
        const Vec3f where = Vec3f(rel) + matrix.TransformDirection(at * kMetre);
        if (!c.frustum.SphereVisible(where, 90.0f * scale * kMetre)) return;
        MeshInstance m;
        m.viewPosition = c.viewRotation.TransformDirection(where);
        m.scale = scale * kMetre;
        m.rotation = toView * UpAndForward(up, Vec3f{0, 0, 1});
        ApplyLight(m, light);
        m.color = color;
        m.emissive = emissive * shipLights_;
        m.mesh = mesh;
        m.id = 0x7C000000u + index++;
        m.foreground = true;
        out.meshes.push_back(m);
    };

    const ShipDesign& design = DesignOf(session_.Ship());
    for (std::size_t i = 0; i < design.slots.size() && i < ship.loadout.modules.size(); ++i) {
        const ShipModuleKind kind = ship.loadout.modules[i];
        const ModuleSlot& s = design.slots[i];
        if (kind == ShipModuleKind::None || s.kind != SlotKind::External || !SlotWorking(ship, static_cast<int>(i))) continue;
        // La bahia y las torretas del glTF, a escala real: su -Y sale del casco, asi que se les da media
        // vuelta sobre Z. Los canones miran hacia la proa.
        const ModelAsset* gltf = kind == ShipModuleKind::DroneBay ? assets_.droneBay.get() : TurretModelFor(assets_, kind, session_.ShipSpec().classId).get();
        if (gltf) {
            const Quatd mount = rotation * Quatd::Cast(UpAndForward(Vec3f(s.normal), Vec3f{0, 0, 1}) * Quatf::FromAxisAngle({0, 0, 1}, 3.14159265f));
            DrawModel(c, out, *gltf, position + rotation.ToMatrix().TransformDirection(s.position * 0.001), mount, -1, kBayIds + static_cast<std::uint32_t>(i));
            continue;
        }
        place(assets_.moduleMeshes[static_cast<std::size_t>(kind)], Vec3f(s.position), Vec3f(s.normal), kind == ShipModuleKind::DroneBay ? 1.0f : 1.6f, kind == ShipModuleKind::ArmorPlate ? dark : metal, 0.0f);
    }

    const ZoneLayout* layout = CustomZoneLayout();
    const auto center = [&](HullZone z) { return layout ? Vec3f(layout->centers[static_cast<std::size_t>(z)]) : Vec3f(ZoneInfo(static_cast<int>(z)).center); };
    const auto reach = [&](HullZone z, float fallback) { return layout && layout->bounds[static_cast<std::size_t>(z)].radius > 0.0 ? static_cast<float>(layout->bounds[static_cast<std::size_t>(z)].radius) : fallback; };
    Vec3f at, normal;
    // Escaner: una antena por nivel, a lo largo de la espina, por encima (arriba es -Y).
    if (!ZoneLost(ship.zones, static_cast<int>(HullZone::Spine))) {
        const Vec3f spine = center(HullZone::Spine);
        const float r = reach(HullZone::Spine, 450.0f);
        const float along[] = {-0.25f, 0.25f, -0.5f, 0.5f};
        for (int k = 0; k < std::min(ship.scannerTier - 1, 4); ++k)
            if (UpgradeMount(100 + k, static_cast<int>(HullZone::Spine), spine + Vec3f{0, 0, along[k] * r}, Vec3f{0, -1, 0}, at, normal)) place(assets_.moduleMeshes[static_cast<std::size_t>(ShipModuleKind::SensorArray)], at, normal, 0.8f, metal, 0.0f);
    }
    // Computador: cupulas sobre el puente.
    if (Zone(ship.zones, HullZone::Bridge) > 0.0) {
        const Vec3f bridge = center(HullZone::Bridge);
        const float r = reach(HullZone::Bridge, 90.0f);
        const float side[] = {0.0f, -0.35f, 0.35f};
        for (int k = 0; k < std::min(ship.computerTier - 1, 3); ++k)
            if (UpgradeMount(200 + k, static_cast<int>(HullZone::Bridge), bridge + Vec3f{side[k] * r, 0, -0.2f * r}, Vec3f{0, -1, 0}, at, normal)) place(assets_.dome, at, normal, 1.0f, Color{0.75f, 0.82f, 0.9f, 1.0f}, 0.25f);
    }
    // Maniobra: cuatro propulsores por nivel, a los lados de la proa y del nucleo.
    for (int k = 0; k < std::min(ship.handlingTier, 3); ++k) {
        for (int j = 0; j < 4; ++j) {
            const HullZone zone = j < 2 ? HullZone::Bow : HullZone::Core;
            if (ZoneLost(ship.zones, static_cast<int>(zone))) continue;
            const float side = j % 2 == 0 ? -1.0f : 1.0f;
            const Vec3f target = center(zone) + Vec3f{0, (static_cast<float>(k) - 1.0f) * 0.3f * reach(zone, 60.0f), 0};
            if (UpgradeMount(300 + k * 4 + j, static_cast<int>(zone), target, Vec3f{side, 0, 0}, at, normal)) place(assets_.thrusterPod, at, normal, 1.2f, dark, 0.0f);
        }
    }
    // Blindaje termico: un escudo abombado mas por nivel, en la punta de la proa.
    if (!ZoneLost(ship.zones, static_cast<int>(HullZone::Bow)) && ship.heatShieldTier > 1 && UpgradeMount(400, static_cast<int>(HullZone::Bow), center(HullZone::Bow), Vec3f{0, 0, 1}, at, normal)) {
        const float r = reach(HullZone::Bow, 70.0f);
        for (int k = 0; k < std::min(ship.heatShieldTier - 1, 3); ++k)
            place(assets_.heatCap, at + normal * (2.0f + 4.0f * static_cast<float>(k)), normal, r * (0.45f - 0.08f * static_cast<float>(k)), Color{0.45f, 0.30f, 0.22f, 1.0f}, 0.0f);
    }
}

void GameLayer::DrawOrigami(const FrameContext& c, FramePacket& out, const Station* s) const {
    const ShipState& ship = session_.Ship();
    if (!assets_.origami) {  // sin el glTF, una ya soltada se ve como la maqueta de la central
        if (s) DrawModel(c, out, *assets_.powerStation, session_.StationPosition(*s), session_.StationRotation(*s), 0, static_cast<std::uint32_t>(s->id) + 16u);
        return;
    }
    if (!s) {  // plegada alrededor de las bodegas: la pose de reposo del modelo
        const Vec3d at = ship.position + ship.orientation.ToMatrix().TransformDirection(Vec3d{0, 0, -kOrigamiAft});
        DrawModel(c, out, *assets_.origami, at, ship.orientation * kOrigamiMount, -1, kCarriedOrigami, 1.0, nullptr, nullptr, PartFilter::NoScaffold);
        return;
    }
    // Se abre (los 9 primeros segundos de la animacion), se aparta sin moverse por dentro, y luego
    // saca los brazos (el resto de la animacion).
    const double age = s->deployAge;
    double t = age;
    if (age > GameSession::kShipyardOpenSeconds) t = GameSession::kShipyardOpenSeconds + std::max(age - GameSession::kShipyardOpenSeconds - GameSession::kShipyardSlideSeconds, 0.0);
    const std::vector<PartMotion>* motion = nullptr;
    if (assets_.origamiDeploy && assets_.origamiTrack.size() == assets_.origami->parts.size()) {
        assets_.origamiDeploy->Pose(std::min(t, assets_.origamiDeploy->duration), origamiPose_);
        origamiMotion_.assign(assets_.origami->parts.size(), PartMotion{});
        for (std::size_t i = 0; i < origamiMotion_.size(); ++i) {
            const int track = assets_.origamiTrack[i];
            if (track >= 0 && static_cast<std::size_t>(track) < origamiPose_.size()) origamiMotion_[i] = origamiPose_[static_cast<std::size_t>(track)];
        }
        motion = &origamiMotion_;
    }
    DrawModel(c, out, *assets_.origami, session_.StationPosition(*s), session_.StationRotation(*s), -1, static_cast<std::uint32_t>(s->id) + 16u, 1.0, nullptr, motion, PartFilter::NoScaffold);
}

namespace {
// El andamio (construir_estacion.py): anillos a 228 m del eje, a la altura de los nudos de arriba
// (y = -54 en el motor) y 18 m por debajo de los de abajo (y = 72).
constexpr float kScaffoldRadius = 228.0f, kScaffoldMidY = 9.0f;
constexpr double kScaffoldFold = 1.0;     // s: los puntales se pliegan antes de que se muevan los nudos
constexpr double kScaffoldThrust = 8.0;   // m/s2 con que sale despedido cada sector
constexpr double kScaffoldGone = 25.0;    // s despues de soltarse: ya a 2,5 km, no se dibuja mas
double Smooth01(double t) {
    t = std::clamp(t, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}
}  // namespace

bool GameLayer::ScaffoldMotion(const ModelAsset& origami, double age, std::vector<PartMotion>& out) {
    out.assign(origami.parts.size(), PartMotion{});
    const double loose = age - GameSession::kShipyardOpenSeconds - GameSession::kShipyardSlideSeconds;
    if (loose > kScaffoldGone) return false;
    const float fold = static_cast<float>(Smooth01(age / kScaffoldFold));
    for (std::size_t i = 0; i < origami.parts.size(); ++i) {
        const ModelPart& p = origami.parts[i];
        if (p.name.rfind("andamio_", 0) != 0) continue;
        const int sector = std::atoi(p.name.c_str() + 8) - 1;  // andamio_NN...: del vertice NN-1 al NN
        if (sector < 0) continue;
        Quatf rotation;
        Vec3f offset;
        // Un puntal se pliega 90 grados sobre su bisagra, el vertice del anillo, hacia el siguiente.
        if (p.name.find("_puntal") != std::string::npos) {
            const float a = 6.2831853f * static_cast<float>(sector) / 16.0f;
            const Vec3f hinge{kScaffoldRadius * std::cos(a), p.position.y, kScaffoldRadius * std::sin(a)};
            rotation = Quatf::FromAxisAngle({0, 1, 0}, -1.5707963f * fold);  // gira hacia angulos mayores
            offset = hinge - rotation.ToMatrix().TransformDirection(hinge);
        }
        // Suelta, cada sector sale hacia fuera dando vueltas despacio.
        if (loose > 0.0) {
            const float a = 6.2831853f * (static_cast<float>(sector) + 0.5f) / 16.0f;
            const Vec3f out_{std::cos(a), 0.0f, std::sin(a)};
            const Vec3f center = out_ * kScaffoldRadius + Vec3f{0, kScaffoldMidY, 0};
            const float spin = static_cast<float>(loose * 0.12) * (sector % 2 == 0 ? 1.0f : -1.0f);
            const Quatf tumble = Quatf::FromAxisAngle({-out_.z, 0.0f, out_.x}, spin);
            const float push = static_cast<float>(0.5 * kScaffoldThrust * loose * loose);
            offset = tumble.ToMatrix().TransformDirection(offset - center) + center + out_ * push;
            rotation = tumble * rotation;
        }
        out[i] = {offset, rotation};
    }
    return true;
}

void GameLayer::DrawScaffold(const FrameContext& c, FramePacket& out, const Station* s) const {
    if (!assets_.origami) return;
    const ShipState& ship = session_.Ship();
    if (!s) {
        const Vec3d at = ship.position + ship.orientation.ToMatrix().TransformDirection(Vec3d{0, 0, -kOrigamiAft});
        DrawModel(c, out, *assets_.origami, at, ship.orientation * kOrigamiMount, -1, kScaffoldId, 1.0, nullptr, nullptr, PartFilter::OnlyScaffold);
        return;
    }
    // Se queda donde se solto la estacion, con la orientacion que tenia: la de la estacion.
    if (!ScaffoldMotion(*assets_.origami, s->deployAge, scaffoldMotion_)) return;
    DrawModel(c, out, *assets_.origami, session_.ShipyardLaunchPosition(*s), session_.StationRotation(*s), -1, static_cast<std::uint32_t>(s->id) + 2048u, 1.0, nullptr, &scaffoldMotion_, PartFilter::OnlyScaffold);
}

void GameLayer::DrawDrones(const FrameContext& c, FramePacket& out, const SceneLight& light) const {
    (void)light;
    const ShipState& ship = session_.Ship();
    const ShipDesign& design = DesignOf(session_.Ship());
    if (!assets_.drone) return;
    const auto glowAt = [&](const Vec3d& at, float metres, float minPixels, const Color& tint, std::uint32_t id) {
        const Vec3f view = c.viewRotation.TransformDirection(Vec3f(at - c.cameraPosition));
        if (view.z <= 0.05f) return;
        SpriteInstance glow;
        glow.viewPosition = view;
        glow.pixelRadius = std::max(metres * kMetre / view.z * c.camera.FocalPx(), minPixels);
        glow.tint = tint;
        glow.id = id;
        glow.texture = glow_;
        glow.blend = BlendMode::Additive;
        out.sprites.push_back(glow);
    };
    std::uint32_t index = 0;
    for (const MiningDrone& d : session_.Drones()) {
        ++index;
        if (d.slot < 0 || d.slot >= static_cast<int>(design.slots.size())) continue;
        if (d.state == DroneState::Docked) {
            // Posado en su puesto de la bahia, con la proa como ella.
            const ModuleSlot& s = design.slots[static_cast<std::size_t>(d.slot)];
            const Quatd bay = ship.orientation * Quatd::Cast(UpAndForward(Vec3f(s.normal), Vec3f{0, 0, 1}) * Quatf::FromAxisAngle({0, 0, 1}, 3.14159265f));
            const Vec3f spot = assets_.droneSpots[static_cast<std::size_t>(std::clamp(d.index, 0, static_cast<int>(assets_.droneSpots.size()) - 1))];
            const Vec3d at = ship.position + ship.orientation.ToMatrix().TransformDirection(s.position * 0.001) + bay.ToMatrix().TransformDirection(Vec3d(spot) * 0.001);
            DrawModel(c, out, *assets_.drone, at, bay, -1, kBayIds + 64u + index);
            continue;
        }
        // En vuelo o minando: mira hacia donde va, y se ve de lejos por sus motores.
        const Quatd facing = TurnedToward(Quatd{}, d.heading);
        DrawModel(c, out, *assets_.drone, d.position, facing, -1, kFlyingDrone + index);
        const bool mining = d.state == DroneState::Mining;
        glowAt(d.position, 40.0f, 2.5f, mining ? Color{1.6f, 0.7f, 0.25f, 1.0f} : Color{0.6f, 0.9f, 1.6f, 1.0f}, 0x77000000u + index);
        if (mining) {  // la broca y los laseres, chispeando contra la roca
            const float flicker = 0.6f + 0.4f * static_cast<float>(std::sin(c.time * 23.0 + index * 1.7));
            glowAt(d.position + d.heading * 0.02, 18.0f * flicker, 1.5f, Color{2.0f * flicker, 0.5f * flicker, 0.15f * flicker, 1.0f}, 0x77100000u + index);
        }
    }
}

const ModelAsset& GameLayer::AvatarModel(const AvatarLook& look) {
    if (!upload_) return *assets_.pilot;
    const std::uint64_t key = AvatarModelKey(look);
    auto found = avatars_.find(key);
    if (found == avatars_.end()) {
        if (avatars_.size() > 64) avatars_.clear();  // quien cambia mucho de aspecto no llena la memoria
        found = avatars_.emplace(key, BuildAvatar(upload_, look, "Jugador")).first;
    }
    return *found->second;
}

void GameLayer::DrawScreens(const FrameContext& c, FramePacket& out, const DeckPlan& plan, const Vec3d& origin, const Quatd& turn) {
    if (plan.screens.empty() || !upload_) return;
    auto found = screens_.find(&plan);
    if (found == screens_.end()) {
        // Un cuadrado de w x h metros mirando a +Z, con la uv de su trozo de imagen. En los ejes del
        // motor arriba es -Y: la fila de arriba de la imagen va en y negativa.
        const auto quad = [&](double w, double h, const std::array<float, 4>& uv) {
            MeshData m;
            const float x = static_cast<float>(w * 0.5), y = static_cast<float>(h * 0.5);
            // Visto de frente, la +X del modelo queda a la izquierda de quien mira: la u va al reves.
            m.vertices.push_back({{-x, -y, 0}, {0, 0, 1}, uv[2], uv[1]});
            m.vertices.push_back({{x, -y, 0}, {0, 0, 1}, uv[0], uv[1]});
            m.vertices.push_back({{x, y, 0}, {0, 0, 1}, uv[0], uv[3]});
            m.vertices.push_back({{-x, y, 0}, {0, 0, 1}, uv[2], uv[3]});
            m.indices = {0, 2, 1, 0, 3, 2};
            return m;
        };
        auto solid = std::make_shared<ModelAsset>(), glow = std::make_shared<ModelAsset>();
        solid->name = "Pantallas del puente";
        glow->name = "Hologramas del puente";
        const Color dark{0.06f, 0.065f, 0.075f, 1.0f}, cyan{1.0f, 0.34f, 0.2f, 1.0f};
        for (const DeckScreen& s : plan.screens) {
            const Quatf yaw = Quatf::FromAxisAngle({0, 1, 0}, static_cast<float>(s.yaw));
            const Vec3f at{static_cast<float>(s.center.x), static_cast<float>(-s.center.y), static_cast<float>(s.center.z)};
            const Vec3f ahead = yaw.ToMatrix().TransformDirection(Vec3f{0, 0, 1});
            const auto part = [&](ModelAsset& model, const std::string& name, const MeshData& mesh, const Vec3f& position, const Color& color, float emissive, TextureId texture) {
                ModelPart p;
                p.name = name;
                p.mesh = upload_(mesh);
                p.position = position;
                p.rotation = yaw;
                p.radius = MeshRadius(mesh);
                p.color = color;
                p.emissive = emissive;
                p.texture = texture;
                model.parts.push_back(std::move(p));
            };
            if (!s.hologram) {
                // Monitor de camara: carcasa gruesa, la imagen delante y un mastil hasta el techo.
                const TextureId feed = s.source >= 0 && s.source < 3 ? cameraTextures_[static_cast<std::size_t>(s.source)] : kNoTexture;
                part(*solid, "carcasa_camara", MakeBox(static_cast<float>(s.width + 0.14), static_cast<float>(s.height + 0.14), 0.1f), at - ahead * 0.06f, dark, 0.0f, kNoTexture);
                part(*solid, "pantalla_camara", quad(s.width, s.height, s.uv), at, feed != kNoTexture ? Color{1, 1, 1, 1} : Color{0.02f, 0.03f, 0.04f, 1.0f}, feed != kNoTexture ? 1.3f : 0.05f, feed);
                const float top = static_cast<float>(s.center.y + s.height * 0.5 + 0.07), mast = static_cast<float>(plan.height) - top;
                if (mast > 0.05f) part(*solid, "mastil_camara", MakeBox(0.08f, mast, 0.08f), at - ahead * 0.06f + Vec3f{0, -(static_cast<float>(s.height) * 0.5f + 0.07f + mast * 0.5f), 0}, dark, 0.0f, kNoTexture);
            } else {
                // Holograma: la imagen de la interfaz en cristal rojizo, con cuatro filos de luz roja.
                part(*glow, "holograma", quad(s.width, s.height, s.uv), at, cyan, 1.7f, hudTexture_);
                const float w = static_cast<float>(s.width), h = static_cast<float>(s.height);
                const MeshData edgeX = quad(s.width, 0.012, {0, 0, 1, 1}), edgeY = quad(0.012, s.height, {0, 0, 1, 1});
                const Vec3f right = yaw.ToMatrix().TransformDirection(Vec3f{1, 0, 0});
                part(*glow, "filo_holograma", edgeX, at + Vec3f{0, -h * 0.5f, 0}, cyan, 2.5f, kNoTexture);
                part(*glow, "filo_holograma", edgeX, at + Vec3f{0, h * 0.5f, 0}, cyan, 2.5f, kNoTexture);
                part(*glow, "filo_holograma", edgeY, at - right * (w * 0.5f), cyan, 2.5f, kNoTexture);
                part(*glow, "filo_holograma", edgeY, at + right * (w * 0.5f), cyan, 2.5f, kNoTexture);
            }
        }
        found = screens_.emplace(&plan, std::make_pair(solid->parts.empty() ? nullptr : ModelRef(solid), glow->parts.empty() ? nullptr : ModelRef(glow))).first;
    }
    const auto [solid, glow] = found->second;
    for (const ModelRef& model : {solid, glow}) {
        if (!model) continue;
        const std::size_t first = out.meshes.size();
        DrawModel(c, out, *model, origin, turn, -1, model == glow ? 3u : 4u);
        for (std::size_t i = first; i < out.meshes.size(); ++i) {
            out.meshes[i].doubleSided = true;
            out.meshes[i].glow = model == glow;
        }
    }
}

void GameLayer::Collect(const FrameContext& c, FramePacket& out) {
    if (!cameraPass_) rigTest_.Collect(c, out, upload_);
    // A pie en la cubierta de una estacion: una caja cerrada, y lo de fuera ni se dibuja. Dentro de la
    // nave (andando o, en el modo realista, a los mandos desde la silla del capitan) el interior gira
    // con ella y por las ventanas se ve el espacio de verdad: todo menos el propio casco, que nos
    // rodea. Lo que ve una camara de la nave se arma sin el interior y con el casco.
    const bool cockpit = cockpit_ && !cameraPass_ && !session_.OnFoot();
    const bool inside = !cameraPass_ && ((session_.OnFoot() && session_.Aboard()) || cockpit);
    if (!cameraPass_ && (session_.OnFoot() || cockpit)) {
        const bool aboard = cockpit || session_.Aboard();
        const std::size_t interiorFirst = out.meshes.size();
        // El interior de la nave parte del puente (tras el ventanal), no del centro del modelo.
        const Vec3d origin = aboard ? session_.ShipDeckOrigin() : session_.DeckOrigin();
        const Quatd turn = aboard ? session_.ShipDeckRotation() : Quatd{};
        const auto point = [&](const Vec3d& metres) { return aboard ? session_.ShipDeckPoint(metres) : session_.DeckPoint(metres); };
        const ModelAsset* deck = assets_.powerDeck.get();
        const DeckPlan* interior = aboard ? &session_.ShipInterior() : nullptr;
        if (interior) {
            const DeckPlan& plan = *interior;
            auto found = interiors_.find(&plan);
            if (found == interiors_.end() && upload_) {
                // Los modulos glTF si estan; si no, las mismas cajas que chocan.
                ModelRef model = assets_.interior ? BuildInteriorModel(upload_, *assets_.interior, plan, plan.name, &assets_.surfaces, &assets_.interiorBakes, assets_.bridge.get()) : nullptr;
                if (!model) model = BuildDeckModel(upload_, plan, plan.name);
                found = interiors_.emplace(&plan, model).first;
            }
            deck = found != interiors_.end() ? found->second.get() : nullptr;
            DrawScreens(c, out, plan, origin, turn);
        }
        if (deck) {
            const std::size_t deckFirst = out.meshes.size();
            DrawModel(c, out, *deck, origin, turn, -1, 1u);
            if (interior && interior->bridge) DrawBridgeLife(c, out, *interior, origin, turn, deckFirst);
            // Las lamparas del techo alumbran de verdad: las mas cercanas a quien mira.
            std::vector<std::pair<double, const ModelPart*>> near;
            for (const ModelPart& p : deck->parts)
                if (p.name.find("lampara") != std::string::npos)
                    near.emplace_back(Length(point({p.position.x, -p.position.y, p.position.z}) - c.cameraPosition) - std::max(p.extent.x, p.extent.z) * kMetre, &p);
            std::sort(near.begin(), near.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            for (const auto& [distance, p] : near) {
                if (static_cast<int>(out.pointLights.size()) >= kMaxPointLights) break;
                PointLight l;
                const Vec3d centre{p->position.x, -p->position.y, p->position.z};
                const Vec3d at = point(centre) - c.cameraPosition;
                l.viewPosition = c.viewRotation.TransformDirection(Vec3f(at));
                l.range = 14.0f * kMetre;
                // Una tira (mucho mas larga que ancha) es una luz de tubo a lo largo de su lado largo; se
                // recorta un poco para que no alumbre mas alla de sus extremos.
                const float ex = p->extent.x, ez = p->extent.z;
                if (std::max(ex, ez) > 1.5f * std::min(ex, ez) && std::max(ex, ez) > 0.4f) {
                    const Vec3d half = ex > ez ? Vec3d{ex - 0.1, 0, 0} : Vec3d{0, 0, ez - 0.1};
                    l.viewAxis = c.viewRotation.TransformDirection(Vec3f(point(centre + half) - point(centre)));
                    l.range = 9.0f * kMetre;  // reparte la luz a lo largo: no hace falta que llegue tan lejos
                }
                // Un tubo reparte su luz a lo largo: cuanto mas largo, menos por cada metro, para que una
                // tira de 11 m no alumbre como once lamparas.
                const float tube = Length(l.viewAxis) * 2.0f / kMetre;  // m
                const float power = 2.6f * 4.0f / (4.0f + tube);
                l.color = {p->color.r * power, p->color.g * power, p->color.b * power, 1.0f};
                out.pointLights.push_back(l);
            }
        }
        std::uint32_t id = 2;
        const auto person = [&](const ModelAsset& model, const HumanoidState& body) {
            DrawModel(c, out, model, point(body.position), turn * Quatd::FromAxisAngle({0, 1, 0}, body.yaw), -1, id++);
        };
        if (!aboard)
            for (const Person& p : session_.Crew()) person(*assets_.crew, p.body);
        const int me = session_.FocusPlayer();
        // Sentado en un puesto del puente lo dibuja DrawBridgeLife, en su silla.
        if (session_.OnFoot() && !session_.FirstPerson() && session_.SeatedStation() < 0) person(AvatarModel(session_.PlayerAt(me).look), session_.Player());
        // Los companeros de tripulacion que andan por la misma cubierta, cada uno con su aspecto.
        for (int p = 0; p < session_.PlayerCount(); ++p) {
            const PlayerState& mate = session_.PlayerAt(p);
            if (p != me && mate.onFoot && mate.aboard == aboard && mate.vessel == session_.PlayerAt(me).vessel && mate.station < 0) person(AvatarModel(mate.look), mate.avatar);
        }
        // El interior (y quien lo recorre) va dentro de la burbuja: la curvatura no lo deforma,
        // solo lo que se ve por las ventanas.
        if (aboard)
            for (std::size_t i = interiorFirst; i < out.meshes.size(); ++i) out.meshes[i].foreground = true;
        if (!aboard) return;
    }
    CollectStarLights(c, out);
    CollectAtmospheres(c, out);
    DrawClouds(c, out);
    DrawDust(c, out);
    UpdateRings(c);

    const ShipState& ship = session_.Ship();
    // Con la calidad maxima, cada golpe sin escudos se clava en el casco; si no, ni se calcula.
    if (hullDetail_ >= 3) SyncCraters();
    else craters_.clear();
    if (inside) {
        wreckRotation_ = ship.orientation;  // estamos dentro: el casco no se dibuja, lo de fuera si
    } else if (session_.Phase() == GamePhase::Flying && (session_.photo || session_.cinema)) {
        wreckRotation_ = ship.orientation;  // modo foto o vista cine: la nave no se dibuja
    } else if (session_.Phase() == GamePhase::Flying) {
        wreckRotation_ = ship.orientation;
        DrawModel(c, out, *assets_.ship, ship.position, wreckRotation_, -1, 0);
        const SceneLight shipLight = ShipLight(c, LightAt(c, ship.position));
        DrawModules(c, out, ship.position, wreckRotation_, shipLight);
        // La origami plegada y su andamio van con la nave mientras no se haya soltado.
        if (ship.stationAboard) {
            DrawOrigami(c, out, nullptr);
            DrawScaffold(c, out, nullptr);
        }
        DrawDrones(c, out, shipLight);
        DrawThrusters(c, out, shipLight);
        DrawExhaust(c, out);
        DrawDockTube(c, out);
        if (hullDetail_ >= 3) {
            DrawCraterDetail(c, out, ship.position, wreckRotation_, LightAt(c, ship.position));
            DrawDebris(c, out);
        }
        DrawWarpLens(c, out);
        DrawScanPulse(c, out);
    } else if (session_.Phase() == GamePhase::Adrift || (session_.Phase() == GamePhase::GameOver && session_.ShutDown())) {
        // Apagada: con la destruccion detallada salen las capsulas de escape y, despues, la nave se
        // parte (lo dibuja DrawWrecks). Con la simple se queda entera, como siempre.
        if (destruction_ <= 0 || session_.WreckAge() < session_.Rules().destruction.driftBreakSeconds) DrawAdrift(c, out);
        if (destruction_ > 0) DrawEscapePods(c, out);
    } else if (session_.Phase() == GamePhase::Exploding || session_.WreckAge() < 20.0) {
        if (destruction_ <= 0) DrawWreck(c, out);  // si no, sus restos van en DrawWrecks
    }
    DrawLostPieces(c, out);
    DrawWrecks(c, out);

    // Las demas naves de la flota, mientras vuelen. De momento solo el casco, y con las zonas de la
    // nave del foco: modulos, estelas y danos propios de cada una llegaran con el cliente de red.
    for (int i = 0; i < session_.VesselCount(); ++i) {
        if (i == session_.Focus()) continue;
        const Vessel& other = session_.VesselAt(i);
        if (other.phase != GamePhase::Flying) continue;
        DrawModel(c, out, *HumanShipModel(assets_, other.rules.classId, other.rules.variant), other.ship.position, other.ship.orientation, -1, 0x4000u + static_cast<std::uint32_t>(i));
    }

    for (const Station& s : session_.Stations().All()) {
        if (!session_.StationVisible(s)) continue;
        if (s.kind == StationKind::Shipyard) {
            DrawOrigami(c, out, &s);
            DrawScaffold(c, out, &s);
            continue;
        }
        const Vec3d position = session_.StationPosition(s);
        const ModelRef& model = assets_.powerStation;
        // La de energia mira a su estrella con la corola. La sesion la gira igual: ahi esta la escotilla.
        const Quatd rotation = session_.StationRotation(s);
        constexpr double kDeploySeconds = 6.0;
        const double assembly = s.deployAge / kDeploySeconds;
        DrawModel(c, out, *model, position, rotation, static_cast<int>(s.modules.size()), static_cast<std::uint32_t>(s.id) + 16u, assembly, &ship.position);
        if (assembly < 1.0) {
            // Un haz guia las piezas, y la estacion chispea mientras se monta.
            const float fade = static_cast<float>(1.0 - assembly);
            const Vec3f from = c.viewRotation.TransformDirection(Vec3f(ship.position - c.cameraPosition));
            const Vec3f to = c.viewRotation.TransformDirection(Vec3f(position - c.cameraPosition));
            if (from.z > 0.05f || to.z > 0.05f) out.lines.push_back({from, to, Color{1.0f, 0.75f, 0.3f, 0.55f * fade}});
            if (to.z > 0.05f) {
                SpriteInstance glow;
                glow.viewPosition = to;
                glow.pixelRadius = 1.2f / to.z * c.camera.FocalPx() * (0.6f + 0.4f * static_cast<float>(std::sin(c.time * 14.0)));
                glow.tint = {2.0f * fade, 1.4f * fade, 0.6f * fade, 1.0f};
                glow.id = 0x75000000u + static_cast<std::uint32_t>(s.id);
                glow.texture = glow_;
                glow.blend = BlendMode::Additive;
                glow.fogReach = 50.0f;
                out.sprites.push_back(glow);
            }
        }
    }

    for (const Anomaly& a : session_.Anomalies()) {
        const Vec3d position = session_.AnomalyPosition(a);
        DrawModel(c, out, *ModelFor(assets_, a), position, Quatd::FromAxisAngle({0, 1, 0}, static_cast<double>(a.yaw)), -1, static_cast<std::uint32_t>(a.id) + 4096u, 1.0, nullptr, nullptr, PartFilter::All, &a);
    }

    // Proyectiles: un punto de luz con estela, de un color por tipo de dano. Lo que vuela hacia el blanco
    // cae casi en el mismo punto de la pantalla, asi que la estela arranca del arma y es larga.
    static const Color kTints[] = {{2.0f, 1.7f, 0.9f, 1.0f}, {0.6f, 1.6f, 2.0f, 1.0f}, {2.0f, 0.5f, 1.8f, 1.0f}, {2.0f, 0.9f, 0.3f, 1.0f}};
    std::uint32_t lightId = 0;
    const auto view = [&](const Vec3d& at) { return c.viewRotation.TransformDirection(Vec3f(at - c.cameraPosition)); };
    const auto spark = [&](const Vec3f& at, float radius, const Color& tint) {
        if (at.z <= 0.05f) return;
        SpriteInstance glow;
        glow.viewPosition = at;
        glow.pixelRadius = radius;
        glow.tint = tint;
        glow.id = 0x76000000u + lightId++;
        glow.texture = glow_;
        glow.blend = BlendMode::Additive;
        glow.fogReach = 1.0e9f;
        out.sprites.push_back(glow);
    };
    const auto ray = [&](const Vec3d& from, const Vec3d& to, const Color& color) {
        const Vec3f a = view(from), b = view(to);
        if (a.z > 0.05f || b.z > 0.05f) out.lines.push_back({a, b, color});
    };
    for (const Projectile& p : session_.Projectiles()) {
        const Color tint = kTints[static_cast<int>(p.type)];
        const Vec3f at = view(p.position);
        spark(at, std::max(7.0f, 2.0f / std::max(at.z, 0.05f) * c.camera.FocalPx()), tint);
        const double flown = Length(p.position - p.origin);
        if (flown <= 0.0) continue;
        const double trail = std::min(flown, p.beam ? 1.0e7 : 3.0e4);
        ray(p.position + (p.origin - p.position) * (trail / flown), p.position, Color{tint.r, tint.g, tint.b, p.beam ? 1.0f : 0.8f});
    }
    for (const ImpactFlash& f : session_.Impacts()) {
        const float life = static_cast<float>(1.0 - f.age / 0.6);
        const Color tint = kTints[static_cast<int>(f.type)];
        if (f.hit) spark(view(f.position), 26.0f * (1.6f - life), Color{tint.r, tint.g, tint.b, life});
        if (f.beam) ray(f.origin, f.position, Color{tint.r, tint.g, tint.b, life});
    }
}

}  // namespace game
