// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// RigTest.cpp - Maniqui de prueba de la piel por huesos. Ver RigTest.h.
#include "game/RigTest.h"

#include <algorithm>
#include <cmath>

using namespace eps;

namespace game {

namespace {

struct BoneDef {
    const char* name;
    const char* parent;  // nullptr: la raiz
    Vec3f position;      // en el espacio de la malla (m; -Y arriba), en reposo
};

// Brazos colgando (pose A), de pie, mirando a +Z. «_l» a +X, «_r» a -X, como el esqueleto comun.
const BoneDef kBones[] = {
    {kCommonPelvis, nullptr, {0, -0.95f, 0}},
    {kCommonSpine1, kCommonPelvis, {0, -1.15f, 0}},
    {kCommonSpine2, kCommonSpine1, {0, -1.40f, 0}},
    {kCommonNeck, kCommonSpine2, {0, -1.55f, 0}},
    {kCommonHead, kCommonNeck, {0, -1.65f, 0}},
    {kCommonClavicleL, kCommonSpine2, {0.05f, -1.50f, 0}},
    {kCommonUpperArmL, kCommonClavicleL, {0.20f, -1.48f, 0}},
    {kCommonLowerArmL, kCommonUpperArmL, {0.20f, -1.20f, 0}},
    {kCommonHandL, kCommonLowerArmL, {0.20f, -0.95f, 0}},
    {kCommonClavicleR, kCommonSpine2, {-0.05f, -1.50f, 0}},
    {kCommonUpperArmR, kCommonClavicleR, {-0.20f, -1.48f, 0}},
    {kCommonLowerArmR, kCommonUpperArmR, {-0.20f, -1.20f, 0}},
    {kCommonHandR, kCommonLowerArmR, {-0.20f, -0.95f, 0}},
    {kCommonThighL, kCommonPelvis, {0.10f, -0.92f, 0}},
    {kCommonCalfL, kCommonThighL, {0.10f, -0.50f, 0}},
    {kCommonFootL, kCommonCalfL, {0.10f, -0.08f, 0}},
    {kCommonBallL, kCommonFootL, {0.10f, -0.03f, 0.14f}},
    {kCommonThighR, kCommonPelvis, {-0.10f, -0.92f, 0}},
    {kCommonCalfR, kCommonThighR, {-0.10f, -0.50f, 0}},
    {kCommonFootR, kCommonCalfR, {-0.10f, -0.08f, 0}},
    {kCommonBallR, kCommonFootR, {-0.10f, -0.03f, 0.14f}},
};

struct SegmentDef {
    const char* bone;
    Vec3f end;  // donde acaba el tubo (el hueso hijo, o una punta)
    float r0, r1;
    const char* child;  // el hueso con el que se funde al final; nullptr: ninguno
};

const SegmentDef kSegments[] = {
    {kCommonPelvis, {0, -1.15f, 0}, 0.16f, 0.15f, kCommonSpine1},
    {kCommonSpine1, {0, -1.40f, 0}, 0.15f, 0.17f, kCommonSpine2},
    {kCommonSpine2, {0, -1.55f, 0}, 0.17f, 0.06f, kCommonNeck},
    {kCommonNeck, {0, -1.65f, 0}, 0.05f, 0.05f, kCommonHead},
    {kCommonHead, {0, -1.84f, 0}, 0.095f, 0.085f, nullptr},
    {kCommonClavicleL, {0.20f, -1.48f, 0}, 0.05f, 0.055f, kCommonUpperArmL},
    {kCommonUpperArmL, {0.20f, -1.20f, 0}, 0.055f, 0.045f, kCommonLowerArmL},
    {kCommonLowerArmL, {0.20f, -0.95f, 0}, 0.045f, 0.035f, kCommonHandL},
    {kCommonHandL, {0.20f, -0.82f, 0}, 0.035f, 0.028f, nullptr},
    {kCommonClavicleR, {-0.20f, -1.48f, 0}, 0.05f, 0.055f, kCommonUpperArmR},
    {kCommonUpperArmR, {-0.20f, -1.20f, 0}, 0.055f, 0.045f, kCommonLowerArmR},
    {kCommonLowerArmR, {-0.20f, -0.95f, 0}, 0.045f, 0.035f, kCommonHandR},
    {kCommonHandR, {-0.20f, -0.82f, 0}, 0.035f, 0.028f, nullptr},
    {kCommonThighL, {0.10f, -0.50f, 0}, 0.09f, 0.065f, kCommonCalfL},
    {kCommonCalfL, {0.10f, -0.08f, 0}, 0.065f, 0.045f, kCommonFootL},
    {kCommonFootL, {0.10f, -0.03f, 0.14f}, 0.045f, 0.040f, kCommonBallL},
    {kCommonBallL, {0.10f, -0.03f, 0.21f}, 0.040f, 0.030f, nullptr},
    {kCommonThighR, {-0.10f, -0.50f, 0}, 0.09f, 0.065f, kCommonCalfR},
    {kCommonCalfR, {-0.10f, -0.08f, 0}, 0.065f, 0.045f, kCommonFootR},
    {kCommonFootR, {-0.10f, -0.03f, 0.14f}, 0.045f, 0.040f, kCommonBallR},
    {kCommonBallR, {-0.10f, -0.03f, 0.21f}, 0.040f, 0.030f, nullptr},
};

constexpr int kSides = 12;
constexpr int kRings = 8;

Quatf AxisX(float a) { return Quatf::FromAxisAngle({1, 0, 0}, a); }
Quatf AxisZ(float a) { return Quatf::FromAxisAngle({0, 0, 1}, a); }

// Un clip periodico: muestrea f(t) en n instantes (el ultimo repite el primero para que cierre el bucle).
template <class Fn>
void Sampled(std::vector<KeyQuat>& keys, float duration, int n, Fn&& f) {
    for (int i = 0; i <= n; ++i) {
        const float t = duration * static_cast<float>(i) / static_cast<float>(n);
        keys.push_back({t, f(t)});
    }
}

AnimationClip MakeRest(const Skeleton& s) {
    AnimationClip c;
    c.name = "reposo";
    c.duration = 3.0f;
    const float w = 2.0f * static_cast<float>(kPi) / c.duration;
    BoneTrack chest{s.Find(kCommonSpine2), {}, {}, {}};
    Sampled(chest.rotation, c.duration, 12, [&](float t) { return AxisX(0.03f * std::sin(w * t)); });
    BoneTrack head{s.Find(kCommonHead), {}, {}, {}};
    Sampled(head.rotation, c.duration, 12, [&](float t) { return Quatf::FromAxisAngle({0, 1, 0}, 0.12f * std::sin(w * t + 1.0f)); });
    BoneTrack pelvis{s.Find(kCommonPelvis), {}, {}, {}};
    for (int i = 0; i <= 12; ++i) {
        const float t = c.duration * static_cast<float>(i) / 12.0f;
        pelvis.position.push_back({t, Vec3f{0, -0.95f + 0.006f * std::sin(2.0f * w * t), 0}});
    }
    c.tracks = {chest, head, pelvis};
    return c;
}

AnimationClip MakeWave(const Skeleton& s) {
    AnimationClip c;
    c.name = "saludo";
    c.duration = 1.2f;
    const float w = 2.0f * static_cast<float>(kPi) / c.duration;
    BoneTrack upper{s.Find(kCommonUpperArmR), {}, {}, {}};
    // El brazo derecho (a -X) sube de lado casi vertical: gira el vector «abajo» hacia -X y luego arriba.
    Sampled(upper.rotation, c.duration, 4, [&](float) { return AxisZ(2.5f); });
    BoneTrack lower{s.Find(kCommonLowerArmR), {}, {}, {}};
    Sampled(lower.rotation, c.duration, 12, [&](float t) { return AxisZ(0.55f * std::sin(w * t)); });
    BoneTrack head{s.Find(kCommonHead), {}, {}, {}};
    Sampled(head.rotation, c.duration, 4, [&](float) { return Quatf::FromAxisAngle({0, 0, 1}, 0.12f); });
    BoneTrack chest{s.Find(kCommonSpine2), {}, {}, {}};
    Sampled(chest.rotation, c.duration, 4, [&](float) { return AxisZ(0.05f); });
    c.tracks = {upper, lower, head, chest};
    return c;
}

AnimationClip MakeWalk(const Skeleton& s) {
    AnimationClip c;
    c.name = "caminar";
    c.duration = 1.0f;
    const float w = 2.0f * static_cast<float>(kPi) / c.duration;
    const auto leg = [&](const char* thigh, const char* calf, float phase) {
        BoneTrack t{s.Find(thigh), {}, {}, {}};
        Sampled(t.rotation, c.duration, 16, [&](float x) { return AxisX(0.55f * std::sin(w * x + phase)); });
        BoneTrack k{s.Find(calf), {}, {}, {}};
        Sampled(k.rotation, c.duration, 16, [&](float x) { return AxisX(-0.15f - 0.75f * std::max(0.0f, std::sin(w * x + phase + 1.2f))); });
        return std::pair{t, k};
    };
    const auto arm = [&](const char* upper, const char* lower, float phase) {
        BoneTrack u{s.Find(upper), {}, {}, {}};
        Sampled(u.rotation, c.duration, 16, [&](float x) { return AxisX(0.45f * std::sin(w * x + phase)); });
        BoneTrack l{s.Find(lower), {}, {}, {}};
        Sampled(l.rotation, c.duration, 16, [&](float) { return AxisX(-0.3f); });
        return std::pair{u, l};
    };
    const auto [thL, caL] = leg(kCommonThighL, kCommonCalfL, 0.0f);
    const auto [thR, caR] = leg(kCommonThighR, kCommonCalfR, static_cast<float>(kPi));
    const auto [auL, loL] = arm(kCommonUpperArmL, kCommonLowerArmL, static_cast<float>(kPi));
    const auto [auR, loR] = arm(kCommonUpperArmR, kCommonLowerArmR, 0.0f);
    BoneTrack pelvis{s.Find(kCommonPelvis), {}, {}, {}};
    for (int i = 0; i <= 16; ++i) {
        const float t = c.duration * static_cast<float>(i) / 16.0f;
        pelvis.position.push_back({t, Vec3f{0, -0.95f + 0.025f * std::cos(2.0f * w * t), 0}});
    }
    c.tracks = {thL, caL, thR, caR, auL, loL, auR, loR, pelvis};
    return c;
}

}  // namespace

RigFile BuildRigTestFile() {
    RigFile rig;
    for (const BoneDef& def : kBones) {
        Bone b;
        b.name = def.name;
        Vec3f parentAt;
        if (def.parent) {
            for (const BoneDef& p : kBones)
                if (std::string(p.name) == def.parent) parentAt = p.position;
            for (std::size_t i = 0; i < rig.skeleton.bones.size(); ++i)
                if (rig.skeleton.bones[i].name == def.parent) b.parent = static_cast<int>(i);
        }
        b.rest.position = def.position - parentAt;
        rig.skeleton.bones.push_back(std::move(b));
    }
    rig.skeleton.Finalize();

    // Los pesos salen de la misma geometria que la malla (BuildRigTestMesh los recalcula en el mismo orden): aqui solo
    // se rellenan para que el archivo sea completo.
    SkinPart skin;
    skin.name = "maniqui";
    for (const SegmentDef& seg : kSegments) {
        const int bone = rig.skeleton.Find(seg.bone);
        const int child = seg.child ? rig.skeleton.Find(seg.child) : -1;
        const int parent = rig.skeleton.bones[static_cast<std::size_t>(bone)].parent;
        // Cada tubo pesa sobre su hueso y se funde con el padre en el primer tercio y con el hijo en el ultimo.
        const auto weights = [&](float t) {
            std::vector<std::pair<int, float>> inf{{bone, 1.0f}};
            if (parent >= 0 && t < 0.35f) inf.emplace_back(parent, 1.0f - t / 0.35f);
            if (child >= 0 && t > 0.65f) inf.emplace_back(child, (t - 0.65f) / 0.35f);
            return MakeVertexSkin(inf);
        };
        for (int j = 0; j < kRings; ++j)
            for (int k = 0; k < kSides; ++k) skin.vertices.push_back(weights(static_cast<float>(j) / static_cast<float>(kRings - 1)));
        skin.vertices.push_back(weights(0.0f));  // centro de la tapa de abajo
        skin.vertices.push_back(weights(1.0f));  // y de la de arriba
    }
    rig.skins.push_back(std::move(skin));
    rig.clips = {MakeRest(rig.skeleton), MakeWave(rig.skeleton), MakeWalk(rig.skeleton)};
    return rig;
}

MeshData BuildRigTestMesh(const RigFile& rig) {
    MeshData mesh;
    const Skeleton& skeleton = rig.skeleton;
    for (const SegmentDef& seg : kSegments) {
        const int bone = skeleton.Find(seg.bone);
        if (bone < 0) continue;
        Vec3f start;
        for (const BoneDef& d : kBones)
            if (std::string(d.name) == seg.bone) start = d.position;
        const Vec3f axis = seg.end - start;
        const float length = Length(axis);
        const Vec3f a = axis / length;
        const Vec3f ref = std::fabs(a.z) < 0.9f ? Vec3f{0, 0, 1} : Vec3f{0, 1, 0};
        const Vec3f u = Normalize(Cross(a, ref));
        const Vec3f v = Cross(a, u);

        const std::uint32_t first = static_cast<std::uint32_t>(mesh.vertices.size());
        for (int j = 0; j < kRings; ++j) {
            const float t = static_cast<float>(j) / static_cast<float>(kRings - 1);
            const float radius = seg.r0 + (seg.r1 - seg.r0) * t;
            for (int k = 0; k < kSides; ++k) {
                const float angle = 2.0f * static_cast<float>(kPi) * static_cast<float>(k) / static_cast<float>(kSides);
                const Vec3f radial = u * std::cos(angle) + v * std::sin(angle);
                MeshVertex vert;
                vert.position = start + a * (length * t) + radial * radius;
                vert.normal = radial;
                vert.u = static_cast<float>(k) / static_cast<float>(kSides);
                vert.v = t;
                mesh.vertices.push_back(vert);
            }
        }
        const std::uint32_t capLow = static_cast<std::uint32_t>(mesh.vertices.size());
        MeshVertex low;
        low.position = start;
        low.normal = a * -1.0f;
        mesh.vertices.push_back(low);
        MeshVertex high;
        high.position = seg.end;
        high.normal = a;
        mesh.vertices.push_back(high);

        // Los triangulos van con la normal geometrica hacia fuera (la del vertice).
        const auto tri = [&](std::uint32_t i0, std::uint32_t i1, std::uint32_t i2) {
            const Vec3f n = Cross(mesh.vertices[i1].position - mesh.vertices[i0].position, mesh.vertices[i2].position - mesh.vertices[i0].position);
            const Vec3f want = mesh.vertices[i0].normal + mesh.vertices[i1].normal + mesh.vertices[i2].normal;
            if (Dot(n, want) >= 0.0f) mesh.indices.insert(mesh.indices.end(), {i0, i1, i2});
            else mesh.indices.insert(mesh.indices.end(), {i0, i2, i1});
        };
        for (int j = 0; j + 1 < kRings; ++j)
            for (int k = 0; k < kSides; ++k) {
                const std::uint32_t k1 = static_cast<std::uint32_t>((k + 1) % kSides);
                const std::uint32_t a0 = first + static_cast<std::uint32_t>(j * kSides + k), a1 = first + static_cast<std::uint32_t>(j * kSides) + k1;
                const std::uint32_t b0 = a0 + kSides, b1 = a1 + kSides;
                tri(a0, a1, b1);
                tri(a0, b1, b0);
            }
        for (int k = 0; k < kSides; ++k) {
            const std::uint32_t k1 = static_cast<std::uint32_t>((k + 1) % kSides);
            tri(capLow, first + k1, first + static_cast<std::uint32_t>(k));
            const std::uint32_t top = first + static_cast<std::uint32_t>((kRings - 1) * kSides);
            tri(capLow + 1, top + static_cast<std::uint32_t>(k), top + k1);
        }
    }
    if (const SkinPart* skin = rig.FindSkin("maniqui")) ApplySkin(mesh, *skin);
    return mesh;
}

RigTestState& RigTest() {
    static RigTestState state;
    return state;
}

void RigTestFigure::Prepare() {
    if (ready_) return;
    rig_ = BuildRigTestFile();
    mesh_ = BuildRigTestMesh(rig_);
    ik_ = FindBodyIK(rig_.skeleton);
    ready_ = true;
}

Vec3f RigTestFigure::HandTarget(double seconds) const {
    const float a = static_cast<float>(seconds) * 2.2f;
    return {0.30f + 0.12f * std::cos(a), -1.30f + 0.12f * std::sin(a), 0.25f};  // al alcance del brazo (0,53 m)
}

Vec3f RigTestFigure::FootTarget(double seconds) const {
    const float a = static_cast<float>(seconds) * 1.7f;
    return {-0.14f, -0.22f - 0.16f * (0.5f + 0.5f * std::sin(a)), 0.28f + 0.10f * std::sin(a)};
}

void RigTestFigure::Collect(const FrameContext& c, FramePacket& out, const MeshUpload& upload) {
    RigTestState& state = RigTest();
    if (!state.active || !upload) return;
    Prepare();
    if (meshId_ == kNoMesh) meshId_ = upload(mesh_);
    if (meshId_ == kNoMesh) return;

    const double dt = lastTime_ < 0.0 ? 0.0 : std::clamp(c.time - lastTime_, 0.0, 0.1);
    lastTime_ = c.time;
    if (!state.frozen) clock_ += dt;
    else if (state.freezeAt >= 0.0f) clock_ = state.freezeAt;

    // Que clip suena: uno fijo, el ciclo, o una mezcla a mano entre caminar y saludo.
    const AnimationClip* walk = rig_.FindClip("caminar");
    const AnimationClip* wave = rig_.FindClip("saludo");
    if (state.mix >= 0.0f) {
        if (mixLayers_[0] < 0) {
            animator_ = Animator{};
            mixLayers_[0] = animator_.AddLayer(walk, 1.0f - state.mix);
            mixLayers_[1] = animator_.AddLayer(wave, state.mix);
            playing_ = "mezcla";
        }
        animator_.SetLayerWeight(mixLayers_[0], 1.0f - state.mix);
        animator_.SetLayerWeight(mixLayers_[1], state.mix);
    } else {
        mixLayers_[0] = mixLayers_[1] = -1;
        std::string want = state.clip;
        if (state.cycle) {
            static const char* const kOrder[] = {"reposo", "saludo", "caminar"};
            cycleClock_ += dt;
            if (cycleClock_ > 2.0) {
                cycleClock_ = 0.0;
                cycleIndex_ = (cycleIndex_ + 1) % 3;
            }
            want = kOrder[cycleIndex_];
        }
        if (want != playing_) {
            if (const AnimationClip* clip = rig_.FindClip(want)) {
                animator_.Play(clip, 0.2f);
                playing_ = want;
            }
        }
    }
    if (!state.frozen) animator_.Update(static_cast<float>(dt));

    animator_.Evaluate(rig_.skeleton, pose_);
    const float yaw = state.yaw + 3.14159265f;  // la figura mira a +Z: se le da la vuelta para verla de frente
    if (state.ik) {
        const double t = clock_;
        const Vec3f hand = HandTarget(t), foot = FootTarget(t);
        SolveTwoBoneIK(rig_.skeleton, pose_, ik_.armL, hand, {0.55f, -1.05f, -0.30f});
        SolveTwoBoneIK(rig_.skeleton, pose_, ik_.legR, foot, {-0.10f, -0.50f, 0.60f});
    }

    std::vector<BoneMatrix> palette;
    SkinPalette(rig_.skeleton, pose_, palette);

    const Quatf turn = Quatf::FromAxisAngle({0, 1, 0}, yaw);
    const Vec3f centre{0.0f, 0.9f, state.distance};  // los pies 0,9 m bajo el eje de la camara
    MeshInstance mi;
    mi.viewPosition = centre * 0.001f;
    mi.scale = 0.001f;
    mi.rotation = turn;
    mi.lightDirection = Normalize(Vec3f{-0.45f, -0.75f, -0.5f});
    mi.lightColor = {1.25f, 1.1f, 0.95f, 1.0f};
    mi.light2Direction = Normalize(Vec3f{0.7f, 0.2f, 0.6f});
    mi.light2Color = {0.35f, 0.4f, 0.55f, 1.0f};
    mi.ambient = 0.30f;
    mi.ambientColor = {0.66f, 0.57f, 0.49f, 1.0f};
    mi.color = {0.95f, 0.55f, 0.22f, 1.0f};
    mi.id = 0x7e570001u;
    mi.mesh = meshId_;
    mi.boneFirst = static_cast<std::uint32_t>(out.bones.size());
    mi.boneCount = static_cast<std::uint32_t>(palette.size());
    out.bones.insert(out.bones.end(), palette.begin(), palette.end());
    out.meshes.push_back(mi);

    if (state.ik) {
        // Los objetivos, como cruces de 4 cm.
        const auto world = [&](const Vec3f& p) { return centre * 0.001f + turn.ToMatrix().TransformDirection(p) * 0.001f; };
        const auto cross = [&](const Vec3f& p, const Color& color) {
            const float r = 0.04f;
            const Vec3f axes[3] = {{r, 0, 0}, {0, r, 0}, {0, 0, r}};
            for (const Vec3f& ax : axes) out.lines.push_back({world(p - ax), world(p + ax), color});
        };
        cross(HandTarget(clock_), {0.3f, 1.0f, 0.4f, 1.0f});
        cross(FootTarget(clock_), {0.3f, 0.8f, 1.0f, 1.0f});
    }
}

}  // namespace game
