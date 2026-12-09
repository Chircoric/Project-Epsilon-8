// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// RigTest.h - Maniqui de prueba para la piel por huesos del motor (epsilon/Skeleton.h).
//
// Un esqueleto de 21 huesos con los nombres comunes (pelvis, spine_01, upperarm_l...), un cuerpo de tubos con sus
// pesos y tres clips hechos en codigo (reposo, saludo, caminar). Sirve para ver en pantalla la piel, la mezcla entre
// clips y la IK de mano y pierna sin depender de ningun modelo de Blender. La orden «rig» lo maneja (docs/rig_avatar.md).
#pragma once

#include <string>

#include "epsilon/Layer.h"
#include "epsilon/Skeleton.h"
#include "game/GameModels.h"

namespace game {

// Esqueleto, pesos de la pieza «maniqui» y clips «reposo», «saludo» y «caminar».
eps::RigFile BuildRigTestFile();
// La malla del maniqui (en m, ejes del motor: -Y arriba, pies en el origen) con la piel ya puesta.
eps::MeshData BuildRigTestMesh(const eps::RigFile& rig);

// Lo que pide la orden «rig». Global, como los demas ajustes de prueba del avatar.
struct RigTestState {
    bool active = false;
    std::string clip = "caminar";  // el que suena (o con el que parte el ciclo)
    bool cycle = false;            // pasa de un clip a otro cada 2 s, con fundido
    float mix = -1.0f;             // >= 0: mezcla fija caminar (1 - mix) + saludo (mix), sin fundidos
    bool ik = false;               // mano izquierda y pierna derecha van a un objetivo que se mueve
    float yaw = 0.5f;              // rad: giro del maniqui respecto a la camara
    float distance = 3.2f;         // m
    bool frozen = false;           // el tiempo de la animacion no avanza
    float freezeAt = -1.0f;        // con frozen, el instante (s) en que se queda
};
RigTestState& RigTest();

class RigTestFigure {
public:
    // Anade al fotograma el maniqui, delante de la camara. upload sube la malla la primera vez.
    void Collect(const eps::FrameContext& context, eps::FramePacket& out, const MeshUpload& upload);
    // La pose de este fotograma (para pruebas y para la orden).
    const eps::Pose& CurrentPose() const { return pose_; }
    const eps::RigFile& Rig() const { return rig_; }
    // Posicion de la mano izquierda y del pie derecho con la pose de ahora (m, espacio de la malla) y los objetivos de la IK.
    eps::Vec3f HandTarget(double seconds) const;
    eps::Vec3f FootTarget(double seconds) const;

private:
    void Prepare();
    bool ready_ = false;
    eps::RigFile rig_;
    eps::MeshData mesh_;
    eps::MeshId meshId_ = eps::kNoMesh;
    eps::Animator animator_;
    eps::Pose pose_;
    eps::BodyIK ik_;
    double lastTime_ = -1.0;
    double clock_ = 0.0;
    double cycleClock_ = 0.0;
    int cycleIndex_ = 0;
    std::string playing_;
    int mixLayers_[2] = {-1, -1};
};

}  // namespace game
