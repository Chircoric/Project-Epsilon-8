// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// Skeleton.h - Esqueleto, piel por huesos, animaciones, mezcla de clips y cinematica inversa (IK).
//
// No sabe nada de la GPU: produce matrices de hueso (BoneMatrix, Mesh.h) que el backend sube junto a la instancia
// (MeshInstance::boneFirst) y que mesh.hlsl aplica con los indices y pesos de cada vertice (MeshVertex::boneIndices).
// Diseno y formato del archivo: docs/rig_avatar.md.
//
// Convenciones: las del motor (Math3D.h): -Y arriba en las mallas del avatar, vectores columna, cuaterniones activos.
// Las pistas de animacion y la pose guardan transformaciones LOCALES (respecto al padre), como glTF.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "epsilon/Math3D.h"
#include "epsilon/Mesh.h"

namespace eps {

// --- Cuaterniones y transformaciones -------------------------------------------------------------------------------

Vec3f QuatRotate(const Quatf& q, const Vec3f& v);
Quatf QuatNlerp(const Quatf& a, const Quatf& b, float t);  // por el camino corto
// El giro mas corto que lleva la direccion a (unitaria) a la b (unitaria).
Quatf QuatFromTo(const Vec3f& a, const Vec3f& b);

struct BoneXform {
    Vec3f position;
    Quatf rotation;
    Vec3f scale{1, 1, 1};
    Mat4f ToMatrix() const;  // T * R * S
};
BoneXform Lerp(const BoneXform& a, const BoneXform& b, float t);

// --- Esqueleto -----------------------------------------------------------------------------------------------------

struct Bone {
    std::string name;
    int parent = -1;  // indice menor que el propio (los padres van antes); -1, la raiz
    BoneXform rest;   // reposo, local
    // Hueso accionado (la rotula): gira una fraccion de lo que gira el hueso `drivenBy` respecto a su reposo, para repartir el
    // doblez de la rodilla en tres y que la piel no se colapse. Lo pone Skeleton::Finalize por el nombre (kDrivenBones).
    int drivenBy = -1;
    float drivenFactor = 0;
};

// La pose de un instante: una transformacion local por hueso, en el orden del esqueleto.
using Pose = std::vector<BoneXform>;

class Skeleton {
public:
    std::vector<Bone> bones;

    // Calcula el reposo en el mundo y su inversa (la pose de enlace de la piel). Devuelve false (y error) si un padre va
    // despues de su hijo, hay nombres repetidos, o sobran huesos (kMaxSkinBones) para la paleta de la GPU.
    bool Finalize(std::string* error = nullptr);

    int Find(const std::string& name) const;  // -1 si no esta
    Pose RestPose() const;
    const std::vector<Mat4f>& RestWorld() const { return restWorld_; }
    const std::vector<Mat4f>& InverseBind() const { return inverseBind_; }
    std::size_t Size() const { return bones.size(); }

private:
    std::vector<Mat4f> restWorld_, inverseBind_;
    std::map<std::string, int> byName_;
};

// Pose local > transformaciones en el espacio de la malla.
void PoseToWorld(const Skeleton& skeleton, const Pose& pose, std::vector<Mat4f>& world);
// Pose > paleta para la GPU (mundo x inversa del reposo). En reposo, todas son la identidad.
void SkinPalette(const Skeleton& skeleton, const Pose& pose, std::vector<BoneMatrix>& palette);
// Lo mismo en CPU, para pruebas y capturas sin GPU: mueve un vertice como lo hace mesh.hlsl.
Vec3f SkinPoint(const std::vector<BoneMatrix>& palette, std::uint32_t indices, std::uint32_t weights, const Vec3f& p);

Pose BlendPoses(const Pose& a, const Pose& b, float t);

// --- Pesos de piel -------------------------------------------------------------------------------------------------

struct VertexSkin {
    std::uint8_t bone[4]{0, 0, 0, 0};
    std::uint8_t weight[4]{0, 0, 0, 0};  // suman 255, o 0 si el vertice no lleva piel
};
// De influencias sueltas (hueso, peso) a las 4 mas fuertes, normalizadas a 255.
VertexSkin MakeVertexSkin(const std::vector<std::pair<int, float>>& influences);
std::uint32_t PackBones(const VertexSkin& skin);
std::uint32_t PackWeights(const VertexSkin& skin);

// Los pesos de una pieza, un VertexSkin por vertice de la pieza (el mismo orden que avatar.bin).
struct SkinPart {
    std::string name;
    std::vector<VertexSkin> vertices;
};
// Pone los indices y pesos en los vertices de la malla. false si no coinciden en numero. La piel convive con las formas:
// se aplica a la malla ya mezclada (BlendAvatarPart), y en reposo no mueve nada.
bool ApplySkin(MeshData& mesh, const SkinPart& skin);

// --- Animacion -----------------------------------------------------------------------------------------------------

struct KeyVec3 {
    float time = 0;
    Vec3f value;
};
struct KeyQuat {
    float time = 0;
    Quatf value;
};
struct BoneTrack {
    int bone = 0;
    std::vector<KeyVec3> position;  // vacio: el hueso conserva su posicion de base
    std::vector<KeyQuat> rotation;
    std::vector<KeyVec3> scale;
};

struct AnimationClip {
    std::string name;
    float duration = 1.0f;
    bool loop = true;
    std::vector<BoneTrack> tracks;

    // Pone en pose el valor de cada hueso con pista en el instante time (s); los demas no se tocan. En un clip en bucle el
    // tiempo da la vuelta; si no, se queda en el ultimo fotograma.
    void Sample(float time, Pose& pose) const;
};

// Varios clips a la vez con peso: el motor mezcla sus poses (nlerp en rotaciones, lineal en posiciones y escalas).
// Play() hace el fundido de unos 0,2 s entre el clip de ahora y uno nuevo; AddLayer/SetLayerWeight dan la mezcla a mano
// (andar + correr, un gesto de la mano sobre el caminar).
class Animator {
public:
    struct Layer {
        const AnimationClip* clip = nullptr;
        float time = 0;
        float speed = 1.0f;
        float weight = 0;
        float target = 0;  // hacia donde va weight
        float fadeRate = 0;  // peso por segundo; 0 = salto
    };

    // Fundido hacia clip: el resto de capas baja a 0 en fade s y la nueva sube a 1. Con el mismo clip ya sonando, no hace nada.
    void Play(const AnimationClip* clip, float fade = 0.2f);
    int AddLayer(const AnimationClip* clip, float weight, float speed = 1.0f);
    void SetLayerWeight(int layer, float weight, float fade = 0.0f);
    void Update(float seconds);
    // La mezcla de ahora. Los pesos se normalizan; sin capas (o con peso 0), el reposo. La base de huesos sin pista es el reposo.
    void Evaluate(const Skeleton& skeleton, Pose& out) const;
    const std::vector<Layer>& Layers() const { return layers_; }

private:
    std::vector<Layer> layers_;
};

// --- Cinematica inversa --------------------------------------------------------------------------------------------

// Una cadena de tres huesos: hombro-codo-muneca (mano) o cadera-rodilla-tobillo (pierna).
struct IKChain {
    int root = -1, mid = -1, tip = -1;
    bool valid() const { return root >= 0 && mid >= 0 && tip >= 0; }
};
// Resuelve en la pose (no toca posiciones: solo las rotaciones locales de root y mid) que tip llegue a target, en el
// espacio de la malla. El codo/rodilla se dobla hacia pole (punto, tambien en el espacio de la malla). weight 0..1 mezcla con
// la pose de partida. Devuelve true si llega (el objetivo estaba dentro del alcance); si no, estira la cadena hacia el.
bool SolveTwoBoneIK(const Skeleton& skeleton, Pose& pose, const IKChain& chain, const Vec3f& target, const Vec3f& pole, float weight = 1.0f);
// Donde esta un hueso en el espacio de la malla con esa pose.
Vec3f BoneWorldPosition(const Skeleton& skeleton, const Pose& pose, int bone);

// Las cuatro cadenas del cuerpo (manos y piernas), por los nombres comunes de la tabla de huesos (kCommon*).
struct BodyIK {
    IKChain armL, armR, legL, legR;
};
BodyIK FindBodyIK(const Skeleton& skeleton);

// --- Nombres de huesos -----------------------------------------------------------------------------------------------

// Los nombres del esqueleto comun (los de deformacion del cuerpo; los dedos y la cara siguen la misma regla con sufijo
// _l/_r). Todo cargador traduce a ellos con una BoneMap, nunca depende de un preset (Mixamo, UE5, Unity, VRM, ActorCore).
inline constexpr const char* kCommonPelvis = "pelvis";
inline constexpr const char* kCommonSpine1 = "spine_01";
inline constexpr const char* kCommonSpine2 = "spine_02";
inline constexpr const char* kCommonSpine3 = "spine_03";
inline constexpr const char* kCommonNeck = "neck_01";
inline constexpr const char* kCommonHead = "head";
inline constexpr const char* kCommonClavicleL = "clavicle_l";
inline constexpr const char* kCommonUpperArmL = "upperarm_l";
inline constexpr const char* kCommonLowerArmL = "lowerarm_l";
inline constexpr const char* kCommonHandL = "hand_l";
inline constexpr const char* kCommonClavicleR = "clavicle_r";
inline constexpr const char* kCommonUpperArmR = "upperarm_r";
inline constexpr const char* kCommonLowerArmR = "lowerarm_r";
inline constexpr const char* kCommonHandR = "hand_r";
inline constexpr const char* kCommonThighL = "thigh_l";
inline constexpr const char* kCommonCalfL = "calf_l";
inline constexpr const char* kCommonFootL = "foot_l";
inline constexpr const char* kCommonBallL = "ball_l";
inline constexpr const char* kCommonThighR = "thigh_r";
inline constexpr const char* kCommonCalfR = "calf_r";
inline constexpr const char* kCommonFootR = "foot_r";
inline constexpr const char* kCommonBallR = "ball_r";

// Tabla editable de nombres: «nombre de la fuente = nombre comun», uno por linea; # empieza un comentario; [seccion]
// separa los presets (Mixamo, UE5...). Las comparaciones no distinguen mayusculas y se saltan un prefijo (mixamorig:,
// CC_Base_) si la linea «prefijo = ...» lo declara.
class BoneMap {
public:
    // Lee una seccion (vacia: todas las lineas sin seccion). Devuelve cuantas entradas leyo.
    int Parse(const std::string& text, const std::string& section = "");
    void Add(const std::string& source, const std::string& common);
    // El nombre comun de un hueso de la fuente; el mismo nombre si no esta en la tabla (un esqueleto que ya es el comun).
    std::string ToCommon(const std::string& source) const;
    bool Has(const std::string& source) const;
    std::size_t Size() const { return entries_.size(); }
    // Renombra los huesos de un esqueleto a los comunes. Devuelve cuantos cambio.
    int Rename(Skeleton& skeleton) const;
    static std::vector<std::string> Sections(const std::string& text);

private:
    static std::string Key(const std::string& name, const std::vector<std::string>& prefixes);
    std::map<std::string, std::string> entries_;  // clave normalizada > comun
    std::vector<std::string> prefixes_;
};

// --- Archivo --------------------------------------------------------------------------------------------------------

// rig.bin («EPRG», version 1, little-endian): esqueleto, pesos de cada pieza y animaciones. Va aparte de avatar.bin: la
// piel de una pieza es un VertexSkin por vertice, en el mismo orden que el de la pieza en avatar.bin.
struct RigFile {
    Skeleton skeleton;
    std::vector<SkinPart> skins;
    std::vector<AnimationClip> clips;
    const SkinPart* FindSkin(const std::string& part) const;
    const AnimationClip* FindClip(const std::string& name) const;
};
std::string WriteRigFile(const RigFile& rig);
bool ParseRigFile(const std::string& bytes, RigFile& out, std::string* error = nullptr);
bool LoadRigFile(const std::string& path, RigFile& out, std::string* error = nullptr);

}  // namespace eps
