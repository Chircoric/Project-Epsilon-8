// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// GameLayerPuente.cpp - Lo vivo del puente grande: las sillas de puesto con su tripulante (o el jugador que lo
// releva), los cristales holograficos del pilotaje y, en Ultra, las pantallas animadas. Ver GameLayer.h.
#include "game/GameLayer.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace game {

using namespace eps;

namespace {

constexpr double kPi = 3.14159265358979;
constexpr float kGlbEmissive = 0.4f, kGlbEmissiveMax = 3.0f;  // como BuildInteriorModel: el brillo de Blender, a la escala del juego
constexpr double kSeatSpeed = 1.0 / 2.6;   // la silla hace todo el recorrido (girar, meterse, el arnes) en 2,6 s
constexpr double kSlide = 0.35;            // m que se mete bajo el pupitre
constexpr double kCrewBack = 20.0;         // s que tarda en volver el tripulante a un puesto que se ha quedado libre
constexpr double kScreenFps = 6.0;         // fotogramas por segundo de las pantallas animadas

// Las piezas de puente.gltf que empiezan por prefix, en un modelo: cada una centrada en su caja, con su imagen.
ModelRef PartsModel(const BridgeAsset& bridge, const std::string& prefix, const MeshUpload& upload, const std::string& name) {
    auto model = std::make_shared<ModelAsset>();
    model->name = name;
    for (const ImportedPart& part : bridge.parts) {
        if (part.name.rfind(prefix, 0) != 0 || part.mesh.vertices.empty() || part.mesh.indices.empty()) continue;
        MeshData mesh = part.mesh;
        Vec3f low = mesh.vertices[0].position, high = low;
        for (const MeshVertex& v : mesh.vertices) {
            low = {std::min(low.x, v.position.x), std::min(low.y, v.position.y), std::min(low.z, v.position.z)};
            high = {std::max(high.x, v.position.x), std::max(high.y, v.position.y), std::max(high.z, v.position.z)};
        }
        const Vec3f center = (low + high) * 0.5f;
        for (MeshVertex& v : mesh.vertices) v.position = v.position - center;
        ModelPart p;
        p.name = part.name;
        p.mesh = upload(mesh);
        p.position = center;
        p.extent = (high - low) * 0.5f;
        p.radius = MeshRadius(mesh);
        p.color = part.color;
        p.emissive = std::min(part.emissive * kGlbEmissive, kGlbEmissiveMax);
        if (!part.texturePath.empty())
            if (const auto found = bridge.textures.find(part.texturePath); found != bridge.textures.end()) p.texture = found->second;
        model->parts.push_back(std::move(p));
    }
    return model->parts.empty() ? nullptr : ModelRef(model);
}

double Smooth(double t) {
    t = std::clamp(t, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

// Los tripulantes del puente: mono azul oscuro con detalles ambar, sin casco.
AvatarLook CrewLook() {
    AvatarLook look;
    look.suit = {38, 58, 92};
    look.trim = {196, 138, 40};
    look.helmet = AvatarHelmet::None;
    look.pack = AvatarPack::Nothing;
    return look;
}

}  // namespace

void GameLayer::DrawBridgeLife(const FrameContext& c, FramePacket& out, const DeckPlan& plan, const Vec3d& origin, const Quatd& turn, std::size_t deckFirst) {
    const BridgeAsset* bridge = assets_.bridge.get();
    if (!bridge || !upload_) return;
    static const auto start = std::chrono::steady_clock::now();
    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    const double dt = bridgeClock_ < 0.0 ? 0.0 : std::clamp(now - bridgeClock_, 0.0, 0.25);
    bridgeClock_ = now;
    if (!seatBase_) {
        seatBase_ = PartsModel(*bridge, "silla_puesto_base", upload_, "Silla de puesto: pie");
        seatSwivel_ = PartsModel(*bridge, "silla_puesto_giro", upload_, "Silla de puesto: asiento");
        seatHarness_ = BuildSeatHarness(upload_, CrewLook(), "Arnes de tripulante");
        bridgeHolo_ = PartsModel(*bridge, "holo_", upload_, "Cristales holograficos del puente");
        seatedCrew_ = BuildSeatedAvatar(upload_, CrewLook(), "Tripulante sentado");
    }

    // --- Las sillas: cada puesto tiene a su tripulante; si un jugador lo releva, el tripulante se va y la silla recibe
    // al jugador. Vacia, la silla mira hacia fuera; al sentarse alguien, gira hacia el pupitre, se mete bajo el y le pone
    // el arnes.
    if (seatMotion_.size() != plan.stations.size()) seatMotion_.assign(plan.stations.size(), SeatMotion{});
    const int me = session_.FocusPlayer();
    const int vessel = session_.PlayerAt(me).vessel;
    std::uint32_t id = 6;
    for (std::size_t i = 0; i < plan.stations.size(); ++i) {
        const DeckStation& st = plan.stations[i];
        SeatMotion& m = seatMotion_[i];
        int player = -1;
        for (int p = 0; p < session_.PlayerCount(); ++p) {
            const PlayerState& who = session_.PlayerAt(p);
            if (who.onFoot && who.aboard && who.vessel == vessel && who.station == static_cast<int>(i)) player = p;
        }
        if (player >= 0) {
            if (m.player != player) {
                m.player = player;
                m.crew = false;
                m.phase = std::min(m.phase, 0.5);  // el tripulante se levanta: la silla sale y recibe al jugador
            }
            m.away = 0.0;
        } else {
            if (m.player >= 0) {
                m.player = -1;
                m.away = 0.0;
            }
            if (!m.crew) {
                m.away += dt;
                if (m.away > kCrewBack && m.phase <= 0.0) m.crew = true;
            }
        }
        const bool occupied = m.player >= 0 || m.crew;
        const double target = occupied ? 1.0 : 0.0;
        m.phase = target > m.phase ? std::min(target, m.phase + dt * kSeatSpeed) : std::max(target, m.phase - dt * kSeatSpeed);

        const double turnIn = Smooth(m.phase / 0.5);                // 0 de espaldas al pupitre, 1 de cara
        const double slide = kSlide * Smooth((m.phase - 0.5) / 0.3);  // y luego se mete
        const Vec3d ahead{std::sin(st.face), 0.0, std::cos(st.face)};
        const Vec3d seat = st.position + ahead * slide;
        // Los modelos de la silla miran a -Z: con face + pi quedan de cara al pupitre.
        if (seatBase_) DrawModel(c, out, *seatBase_, session_.ShipDeckPoint(st.position), turn * Quatd::FromAxisAngle({0, 1, 0}, st.face + kPi), -1, id);
        if (seatSwivel_) DrawModel(c, out, *seatSwivel_, session_.ShipDeckPoint(seat), turn * Quatd::FromAxisAngle({0, 1, 0}, st.face + kPi * turnIn), -1, id);
        if (occupied && m.phase >= 0.5) {
            const ModelAsset* body = seatedCrew_.get();
            if (m.player >= 0) {
                const PlayerState& who = session_.PlayerAt(m.player);
                auto& cached = seatedPlayers_[m.player];
                if (!cached.second || !(cached.first == who.look)) cached = {who.look, BuildSeatedAvatar(upload_, who.look, who.name + " sentado")};
                body = cached.second.get();
                if (m.player == me && session_.FirstPerson()) body = nullptr;  // en primera persona no se ve a si mismo
            }
            if (body) DrawModel(c, out, *body, session_.ShipDeckPoint(seat), turn * Quatd::FromAxisAngle({0, 1, 0}, st.face), -1, id);
            // el arnes, hecho a la medida de quien se sienta (su altura y su complexion)
            const ModelAsset* harness = seatHarness_.get();
            if (m.player >= 0) {
                const PlayerState& who = session_.PlayerAt(m.player);
                auto& cached = playerHarness_[m.player];
                if (!cached.second || !(cached.first == who.look)) cached = {who.look, BuildSeatHarness(upload_, who.look, who.name + " (arnes)")};
                harness = cached.second.get();
            }
            if (m.phase > 0.85 && harness) DrawModel(c, out, *harness, session_.ShipDeckPoint(seat), turn * Quatd::FromAxisAngle({0, 1, 0}, st.face), -1, id);
        }
        ++id;
    }

    // --- Los cristales holograficos del pilotaje: suman su luz, sin tapar el ventanal (lo negro no se ve).
    if (bridgeHolo_) {
        const std::size_t first = out.meshes.size();
        DrawModel(c, out, *bridgeHolo_, origin, turn, -1, 3u);
        for (std::size_t i = first; i < out.meshes.size(); ++i) {
            out.meshes[i].doubleSided = true;
            out.meshes[i].glow = true;
        }
    }

    // --- Ultra: las pantallas ciclan sus fotogramas (la misma interfaz un poco despues en cada uno).
    const std::vector<TextureId>& frames = bridge->screenFrames;
    if (liveScreens_ && frames.size() > 1) {
        const TextureId shown = frames[static_cast<std::size_t>(now * kScreenFps) % frames.size()];
        for (std::size_t i = deckFirst; i < out.meshes.size(); ++i)
            if (out.meshes[i].texture == frames[0]) out.meshes[i].texture = shown;
    }
}

}  // namespace game
