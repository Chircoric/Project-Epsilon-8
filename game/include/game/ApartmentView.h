// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#pragma once

#include <functional>
#include <vector>

#include "epsilon/Camera.h"
#include "epsilon/RenderTypes.h"
#include "game/GameLayer.h"
#include "game/GameModels.h"

namespace game {

// La vista del apartamento A por dentro (apartamento.gltf), con los sombreadores del juego:
// - El ventanal es una pantalla: muestra lo que ve una camara puesta justo por fuera del cristal, en el anillo que
//   gira, a pocos fotogramas por segundo (la arma main con WindowCamera y la pinta en una vista propia). Se ve la
//   nave de verdad, desde donde esta el apartamento en ese momento; con las puertas de acero cerradas, el acero.
// - Si la estrella cae del lado del ventanal, su luz entra: cortinas de luz (laminas que suman su luz) desde el
//   cristal hasta el suelo, motas de polvo en el haz y la mancha del ventanal en el suelo, que barre la sala con el
//   giro del anillo (una vuelta cada ~36 s).
// - El rio va hundido en el suelo bajo una tapa de vidrio; los koi nadan por el cauce serpenteado (FishPose).
// - Las lamparas del techo alumbran (luces puntuales) y la mancha de sol devuelve su luz a la sala.
// Ejes del apartamento: los del glTF cargado, en metros (X a lo largo de la fachada, Y abajo, Z hacia dentro).
class ApartmentView {
public:
    using MeshRelease = std::function<void(eps::MeshId)>;
    ApartmentView(MeshUpload upload, MeshRelease release, eps::TextureId glow) : upload_(std::move(upload)), release_(std::move(release)), glow_(glow) {}
    ~ApartmentView();

    // Donde esta el ojo (m, ejes del apartamento) y hacia donde mira: giro 0 mira a la galeria y 180 al ventanal
    // (grados a la derecha), elevacion positiva hacia arriba.
    eps::Vec3d eye{5.0, -1.6, 13.0};
    double yawDegrees = 180.0, pitchDegrees = 4.0;

    // La camara de fuera del ventanal, en el mundo: justo por fuera del cristal, mirando hacia fuera.
    eps::Camera WindowCamera(const GameLayer& layer, double time, int width, int height) const;
    // Arma la vista del apartamento en out (la camara solo pone el tamano y el foco: la posicion es eye).
    void Build(const GameLayer& layer, const ApartmentAsset& asset, double time, eps::TextureId feed, bool shutters, eps::Camera& camera, eps::FramePacket& out);

    // Para las pruebas y la consola: si ahora entra el sol y por donde (direccion del haz, ejes del apartamento).
    bool SunInside() const { return sunInside_; }
    eps::Vec3d BeamDirection() const { return beam_; }
    // Donde esta el pez numero index en el instante time (m, ejes del apartamento) y hacia donde mira (horizontal).
    static void FishPose(int index, double time, eps::Vec3d& position, eps::Vec3d& heading);
    // El eje del cauce a la profundidad z (m desde el ventanal): su x y la normal horizontal (x, z).
    static double RiverCentre(double z, double* normalX = nullptr, double* normalZ = nullptr);
    static constexpr double kRiverZ0 = 2.0, kRiverZ1 = 9.4, kRiverHalfWidth = 0.27;

private:
    void UploadParts(const ApartmentAsset& asset);
    void UpdatePatch(const eps::Vec3d& beam);
    MeshUpload upload_;
    MeshRelease release_;
    eps::TextureId glow_;
    const ApartmentAsset* uploaded_ = nullptr;
    struct Part {
        eps::MeshId mesh = eps::kNoMesh;
        eps::TextureId texture = eps::kNoTexture;
        eps::Color color;
        float emissive = 0;
        bool window = false, glass = false, lamp = false, water = false;
        bool hall = false;  // la cornisa de luz del vestibulo del anillo (galeria_anillo.gltf): alumbra desde cuatro puntos
        int fish = -1;   // los koi (rio_pez_*): su numero; nadan por el cauce (centre es su sitio de reposo)
        eps::Vec3f centre;
    };
    std::vector<Part> parts_;
    eps::MeshId slice_ = eps::kNoMesh;   // lamina del haz: el ventanal (8,4 x 3,9 m) centrado
    eps::MeshId patch_ = eps::kNoMesh;   // mancha del ventanal en el suelo (se rehace cuando el haz cambia)
    eps::Vec3d patchBeam_{0, 0, 0};
    eps::Vec3d patchCentre_{0, 0, 0};
    bool sunInside_ = false;
    eps::Vec3d beam_{0, 0, 1};
};

}  // namespace game
