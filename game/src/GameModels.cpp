// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#include "game/GameModels.h"
#include "game/AvatarMesh.h"
#include "game/FurCards.h"

#include "game/BridgeDeck.h"

#include <array>
#include <set>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <limits>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

namespace game {

using namespace eps;

namespace {

constexpr float kQuarter = 1.5707963f;

const Quatf kAlongZ = Quatf::FromAxisAngle({1, 0, 0}, kQuarter);
const Quatf kAlongX = Quatf::FromAxisAngle({0, 0, 1}, kQuarter);

constexpr float kShipEdge = 12.0f;  // m: arista mas larga de la nave, para que se pueda abollar
constexpr float kStationEdge = 80.0f;  // m: lo mismo en un bastion alienigena, que mide kilometros
constexpr float kEmissiveScale = 0.4f, kEmissiveMaximum = 3.0f;  // brillo de un .glb: intensidad del material

// Ayuda a montar un modelo con piezas repetidas sin subir la misma malla varias veces.
class Builder {
public:
    // keepTriangles: cada pieza guarda sus triangulos (choque y zonas), partidos hasta aristas de edge m.
    Builder(const MeshUpload& upload, TextureId hull, const std::string& name, bool keepTriangles = false, float edge = kShipEdge) : upload_(upload), hull_(hull), model_(std::make_shared<ModelAsset>()), keep_(keepTriangles), edge_(edge) { model_->name = name; }

    void Add(const std::string& name, const MeshData& source, const Vec3f& position, const Quatf& rotation, const Color& color, float emissive = 0.0f, bool textured = true) {
        // La nave se abolla vertice a vertice (crateres de mesh.hlsl): sus caras grandes se parten.
        MeshData refined;
        if (keep_) {
            refined = source;
            SubdivideLongEdges(refined, edge_, 60000);
        }
        const MeshData& mesh = keep_ ? refined : source;
        ModelPart p;
        p.name = name;
        p.mesh = upload_(mesh);
        if (keep_) p.collision = std::make_shared<const MeshData>(mesh);
        p.texture = textured ? hull_ : 0;
        p.position = position;
        p.rotation = rotation;
        p.radius = MeshRadius(mesh);
        p.color = color;
        p.emissive = emissive;
        model_->parts.push_back(std::move(p));
    }

    // La textura propia de la ultima pieza.
    void Paint(TextureId texture) { model_->parts.back().texture = texture; }
    void Soften() { model_->parts.back().soft = true; }  // la ultima pieza se funde por su alfa
    void FurCover() { model_->parts.back().furCover = true; }  // ModelPart::furCover
    void Blinks() { model_->parts.back().blink = true; }  // la ultima pieza lleva el cierre de los parpados
    // La ultima pieza es el ojo vivo (ModelPart::livingEye), con lo propio de la raza.
    void LivingEye(const LivingEyeLook& eye) {
        ModelPart& p = model_->parts.back();
        p.livingEye = true;
        p.eyeShape = Color{eye.pupil, eye.irisScale, eye.tapetum, 0.0f};
        p.eyeSclera = eye.sclera;
    }
    // El pelaje de la ultima pieza (ModelPart::coat) y su mapa de color, que va en el hueco del horneado.
    void Coat(const Color& coat, TextureId color, const Color& mix = {}, const Color& mark = {}) {
        model_->parts.back().coat = coat;
        model_->parts.back().bake = color;
        model_->parts.back().coatMix = mix;
        model_->parts.back().coatMark = mark;
    }

    ModelRef Done() { return model_; }

private:
    const MeshUpload& upload_;
    TextureId hull_;
    std::shared_ptr<ModelAsset> model_;
    bool keep_ = false;
    float edge_ = kShipEdge;
};

Vec3f Around(float angle, float radius, float z = 0.0f) { return {std::cos(angle) * radius, std::sin(angle) * radius, z}; }
Quatf TurnZ(float angle) { return Quatf::FromAxisAngle({0, 0, 1}, angle); }

const Color kSteel{0.74f, 0.76f, 0.80f, 1.0f}, kDark{0.26f, 0.28f, 0.32f, 1.0f}, kCopper{0.78f, 0.50f, 0.28f, 1.0f};
const Color kWarp{0.35f, 0.75f, 1.0f, 1.0f}, kEngine{0.55f, 0.85f, 1.0f, 1.0f}, kVoid{0.62f, 0.28f, 1.0f, 1.0f};

// La nave: 1,2 km de proa a popa. El anillo es el motor de curvatura, y el nucleo violeta es el
// que alimenta el emisor de energia negativa.
ModelRef BuildShip(const MeshUpload& upload, TextureId hull) {
    Builder b(upload, hull, "Nave Epsilon", true);
    b.Add("espina", MakeCylinder(45.0f, 900.0f, 32), {0, 0, 0}, kAlongZ, kSteel);
    b.Add("proa", MakeSphere(70.0f, 32), {0, 0, 470.0f}, {}, kSteel);
    b.Add("puente", MakeBox(90.0f, 40.0f, 170.0f), {0, -80.0f, 340.0f}, {}, kDark);
    b.Add("ventanas", MakeBox(80.0f, 6.0f, 3.0f), {0, -88.0f, 427.0f}, {}, Color{1.0f, 0.86f, 0.55f, 1.0f}, 3.0f, false);

    // Bodegas: de aqui salen las estaciones.
    for (int i = 0; i < 6; ++i) {
        const float angle = kQuarter * 0.66667f * static_cast<float>(i) + 0.5f;
        b.Add("bodega", MakeBox(70.0f, 70.0f, 260.0f), Around(angle, 95.0f, 90.0f), TurnZ(angle), kDark);
    }

    // Motor de curvatura.
    b.Add("anillo_curvatura", MakeTorus(230.0f, 18.0f, 96, 14), {0, 0, -120.0f}, kAlongZ, kSteel);
    b.Add("anillo_campo", MakeTorus(230.0f, 7.0f, 96, 8), {0, 0, -120.0f}, kAlongZ, kWarp, 2.4f, false);
    for (int i = 0; i < 4; ++i) {
        const float angle = kQuarter * static_cast<float>(i) + 0.785f;
        b.Add("brazo", MakeBox(190.0f, 14.0f, 40.0f), Around(angle, 130.0f, -120.0f), TurnZ(angle), kDark);
    }

    b.Add("nucleo_oscuro", MakeSphere(38.0f, 24), {0, 0, -300.0f}, {}, kVoid, 3.0f, false);
    for (const float side : {-1.0f, 1.0f}) {
        b.Add("gondola", MakeCylinder(55.0f, 300.0f, 24), {side * 150.0f, 0, -380.0f}, kAlongZ, kSteel);
        b.Add("tobera", MakeTorus(46.0f, 10.0f, 32, 8), {side * 150.0f, 0, -535.0f}, kAlongZ, kCopper);
        b.Add("escape", MakeCylinder(42.0f, 6.0f, 24), {side * 150.0f, 0, -535.0f}, kAlongZ, kEngine, 1.6f, false);
        b.Add("radiador", MakeBox(6.0f, 180.0f, 240.0f), {side * 70.0f, 110.0f, -280.0f}, {}, kCopper);
    }
    return b.Done();
}

// Energia: una corola de colectores que mira a la estrella y una cuchara delante.
ModelRef BuildPower(const MeshUpload& upload, TextureId hull) {
    Builder b(upload, hull, "Estacion de energia");
    const Color collector{0.16f, 0.22f, 0.42f, 1.0f}, glow{1.0f, 0.74f, 0.32f, 1.0f};
    b.Add("eje", MakeCylinder(36.0f, 520.0f, 16), {0, 0, 0}, kAlongZ, kSteel);
    b.Add("corona", MakeTorus(420.0f, 22.0f, 96, 10), {0, 0, 120.0f}, kAlongZ, kDark);
    b.Add("corona_activa", MakeTorus(420.0f, 8.0f, 96, 8), {0, 0, 150.0f}, kAlongZ, glow, 3.0f, false);
    for (int i = 0; i < 12; ++i) {
        const float angle = kQuarter * 0.33333f * static_cast<float>(i);
        const Quatf petal = TurnZ(angle) * Quatf::FromAxisAngle({0, 1, 0}, 0.25f);
        b.Add("colector", MakeBox(340.0f, 120.0f, 6.0f), Around(angle, 240.0f, 90.0f), petal, collector, 0.12f);
    }
    b.Add("cuchara", MakeCylinder(150.0f, 60.0f, 24), {0, 0, 300.0f}, kAlongZ, kDark);
    b.Add("boca", MakeTorus(150.0f, 12.0f, 48, 8), {0, 0, 335.0f}, kAlongZ, glow, 2.0f, false);
    b.Add("deposito", MakeSphere(110.0f, 24), {0, 0, -240.0f}, {}, kSteel);
    // Escotilla de atraque: encima del deposito, lejos de los colectores (GameSession::Port).
    const Color dock{0.35f, 1.0f, 0.55f, 1.0f};
    b.Add("collar", MakeBox(74.0f, 40.0f, 74.0f), {0, -110.0f, -240.0f}, {}, kDark);
    b.Add("escotilla_luz", MakeBox(84.0f, 4.0f, 84.0f), {0, -131.0f, -240.0f}, {}, dock, 4.0f, false);
    b.Add("escotilla", MakeBox(60.0f, 6.0f, 60.0f), {0, -134.0f, -240.0f}, {}, kSteel);
    b.Add("guia", MakeSphere(8.0f, 10), {48.0f, -134.0f, -240.0f}, {}, dock, 6.0f, false);
    for (int i = 0; i < 4; ++i) {
        const float angle = kQuarter * static_cast<float>(i);
        b.Add("mod_" + std::to_string(i + 1), MakeCylinder(55.0f, 120.0f, 12), Around(angle, 190.0f, -240.0f), kAlongZ, kCopper);
    }
    return b.Done();
}

// Las naves ajenas no usan piezas humanas: formas continuas y cristales encendidos. Guardan sus
// triangulos como la nave: de ellos salen sus zonas (AlienZoneOfPart) y se abollan al recibir.
ModelRef BuildAlienShip(const MeshUpload& upload, bool hostile) {
    Builder b(upload, 0, hostile ? "Nave hostil" : "Nave neutral", true);
    const Color skin = hostile ? Color{0.16f, 0.07f, 0.09f, 1.0f} : Color{0.46f, 0.62f, 0.60f, 1.0f};
    const Color light = hostile ? Color{1.0f, 0.18f, 0.10f, 1.0f} : Color{0.30f, 1.0f, 0.82f, 1.0f};
    if (hostile) {
        // Una punta de flecha con dos cuchillas hacia delante.
        MeshData body;
        AppendMesh(body, MakeAsteroid(11, 3), {}, {}, 190.0f);
        b.Add("cuerpo", body, {0, 0, 0}, {}, skin);
        for (const float side : {-1.0f, 1.0f}) {
            const Quatf sweep = Quatf::FromAxisAngle({0, 1, 0}, side * 0.5f);
            b.Add("cuchilla", MakeBox(30.0f, 12.0f, 420.0f), {side * 130.0f, 0, 90.0f}, sweep, skin);
            b.Add("filo", MakeBox(6.0f, 6.0f, 400.0f), {side * 143.0f, 0, 92.0f}, sweep, light, 4.0f);
        }
        b.Add("ojo", MakeSphere(40.0f, 16), {0, 0, -60.0f}, {}, light, 5.0f);
    } else {
        b.Add("disco", MakeCylinder(300.0f, 70.0f, 48), {0, 0, 0}, {}, skin);
        b.Add("aro", MakeTorus(340.0f, 26.0f, 64, 12), {0, 0, 0}, {}, skin);
        b.Add("luz", MakeTorus(340.0f, 8.0f, 64, 8), {0, -18.0f, 0}, {}, light, 3.0f);
        b.Add("centro", MakeSphere(90.0f, 20), {0, -60.0f, 0}, {}, light, 2.5f);
    }
    return b.Done();
}

ModelRef BuildAlienStation(const MeshUpload& upload, bool hostile) {
    Builder b(upload, 0, hostile ? "Bastion hostil" : "Estacion neutral", true, kStationEdge);
    const Color skin = hostile ? Color{0.14f, 0.07f, 0.08f, 1.0f} : Color{0.44f, 0.58f, 0.60f, 1.0f};
    const Color light = hostile ? Color{1.0f, 0.16f, 0.10f, 1.0f} : Color{0.30f, 1.0f, 0.82f, 1.0f};
    b.Add("nucleo", MakeSphere(620.0f, 40), {0, 0, 0}, {}, skin);
    b.Add("corazon", MakeSphere(180.0f, 24), {0, 0, -600.0f}, {}, light, 4.0f);
    b.Add("anillo", MakeTorus(1500.0f, 90.0f, 96, 12), {0, 0, 0}, {}, skin);
    b.Add("anillo_luz", MakeTorus(1500.0f, 28.0f, 96, 8), {0, -80.0f, 0}, {}, light, 3.0f);
    const int spokes = hostile ? 10 : 6;
    for (int i = 0; i < spokes; ++i) {
        const float angle = 6.2831853f * static_cast<float>(i) / static_cast<float>(spokes);
        const Quatf turn = Quatf::FromAxisAngle({0, 1, 0}, -angle);
        const Vec3f out{std::cos(angle), 0.0f, std::sin(angle)};
        b.Add("radio", MakeBox(900.0f, 60.0f, 80.0f), out * 1050.0f, turn, skin);
        if (hostile) b.Add("pincho", MakeBox(1100.0f, 36.0f, 36.0f), out * 2150.0f, turn, skin);
        if (hostile) b.Add("punta", MakeSphere(70.0f, 12), out * 2720.0f, {}, light, 5.0f);
    }
    return b.Done();
}

// El planeta coraza: una esfera blindada de 70 000 km de radio (Jupiter), con anillos de placas y
// costuras encendidas. En metros, como todo modelo.
ModelRef BuildArmorPlanet(const MeshUpload& upload, double radiusKm) {
    Builder b(upload, 0, "Planeta coraza");
    const float r = static_cast<float>(radiusKm * 1000.0);
    const Color armor{0.12f, 0.08f, 0.09f, 1.0f}, plate{0.20f, 0.13f, 0.13f, 1.0f}, seam{1.0f, 0.20f, 0.08f, 1.0f};
    b.Add("coraza", MakeSphere(r, 96), {0, 0, 0}, {}, armor);
    // Cinturones de placas a varias latitudes, y una costura de luz en cada uno.
    for (int i = -3; i <= 3; ++i) {
        const float lat = 0.33f * static_cast<float>(i);
        const float ring = r * std::cos(lat);
        const float y = r * std::sin(lat);
        b.Add("placas", MakeTorus(ring, r * 0.025f, 128, 8), {0, y, 0}, {}, plate);
        b.Add("costura", MakeTorus(ring * 1.004f, r * 0.006f, 128, 6), {0, y, 0}, {}, seam, 3.0f);
    }
    // Dos grandes ojos de luz en los polos.
    b.Add("polo", MakeSphere(r * 0.08f, 24), {0, -r, 0}, {}, seam, 4.0f);
    b.Add("polo", MakeSphere(r * 0.08f, 24), {0, r, 0}, {}, seam, 4.0f);
    return b.Done();
}

// La escala de lo abandonado: 24 km. Un anillo roto, monolitos y un nucleo aun encendido.
ModelRef BuildDerelict(const MeshUpload& upload) {
    Builder b(upload, 0, "Estructura abandonada");
    const Color stone{0.22f, 0.21f, 0.27f, 1.0f}, trim{0.40f, 0.36f, 0.48f, 1.0f};
    for (int i = 0; i < 9; ++i) {
        if (i == 3 || i == 6) continue;  // los tramos que faltan
        const float angle = 0.6981317f * static_cast<float>(i);
        const float jitter = i % 2 == 0 ? 1.0f : 0.92f;
        const Quatf turn = TurnZ(angle);
        b.Add("segmento", MakeBox(1800.0f, 2600.0f, 3600.0f), Around(angle, 10000.0f * jitter), turn, stone);
        b.Add("linea", MakeBox(120.0f, 2500.0f, 200.0f), Around(angle, 10000.0f * jitter - 950.0f), turn, kVoid, 1.6f);
    }
    for (int i = 0; i < 3; ++i) {
        const float angle = 2.0943951f * static_cast<float>(i) + 0.4f;
        b.Add("monolito", MakeBox(1100.0f, 9000.0f, 1100.0f), Around(angle, 3800.0f), TurnZ(angle + 0.5f), trim);
    }
    b.Add("nucleo", MakeSphere(1500.0f, 32), {0, 0, 0}, {}, kVoid, 2.8f);
    b.Add("halo", MakeTorus(2300.0f, 70.0f, 96, 8), {0, 0, 0}, kAlongZ, kVoid, 3.5f);
    return b.Done();
}

// En el mundo, arriba es -Y: por eso cada altura de la cubierta y de las personas va en negativo.
ModelRef BuildDeck(const MeshUpload& upload, StationKind kind) { return BuildDeckModel(upload, MakeDeck(kind), "Cubierta de central"); }

ModelRef BuildPerson(const MeshUpload& upload, const Color& suit, const std::string& name) {
    AvatarLook look;
    look.suit = {static_cast<std::uint8_t>(suit.r * 255.0f), static_cast<std::uint8_t>(suit.g * 255.0f), static_cast<std::uint8_t>(suit.b * 255.0f)};
    return BuildAvatar(upload, look, name);
}

}  // namespace

ModelRef BuildDeckModel(const MeshUpload& upload, const DeckPlan& deck, const std::string& name) {
    Builder b(upload, 0, name);
    int index = 0;
    for (const DeckBox& box : deck.boxes) {
        const Vec3f center{static_cast<float>(box.center.x), static_cast<float>(-box.center.y), static_cast<float>(box.center.z)};
        // Algo de luz propia: dentro de una caja cerrada no llega la de la estrella.
        b.Add("pieza" + std::to_string(index++), MakeBox(static_cast<float>(box.size.x), static_cast<float>(box.size.y), static_cast<float>(box.size.z)), center, {}, box.color, std::max(box.emissive, 0.35f), false);
    }
    if (deck.bridge)
        for (const BridgePiece& piece : MakeBridgeShell()) b.Add(piece.name, piece.mesh, {}, {}, piece.color, std::max(piece.emissive * kEmissiveScale, 0.35f), false);
    return b.Done();
}

ModelRef BuildInteriorModel(const MeshUpload& upload, const std::vector<ImportedPart>& modules, const DeckPlan& deck, const std::string& name,
                            const std::array<TextureId, kSurfaceCount>* surfaces, const std::map<std::string, TextureId>* bakes,
                            const BridgeAsset* bridge) {
    constexpr float kReference = 4.0f, kKeep = 3.0f;  // alto de los modulos y lo que no se estira
    const float stretch = (static_cast<float>(deck.height) - kKeep) / (kReference - kKeep);
    struct Batch {
        MeshData mesh;
        Color color;
        float emissive = 0;
        Surface surface = Surface::Plain;
        TextureId bake = 0;
        TextureId texture = 0;  // la imagen propia de la pieza (puente.gltf); 0, la de su Surface
    };
    std::vector<Batch> batches;
    std::vector<std::tuple<std::string, MeshData, Color, float>> lamps;
    const auto key = [](const ImportedPart& p, Surface s, TextureId bake, TextureId texture, const Batch& b) {
        return p.color.r == b.color.r && p.color.g == b.color.g && p.color.b == b.color.b && p.emissive == b.emissive && s == b.surface && bake == b.bake &&
               texture == b.texture;
    };
    // UV en metros, proyectadas sobre el plano al que mas mira cada vertice: la textura no se estira
    // y sigue de un modulo al siguiente. En los ejes del motor, arriba es -Y. La U va a lo largo del
    // eje mas largo de la pieza (longest: 0 X, 1 Y, 2 Z) si cae en ese plano: el cepillado del metal
    // sigue la tuberia o el pasamanos, no lo cruza en anillos.
    const auto project = [](MeshVertex& v, int longest) {
        const float ax = std::abs(v.normal.x), ay = std::abs(v.normal.y), az = std::abs(v.normal.z);
        const Vec3f& p = v.position;
        if (ay >= ax && ay >= az) {  // suelo y techo
            v.u = p.x, v.v = p.z;
            if (longest == 2) std::swap(v.u, v.v);
        } else if (ax >= az) {  // mamparas de los costados
            v.u = p.z, v.v = -p.y;
            if (longest == 1) std::swap(v.u, v.v);
        } else {  // mamparas de proa y popa
            v.u = p.x, v.v = -p.y;
            if (longest == 1) std::swap(v.u, v.v);
        }
        v.u /= kSurfaceTile;
        v.v /= kSurfaceTile;
    };
    // Una pieza ya colocada: UV proyectadas, y al lote de su material (o suelta, si es una lampara).
    // texture: la imagen propia de la pieza; con ella, la UV del glTF se queda como esta.
    const auto addPart = [&](const ImportedPart& part, MeshData mesh, TextureId bake, TextureId texture = 0) {
        if (!texture) {
            Vec3f low = mesh.vertices[0].position, high = low;
            for (const MeshVertex& v : mesh.vertices) {
                low = {std::min(low.x, v.position.x), std::min(low.y, v.position.y), std::min(low.z, v.position.z)};
                high = {std::max(high.x, v.position.x), std::max(high.y, v.position.y), std::max(high.z, v.position.z)};
            }
            const Vec3f extent = high - low;
            const int longest = extent.x >= extent.y && extent.x >= extent.z ? 0 : extent.y >= extent.z ? 1 : 2;
            for (MeshVertex& v : mesh.vertices) project(v, longest);
        }
        if (part.name.find("lampara") != std::string::npos) {
            lamps.emplace_back(part.name, std::move(mesh), part.color, part.emissive);
            return;
        }
        const Surface surface = SurfaceOf(part.material, part.metallic, part.roughness, part.emissive);
        auto found = std::find_if(batches.begin(), batches.end(), [&](const Batch& b) { return key(part, surface, bake, texture, b); });
        if (found == batches.end()) {
            batches.push_back({{}, part.color, part.emissive, surface, bake, texture});
            found = batches.end() - 1;
        }
        const auto base = static_cast<std::uint32_t>(found->mesh.vertices.size());
        found->mesh.vertices.insert(found->mesh.vertices.end(), mesh.vertices.begin(), mesh.vertices.end());
        for (const std::uint32_t i : mesh.indices) found->mesh.indices.push_back(base + i);
    };
    for (const DeckModule& module : deck.modules) {
        const std::string prefix = module.kind + "_";
        TextureId bake = 0;
        if (bakes)
            if (const auto found = bakes->find(module.kind); found != bakes->end()) bake = found->second;
        for (const ImportedPart& part : modules) {
            if (part.name.rfind(prefix, 0) != 0 || part.mesh.vertices.empty()) continue;
            MeshData mesh = part.mesh;
            for (MeshVertex& v : mesh.vertices) {
                // En los ejes del motor, arriba es -Y: lo que pasa de 3 m se estira hasta el techo.
                const float up = -v.position.y;
                if (up > kKeep) v.position.y = -(kKeep + (up - kKeep) * stretch);
                v.position.z += static_cast<float>(module.z);
                v.u2 = v.u;  // la UV del glTF es la del horneado; la primera se proyecta abajo
                v.v2 = v.v;
                if (module.mirror) {
                    v.position.x = -v.position.x;
                    v.normal.x = -v.normal.x;
                }
            }
            // Espejar da la vuelta a los triangulos: se cambia el orden para que sigan mirando fuera.
            if (module.mirror)
                for (std::size_t t = 0; t + 2 < mesh.indices.size(); t += 3) std::swap(mesh.indices[t + 1], mesh.indices[t + 2]);
            addPart(part, std::move(mesh), bake);
        }
    }
    // El puente grande: el modelado en Blender (puente.gltf, ya en los ejes de la cubierta) si esta, y de
    // BridgeDeck.cpp lo que no trae (la esclusa). Sin el glTF, todo sale de BridgeDeck.cpp. Los choques
    // salen siempre de BridgeDeck.cpp, con las mismas cifras.
    const bool modelled = deck.bridge && bridge && !bridge->parts.empty();
    if (modelled)
        for (const ImportedPart& part : bridge->parts) {
            if (part.mesh.vertices.empty() || BridgeLivePart(part.name)) continue;
            // El recorrido al anillo (rc_..., Recorrido.h): solo si cabe en esta nave. Su puerta en la sala en T se ve
            // siempre: abierta (sin hojas) con el recorrido, cerrada sin el.
            if (part.name.rfind("rc_", 0) == 0) {
                const bool door = part.name.rfind("rc_puerta_sala", 0) == 0;
                const bool leaf = part.name.find("_hojas") != std::string::npos || part.name.find("_cristal") != std::string::npos ||
                                  part.name.find("junta_centro") != std::string::npos || part.name.find("_palanca_") != std::string::npos;
                if (!door && !deck.route) continue;
                if (door && leaf && deck.route) continue;
            }
            TextureId texture = 0;
            if (!part.texturePath.empty())
                if (const auto found = bridge->textures.find(part.texturePath); found != bridge->textures.end()) texture = found->second;
            MeshData mesh = part.mesh;
            if (!texture)
                for (MeshVertex& v : mesh.vertices) {
                    v.u2 = v.u;
                    v.v2 = v.v;
                }
            addPart(part, std::move(mesh), 0, texture);
        }
    if (deck.bridge) {
        for (BridgePiece& piece : MakeBridgeShell()) {
            if (modelled && piece.name.rfind("esclusa", 0) != 0 && piece.name.rfind("lampara_esclusa", 0) != 0) continue;
            MeshData mesh = std::move(piece.mesh);
            if (mesh.vertices.empty()) continue;
            Vec3f low = mesh.vertices[0].position, high = low;
            for (const MeshVertex& v : mesh.vertices) {
                low = {std::min(low.x, v.position.x), std::min(low.y, v.position.y), std::min(low.z, v.position.z)};
                high = {std::max(high.x, v.position.x), std::max(high.y, v.position.y), std::max(high.z, v.position.z)};
            }
            const Vec3f extent = high - low;
            const int longest = extent.x >= extent.y && extent.x >= extent.z ? 0 : extent.y >= extent.z ? 1 : 2;
            for (MeshVertex& v : mesh.vertices) project(v, longest);
            if (piece.name.rfind("lampara", 0) == 0) {
                lamps.emplace_back(piece.name, std::move(mesh), piece.color, piece.emissive);
                continue;
            }
            batches.push_back({std::move(mesh), piece.color, piece.emissive, piece.surface, 0});
        }
    }
    if (batches.empty()) return nullptr;
    auto model = std::make_shared<ModelAsset>();
    model->name = name;
    const auto add = [&](const std::string& partName, MeshData& mesh, const Color& color, float emissive, Surface surface, TextureId bake, TextureId texture) {
        Vec3f low = mesh.vertices[0].position, high = low;
        for (const MeshVertex& v : mesh.vertices) {
            low = {std::min(low.x, v.position.x), std::min(low.y, v.position.y), std::min(low.z, v.position.z)};
            high = {std::max(high.x, v.position.x), std::max(high.y, v.position.y), std::max(high.z, v.position.z)};
        }
        const Vec3f center = (low + high) * 0.5f;
        for (MeshVertex& v : mesh.vertices) v.position = v.position - center;
        ModelPart p;
        p.name = partName;
        p.mesh = upload(mesh);
        p.position = center;
        p.extent = (high - low) * 0.5f;
        p.radius = MeshRadius(mesh);
        p.color = color;
        p.emissive = std::min(emissive * kEmissiveScale, kEmissiveMaximum);
        if (texture)
            p.texture = texture;
        else if (surfaces)
            p.texture = (*surfaces)[static_cast<std::size_t>(surface)];
        p.bake = bake;
        model->parts.push_back(std::move(p));
    };
    int index = 0;
    for (Batch& b : batches) add("interior_" + std::to_string(index++), b.mesh, b.color, b.emissive, b.surface, b.bake, b.texture);
    for (auto& [lampName, mesh, color, glow] : lamps) add(lampName, mesh, color, glow, Surface::Plain, 0, 0);
    return model;
}

void LoadInteriorModules(GameAssets& assets, const std::string& folder, std::string* log, const std::function<TextureId(const std::string&)>& texture) {
    std::error_code ignored;
    // El tripulante organico de Blender (assets/modelos/avatar): sin el, los tripulantes son de cajas.
    if (const std::string avatar = folder + "avatar.bin"; std::filesystem::exists(avatar, ignored)) {
        auto rig = std::make_shared<AvatarRig>();
        std::string error;
        if (LoadAvatarRig(avatar, *rig, &error)) {
            if (!error.empty() && log) *log += error + "\n";  // rig.bin roto o que no casa: el cuerpo sigue, sin piel
            // Las imagenes de los peinados; sin quien las cargue (las pruebas), las piezas van lisas.
            for (AvatarRigPart& part : rig->parts) {
                if (!texture || part.image.empty()) continue;
                part.texture = texture(folder + part.image);
                if (!part.texture && log) *log += "No se pudo cargar " + folder + part.image + "\n";
            }
            // La imagen de los pezones masculinos; sin ella (o sin quien la cargue) no se pintan.
            if (texture) {
                const TextureId areola = texture(folder + "piel/areola.png");
                if (areola != kNoTexture) rig->nippleTexture = areola;
                else if (log) *log += "No se pudo cargar " + folder + "piel/areola.png\n";
            }
            SetAvatarRig(rig);
        } else if (log) {
            *log += "No se pudo cargar el tripulante: " + error + "\n";
        }
    } else if (log) {
        *log += "Sin " + avatar + ": los tripulantes se dibujan con cajas.\n";
    }
    if (const std::string bridge = folder + "puente.gltf"; std::filesystem::exists(bridge, ignored)) {
        auto asset = std::make_shared<BridgeAsset>();
        std::string error;
        if (LoadGltf(bridge, asset->parts, &error) && !asset->parts.empty()) {
            assets.bridge = asset;
            // El recorrido al anillo (recorrido_casco.gltf, Recorrido.h): en los mismos ejes, va con el puente.
            if (const std::string route = folder + "recorrido_casco.gltf"; std::filesystem::exists(route, ignored)) {
                std::vector<ImportedPart> parts;
                std::string routeError;
                if (LoadGltf(route, parts, &routeError))
                    for (ImportedPart& part : parts) asset->parts.push_back(std::move(part));
                else if (log)
                    *log += "No se pudo cargar el recorrido del casco: " + routeError + "\n";
            }
        }
        else if (log)
            *log += "No se pudo cargar el puente: " + error + "\n";
    } else if (log) {
        *log += "Sin " + bridge + ": el puente se dibuja con las piezas de codigo.\n";
    }
    if (const std::string flat = folder + "apartamento.gltf"; std::filesystem::exists(flat, ignored)) {
        auto asset = std::make_shared<ApartmentAsset>();
        std::string error;
        if (LoadGltf(flat, asset->parts, &error) && !asset->parts.empty()) {
            // El vestibulo del anillo con las puertas de los apartamentos (galeria_anillo.gltf, Recorrido.h): en los
            // ejes del apartamento, va con el.
            if (const std::string gallery = folder + "galeria_anillo.gltf"; std::filesystem::exists(gallery, ignored)) {
                std::vector<ImportedPart> parts;
                std::string galleryError;
                if (LoadGltf(gallery, parts, &galleryError))
                    for (ImportedPart& part : parts) asset->parts.push_back(std::move(part));
                else if (log)
                    *log += "No se pudo cargar el vestibulo del anillo: " + galleryError + "\n";
            }
            if (texture)
                for (const ImportedPart& part : asset->parts)
                    if (!part.texturePath.empty() && !asset->textures.count(part.texturePath)) asset->textures[part.texturePath] = texture(part.texturePath);
            assets.apartment = asset;
        } else if (log) {
            *log += "No se pudo cargar el apartamento: " + error + "\n";
        }
    }
    const std::string path = folder + "interior.gltf";
    if (!std::filesystem::exists(path, ignored)) {
        if (log) *log += "Sin " + path + ": el interior de las naves se dibuja con cajas.\n";
        return;
    }
    auto parts = std::make_shared<std::vector<ImportedPart>>();
    std::string error;
    if (!LoadGltf(path, *parts, &error) || parts->empty()) {
        if (log) *log += "No se pudo cargar el interior: " + error + "\n";
        return;
    }
    assets.interior = parts;
}

namespace {

// Una persona en el origen, mirando a +Z. Todo se mide para 1,80 m y luego se escala a su altura; la complexion
// ensancha o estrecha el tronco y los miembros. Sentada, el cuerpo baja hasta que la cadera queda a 0,55 m y las
// piernas se doblan: muslos hacia delante y espinillas al suelo.
// De pie y con el modelo de Blender cargado: cada pieza con sus formas mezcladas y su color.
constexpr float kHairLift = 1.5f;
constexpr float kFurTextureLift = 1.30f;  // la textura de hebras oscurece de media (~0,75): el color se aviva para compensar

// Un punto sobre la piel: en que triangulo cae y con que pesos (para sacar de sus vertices lo que haga falta).
struct SkinSpot {
    std::uint32_t corner[3];
    float weight[3];
    float gap = 0.0f;  // la separacion que pidio (ScatterOnSkin)
    Vec3f position, normal;
    template <typename F>
    float Mix(const F& of) const {
        return of(corner[0]) * weight[0] + of(corner[1]) * weight[1] + of(corner[2]) * weight[2];
    }
};

// Reparte puntos sobre la malla con un disco de Poisson: al azar, pero ninguno a menos de su separacion de otro (la media de
// las dos). Asi no hay montones ni calvas, que con puntos sueltos al azar (o en los vertices, que se juntan donde la malla es
// mas fina) se veian como un desorden. spacing: separacion en ese punto, en m; 0 o menos, ahi no va ninguno. maxSpacing: la
// mayor que puede dar. Mismo seed, mismos puntos.
std::vector<SkinSpot> ScatterOnSkin(const MeshData& mesh, const std::function<float(const SkinSpot&)>& spacing, float maxSpacing, std::uint32_t seed,
                                    const std::function<bool(std::uint32_t, std::uint32_t, std::uint32_t)>& skip) {
    const auto rnd = [&]() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return static_cast<float>(seed & 0xFFFFFF) / 16777216.0f; };
    const auto spotAt = [&](std::uint32_t a, std::uint32_t b, std::uint32_t c, float r1, float r2) {
        const float s = std::sqrt(r1);  // reparto uniforme en el triangulo
        SkinSpot p{{a, b, c}, {1.0f - s, s * (1.0f - r2), s * r2}, 0.0f, {}, {}};
        const MeshVertex &va = mesh.vertices[a], &vb = mesh.vertices[b], &vc = mesh.vertices[c];
        p.position = va.position * p.weight[0] + vb.position * p.weight[1] + vc.position * p.weight[2];
        p.normal = Normalize(va.normal * p.weight[0] + vb.normal * p.weight[1] + vc.normal * p.weight[2]);
        return p;
    };
    // Candidatos: unos 2,5 por cada disco que cabe en el triangulo (con la separacion de su centro).
    std::vector<std::pair<SkinSpot, float>> candidates;
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const std::uint32_t a = mesh.indices[i], b = mesh.indices[i + 1], c = mesh.indices[i + 2];
        if (skip(a, b, c)) continue;
        const float area = 0.5f * Length(Cross(mesh.vertices[b].position - mesh.vertices[a].position, mesh.vertices[c].position - mesh.vertices[a].position));
        const float gap = spacing(spotAt(a, b, c, 0.444f, 0.5f));
        if (gap <= 0.0f || area <= 0.0f) continue;
        const float expected = 2.5f * area / (gap * gap);
        const int count = static_cast<int>(expected) + (rnd() < expected - std::floor(expected) ? 1 : 0);
        for (int k = 0; k < count; ++k) {
            SkinSpot p = spotAt(a, b, c, rnd(), rnd());
            if (const float g = spacing(p); g > 0.0f) candidates.emplace_back(p, g);
        }
    }
    for (std::size_t i = candidates.size(); i > 1; --i) std::swap(candidates[i - 1], candidates[static_cast<std::size_t>(rnd() * static_cast<float>(i)) % i]);
    // Rejilla de casillas de la mayor separacion: basta mirar las 27 de alrededor.
    const float cell = std::max(maxSpacing, 1e-4f);
    std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> grid;
    const auto keyOf = [&](int x, int y, int z) { return (static_cast<std::uint64_t>(x + 1048576) << 42) | (static_cast<std::uint64_t>(y + 1048576) << 21) | static_cast<std::uint64_t>(z + 1048576); };
    std::vector<SkinSpot> kept;
    std::vector<float> keptGap;
    for (const auto& [p, gap] : candidates) {
        const int cx = static_cast<int>(std::floor(p.position.x / cell)), cy = static_cast<int>(std::floor(p.position.y / cell)), cz = static_cast<int>(std::floor(p.position.z / cell));
        bool free = true;
        for (int dz = -1; dz <= 1 && free; ++dz)
            for (int dy = -1; dy <= 1 && free; ++dy)
                for (int dx = -1; dx <= 1 && free; ++dx) {
                    const auto found = grid.find(keyOf(cx + dx, cy + dy, cz + dz));
                    if (found == grid.end()) continue;
                    for (const std::uint32_t k : found->second) {
                        const float need = 0.5f * (gap + keptGap[k]);
                        const Vec3f d = kept[k].position - p.position;
                        if (Dot(d, d) < need * need) { free = false; break; }
                    }
                }
        if (!free) continue;
        grid[keyOf(cx, cy, cz)].push_back(static_cast<std::uint32_t>(kept.size()));
        kept.push_back(p);
        kept.back().gap = gap;
        keptGap.push_back(gap);
    }
    return kept;
}

// Las zonas de pelo largo del felino, por encima del mapa de forma (que hoy esta plano, R = 0,5 en todo; cuando se pinte en
// Blender, mandan los dos multiplicados): cuanto se alarga el pelo en ese punto (1 = igual). at: en la figura de 1,80 (m;
// -Y es arriba, +Z delante). Melena en la nuca y lo alto de la espalda (hasta 2,2 veces) y gola en el pecho alto (hasta 1,9),
// con bordes suaves de varios centimetros: un pelaje real no cambia de largo de golpe.
float FelineLongFur(const Vec3f& at) {
    const auto smooth = [](float e0, float e1, float x) {
        const float u = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
        return u * u * (3.0f - 2.0f * u);
    };
    const float h = -at.y, side = std::fabs(at.x);
    const float mane = smooth(1.28f, 1.40f, h) * (1.0f - smooth(1.56f, 1.64f, h)) * smooth(0.02f, -0.06f, at.z) * (1.0f - smooth(0.14f, 0.22f, side));
    const float ruff = smooth(1.20f, 1.30f, h) * (1.0f - smooth(1.46f, 1.54f, h)) * smooth(-0.02f, 0.06f, at.z) * (1.0f - smooth(0.10f, 0.18f, side));
    return 1.0f + 1.2f * mane + 0.9f * ruff;
}

// Las patillas del felino (0 a 1): el pelo de la mejilla, mas denso y largo, como el de un gato real. Anatomia: nace bajo y
// detras del ojo, por delante de la oreja, y baja en curva hacia la mandibula y el cuello: cuanto mas atras, mas abajo (la
// banda sigue la linea de la mandibula, no una franja horizontal). Se desvanece sin cortes: hacia el hocico (el bigote lo
// lleva corto), hacia la frente y la oreja, hacia la barbilla y hacia lo alto de la cabeza, y solo cuenta por los lados de la
// cara (la normal mira de lado). top, bottom, zMin y zMax: la caja de la pieza de la cabeza (-Y arriba, +Z el hocico).
// La subida del largo desde la superficie: la curva exponencial 4^x, normalizada a 0..1 ((4^x - 1) / 3). Arranca casi plana,
// pegada a la textura de las capas, y se empina hacia el centro de la patilla: sin escalon ni rampa recta.
float ExpRise(float x) { return (std::pow(4.0f, std::clamp(x, 0.0f, 1.0f)) - 1.0f) / 3.0f; }

// widen (0 a 1): ensancha todos los bordes hacia fuera (con 1, unos 4 cm mas): la corona de mechones cortos que rodea a las
// patillas y oculta la base de los largos.
float CheekRuff(const Vec3f& at, const Vec3f& normal, float top, float bottom, float zMin, float zMax, float widen = 0.0f) {
    const auto smooth = [](float e0, float e1, float x) {
        const float u = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
        return u * u * (3.0f - 2.0f * u);
    };
    const float y = (at.y - top) / std::max(bottom - top, 1e-6f);   // 0 arriba, 1 la barbilla
    const float z = (at.z - zMin) / std::max(zMax - zMin, 1e-6f);   // 0 la nuca, 1 el hocico
    const float curved = y - 0.16f * (0.72f - z);                   // hacia atras, la banda baja
    const float band = smooth(0.40f - 0.08f * widen, 0.54f, curved) * (1.0f - smooth(0.78f, 0.96f + 0.10f * widen, curved));
    const float along = smooth(0.14f - 0.08f * widen, 0.34f, z) * (1.0f - smooth(0.62f, 0.84f + 0.08f * widen, z));
    const float side = smooth(0.30f - 0.14f * widen, 0.62f, std::fabs(normal.x));
    return band * along * side;
}

// La forma de un mechon: lo que decide AddFurTufts al azar (o el editor de tarjetas a mano) y EmitTuft convierte en malla.
struct TuftShape {
    SkinSpot spot;                          // donde nace (su normal y su UV son las de la piel)
    Vec3f flow;                             // hacia donde va el pelo, ya sobre el plano de la piel y unitario
    float length = 0.03f, width = 0.02f;    // m
    float skinLength = 0.03f;               // el largo del pelo ahi (la raiz nace algo por debajo de la piel)
    float rise0 = 1.0f, rise1 = 0.3f;       // rad: al salir y en la punta
    float sag = 0.1f, bulge = 0.2f;         // caida por su peso, en largos; abombado de lado a lado
    float slot = 0.0f, slot2 = 1.0f;        // variante de la imagen para la tumbada y para la de pie
};

// Un mechon: la tarjeta tumbada y la de pie, cruzadas (ver AddFurTufts).
void EmitTuft(MeshData& out, const MeshData& base, const TuftShape& t) {
    constexpr int kRows = 4, kAcross = 3, kSteps = 12;
    const SkinSpot& p = t.spot;
    const Vec3f n = p.normal, flow = t.flow;
    const Vec3f side = Normalize(Cross(n, flow));
    const float cardLength = t.length, width = t.width, l = t.skinLength, rise0 = t.rise0, rise1 = t.rise1, sag = t.sag, bulge = t.bulge, slot = t.slot;
    const float ru = p.Mix([&](std::uint32_t m) { return base.vertices[m].u; }), rv = p.Mix([&](std::uint32_t m) { return base.vertices[m].v; });
    // La UV de la piel bajo cada vertice (para el color de su zona): la de la raiz mas lo que se aparta sobre el plano del
    // triangulo, por como cambia la UV en el. Con la de la raiz para todo el mechon, los que nacen en una raya oscura
    // llevaban su color 3 cm aguas abajo, sobre lo claro, y la raya se rompia en puntos gruesos de otro tono.
    const MeshVertex &ca = base.vertices[p.corner[0]], &cb = base.vertices[p.corner[1]], &cc = base.vertices[p.corner[2]];
    const Vec3f e1 = cb.position - ca.position, e2 = cc.position - ca.position;
    const float g11 = Dot(e1, e1), g12 = Dot(e1, e2), g22 = Dot(e2, e2), gram = g11 * g22 - g12 * g12;
    const auto skinUv = [&](const Vec3f& at, float& u2, float& v2) {
        u2 = ru, v2 = rv;
        if (gram <= 1e-14f) return;
        const Vec3f d = at - p.position;
        const float d1 = Dot(d, e1), d2 = Dot(d, e2);
        const float a = (d1 * g22 - d2 * g12) / gram, b = (d2 * g11 - d1 * g12) / gram;
        u2 += a * (cb.u - ca.u) + b * (cc.u - ca.u);
        v2 += a * (cb.v - ca.v) + b * (cc.v - ca.v);
    };
    // La curva del eje: se integra la direccion, que pasa de rise0 a rise1 grados sobre la piel.
    Vec3f spine[kRows], tangent[kRows];
    Vec3f at = p.position - flow * (0.12f * cardLength) - n * (0.15f * l);
    int row = 0;
    for (int k = 0; k <= kSteps; ++k) {
        const float u = static_cast<float>(k) / kSteps;
        const float rise = rise0 + (rise1 - rise0) * u;
        Vec3f dir = flow * std::cos(rise) + n * std::sin(rise) + Vec3f{0.0f, sag * u, 0.0f};  // +Y es abajo
        dir = Normalize(dir);
        if (k * (kRows - 1) == row * kSteps) spine[row] = at, tangent[row] = dir, ++row;
        at = at + dir * (cardLength / kSteps);
    }
    const std::uint32_t first = static_cast<std::uint32_t>(out.vertices.size());
    for (int r = 0; r < kRows; ++r) {
        const float u = static_cast<float>(r) / (kRows - 1);
        const Vec3f up = Normalize(Cross(tangent[r], side));  // la cara del mechon, hacia fuera
        const float w = width * (1.0f - 0.35f * u);
        for (int e = 0; e < kAcross; ++e) {
            const float x = static_cast<float>(e) - 1.0f;
            MeshVertex v;
            v.position = spine[r] + side * (0.5f * w * x) + up * (bulge * w * (1.0f - x * x));
            v.normal = Normalize(n * (1.0f - 0.35f * u) + up * (0.35f * u) + side * (0.40f * x));
            v.u = (slot + 0.03f + 0.94f * 0.5f * (x + 1.0f)) / static_cast<float>(kFurCardVariants);
            v.v = u * 0.985f;
            skinUv(v.position, v.u2, v.v2);
            out.vertices.push_back(v);
        }
    }
    for (int r = 0; r + 1 < kRows; ++r)
        for (int e = 0; e + 1 < kAcross; ++e) {
            // De cara hacia fuera (la cara de delante es la que mira a la normal: si no, se sombrea como vista por detras).
            const std::uint32_t a = first + static_cast<std::uint32_t>(r * kAcross + e);
            for (const std::uint32_t k : {a, a + kAcross, a + 1u, a + 1u, a + kAcross, a + kAcross + 1u}) out.indices.push_back(k);
        }
    // La tarjeta de pie: la misma imagen, en el plano del eje y la normal (en cruz con la tumbada) y casi toda por fuera de
    // ella. En la silueta la tumbada se ve de canto (su ancho apunta a la camara) y el contorno era el de la malla, liso;
    // esta se ve de cara justo ahi y el pelo sobresale. De frente es la que queda de canto y mesh.hlsl la desvanece. Las
    // dos caras, con la normal de la piel (por detras no se oscurece: se ilumina como el pelaje de debajo).
    const std::uint32_t standing = static_cast<std::uint32_t>(out.vertices.size());
    const float slot2 = t.slot2;
    for (int r = 0; r < kRows; ++r) {
        const float u = static_cast<float>(r) / (kRows - 1);
        const Vec3f up = Normalize(Cross(tangent[r], side));
        const float w = width * (1.0f - 0.35f * u);
        for (int e = 0; e < kAcross; ++e) {
            const float x = static_cast<float>(e) - 1.0f;
            MeshVertex v;
            // Del eje hasta 1,15 anchos por fuera, con el centro de la imagen (donde se juntan los pelos) a 0,55: con el
            // centro en el eje, lo que sobresalia era el borde de la imagen, casi transparente.
            v.position = spine[r] + up * (w * (0.55f + 0.60f * x));
            v.normal = Normalize(n * (1.0f - 0.35f * u) + up * (0.35f * u + 0.25f * x));
            v.u = (slot2 + 0.03f + 0.94f * 0.5f * (x + 1.0f)) / static_cast<float>(kFurCardVariants);
            v.v = u * 0.985f;
            skinUv(v.position, v.u2, v.v2);
            out.vertices.push_back(v);
        }
    }
    for (int r = 0; r + 1 < kRows; ++r)
        for (int e = 0; e + 1 < kAcross; ++e) {
            const std::uint32_t a = standing + static_cast<std::uint32_t>(r * kAcross + e);
            for (const std::uint32_t k : {a, a + kAcross, a + 1u, a + 1u, a + kAcross, a + kAcross + 1u, a, a + 1u, a + kAcross, a + 1u, a + kAcross + 1u, a + kAcross})
                out.indices.push_back(k);
        }
}

// El punto de la piel mas cercano a at, entre las mallas dadas: en que pieza, y su triangulo y pesos (para la normal y la UV).
bool NearestSkinSpot(const std::vector<const MeshData*>& skins, const Vec3f& at, std::size_t& piece, SkinSpot& spot) {
    float best2 = std::numeric_limits<float>::max();
    bool found = false;
    for (std::size_t m = 0; m < skins.size(); ++m) {
        const MeshData& mesh = *skins[m];
        for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
            const std::uint32_t ia = mesh.indices[i], ib = mesh.indices[i + 1], ic = mesh.indices[i + 2];
            const Vec3f &a = mesh.vertices[ia].position, &b = mesh.vertices[ib].position, &c = mesh.vertices[ic].position;
            // Descarte barato: un triangulo de la piel no pasa de unos 8 cm.
            const Vec3f d0 = at - a;
            const float far2 = Dot(d0, d0);
            if (found) {
                const float reach = std::sqrt(best2) + 0.08f;
                if (far2 > reach * reach) continue;
            }
            // Punto mas cercano de un triangulo (Ericson, Real-Time Collision Detection 5.1.5), en pesos.
            const Vec3f ab = b - a, ac = c - a;
            const float d1 = Dot(ab, d0), d2 = Dot(ac, d0);
            float wa, wb, wc;
            const Vec3f bp = at - b, cp = at - c;
            const float d3 = Dot(ab, bp), d4 = Dot(ac, bp), d5 = Dot(ab, cp), d6 = Dot(ac, cp);
            const float vc = d1 * d4 - d3 * d2, vb = d5 * d2 - d1 * d6, va = d3 * d6 - d5 * d4;
            if (d1 <= 0.0f && d2 <= 0.0f) wa = 1.0f, wb = 0.0f, wc = 0.0f;
            else if (d3 >= 0.0f && d4 <= d3) wa = 0.0f, wb = 1.0f, wc = 0.0f;
            else if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) { const float v = d1 / (d1 - d3); wa = 1.0f - v, wb = v, wc = 0.0f; }
            else if (d6 >= 0.0f && d5 <= d6) wa = 0.0f, wb = 0.0f, wc = 1.0f;
            else if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) { const float w = d2 / (d2 - d6); wa = 1.0f - w, wb = 0.0f, wc = w; }
            else if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) { const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6)); wa = 0.0f, wb = 1.0f - w, wc = w; }
            else {
                const float denom = 1.0f / (va + vb + vc);
                wb = vb * denom, wc = vc * denom, wa = 1.0f - wb - wc;
            }
            const Vec3f q = a * wa + b * wb + c * wc;
            const Vec3f dq = at - q;
            const float dist2 = Dot(dq, dq);
            if (dist2 >= best2) continue;
            best2 = dist2;
            found = true;
            piece = m;
            spot = SkinSpot{{ia, ib, ic}, {wa, wb, wc}, 0.0f, q, Normalize(mesh.vertices[ia].normal * wa + mesh.vertices[ib].normal * wb + mesh.vertices[ic].normal * wc)};
        }
    }
    return found;
}

// Un mechon con forma organica (los detallados de mejillas y pelo largo, y las tarjetas del editor): el de EmitTuft, pero
// con mas filas y su eje curvado en el espacio. Ademas de subir, tumbarse y caer, gira hacia un lado (curl, en C), hace un
// vaiven en S (wave), tuerce su cara sobre el eje (twist) y levanta la punta al final (flick), como los mechones de las
// peliculas de animacion. El ancho de la malla baja hacia la punta (taper) y de lado a lado va abombado (bulge). Tambien en
// cruz con una tarjeta de pie, para la silueta. variants: cuantas variantes tiene la imagen (la de mechones o la de detallados).
struct LockShape {
    TuftShape base;
    float curl = 0.0f, wave = 0.0f, twist = 0.0f, flick = 0.0f;  // rad
    float taper = 0.5f;
    int variants = kFurCardVariants;
};

void EmitLock(MeshData& out, const MeshData& skin, const LockShape& shape) {
    constexpr int kRows = 9, kAcross = 5, kSteps = 32;
    const TuftShape& t = shape.base;
    const SkinSpot& p = t.spot;
    const Vec3f n = p.normal, flow = t.flow;
    const Vec3f side0 = Normalize(Cross(n, flow));
    const float length = t.length, width = t.width;
    const float ru = p.Mix([&](std::uint32_t m) { return skin.vertices[m].u; }), rv = p.Mix([&](std::uint32_t m) { return skin.vertices[m].v; });
    const MeshVertex &ca = skin.vertices[p.corner[0]], &cb = skin.vertices[p.corner[1]], &cc = skin.vertices[p.corner[2]];
    const Vec3f e1 = cb.position - ca.position, e2 = cc.position - ca.position;
    const float g11 = Dot(e1, e1), g12 = Dot(e1, e2), g22 = Dot(e2, e2), gram = g11 * g22 - g12 * g12;
    const auto skinUv = [&](const Vec3f& at, float& u2, float& v2) {
        u2 = ru, v2 = rv;
        if (gram <= 1e-14f) return;
        const Vec3f d = at - p.position;
        const float d1 = Dot(d, e1), d2 = Dot(d, e2);
        const float a = (d1 * g22 - d2 * g12) / gram, b = (d2 * g11 - d1 * g12) / gram;
        u2 += a * (cb.u - ca.u) + b * (cc.u - ca.u);
        v2 += a * (cb.v - ca.v) + b * (cc.v - ca.v);
    };
    const auto smooth = [](float e0, float e1v, float x) {
        const float u = std::clamp((x - e0) / (e1v - e0), 0.0f, 1.0f);
        return u * u * (3.0f - 2.0f * u);
    };
    // El eje: en cada paso, la direccion sobre la piel gira (curl y S) y se levanta (subida, tumbado y punta vuelta), y cae por su peso.
    Vec3f spine[kRows], tangent[kRows], across[kRows];
    Vec3f at = p.position - flow * (0.10f * length) - n * (0.15f * t.skinLength);
    int row = 0;
    for (int k = 0; k <= kSteps; ++k) {
        const float u = static_cast<float>(k) / kSteps;
        const float yaw = shape.curl * u + shape.wave * std::sin(6.2832f * u);
        const float rise = t.rise0 + (t.rise1 - t.rise0) * u + shape.flick * smooth(0.50f, 1.0f, u);
        const Vec3f ahead = flow * std::cos(yaw) + side0 * std::sin(yaw);
        const Vec3f dir = Normalize(ahead * std::cos(rise) + n * std::sin(rise) + Vec3f{0.0f, t.sag * u, 0.0f});  // +Y es abajo
        if (k * (kRows - 1) == row * kSteps) {
            // De lado a lado: el lado que gira con la curva, recto respecto al eje y torcido sobre el (twist).
            Vec3f s = side0 * std::cos(yaw) - flow * std::sin(yaw);
            s = Normalize(s - dir * Dot(s, dir));
            const float tw = shape.twist * u;
            s = Normalize(s * std::cos(tw) + Cross(dir, s) * std::sin(tw));
            spine[row] = at, tangent[row] = dir, across[row] = s, ++row;
        }
        at = at + dir * (length / kSteps);
        // Por encima de lo hondo de las capas: pasada la raiz, el eje no baja de 1/4 del largo del pelo (hasta 1 cm), y se
        // eleva paso a paso, sin codos. Tumbado dentro de las capas, cada una lo cortaba y solo asomaba a franjas (rayas
        // oscuras sobre la mejilla); con 2/3 y sin tope, en el pelo largo quedaban losas por fuera.
        const float next = static_cast<float>(k + 1) / kSteps;
        const float above = Dot(at - p.position, n), floorAt = std::min(0.25f * t.skinLength, 0.010f) * std::min(next / 0.25f, 1.0f);
        if (above < floorAt) at = at + n * (floorAt - above);
    }
    // La direccion de cada fila, la del eje ya elevado (con la de antes de elevarlo, la cara del mechon quedaba torcida).
    for (int r = 0; r < kRows; ++r) {
        const Vec3f d = spine[std::min(r + 1, kRows - 1)] - spine[std::max(r - 1, 0)];
        if (Length(d) > 1e-6f) {
            tangent[r] = Normalize(d);
            across[r] = Normalize(across[r] - tangent[r] * Dot(across[r], tangent[r]));
        }
    }
    // El ancho: algo mas ancho hacia un tercio y estrecho en la punta (la imagen ya acaba en punta: la malla, menos).
    const auto widthAt = [&](float u) { return width * (0.85f + 0.15f * std::sin(1.5708f * std::min(u / 0.3f, 1.0f))) * (1.0f - 0.70f * shape.taper * std::pow(u, 1.3f)); };
    const float cols = static_cast<float>(shape.variants);
    const auto emitCard = [&](bool standing, float slot) {
        const std::uint32_t first = static_cast<std::uint32_t>(out.vertices.size());
        for (int r = 0; r < kRows; ++r) {
            const float u = static_cast<float>(r) / (kRows - 1);
            const Vec3f s = across[r];
            const Vec3f up = Normalize(Cross(tangent[r], s));  // la cara del mechon, hacia fuera
            const float w = widthAt(u) * (standing ? 0.80f : 1.0f);
            for (int e = 0; e < kAcross; ++e) {
                const float x = static_cast<float>(e) / (kAcross - 1) * 2.0f - 1.0f;
                MeshVertex v;
                if (standing) {
                    // Poco por encima del eje (hasta 0,6 anchos): con 1,05, en los anchos sobresalia 4 cm y parecia flotar.
                    v.position = spine[r] + up * (w * (0.25f + 0.35f * x));
                    v.normal = Normalize(n * (1.0f - 0.35f * u) + up * (0.35f * u + 0.25f * x));
                } else {
                    v.position = spine[r] + s * (0.5f * w * x) + up * (t.bulge * w * (1.0f - x * x));
                    v.normal = Normalize(n * (1.0f - 0.28f * u) + up * (0.28f * u) + s * (0.14f * x));  // casi la de la piel: se ilumina como el pelaje de debajo, sin bandas
                }
                v.u = (slot + 0.02f + 0.96f * 0.5f * (x + 1.0f)) / cols;
                v.v = u * 0.985f;
                skinUv(v.position, v.u2, v.v2);
                out.vertices.push_back(v);
            }
        }
        for (int r = 0; r + 1 < kRows; ++r)
            for (int e = 0; e + 1 < kAcross; ++e) {
                const std::uint32_t a = first + static_cast<std::uint32_t>(r * kAcross + e);
                for (const std::uint32_t k : {a, a + kAcross, a + 1u, a + 1u, a + kAcross, a + kAcross + 1u}) out.indices.push_back(k);
                if (standing)  // de pie, a dos caras (con la normal de la piel: por detras no se oscurece)
                    for (const std::uint32_t k : {a, a + 1u, a + kAcross, a + 1u, a + kAcross + 1u, a + kAcross}) out.indices.push_back(k);
            }
    };
    emitCard(false, t.slot);
    emitCard(true, t.slot2);
}

// Un mechon 3D macizo (prototipo, AvatarFurSolid): la misma curva de crecimiento que EmitLock (sale de la piel, se tumba, cae
// por su peso, se curva), pero en vez de dos tarjetas con transparencia es un tubo opaco de seccion eliptica: ancho de lado a
// lado y aplanado (thickness, en anchos) hacia la piel, mas grueso hacia un cuarto de su largo y en punta al final. Opaco, lo
// tapa la profundidad y no hace falta ordenarlo ni dibujarlo dos veces. U va alrededor del tubo (la textura de surcos se
// repite) y V de la raiz a la punta, como en las tiras: mesh.hlsl le pone el brillo de hebra a lo largo de V.
void EmitSolidLock(MeshData& out, const MeshData& skin, const LockShape& shape, float thickness) {
    constexpr int kRows = 10, kSides = 8, kSteps = 36;  // kSteps, multiplo de kRows - 1 (cada fila cae en un paso)
    static_assert(kSteps % (kRows - 1) == 0);
    const TuftShape& t = shape.base;
    const SkinSpot& p = t.spot;
    const Vec3f n = p.normal, flow = t.flow;
    const Vec3f side0 = Normalize(Cross(n, flow));
    // Mas corto que la tarjeta (la imagen de la tarjeta solo llena dos tercios de su largo: macizo con el largo entero colgaba
    // como una cortina), algo mas levantado y menos caido: abombado, no lacio.
    // Estrecho (medio ancho de la tarjeta) y algo mas largo que su imagen: con el ancho entero y corto parecian plumas o escamas.
    const float length = 0.78f * t.length, width = 0.50f * t.width;
    const float ru = p.Mix([&](std::uint32_t m) { return skin.vertices[m].u; }), rv = p.Mix([&](std::uint32_t m) { return skin.vertices[m].v; });
    const MeshVertex &ca = skin.vertices[p.corner[0]], &cb = skin.vertices[p.corner[1]], &cc = skin.vertices[p.corner[2]];
    const Vec3f e1 = cb.position - ca.position, e2 = cc.position - ca.position;
    const float g11 = Dot(e1, e1), g12 = Dot(e1, e2), g22 = Dot(e2, e2), gram = g11 * g22 - g12 * g12;
    const auto skinUv = [&](const Vec3f& at, float& u2, float& v2) {
        u2 = ru, v2 = rv;
        if (gram <= 1e-14f) return;
        const Vec3f d = at - p.position;
        const float d1 = Dot(d, e1), d2 = Dot(d, e2);
        const float a = (d1 * g22 - d2 * g12) / gram, b = (d2 * g11 - d1 * g12) / gram;
        u2 += a * (cb.u - ca.u) + b * (cc.u - ca.u);
        v2 += a * (cb.v - ca.v) + b * (cc.v - ca.v);
    };
    const auto smooth = [](float e0, float e1v, float x) {
        const float u = std::clamp((x - e0) / (e1v - e0), 0.0f, 1.0f);
        return u * u * (3.0f - 2.0f * u);
    };
    const float rise0 = t.rise0 + 0.10f, rise1 = t.rise1 + 0.06f, sag = 0.55f * t.sag;
    Vec3f spine[kRows], tangent[kRows], across[kRows];
    Vec3f at = p.position - flow * (0.10f * length) - n * (0.15f * t.skinLength);
    int row = 0;
    for (int k = 0; k <= kSteps; ++k) {
        const float u = static_cast<float>(k) / kSteps;
        const float yaw = shape.curl * u + shape.wave * std::sin(6.2832f * u);
        const float rise = rise0 + (rise1 - rise0) * u + shape.flick * smooth(0.50f, 1.0f, u);
        const Vec3f ahead = flow * std::cos(yaw) + side0 * std::sin(yaw);
        const Vec3f dir = Normalize(ahead * std::cos(rise) + n * std::sin(rise) + Vec3f{0.0f, sag * u, 0.0f});  // +Y es abajo
        if (k * (kRows - 1) == row * kSteps) {
            Vec3f s = side0 * std::cos(yaw) - flow * std::sin(yaw);
            s = Normalize(s - dir * Dot(s, dir));
            const float tw = shape.twist * u;
            s = Normalize(s * std::cos(tw) + Cross(dir, s) * std::sin(tw));
            spine[row] = at, tangent[row] = dir, across[row] = s, ++row;
        }
        at = at + dir * (length / kSteps);
        // Como en EmitLock: pasada la raiz, el eje no se mete en lo hondo de las capas.
        const float next = static_cast<float>(k + 1) / kSteps;
        const float above = Dot(at - p.position, n), floorAt = std::min(0.25f * t.skinLength, 0.010f) * std::min(next / 0.25f, 1.0f);
        if (above < floorAt) at = at + n * (floorAt - above);
    }
    for (int r = 0; r < kRows; ++r) {
        const Vec3f d = spine[std::min(r + 1, kRows - 1)] - spine[std::max(r - 1, 0)];
        if (Length(d) > 1e-6f) {
            tangent[r] = Normalize(d);
            across[r] = Normalize(across[r] - tangent[r] * Dot(across[r], tangent[r]));
        }
    }
    // El ancho: nace estrecho (0,4: con la raiz ancha, cada mechon marcaba un borde de escama sobre el pelaje), crece hasta un
    // cuarto del largo y desde ahi se afila seguido hasta la punta (casi cero: la textura la abre en puntas). Afilado solo al
    // final, la punta salia redonda, como una pluma.
    const auto widthAt = [&](float u) {
        return width * (0.40f + 0.60f * smooth(0.0f, 0.25f, u)) * std::max(std::pow(std::max(1.0f - u, 0.0f), 0.75f), 0.04f);
    };
    const std::uint32_t first = static_cast<std::uint32_t>(out.vertices.size());
    for (int r = 0; r < kRows; ++r) {
        const float u = static_cast<float>(r) / (kRows - 1);
        const Vec3f s = across[r];
        const Vec3f up = Normalize(Cross(tangent[r], s));  // hacia fuera de la piel
        const float a = 0.5f * widthAt(u), b = std::max(a * thickness, 1e-5f);
        // El centro de la seccion algo por encima del eje: la cara de abajo va sobre el pelaje, no dentro.
        const Vec3f centre = spine[r] + up * (0.6f * b);
        for (int j = 0; j <= kSides; ++j) {
            const float ang = 6.2832f * static_cast<float>(j) / kSides;
            const float c = std::cos(ang), sn = std::sin(ang);
            MeshVertex v;
            v.position = centre + s * (c * a) + up * (sn * b);
            // La normal de la elipse, algo inclinada hacia la de la piel: se ilumina como un volumen de pelo, no como una manguera.
            v.normal = Normalize(Normalize(s * (c / std::max(a, 1e-5f)) + up * (sn / b)) * 0.45f + n * 0.55f);
            v.u = static_cast<float>(j) / kSides;
            v.v = u * 0.985f;
            // Todo el mechon lleva la UV de su raiz: el color de la piel de donde nace, con lo pintado ahi (marcas del mapa de
            // zonas), parejo de la raiz a la punta. Proyectando cada vertice, las marcas cercanas lo cruzaban a franjas.
            v.u2 = ru, v.v2 = rv;
            out.vertices.push_back(v);
        }
    }
    constexpr std::uint32_t ring = kSides + 1;
    for (int r = 0; r + 1 < kRows; ++r)
        for (int j = 0; j < kSides; ++j) {
            // De cara hacia fuera: (alrededor) x (a lo largo) apunta fuera del tubo.
            const std::uint32_t a = first + static_cast<std::uint32_t>(r) * ring + static_cast<std::uint32_t>(j);
            for (const std::uint32_t k : {a, a + 1u, a + ring, a + 1u, a + ring + 1u, a + ring}) out.indices.push_back(k);
        }
}

// Un grupo de mechones 3D (la topologia de crecimiento): el guia y, debajo y a sus lados, cuatro hijos mas finos (dos por
// lado: los de dentro casi tan largos, los de fuera mas cortos y abiertos), con algo de ese y su propia torsion. Primero los
// de fuera, luego los de dentro y el guia encima, como tejas: de atras hacia delante. Con dos hijos anchos el grupo se leia
// como una pluma; asi es un mechon de hebras gruesas que acaba en varias puntas. salt: su suerte, sin gastar la secuencia
// al azar del resto del pelaje.
void EmitSolidLockGroup(MeshData& out, const MeshData& skin, const LockShape& guide, std::uint32_t salt) {
    const auto hash = [&](std::uint32_t k) {
        std::uint32_t h = salt * 0x9E3779B9u ^ k * 0x85EBCA6Bu;
        h ^= h >> 15, h *= 0x2C1B3C6Du, h ^= h >> 12, h *= 0x297A2D39u, h ^= h >> 15;
        return static_cast<float>(h & 0xFFFFFF) / 16777216.0f;
    };
    const Vec3f n = guide.base.spot.normal;
    const Vec3f side = Normalize(Cross(n, guide.base.flow));
    struct Child { float offset, length, width, curl, rise; };
    static constexpr Child kChildren[4] = {
        {-0.62f, 0.66f, 0.60f, -0.24f, 0.86f}, {0.62f, 0.66f, 0.60f, 0.24f, 0.86f},  // los de fuera, debajo
        {-0.30f, 0.86f, 0.70f, -0.11f, 0.94f}, {0.30f, 0.86f, 0.70f, 0.11f, 0.94f},  // los de dentro
    };
    for (int k = 0; k < 4; ++k) {
        const Child& c = kChildren[k];
        LockShape child = guide;
        child.base.spot.position = guide.base.spot.position + side * (c.offset * guide.base.width) - guide.base.flow * (0.05f * guide.base.length);
        child.base.length = guide.base.length * c.length * (0.92f + 0.16f * hash(1u + k));
        child.base.width = guide.base.width * c.width * (0.90f + 0.20f * hash(5u + k));
        child.base.rise0 *= c.rise, child.base.rise1 *= c.rise;
        child.curl = guide.curl + c.curl * (0.8f + 0.4f * hash(9u + k));  // se abren hacia su lado
        child.wave = 0.06f * (hash(13u + k) - 0.5f);
        child.twist = 0.5f * (hash(17u + k) - 0.5f);
        child.flick = guide.flick * 0.8f;
        EmitSolidLock(out, skin, child, 0.75f);
    }
    EmitSolidLock(out, skin, guide, 0.70f);
}

// De una tarjeta del editor (FurCards.h) al mechon que EmitLock sabe hacer. scale: la altura del tripulante entre 1,80 m.
LockShape ManualLockShape(const FurCard& card, const SkinSpot& spot, float scale) {
    LockShape shape;
    TuftShape& t = shape.base;
    t.spot = spot;
    const Vec3f n = spot.normal;
    // Hacia abajo (+Y) sobre la piel; donde la piel mira casi arriba o abajo, hacia delante (+Z).
    Vec3f down = Vec3f{0.0f, 1.0f, 0.0f} - n * n.y;
    if (Length(down) < 0.2f) down = Vec3f{0.0f, 0.0f, 1.0f} - n * n.z;
    down = Normalize(down);
    const Vec3f across = Normalize(Cross(n, down));
    const float yaw = card.yaw * 3.14159265f / 180.0f;
    t.flow = Normalize(down * std::cos(yaw) + across * std::sin(yaw));
    t.length = card.length * scale;
    t.width = card.width * scale;
    t.skinLength = t.length / 1.3f;
    t.rise0 = 0.12f + 1.25f * card.lift;
    t.rise1 = 0.04f + 0.50f * card.lift;
    t.sag = 0.80f * card.sag;
    t.bulge = 0.03f + 0.40f * card.bulge;
    shape.variants = card.style == 1 ? kFurLockVariants : kFurCardVariants;
    const int pick = card.variant > 0 ? card.variant - 1 : card.id % shape.variants;
    t.slot = static_cast<float>(pick % shape.variants);
    t.slot2 = static_cast<float>((pick + 1 + card.id % 3) % shape.variants);
    shape.curl = 1.4f * card.curl;
    shape.wave = 0.6f * card.wave;
    shape.twist = 1.6f * card.twist;
    shape.flick = 1.4f * card.flick;
    shape.taper = card.taper;
    return shape;
}

// Mechones del pelaje (tarjetas tumbadas, como el pelaje de animales en los juegos): sobre las capas, un mechon pequeno de la
// imagen de mechones (MakeFurCardImage) en cada punto de un disco de Poisson (ScatterOnSkin), todos peinados a favor del pelo
// y solapados como tejas. Sale de la piel a unos 57 grados y se va tumbando hasta la punta (unos 20), y cae algo por su peso:
// de frente se ve el mechon con sus pelos claros marcando hacia donde va el pelo y, en la silueta, las puntas asoman
// (lo que las capas no hacian). La raiz nace algo antes y por debajo de la piel: no se ve donde empieza. De lado a lado va
// abombado (un mechon redondo) y la normal es casi la de la piel, redondeada: se ilumina como el pelaje de debajo y no como
// una placa. Cada uno con su largo, ancho y un giro pequeno al azar, pero sin salirse del peinado. Se dibujan de abajo arriba
// (a favor del pelo, primero el que queda debajo): la punta de cada uno tapa la raiz del siguiente.
// Solo donde el pelo pasa de 12 mm (en el corto bastan las capas). u: a lo ancho de una de las variantes de la imagen; v: de
// la raiz a la punta; la segunda UV, la de la piel donde nace (con mapa de zonas, su color; mesh.hlsl, tipo 4).
// length, density, face: por vertice (largo en m de la malla, 0 a 1, 0 a 1 de cara); flowAt: hacia donde va el pelo.
void AddFurTufts(MeshData& out, const MeshData& base, const std::vector<float>& length, const std::vector<float>& density, const std::vector<float>& face,
                 const std::function<Vec3f(const Vec3f& position, const Vec3f& normal)>& flowAt, std::uint32_t seed,
                 const std::function<bool(std::uint32_t, std::uint32_t, std::uint32_t)>& skip, MeshData* locks = nullptr, MeshData* solids = nullptr) {
    constexpr float kBodyLength = 0.015f, kMinLength = 0.028f,  // solo el pelo largo: en el corto, las tarjetas sueltas se veian como grano
                     kMaxTuft = 0.12f;
    constexpr float kLockFrom = 0.045f;  // desde este largo, mechon detallado con forma organica (si hay donde ponerlo: locks)
    // Ancho del mechon segun el largo del pelo (los largos, mas anchos) y separacion entre mechones: dos tercios de su ancho,
    // para que se solapen y no queden huecos en forma de cuna entre ellos (con la separacion igual al ancho se veia una red
    // de gotas iguales; con tres cuartos, el color de las capas asomaba entre mechones como puntos de otro tono).
    const auto widthFor = [](float l) { return std::clamp(0.75f * l, 0.011f, 0.040f); };  // con 0,6 l y de 9 a 20 mm, se veian pocos
    // Anchos muy distintos (de 0,55 a 1,8 veces, casi todos estrechos y algunos anchos): los anchos rellenan con pocas tarjetas
    // y los estrechos dan el detalle. El disco de Poisson les guarda sitio segun su ancho.
    constexpr float kMinWidth = 0.55f, kMaxWidth = 1.80f;
    // Pelaje cuidado (AvatarFurGroomed): anchos parejos (de 0,8 a 1,4 veces) y la variedad suave entre zonas (abajo).
    const bool groomed = AvatarFurGroomed();
    constexpr float kGapOverWidth = 0.60f;
    std::uint32_t s = seed * 2654435761u + 0x51ED270Bu;
    const auto rnd = [&]() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return static_cast<float>(s & 0xFFFFFF) / 16777216.0f; };
    const auto lengthAt = [&](const SkinSpot& p) { return p.Mix([&](std::uint32_t m) { return length[m]; }); };
    std::vector<SkinSpot> spots = ScatterOnSkin(
        base,
        [&](const SkinSpot& p) {
            const float l = lengthAt(p);
            if (l < kMinLength || p.Mix([&](std::uint32_t m) { return face[m]; }) > 0.4f) return 0.0f;
            if (rnd() > p.Mix([&](std::uint32_t m) { return density[m]; })) return 0.0f;  // donde hay menos pelo, menos mechones
            const float r = rnd();
            return widthFor(l) * (groomed ? 0.80f + 0.60f * r : kMinWidth + (kMaxWidth - kMinWidth) * r * r) * kGapOverWidth;
        },
        widthFor(1.0f) * kMaxWidth * kGapOverWidth, seed, skip);
    // De abajo arriba a favor del pelo: primero los que quedan aguas abajo.
    std::vector<std::pair<float, std::size_t>> order;
    order.reserve(spots.size());
    for (std::size_t i = 0; i < spots.size(); ++i) order.emplace_back(-Dot(spots[i].position, flowAt(spots[i].position, spots[i].normal)), i);
    std::sort(order.begin(), order.end());
    constexpr int kRows = 4, kAcross = 3;
    out.vertices.reserve(out.vertices.size() + spots.size() * kRows * kAcross * 2);
    // El azar de cada mechon. Con el pelaje cuidado manda un ruido suave en el espacio (celdas de unos 6 cm, mezcla
    // trilineal): los vecinos se parecen y giran, se alargan y se levantan juntos, como un pelaje peinado; queda un 20 % de
    // suerte propia para que no se vean clonados. Sin el, la suerte de siempre. Se gasta un numero al azar en los dos casos:
    // la secuencia (y los mechones largos, que la siguen) no cambia.
    const auto field = [](const Vec3f& at, std::uint32_t salt) {
        constexpr float kCell = 0.06f;
        const float fx = at.x / kCell, fy = at.y / kCell, fz = at.z / kCell;
        const int ix = static_cast<int>(std::floor(fx)), iy = static_cast<int>(std::floor(fy)), iz = static_cast<int>(std::floor(fz));
        const auto fade = [](float u) { return u * u * (3.0f - 2.0f * u); };
        const float ux = fade(fx - static_cast<float>(ix)), uy = fade(fy - static_cast<float>(iy)), uz = fade(fz - static_cast<float>(iz));
        const auto hash = [salt](int x, int y, int z) {
            std::uint32_t h = static_cast<std::uint32_t>(x) * 0x8DA6B343u ^ static_cast<std::uint32_t>(y) * 0xD8163841u ^ static_cast<std::uint32_t>(z) * 0xCB1AB31Fu ^ salt * 0x9E3779B9u;
            h ^= h >> 15, h *= 0x2C1B3C6Du, h ^= h >> 12, h *= 0x297A2D39u, h ^= h >> 15;
            return static_cast<float>(h & 0xFFFFFF) / 16777216.0f;
        };
        float v = 0.0f;
        for (int k = 0; k < 8; ++k) {
            const int dx = k & 1, dy = (k >> 1) & 1, dz = k >> 2;
            v += hash(ix + dx, iy + dy, iz + dz) * (dx ? ux : 1.0f - ux) * (dy ? uy : 1.0f - uy) * (dz ? uz : 1.0f - uz);
        }
        return v;  // 0 a 1
    };
    const auto pick = [&](const Vec3f& at, std::uint32_t salt) {
        const float r = rnd();
        return groomed ? 0.80f * field(at, salt + seed * 131u) + 0.20f * r : r;
    };
    for (const auto& [unused, index] : order) {
        const SkinSpot& p = spots[index];
        const Vec3f n = p.normal;
        Vec3f flow = flowAt(p.position, n);
        flow = flow - n * Dot(flow, n);
        if (Length(flow) < 1e-3f) continue;
        flow = Normalize(flow);
        const float l = lengthAt(p);
        const float longness = std::clamp(std::log2(l / kBodyLength) * 0.5f, 0.0f, 1.0f);
        Vec3f side = Normalize(Cross(n, flow));
        // Un giro pequeno sobre la piel (+-9 grados): peinado, pero no en filas de soldados.
        const float turn = (pick(p.position, 1u) - 0.5f) * (groomed ? 0.10f : 0.32f);  // cuidado: +-3 grados
        flow = Normalize(flow * std::cos(turn) + side * std::sin(turn));
        side = Normalize(Cross(n, flow));
        // Largos y anchos bien distintos: iguales, formaban una red. Hasta 8,5 cm, para las zonas de pelo largo (melena, gola,
        // cola); los largos van mas tumbados (abajo): de pie, en la axila colgaban hojas de 7 cm como carambanos.
        // Al borde del umbral (l cerca de 1,2 cm) nacen mas cortos (la mitad): sin esto, aparecian de golpe mechones enteros.
        const float onset = 0.5f + 0.5f * std::clamp((l - kMinLength) / 0.018f, 0.0f, 1.0f);
        const float longer = pick(p.position, 2u);
        const float cardLength = std::min(l * (groomed ? 0.95f + 0.20f * longer : 0.80f + 0.60f * longer) * onset, kMaxTuft);
        const float width = std::min(p.gap / kGapOverWidth, 1.3f * cardLength);  // el que le toco al repartir
        // rad: al salir (unos 57 grados) y en la punta (unos 20): mas tumbado, el contorno no abultaba nada. De 3,5 a 7,5 cm se
        // tumba hasta casi la mitad: un mechon largo cae sobre el pelaje, no sale de el.
        const float lying = std::clamp((cardLength - 0.035f) / 0.040f, 0.0f, 1.0f);
        const float rise0 = (1.00f + (groomed ? 0.06f : 0.15f) * (pick(p.position, 3u) - 0.5f)) * (1.0f - 0.45f * lying);
        const float rise1 = (groomed ? 0.33f + 0.05f * pick(p.position, 4u) : 0.30f + 0.12f * pick(p.position, 4u)) * (1.0f - 0.50f * lying);
        // Caida por su peso, en largos; los muy largos (patillas, melena) cuelgan mas: hasta un 80 % mas.
        const float heavy = pick(p.position, 5u);
        const float sag = (0.10f + 0.25f * longness) * (groomed ? 0.90f + 0.20f * heavy : 0.7f + 0.6f * heavy) * (1.0f + 0.8f * lying);
        const float round = pick(p.position, 6u);
        const float bulge = groomed ? 0.26f + 0.04f * round : 0.18f + 0.10f * round;  // cuidado: mas abombados, pomposos
        const float slot = static_cast<float>(static_cast<int>(rnd() * kFurCardVariants) % kFurCardVariants);
        const float slot2 = static_cast<float>((static_cast<int>(slot) + 1 + static_cast<int>(rnd() * 3.0f)) % kFurCardVariants);
        const TuftShape tuft{p, flow, cardLength, width, l, rise0, rise1, sag, bulge, slot, slot2};
        // Los largos (patillas, melena, gola: desde kLockFrom), con la imagen detallada y forma organica: se curvan hacia fuera
        // del centro del cuerpo, con algo de S y de torsion, y levantan la punta (mas cuanto mas largos). Rectos y tumbados,
        // los de 8 a 12 cm se veian como losas planas.
        if (locks && cardLength >= kLockFrom) {
            // Estilizados y ordenados, como un pelaje cuidado: todos los largos de una zona iguales, peinados justo a favor del
            // pelo (sin el giro al azar), de una punta, anchos y abombados (pomposos), con una curva suave hacia fuera y la
            // punta apenas vuelta. Con cada uno a su suerte (giro, largo, S, torsion, una a tres puntas) se veian desgrenados.
            // Se gastan los mismos numeros al azar que antes, para que los mechones cortos que vienen despues no cambien.
            const float pick = rnd();
            (void)rnd();  // la segunda variante
            const float outward = std::fabs(p.position.x) > 0.02f ? (p.position.x > 0.0f ? 1.0f : -1.0f) : (rnd() < 0.5f ? -1.0f : 1.0f);
            for (int k = 0; k < 5; ++k) (void)rnd();  // curva, S, torsion, punta y afinado de antes
            Vec3f combed = flowAt(p.position, n);
            combed = combed - n * Dot(combed, n);
            combed = Length(combed) > 1e-3f ? Normalize(combed) : flow;
            const Vec3f combedSide = Normalize(Cross(n, combed));
            LockShape lock;
            lock.base = tuft;
            lock.base.flow = combed;
            lock.base.length = std::min(l * 1.05f * onset, kMaxTuft);
            lock.base.width = widthFor(l) * 1.30f;
            lock.base.rise0 = 0.85f * (1.0f - 0.45f * lying);
            lock.base.rise1 = 0.29f * (1.0f - 0.50f * lying);
            lock.base.sag = (0.10f + 0.25f * longness) * (1.0f + 0.8f * lying);
            lock.base.bulge = 0.35f;
            lock.base.slot = pick < 0.5f ? 0.0f : 1.0f;  // las de una punta: las de dos y tres se veian desflecadas
            lock.base.slot2 = 1.0f - lock.base.slot;
            lock.variants = kFurLockVariants;
            const float toSide = Dot(combedSide, Vec3f{outward, 0.0f, 0.0f}) >= 0.0f ? 1.0f : -1.0f;
            lock.curl = toSide * 0.25f;
            lock.wave = 0.0f, lock.twist = 0.0f;
            lock.flick = 0.20f;
            lock.taper = 0.55f;
            if (AvatarFurTextured()) {
                // Sobre las capas de textura: acostados a favor del pelo, sin abrirse hacia fuera (eran hojas sueltas en la mejilla).
                lock.base.length = std::min(l * onset, kMaxTuft);
                lock.base.rise0 = 0.55f, lock.base.rise1 = 0.22f;
                lock.curl = toSide * 0.08f, lock.flick = 0.06f;
            }
            // Con mechones 3D, aqui no va ninguno: tienen su propio reparto parejo (abajo). Los numeros al azar ya se gastaron.
            if (solids) continue;
            EmitLock(*locks, base, lock);
            continue;
        }
        EmitTuft(out, base, tuft);
    }
    // Mechones 3D (prototipo): su propio disco de Poisson, con la separacion fija para cada largo de pelo (no la del reparto de
    // los cortos, de 0,55 a 1,8 veces el ancho: salian amontonados en unos sitios y ralos en otros), y sin suerte en su forma:
    // los de una zona, iguales y peinados a favor del pelo. Otra semilla y otro generador: los cortos no cambian.
    if (solids) {
        std::uint32_t s2 = seed * 0x9E3779B1u + 0x3C6EF372u;
        const auto rnd2 = [&]() { s2 ^= s2 << 13; s2 ^= s2 >> 17; s2 ^= s2 << 5; return static_cast<float>(s2 & 0xFFFFFF) / 16777216.0f; };
        const auto onsetFor = [](float l) { return 0.5f + 0.5f * std::clamp((l - kMinLength) / 0.018f, 0.0f, 1.0f); };
        const auto lockLength = [&](float l) { return std::min(l * 1.05f * onsetFor(l), kMaxTuft); };
        // Un grupo (guia y cuatro hijos) abarca unos 1,5 anchos de tarjeta, pero se afila: a 0,75 quedaban huecos de piel; a 0,5 se solapan.
        // Con hijos interpolados (AvatarFurInterpolated) las guias van mas separadas (1,3 anchos): el relleno lo ponen los hijos.
        const bool interpolated = AvatarFurInterpolated();
        const float solidGap = interpolated ? 1.30f : 0.50f;
        const auto lockRegion = [&](const SkinSpot& p, float gap, const std::function<float()>& dice) {
            const float l = lengthAt(p);
            if (lockLength(l) < kLockFrom || p.Mix([&](std::uint32_t m) { return face[m]; }) > 0.4f) return 0.0f;
            if (dice() > p.Mix([&](std::uint32_t m) { return density[m]; })) return 0.0f;
            return widthFor(l) * 1.30f * gap;
        };
        const std::vector<SkinSpot> guides = ScatterOnSkin(
            base, [&](const SkinSpot& p) { return lockRegion(p, solidGap, rnd2); }, widthFor(1.0f) * 1.30f * solidGap, seed ^ 0xA511E9B3u, skip);
        std::vector<LockShape> guideShapes;
        guideShapes.reserve(guides.size());
        for (std::size_t i = 0; i < guides.size(); ++i) {
            const SkinSpot& p = guides[i];
            const Vec3f n = p.normal;
            Vec3f combed = flowAt(p.position, n);
            combed = combed - n * Dot(combed, n);
            if (Length(combed) < 1e-3f) continue;
            combed = Normalize(combed);
            const float l = lengthAt(p), cardLength = lockLength(l);
            const float longness = std::clamp(std::log2(l / kBodyLength) * 0.5f, 0.0f, 1.0f);
            const float lying = std::clamp((cardLength - 0.035f) / 0.040f, 0.0f, 1.0f);
            const float outward = std::fabs(p.position.x) > 0.02f ? (p.position.x > 0.0f ? 1.0f : -1.0f) : (rnd2() < 0.5f ? -1.0f : 1.0f);
            LockShape lock;
            lock.base = TuftShape{p, combed, cardLength, widthFor(l) * 1.30f, l, 0.85f * (1.0f - 0.45f * lying), 0.29f * (1.0f - 0.50f * lying),
                                  (0.10f + 0.25f * longness) * (1.0f + 0.8f * lying), 0.35f, 0.0f, 1.0f};
            lock.variants = kFurLockVariants;
            const Vec3f combedSide = Normalize(Cross(n, combed));
            lock.curl = (Dot(combedSide, Vec3f{outward, 0.0f, 0.0f}) >= 0.0f ? 1.0f : -1.0f) * 0.25f;
            lock.wave = 0.0f, lock.twist = 0.0f;
            lock.flick = 0.20f;
            lock.taper = 0.55f;
            if (interpolated) guideShapes.push_back(lock);
            else EmitSolidLockGroup(*solids, base, lock, static_cast<std::uint32_t>(i) * 2654435761u + seed);
        }
        // Hijos interpolados (como los «Interpolated children» del pelo de Blender): un reparto denso (0,32 anchos) por la misma
        // zona y, en cada punto, un mechon mas fino cuya forma mezcla la de sus tres guias mas cercanas (pesos por la inversa del
        // cuadrado de la distancia): direccion, largo, subida, caida y curva. Asi el pelaje sigue de una pieza, sin islas de un
        // grupo por guia, y las guias deciden el peinado. Primero los hijos y luego las guias encima.
        if (interpolated && !guideShapes.empty()) {
            std::uint32_t s3 = seed * 0x85EBCA77u + 0x27D4EB2Fu;
            const auto rnd3 = [&]() { s3 ^= s3 << 13; s3 ^= s3 >> 17; s3 ^= s3 << 5; return static_cast<float>(s3 & 0xFFFFFF) / 16777216.0f; };
            constexpr float kChildGap = 0.32f;
            const std::vector<SkinSpot> children = ScatterOnSkin(
                base, [&](const SkinSpot& p) { return lockRegion(p, kChildGap, rnd3); }, widthFor(1.0f) * 1.30f * kChildGap, seed ^ 0x6C8E9CF5u, skip);
            for (const SkinSpot& c : children) {
                // Las tres guias mas cercanas.
                int near[3] = {-1, -1, -1};
                float dist[3] = {1e9f, 1e9f, 1e9f};
                for (int g = 0; g < static_cast<int>(guideShapes.size()); ++g) {
                    const Vec3f d = guideShapes[static_cast<std::size_t>(g)].base.spot.position - c.position;
                    const float d2 = Dot(d, d);
                    for (int k = 0; k < 3; ++k)
                        if (d2 < dist[k]) {
                            for (int m = 2; m > k; --m) dist[m] = dist[m - 1], near[m] = near[m - 1];
                            dist[k] = d2, near[k] = g;
                            break;
                        }
                }
                if (near[0] < 0) continue;
                const Vec3f n = c.normal;
                float weightSum = 0.0f;
                Vec3f flow{0.0f, 0.0f, 0.0f};
                LockShape child = guideShapes[static_cast<std::size_t>(near[0])];
                child.base.length = child.base.width = child.base.rise0 = child.base.rise1 = child.base.sag = child.curl = child.flick = 0.0f;
                for (int k = 0; k < 3; ++k) {
                    if (near[k] < 0) continue;
                    const LockShape& g = guideShapes[static_cast<std::size_t>(near[k])];
                    const float w = 1.0f / (dist[k] + 1e-6f);
                    weightSum += w;
                    flow = flow + g.base.flow * w;
                    child.base.length += g.base.length * w, child.base.width += g.base.width * w;
                    child.base.rise0 += g.base.rise0 * w, child.base.rise1 += g.base.rise1 * w, child.base.sag += g.base.sag * w;
                    child.curl += g.curl * w, child.flick += g.flick * w;
                }
                const float inv = 1.0f / weightSum;
                child.base.length *= inv * (0.92f + 0.16f * rnd3());  // algo distintos de largo: sin un corte recto
                child.base.width *= inv * 0.75f;
                child.base.rise0 *= inv, child.base.rise1 *= inv, child.base.sag *= inv;
                child.curl *= inv, child.flick *= inv;
                flow = flow - n * Dot(flow, n);
                if (Length(flow) < 1e-3f) continue;
                child.base.flow = Normalize(flow);
                child.base.spot = c;
                child.base.skinLength = lengthAt(c);
                EmitSolidLock(*solids, base, child, 0.70f);
            }
            for (const LockShape& g : guideShapes) EmitSolidLock(*solids, base, g, 0.70f);
        }
    }
}
ModelRef MakeOrganicAvatar(const MeshUpload& upload, const AvatarRig& rig, const AvatarLook& look, const std::string& name) {
    Builder b(upload, 0, name);
    const auto weights = AvatarShapeWeights(look);
    const float scale = look.heightCm / 180.0f, widen = AvatarBodyWidth(look);
    // Cuanto se mueven la cabeza y la cadera con las formas: lo que cuelga de ellas va detras.
    // above: solo cuentan los vertices por encima de esa altura (m en la figura de 1,80; -Y es arriba).
    const auto shift = [&](const char* region, const std::vector<std::pair<std::string, float>>& by, float above) {
        const AvatarRigPart* part = rig.Find(region);
        if (!part || part->positions.empty()) return Vec3f{0, 0, 0};
        const MeshData moved = BlendAvatarPart(*part, by, scale);
        Vec3f a{0, 0, 0}, c{0, 0, 0};
        int count = 0;
        for (std::size_t i = 0; i < part->positions.size(); ++i) {
            if (part->positions[i].y > -above) continue;
            a = a + moved.vertices[i].position;
            c = c + part->positions[i] * scale;
            ++count;
        }
        return count ? (a - c) * (1.0f / static_cast<float>(count)) : Vec3f{0, 0, 0};
    };
    // Las barras del cuerpo mueven la cabeza entera, pero el cuello de la pieza se queda a medias: de
    // ellas solo se mira lo alto del craneo. De la cara y la raza, la cabeza entera.
    std::vector<std::pair<std::string, float>> bars, face;
    for (const auto& w : weights) (w.first.find("_mas") != std::string::npos || w.first.find("_menos") != std::string::npos ? bars : face).push_back(w);
    const Vec3f headShift = shift("cabeza", face, 0.0f) + shift("cabeza", bars, 1.62f), hipShift = shift("cuerpo_cinturon", weights, 0.0f);
    // La piel fotografica (solo la raza humana): va donde el color es el de la piel.
    const Rgb tone = SkinTone(look.skin, look.race);
    const Color skinColor{tone[0] / 255.0f, tone[1] / 255.0f, tone[2] / 255.0f, 1.0f};
    const TextureId skin = look.race == AvatarRace::Human ? AvatarSkinTexture(SkinPhoto(look.skin), static_cast<int>(look.wrinkles)) : 0;
    struct Pending {
        std::string part;
        MeshData mesh;
        Color color;
        float emissive;
        TextureId texture;
        bool blink = false;
        float furLength = 0.0f;  // m (en la figura de 1,80): hasta donde llega el pelaje por capas sobre esta pieza; 0, sin pelaje
        Color coat{0, 0, 0, 0};  // ModelPart::coat
        TextureId bake = 0;      // el mapa de color de la raza, en las piezas con pelaje sobre su UV unica
        bool atlas = false;      // sus coordenadas son las de la UV unica de la raza (los mapas de cobertura)
        bool furCover = false;  // sin ropa y con pelaje: las zonas censuradas (el peso, en u2) van con pelo tupido en vez de borrosas
    };
    // Los mapas de cobertura de la raza (pelaje sobre su UV unica): solo los llevan las piezas propias de la raza, las que
    // acaban en «_felino» o «_felina» (las demas traen la UV de caja de siempre).
    const CoatMaps* coatMaps = look.race != AvatarRace::Human ? AvatarCoatMaps(look.race) : nullptr;
    const auto onAtlas = [&](const std::string& n) {
        const auto ends = [&](const char* s) { const std::size_t k = std::strlen(s); return n.size() >= k && n.compare(n.size() - k, k, s) == 0; };
        return coatMaps && look.race == AvatarRace::Feline && (ends("_felino") || ends("_felino_h") || ends("_felina"));  // macho y hembra comparten atlas
    };
    const float atlasTiling = coatMaps ? coatMaps->metresPerUv / kFurStrandTile : 1.0f;
    // El mapa de zonas de color de las marcas que lleve (AvatarMesh.h, MakeCoatZoneImage); sin el, un solo color.
    const TextureId zoneMap = coatMaps ? coatMaps->zones[static_cast<std::size_t>(look.marks)] : 0;
    // El largo del pelaje del aspecto (0,7 a 4 veces el de la raza): cuanto mas largo, mas cae (longness, 0 a 1 de x1 a x4).
    const float lengthFactor = CoatLengthFactor(look);
    const float longness = std::clamp(std::log2(lengthFactor) * 0.5f, 0.0f, 1.0f);
    std::vector<Pending> pending;
    // Las razas hibridas llevan su cuerpo entero (hecho en Tripo3D, construir_cuerpos_tripo.py) en lugar del humano,
    // el de macho o el de hembra segun el genero: las zonas pasan a ser «<zona>_<cuerpo>», con sus ojos y su ropa
    // interior, y se quita lo que iba pegado a la cabeza humana (ojos, pelo, orejas, sombreros...).
    std::vector<AvatarPiece> pieces = AvatarPieces(look);
    bool leatherSuit = false;
    bool underwear = false;  // lleva ropa interior (interior_*): tapa lo que la censura con pelaje cubriria
    const std::string bodyId = AvatarBodyId(look);
    if (!bodyId.empty() && rig.Find("cuerpo_torso_" + bodyId)) {
        std::vector<AvatarPiece> own;
        for (AvatarPiece p : pieces) {
            const bool humanFace = p.part == "ojos" || p.part == "iris" || p.part.rfind("pestanas_", 0) == 0 || p.part.rfind("cejas_", 0) == 0 || p.part.rfind("pelo_", 0) == 0 || p.part.rfind("orejas_", 0) == 0 || p.part == "aletas_sauria";
            if (humanFace || p.anchor == AvatarPiece::Anchor::Head) continue;
            if (p.part == "cabeza" || p.part.rfind("cuerpo_", 0) == 0) p.part += "_" + bodyId;
            if (p.part == "ropa_interior") p.part = "interior_" + bodyId;
            own.push_back(std::move(p));
        }
        const Rgb iris = PaletteColor(AvatarPaint::Eyes, look.eyeColor);
        own.push_back({"globo_" + bodyId, Color{238 / 255.0f, 234 / 255.0f, 222 / 255.0f, 1.0f}, 0.04f, false, AvatarPiece::Anchor::None});
        own.push_back({"retina_" + bodyId, Color{iris[0] / 255.0f, iris[1] / 255.0f, iris[2] / 255.0f, 1.0f}, 0.12f, false, AvatarPiece::Anchor::None});
        own.push_back({"pupila_" + bodyId, Color{8 / 255.0f, 8 / 255.0f, 10 / 255.0f, 1.0f}, 0.0f, false, AvatarPiece::Anchor::None});
        // Las tiras de pelo hechas en Blender (cards_*), si avatar.bin las trae: son del felino macho.
        if (bodyId == "felino")
            for (const char* name : {"cards_gola", "cards_mejillas", "cards_cola"})
                if (rig.Find(name)) own.push_back({name, skinColor, 0.25f, false, AvatarPiece::Anchor::None});
        // El traje de vuelo modelado (construir_trajes.py), si este cuerpo lo tiene: debajo, el cuerpo en malla oscura;
        // encima, las placas del color del traje, con su mochila en lugar de la lisa.
        if (look.outfit == AvatarOutfit::Flight && !AvatarBareTest() && rig.Find("traje_placas_" + bodyId)) {
            const auto rgb = [](const Rgb& c, float k) { return Color{c[0] / 255.0f * k, c[1] / 255.0f * k, c[2] / 255.0f * k, 1.0f}; };
            const Color mesh{54 / 255.0f, 44 / 255.0f, 40 / 255.0f, 1.0f};  // cuero casi negro, algo calido
            for (AvatarPiece& p : own) {
                if (p.part.rfind("cuerpo_", 0) == 0) p.color = mesh;
                if (p.part == "mochila") p.part = "traje_mochila_" + bodyId, p.color = rgb(look.trim, 1.0f), p.fitsBody = false;
            }
            leatherSuit = true;
            own.push_back({"traje_placas_" + bodyId, rgb(look.suit, 1.0f), 0.3f, false, AvatarPiece::Anchor::None});
            own.push_back({"traje_detalle_" + bodyId, rgb(look.trim, 1.0f), 0.25f, false, AvatarPiece::Anchor::None});
            own.push_back({"traje_luz_" + bodyId, rgb(look.visor, 1.0f), 2.2f, false, AvatarPiece::Anchor::None});
        }
        pieces = std::move(own);
    }
    const bool ownCards = rig.Find("cards_gola") || rig.Find("cards_mejillas") || rig.Find("cards_cola");
    for (const AvatarPiece& p : pieces) underwear = underwear || p.part.rfind("interior_", 0) == 0 || p.part == "ropa_interior";
    bool livingEyes = false;  // el ojo vivo ya va en «ojos»: el iris de MakeHuman sobra
    for (const AvatarPiece& piece : pieces) {
        // El ojo vivo ya va en «ojos» o «globo_<raza>»: el iris de MakeHuman, la retina y la pupila de la raza sobran.
        if (livingEyes && (piece.part == "iris" || piece.part.rfind("retina_", 0) == 0 || piece.part.rfind("pupila_", 0) == 0)) continue;
        const AvatarRigPart* part = rig.Find(piece.part);
        if (!part || part->indices.empty()) continue;
        // Lo que trae sus formas ya sigue al cuerpo; lo demas se ensancha o se mueve entero.
        const bool follows = !part->shapes.empty();
        MeshData mesh = BlendAvatarPart(*part, weights, scale, piece.fitsBody && !follows ? widen : 1.0f);
        // El parpadeo: la forma «parpados_cerrados» (crear_parpados.py) no se mezcla con el aspecto; va en v2 y
        // la aplica mesh.hlsl en cada fotograma. Aqui la malla aun tiene un vertice por cada uno del archivo.
        // El ojo y la ceja la heredan del cuerpo al exportar, pero no se mueven: solo la piel y las pestanas.
        const bool lidFollows = piece.part != "ojos" && piece.part != "iris" && piece.part.rfind("cejas_", 0) != 0;
        bool blink = false;
        for (const auto& [shape, deltas] : part->shapes)
            if (lidFollows && shape == "parpados_cerrados" && deltas.size() == mesh.vertices.size()) {
                for (std::size_t i = 0; i < deltas.size(); ++i) mesh.vertices[i].v2 = PackBlink(deltas[i].y * scale, deltas[i].z * scale);
                blink = true;
            }
        if (piece.part.rfind("cards_", 0) == 0) {
            // Tira de pelo de Blender: a dos caras, con el atlas de mechones y el color del pelaje.
            if (!AvatarFurCardsTexture()) continue;
            ShowBothSides(mesh);
            constexpr float lift = kFurTextureLift * kFurCardImageScale;
            pending.push_back({piece.part, std::move(mesh), Color{skinColor.r * lift, skinColor.g * lift, skinColor.b * lift, 1.0f}, 0.25f, AvatarFurCardsTexture(), false, 0.0f});
            continue;
        }
        if (piece.part == "iris") {
            // El iris de MakeHuman es algo concavo y la curva la ponia la cornea, que aqui no se dibuja: sus
            // normales se abomban desde el centro de cada iris, como las de una cornea, para que el brillo
            // del ojo caiga donde caeria de verdad.
            for (int side = 0; side < 2; ++side) {
                Vec3f centre{0, 0, 0}, ahead{0, 0, 0};
                int count = 0;
                for (const MeshVertex& v : mesh.vertices)
                    if ((v.position.x < 0.0f) == (side == 0)) centre = centre + v.position, ahead = ahead + v.normal, ++count;
                if (count == 0) continue;
                centre = centre * (1.0f / static_cast<float>(count));
                ahead = Normalize(ahead);
                float radius = 1e-6f;
                for (const MeshVertex& v : mesh.vertices)
                    if ((v.position.x < 0.0f) == (side == 0)) radius = std::max(radius, Length(v.position - centre));
                for (MeshVertex& v : mesh.vertices)
                    if ((v.position.x < 0.0f) == (side == 0)) v.normal = Normalize(ahead + (v.position - centre) * (0.9f / radius));
            }
        }
        // La ropa interior de una raza con pelaje va por encima de el (con el pelo muy largo, asoma).
        if (piece.part.rfind("interior_", 0) == 0 && AvatarRaceHasFur(look.race)) {
            const float lift = look.race == AvatarRace::Feline ? 0.030f : 0.020f;  // el felino lleva gola en el pecho
            for (MeshVertex& v : mesh.vertices) v.position = v.position + v.normal * (lift * std::min(lengthFactor, 1.3f) * scale);
        }
        const Vec3f by = follows ? Vec3f{0, 0, 0} : piece.anchor == AvatarPiece::Anchor::Head ? headShift : piece.anchor == AvatarPiece::Anchor::Hips ? hipShift : Vec3f{0, 0, 0};
        for (MeshVertex& v : mesh.vertices) v.position = v.position + by;
        if ((piece.part == "ojos" || piece.part.rfind("globo_", 0) == 0) && AvatarLivingEyeTexture()) {
            // El ojo vivo (docs/diseno-ojos.md): un globo con cornea por lado, ajustado a los de MakeHuman o a los globos de la raza,
            // con la esclerotica, el iris y la refraccion en mesh.hlsl. Su color es el del iris del aspecto; sin brillo propio. En
            // las razas, la retina vieja dice hacia donde mira cada ojo y LivingEyeFor, el tamano del iris.
            MeshData retina;
            if (piece.part != "ojos")
                if (const AvatarRigPart* r = rig.Find("retina_" + piece.part.substr(6)); r && !r->indices.empty()) retina = BlendAvatarPart(*r, weights, scale, 1.0f);
            if (MeshData living = BuildLivingEyes(mesh, retina.vertices.empty() ? nullptr : &retina, LivingEyeFor(look.race).irisScale); !living.vertices.empty()) {
                const Rgb iris = PaletteColor(AvatarPaint::Eyes, look.eyeColor);
                pending.push_back({piece.part, std::move(living), Color{iris[0] / 255.0f, iris[1] / 255.0f, iris[2] / 255.0f, 1.0f}, 0.0f, AvatarLivingEyeTexture(), false, 0.0f});
                livingEyes = true;
                continue;
            }
        }
        if (piece.bareSkin) {
            // Piel a la vista: el backend desenfoca lo que diga el peso de cada vertice (en u2). Las piezas
            // sin pesos (cabeza, manos) tambien se marcan: su color cuenta en la media.
            mesh.censorBlur = kCensorBlurPerHeight * 1.80f * scale;
            for (std::size_t i = 0; i < part->censor.size() && i < mesh.vertices.size(); ++i) mesh.vertices[i].u2 = part->censor[i];
            if (piece.coverChest)
                for (std::size_t i = 0; i < part->censorChest.size() && i < mesh.vertices.size(); ++i) mesh.vertices[i].u2 = std::max(mesh.vertices[i].u2, part->censorChest[i]);
        }
        Color color = piece.color;
        if (!part->image.empty()) {
            if (piece.part.rfind("pelo_", 0) == 0) ApplyHairLocks(mesh, look, scale);
            ShowBothSides(mesh);
            // La imagen del pelo es un gris que, de media, oscurece: el color se aviva para compensar.
            if (part->texture) color = Color{color.r * kHairLift, color.g * kHairLift, color.b * kHairLift, color.a};
        }
        // Ojos, pestanas, cejas y piel: las coordenadas vienen en la pieza (sin imagen propia) y la textura la
        // elige el aspecto. El color se divide por la media de la textura, que lo oscurece.
        TextureId texture = part->texture;
        const bool fromLook = part->image.empty() && part->uv.size() == mesh.vertices.size();
        const bool eye = piece.part == "ojos" || piece.part == "iris", lash = piece.part.rfind("pestanas_", 0) == 0, brow = piece.part.rfind("cejas_", 0) == 0;
        if (fromLook && (eye || lash || brow)) {
            texture = eye ? AvatarEyeTexture() : lash ? AvatarLashTexture(static_cast<int>(look.lashes)) : AvatarBrowTexture(static_cast<int>(look.brows));
            if (piece.part == "iris") color = Color{color.r / kEyeTextureMean, color.g / kEyeTextureMean, color.b / kEyeTextureMean, color.a};
        } else if (fromLook && skin != 0 && color.r == skinColor.r && color.g == skinColor.g && color.b == skinColor.b) {
            texture = skin;
            color = Color{color.r / kSkinTextureMean, color.g / kSkinTextureMean, color.b / kSkinTextureMean, color.a};
        } else if (piece.bareSkin && !piece.coverChest && !AvatarRaceHasFur(look.race) && rig.nippleTexture && !part->nipples.empty() && ApplyNippleMap(mesh, part->nipples)) {
            // Los pezones de «Masculino» sin ropa (sin piel fotografica): solo color sobre la piel.
            texture = rig.nippleTexture;
        }
        // El pelaje de los hibridos: lo que va del color de la piel (cuerpo, cabeza, orejas y cola) lleva la base de hebras y,
        // encima, las capas de mas abajo. Lo vestido (otro color) y la raza humana no.
        // Largo por zona (la raza puede llevar su sufijo: «cuerpo_manos_felino»); el mapa de forma lo cambia vertice a vertice.
        float furLength = 0.0f;
        Color coat{0, 0, 0, 0};
        TextureId coatColor = 0;
        const bool atlas = onAtlas(piece.part);
        if (AvatarRaceHasFur(look.race) && fromLook && AvatarFurTexture() && color.r == skinColor.r && color.g == skinColor.g && color.b == skinColor.b) {
            const std::string& n = piece.part;
            furLength = n.rfind("cola_", 0) == 0 ? 0.024f : n.rfind("orejas_", 0) == 0 ? 0.007f : n.rfind("cabeza", 0) == 0 ? 0.006f : n.rfind("cuerpo_manos", 0) == 0 ? 0.006f : n.rfind("cuerpo_cuello", 0) == 0 ? 0.012f : n.rfind("cuerpo_", 0) == 0 ? 0.015f : 0.0f;
            furLength *= lengthFactor;
            if (furLength > 0.0f) {
                texture = AvatarFurTexture();
                color = Color{color.r * kFurTextureLift, color.g * kFurTextureLift, color.b * kFurTextureLift, color.a};
                coatColor = atlas ? zoneMap : 0;
                // La cola felina va siempre sobre la UV unica: en tigre y leon, sin mapas, las hebras se repiten a su medida.
                const bool atlasUv = piece.part == "cola_felina" && !atlas;
                coat = Color{coatColor ? 2.0f : 1.0f, 0.0f, atlas ? atlasTiling : atlasUv ? (1024.0f / 440.0f) / kFurStrandTile : 1.0f, 0.0f};
            }
        }
        // El traje de vuelo: lo que va debajo de las placas es cuero (la UV de caja, una baldosa cada 20 cm).
        float emissive = piece.emissive;
        if (leatherSuit && piece.part.rfind("cuerpo_", 0) == 0 && fromLook && AvatarLeatherTexture()) {
            texture = AvatarLeatherTexture();
            for (std::size_t i = 0; i < mesh.vertices.size(); ++i) mesh.vertices[i].u *= 0.5f, mesh.vertices[i].v *= 0.5f;
            color = Color{color.r / 0.87f, color.g / 0.87f, color.b / 0.87f, color.a};
            emissive = 0.2f;
        }
        // Censura de las razas con pelaje por capas: en vez del desenfoque, pelo tupido y opaco con un largo minimo (mas abajo). La
        // malla esta alisada (censura.py) y la base es pelaje opaco: no hay nada que ver debajo. Con pocas capas («Texturizado») o
        // sin pelaje, el desenfoque de siempre.
        // Con ropa interior no hace falta (ya tapa) y el pelo largo la atravesaba.
        const bool furCover = piece.bareSkin && !underwear && furLength > 0.0f && AvatarFurQuality() == FurQuality::Detailed;
        pending.push_back({piece.part, std::move(mesh), color, emissive, texture, blink, furLength, coat, coatColor, atlas});
        pending.back().furCover = furCover;
    }
    // Lo de la cabeza que no trae pesos en rig.bin (ojos, pelo, orejas, sombreros) va entero con el hueso de la cabeza; en
    // reposo no cambia nada.
    if (const int head = rig.hasMotion ? rig.motion.skeleton.Find("head") : -1; head >= 0) {
        eps::VertexSkin rigid;
        rigid.bone[0] = static_cast<std::uint8_t>(head), rigid.weight[0] = 255;
        for (Pending& p : pending) {
            if (p.mesh.vertices.empty()) continue;
            float height = 0.0f;
            bool skinned = false;
            for (const MeshVertex& v : p.mesh.vertices) height -= v.position.y, skinned = skinned || v.boneWeights != 0;
            if (skinned || height / static_cast<float>(p.mesh.vertices.size()) < 1.55f * scale) continue;
            for (MeshVertex& v : p.mesh.vertices) v.boneIndices = eps::PackBones(rigid), v.boneWeights = eps::PackWeights(rigid);
        }
    }
    // El cuerpo sale en piezas (cabeza, cuello, torso...) y cada una parte sus vertices en las costuras de la
    // UV; al mezclar las formas, cada copia calcula su normal solo con sus triangulos y la luz cambia de golpe
    // en la union (los dientes de sierra del menton, el cuello y la oreja). Las copias de un mismo vertice
    // estan en el mismo sitio: se les da la normal comun.
    {
        struct Key {
            std::uint32_t x, y, z;
            bool operator==(const Key&) const = default;
        };
        struct Hash {
            std::size_t operator()(const Key& k) const { return (k.x * 73856093u) ^ (k.y * 19349663u) ^ (k.z * 83492791u); }
        };
        const auto keyOf = [](const Vec3f& p) {
            Key k{};
            std::memcpy(&k.x, &p.x, 4);
            std::memcpy(&k.y, &p.y, 4);
            std::memcpy(&k.z, &p.z, 4);
            return k;
        };
        const auto isBody = [](const std::string& n) { return n == "cabeza" || n.rfind("cabeza_", 0) == 0 || n.rfind("cuerpo_", 0) == 0; };
        std::unordered_map<Key, Vec3f, Hash> sum;
        for (const Pending& p : pending)
            if (isBody(p.part))
                for (const MeshVertex& v : p.mesh.vertices) {
                    Vec3f& s = sum[keyOf(v.position)];
                    s = s + v.normal;
                }
        for (Pending& p : pending)
            if (isBody(p.part))
                for (MeshVertex& v : p.mesh.vertices)
                    if (const Vec3f s = sum[keyOf(v.position)]; Length(s) > 1e-6f) v.normal = Normalize(s);
    }
    // Las capas de pelaje: cada una junta todas las piezas con pelaje, hinchadas a lo largo de su normal (ya unificada en las
    // juntas) y echadas por el flujo del pelo: sobre la piel, hacia abajo siguiendo el cuerpo (la gravedad sin su parte normal) y,
    // en la cabeza y las orejas, hacia atras; la punta cae mas que la raiz (t^1,6) y algo de peso va recto abajo. Asi las hebras
    // del mismo dibujo se ven peinadas en una direccion y no como un grano. El alfa de su textura deja las hebras.
    // Texturizado: 3 capas; Semirrealista: todas. La cara (morro, ojos, boca) lleva capas muy cortas y la punta de la nariz,
    // ninguna; el pelo largo de las mejillas y el cuello va en tiras (hair cards).
    if (const bool detailed = AvatarFurQuality() == FurQuality::Detailed; std::any_of(pending.begin(), pending.end(), [](const Pending& p) { return p.furLength > 0.0f; })) {
        // Pelaje de textura (AvatarFurTextured): sin mechones, todo el volumen lo dan las capas: 18 en vez de 12, para que el pelo
        // largo de mejillas y gola no se vea a rodajas.
        const bool textured = AvatarFurTextured() && detailed;
        const int layers = textured ? AvatarFurTexturedLayers() : detailed ? kFurLayers : 3;
        pending.reserve(pending.size() + static_cast<std::size_t>(textured ? layers * 4 : layers) + 4);  // furs apunta a piezas: que no se muevan
        // Por pieza: el flujo, cuanto de cada vertice es cara (0 a 1) y, del mapa de forma, su largo (m de la malla, ya con la
        // cara) y su densidad (0 a 1), iguales para todas las capas.
        struct Fur {
            const Pending* piece;
            std::vector<float> face;
            bool head;
            std::vector<float> back;  // espalda (0 a 1), solo en el pelaje de textura: alli el pelo es como el de las mejillas
            std::vector<float> cover;  // censura con pelaje (0 a 1, coverAt): ahi el pelo va mas tumbado
            std::vector<float> length, density, tuftLength;  // tuftLength: el largo de los mechones tumbados (en las patillas, mucho mayor que el de las capas)
        };
        std::vector<Fur> furs;
        const auto smooth = [](float e0, float e1, float x) {
            const float u = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
            return u * u * (3.0f - 2.0f * u);
        };
        // Censura con pelaje: cuanto del pelo largo lleva un punto de la piel: todo en la zona censurada y, alrededor, cada vez menos
        // hasta kCoverFade, para que no se vea donde empieza. Los puntos de la zona, uno por celda de 2 cm, sirven de referencia.
        constexpr float kCoverFade = 0.20f;  // m, en la figura de 1,80
        std::vector<Vec3f> covered;
        {
            std::set<std::array<int, 3>> cells;
            for (const Pending& p : pending) {
                if (!p.furCover) continue;
                for (const MeshVertex& v : p.mesh.vertices) {
                    if (v.u2 < 0.5f) continue;
                    const Vec3f at = v.position * (50.0f / scale);
                    if (cells.insert({static_cast<int>(std::floor(at.x)), static_cast<int>(std::floor(at.y)), static_cast<int>(std::floor(at.z))}).second) covered.push_back(v.position);
                }
            }
        }
        const auto coverAt = [&](const Pending& p, const MeshVertex& v) {
            // Ni las manos, ni la cabeza, ni la cola: pasan cerca de la cadera o del pecho sin ser parte de la zona.
            if (covered.empty() || p.part.rfind("cuerpo_", 0) != 0 || p.part.rfind("cuerpo_manos", 0) == 0) return 0.0f;
            float nearest = 1e9f;
            for (const Vec3f& c : covered) {
                // Hacia abajo (+Y) la distancia cuenta la mitad: en los muslos, donde el pelo cae y marcaba un bombacho, llega a la rodilla.
                Vec3f d = v.position - c;
                if (d.y > 0.0f) d.y *= 0.5f;
                nearest = std::min(nearest, Dot(d, d));
            }
            const float left = 1.0f - std::clamp((std::sqrt(nearest) / scale - 0.015f) / (kCoverFade - 0.015f), 0.0f, 1.0f);
            const float faded = left * std::sqrt(left);
            return std::max(faded, p.furCover ? std::clamp(v.u2, 0.0f, 1.0f) : 0.0f);
        };
        for (const Pending& p : pending) {
            if (p.furLength <= 0.0f) continue;
            Fur f{&p, std::vector<float>(p.mesh.vertices.size(), 0.0f), p.part.rfind("cabeza", 0) == 0 || p.part.rfind("orejas_", 0) == 0};
            // Lo que no lleva pelo (0 a 1): la punta de la nariz (lo mas adelantado de la cabeza, por debajo de la frente).
            std::vector<float> bare(p.mesh.vertices.size(), 0.0f), cheek(p.mesh.vertices.size(), 0.0f), brow(p.mesh.vertices.size(), 0.0f);
            if (p.part.rfind("cabeza", 0) == 0) {
                // Cara: lo que mira al frente (+Z) por debajo de la frente. -Y es arriba.
                float top = 1e9f, bottom = -1e9f, zMin = 1e9f, zMax = -1e9f;
                for (const MeshVertex& v : p.mesh.vertices)
                    top = std::min(top, v.position.y), bottom = std::max(bottom, v.position.y), zMin = std::min(zMin, v.position.z), zMax = std::max(zMax, v.position.z);
                const float depth = zMax - zMin;
                for (std::size_t k = 0; k < p.mesh.vertices.size(); ++k) {
                    const MeshVertex& v = p.mesh.vertices[k];
                    const float below = smooth(top + 0.20f * (bottom - top), top + 0.34f * (bottom - top), v.position.y);
                    // La garganta (la piel de debajo de la barbilla, que mira abajo) lleva el pelo casi entero: con un quinto se
                    // veia una franja gris entre las dos patillas.
                    const float throat = smooth(0.25f, 0.65f, v.normal.y);  // +Y es abajo
                    f.face[k] = smooth(0.18f, 0.55f, v.normal.z) * below * (1.0f - 0.75f * throat);
                    brow[k] = smooth(0.05f, 0.45f, v.normal.z) * (1.0f - below);  // la frente: pelo mas corto
                    bare[k] = smooth(zMax - 0.08f * depth, zMax - 0.03f * depth, v.position.z) * below;
                    if (look.race == AvatarRace::Feline)
                        cheek[k] = ExpRise(1.3f * (0.5f * CheekRuff(v.position, v.normal, top, bottom, zMin, zMax, 1.0f) + 0.5f * CheekRuff(v.position, v.normal, top, bottom, zMin, zMax)));  // el campo rara vez llega a 1: x1,3
                }
            }
            // Largo y densidad del mapa de forma (sin mapa, el largo de la zona y todas las hebras). R = 0,5 es el de la zona.
            // Encima, las zonas de pelo largo del felino (FelineLongFur): melena en la nuca y gola en el pecho alto.
            const CoatMaps* maps = p.atlas ? coatMaps : nullptr;
            f.length.resize(p.mesh.vertices.size());
            f.density.resize(p.mesh.vertices.size());
            f.tuftLength.resize(p.mesh.vertices.size());
            f.back.resize(p.mesh.vertices.size(), 0.0f);
            f.cover.resize(p.mesh.vertices.size(), 0.0f);
            const bool trunk = textured && look.race == AvatarRace::Feline && (p.part.rfind("cuerpo_torso", 0) == 0 || p.part.rfind("cuerpo_cuello", 0) == 0);
            for (std::size_t k = 0; k < p.mesh.vertices.size(); ++k) {
                const MeshVertex& v = p.mesh.vertices[k];
                // Lo que mira atras, por encima de la cintura; con bordes suaves hacia los costados.
                if (trunk) f.back[k] = smooth(0.15f, -0.35f, v.normal.z) * smooth(0.98f, 1.10f, -v.position.y / scale);
                float zone = f.head || look.race != AvatarRace::Feline ? 1.0f : FelineLongFur(v.position * (1.0f / scale));
                zone = std::max(zone, 1.0f + 0.7f * f.back[k]);  // en la espalda, casi el doble (la melena ya pasa de ahi)
                // La cara lleva pelo muy corto (un quinto), no ninguno: sin capas se veia la piel, gris y con poros, en manchas
                // de borde dentado por el hocico, las mejillas y la garganta (cuando no hay tiras de mejillas que la tapen).
                // En el de textura, el cuello lleva el largo del torso: con 12 mm frente a 15, la costura se veia como una raya.
                const float seam = textured && p.part.rfind("cuerpo_cuello", 0) == 0 ? 1.25f : 1.0f;
                const float base = seam * p.furLength * scale * 2.0f * CoatShapeAt(maps, v.u, v.v, 0) * zone * (1.0f - 0.8f * f.face[k]) * (1.0f - 0.6f * brow[k]) * (1.0f - bare[k]);
                // Patillas: las capas un 60 % mas largas en el centro; los mechones, hasta 5 veces (curva 4^x, cheek): con el
                // largo medio, de 1,5 a unos 8 cm.
                // Con el pelaje de textura no hay mechones: las capas de las patillas llegan a 3,2 veces (unos 5 cm).
                f.length[k] = base * (1.0f + (textured ? 2.2f : 0.6f) * cheek[k]);
                f.tuftLength[k] = base * (1.0f + 6.0f * cheek[k]);
                // Estilo Mechones: solo en las mejillas, apenas mas largos que las capas. En el cuello, los hombros y el pecho nacian
                // en la piel, bajo las capas, y asomaban sueltos por donde caia.
                if (textured) f.tuftLength[k] = cheek[k] > 0.15f ? 1.15f * f.length[k] : 0.0f;
                f.density[k] = CoatShapeAt(maps, v.u, v.v, 1);
                if (const float w = coverAt(p, v); w > 0.0f) {
                    // Zona censurada: 6 cm de pelo (aunque se elija corto), todas las hebras y los mechones macizos. Alrededor se va
                    // acortando hasta el de la raza (coverAt).
                    const float longest = (textured ? 0.060f : 0.024f) * scale;  // en Mechones, las capas tan altas hacian un halo
                    f.cover[k] = w;
                    f.length[k] += std::max(longest - f.length[k], 0.0f) * w;
                    if (!textured) f.tuftLength[k] += std::max(0.018f * scale - f.tuftLength[k], 0.0f) * w;  // los mechones sueltos, mas cortos: abultaban la cadera
                    f.density[k] = std::max(f.density[k], w);
                    if (textured) f.back[k] = std::max(f.back[k], 0.7f * w);
                }
            }
            furs.push_back(std::move(f));
        }
        // Pelaje de textura: en la union de la cabeza con el cuello, el largo pasa poco a poco (6 cm) al del cuello. Lo bajo de la
        // cabeza mira al frente y contaba como cara: 2 mm de pelo contra los 27 del cuello, una linea horizontal en la garganta.
        if (textured) {
            const auto seamKey = [](const Vec3f& at) {
                const auto q = [](float x) { return static_cast<std::uint64_t>(static_cast<std::int64_t>(std::lround(x * 20000.0f)) & 0x1FFFFF); };
                return (q(at.x) << 42) | (q(at.y) << 21) | q(at.z);
            };
            std::unordered_map<std::uint64_t, float> neck;
            for (const Fur& f : furs)
                if (f.piece->part.rfind("cuerpo_cuello", 0) == 0)
                    for (std::size_t k = 0; k < f.length.size(); ++k) neck[seamKey(f.piece->mesh.vertices[k].position)] = f.length[k];
            for (Fur& f : furs) {
                if (f.piece->part.rfind("cabeza", 0) != 0) continue;
                const auto& vs = f.piece->mesh.vertices;
                std::vector<std::pair<Vec3f, float>> seam;
                for (const MeshVertex& v : vs)
                    if (const auto it = neck.find(seamKey(v.position)); it != neck.end()) seam.push_back({v.position, it->second});
                for (std::size_t k = 0; k < vs.size() && !seam.empty(); ++k) {
                    float best = 1e9f, target = 0.0f;
                    for (const auto& [at, length] : seam)
                        if (const float d = Length(vs[k].position - at); d < best) best = d, target = length;
                    const float w = 1.0f - smooth(0.0f, 0.06f * scale, best);
                    f.length[k] += std::max(0.0f, target - f.length[k]) * w;
                }
            }
        }
        // Todas las capas juntan las piezas en una malla: si alguna va sobre la UV unica, la hebra se repite como en ella, y las
        // de UV de caja (una baldosa por unidad) se reescalan para quedar igual.
        // Hacia donde va el pelo (capas y mechones): abajo y, en la cabeza y las orejas, tambien atras. Donde la piel mira arriba
        // (lo alto de los hombros) o abajo (debajo de los brazos), abajo no tiene hacia donde tumbarse: las capas se apilaban
        // rectas (vistas de lado, sus rayas) y los mechones colgaban como carambanos. Ahi va hacia fuera, al brazo y la mano, y
        // arriba tambien algo atras.
        // Pelaje de textura: el paso de un lado a otro es gradual (6 cm; de golpe, el cuello salia en abanico desde una raya central).
        const float spread = textured ? 0.06f * scale : 0.0f;
        const auto furFlow = [spread](bool head, const Vec3f& at, const Vec3f& n) {
            if (head) return Vec3f{0.0f, 0.55f, -0.85f};
            const float upward = std::clamp((-n.y - 0.35f) / 0.5f, 0.0f, 1.0f), downward = std::clamp((n.y - 0.35f) / 0.5f, 0.0f, 1.0f);
            const float out = spread > 0.0f ? 0.9f * std::clamp(at.x / spread, -1.0f, 1.0f) : at.x < 0.0f ? -0.9f : 0.9f;
            return Vec3f{0.0f, 1.0f, 0.0f} + Vec3f{out, 0.0f, -0.6f} * upward + Vec3f{out, 0.0f, 0.0f} * downward;
        };
        const bool anyAtlas = std::any_of(furs.begin(), furs.end(), [](const Fur& f) { return f.piece->atlas; });
        const float tiling = anyAtlas ? atlasTiling : 1.0f;
        const TextureId shellColor = anyAtlas ? zoneMap : 0;
        // Pelaje de textura: donde el pelo es largo, las capas quedan separadas varios milimetros y en el contorno se veia cada
        // salto, en escalera. Entre capa y capa van hasta tres intermedias, solo en los triangulos de pelo largo (una desde 14 mm,
        // tres desde 26 mm); mesh.hlsl las pinta solo donde la piel se ve de canto (tipo + 0,25).
        const int parts = textured ? 4 : 1;
        for (int q = parts; q <= layers * parts && AvatarFurTexture(); ++q) {
            const int k = q / parts, sub = q % parts;
            const bool between = sub != 0;
            const float minLength = !between ? 0.0f : (sub == 2 ? 0.014f : 0.026f) * scale;
            const int image = textured || detailed ? k : k * (kFurLayers / 3);
            const float t = (static_cast<float>(image) + static_cast<float>(sub) / static_cast<float>(parts)) / static_cast<float>(textured ? AvatarFurTexturedLayers() : kFurLayers);
            MeshData shell;
            for (const Fur& f : furs) {
                const Pending& p = *f.piece;
                const std::uint32_t first = static_cast<std::uint32_t>(shell.vertices.size());
                shell.censorBlur = std::max(shell.censorBlur, p.mesh.censorBlur);
                for (std::size_t m = 0; m < p.mesh.vertices.size(); ++m) {
                    MeshVertex v = p.mesh.vertices[m];
                    const Vec3f n = v.normal;
                    // Flujo (furFlow): sin su parte normal queda sobre la piel.
                    Vec3f flow = furFlow(f.head, v.position, n);
                    flow = flow - n * Dot(flow, n);
                    // El pelo largo se tumba mas sobre la piel y cae mas por su peso.
                    // El de la censura, como el mas largo y aun mas pegado: si no, ensancha la cadera. (No menos de 0,6:
                    // mojado, mesh.hlsl lo hunde 0,45 de su largo y las capas se meterian bajo la piel.)
                    const float cover = f.cover[m], fall = std::max(longness, cover);
                    const float lean = (0.85f + 0.55f * fall) * std::pow(t, 1.6f);
                    v.position = v.position + (n * t * (1.0f - 0.25f * fall) * (1.0f - 0.14f * cover) + flow * lean + Vec3f{0.0f, (0.25f + 0.45f * fall) * t * t, 0.0f}) * f.length[m];
                    if (!p.atlas && anyAtlas) v.u /= tiling, v.v /= tiling;
                    v.v2 = PackHalves(f.density[m], f.length[m]);  // mesh.hlsl: densidad y largo (para pegarlo al mojarse)
                    if (textured) {
                        // En el de textura, la densidad y la espalda, en un byte cada una, en vez del medio flotante de la densidad.
                        const auto unit = [](float x) { return static_cast<std::uint32_t>(std::lround(std::clamp(x, 0.0f, 1.0f) * 255.0f)); };
                        std::uint32_t bits = 0;
                        std::memcpy(&bits, &v.v2, sizeof bits);
                        bits = (bits & 0xFFFF0000u) | unit(f.density[m]) | (unit(f.back[m]) << 8);
                        std::memcpy(&v.v2, &bits, sizeof bits);
                    }
                    shell.vertices.push_back(v);
                }
                for (std::size_t i = 0; i + 2 < p.mesh.indices.size(); i += 3) {
                    const std::uint32_t a0 = p.mesh.indices[i], a1 = p.mesh.indices[i + 1], a2 = p.mesh.indices[i + 2];
                    // Sin pelo (largo o densidad cero en los tres vertices): ninguna capa pinta nada ahi.
                    if (std::max({f.length[a0], f.length[a1], f.length[a2]}) <= 1e-5f || std::max({f.density[a0], f.density[a1], f.density[a2]}) <= 1e-3f) continue;
                    if (between && std::max({f.length[a0], f.length[a1], f.length[a2]}) < minLength) continue;
                    shell.indices.push_back(first + a0);
                    shell.indices.push_back(first + a1);
                    shell.indices.push_back(first + a2);
                }
            }
            if (shell.indices.empty()) continue;
            if (between) {
                // Solo los vertices que usa: con todos los del cuerpo, cada intermedia costaba como una capa entera.
                std::vector<std::uint32_t> renumbered(shell.vertices.size(), 0xFFFFFFFFu);
                std::vector<MeshVertex> kept;
                for (std::uint32_t& index : shell.indices) {
                    if (renumbered[index] == 0xFFFFFFFFu) {
                        renumbered[index] = static_cast<std::uint32_t>(kept.size());
                        kept.push_back(shell.vertices[index]);
                    }
                    index = renumbered[index];
                }
                shell.vertices = std::move(kept);
            }
            Pending layer{"pelaje_" + std::to_string(image) + (between ? "_" + std::to_string(sub) : ""), std::move(shell), Color{skinColor.r * kFurTextureLift, skinColor.g * kFurTextureLift, skinColor.b * kFurTextureLift, 1.0f}, 0.25f, AvatarFurTexture(), false, 0.0f};
            layer.coat = Color{(shellColor ? 2.0f : 1.0f) + (between ? 0.25f : 0.0f), t, tiling, 0.0f};
            layer.bake = shellColor;
            pending.push_back(std::move(layer));
        }
        // Aletas del contorno (pelaje de textura): las capas, vistas de canto, dejan el borde liso, como de terciopelo. En cada
        // arista de la piel con pelo sale una tira de pie, a lo largo de la normal y peinada por el flujo, con la imagen de
        // hebras de las tiras (V de la raiz a la punta). mesh.hlsl solo la deja ver donde la piel se ve de canto (el contorno):
        // de frente no pinta nada. Toma el color de la piel de su raiz (tipo 7, por el mapa de zonas, como las tiras).
        // Picos de dibujo (AvatarFurOutline 1): cada aleta es un mechon en punta (mesh.hlsl le da la forma), mas ancho que su arista
        // (se solapan, como los dientes de un contorno dibujado), mas largo y de largos distintos, peinado a favor del pelo.
        const bool spikes = AvatarFurOutline() == 1;
        // Solo con los picos: con el contorno suave, las puntas de las propias capas ya lo dibujan. Cada pico es un cono macizo y curvo: se ve igual desde cualquier lado (una aleta plana, de lado, era una astilla). Todos
        // sus vertices llevan la normal y la UV de su raiz: la luz y el color de la piel de debajo, parejos como en un dibujo.
        // Repartidos con una separacion minima segun su largo, asi que donde el pelo es largo hay pocos y grandes.
        if (textured && spikes && AvatarFurFins() && shellColor && AvatarFurCardsTexture()) {
            MeshData fins;
            std::uint32_t fs = 0x2545F491u;
            const auto frnd = [&]() { fs ^= fs << 13; fs ^= fs >> 17; fs ^= fs << 5; return static_cast<float>(fs & 0xFFFFFF) / 16777216.0f; };
            const float cell = 0.03f * scale;
            const auto cellKey = [](int x, int y, int z) { return (static_cast<std::uint64_t>(x & 0x1FFFFF) << 42) | (static_cast<std::uint64_t>(y & 0x1FFFFF) << 21) | static_cast<std::uint64_t>(z & 0x1FFFFF); };
            std::unordered_map<std::uint64_t, std::vector<Vec3f>> taken;
            for (const Fur& f : furs) {
                const Pending& p = *f.piece;
                if (!p.atlas || p.mesh.indices.size() < 3) continue;
                const auto& vs = p.mesh.vertices;
                const bool tail = p.part.rfind("cola_", 0) == 0;
                // De que lado miran las caras de esta malla: los picos, igual.
                const MeshVertex &t0 = vs[p.mesh.indices[0]], &t1 = vs[p.mesh.indices[1]], &t2 = vs[p.mesh.indices[2]];
                const bool flip = Dot(Cross(t1.position - t0.position, t2.position - t0.position), t0.normal) < 0.0f;
                const auto plant = [&](const MeshVertex& root, float length, float density) {
                    if (length < 0.006f * scale || density <= 0.15f) return;
                    const float len = length * (tail ? 0.6f : 1.0f);
                    const float gap = std::min(0.55f * len, cell);
                    const int cx = static_cast<int>(std::floor(root.position.x / cell)), cy = static_cast<int>(std::floor(root.position.y / cell)), cz = static_cast<int>(std::floor(root.position.z / cell));
                    for (int dx = -1; dx <= 1; ++dx)
                        for (int dy = -1; dy <= 1; ++dy)
                            for (int dz = -1; dz <= 1; ++dz)
                                if (const auto it = taken.find(cellKey(cx + dx, cy + dy, cz + dz)); it != taken.end())
                                    for (const Vec3f& o : it->second)
                                        if (Length(o - root.position) < gap) return;
                    taken[cellKey(cx, cy, cz)].push_back(root.position);
                    const Vec3f n = root.normal;
                    Vec3f flow = furFlow(f.head, root.position, n);
                    flow = flow - n * Dot(flow, n);
                    if (Length(flow) < 1e-3f) return;
                    flow = Normalize(flow);
                    const Vec3f side = Normalize(Cross(flow, n));
                    const float reach = len * (0.85f + 0.40f * frnd()), lean = (frnd() - 0.5f) * 0.35f;
                    const float radius = std::min(0.34f * len, 0.011f * scale);
                    const auto spine = [&](float v) {
                        return root.position + (n * (1.05f * v - 0.25f * v * v - 0.12f) + flow * (0.45f * v + 1.05f * v * v) + side * (lean * v * v) + Vec3f{0.0f, 0.25f * v * v, 0.0f}) * reach;
                    };
                    constexpr int kRows = 4, kSides = 4;  // la ultima fila, la punta
                    const std::uint32_t first = static_cast<std::uint32_t>(fins.vertices.size());
                    for (int r = 0; r < kRows; ++r) {
                        const float v = static_cast<float>(r) / (kRows - 1);
                        const Vec3f at = spine(v), tangent = Normalize(spine(v + 0.02f) - spine(v - 0.02f));
                        const Vec3f b = Normalize(side - tangent * Dot(side, tangent)), c = Cross(tangent, b);
                        const float w = r == kRows - 1 ? 0.0f : radius * std::pow(1.0f - v, 0.8f);
                        for (int k = 0; k < (r == kRows - 1 ? 1 : kSides); ++k) {
                            const float a = 6.2831853f * static_cast<float>(k) / kSides;
                            MeshVertex o = root;
                            o.position = at + (b * std::cos(a) + c * std::sin(a)) * w;
                            o.u2 = root.u, o.v2 = root.v;  // el mapa de zonas, en la raiz
                            o.u = 0.5f, o.v = 0.985f * v;
                            fins.vertices.push_back(o);
                        }
                    }
                    const auto face = [&](std::uint32_t a, std::uint32_t b, std::uint32_t c) {
                        fins.indices.push_back(first + a), fins.indices.push_back(first + (flip ? c : b)), fins.indices.push_back(first + (flip ? b : c));
                    };
                    for (int r = 0; r + 1 < kRows; ++r)
                        for (int k = 0; k < kSides; ++k) {
                            const std::uint32_t l0 = static_cast<std::uint32_t>(r * kSides + k), l1 = static_cast<std::uint32_t>(r * kSides + (k + 1) % kSides);
                            if (r == kRows - 2) {
                                face(l0, l1, (kRows - 1) * kSides);
                            } else {
                                face(l0, l1, l1 + kSides), face(l0, l1 + kSides, l0 + kSides);
                            }
                        }
                };
                for (std::size_t k = 0; k < vs.size(); ++k) plant(vs[k], f.length[k], f.density[k]);
                // Y en el centro de cada cara, donde la malla es mas abierta que los picos.
                for (std::size_t i = 0; i + 2 < p.mesh.indices.size(); i += 3) {
                    const std::uint32_t a = p.mesh.indices[i], b = p.mesh.indices[i + 1], c = p.mesh.indices[i + 2];
                    MeshVertex m = vs[a];
                    m.position = (vs[a].position + vs[b].position + vs[c].position) * (1.0f / 3.0f);
                    m.normal = Normalize(vs[a].normal + vs[b].normal + vs[c].normal);
                    m.u = (vs[a].u + vs[b].u + vs[c].u) / 3.0f, m.v = (vs[a].v + vs[b].v + vs[c].v) / 3.0f;
                    plant(m, (f.length[a] + f.length[b] + f.length[c]) / 3.0f, (f.density[a] + f.density[b] + f.density[c]) / 3.0f);
                }
            }
            if (!fins.indices.empty()) {
                constexpr float lift = kFurTextureLift * kFurCardImageScale;
                Pending fin{"pelaje_aletas", std::move(fins), Color{skinColor.r * lift, skinColor.g * lift, skinColor.b * lift, 1.0f}, 0.25f, AvatarFurCardsTexture(), false, 0.0f};
                fin.atlas = true;
                pending.push_back(std::move(fin));
            }
        }
        // Los mechones tumbados (AddFurTufts), solo con todas las capas y si hay imagen de mechones. Con mapa de zonas y todas
        // las piezas sobre la UV unica, toman el color de su raiz (tipo 4, como las tiras); si no, el del pelaje. Peinados como
        // las capas (furFlow). No van sobre lo que la censura desenfoca.
        // Dos mallas: la de las piezas sobre la UV unica (con el color de su zona) y la del resto.
        // El editor de tarjetas apunta con el raton a la piel de las piezas con pelo: se la damos (ya mezclada y escalada).
        if (FurCardEdit().active) {
            std::vector<Vec3f> positions;
            std::vector<std::uint32_t> indices;
            for (const Fur& f : furs) {
                const std::uint32_t first = static_cast<std::uint32_t>(positions.size());
                for (const MeshVertex& v : f.piece->mesh.vertices) positions.push_back(v.position);
                for (const std::uint32_t k : f.piece->mesh.indices) indices.push_back(first + k);
            }
            SetFurPickMesh(std::move(positions), std::move(indices), scale);
        }
        if (detailed && (!textured || AvatarFurLocks()) && AvatarFurCardsTexture()) {
            // [imagen][atlas][nivel de opacidad]: imagen 0 la de mechones, 1 la de mechones detallados (los largos y las tarjetas
            // del editor que la piden); nivel 0 opaca, 1 al 75 %, 2 al 50 %, 3 al 25 % (el alfa del color de la pieza; mesh.hlsl).
            MeshData byImage[2][2][4];
            const bool lockImage = AvatarFurLocksTexture() != 0;
            // Los mechones 3D macizos (prototipo, orden «mechones3d»): una pieza opaca por atlas, con la textura de surcos.
            const bool solidImage = lockImage && AvatarFurSolid() && AvatarFurGrooveTexture() != 0;
            MeshData solidByAtlas[2];
            std::uint32_t seed = 1;
            for (const Fur& f : furs) {
                const Pending& p = *f.piece;
                const int atlas = p.atlas ? 1 : 0;
                const bool head = f.head;
                const auto flowAt = [&furFlow, head](const Vec3f& at, const Vec3f& n) { return furFlow(head, at, n); };
                const bool censored = p.mesh.censorBlur > 0.0f && !p.furCover;
                AddFurTufts(
                    byImage[0][atlas][0], p.mesh, f.tuftLength, f.density, f.face, flowAt, seed++,
                    [&](std::uint32_t a0, std::uint32_t a1, std::uint32_t a2) { return censored && std::max({p.mesh.vertices[a0].u2, p.mesh.vertices[a1].u2, p.mesh.vertices[a2].u2}) > 0.01f; },
                    lockImage ? &byImage[1][atlas][0] : nullptr, solidImage ? &solidByAtlas[atlas] : nullptr);
            }
            // Las tarjetas puestas a mano (FurCards.h), cada una en el punto de la piel mas cercano, con su forma organica.
            if (!FurCards().empty()) {
                std::vector<const MeshData*> skins;
                for (const Fur& f : furs) skins.push_back(&f.piece->mesh);
                for (const FurCard& card : FurCards()) {
                    std::size_t piece = 0;
                    SkinSpot spot{};
                    if (!NearestSkinSpot(skins, card.position * scale, piece, spot)) continue;
                    const Pending& host = *furs[piece].piece;
                    const int level = std::clamp(static_cast<int>(std::lround((1.0f - card.opacity) * 4.0f)), 0, 3);
                    FurCard shown = card;
                    if (!lockImage) shown.style = 0;
                    EmitLock(byImage[shown.style][host.atlas ? 1 : 0][level], host.mesh, ManualLockShape(shown, spot, scale));
                }
            }
            for (int atlas = 0; atlas < 2; ++atlas) {
                if (solidByAtlas[atlas].indices.empty()) continue;
                constexpr float lift = kFurTextureLift * kFurCardImageScale;
                Pending solid{atlas ? "pelaje_macizo" : "pelaje_macizo_caja", std::move(solidByAtlas[atlas]), Color{skinColor.r * lift, skinColor.g * lift, skinColor.b * lift, 1.0f}, 0.25f,
                              AvatarFurGrooveTexture(), false, 0.0f};
                solid.atlas = atlas == 1;
                pending.push_back(std::move(solid));
            }
            for (int image = 0; image < 2; ++image)
                for (int atlas = 0; atlas < 2; ++atlas)
                    for (int level = 0; level < 4; ++level) {
                        MeshData& mesh = byImage[image][atlas][level];
                        if (mesh.indices.empty()) continue;
                        constexpr float lift = kFurTextureLift * kFurCardImageScale;
                        std::string name = atlas ? "pelaje_mechones" : "pelaje_mechones_caja";
                        if (image == 1) name += "_detalle";
                        if (level > 0) name += "_op" + std::to_string(level);
                        Pending tuft{name, std::move(mesh), Color{skinColor.r * lift, skinColor.g * lift, skinColor.b * lift, 1.0f - 0.25f * static_cast<float>(level)}, 0.25f,
                                     image == 1 ? AvatarFurLocksTexture() : AvatarFurCardsTexture(), false, 0.0f};
                        tuft.atlas = atlas == 1;
                        pending.push_back(std::move(tuft));
                    }
        }
    }
    // Tiras de pelo (hair cards) para el pelo largo del felino: la gola del cuello, las mejillas y la punta de la cola. Se
    // anclan a vertices de esas piezas (que ya siguen a la cabeza y al cuerpo) y se dibujan con el atlas de mechones
    // (AvatarFurCardsTexture): alfa recortado y a dos caras, igual que el pelo del editor. Si avatar.bin trae piezas «cards_*»
    // (hechas en Blender, exportar_avatar.py), mandan ellas y esto no se genera.
    bool cardsOnAtlas = true;  // todas las piezas donde nacen tiras van sobre la UV unica (su UV vale para el mapa de zonas)
    // Con el pelaje corto (menos de x0,45) no hay pelo largo: sin gola, mejillas ni penacho (eran pinchos sueltos sobre piel rasa).
    if (bodyId == "felino" && !AvatarFurTextured() && AvatarFurCardsTexture() && std::any_of(pending.begin(), pending.end(), [](const Pending& p) { return p.furLength > 0.0f; }) &&
        !ownCards && lengthFactor >= 0.45f) {
        const bool detailed = AvatarFurQuality() == FurQuality::Detailed;
        MeshData cards;
        std::uint32_t seed = 0xC0FFEE11u;
        const auto rnd = [&]() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return static_cast<float>(seed & 0xFFFFFF) / 16777216.0f; };
        // Una tira: nace en root, sale hacia dir (unitario), cae algo por su peso y se curva; n es la normal del cuerpo ahi.
        // Para que no se vea como una lamina rigida: de lado a lado va abombada (tres vertices, el del centro por fuera, como
        // un mechon redondo), se gira poco a poco sobre su eje, se mece de lado, se estrecha hacia la punta (los pelos se
        // juntan) y la punta se separa algo del cuerpo. Cada tira con su azar. La normal se redondea de lado a lado (la luz
        // rueda por el mechon en vez de caer plana) y, de la raiz a la punta, pasa de la del cuerpo a la de la propia tira: en
        // la raiz se ilumina como el pelaje de debajo y no se nota la union.
        // ru, rv: la UV unica de la raiz (la de la pieza donde nace): va en la segunda UV de toda la tira, que asi toma el color de
        // la zona donde nace (mesh.hlsl, tipo 4).
        const auto card = [&](Vec3f root, Vec3f n, Vec3f dir, float length, float width, float sag, float ru, float rv) {
            constexpr int kSegments = 7, kAcross = 3;
            // El largo del aspecto alarga las tiras (algo menos que las capas: ya son el pelo largo) y la masificacion las
            // estrecha (los pelos se juntan en mechas mas finas).
            length *= scale * std::pow(lengthFactor, 0.8f);
            // Mas corto que el de la raza, tambien mas estrechas: con el ancho entero quedaban mas anchas que largas.
            width *= scale * (1.0f - 0.30f * static_cast<float>(look.furClump) / 100.0f) * std::sqrt(std::min(lengthFactor, 1.0f));
            sag *= 1.0f + 1.2f * longness;
            const Vec3f side0 = Normalize(Cross(n, dir));
            const Vec3f face0 = Normalize(Cross(dir, side0));  // la cara de la tira, del lado del cuerpo hacia fuera
            const std::uint32_t first = static_cast<std::uint32_t>(cards.vertices.size());
            const float slot = static_cast<float>(static_cast<int>(rnd() * kFurCardVariants) % kFurCardVariants);
            const float twist = (rnd() - 0.5f) * 0.4f;   // giro de la raiz a la punta (rad): poco, que se vea peinado
            const float wave = (rnd() - 0.5f) * 0.12f;   // vaiven de lado, en largos
            const float curl = 0.08f + 0.12f * rnd();    // cuanto se separa la punta del cuerpo, en largos
            const float bulge = 0.20f + 0.12f * rnd();   // abombado del centro, en anchos
            sag *= 0.75f + 0.5f * rnd();
            for (int j = 0; j <= kSegments; ++j) {
                const float u = static_cast<float>(j) / static_cast<float>(kSegments);
                const float angle = twist * u;
                const Vec3f side = side0 * std::cos(angle) + face0 * std::sin(angle);
                const Vec3f face = face0 * std::cos(angle) - side0 * std::sin(angle);
                const Vec3f centre = root + dir * (length * u) + Vec3f{0.0f, sag * length * u * u, 0.0f}  // +Y es abajo
                                     + side0 * (wave * length * std::sin(3.1416f * u)) + face0 * (curl * length * u * u * u) - n * (0.004f * scale);
                const float w = width * (1.0f - 0.45f * std::pow(u, 1.5f));
                const Vec3f base = Normalize(n * (1.0f - 0.6f * u) + face * (0.6f * u));
                for (int e = 0; e < kAcross; ++e) {
                    const float x = static_cast<float>(e) - 1.0f;  // -1, 0, 1 de lado a lado
                    MeshVertex v;
                    v.position = centre + side * (w * 0.5f * x) + face * (bulge * w * (1.0f - x * x) * (1.0f - 0.6f * u));
                    v.normal = Normalize(base + side * (0.55f * x));
                    v.u = (slot + 0.03f + 0.94f * 0.5f * static_cast<float>(e)) / static_cast<float>(kFurCardVariants);
                    v.v = u * 0.985f;
                    v.u2 = ru;
                    v.v2 = rv;
                    // Un pelo lleva el color de donde nace: la UV de la raiz para toda la tira. (Con la de la piel bajo cada vertice, la
                    // raya acababa en la punta y las tiras, mas claras, asomaban sobre la raya de las capas como cuadros.)
                    cards.vertices.push_back(v);
                }
            }
            for (int j = 0; j < kSegments; ++j)
                for (int e = 0; e < kAcross - 1; ++e) {
                    const std::uint32_t a = first + static_cast<std::uint32_t>(j * kAcross + e);
                    for (const std::uint32_t k : {a, a + 1, a + kAcross, a + 1, a + kAcross + 1, a + kAcross}) cards.indices.push_back(k);
                }
        };
        const auto find = [&](const char* prefix) -> const Pending* {
            for (const Pending& p : pending)
                if (p.part.rfind(prefix, 0) == 0 && !p.mesh.vertices.empty()) return &p;
            return nullptr;
        };
        const Vec3f down{0.0f, 1.0f, 0.0f}, back{0.0f, 0.0f, -1.0f};
        // Las tiras se colocan con un disco de Poisson sobre la piel (ScatterOnSkin: repartidas sin montones ni calvas; antes
        // salian de vertices al azar y se veian revueltas) y se dibujan de abajo arriba: la de encima tapa la raiz de la de
        // debajo, como tejas. Sin la mitad de las tiras con calidad baja: mas separacion.
        struct Planned {
            Vec3f root, n, dir;
            float length, width, sag, ru, rv;
        };
        std::vector<Planned> planned;
        const auto pushCard = [&](const Pending&, const SkinSpot&, Planned c) { planned.push_back(c); };
        const float spread = detailed ? 1.0f : 1.4f;
        const auto uvAt = [](const Pending& p, const SkinSpot& s, bool v) { return s.Mix([&](std::uint32_t m) { return v ? p.mesh.vertices[m].v : p.mesh.vertices[m].u; }); };
        const auto everywhere = [](std::uint32_t, std::uint32_t, std::uint32_t) { return false; };
        // Gola: una banda por delante y a los lados del cuello, hacia fuera y abajo (el pecho de delante, mas larga). Detras no:
        // colgaba como una cortina sobre la espalda (alli ya estan los mechones tumbados).
        // La pieza del cuello baja hasta los hombros y las axilas: solo cuenta lo que queda cerca de su eje (hasta 1,35 veces el
        // radio de lo alto del cuello y no mas de 8,5 cm); si no, salian tiras de 8 cm colgando junto a las axilas.
        if (const Pending* neck = find("cuerpo_cuello")) {
            cardsOnAtlas = cardsOnAtlas && neck->atlas;
            float top = 1e9f, bottom = -1e9f;
            for (const MeshVertex& v : neck->mesh.vertices) top = std::min(top, v.position.y), bottom = std::max(bottom, v.position.y);
            Vec3f axis{0, 0, 0};
            int upper = 0;
            for (const MeshVertex& v : neck->mesh.vertices)
                if (v.position.y < top + 0.2f * (bottom - top)) axis = axis + v.position, ++upper;
            axis = axis * (1.0f / static_cast<float>(std::max(upper, 1)));
            float radius = 0.0f;
            for (const MeshVertex& v : neck->mesh.vertices)
                if (v.position.y < top + 0.2f * (bottom - top)) radius = std::max(radius, std::hypot(v.position.x - axis.x, v.position.z - axis.z));
            const float gap = 0.024f * scale * spread;
            for (const SkinSpot& s : ScatterOnSkin(neck->mesh, [&](const SkinSpot& s) {
                     const float y = (s.position.y - top) / std::max(bottom - top, 1e-6f);
                     const bool near = std::hypot(s.position.x - axis.x, s.position.z - axis.z) < std::min(1.35f * radius, 0.085f * scale);
                     return y > 0.30f && y < 0.78f && s.normal.z > -0.35f && near ? gap : 0.0f;
                 }, gap, 0x6011A001u, everywhere)) {
                const float front = std::clamp(s.normal.z, 0.0f, 1.0f);
                pushCard(*neck, s, {s.position, s.normal, Normalize(s.normal * 0.40f + down * 0.95f + back * (0.10f * (1.0f - front))),
                                   // de lado y detras, mas cortas: largas colgaban sobre los hombros como carambanos
                                   (0.050f + 0.110f * front) * (0.85f + 0.3f * rnd()), 0.046f, 0.18f, uvAt(*neck, s, false), uvAt(*neck, s, true)});
            }
            // La garganta: por encima de la gola, entre la barbilla y el pecho, el cuello va cubierto de mechones cortos y juntos
            // (de 2,6 a 4,2 cm, hacia abajo): sin ellos se veia una franja de piel gris con poros entre las dos patillas.
            const float throatGap = 0.009f * scale * spread;
            for (const SkinSpot& s : ScatterOnSkin(neck->mesh, [&](const SkinSpot& s) {
                     const float y = (s.position.y - top) / std::max(bottom - top, 1e-6f);
                     const bool near = std::hypot(s.position.x - axis.x, s.position.z - axis.z) < std::min(1.35f * radius, 0.085f * scale);
                     // La pieza del cuello mide solo unos 10 cm: toda su cara delantera, no solo lo alto.
                     return y < 0.85f && s.normal.z > -0.05f && near ? throatGap : 0.0f;
                 }, throatGap, 0x6011A004u, everywhere))
                pushCard(*neck, s, {s.position, s.normal, Normalize(s.normal * 0.45f + down * 0.90f), 0.026f + 0.016f * rnd(), 0.018f, 0.10f, uvAt(*neck, s, false),
                                   uvAt(*neck, s, true)});
        }
        // Mejillas: ya no llevan tiras. Las patillas las hacen los mismos mechones tumbados que el resto del cuerpo (AddFurTufts),
        // con su propio largo (Fur::tuftLength, curva 4^x de CheekRuff): iguales en forma, pasadas y luz que las capas.
        // Punta de la cola: el ultimo cuarto de la cola echa un penacho de tiras que siguen su eje.
        {
            std::vector<const MeshVertex*> all;
            Vec3f mean{0, 0, 0};
            for (const Pending& p : pending)
                if (p.part.rfind("cola_", 0) == 0) {
                    cardsOnAtlas = cardsOnAtlas && p.atlas;
                    for (const MeshVertex& v : p.mesh.vertices) all.push_back(&v), mean = mean + v.position;
                }
            if (all.size() > 8) {
                mean = mean * (1.0f / static_cast<float>(all.size()));
                const MeshVertex* tipVertex = all.front();
                const auto farthest = [&](const Vec3f& from) {
                    const MeshVertex* best = all.front();
                    for (const MeshVertex* v : all)
                        if (Length(v->position - from) > Length(best->position - from)) best = v;
                    return best->position;
                };
                const Vec3f tip = farthest(mean), root = farthest(tip);
                for (const MeshVertex* v : all)
                    if (Length(v->position - tip) < Length(tipVertex->position - tip)) tipVertex = v;
                const Vec3f axis = Normalize(tip - root);
                const float span = Length(tip - root);
                const float gap = 0.014f * scale * spread;
                std::uint32_t tailSeed = 0x6011A003u;
                for (const Pending& p : pending)
                    if (p.part.rfind("cola_", 0) == 0)
                        for (const SkinSpot& s : ScatterOnSkin(p.mesh, [&](const SkinSpot& s) { return Dot(s.position - root, axis) > 0.72f * span ? gap : 0.0f; }, gap,
                                                               tailSeed++, everywhere))
                            // Cortas y pegadas a la cola: largas y caidas, con la cola enroscada detras de la espalda colgaban a los lados
                            // del cuerpo como carambanos.
                            planned.push_back({s.position, s.normal, Normalize(axis * 0.92f + s.normal * 0.25f), 0.045f + 0.025f * rnd(), 0.030f, 0.05f,
                                               uvAt(p, s, false), uvAt(p, s, true)});
                // La mecha de la punta, recta hacia atras del eje: en abanico regular alrededor de el.
                const int wisps = detailed ? 8 : 4;
                const Vec3f across = Normalize(Cross(axis, std::fabs(axis.y) < 0.9f ? Vec3f{0.0f, 1.0f, 0.0f} : Vec3f{1.0f, 0.0f, 0.0f})), other = Cross(axis, across);
                for (int i = 0; i < wisps; ++i) {
                    const float a = 6.2832f * (static_cast<float>(i) + 0.3f * rnd()) / static_cast<float>(wisps);
                    const Vec3f n = across * std::cos(a) + other * std::sin(a);
                    planned.push_back({tip - axis * (0.01f * scale), n, Normalize(axis + n * 0.25f), 0.05f + 0.02f * rnd(), 0.040f, 0.05f, tipVertex->u, tipVertex->v});
                }
            }
        }
        // De abajo arriba (+Y es abajo): primero las de mas abajo.
        std::stable_sort(planned.begin(), planned.end(), [](const Planned& a, const Planned& b) { return a.root.y > b.root.y; });
        for (const Planned& c : planned) card(c.root, c.n, c.dir, c.length, c.width, c.sag, c.ru, c.rv);
        if (!cards.indices.empty()) {
            ShowBothSides(cards);
            // Del mismo color que las capas (el tono de la imagen es el de sus hebras), para que la tira case con el pelaje.
            constexpr float lift = kFurTextureLift * kFurCardImageScale;
            pending.push_back({"pelaje_cards", std::move(cards), Color{skinColor.r * lift, skinColor.g * lift, skinColor.b * lift, 1.0f}, 0.25f, AvatarFurCardsTexture(), false, 0.0f});
        }
    }
    // El pelaje del aspecto, igual en todas sus piezas (ModelPart::coatMix y coatMark): masificacion, pelos distintos, paso entre
    // colores y el color de las marcas, avivado como el de las capas.
    const auto byte = [](std::uint8_t v) { return static_cast<float>(std::lround(static_cast<float>(v) * 2.55f)); };
    // Con el pelaje cuidado, los pelos sueltos claros (furThick) y oscuros (furDark) se quedan en un tercio y en tres
    // quintos: en el pecho chisporroteaban y se leia desgrenado.
    const bool groomedCoat = AvatarFurGroomed();
    const auto groomedByte = [&](std::uint8_t v, float keep) { return byte(groomedCoat ? static_cast<std::uint8_t>(std::lround(static_cast<float>(v) * keep)) : v); };
    // Con el pelaje de textura, la masificacion no baja de 0,55: las hebras se juntan en mechones dibujados en las capas.
    const Color coatMix{AvatarFurTextured() ? std::max(static_cast<float>(look.furClump) / 100.0f, 0.55f) : static_cast<float>(look.furClump) / 100.0f, groomedByte(look.furThick, 0.35f) + 256.0f * byte(look.furGrizzle) + 65536.0f * groomedByte(look.furDark, 0.60f),
                        static_cast<float>(look.coatBlend) / 100.0f + (look.marks == AvatarMarks::Glow ? 2.0f : 0.0f) +
                            4.0f * std::round(std::clamp((1.0f - lengthFactor) / 0.75f, 0.0f, 1.0f) * 15.0f) +  // lo corto (mesh.hlsl)
                            (AvatarFurTextured() ? 64.0f : 0.0f),  // +64: pelaje de textura (mesh.hlsl pinta los mechones en las capas)
                        0.0f};
    const Rgb markRgb = look.markRgb;
    // En a, el grosor de las marcas y la zona clara (0 a 100 cada uno) en una cifra por debajo de 0,5 (va a surfaceA.x, que por
    // encima de 0,5 seria un asteroide; mesh.hlsl la deshace): 1 + grosor + 101 x zona clara, entre 10202, x 0,49. 0: los de serie.
    const float markShape = static_cast<float>(1 + look.markWidth + 101 * look.lightTone) / 10202.0f * 0.49f;
    const Color coatMark{markRgb[0] / 255.0f * kFurTextureLift, markRgb[1] / 255.0f * kFurTextureLift, markRgb[2] / 255.0f * kFurTextureLift, markShape};
    const bool furCover = std::any_of(pending.begin(), pending.end(), [](const Pending& p) { return p.furCover; });
    for (Pending& p : pending) {
        b.Add(p.part, p.mesh, {}, {}, p.color, p.emissive, false);
        if (furCover) b.FurCover();
        if (p.texture) b.Paint(p.texture);
        if (p.blink) b.Blinks();
        if ((p.part == "ojos" || p.part.rfind("globo_", 0) == 0) && p.texture != 0 && p.texture == AvatarLivingEyeTexture()) b.LivingEye(LivingEyeFor(look.race));
        // Las tiras de pelo no llevan capas, pero se mojan como el resto del pelaje (tipo 3).
        const bool cardHair = p.part.rfind("cards_", 0) == 0 || p.part == "pelaje_cards" || p.part.rfind("pelaje_mechones", 0) == 0;
        // Las tiras generadas aqui llevan en la segunda UV la de su raiz: con mapa de zonas, toman su color (tipo 4).
        // Los mechones tumbados: como una tira (tipo 3, o 4 con el color de su raiz); la altura 1 solo le sirve a GameLayer
        // para quitarlos de lejos, con las capas de arriba.
        // Los mechones 3D macizos: opacos (sin Soften), tipo 5, o 6 con el color de su raiz por el mapa de zonas (mesh.hlsl).
        if (p.part == "pelaje_aletas") {
            // B: el estilo del contorno (mesh.hlsl).
            b.Coat(Color{7.0f, 0.0f, static_cast<float>(AvatarFurOutline()), 0.0f}, zoneMap, coatMix, Color{coatMark.r * kFurCardImageScale, coatMark.g * kFurCardImageScale, coatMark.b * kFurCardImageScale, coatMark.a});
            b.Soften();
            continue;
        }
        const bool solidLock = p.part.rfind("pelaje_macizo", 0) == 0;
        if (solidLock) {
            const bool zones = zoneMap && p.atlas;
            b.Coat(Color{zones ? 6.0f : 5.0f, 0.0f, 0.0f, 0.0f}, zones ? zoneMap : 0, coatMix,
                   Color{coatMark.r * kFurCardImageScale, coatMark.g * kFurCardImageScale, coatMark.b * kFurCardImageScale, coatMark.a});
            continue;
        }
        if (p.part.rfind("pelaje_mechones", 0) == 0) {
            const bool zones = zoneMap && p.atlas;
            // B = 1: mechon detallado (su imagen ya trae los pelos claros y oscuros; mesh.hlsl no le anade los suyos).
            const float detail = p.part.find("_detalle") != std::string::npos ? 1.0f : 0.0f;
            b.Coat(Color{zones ? 4.0f : 3.0f, 1.0f, detail, 0.0f}, zones ? zoneMap : 0, coatMix,
                   Color{coatMark.r * kFurCardImageScale, coatMark.g * kFurCardImageScale, coatMark.b * kFurCardImageScale, coatMark.a});
        } else if (cardHair && p.part == "pelaje_cards" && zoneMap && cardsOnAtlas)
            b.Coat(Color{4.0f, 0.0f, 0.0f, 0.0f}, zoneMap, coatMix, Color{coatMark.r * kFurCardImageScale, coatMark.g * kFurCardImageScale, coatMark.b * kFurCardImageScale, coatMark.a});
        else if (cardHair) b.Coat(Color{3.0f, 0.0f, 0.0f, 0.0f}, 0, coatMix);
        else if (p.coat.r > 0.0f) b.Coat(p.coat, p.bake, coatMix, coatMark);
        // Cejas, pestanas, tiras de pelo y capas del pelaje: pelos finos que se desvanecen en el borde, no un recorte duro. Las
        // capas (pelaje_N) se crean de dentro afuera y la tuberia suave las dibuja en orden de malla: se funden en ese orden.
        const bool shellLayer = p.part.rfind("pelaje_", 0) == 0 && !cardHair;
        if (cardHair || shellLayer || p.part.rfind("cejas_", 0) == 0 || p.part.rfind("pestanas_", 0) == 0) b.Soften();
    }
    return b.Done();
}

ModelRef MakeAvatar(const MeshUpload& upload, const AvatarLook& raw, const std::string& name, bool seated) {
    const AvatarLook look = Sanitized(raw);
    // Sentado aun va con las piezas de siempre: el modelo de Blender no dobla las piernas todavia.
    if (!seated)
        if (const auto rig = CurrentAvatarRig()) return MakeOrganicAvatar(upload, *rig, look, name);
    Builder b(upload, 0, name);
    const auto color = [](const Rgb& c) { return Color{c[0] / 255.0f, c[1] / 255.0f, c[2] / 255.0f, 1.0f}; };
    const Color suit = color(look.suit), trim = color(look.trim), skin = color(SkinTone(look.skin)), visor = color(look.visor);
    const float k = look.heightCm / 180.0f;  // escala de alto
    const float w = AvatarBodyWidth(look);  // de ancho
    // en los ejes del motor arriba es -Y: sentado, todo lo de cintura arriba sube (y menos negativa) y se echa atras
    const float lift = seated ? 0.29f : 0.0f, back = seated ? -0.04f : 0.0f;
    const auto box = [&](const char* part, float x, float y, float z, const Vec3f& at, const Color& c, float glow = 0.35f) {
        b.Add(part, MakeBox(x * w, y * k, z * w), {at.x * w, at.y * k + lift, at.z * w + back}, {}, c, glow, false);
    };
    const auto leg = [&](const char* part, float x, float y, float z, const Vec3f& at, const Color& c) {
        b.Add(part, MakeBox(x * w, y, z), {at.x * w, at.y, at.z}, {}, c, 0.35f, false);
    };
    if (!seated) {
        box("pierna_i", 0.16f, 0.82f, 0.18f, {-0.11f, -0.41f, 0}, suit);
        box("pierna_d", 0.16f, 0.82f, 0.18f, {0.11f, -0.41f, 0}, suit);
        box("bota_i", 0.19f, 0.14f, 0.30f, {-0.11f, -0.07f, 0.04f}, trim);
        box("bota_d", 0.19f, 0.14f, 0.30f, {0.11f, -0.07f, 0.04f}, trim);
    } else {
        for (const float x : {-0.11f, 0.11f}) {
            leg(x < 0 ? "muslo_i" : "muslo_d", 0.17f, 0.17f, 0.46f, {x, -0.60f, 0.2f}, suit);
            leg(x < 0 ? "pierna_i" : "pierna_d", 0.16f, 0.52f, 0.17f, {x, -0.30f, 0.42f}, suit);
            leg(x < 0 ? "bota_i" : "bota_d", 0.19f, 0.14f, 0.30f, {x, -0.07f, 0.48f}, trim);
        }
    }
    box("cinturon", 0.48f, 0.08f, 0.28f, {0, -0.84f, 0}, trim);
    box("torso", 0.46f, 0.60f, 0.26f, {0, -1.13f, 0}, suit);
    box("pecho", 0.30f, 0.14f, 0.04f, {0, -1.25f, 0.14f}, trim);
    box("luz_pecho", 0.06f, 0.04f, 0.02f, {0.09f, -1.25f, 0.165f}, visor, 2.0f);
    box("hombro_i", 0.16f, 0.08f, 0.24f, {-0.30f, -1.42f, 0}, trim);
    box("hombro_d", 0.16f, 0.08f, 0.24f, {0.30f, -1.42f, 0}, trim);
    box("brazo_i", 0.11f, 0.60f, 0.12f, {-0.30f, -1.12f, 0}, suit);
    box("brazo_d", 0.11f, 0.60f, 0.12f, {0.30f, -1.12f, 0}, suit);
    box("mano_i", 0.10f, 0.10f, 0.10f, {-0.30f, -0.78f, 0}, look.helmet == AvatarHelmet::None ? skin : trim);
    box("mano_d", 0.10f, 0.10f, 0.10f, {0.30f, -0.78f, 0}, look.helmet == AvatarHelmet::None ? skin : trim);
    box("cuello", 0.12f, 0.08f, 0.12f, {0, -1.47f, 0}, skin);
    // La cabeza y lo que lleva encima.
    const Vec3f head{0, -1.60f * k + lift, back};
    switch (look.helmet) {
        case AvatarHelmet::Visor:
            b.Add("cabeza", MakeSphere(0.12f * w, 16), head, {}, skin, 0.35f, false);
            box("visor", 0.18f, 0.06f, 0.04f, {0, -1.62f, 0.11f}, visor, 2.0f);
            break;
        case AvatarHelmet::Closed:
        case AvatarHelmet::Crest:
            b.Add("casco", MakeSphere(0.155f * w, 18), head, {}, suit, 0.35f, false);
            box("visor", 0.20f, 0.09f, 0.06f, {0, -1.61f, 0.12f}, visor, 2.2f);
            box("aro_casco", 0.26f, 0.04f, 0.26f, {0, -1.48f, 0}, trim);
            if (look.helmet == AvatarHelmet::Crest) box("cresta", 0.04f, 0.10f, 0.30f, {0, -1.78f, -0.02f}, trim, 0.6f);
            break;
        case AvatarHelmet::None:
        default:
            b.Add("cabeza", MakeSphere(0.12f * w, 16), head, {}, skin, 0.35f, false);
            box("pelo", 0.22f, 0.08f, 0.22f, {0, -1.70f, -0.02f}, trim);
            box("ojos", 0.14f, 0.02f, 0.02f, {0, -1.62f, 0.115f}, Color{0.05f, 0.05f, 0.06f, 1.0f}, 0.2f);
            break;
    }
    // A la espalda.
    switch (look.pack) {
        case AvatarPack::Backpack:
            box("mochila", 0.36f, 0.42f, 0.14f, {0, -1.15f, -0.19f}, Color{0.40f, 0.42f, 0.46f, 1.0f});
            break;
        case AvatarPack::Tanks:
            for (const float x : {-0.09f, 0.09f}) {
                box(x < 0 ? "tanque_i" : "tanque_d", 0.14f, 0.50f, 0.14f, {x, -1.15f, -0.21f}, trim);
                box(x < 0 ? "valvula_i" : "valvula_d", 0.06f, 0.06f, 0.06f, {x, -1.43f, -0.21f}, visor, 1.6f);
            }
            break;
        default: break;
    }
    return b.Done();
}

}  // namespace

ModelRef BuildAvatar(const MeshUpload& upload, const AvatarLook& look, const std::string& name) { return MakeAvatar(upload, look, name, false); }
ModelRef BuildSeatedAvatar(const MeshUpload& upload, const AvatarLook& look, const std::string& name) { return MakeAvatar(upload, look, name, true); }

ModelRef BuildFurSwatch(const MeshUpload& upload, const AvatarLook& raw, const std::string& name) {
    const AvatarLook look = Sanitized(raw);
    Builder b(upload, 0, name);
    if (!AvatarFurTexture()) return b.Done();
    // Un cuadrado plano de 45 cm de lado, de cara a +Z. El largo del pelo es un relieve: lomas de pelo largo (hasta 6 cm) con
    // bordes suaves sobre un fondo corto (3 mm), una cresta alargada y una zona media. Asi se ve como pasa de corto a largo.
    constexpr int kSide = 110;
    constexpr float kSize = 0.45f, kShort = 0.003f, kMaxLength = 0.060f, kBodyLength = 0.015f;
    struct Hill {
        float x, y, rx, ry, height;
    };
    constexpr Hill kHills[] = {
        // Las dos primeras cortan el borde (arriba y abajo): vistas en rasante, su pelo largo tiene que asomar en la silueta.
        {-0.10f, -0.19f, 0.08f, 0.08f, 1.00f},  // loma redonda de pelo largo
        {0.10f, 0.20f, 0.13f, 0.06f, 1.00f},    // cresta alargada
        {0.12f, -0.12f, 0.05f, 0.05f, 0.40f},   // zona media, pequena
        {-0.12f, 0.13f, 0.06f, 0.09f, 0.25f},   // apenas mas largo que el fondo
    };
    MeshData base;
    std::vector<float> lengths;
    for (int j = 0; j <= kSide; ++j)
        for (int i = 0; i <= kSide; ++i) {
            const float x = (static_cast<float>(i) / kSide - 0.5f) * kSize, y = (static_cast<float>(j) / kSide - 0.5f) * kSize;
            MeshVertex v;
            v.position = {x, y, 0.0f};
            v.normal = {0.0f, 0.0f, 1.0f};
            // La hebra mide kFurStrandTile por baldosa: u y v en baldosas (v hacia +Y, como cae el pelo).
            v.u = x / kFurStrandTile;
            v.v = y / kFurStrandTile;
            float rise = 0.0f;
            for (const Hill& h : kHills) {
                const float dx = (x - h.x) / h.rx, dy = (y - h.y) / h.ry;
                rise = std::max(rise, h.height * std::exp(-2.0f * (dx * dx + dy * dy)));
            }
            const float length = kShort + (kMaxLength - kShort) * rise;
            v.v2 = PackHalves(1.0f, length);
            lengths.push_back(length);
            base.vertices.push_back(v);
        }
    for (int j = 0; j < kSide; ++j)
        for (int i = 0; i < kSide; ++i) {
            const std::uint32_t a = static_cast<std::uint32_t>(j * (kSide + 1) + i), c = a + kSide + 1;
            for (const std::uint32_t k : {a, a + 1u, c, a + 1u, c + 1u, c}) base.indices.push_back(k);  // de cara a +Z
        }
    const Rgb tone = SkinTone(look.skin, look.race == AvatarRace::Human ? AvatarRace::Feline : look.race);
    const Color color{tone[0] / 255.0f * kFurTextureLift, tone[1] / 255.0f * kFurTextureLift, tone[2] / 255.0f * kFurTextureLift, 1.0f};
    const auto byte = [](std::uint8_t v) { return static_cast<float>(std::lround(static_cast<float>(v) * 2.55f)); };
    const Color coatMix{static_cast<float>(look.furClump) / 100.0f, byte(look.furThick) + 256.0f * byte(look.furGrizzle) + 65536.0f * byte(look.furDark), 0.0f, 0.0f};
    b.Add("muestra_base", base, {}, {}, color, 0.25f, false);  // 0,25 como las piezas de pelaje del tripulante
    b.Paint(AvatarFurTexture());
    b.Coat(Color{1.0f, 0.0f, 1.0f, 0.0f}, 0, coatMix);
    // Las capas, como en MakeOrganicAvatar: hacia fuera, tumbadas a favor del pelo (+Y) y cayendo por su peso; el pelo largo
    // (respecto al del cuerpo) se tumba y cae mas.
    const int layers = AvatarFurQuality() == FurQuality::Detailed ? kFurLayers : 3;
    for (int k = 1; k <= layers; ++k) {
        const int image = layers == kFurLayers ? k : k * (kFurLayers / 3);
        const float t = static_cast<float>(image) / static_cast<float>(kFurLayers);
        MeshData shell = base;
        for (std::size_t m = 0; m < shell.vertices.size(); ++m) {
            MeshVertex& v = shell.vertices[m];
            const Vec3f n = v.normal;
            const float longness = std::clamp(std::log2(std::max(lengths[m], 1e-6f) / kBodyLength) * 0.5f, 0.0f, 1.0f);
            Vec3f flow{0.0f, 1.0f, 0.0f};
            flow = flow - n * Dot(flow, n);
            const float lean = (0.85f + 0.55f * longness) * std::pow(t, 1.6f);
            v.position = v.position + (n * t * (1.0f - 0.25f * longness) + flow * lean + Vec3f{0.0f, (0.25f + 0.45f * longness) * t * t, 0.0f}) * lengths[m];
        }
        // Donde el pelo no llega a 0,1 mm la capa quedaria pegada a la base: fuera.
        shell.indices.clear();
        for (std::size_t i = 0; i + 2 < base.indices.size(); i += 3)
            if (std::max({lengths[base.indices[i]], lengths[base.indices[i + 1]], lengths[base.indices[i + 2]]}) > 1e-4f)
                for (int c = 0; c < 3; ++c) shell.indices.push_back(base.indices[i + c]);
        b.Add("pelaje_" + std::to_string(image), shell, {}, {}, color, 0.25f, false);
        b.Paint(AvatarFurTexture());
        b.Coat(Color{1.0f, t, 1.0f, 0.0f}, 0, coatMix);
        b.Soften();
    }
    // Los mechones tumbados, como en el tripulante con todas las capas.
    if (layers == kFurLayers && AvatarFurCardsTexture()) {
        MeshData tufts;
        const std::vector<float> full(lengths.size(), 1.0f), none(lengths.size(), 0.0f);
        AddFurTufts(tufts, base, lengths, full, none, [](const Vec3f&, const Vec3f&) { return Vec3f{0.0f, 1.0f, 0.0f}; }, 1u,
                    [](std::uint32_t, std::uint32_t, std::uint32_t) { return false; });
        if (!tufts.indices.empty()) {
            b.Add("pelaje_mechones", tufts, {}, {}, Color{color.r * kFurCardImageScale, color.g * kFurCardImageScale, color.b * kFurCardImageScale, 1.0f}, 0.25f, false);
            b.Paint(AvatarFurCardsTexture());
            b.Coat(Color{3.0f, 1.0f, 0.0f, 0.0f}, 0, coatMix);
            b.Soften();
        }
    }
    return b.Done();
}

ModelRef BuildSeatHarness(const MeshUpload& upload, const AvatarLook& raw, const std::string& name) {
    // Las mismas medidas que MakeAvatar sentado: k escala la altura, w la anchura y el grueso; arriba es -Y.
    const AvatarLook look = Sanitized(raw);
    const float k = look.heightCm / 180.0f;
    const float w = AvatarBodyWidth(look);
    const float lift = 0.29f, back = -0.04f;
    const auto at = [&](float x, float y, float z) { return Vec3f{x * w, y * k + lift, z * w + back}; };
    Builder b(upload, 0, name);
    const Color strap{0.05f, 0.055f, 0.07f, 1.0f}, metal{0.62f, 0.64f, 0.68f, 1.0f}, amber{1.0f, 0.45f, 0.15f, 1.0f};
    // Una cinta recta de p a q, de ancho wd, por encima de la ropa.
    const auto cinta = [&](const char* part, const Vec3f& p, const Vec3f& q, float wd) {
        const Vec3f d = q - p;
        const float len = Length(d);
        if (len < 1e-4f) return;
        // el giro que lleva +Z a la direccion de la cinta
        const Vec3f dir = d * (1.0f / len), z{0, 0, 1};
        const Vec3f axis = Cross(z, dir);
        const float sine = Length(axis), cosine = Dot(z, dir);
        const Quatf turn = sine < 1e-5f ? (cosine > 0 ? Quatf{} : Quatf::FromAxisAngle({0, 1, 0}, 3.1415927f)) : Quatf::FromAxisAngle(axis * (1.0f / sine), std::atan2(sine, cosine));
        b.Add(part, MakeBox(wd * w, 0.012f, len), (p + q) * 0.5f, turn, strap, 0.35f, false);
    };
    const float front = 0.13f + 0.012f;                     // el pecho (torso de 0,26 de fondo) y un poco mas
    const Vec3f buckle = at(0.0f, -1.02f, front + 0.01f);
    for (const float s : {-1.0f, 1.0f}) {
        const Vec3f behind = at(s * 0.12f, -1.43f, -0.15f), top = at(s * 0.13f, -1.47f, 0.0f), chest = at(s * 0.12f, -1.38f, front);
        cinta(s < 0 ? "tirante_i_atras" : "tirante_d_atras", behind, top, 0.05f);
        cinta(s < 0 ? "tirante_i_hombro" : "tirante_d_hombro", top, chest, 0.05f);
        cinta(s < 0 ? "tirante_i" : "tirante_d", chest, buckle + Vec3f{s * 0.03f * w, 0, 0}, 0.05f);
        // el cinturon, de la cadera a la hebilla, por los costados del asiento
        const Vec3f hip = at(s * 0.25f, -0.84f, 0.0f), belly = at(s * 0.16f, -0.86f, front);
        cinta(s < 0 ? "cinturon_i_lado" : "cinturon_d_lado", hip, belly, 0.055f);
        cinta(s < 0 ? "cinturon_i" : "cinturon_d", belly, buckle - Vec3f{0, -0.0f, 0} + Vec3f{s * 0.04f * w, (-0.86f + 1.02f) * k, 0}, 0.055f);
        b.Add(s < 0 ? "ajustador_i" : "ajustador_d", MakeBox(0.06f * w, 0.03f, 0.02f), chest + Vec3f{0, 0.05f * k, 0.01f}, {}, metal, 0.35f, false);
    }
    // la cincha de entre las piernas y la hebilla redonda, con su piloto
    cinta("cincha", at(0.0f, -0.62f, 0.32f), buckle, 0.05f);
    b.Add("hebilla", MakeCylinder(0.07f * w, 0.03f, 16), buckle + Vec3f{0, 0, 0.012f}, Quatf::FromAxisAngle({1, 0, 0}, 1.5707963f), metal, 0.35f, false);
    b.Add("hebilla_luz", MakeCylinder(0.035f * w, 0.006f, 12), buckle + Vec3f{0, 0, 0.03f}, Quatf::FromAxisAngle({1, 0, 0}, 1.5707963f), amber, 2.0f, false);
    return b.Done();
}

// Viga en I de 1 de largo, de z = 0 a z = 1: asoma desde donde nace.
MeshData MakeGirder() {
    MeshData m;
    AppendMesh(m, MakeBox(0.12f, 0.018f, 1.0f), {0, 0.05f, 0.5f});
    AppendMesh(m, MakeBox(0.12f, 0.018f, 1.0f), {0, -0.05f, 0.5f});
    AppendMesh(m, MakeBox(0.016f, 0.1f, 1.0f), {0, 0, 0.5f});
    // Un tramo doblado al final: lo que queda de una cuaderna arrancada.
    MeshData bent;
    AppendMesh(bent, MakeBox(0.12f, 0.018f, 0.35f), {0, 0.05f, 0.175f});
    AppendMesh(bent, MakeBox(0.016f, 0.1f, 0.35f), {0, 0, 0.175f});
    AppendMesh(m, bent, {0, 0, 0.98f}, Quatf::FromAxisAngle({1, 0, 0}, 0.6f));
    return m;
}

// Chapa del casco arrancada: dos planchas en angulo, como un petalo abierto.
MeshData MakePlate() {
    MeshData m;
    AppendMesh(m, MakeBox(0.55f, 0.025f, 0.55f), {0, 0, 0.275f});
    AppendMesh(m, MakeBox(0.45f, 0.025f, 0.5f), {0.04f, 0.1f, 0.75f}, Quatf::FromAxisAngle({1, 0, 0}, -0.45f));
    return m;
}

// Astilla: una roca aplastada y estirada, de ~1 de largo.
MeshData MakeShard() {
    MeshData m = MakeAsteroid(97u, 1);
    for (MeshVertex& v : m.vertices) v.position = {v.position.x * 0.22f, v.position.y * 0.08f, v.position.z * 0.5f};
    ComputeNormals(m);
    return m;
}

// Capsula de escape: un cilindro con dos casquetes, de 2 de largo a lo largo de +Z y 1 de diametro.
MeshData MakePod() {
    MeshData m;
    AppendMesh(m, MakeCylinder(0.5f, 1.0f, 12), {0, 0, 0}, Quatf::FromAxisAngle({1, 0, 0}, 1.5707963f));
    AppendMesh(m, MakeSphere(0.5f, 12), {0, 0, 0.5f});
    AppendMesh(m, MakeSphere(0.5f, 12), {0, 0, -0.5f});
    return m;
}

namespace {

// Una nave de un .gltf, la propia o una alienigena: piezas centradas en su caja y con sus triangulos.
ModelRef LoadHullModel(const std::string& path, const std::string& name, const MeshUpload& upload, const std::function<TextureId(const std::string&)>& texture, std::string* error) {
    std::vector<ImportedPart> parts;
    if (!LoadGltf(path, parts, error)) return nullptr;
    if (parts.empty()) {
        if (error) *error = "el archivo no tiene mallas";
        return nullptr;
    }
    auto model = std::make_shared<ModelAsset>();
    model->name = name;
    for (ImportedPart& imported : parts) {
        MeshData& mesh = imported.mesh;
        if (mesh.vertices.empty() || mesh.indices.empty()) continue;
        // Cada pieza se centra en su caja: asi su posicion dice donde esta y a que zona pertenece.
        Vec3f low = mesh.vertices[0].position, high = low;
        for (const MeshVertex& v : mesh.vertices) {
            low = {std::min(low.x, v.position.x), std::min(low.y, v.position.y), std::min(low.z, v.position.z)};
            high = {std::max(high.x, v.position.x), std::max(high.y, v.position.y), std::max(high.z, v.position.z)};
        }
        const Vec3f center = (low + high) * 0.5f;
        for (MeshVertex& v : mesh.vertices) v.position = v.position - center;
        SubdivideLongEdges(mesh, kShipEdge, 120000);  // solo parte lo que tenga caras enormes
        ModelPart p;
        p.name = imported.name;
        p.mesh = upload(mesh);
        p.position = center;
        p.radius = MeshRadius(mesh);
        p.color = imported.color;
        // Blender exporta intensidades de 2 a 20; aqui el brillo de la maqueta va de 1,5 a 3.
        p.emissive = std::min(imported.emissive * kEmissiveScale, kEmissiveMaximum);
        if (texture && !imported.texturePath.empty()) p.texture = texture(imported.texturePath);
        p.collision = std::make_shared<const MeshData>(mesh);
        model->parts.push_back(std::move(p));
    }
    if (model->parts.empty()) {
        if (error) *error = "ninguna malla tenia triangulos";
        return nullptr;
    }
    return model;
}

}  // namespace

ModelRef LoadShipModel(const std::string& path, const MeshUpload& upload, const std::function<TextureId(const std::string&)>& texture, std::string* error) {
    return LoadHullModel(path, "Nave Epsilon", upload, texture, error);
}

ModelRef LoadAlienShipModel(const std::string& path, const std::string& name, const MeshUpload& upload, const std::function<TextureId(const std::string&)>& texture, std::string* error) {
    return LoadHullModel(path, name, upload, texture, error);
}

ModelRef NeutralColors(const ModelAsset& hostile) {
    // Los colores de las maquetas (BuildAlienShip): la piel hostil, rojiza y oscura, pasa a la verdosa
    // conservando cuanto mas clara u oscura es cada pieza; lo que brilla, a turquesa.
    const Color hostileSkin{0.16f, 0.07f, 0.09f, 1.0f}, neutralSkin{0.46f, 0.62f, 0.60f, 1.0f}, neutralLight{0.30f, 1.0f, 0.82f, 1.0f};
    const auto luminance = [](const Color& c) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; };
    auto model = std::make_shared<ModelAsset>(hostile);
    model->name = hostile.name + " (neutral)";
    for (ModelPart& p : model->parts) {
        if (p.emissive > 0.0f) {
            p.color = neutralLight;
            continue;
        }
        const float k = std::clamp(luminance(p.color) / luminance(hostileSkin), 0.3f, 2.0f);
        p.color = {std::min(neutralSkin.r * k, 1.0f), std::min(neutralSkin.g * k, 1.0f), std::min(neutralSkin.b * k, 1.0f), p.color.a};
    }
    return model;
}

const char* TurretModelName(ShipModuleKind kind) {
    switch (kind) {
        case ShipModuleKind::PointDefensePlatform: return "defensa_puntual";
        case ShipModuleKind::CoilgunLight: return "coilgun_ligera";
        case ShipModuleKind::CoilgunHeavy: return "coilgun_pesada";
        case ShipModuleKind::RailSpinalLight: return "espinal_ligera";
        case ShipModuleKind::RailSpinalHeavy: return "espinal_pesada";
        case ShipModuleKind::Rail360Light: return "railgun360_ligera";
        case ShipModuleKind::Rail360Heavy: return "railgun360_pesada";
        // Las tres bahias de cada tamano comparten lanzador.
        case ShipModuleKind::BayLight10:
        case ShipModuleKind::BayLight25:
        case ShipModuleKind::BayLight50: return "misiles_ligera";
        case ShipModuleKind::BayHeavy10:
        case ShipModuleKind::BayHeavy25:
        case ShipModuleKind::BayHeavy50: return "misiles_pesada";
        case ShipModuleKind::NuclearLight: return "nuclear_ligera";
        case ShipModuleKind::NuclearHeavy: return "nuclear_pesada";
        default: return nullptr;
    }
}

const ModelRef& TurretModelFor(const GameAssets& assets, ShipModuleKind kind, ShipClassId classId) {
    const std::size_t k = static_cast<std::size_t>(kind);
    if ((classId == ShipClassId::Drone || classId == ShipClassId::Corvette) && assets.smallModuleModels[k]) return assets.smallModuleModels[k];
    return assets.moduleModels[k];
}

ModelRef LoadGltfModel(const std::string& path, const std::string& name, const MeshUpload& upload, const std::function<TextureId(const std::string&)>& texture, std::string* error) {
    std::vector<ImportedPart> parts;
    if (!LoadGltf(path, parts, error)) return nullptr;
    auto model = std::make_shared<ModelAsset>();
    model->name = name;
    for (ImportedPart& imported : parts) {
        MeshData& mesh = imported.mesh;
        if (mesh.vertices.empty() || mesh.indices.empty()) continue;
        Vec3f low = mesh.vertices[0].position, high = low;
        for (const MeshVertex& v : mesh.vertices) {
            low = {std::min(low.x, v.position.x), std::min(low.y, v.position.y), std::min(low.z, v.position.z)};
            high = {std::max(high.x, v.position.x), std::max(high.y, v.position.y), std::max(high.z, v.position.z)};
        }
        const Vec3f center = (low + high) * 0.5f;
        for (MeshVertex& v : mesh.vertices) v.position = v.position - center;
        ModelPart p;
        p.name = imported.name;
        p.mesh = upload(mesh);
        p.position = center;
        p.radius = MeshRadius(mesh);
        p.color = imported.color;
        p.emissive = std::min(imported.emissive * kEmissiveScale, kEmissiveMaximum);
        if (texture && !imported.texturePath.empty()) p.texture = texture(imported.texturePath);
        model->parts.push_back(std::move(p));
    }
    if (model->parts.empty()) {
        if (error) *error = "ninguna malla tenia triangulos";
        return nullptr;
    }
    return model;
}

void LoadStationAndDrones(GameAssets& a, const std::string& folder, const MeshUpload& upload, const std::function<TextureId(const std::string&)>& texture, std::string* log) {
    const auto note = [&](const std::string& line) {
        if (log) *log += line + "\n";
    };
    std::error_code ignored;
    std::string error;
    const std::string station = folder + "estacion.gltf";
    if (std::filesystem::exists(station, ignored)) {
        if (ModelRef model = LoadGltfModel(station, "Estacion origami", upload, texture, &error)) {
            auto animation = std::make_shared<ModelAnimation>();
            if (LoadGltfAnimation(station, "despliegue", *animation, 24.0, &error)) {
                std::map<std::string, int> index;
                for (std::size_t i = 0; i < animation->parts.size(); ++i) index[animation->parts[i]] = static_cast<int>(i);
                a.origamiTrack.clear();
                for (const ModelPart& p : model->parts) {
                    const auto found = index.find(p.name);
                    a.origamiTrack.push_back(found == index.end() ? -1 : found->second);
                }
                a.origamiDeploy = animation;
            } else {
                note("Estacion origami sin animacion: " + error);
            }
            a.origami = model;
        } else {
            note("No se pudo cargar la estacion origami: " + error);
        }
    } else {
        note("Sin " + station + ": la origami usa la maqueta de la central.");
    }
    const std::string mainStation = folder + "estacion_principal.gltf";
    if (std::filesystem::exists(mainStation, ignored)) {
        if (ModelRef model = LoadGltfModel(mainStation, "Estacion principal", upload, texture, &error))
            a.mainStation = model;
        else
            note("No se pudo cargar la estacion principal: " + error);
    }
    const std::string bay = folder + "bahia_drones.gltf";
    if (std::filesystem::exists(bay, ignored)) {
        if (ModelRef model = LoadGltfModel(bay, "Bahia de drones", upload, texture, &error)) {
            a.droneBay = model;
            std::vector<ImportedMarker> markers;
            if (LoadGltfMarkers(bay, markers, &error)) {
                std::vector<Vec3f> spots;
                for (const char* wanted : {"dron_1", "dron_2"})
                    for (const ImportedMarker& m : markers)
                        if (m.name == wanted) spots.push_back(m.position);
                if (spots.size() == 2) a.droneSpots = spots;
            }
        } else {
            note("No se pudo cargar la bahia de drones: " + error);
        }
    }
    const std::string drone = folder + "dron.gltf";
    if (std::filesystem::exists(drone, ignored)) {
        if (ModelRef model = LoadGltfModel(drone, "Dron minero", upload, texture, &error)) a.drone = model;
        else note("No se pudo cargar el dron: " + error);
    }
}

namespace {
// Las zonas de un modelo alienigena: su forma y la zona de cada pieza, en su orden.
void RebuildAlienZones(GameAssets& a, AlienModel model) {
    const std::size_t m = static_cast<std::size_t>(model);
    const ModelAsset& asset = *AlienModelAsset(a, model);
    a.alienZones[m] = BuildAlienZoneLayout(asset, model);
    a.alienPartZones[m].clear();
    for (const ModelPart& p : asset.parts) a.alienPartZones[m].push_back(AlienZoneOfPart(p.name, p.position));
}
}  // namespace

std::string HumanShipFile(ShipClassId id, ShipVariant variant) {
    static const char* const kStems[kShipClassCount] = {"", "corveta", "fragata", "crucero", "destructor", "acorazado", "carguero", "supercarguero", "capital", "capital_suprema"};
    const int c = static_cast<int>(id);
    if (c < 0 || c >= kShipClassCount || !kStems[c][0]) return {};
    if (id == ShipClassId::Frigate && variant == ShipVariant::Normal) return {};
    std::string file = kStems[c];
    if (variant == ShipVariant::Light) file += "_ligera";
    if (variant == ShipVariant::Heavy) file += "_pesada";
    return file + ".gltf";
}

void LoadHumanShipModels(GameAssets& a, const std::string& folder, const MeshUpload& upload, const std::function<TextureId(const std::string&)>& texture, std::string* log) {
    std::error_code ignored;
    for (int c = 0; c < kShipClassCount; ++c)
        for (int v = 0; v < kShipVariantCount; ++v) {
            const std::string file = HumanShipFile(static_cast<ShipClassId>(c), static_cast<ShipVariant>(v));
            if (file.empty() || !std::filesystem::exists(folder + file, ignored)) continue;
            std::string error;
            ModelRef model = LoadShipModel(folder + file, upload, texture, &error);
            if (!model) {
                if (log) *log += "No se pudo cargar " + folder + file + ": " + error + "\n";
                continue;
            }
            a.humanClassShips[static_cast<std::size_t>(c * kShipVariantCount + v)] = model;
        }
}

const ModelRef& HumanShipModel(const GameAssets& a, ShipClassId id, ShipVariant variant) {
    const int c = static_cast<int>(id), v = static_cast<int>(variant);
    if (c >= 0 && c < kShipClassCount && v >= 0 && v < kShipVariantCount) {
        const ModelRef& own = a.humanClassShips[static_cast<std::size_t>(c * kShipVariantCount + v)];
        if (own) return own;
    }
    return a.ship;
}

void LoadCombatModels(GameAssets& a, const std::string& folder, const MeshUpload& upload, const std::function<TextureId(const std::string&)>& texture, std::string* log) {
    const auto note = [&](const std::string& line) {
        if (log) *log += line + "\n";
    };
    std::error_code ignored;
    std::string error;
    static const char* const kFiles[kAlienClassModelCount] = {"alien_dron.gltf", "alien_corveta.gltf", "alien_fragata.gltf"};
    static const char* const kNames[kAlienClassModelCount] = {"Dron alienigena", "Corveta alienigena", "Fragata alienigena"};
    for (int i = 0; i < kAlienClassModelCount; ++i) {
        const std::string path = folder + kFiles[i];
        if (!std::filesystem::exists(path, ignored)) {
            note("Sin " + path + ": la " + std::string(kShipClassNames[i]) + " alienigena usa la maqueta.");
            continue;
        }
        ModelRef model = LoadAlienShipModel(path, kNames[i], upload, texture, &error);
        if (!model) {
            note("No se pudo cargar " + path + ": " + error);
            continue;
        }
        const ShipClassId id = static_cast<ShipClassId>(i);
        a.hostileClassShips[static_cast<std::size_t>(i)] = model;
        a.neutralClassShips[static_cast<std::size_t>(i)] = NeutralColors(*model);
        RebuildAlienZones(a, ClassModel(id, true));
        RebuildAlienZones(a, ClassModel(id, false));
    }

    // Las torretas pequenas (dron y corveta): mismos prefijos, solo los tipos que hay en el archivo.
    const std::string small = folder + "torretas_pequenas.gltf";
    if (std::filesystem::exists(small, ignored)) {
        if (const ModelRef smallAll = LoadGltfModel(small, "Torretas pequenas", upload, texture, &error)) {
            for (int k = 0; k < static_cast<int>(ShipModuleKind::Count); ++k) {
                const char* name = TurretModelName(static_cast<ShipModuleKind>(k));
                if (!name) continue;
                const std::string prefix = std::string(name) + "_";
                auto model = std::make_shared<ModelAsset>();
                model->name = std::string(name) + " (pequena)";
                for (const ModelPart& p : smallAll->parts)
                    if (p.name.rfind(prefix, 0) == 0) model->parts.push_back(p);
                if (!model->parts.empty()) a.smallModuleModels[static_cast<std::size_t>(k)] = model;
            }
        } else {
            note("No se pudo cargar " + small + ": " + error);
        }
    }

    const std::string turrets = folder + "torretas.gltf";
    if (!std::filesystem::exists(turrets, ignored)) {
        note("Sin " + turrets + ": las armas usan la maqueta de la torreta.");
        return;
    }
    const ModelRef all = LoadGltfModel(turrets, "Torretas", upload, texture, &error);
    if (!all) {
        note("No se pudo cargar " + turrets + ": " + error);
        return;
    }
    // Un solo archivo con todas: cada arma son las piezas con su prefijo.
    for (int k = 0; k < static_cast<int>(ShipModuleKind::Count); ++k) {
        const char* name = TurretModelName(static_cast<ShipModuleKind>(k));
        if (!name) continue;
        const std::string prefix = std::string(name) + "_";
        auto model = std::make_shared<ModelAsset>();
        model->name = name;
        for (const ModelPart& p : all->parts)
            if (p.name.rfind(prefix, 0) == 0) model->parts.push_back(p);
        if (model->parts.empty()) note(std::string("torretas.gltf no tiene las piezas de ") + name);
        else a.moduleModels[static_cast<std::size_t>(k)] = model;
    }
}

std::shared_ptr<ZoneLayout> BuildZoneLayout(const ModelAsset& ship) { return BuildZoneLayout(ship, ZoneOfPart, 30.0); }

std::shared_ptr<ZoneLayout> BuildZoneLayout(const ModelAsset& ship, const std::function<int(const std::string&, const Vec3f&)>& zoneOf, double kCell) {
    constexpr double kMinBall = 2.0;   // m: una pieza diminuta sigue siendo blanco
    const auto lowest = [](const Vec3d& a, const Vec3d& b) { return Vec3d{std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; };
    const auto highest = [](const Vec3d& a, const Vec3d& b) { return Vec3d{std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; };
    const Vec3d empty0{1e300, 1e300, 1e300}, empty1{-1e300, -1e300, -1e300};

    struct Box {
        Vec3d low, high;
    };
    std::array<std::map<std::tuple<long, long, long>, Box>, kHullZoneCount> cells;
    std::array<Box, kHullZoneCount> zoneBox;
    zoneBox.fill(Box{empty0, empty1});
    auto layout = std::make_shared<ZoneLayout>();
    Vec3d extent{0, 0, 0};

    for (const ModelPart& p : ship.parts) {
        if (!p.collision) continue;
        const std::size_t zone = static_cast<std::size_t>(std::clamp(zoneOf(p.name, p.position), 0, kHullZoneCount - 1));
        const Mat4f turn = p.rotation.ToMatrix();
        Box part{empty0, empty1};
        for (const MeshVertex& v : p.collision->vertices) {
            const Vec3f w = turn.TransformDirection(v.position * p.scale) + p.position;
            const Vec3d q{w.x, w.y, w.z};
            const auto key = std::make_tuple(static_cast<long>(std::floor(q.x / kCell)), static_cast<long>(std::floor(q.y / kCell)), static_cast<long>(std::floor(q.z / kCell)));
            auto found = cells[zone].find(key);
            if (found == cells[zone].end()) found = cells[zone].emplace(key, Box{q, q}).first;
            found->second.low = lowest(found->second.low, q);
            found->second.high = highest(found->second.high, q);
            part.low = lowest(part.low, q);
            part.high = highest(part.high, q);
        }
        if (part.low.x > part.high.x) continue;
        zoneBox[zone].low = lowest(zoneBox[zone].low, part.low);
        zoneBox[zone].high = highest(zoneBox[zone].high, part.high);
        layout->plan[zone].push_back({part.low.x, part.low.z, part.high.x, part.high.z});
        extent = highest(extent, highest(Vec3d{std::fabs(part.low.x), std::fabs(part.low.y), std::fabs(part.low.z)}, Vec3d{std::fabs(part.high.x), std::fabs(part.high.y), std::fabs(part.high.z)}));
    }

    for (std::size_t z = 0; z < static_cast<std::size_t>(kHullZoneCount); ++z) {
        // Una zona sin piezas no recibe golpes; su centro sigue siendo el de la maqueta.
        if (cells[z].empty()) {
            layout->centers[z] = ZoneInfo(static_cast<int>(z)).center;
            layout->bounds[z] = {layout->centers[z], 0.0};
            continue;
        }
        const Vec3d center = (zoneBox[z].low + zoneBox[z].high) * 0.5;
        layout->centers[z] = center;
        double reach = 0.0;
        for (const auto& [key, box] : cells[z]) {
            const ZoneBall ball{(box.low + box.high) * 0.5, std::max(Length(box.high - box.low) * 0.5, kMinBall)};
            layout->balls[z].push_back(ball);
            reach = std::max(reach, Length(ball.center - center) + ball.radius);
        }
        layout->bounds[z] = {center, reach};
    }
    layout->extent = extent;

    // El radio del anillo: lo mas alejado del eje, sin contar los radios ni el cubo.
    const auto& ring = layout->balls[static_cast<std::size_t>(HullZone::WarpRing)];
    double far = 0.0;
    for (const ZoneBall& b : ring) far = std::max(far, std::hypot(b.center.x, b.center.y));
    double sum = 0.0;
    int count = 0;
    for (const ZoneBall& b : ring) {
        const double r = std::hypot(b.center.x, b.center.y);
        if (r > far * 0.7) {
            sum += r;
            ++count;
        }
    }
    if (count > 0) layout->ringRadius = sum / count;
    return layout;
}

// --- Modulos y mejoras visibles: en metros, con la base en el origen y +Y hacia fuera del casco ---

MeshData MakeTurret() {
    MeshData m;
    AppendMesh(m, MakeCylinder(13.0f, 6.0f, 24), {0, 3.0f, 0});      // anillo de giro
    AppendMesh(m, MakeBox(20.0f, 10.0f, 24.0f), {0, 11.0f, -2.0f});  // cuerpo
    AppendMesh(m, MakeSphere(7.0f, 16), {0, 15.0f, -8.0f});          // optica
    for (const float side : {-4.5f, 4.5f}) AppendMesh(m, MakeCylinder(2.0f, 34.0f, 12), {side, 11.0f, 24.0f}, Quatf::FromAxisAngle({1, 0, 0}, 1.5707963f));
    return m;
}

MeshData MakeRadiatorFin() {
    MeshData m;
    AppendMesh(m, MakeCylinder(3.0f, 10.0f, 12), {0, 5.0f, 0});
    AppendMesh(m, MakeBox(3.0f, 70.0f, 46.0f), {0, 45.0f, 0});
    for (int i = 0; i < 5; ++i) AppendMesh(m, MakeBox(5.0f, 2.0f, 46.0f), {0, 16.0f + 14.0f * static_cast<float>(i), 0});
    return m;
}

MeshData MakeSensorDish() {
    MeshData m;
    AppendMesh(m, MakeCylinder(2.5f, 26.0f, 12), {0, 13.0f, 0});
    MeshData dish = MakeSphere(16.0f, 20);
    for (MeshVertex& v : dish.vertices) v.position.y = std::max(v.position.y * 0.3f, -1.5f);  // un plato
    ComputeNormals(dish);
    AppendMesh(m, dish, {0, 28.0f, 0}, Quatf::FromAxisAngle({1, 0, 0}, 0.5f));
    AppendMesh(m, MakeCylinder(1.0f, 12.0f, 8), {0, 34.0f, 3.0f}, Quatf::FromAxisAngle({1, 0, 0}, 0.5f));
    return m;
}

MeshData MakeArmorPlate() {
    MeshData m;
    AppendMesh(m, MakeBox(54.0f, 5.0f, 74.0f), {0, 2.5f, 0});
    for (const float x : {-20.0f, 20.0f})
        for (const float z : {-28.0f, 28.0f}) AppendMesh(m, MakeCylinder(2.5f, 2.0f, 10), {x, 6.0f, z});
    return m;
}

MeshData MakeDome() {
    MeshData m = MakeSphere(14.0f, 20);
    for (MeshVertex& v : m.vertices) v.position.y = std::max(v.position.y, 0.0f) * 0.8f;
    ComputeNormals(m);
    AppendMesh(m, MakeCylinder(15.0f, 3.0f, 20), {0, 1.5f, 0});
    return m;
}

MeshData MakeThrusterPod() {
    MeshData m;
    AppendMesh(m, MakeBox(10.0f, 8.0f, 10.0f), {0, 4.0f, 0});
    AppendMesh(m, MakeCylinder(2.2f, 6.0f, 10), {0, 10.0f, 0});
    AppendMesh(m, MakeCylinder(2.2f, 6.0f, 10), {7.0f, 4.0f, 0}, Quatf::FromAxisAngle({0, 0, 1}, 1.5707963f));
    AppendMesh(m, MakeCylinder(2.2f, 6.0f, 10), {-7.0f, 4.0f, 0}, Quatf::FromAxisAngle({0, 0, 1}, 1.5707963f));
    return m;
}

// Un escudo termico: un disco abombado de radio 1, que se escala al dibujarlo.
MeshData MakeHeatCap() {
    MeshData m = MakeSphere(1.0f, 24);
    for (MeshVertex& v : m.vertices) v.position.y = std::max(v.position.y, 0.0f) * 0.25f;
    ComputeNormals(m);
    return m;
}

// Bahia de drones de reserva (sin el glTF): la losa del hangar sobre la base, +Y hacia fuera.
MeshData MakeDroneBay() {
    MeshData m;
    AppendMesh(m, MakeCylinder(14.0f, 2.0f, 24), {0, 1.0f, 0});
    AppendMesh(m, MakeBox(25.0f, 6.0f, 21.0f), {0, 5.0f, 0});
    AppendMesh(m, MakeBox(8.0f, 4.0f, 16.0f), {-8.0f, 10.0f, 0});
    AppendMesh(m, MakeBox(8.0f, 4.0f, 16.0f), {8.0f, 10.0f, 0});
    return m;
}

// Dron de reserva: cuerpo, bodega y broca, con la proa a +Z y -Y arriba, en metros.
ModelRef BuildDroneMaquette(const MeshUpload& upload) {
    ImportedPart body;
    body.name = "dron_casco";
    AppendMesh(body.mesh, MakeBox(9.6f, 7.8f, 24.0f), {0, -1.0f, -2.0f});
    AppendMesh(body.mesh, MakeCylinder(5.2f, 16.0f, 16), {0, 5.0f, -3.0f}, Quatf::FromAxisAngle({1, 0, 0}, 1.5707963f));
    AppendMesh(body.mesh, MakeCylinder(3.0f, 9.0f, 12), {0, -1.0f, 15.0f}, Quatf::FromAxisAngle({1, 0, 0}, 1.5707963f));
    body.color = {0.82f, 0.80f, 0.74f, 1.0f};
    return BuildModel("Dron minero", {body}, upload);
}

std::shared_ptr<ShipDesign> BuildShipDesign(const ModelAsset& ship, const std::vector<ImportedMarker>& markers) {
    auto design = std::make_shared<ShipDesign>();
    for (const ModelPart& p : ship.parts) {
        DesignPiece piece;
        piece.name = p.name;
        piece.zone = ZoneOfPart(p.name, p.position);
        piece.center = {p.position.x, p.position.y, p.position.z};
        piece.radius = std::max(static_cast<double>(p.radius * p.scale), 1.0);
        if (p.collision && !p.collision->vertices.empty()) {
            const Mat4f turn = p.rotation.ToMatrix();
            const std::size_t count = p.collision->vertices.size(), step = std::max<std::size_t>(count / 96, 1);
            for (std::size_t v = 0; v < count; v += step) {
                const Vec3f w = turn.TransformDirection(p.collision->vertices[v].position * p.scale) + p.position;
                piece.samples.push_back({w.x, w.y, w.z});
            }
        }
        design->pieces.push_back(piece);
    }
    // Anclajes del modelo: los nodos vacios "hp_..."; sin ninguno, los de la maqueta.
    std::vector<ModuleSlot> hardpoints;
    for (const ImportedMarker& m : markers) {
        if (m.name.rfind("hp_", 0) != 0 || m.name.find("atraque") != std::string::npos) continue;
        ModuleSlot s;
        s.name = m.name;
        s.kind = SlotKind::External;
        s.heavyBase = m.heavyBase;
        s.position = {m.position.x, m.position.y, m.position.z};
        s.normal = Normalize(Vec3d{m.up.x, m.up.y, m.up.z} + Vec3d{0, 1e-9, 0});
        s.zone = NearestZone(s.position);
        hardpoints.push_back(s);
    }
    if (hardpoints.empty()) hardpoints = MaquetteHardpoints();
    std::sort(hardpoints.begin(), hardpoints.end(), [](const ModuleSlot& a, const ModuleSlot& b) { return a.name < b.name; });
    // Cada anclaje va montado en la pieza que tiene debajo.
    for (ModuleSlot& s : hardpoints) {
        double nearest = 1e300;
        for (std::size_t i = 0; i < design->pieces.size(); ++i) {
            const double gap = Length(design->pieces[i].center - s.position) - design->pieces[i].radius;
            if (gap < nearest) {
                nearest = gap;
                s.piece = static_cast<int>(i);
            }
        }
        if (s.piece >= 0) s.zone = design->pieces[static_cast<std::size_t>(s.piece)].zone;
        design->slots.push_back(s);
    }
    for (const ModuleSlot& s : InteriorBays()) design->slots.push_back(s);

    // Compuerta de atraque: el nodo "atraque", o el punto mas a estribor del puente cerca de su
    // ecuador (en la maqueta, el costado de la caja del puente).
    bool fixed = false;
    for (const ImportedMarker& m : markers)
        if (m.name.find("atraque") != std::string::npos) {
            design->dockPort = {m.position.x, m.position.y, m.position.z};
            design->dockNormal = Normalize(Vec3d{m.up.x, m.up.y, m.up.z} + Vec3d{1e-9, 0, 0});
            fixed = true;
        }
    if (!fixed) {
        const int bridge = static_cast<int>(HullZone::Bridge);
        double cy = 0.0, count = 0.0;
        for (const DesignPiece& p : design->pieces)
            if (p.zone == bridge)
                for (const Vec3d& s : p.samples) {
                    cy += s.y;
                    count += 1.0;
                }
        cy = count > 0.0 ? cy / count : 0.0;
        double best = -1e300;
        for (const DesignPiece& p : design->pieces) {
            if (p.zone != bridge) continue;
            for (const Vec3d& s : p.samples) {
                const double score = s.x - std::fabs(s.y - cy) * 2.0;  // a estribor y sin subir ni bajar
                if (score > best) {
                    best = score;
                    design->dockPort = s;
                }
            }
        }
    }
    return design;
}

GameAssets BuildGameAssets(const MeshUpload& upload, TextureId hull) {
    GameAssets a;
    a.ship = BuildShip(upload, hull);
    a.moduleMeshes[static_cast<std::size_t>(ShipModuleKind::Turret)] = upload(MakeTurret());
    a.moduleMeshes[static_cast<std::size_t>(ShipModuleKind::Radiator)] = upload(MakeRadiatorFin());
    a.moduleMeshes[static_cast<std::size_t>(ShipModuleKind::SensorArray)] = upload(MakeSensorDish());
    a.moduleMeshes[static_cast<std::size_t>(ShipModuleKind::ArmorPlate)] = upload(MakeArmorPlate());
    a.moduleMeshes[static_cast<std::size_t>(ShipModuleKind::DroneBay)] = upload(MakeDroneBay());
    // Armas humanas y defensa puntual: sin torretas.gltf (LoadCombatModels), se ven como la torreta.
    for (int k = static_cast<int>(ShipModuleKind::PointDefensePlatform); k < static_cast<int>(ShipModuleKind::Count); ++k)
        a.moduleMeshes[static_cast<std::size_t>(k)] = a.moduleMeshes[static_cast<std::size_t>(ShipModuleKind::Turret)];
    a.drone = BuildDroneMaquette(upload);
    a.dome = upload(MakeDome());
    a.thrusterPod = upload(MakeThrusterPod());
    a.heatCap = upload(MakeHeatCap());
    a.rcsSlit = upload(MakeBox(18.0f, 1.2f, 5.0f));
    a.unitBox = upload(MakeBox(1.0f, 1.0f, 1.0f));
    a.girder = upload(MakeGirder());
    a.plate = upload(MakePlate());
    a.shard = upload(MakeShard());
    a.pod = upload(MakePod());
    a.powerStation = BuildPower(upload, hull);
    a.hostileShip = BuildAlienShip(upload, true);
    a.neutralShip = BuildAlienShip(upload, false);
    // Dron, corveta y fragata: la maqueta hasta que LoadCombatModels lea sus modelos.
    a.hostileClassShips.fill(a.hostileShip);
    a.neutralClassShips.fill(a.neutralShip);
    a.hostileStation = BuildAlienStation(upload, true);
    a.neutralStation = BuildAlienStation(upload, false);
    for (int m = 0; m < kAlienModelCount; ++m) RebuildAlienZones(a, static_cast<AlienModel>(m));
    a.derelict = BuildDerelict(upload);
    a.armorPlanet = BuildArmorPlanet(upload, AnomalyRules{}.armorPlanetRadius);
    for (std::uint32_t seed = 1; seed <= 4; ++seed) a.debris.push_back(upload(MakeAsteroid(seed * 53u, 2)));
    a.powerDeck = BuildDeck(upload, StationKind::Main);
    a.pilot = BuildPerson(upload, Color{1.0f, 0.55f, 0.16f, 1.0f}, "Capitan");
    a.crew = BuildPerson(upload, Color{0.30f, 0.48f, 0.62f, 1.0f}, "Tripulante");
    return a;
}

const ModelRef& ModelFor(const GameAssets& assets, const Anomaly& a) {
    if (IsArmorPlanet(a)) return assets.armorPlanet;
    const int model = AlienModelOf(a);
    return model >= 0 ? AlienModelAsset(assets, static_cast<AlienModel>(model)) : assets.derelict;
}

const ModelRef& AlienModelAsset(const GameAssets& assets, AlienModel model) {
    switch (model) {
        case AlienModel::HostileShip: return assets.hostileShip;
        case AlienModel::NeutralShip: return assets.neutralShip;
        case AlienModel::HostileStation: return assets.hostileStation;
        case AlienModel::NeutralStation: return assets.neutralStation;
        default: {
            const int m = static_cast<int>(model);
            const int hostile = static_cast<int>(AlienModel::HostileDrone), neutral = static_cast<int>(AlienModel::NeutralDrone);
            if (m >= neutral) return assets.neutralClassShips[static_cast<std::size_t>(std::min(m - neutral, kAlienClassModelCount - 1))];
            return assets.hostileClassShips[static_cast<std::size_t>(std::clamp(m - hostile, 0, kAlienClassModelCount - 1))];
        }
    }
}

std::shared_ptr<ZoneLayout> BuildAlienZoneLayout(const ModelAsset& model, AlienModel kind) {
    const bool station = kind == AlienModel::HostileStation || kind == AlienModel::NeutralStation;
    // Un bastion mide kilometros: bolas mas grandes, o serian miles. Una nave pequena (un dron de 34 m)
    // las necesita mas finas, o una bola de su cuerpo taparia sus cuchillas: un decimo de su medida.
    double size = 0.0;
    for (const ModelPart& p : model.parts) size = std::max(size, static_cast<double>(Length(p.position) + p.radius * p.scale));
    const double cell = station ? 150.0 : std::clamp(size * 0.1, 2.0, 30.0);
    std::shared_ptr<ZoneLayout> layout = BuildZoneLayout(model, AlienZoneOfPart, cell);
    layout->touch = station ? 4.0 : 0.5;
    const auto name = [&](HullZone z, const char* text, bool masculine) {
        layout->names[static_cast<std::size_t>(z)] = text;
        layout->masculine[static_cast<std::size_t>(z)] = masculine;
    };
    // Las naves, por los nombres de sus piezas: sirve para las maquetas y para los modelos por clase.
    const auto has = [&](const char* word) {
        for (const ModelPart& p : model.parts)
            if (p.name.find(word) != std::string::npos) return true;
        return false;
    };
    switch (kind) {
        case AlienModel::HostileStation:
        case AlienModel::NeutralStation: break;
        default:
            name(HullZone::Spine, has("disco") ? "disco" : "cuerpo", true);
            if (has("centro")) name(HullZone::Core, "centro", true);
            else if (has("ojo")) name(HullZone::Core, "ojo", true);
            else name(HullZone::Core, "núcleo", true);
            name(HullZone::Bridge, "corazón", true);
            name(HullZone::WarpRing, "aro", true);
            name(HullZone::PortNacelle, "cuchilla de babor", false);
            name(HullZone::StarboardNacelle, "cuchilla de estribor", false);
            return layout;
    }
    switch (kind) {
        default:
            name(HullZone::Core, "núcleo", true);
            name(HullZone::Bridge, "corazón", true);
            name(HullZone::WarpRing, "anillo", true);
            for (int i = 0; i < 6; ++i) {
                layout->names[static_cast<std::size_t>(HullZone::Hold1) + static_cast<std::size_t>(i)] = "brazo " + std::to_string(i + 1);
                layout->masculine[static_cast<std::size_t>(HullZone::Hold1) + static_cast<std::size_t>(i)] = true;
            }
            break;
    }
    return layout;
}

void RegisterAlienZones(const GameAssets& assets) {
    for (int m = 0; m < kAlienModelCount; ++m) SetAlienZones(static_cast<AlienModel>(m), assets.alienZones[static_cast<std::size_t>(m)]);
}

}  // namespace game
