// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// Skeleton.cpp - Esqueleto, piel, animacion, IK, tabla de nombres y archivo rig.bin. Ver Skeleton.h.
#include "epsilon/Skeleton.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <sstream>

namespace eps {

// --- Cuaterniones y transformaciones -------------------------------------------------------------------------------

Vec3f QuatRotate(const Quatf& q, const Vec3f& v) {
    const Vec3f u{q.x, q.y, q.z};
    return v + Cross(u, Cross(u, v) + v * q.w) * 2.0f;
}

Quatf QuatNlerp(const Quatf& a, const Quatf& b, float t) {
    const float dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    const float sign = dot < 0.0f ? -1.0f : 1.0f;
    Quatf r;
    r.x = a.x + (b.x * sign - a.x) * t;
    r.y = a.y + (b.y * sign - a.y) * t;
    r.z = a.z + (b.z * sign - a.z) * t;
    r.w = a.w + (b.w * sign - a.w) * t;
    const float len = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w);
    if (len < 1e-12f) return Quatf{};
    r.x /= len; r.y /= len; r.z /= len; r.w /= len;
    return r;
}

Quatf QuatFromTo(const Vec3f& a, const Vec3f& b) {
    const float dot = Dot(a, b);
    if (dot > 0.999999f) return Quatf{};
    if (dot < -0.999999f) {  // media vuelta alrededor de cualquier perpendicular
        Vec3f axis = Cross(Vec3f{1, 0, 0}, a);
        if (Length(axis) < 1e-3f) axis = Cross(Vec3f{0, 1, 0}, a);
        return Quatf::FromAxisAngle(axis, static_cast<float>(kPi));
    }
    const Vec3f c = Cross(a, b);
    Quatf q;
    q.x = c.x; q.y = c.y; q.z = c.z; q.w = 1.0f + dot;
    return q.Normalized();
}

Mat4f BoneXform::ToMatrix() const { return Translation(position) * rotation.ToMatrix() * Scaling(scale); }

BoneXform Lerp(const BoneXform& a, const BoneXform& b, float t) {
    BoneXform r;
    r.position = a.position + (b.position - a.position) * t;
    r.rotation = QuatNlerp(a.rotation, b.rotation, t);
    r.scale = a.scale + (b.scale - a.scale) * t;
    return r;
}

// --- Esqueleto -----------------------------------------------------------------------------------------------------

bool Skeleton::Finalize(std::string* error) {
    const auto fail = [&](const std::string& message) {
        if (error) *error = message;
        return false;
    };
    if (bones.size() > static_cast<std::size_t>(kMaxSkinBones)) return fail("demasiados huesos para la paleta de la GPU");
    byName_.clear();
    for (std::size_t i = 0; i < bones.size(); ++i) {
        const int p = bones[i].parent;
        if (p >= static_cast<int>(i) || p < -1) return fail("el padre de '" + bones[i].name + "' no va antes que el hueso");
        if (!byName_.emplace(bones[i].name, static_cast<int>(i)).second) return fail("nombre de hueso repetido: " + bones[i].name);
    }
    // Huesos accionados por nombre: el hueso, el que lo mueve y la fraccion de su giro. Solo valen si el que lo mueve va antes y
    // comparte padre (asi el giro se mide en el mismo marco).
    struct Driven { const char* bone; const char* driver; float factor; };
    static constexpr Driven kDrivenBones[] = {{"patella_l", "calf_l", 0.5f}, {"patella_r", "calf_r", 0.5f}};
    for (Bone& b : bones) {
        b.drivenBy = -1;
        b.drivenFactor = 0;
    }
    for (const Driven& d : kDrivenBones) {
        const auto bone = byName_.find(d.bone);
        const auto driver = byName_.find(d.driver);
        if (bone == byName_.end() || driver == byName_.end()) continue;
        if (driver->second >= bone->second || bones[static_cast<std::size_t>(driver->second)].parent != bones[static_cast<std::size_t>(bone->second)].parent) continue;
        bones[static_cast<std::size_t>(bone->second)].drivenBy = driver->second;
        bones[static_cast<std::size_t>(bone->second)].drivenFactor = d.factor;
    }
    std::vector<Mat4f> world;
    PoseToWorld(*this, RestPose(), world);
    restWorld_ = world;
    inverseBind_.resize(world.size());
    for (std::size_t i = 0; i < world.size(); ++i) inverseBind_[i] = InverseAffine(world[i]);
    return true;
}

int Skeleton::Find(const std::string& name) const {
    const auto found = byName_.find(name);
    return found == byName_.end() ? -1 : found->second;
}

Pose Skeleton::RestPose() const {
    Pose pose(bones.size());
    for (std::size_t i = 0; i < bones.size(); ++i) pose[i] = bones[i].rest;
    return pose;
}

void PoseToWorld(const Skeleton& skeleton, const Pose& pose, std::vector<Mat4f>& world) {
    const std::size_t n = std::min(skeleton.bones.size(), pose.size());
    world.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        BoneXform xf = pose[i];
        const Bone& bone = skeleton.bones[i];
        if (bone.drivenBy >= 0 && static_cast<std::size_t>(bone.drivenBy) < n) {
            // Hueso accionado: una fraccion del giro del que lo mueve, medido respecto a su reposo en el marco del padre.
            const std::size_t d = static_cast<std::size_t>(bone.drivenBy);
            const Quatf delta = pose[d].rotation * skeleton.bones[d].rest.rotation.Conjugate();
            xf.rotation = QuatNlerp(Quatf{}, delta, bone.drivenFactor) * xf.rotation;
        }
        const Mat4f local = xf.ToMatrix();
        const int p = bone.parent;
        world[i] = p < 0 ? local : world[static_cast<std::size_t>(p)] * local;
    }
}

void SkinPalette(const Skeleton& skeleton, const Pose& pose, std::vector<BoneMatrix>& palette) {
    std::vector<Mat4f> world;
    PoseToWorld(skeleton, pose, world);
    palette.resize(world.size());
    const std::vector<Mat4f>& inverse = skeleton.InverseBind();
    for (std::size_t i = 0; i < world.size() && i < inverse.size(); ++i) palette[i] = ToBoneMatrix(world[i] * inverse[i]);
}

Vec3f SkinPoint(const std::vector<BoneMatrix>& palette, std::uint32_t indices, std::uint32_t weights, const Vec3f& p) {
    if (weights == 0) return p;
    Vec3f sum;
    for (int k = 0; k < 4; ++k) {
        const float w = static_cast<float>((weights >> (8 * k)) & 0xFFu) / 255.0f;
        if (w <= 0.0f) continue;
        const std::size_t bone = (indices >> (8 * k)) & 0xFFu;
        if (bone >= palette.size()) continue;
        const BoneMatrix& m = palette[bone];
        sum += Vec3f{m.r[0][0] * p.x + m.r[0][1] * p.y + m.r[0][2] * p.z + m.r[0][3],
                     m.r[1][0] * p.x + m.r[1][1] * p.y + m.r[1][2] * p.z + m.r[1][3],
                     m.r[2][0] * p.x + m.r[2][1] * p.y + m.r[2][2] * p.z + m.r[2][3]} * w;
    }
    return sum;
}

Pose BlendPoses(const Pose& a, const Pose& b, float t) {
    Pose out(std::min(a.size(), b.size()));
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = Lerp(a[i], b[i], t);
    return out;
}

// --- Pesos de piel -------------------------------------------------------------------------------------------------

VertexSkin MakeVertexSkin(const std::vector<std::pair<int, float>>& influences) {
    std::vector<std::pair<int, float>> sorted;
    for (const auto& [bone, weight] : influences)
        if (bone >= 0 && bone < 256 && weight > 0.0f) sorted.emplace_back(bone, weight);
    std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    if (sorted.size() > 4) sorted.resize(4);
    VertexSkin skin;
    float total = 0.0f;
    for (const auto& s : sorted) total += s.second;
    if (total <= 0.0f) return skin;
    // Reparto con el resto al mayor, para que sumen justo 255.
    int given = 0;
    for (std::size_t k = 0; k < sorted.size(); ++k) {
        skin.bone[k] = static_cast<std::uint8_t>(sorted[k].first);
        const int w = static_cast<int>(std::lround(sorted[k].second / total * 255.0f));
        skin.weight[k] = static_cast<std::uint8_t>(std::clamp(w, 0, 255));
        given += skin.weight[k];
    }
    const int rest = 255 - given;
    skin.weight[0] = static_cast<std::uint8_t>(std::clamp(static_cast<int>(skin.weight[0]) + rest, 0, 255));
    return skin;
}

std::uint32_t PackBones(const VertexSkin& s) { return static_cast<std::uint32_t>(s.bone[0]) | static_cast<std::uint32_t>(s.bone[1]) << 8 | static_cast<std::uint32_t>(s.bone[2]) << 16 | static_cast<std::uint32_t>(s.bone[3]) << 24; }
std::uint32_t PackWeights(const VertexSkin& s) { return static_cast<std::uint32_t>(s.weight[0]) | static_cast<std::uint32_t>(s.weight[1]) << 8 | static_cast<std::uint32_t>(s.weight[2]) << 16 | static_cast<std::uint32_t>(s.weight[3]) << 24; }

bool ApplySkin(MeshData& mesh, const SkinPart& skin) {
    if (mesh.vertices.size() != skin.vertices.size()) return false;
    for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
        mesh.vertices[i].boneIndices = PackBones(skin.vertices[i]);
        mesh.vertices[i].boneWeights = PackWeights(skin.vertices[i]);
    }
    return true;
}

// --- Animacion -----------------------------------------------------------------------------------------------------

namespace {

// Dos claves y la fraccion entre ellas en el instante t (las claves van ordenadas por tiempo).
template <class Key>
void Segment(const std::vector<Key>& keys, float t, const Key*& a, const Key*& b, float& f) {
    if (keys.size() == 1 || t <= keys.front().time) { a = b = &keys.front(); f = 0; return; }
    if (t >= keys.back().time) { a = b = &keys.back(); f = 0; return; }
    const auto next = std::upper_bound(keys.begin(), keys.end(), t, [](float v, const Key& k) { return v < k.time; });
    b = &*next;
    a = &*(next - 1);
    const float span = b->time - a->time;
    f = span > 1e-9f ? (t - a->time) / span : 0.0f;
}

}  // namespace

void AnimationClip::Sample(float time, Pose& pose) const {
    float t = time;
    if (loop && duration > 1e-6f) {
        t = std::fmod(t, duration);
        if (t < 0) t += duration;
    } else {
        t = std::clamp(t, 0.0f, duration);
    }
    for (const BoneTrack& track : tracks) {
        if (track.bone < 0 || track.bone >= static_cast<int>(pose.size())) continue;
        BoneXform& out = pose[static_cast<std::size_t>(track.bone)];
        if (!track.position.empty()) {
            const KeyVec3 *a, *b;
            float f;
            Segment(track.position, t, a, b, f);
            out.position = a->value + (b->value - a->value) * f;
        }
        if (!track.rotation.empty()) {
            const KeyQuat *a, *b;
            float f;
            Segment(track.rotation, t, a, b, f);
            out.rotation = QuatNlerp(a->value, b->value, f);
        }
        if (!track.scale.empty()) {
            const KeyVec3 *a, *b;
            float f;
            Segment(track.scale, t, a, b, f);
            out.scale = a->value + (b->value - a->value) * f;
        }
    }
}

void Animator::Play(const AnimationClip* clip, float fade) {
    if (!clip) return;
    for (const Layer& l : layers_)
        if (l.clip == clip && l.target > 0.0f) return;  // ya suena
    if (fade <= 0.0f || layers_.empty()) {
        layers_.clear();
        Layer l;
        l.clip = clip;
        l.weight = l.target = 1.0f;
        layers_.push_back(l);
        return;
    }
    for (Layer& l : layers_) {
        l.target = 0.0f;
        l.fadeRate = 1.0f / fade;
    }
    Layer l;
    l.clip = clip;
    l.weight = 0.0f;
    l.target = 1.0f;
    l.fadeRate = 1.0f / fade;
    layers_.push_back(l);
}

int Animator::AddLayer(const AnimationClip* clip, float weight, float speed) {
    Layer l;
    l.clip = clip;
    l.speed = speed;
    l.weight = l.target = std::max(weight, 0.0f);
    layers_.push_back(l);
    return static_cast<int>(layers_.size()) - 1;
}

void Animator::SetLayerWeight(int layer, float weight, float fade) {
    if (layer < 0 || layer >= static_cast<int>(layers_.size())) return;
    Layer& l = layers_[static_cast<std::size_t>(layer)];
    l.target = std::max(weight, 0.0f);
    l.fadeRate = fade > 0.0f ? 1.0f / fade : 0.0f;
    if (fade <= 0.0f) l.weight = l.target;
}

void Animator::Update(float seconds) {
    for (Layer& l : layers_) {
        if (l.clip) {
            l.time += seconds * l.speed;
            if (l.clip->loop && l.clip->duration > 1e-6f) l.time = std::fmod(l.time, l.clip->duration);
            else l.time = std::min(l.time, l.clip->duration);
        }
        if (l.fadeRate <= 0.0f) l.weight = l.target;
        else if (l.weight < l.target) l.weight = std::min(l.weight + l.fadeRate * seconds, l.target);
        else l.weight = std::max(l.weight - l.fadeRate * seconds, l.target);
    }
    layers_.erase(std::remove_if(layers_.begin(), layers_.end(), [](const Layer& l) { return l.weight <= 0.0f && l.target <= 0.0f && l.fadeRate > 0.0f; }), layers_.end());
}

void Animator::Evaluate(const Skeleton& skeleton, Pose& out) const {
    out = skeleton.RestPose();
    float total = 0.0f;
    for (const Layer& l : layers_)
        if (l.clip && l.weight > 0.0f) total += l.weight;
    if (total <= 1e-6f) return;
    float accumulated = 0.0f;
    bool first = true;
    Pose sampled;
    for (const Layer& l : layers_) {
        if (!l.clip || l.weight <= 0.0f) continue;
        sampled = skeleton.RestPose();
        l.clip->Sample(l.time, sampled);
        accumulated += l.weight;
        if (first) {
            out = sampled;
            first = false;
        } else {
            out = BlendPoses(out, sampled, l.weight / accumulated);  // la media ponderada, capa a capa
        }
    }
}

// --- Cinematica inversa --------------------------------------------------------------------------------------------

namespace {

void WorldRotations(const Skeleton& skeleton, const Pose& pose, std::vector<Quatf>& out) {
    out.resize(pose.size());
    for (std::size_t i = 0; i < pose.size(); ++i) {
        const int p = skeleton.bones[i].parent;
        out[i] = p < 0 ? pose[i].rotation : (out[static_cast<std::size_t>(p)] * pose[i].rotation).Normalized();
    }
}

}  // namespace

Vec3f BoneWorldPosition(const Skeleton& skeleton, const Pose& pose, int bone) {
    std::vector<Mat4f> world;
    PoseToWorld(skeleton, pose, world);
    return bone >= 0 && bone < static_cast<int>(world.size()) ? world[static_cast<std::size_t>(bone)].Translation() : Vec3f{};
}

bool SolveTwoBoneIK(const Skeleton& skeleton, Pose& pose, const IKChain& chain, const Vec3f& target, const Vec3f& pole, float weight) {
    const int n = static_cast<int>(std::min(skeleton.bones.size(), pose.size()));
    if (!chain.valid() || chain.root >= n || chain.mid >= n || chain.tip >= n || weight <= 0.0f) return false;
    std::vector<Mat4f> world;
    PoseToWorld(skeleton, pose, world);
    std::vector<Quatf> wq;
    WorldRotations(skeleton, pose, wq);
    const Vec3f A = world[static_cast<std::size_t>(chain.root)].Translation();
    const Vec3f B = world[static_cast<std::size_t>(chain.mid)].Translation();
    const Vec3f C = world[static_cast<std::size_t>(chain.tip)].Translation();
    const float l1 = Length(B - A), l2 = Length(C - B);
    if (l1 < 1e-6f || l2 < 1e-6f) return false;

    const Vec3f toTarget = target - A;
    const float dist = Length(toTarget);
    const Vec3f dir = dist > 1e-6f ? toTarget / dist : Normalize(C - A);
    const float lo = std::fabs(l1 - l2) + 1e-4f, hi = l1 + l2 - 1e-4f;
    const bool reachable = dist <= hi && dist >= lo;
    const float d = std::clamp(dist, lo, hi);

    // Hacia donde se dobla: la componente del polo perpendicular al eje; si no hay, la del codo de ahora.
    Vec3f side = (pole - A) - dir * Dot(pole - A, dir);
    if (Length(side) < 1e-5f) side = (B - A) - dir * Dot(B - A, dir);
    if (Length(side) < 1e-5f) side = Cross(dir, Vec3f{1, 0, 0});
    if (Length(side) < 1e-5f) side = Cross(dir, Vec3f{0, 1, 0});
    side = Normalize(side);

    const float a = (l1 * l1 - l2 * l2 + d * d) / (2.0f * d);
    const float h = std::sqrt(std::max(l1 * l1 - a * a, 0.0f));
    const Vec3f elbow = A + dir * a + side * h;
    const Vec3f reach = A + dir * d;  // adonde llega la punta (el objetivo, o lo mas cerca que se pueda)

    const Quatf d1 = QuatFromTo(Normalize(B - A), Normalize(elbow - A));
    const Quatf d2 = QuatFromTo(Normalize(QuatRotate(d1, C - B)), Normalize(reach - elbow));

    const auto parentRotation = [&](int bone) { const int p = skeleton.bones[static_cast<std::size_t>(bone)].parent; return p < 0 ? Quatf{} : wq[static_cast<std::size_t>(p)]; };
    const Quatf rootWorld = (d1 * wq[static_cast<std::size_t>(chain.root)]).Normalized();
    const Quatf midWorld = (d2 * d1 * wq[static_cast<std::size_t>(chain.mid)]).Normalized();
    const int midParent = skeleton.bones[static_cast<std::size_t>(chain.mid)].parent;
    const Quatf midParentWorld = midParent < 0 ? Quatf{} : (d1 * wq[static_cast<std::size_t>(midParent)]).Normalized();

    BoneXform& rootT = pose[static_cast<std::size_t>(chain.root)];
    BoneXform& midT = pose[static_cast<std::size_t>(chain.mid)];
    const Quatf rootLocal = (parentRotation(chain.root).Conjugate() * rootWorld).Normalized();
    const Quatf midLocal = (midParentWorld.Conjugate() * midWorld).Normalized();
    rootT.rotation = QuatNlerp(rootT.rotation, rootLocal, std::min(weight, 1.0f));
    midT.rotation = QuatNlerp(midT.rotation, midLocal, std::min(weight, 1.0f));
    return reachable;
}

BodyIK FindBodyIK(const Skeleton& skeleton) {
    BodyIK ik;
    ik.armL = {skeleton.Find(kCommonUpperArmL), skeleton.Find(kCommonLowerArmL), skeleton.Find(kCommonHandL)};
    ik.armR = {skeleton.Find(kCommonUpperArmR), skeleton.Find(kCommonLowerArmR), skeleton.Find(kCommonHandR)};
    ik.legL = {skeleton.Find(kCommonThighL), skeleton.Find(kCommonCalfL), skeleton.Find(kCommonFootL)};
    ik.legR = {skeleton.Find(kCommonThighR), skeleton.Find(kCommonCalfR), skeleton.Find(kCommonFootR)};
    return ik;
}

// --- Nombres de huesos -----------------------------------------------------------------------------------------------

namespace {

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string Trim(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}
// Recorre las lineas con su seccion. fn(section, key, value) para cada «clave = valor».
template <class Fn>
void EachEntry(const std::string& text, Fn&& fn) {
    std::istringstream in(text);
    std::string line, section;
    bool first = true;
    while (std::getline(in, line)) {
        if (first && line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF) line.erase(0, 3);  // BOM
        first = false;
        const std::size_t hash = line.find('#');
        if (hash != std::string::npos) line.erase(hash);
        line = Trim(line);
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') { section = Trim(line.substr(1, line.size() - 2)); continue; }
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        fn(section, Trim(line.substr(0, eq)), Trim(line.substr(eq + 1)));
    }
}

}  // namespace

std::string BoneMap::Key(const std::string& name, const std::vector<std::string>& prefixes) {
    std::string k = Lower(name);
    for (const std::string& p : prefixes)
        if (!p.empty() && k.size() > p.size() && k.compare(0, p.size(), p) == 0) { k.erase(0, p.size()); break; }
    return k;
}

int BoneMap::Parse(const std::string& text, const std::string& section) {
    int count = 0;
    const std::string want = Lower(section);
    EachEntry(text, [&](const std::string& sec, const std::string& key, const std::string& value) {
        if (Lower(sec) != want) return;
        if (Lower(key) == "prefijo") { prefixes_.push_back(Lower(value)); return; }
        if (key.empty() || value.empty()) return;
        entries_[Key(key, prefixes_)] = value;
        ++count;
    });
    return count;
}

void BoneMap::Add(const std::string& source, const std::string& common) { entries_[Key(source, prefixes_)] = common; }

std::string BoneMap::ToCommon(const std::string& source) const {
    const auto found = entries_.find(Key(source, prefixes_));
    return found == entries_.end() ? source : found->second;
}

bool BoneMap::Has(const std::string& source) const { return entries_.count(Key(source, prefixes_)) != 0; }

int BoneMap::Rename(Skeleton& skeleton) const {
    int changed = 0;
    for (Bone& b : skeleton.bones) {
        if (!Has(b.name)) continue;
        const std::string to = ToCommon(b.name);
        if (to != b.name) { b.name = to; ++changed; }
    }
    return skeleton.Finalize() ? changed : -1;
}

std::vector<std::string> BoneMap::Sections(const std::string& text) {
    std::vector<std::string> out;
    EachEntry(text, [&](const std::string& sec, const std::string&, const std::string&) {
        if (!sec.empty() && std::find(out.begin(), out.end(), sec) == out.end()) out.push_back(sec);
    });
    return out;
}

// --- Archivo --------------------------------------------------------------------------------------------------------

const SkinPart* RigFile::FindSkin(const std::string& part) const {
    for (const SkinPart& s : skins)
        if (s.name == part) return &s;
    return nullptr;
}
const AnimationClip* RigFile::FindClip(const std::string& name) const {
    for (const AnimationClip& c : clips)
        if (c.name == name) return &c;
    return nullptr;
}

namespace {

constexpr char kRigMagic[4] = {'E', 'P', 'R', 'G'};
constexpr std::uint32_t kRigVersion = 1;

struct Writer {
    std::string out;
    template <class T> void Put(const T& v) { out.append(reinterpret_cast<const char*>(&v), sizeof(T)); }
    void Str(const std::string& s) {
        const auto n = static_cast<std::uint8_t>(std::min<std::size_t>(s.size(), 255));
        Put(n);
        out.append(s, 0, n);
    }
    void Vec(const Vec3f& v) { Put(v.x); Put(v.y); Put(v.z); }
    void Quat(const Quatf& q) { Put(q.x); Put(q.y); Put(q.z); Put(q.w); }
};

struct Reader {
    const std::string& in;
    std::size_t at = 0;
    bool ok = true;
    template <class T> T Get() {
        T v{};
        if (!ok || at + sizeof(T) > in.size()) { ok = false; return v; }
        std::memcpy(&v, in.data() + at, sizeof(T));
        at += sizeof(T);
        return v;
    }
    std::string Str() {
        const auto n = Get<std::uint8_t>();
        if (!ok || at + n > in.size()) { ok = false; return {}; }
        std::string s = in.substr(at, n);
        at += n;
        return s;
    }
    Vec3f Vec() { Vec3f v; v.x = Get<float>(); v.y = Get<float>(); v.z = Get<float>(); return v; }
    Quatf Quat() { Quatf q; q.x = Get<float>(); q.y = Get<float>(); q.z = Get<float>(); q.w = Get<float>(); return q; }
    std::size_t Left() const { return in.size() - at; }
};

}  // namespace

std::string WriteRigFile(const RigFile& rig) {
    Writer w;
    w.out.append(kRigMagic, 4);
    w.Put(kRigVersion);
    w.Put(static_cast<std::uint16_t>(rig.skeleton.bones.size()));
    for (const Bone& b : rig.skeleton.bones) {
        w.Str(b.name);
        w.Put(static_cast<std::int16_t>(b.parent));
        w.Vec(b.rest.position);
        w.Quat(b.rest.rotation);
        w.Vec(b.rest.scale);
    }
    w.Put(static_cast<std::uint16_t>(rig.skins.size()));
    for (const SkinPart& s : rig.skins) {
        w.Str(s.name);
        w.Put(static_cast<std::uint32_t>(s.vertices.size()));
        for (const VertexSkin& v : s.vertices) {
            w.out.append(reinterpret_cast<const char*>(v.bone), 4);
            w.out.append(reinterpret_cast<const char*>(v.weight), 4);
        }
    }
    w.Put(static_cast<std::uint16_t>(rig.clips.size()));
    for (const AnimationClip& c : rig.clips) {
        w.Str(c.name);
        w.Put(c.duration);
        w.Put(static_cast<std::uint8_t>(c.loop ? 1 : 0));
        w.Put(static_cast<std::uint16_t>(c.tracks.size()));
        for (const BoneTrack& t : c.tracks) {
            w.Put(static_cast<std::uint16_t>(t.bone));
            w.Put(static_cast<std::uint32_t>(t.position.size()));
            for (const KeyVec3& k : t.position) { w.Put(k.time); w.Vec(k.value); }
            w.Put(static_cast<std::uint32_t>(t.rotation.size()));
            for (const KeyQuat& k : t.rotation) { w.Put(k.time); w.Quat(k.value); }
            w.Put(static_cast<std::uint32_t>(t.scale.size()));
            for (const KeyVec3& k : t.scale) { w.Put(k.time); w.Vec(k.value); }
        }
    }
    return w.out;
}

bool ParseRigFile(const std::string& bytes, RigFile& out, std::string* error) {
    const auto fail = [&](const std::string& message) {
        if (error) *error = message;
        return false;
    };
    Reader r{bytes};
    if (bytes.size() < 8 || std::memcmp(bytes.data(), kRigMagic, 4) != 0) return fail("no es un rig.bin (falta EPRG)");
    r.at = 4;
    const auto version = r.Get<std::uint32_t>();
    if (version != kRigVersion) return fail("version de rig.bin no soportada: " + std::to_string(version));

    RigFile rig;
    const auto boneCount = r.Get<std::uint16_t>();
    if (boneCount > kMaxSkinBones) return fail("demasiados huesos");
    for (std::uint16_t i = 0; i < boneCount && r.ok; ++i) {
        Bone b;
        b.name = r.Str();
        b.parent = r.Get<std::int16_t>();
        b.rest.position = r.Vec();
        b.rest.rotation = r.Quat();
        b.rest.scale = r.Vec();
        rig.skeleton.bones.push_back(std::move(b));
    }
    if (!r.ok) return fail("rig.bin cortado en el esqueleto");
    std::string finalizeError;
    if (!rig.skeleton.Finalize(&finalizeError)) return fail(finalizeError);

    const auto skinCount = r.Get<std::uint16_t>();
    for (std::uint16_t i = 0; i < skinCount && r.ok; ++i) {
        SkinPart s;
        s.name = r.Str();
        const auto vertexCount = r.Get<std::uint32_t>();
        if (!r.ok || static_cast<std::uint64_t>(vertexCount) * 8 > r.Left()) return fail("rig.bin cortado en los pesos");
        s.vertices.resize(vertexCount);
        for (VertexSkin& v : s.vertices) {
            std::memcpy(v.bone, bytes.data() + r.at, 4);
            std::memcpy(v.weight, bytes.data() + r.at + 4, 4);
            r.at += 8;
            const int sum = v.weight[0] + v.weight[1] + v.weight[2] + v.weight[3];
            if (sum != 0 && sum != 255) return fail("pesos de piel que no suman 255 en " + s.name);
            for (int k = 0; k < 4; ++k)
                if (v.weight[k] != 0 && v.bone[k] >= boneCount) return fail("indice de hueso fuera de rango en " + s.name);
        }
        rig.skins.push_back(std::move(s));
    }

    const auto clipCount = r.Get<std::uint16_t>();
    for (std::uint16_t i = 0; i < clipCount && r.ok; ++i) {
        AnimationClip c;
        c.name = r.Str();
        c.duration = r.Get<float>();
        c.loop = r.Get<std::uint8_t>() != 0;
        const auto trackCount = r.Get<std::uint16_t>();
        for (std::uint16_t t = 0; t < trackCount && r.ok; ++t) {
            BoneTrack track;
            track.bone = r.Get<std::uint16_t>();
            if (track.bone >= boneCount) return fail("pista de animacion de un hueso que no existe en " + c.name);
            const auto readVec = [&](std::vector<KeyVec3>& keys) {
                const auto n = r.Get<std::uint32_t>();
                if (!r.ok || static_cast<std::uint64_t>(n) * 16 > r.Left()) { r.ok = false; return; }
                keys.resize(n);
                for (KeyVec3& k : keys) { k.time = r.Get<float>(); k.value = r.Vec(); }
            };
            readVec(track.position);
            const auto rn = r.Get<std::uint32_t>();
            if (!r.ok || static_cast<std::uint64_t>(rn) * 20 > r.Left()) return fail("rig.bin cortado en las animaciones");
            track.rotation.resize(rn);
            for (KeyQuat& k : track.rotation) { k.time = r.Get<float>(); k.value = r.Quat(); }
            readVec(track.scale);
            c.tracks.push_back(std::move(track));
        }
        rig.clips.push_back(std::move(c));
    }
    if (!r.ok) return fail("rig.bin cortado");
    out = std::move(rig);
    return true;
}

bool LoadRigFile(const std::string& path, RigFile& out, std::string* error) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        if (error) *error = "no se puede abrir " + path;
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return ParseRigFile(buffer.str(), out, error);
}

}  // namespace eps
