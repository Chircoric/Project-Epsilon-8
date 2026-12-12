// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#include "game/AvatarMesh.h"
#include "game/FurCards.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <mutex>
#include <sstream>

namespace game {

using eps::Color;
using eps::MeshData;
using eps::MeshVertex;
using eps::Vec3f;

namespace {

std::mutex rigMutex;
std::shared_ptr<const AvatarRig> currentRig;
std::atomic<bool> bareTest{false};
std::atomic<eps::TextureId> skinTextures[kSkinPhotos][static_cast<int>(AvatarWrinkles::Count)]{};
std::atomic<eps::TextureId> eyeTexture{0};
std::atomic<eps::TextureId> livingEyeTexture{0};
std::atomic<int> furQuality{0};
std::atomic<eps::TextureId> furTexture{0};
std::atomic<eps::TextureId> leatherTexture{0};
std::atomic<eps::TextureId> furCardsTexture{0};
std::atomic<eps::TextureId> furLocksTexture{0};
std::atomic<eps::TextureId> furGrooveTexture{0};
std::atomic<bool> furSolid{false};
std::atomic<bool> furInterpolated{false};
std::atomic<bool> furTextured{false};
std::atomic<bool> furLocks{false};
std::atomic<int> furTexturedLayers{10};  // con las intermedias del contorno (GameModels.cpp), 10 se ve igual que 14 y va unos 19 FPS mas rapido
std::atomic<bool> furFins{true};
std::atomic<int> furOutline{0};
std::atomic<float> coatWetness{0.0f}, coatWetnessTarget{0.0f};
std::atomic<int> forcedFurLayers{-1};
std::atomic<float> furSheen{0.15f};
std::atomic<bool> furGroomed{false};
// Se llenan al cargar (main.cpp), antes de montar tripulantes; despues solo se leen.
std::array<CoatMaps, static_cast<std::size_t>(AvatarRace::Count)> coatMaps;
std::atomic<eps::TextureId> lashTextures[4]{};
std::atomic<eps::TextureId> browTextures[kAvatarBrowStyles]{};

// Lector de bytes con limites: un archivo cortado no se sale del bufer.
struct Reader {
    const std::string& s;
    std::size_t at = 0;
    bool ok = true;
    template <class T>
    T Get() {
        T v{};
        if (at + sizeof(T) > s.size()) {
            ok = false;
            return v;
        }
        std::memcpy(&v, s.data() + at, sizeof(T));
        at += sizeof(T);
        return v;
    }
    std::string Text() {
        const std::uint8_t n = Get<std::uint8_t>();
        if (!ok || at + n > s.size()) {
            ok = false;
            return {};
        }
        std::string t = s.substr(at, n);
        at += n;
        return t;
    }
    std::vector<Vec3f> Vectors(std::uint32_t n) {
        std::vector<Vec3f> v;
        if (static_cast<std::uint64_t>(n) * 12 > s.size() - std::min(at, s.size())) {
            ok = false;
            return v;
        }
        v.resize(n);
        for (Vec3f& p : v) {
            p.x = Get<float>();
            p.y = Get<float>();
            p.z = Get<float>();
        }
        return v;
    }
};

Color Of(const Rgb& c) { return Color{c[0] / 255.0f, c[1] / 255.0f, c[2] / 255.0f, 1.0f}; }
Color Of(int r, int g, int b) { return Color{r / 255.0f, g / 255.0f, b / 255.0f, 1.0f}; }

}  // namespace

const AvatarRigPart* AvatarRig::Find(const std::string& name) const {
    for (const AvatarRigPart& p : parts)
        if (p.name == name) return &p;
    return nullptr;
}

bool ParseAvatarRig(const std::string& bytes, AvatarRig& out, std::string* error) {
    const auto fail = [&](const char* why) {
        if (error) *error = why;
        return false;
    };
    if (bytes.size() < 12 || bytes.compare(0, 4, "EPAV") != 0) return fail("no es un avatar.bin");
    Reader r{bytes, 4};
    const std::uint32_t version = r.Get<std::uint32_t>();
    if (version < 1 || version > 3) return fail("version de avatar.bin desconocida");
    const std::uint32_t count = r.Get<std::uint32_t>();
    if (count > 4096) return fail("demasiadas piezas");
    AvatarRig rig;
    for (std::uint32_t i = 0; i < count && r.ok; ++i) {
        AvatarRigPart p;
        p.name = r.Text();
        const std::uint32_t verts = r.Get<std::uint32_t>();
        p.positions = r.Vectors(verts);
        p.normals = r.Vectors(verts);
        const std::uint32_t idx = r.Get<std::uint32_t>();
        if (!r.ok || static_cast<std::uint64_t>(idx) * 4 > bytes.size()) return fail("archivo cortado");
        p.indices.resize(idx);
        for (std::uint32_t& v : p.indices) {
            v = r.Get<std::uint32_t>();
            if (v >= verts) return fail("indice fuera de la pieza");
        }
        const std::uint8_t shapes = r.Get<std::uint8_t>();
        for (int k = 0; k < shapes && r.ok; ++k) {
            std::string name = r.Text();
            p.shapes.emplace_back(std::move(name), r.Vectors(verts));
        }
        if (version >= 2) {
            // Atributos opcionales, uno por bit: 1, el peso del desenfoque de la cadera; 2, el del pecho;
            // 4 (desde la version 3), la imagen de la pieza y sus coordenadas; 8, las puntas del pecho.
            const std::uint8_t attributes = r.Get<std::uint8_t>();
            if (attributes > (version >= 3 ? 15 : 3)) return fail("atributos de avatar.bin desconocidos");
            for (int bit = 0; bit < 2; ++bit) {
                if (!r.ok || !(attributes & (1 << bit))) continue;
                if (verts > bytes.size() - std::min(r.at, bytes.size())) return fail("archivo cortado");
                std::vector<float>& weights = bit == 0 ? p.censor : p.censorChest;
                weights.resize(verts);
                for (float& w : weights) w = r.Get<std::uint8_t>() / 255.0f;
            }
            if (r.ok && (attributes & 4)) {
                p.image = r.Text();
                if (!r.ok || static_cast<std::uint64_t>(verts) * 8 > bytes.size() - std::min(r.at, bytes.size())) return fail("archivo cortado");
                p.uv.resize(verts);
                for (auto& [u, v] : p.uv) {
                    u = r.Get<float>();
                    v = r.Get<float>();
                }
            }
            if (r.ok && (attributes & 8)) {
                const std::uint8_t tips = r.Get<std::uint8_t>();
                for (int k = 0; k < tips && r.ok; ++k) {
                    const std::uint32_t tip = r.Get<std::uint32_t>();
                    if (r.ok && tip >= verts) return fail("indice fuera de la pieza");
                    p.nipples.push_back(tip);
                }
            }
        }
        rig.parts.push_back(std::move(p));
    }
    if (!r.ok) return fail("archivo cortado");
    out = std::move(rig);
    return true;
}

bool LoadAvatarRig(const std::string& path, AvatarRig& out, std::string* error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (error) *error = "no se pudo abrir " + path;
        return false;
    }
    std::ostringstream all;
    all << in.rdbuf();
    if (!ParseAvatarRig(all.str(), out, error)) return false;
    // rig.bin junto a avatar.bin: la piel de las piezas y los clips.
    const std::filesystem::path rigPath = std::filesystem::path(path).parent_path() / "rig.bin";
    std::error_code ignored;
    if (std::filesystem::exists(rigPath, ignored)) {
        eps::RigFile rig;
        std::string rigError;
        if (LoadRigFile(rigPath.string(), rig, &rigError)) AttachAvatarMotion(out, std::move(rig), error);
        else if (error) *error = "rig.bin: " + rigError;
    }
    return true;
}

int AttachAvatarMotion(AvatarRig& avatar, eps::RigFile rig, std::string* error) {
    int attached = 0;
    for (const eps::SkinPart& skin : rig.skins) {
        const auto found = std::find_if(avatar.parts.begin(), avatar.parts.end(), [&](const AvatarRigPart& p) { return p.name == skin.name; });
        if (found == avatar.parts.end()) continue;
        if (found->positions.size() != skin.vertices.size()) {
            if (error) *error += "rig.bin: la pieza " + skin.name + " tiene " + std::to_string(skin.vertices.size()) + " pesos y " + std::to_string(found->positions.size()) + " vertices\n";
            continue;
        }
        found->skin = skin.vertices;
        ++attached;
    }
    avatar.motion = std::move(rig);
    avatar.hasMotion = true;
    return attached;
}

void SetAvatarSkinTexture(int photo, int wrinkles, eps::TextureId texture) {
    if (photo >= 0 && photo < kSkinPhotos && wrinkles >= 0 && wrinkles < static_cast<int>(AvatarWrinkles::Count)) skinTextures[photo][wrinkles] = texture;
}
eps::TextureId AvatarSkinTexture(int photo, int wrinkles) {
    photo = std::clamp(photo, 0, kSkinPhotos - 1);
    for (int w = std::clamp(wrinkles, 0, static_cast<int>(AvatarWrinkles::Count) - 1); w >= 0; --w)
        if (const eps::TextureId t = skinTextures[photo][w]) return t;
    return photo > 0 ? AvatarSkinTexture(0, wrinkles) : 0;
}
int SkinPhoto(int tone) { return tone >= 4 && tone < kSkinTones - 1 ? 1 : 0; }  // el ultimo tono es el azulado
void SetAvatarEyeTextures(eps::TextureId eye, const std::array<eps::TextureId, 4>& lashes) {
    eyeTexture = eye;
    for (int i = 0; i < 4; ++i) lashTextures[i] = lashes[static_cast<std::size_t>(i)];
}
eps::TextureId AvatarEyeTexture() { return eyeTexture; }
void SetAvatarLivingEyeTexture(eps::TextureId eye) { livingEyeTexture = eye; }
eps::TextureId AvatarLivingEyeTexture() { return livingEyeTexture; }
eps::TextureId AvatarLashTexture(int lashes) { return lashes >= 1 && lashes <= 4 ? lashTextures[lashes - 1].load() : 0; }
void SetAvatarBrowTextures(const std::array<eps::TextureId, kAvatarBrowStyles>& brows) {
    for (int i = 0; i < kAvatarBrowStyles; ++i) browTextures[i] = brows[static_cast<std::size_t>(i)];
}
eps::TextureId AvatarBrowTexture(int brows) { return brows >= 1 && brows <= kAvatarBrowStyles ? browTextures[brows - 1].load() : 0; }

void SetAvatarRig(std::shared_ptr<const AvatarRig> rig) {
    std::lock_guard<std::mutex> lock(rigMutex);
    currentRig = std::move(rig);
}

std::shared_ptr<const AvatarRig> CurrentAvatarRig() {
    std::lock_guard<std::mutex> lock(rigMutex);
    return currentRig;
}

MeshData BlendAvatarPart(const AvatarRigPart& part, const std::vector<std::pair<std::string, float>>& weights, float scale, float widen) {
    std::vector<Vec3f> pos = part.positions;
    // Las barras del cuerpo se solapan (musculo, grasa, hombros, espalda, brazos... mueven la misma piel):
    // sumadas sin mas, con varias al maximo, el cuello y los hombros se hinchaban como globos. Se suman
    // aparte y, en cada vertice, lo que pase de un 10 % sobre la mas fuerte de ellas solo cuenta una quinta parte.
    std::vector<Vec3f> bars(pos.size(), Vec3f{0, 0, 0});
    std::vector<float> strongest(pos.size(), 0.0f);
    for (const auto& [name, w] : weights) {
        if (w == 0.0f) continue;
        const bool bar = name.rfind("rasgo_", 0) != 0 && (name.find("_mas") != std::string::npos || name.find("_menos") != std::string::npos);
        for (const auto& [shape, deltas] : part.shapes) {
            if (shape != name) continue;
            for (std::size_t i = 0; i < pos.size(); ++i) {
                const Vec3f d = deltas[i] * w;
                if (!bar) {
                    pos[i] = pos[i] + d;
                    continue;
                }
                bars[i] = bars[i] + d;
                strongest[i] = std::max(strongest[i], Length(d));
            }
        }
    }
    for (std::size_t i = 0; i < pos.size(); ++i) {
        const float len = Length(bars[i]), allowed = strongest[i] * 1.1f;
        const float kept = len > allowed ? (allowed + (len - allowed) * 0.2f) / len : 1.0f;
        pos[i] = pos[i] + bars[i] * kept;
    }
    for (Vec3f& p : pos) p = Vec3f{p.x * widen * scale, p.y * scale, p.z * widen * scale};
    // Normales de nuevo, suaves: la forma ha cambiado. Sin formas ni ensanche valen las del archivo.
    std::vector<Vec3f> nor;
    if (part.shapes.empty() && widen == 1.0f) {
        nor = part.normals;
    } else {
        nor.assign(pos.size(), Vec3f{0, 0, 0});
        for (std::size_t t = 0; t + 2 < part.indices.size(); t += 3) {
            const std::uint32_t a = part.indices[t], b = part.indices[t + 1], c = part.indices[t + 2];
            const Vec3f n = Cross(pos[b] - pos[a], pos[c] - pos[a]);
            nor[a] = nor[a] + n;
            nor[b] = nor[b] + n;
            nor[c] = nor[c] + n;
        }
        for (std::size_t i = 0; i < nor.size(); ++i) {
            const float len = Length(nor[i]);
            nor[i] = len > 1e-12f ? nor[i] * (1.0f / len) : part.normals[i];
        }
    }
    MeshData mesh;
    mesh.vertices.resize(pos.size());
    for (std::size_t i = 0; i < pos.size(); ++i) {
        MeshVertex& v = mesh.vertices[i];
        v.position = pos[i];
        v.normal = nor[i];
        if (i < part.uv.size()) {
            v.u = part.uv[i].first;
            v.v = part.uv[i].second;
        }
    }
    // La piel por huesos va sobre la forma ya mezclada: en reposo no mueve nada, y solo la usa quien lleve paleta.
    if (part.skin.size() == mesh.vertices.size()) {
        for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
            mesh.vertices[i].boneIndices = eps::PackBones(part.skin[i]);
            mesh.vertices[i].boneWeights = eps::PackWeights(part.skin[i]);
        }
    }
    mesh.indices = part.indices;
    return mesh;
}

std::vector<eps::BoneMatrix> AvatarTestPalette(const eps::Skeleton& skeleton, const std::string& posture, float degrees) {
    using eps::Quatf;
    using eps::Vec3f;
    // Giros en ejes de la malla (-Y arriba, mira a +Z), en orden: cada uno sobre el hueso ya movido por los anteriores.
    struct Turn {
        std::string bone;
        Vec3f axis;
        float degrees;
    };
    const Vec3f x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};
    const auto g = [&](float fallback) { return degrees != 0.0f ? degrees : fallback; };
    std::vector<Turn> turns;
    const auto leg = [&](const char* side, float thigh, float calf) {
        turns.push_back({std::string("thigh_") + side, x, thigh});
        turns.push_back({std::string("calf_") + side, x, -calf});
    };
    if (posture == "rodillas") leg("l", 0, g(90)), leg("r", 0, g(90));
    else if (posture == "sentado") leg("l", g(90), g(90)), leg("r", g(90), g(90));
    else if (posture == "agachado") turns.push_back({"spine_01", x, -30}), leg("l", 90, g(115)), leg("r", 90, g(115));
    else if (posture == "zancada") leg("l", g(50), 60), leg("r", -30, 10);
    else if (posture == "cadera") leg("l", g(90), 90);
    else if (posture == "brazos" || posture == "codos") {
        for (const char* side : {"l", "r"}) {
            const int upper = skeleton.Find(std::string("upperarm_") + side);
            const float s = upper >= 0 && skeleton.RestWorld()[static_cast<std::size_t>(upper)].Translation().x < 0.0f ? -1.0f : 1.0f;
            // Como en un cuerpo real, la clavicula sube una sexta parte del giro (el brazo, el resto): el hombro no se aplasta.
            if (posture == "brazos") turns.push_back({std::string("clavicle_") + side, z, -s * g(120) / 6}), turns.push_back({std::string("upperarm_") + side, z, -s * g(120) * 5 / 6});
            else turns.push_back({std::string("lowerarm_") + side, x, g(100)});
        }
    } else if (posture == "cintura") turns = {{"spine_01", x, -g(45) * 0.5f}, {"spine_03", x, -g(45) * 0.5f}};
    else if (posture == "cabeza") turns = {{"neck_01", y, g(70) * 0.5f}, {"head", y, g(70) * 0.5f}, {"head", x, -20}};
    else return {};

    eps::Pose pose = skeleton.RestPose();
    for (const Turn& t : turns) {
        const int bone = skeleton.Find(t.bone);
        if (bone < 0) continue;
        Quatf parent{};  // giro del padre en la malla, con la pose de ahora
        for (int p = skeleton.bones[static_cast<std::size_t>(bone)].parent; p >= 0; p = skeleton.bones[static_cast<std::size_t>(p)].parent)
            parent = pose[static_cast<std::size_t>(p)].rotation * parent;
        const Quatf turn = Quatf::FromAxisAngle(t.axis, t.degrees * 0.0174532925f);
        Quatf& local = pose[static_cast<std::size_t>(bone)].rotation;
        local = parent.Conjugate() * turn * parent * local;
    }
    std::vector<eps::BoneMatrix> palette;
    eps::SkinPalette(skeleton, pose, palette);
    return palette;
}

int ApplyHairLocks(MeshData& mesh, const AvatarLook& raw, float scale) {
    const AvatarLook look = Sanitized(raw);
    int used = 0;
    for (const HairLock& lock : look.locks) {
        if (!lock.Active()) continue;
        ++used;
        const auto side = [](int v, float reach) { return (static_cast<float>(v) - 50.0f) / 50.0f * reach; };
        const Vec3f centre{side(lock.at[0], 0.18f), -(1.25f + lock.at[1] / 100.0f * 0.62f), side(lock.at[2], 0.22f)};
        const Vec3f push{side(lock.push[0], 0.20f), -side(lock.push[1], 0.20f), side(lock.push[2], 0.20f)};
        const float radius = 0.04f + lock.radius / 100.0f * 0.16f;
        for (const bool mirrored : {false, true}) {
            if (mirrored && !lock.mirror) break;
            const Vec3f c = (mirrored ? Vec3f{-centre.x, centre.y, centre.z} : centre) * scale;
            const Vec3f d = (mirrored ? Vec3f{-push.x, push.y, push.z} : push) * scale;
            const float r = radius * scale;
            for (MeshVertex& v : mesh.vertices) {
                const float t = Length(v.position - c) / r;
                if (t >= 1.0f) continue;
                const float w = (1.0f - t * t) * (1.0f - t * t);
                v.position = v.position + d * w;
            }
        }
    }
    if (used == 0) return 0;
    std::vector<Vec3f> nor(mesh.vertices.size(), Vec3f{0, 0, 0});
    for (std::size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
        const std::uint32_t a = mesh.indices[t], b = mesh.indices[t + 1], c = mesh.indices[t + 2];
        const Vec3f n = Cross(mesh.vertices[b].position - mesh.vertices[a].position, mesh.vertices[c].position - mesh.vertices[a].position);
        nor[a] = nor[a] + n;
        nor[b] = nor[b] + n;
        nor[c] = nor[c] + n;
    }
    for (std::size_t i = 0; i < nor.size(); ++i) {
        const float len = Length(nor[i]);
        if (len > 1e-12f) mesh.vertices[i].normal = nor[i] * (1.0f / len);
    }
    return used;
}

void ShowBothSides(MeshData& mesh) {
    const std::uint32_t verts = static_cast<std::uint32_t>(mesh.vertices.size());
    const std::size_t indices = mesh.indices.size();
    mesh.vertices.reserve(verts * 2);
    for (std::uint32_t i = 0; i < verts; ++i) {
        MeshVertex back = mesh.vertices[i];
        back.normal = back.normal * -1.0f;
        mesh.vertices.push_back(back);
    }
    mesh.indices.reserve(indices * 2);
    for (std::size_t t = 0; t + 2 < indices; t += 3)
        for (const std::size_t k : {t, t + 2, t + 1}) mesh.indices.push_back(mesh.indices[k] + verts);
}

std::vector<std::pair<std::string, float>> AvatarShapeWeights(const AvatarLook& raw) {
    const AvatarLook look = Sanitized(raw);
    std::vector<std::pair<std::string, float>> w;
    const float g = look.gender / 100.0f;
    w.emplace_back("femenino", std::max(0.0f, (0.5f - g) * 2.0f));
    w.emplace_back("masculino", std::max(0.0f, (g - 0.5f) * 2.0f));
    // Las barras: cada una mezcla su forma "_mas" o "_menos" segun a que lado del medio este. Musculo,
    // grasa y pecho tienen una por genero ("_f" y "_m"), que se reparten segun el genero aparente.
    static constexpr struct {
        const char* name;
        bool gendered;
    } kShapes[kAvatarSliders] = {{"musculo", true},  {"grasa", true},    {"profundidad", false},  {"hombros", false}, {"espalda", false}, {"pecho", true},
                                 {"brazos", false},  {"cuello", false},  {"cintura", false},      {"abdomen", false}, {"cadera", false},  {"gluteos", false},
                                 {"piernas", false}, {"muslos", false},  {"pantorrillas", false}, {"lumbar", false},  {"dorsal", false},  {"cuello_avance", false},
        // La cara (construir_rasgos.py).
        {"rasgo_frente_alto", false}, {"rasgo_frente_inclinada", false}, {"rasgo_sienes", false}, {"rasgo_cejas_altura", false}, {"rasgo_cejas_angulo", false},
        {"rasgo_cejas_arco", false}, {"rasgo_pomulos", false}, {"rasgo_mejillas", false}, {"rasgo_nariz_ancho", false}, {"rasgo_nariz_largo", false},
        {"rasgo_nariz_puente", false}, {"rasgo_nariz_punta", false}, {"rasgo_nariz_aletas", false}, {"rasgo_mandibula", false}, {"rasgo_barbilla", false},
        {"rasgo_barbilla_alto", false}, {"rasgo_labios", false}, {"rasgo_boca_ancho", false}, {"rasgo_orejas_tamano", false}, {"rasgo_orejas_separadas", false},
        {"rasgo_orejas_punta", false}};
    for (int i = 0; i < kAvatarSliders; ++i) {
        const float t = (look.body[static_cast<std::size_t>(i)] - 50) / 50.0f;
        if (t == 0.0f) continue;
        const std::string shape = std::string(kShapes[i].name) + (t > 0 ? "_mas" : "_menos");
        // Hasta donde llega cada barra en su extremo: las formas de MPFB de musculo, grasa, cadera, muslos y
        // gluteos al maximo dan cuerpos de caricatura (muslos como globos, trapecios de culturista).
        static constexpr float kReachUp[kAvatarSliders] = {0.7f, 0.75f, 1.0f, 0.8f, 0.8f, 1.0f, 0.8f, 0.8f, 1.0f, 1.0f, 0.6f, 0.6f, 1.0f, 0.6f, 0.8f};
        const float amount = std::abs(t) * (t > 0 && kReachUp[i] > 0.0f ? kReachUp[i] : 1.0f);  // sin cifra (0): entera
        if (!kShapes[i].gendered) {
            w.emplace_back(shape, amount);
            continue;
        }
        if (g < 1.0f) w.emplace_back(shape + "_f", amount * (1.0f - g));
        if (g > 0.0f) w.emplace_back(shape + "_m", amount * g);
    }
    // La raza: la estructura craneal de su animal (construir_craneos.py, esculpida a mano encima) y las
    // orejas humanas recogidas bajo las suyas.
    switch (look.race) {
        case AvatarRace::Feline: w.emplace_back("craneo_felino", 1.0f); break;
        case AvatarRace::Lupine: w.emplace_back("craneo_canido", 1.0f); break;
        case AvatarRace::Vulpine: w.emplace_back("craneo_canido", 0.85f); break;
        case AvatarRace::Leporid: w.emplace_back("craneo_leporido", 1.0f); break;
        case AvatarRace::Saurian: w.emplace_back("craneo_saurio", 1.0f); break;
        case AvatarRace::Cervid: w.emplace_back("craneo_cervido", 1.0f); break;
        case AvatarRace::Avian: w.emplace_back("craneo_aviar", 1.0f); break;
        default: break;
    }
    if (look.race != AvatarRace::Human) w.emplace_back("orejas_ocultas", 1.0f);
    // Bajo la gorra o el sombrero de ala el pelo se aplasta (construir_pelo.py).
    if (look.hat == AvatarHat::Cap || look.hat == AvatarHat::WideBrim) w.emplace_back("bajo_sombrero", 1.0f);
    switch (look.face) {
        case AvatarFace::Round: w.emplace_back("redonda", 1.0f); break;
        case AvatarFace::Long: w.emplace_back("alargada", 1.0f); break;
        case AvatarFace::Angular: w.emplace_back("angulosa", 1.0f); break;
        case AvatarFace::Square: w.emplace_back("cuadrada", 1.0f); break;
        case AvatarFace::Heart: w.emplace_back("corazon", 1.0f); break;
        default: break;
    }
    return w;
}

bool AvatarCensorsChest(const AvatarLook& look) { return Sanitized(look).gender <= 80; }  // por encima, "Masculino"

bool ApplyNippleMap(eps::MeshData& mesh, const std::vector<std::uint32_t>& tips) {
    if (tips.size() != 2 || tips[0] >= mesh.vertices.size() || tips[1] >= mesh.vertices.size()) return false;
    const eps::Vec3f a = mesh.vertices[tips[0]].position, b = mesh.vertices[tips[1]].position;
    const float half = 0.5f * std::fabs(a.x - b.x);  // m: mitad de la separacion de las puntas
    if (half < 1e-3f) return false;
    const float centerX = 0.5f * (a.x + b.x), centerY = 0.5f * (a.y + b.y);  // en el motor, -Y es arriba
    const float perMetre = kNippleSpotOffset / half;  // coordenadas de la imagen por metro, igual en los dos ejes
    for (eps::MeshVertex& v : mesh.vertices) {
        float u = 0.5f + (v.position.x - centerX) * perMetre;
        float w = 0.5f + (v.position.y - centerY) * perMetre;
        if (v.normal.z < 0.1f) w = 1.0f;  // lo que no mira hacia delante, a la franja blanca de arriba
        v.u = std::clamp(u, kNippleEdge, 1.0f - kNippleEdge);
        v.v = std::clamp(w, kNippleEdge, 1.0f - kNippleEdge);
    }
    return true;
}
void SetAvatarBareTest(bool bare) { bareTest = bare; }
bool AvatarBareTest() { return bareTest; }
std::uint64_t AvatarModelKey(const AvatarLook& look) {
    return LookKey(look) ^ (bareTest ? 0x9E3779B97F4A7C15ull : 0ull) ^ (static_cast<std::uint64_t>(furQuality.load()) * 0xC2B2AE3D27D4EB4Full) ^
           (FurCards().empty() ? 0ull : FurCardsRevision() * 0xD6E8FEB86659FD93ull) ^ (FurCardEdit().active ? 0x1B873593ull : 0ull) ^ (furGroomed.load() ? 0x5BD1E9955BD1E995ull : 0ull) ^
           (furLocks.load() ? 0xD6E8FEB86659FD93ull : 0ull) ^ (furSolid.load() ? 0x27D4EB2F165667C5ull : 0ull) ^ (furInterpolated.load() ? 0x94D049BB133111EBull : 0ull) ^ (furTextured.load() ? 0xBF58476D1CE4E5B9ull ^ (static_cast<std::uint64_t>(furTexturedLayers.load()) * 0x9E3779B97F4A7C15ull) ^
                                    (furFins.load() ? 0x632BE59BD9B4E019ull : 0ull) ^ (static_cast<std::uint64_t>(furOutline.load() + 1) * 0xD6E8FEB86659FD93ull)
                              : 0ull);  // las tarjetas de pelo puestas a mano (FurCards.h)
}

void SetAvatarFur(FurQuality quality, eps::TextureId strands) {
    furQuality = static_cast<int>(quality);
    furTexture = strands;
}
void SetAvatarLeatherTexture(eps::TextureId leather) { leatherTexture = leather; }
eps::TextureId AvatarLeatherTexture() { return leatherTexture.load(); }
void SetAvatarFurQuality(FurQuality quality) { furQuality = static_cast<int>(quality); }
void SetAvatarFurSheen(float sheen) { furSheen = std::clamp(sheen, 0.0f, 1.0f); }
float AvatarFurSheen() { return furSheen.load(); }
void SetAvatarFurGroomed(bool groomed) { furGroomed = groomed; }
bool AvatarFurGroomed() { return furGroomed.load(); }
FurQuality AvatarFurQuality() { return static_cast<FurQuality>(std::clamp(furQuality.load(), 0, static_cast<int>(FurQuality::Count) - 1)); }
void SetAvatarFurCards(eps::TextureId atlas) { furCardsTexture = atlas; }
eps::TextureId AvatarFurCardsTexture() { return furCardsTexture.load(); }

std::vector<std::uint8_t> MakeFurCardImage() {
    // Cada mechon, como el pelaje real visto de cerca (de fuera adentro):
    //  - subpelo: muchos pelos cortos (hasta la mitad o dos tercios), algo ondulados y a medio opacar (60 %), que apenas se
    //    juntan; dan cuerpo a la base (oscuro y tupido, cada mechon dejaba una mancha sobre las capas);
    //  - pelo principal: el que se ve; sus pelos se juntan tarde (u^1,6) en una a tres puntas por variante (1, 2, 2, 3), como
    //    el pelo que se pega en mechas, y cada uno acaba algo antes o despues de la punta de su grupo;
    //  - pelos de guarda: cuatro, los mas largos, finos, casi rectos y claros; pasan de la punta del mechon y marcan hacia
    //    donde va el pelo (los pelos claros sueltos de las fotos).
    // Gruesos (de 1,3 a 3,4 px de radio, con 1,5 px de borde suave) para no volverse un punteado al encogerse en la tira. Los
    // pelos nacen fundidos (el primer cuarto de la imagen) sobre una base opaca que va de la raiz a la mitad. Tono de la raiz a la punta
    // de 0,90 a 1,02 por el de cada pelo (0,92 a 1,06, el de las puntas de las capas; mesh.hlsl, CoatStrand: mas oscuros, cada raiz era una mancha), y los de
    // guarda, 1,55 a 1,75 (muy claros: el detalle sobre un pelaje parejo).
    constexpr int N = kFurCardImageSize, W = kFurCardImageSize / kFurCardVariants;
    constexpr int kUnder = 70, kMain = 55, kGuard = 4, kMaxClumps = 3;
    std::vector<float> rgba(static_cast<std::size_t>(N * N * 4), 0.0f);  // premultiplicado mientras se pinta
    std::vector<float> cover(static_cast<std::size_t>(W * N), 0.0f);
    std::vector<std::size_t> touched;
    std::uint32_t s = 0x9E3779B9u;
    const auto rnd = [&]() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return static_cast<float>(s & 0xFFFFFF) / 16777216.0f; };
    // rootX, tipX: de 0 a 1 a lo ancho; rootV, tipV: de 0 (raiz) a 1 (abajo); bend: vaiven de lado (en anchos); wave: ondas.
    struct Hair { float rootX, rootV, tipX, tipV, bend, wave, tone, thick, alpha; };
    constexpr int kClumpsPerVariant[4] = {1, 2, 2, 3};
    for (int variant = 0; variant < kFurCardVariants; ++variant) {
        const int x0 = variant * W;
        const int clumps = kClumpsPerVariant[variant % 4];
        float clumpX[kMaxClumps], clumpV[kMaxClumps];
        for (int c = 0; c < clumps; ++c)
            clumpX[c] = (static_cast<float>(c) + 0.5f + (rnd() - 0.5f) * 0.25f) / static_cast<float>(clumps) * 0.76f + 0.12f, clumpV[c] = 0.82f + 0.10f * rnd();
        const auto nearest = [&](float x) {
            int best = 0;
            for (int c = 1; c < clumps; ++c)
                if (std::fabs(clumpX[c] - x) < std::fabs(clumpX[best] - x)) best = c;
            return best;
        };
        std::vector<Hair> hairs;
        for (int i = 0; i < kUnder; ++i) {
            Hair h;
            h.rootX = 0.08f + 0.84f * rnd();
            h.rootV = 0.05f + 0.15f * rnd();
            const int c = nearest(h.rootX);
            h.tipX = h.rootX + (clumpX[c] - h.rootX) * 0.35f;
            h.tipV = 0.42f + 0.28f * rnd();
            h.bend = (rnd() - 0.5f) * 0.06f, h.wave = 0.015f * rnd();
            // A medias: del tono de las capas y opaco tapaba demasiado poco el fondo; oscuro y opaco, era una mancha.
            h.tone = 0.90f + 0.12f * rnd(), h.thick = 2.2f + 1.0f * rnd(), h.alpha = 0.60f;
            hairs.push_back(h);
        }
        for (int i = 0; i < kMain; ++i) {
            Hair h;
            h.rootX = 0.12f + 0.76f * rnd();
            h.rootV = 0.02f + 0.18f * rnd();
            const int c = nearest(h.rootX + (rnd() - 0.5f) * 0.15f);
            h.tipX = clumpX[c] + (h.rootX - clumpX[c]) * (0.06f + 0.10f * rnd());
            h.tipV = clumpV[c] * (0.84f + 0.16f * rnd());
            h.bend = (rnd() - 0.5f) * 0.05f, h.wave = 0.0f;
            // Del tono de las puntas de las capas: mas claro era una raya clara sobre ellas; mas oscuro, una mancha en cada raiz.
            h.tone = 0.92f + 0.14f * rnd(), h.thick = 2.2f + 1.2f * rnd(), h.alpha = 1.0f;
            hairs.push_back(h);
        }
        for (int i = 0; i < kGuard; ++i) {
            Hair h;
            const int c = i % clumps;
            h.rootX = clumpX[c] + (rnd() - 0.5f) * 0.30f;
            h.rootV = 0.04f + 0.10f * rnd();
            h.tipX = clumpX[c] + (rnd() - 0.5f) * 0.10f;
            h.tipV = std::min(clumpV[c] + 0.06f + 0.06f * rnd(), 0.985f);
            h.bend = (rnd() - 0.5f) * 0.02f, h.wave = 0.0f;
            h.tone = 1.55f + 0.20f * rnd(), h.thick = 1.3f + 0.5f * rnd(), h.alpha = 1.0f;
            hairs.push_back(h);
        }
        // La base: un manto opaco desde la raiz hasta la mitad del mechon, que se funde hasta los cuatro quintos, mas estrecho
        // hacia abajo y con los lados suaves. La raiz queda bajo la piel, asi que lo que asoma ya es macizo y del tono de las
        // capas; solo cerca de la punta quedan los pelos sueltos (la transparencia de antes). Sin base, o fundida desde un
        // cuarto, se veia lo de debajo y cada mechon se leia como una mancha de otro tono con el borde redondo.
        for (int py = 0; py < N; ++py) {
            const float v = static_cast<float>(py) / static_cast<float>(N - 1);
            const float t = std::clamp((v - 0.45f) / 0.35f, 0.0f, 1.0f);
            const float along = 0.97f * (1.0f - t * t * (3.0f - 2.0f * t));
            if (along <= 0.0f) continue;
            const float half = 0.40f * (1.0f - 0.45f * v);
            for (int px = x0; px < x0 + W; ++px) {
                const float x = (static_cast<float>(px - x0) + 0.5f) / static_cast<float>(W);
                const float e = std::clamp((half - std::fabs(x - 0.5f)) / 0.12f, 0.0f, 1.0f);
                const float a = along * e * e * (3.0f - 2.0f * e);
                if (a <= 0.0f) continue;
                const float lit = 0.94f * (0.96f + 0.04f * v);  // el de la raiz del pelo principal y de las puntas de las capas
                float* p = &rgba[static_cast<std::size_t>((py * N + px) * 4)];
                for (int c = 0; c < 3; ++c) p[c] = lit * a;
                p[3] = a;
            }
        }
        // En ese orden: el subpelo debajo, los de guarda encima.
        for (const Hair& h : hairs) {
            const float span = (h.tipV - h.rootV) * static_cast<float>(N - 1);
            const int steps = std::max(16, static_cast<int>(span * 1.5f));
            for (int step = 0; step <= steps; ++step) {
                const float u = static_cast<float>(step) / static_cast<float>(steps);  // 0 raiz, 1 punta
                const float x = h.rootX + (h.tipX - h.rootX) * std::pow(u, 1.6f) + h.bend * std::sin(3.1416f * u) + h.wave * std::sin(18.0f * u + h.rootX * 40.0f);
                const float fx = static_cast<float>(x0) + x * static_cast<float>(W - 1);
                const float v = h.rootV + (h.tipV - h.rootV) * u;
                const float fy = v * static_cast<float>(N - 1);
                const float r = h.thick * (1.0f - 0.75f * u);
                // Nace fundido en el primer cuarto de la imagen (la raiz queda bajo la piel y las capas) y se afina hacia la
                // punta. Fundido hasta la mitad, medio mechon era transparente y se veia la forma de la malla.
                const float fade = std::clamp((v - 0.03f) / 0.22f, 0.0f, 1.0f);
                const float along = fade * fade * (3.0f - 2.0f * fade) * (1.0f - 0.30f * u * u) * h.alpha;
                for (int py = std::max(0, static_cast<int>(fy - r - 2)); py <= std::min(N - 1, static_cast<int>(fy + r + 2)); ++py)
                    for (int px = std::max(x0, static_cast<int>(fx - r - 2)); px <= std::min(x0 + W - 1, static_cast<int>(fx + r + 2)); ++px) {
                        const float d = std::hypot(static_cast<float>(px) + 0.5f - fx, static_cast<float>(py) + 0.5f - fy);
                        // Cobertura de la linea, con 1,5 px de borde suave: el filtro de la textura no tiene escalones que mezclar.
                        const float a = std::clamp((r + 0.75f - d) / 1.5f, 0.0f, 1.0f) * along;
                        const std::size_t k = static_cast<std::size_t>(py * W + (px - x0));
                        if (a > cover[k]) {
                            if (cover[k] == 0.0f) touched.push_back(k);
                            cover[k] = a;
                        }
                    }
            }
            // El pelo entero, de una vez y por encima de lo ya pintado («sobre»), con su color de la raiz a la punta.
            for (const std::size_t k : touched) {
                const int py = static_cast<int>(k / static_cast<std::size_t>(W)), px = x0 + static_cast<int>(k % static_cast<std::size_t>(W));
                const float u = std::clamp((static_cast<float>(py) / static_cast<float>(N - 1) - h.rootV) / std::max(h.tipV - h.rootV, 1e-3f), 0.0f, 1.0f);
                // Un poco mas claro hacia la punta; poco: con mas, cada mechon era una gota oscura con la punta brillante.
                const float lit = (0.90f + 0.12f * std::pow(u, 0.8f)) * h.tone;
                const float col[3] = {lit * (0.97f + 0.05f * u), lit * (0.98f + 0.02f * u), lit * (1.01f - 0.06f * u)};
                const float a = cover[k];
                float* p = &rgba[static_cast<std::size_t>((py * N + px) * 4)];
                for (int c = 0; c < 3; ++c) p[c] = col[c] * a + p[c] * (1.0f - a);
                p[3] = a + p[3] * (1.0f - a);
                cover[k] = 0.0f;
            }
            touched.clear();
        }
    }
    std::vector<std::uint8_t> img(static_cast<std::size_t>(N * N * 4), 0);
    for (std::size_t i = 0; i < img.size(); i += 4) {
        const float a = rgba[i + 3];
        // Sin premultiplicar: donde no hay pelo, el color del pelo de al lado (el filtro de la textura no mete negro en el borde).
        const float inv = a > 1e-4f ? 1.0f / a : 0.0f;
        for (int c = 0; c < 3; ++c) img[i + static_cast<std::size_t>(c)] = static_cast<std::uint8_t>(std::clamp((a > 1e-4f ? rgba[i + static_cast<std::size_t>(c)] * inv : 0.85f) * 255.0f / kFurCardImageScale, 0.0f, 255.0f));
        img[i + 3] = static_cast<std::uint8_t>(std::clamp(a * 255.0f + 0.5f, 0.0f, 255.0f));
    }
    return img;
}

void SetAvatarFurLocks(eps::TextureId atlas) { furLocksTexture = atlas; }
eps::TextureId AvatarFurLocksTexture() { return furLocksTexture.load(); }
void SetAvatarFurSolid(bool solid) { furSolid = solid; }
bool AvatarFurSolid() { return furSolid.load(); }
void SetAvatarFurInterpolated(bool interpolated) { furInterpolated = interpolated; }
bool AvatarFurInterpolated() { return furInterpolated.load(); }
void SetAvatarFurTextured(bool textured) { furTextured = textured; }
bool AvatarFurTextured() { return furTextured.load(); }
void SetAvatarFurLocks(bool locks) { furLocks = locks; }
bool AvatarFurLocks() { return furLocks.load(); }
void SetAvatarFurTexturedLayers(int layers) { furTexturedLayers = std::clamp(layers, 6, 24); }
int AvatarFurTexturedLayers() { return furTexturedLayers.load(); }
void SetAvatarFurFins(bool fins) { furFins = fins; }
bool AvatarFurFins() { return furFins.load(); }
void SetAvatarFurOutline(int style) { furOutline = std::clamp(style, 0, 1); }
int AvatarFurOutline() { return furOutline.load(); }
void SetAvatarFurGroove(eps::TextureId image) { furGrooveTexture = image; }
eps::TextureId AvatarFurGrooveTexture() { return furGrooveTexture.load(); }

std::vector<std::uint8_t> MakeFurGrooveImage() {
    // Las hebras gruesas de un mechon macizo, vistas desenrolladas: kFurGrooveStrands franjas alrededor (U), de la raiz (V 0)
    // a la punta (V 1). Cada franja es un cilindro aplanado: clara en el centro y oscura hacia sus bordes (el surco entre
    // hebras), con su tono (+-6 %) y un vaiven suave. De la raiz a la punta se aclara (la luz pasa por las puntas). En la
    // punta cada hebra se estrecha hasta acabar en punta a su altura (de 0,80 a 1): asi el mechon termina en varias puntas
    // finas y no en un cono liso. Todo con borde suave de un pixel; el centro de la franja se lee de lejos como pelo peinado.
    constexpr int N = kFurGrooveImageSize;
    std::vector<std::uint8_t> img(static_cast<std::size_t>(N) * N * 4, 0);
    std::uint32_t s = 0xC0A7B00Bu;
    const auto rnd = [&]() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return static_cast<float>(s & 0xFFFFFF) / 16777216.0f; };
    const auto smooth = [](float e0, float e1, float x) {
        const float u = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
        return u * u * (3.0f - 2.0f * u);
    };
    struct Strand { float tone, end, wave, phase; };
    Strand strands[kFurGrooveStrands];
    for (Strand& h : strands) h = {0.95f + 0.10f * rnd(), 0.58f + 0.41f * rnd(), 0.10f * rnd(), 6.2832f * rnd()};
    const float px = 1.0f / static_cast<float>(N);
    for (int y = 0; y < N; ++y) {
        const float v = (static_cast<float>(y) + 0.5f) * px;
        for (int x = 0; x < N; ++x) {
            const float u = (static_cast<float>(x) + 0.5f) * px;
            float rgb = 0.0f, alpha = 0.0f;
            // La franja de este punto y la de al lado (por el vaiven, el borde se mueve).
            for (int k = 0; k < kFurGrooveStrands; ++k) {
                const Strand& h = strands[k];
                const float centre = (static_cast<float>(k) + 0.5f + h.wave * std::sin(6.2832f * v * 1.5f + h.phase)) / kFurGrooveStrands;
                float d = std::fabs(u - centre);
                d = std::min(d, 1.0f - d);  // alrededor del tubo: se repite
                // Medio ancho: entera hasta un 70 % de su largo y luego hasta la punta, en punta.
                // Deshilachada: cada hebra se afila desde casi la mitad de su largo y acaba entre 0,58 y 0,99.
                const float half = 0.5f / kFurGrooveStrands * 1.12f * (1.0f - std::pow(smooth(h.end - 0.45f, h.end, v), 0.8f) * 0.98f);
                if (half <= 0.0f || v > h.end) continue;
                const float edge = std::clamp((half - d) / px + 0.5f, 0.0f, 1.0f);  // borde de un pixel
                if (edge <= 0.0f) continue;
                const float across = std::clamp(d / std::max(half, 1e-5f), 0.0f, 1.0f);
                const float ridge = std::sqrt(std::max(1.0f - across * across, 0.0f));  // el cilindro: 1 en el centro
                // Surco suave (de 0,84 a 1): con mas contraste, las franjas se leian como las barbas de una pluma.
                // Con 0,82 en la raiz, el mechon salia un 5 % mas oscuro que la piel de alrededor (medido en captura).
                const float lit = (0.87f + 0.28f * smooth(0.0f, 1.0f, v)) * h.tone * (0.84f + 0.16f * ridge);
                if (edge > alpha) rgb = lit, alpha = edge;
            }
            if (alpha <= 0.0f) rgb = 0.85f;
            std::uint8_t* p = &img[(static_cast<std::size_t>(y) * N + x) * 4];
            const float stored = std::clamp(rgb * 255.0f / kFurCardImageScale, 0.0f, 255.0f);
            p[0] = static_cast<std::uint8_t>(stored * 0.99f);
            p[1] = static_cast<std::uint8_t>(stored);
            p[2] = static_cast<std::uint8_t>(stored * (1.0f - 0.03f * v));
            p[3] = static_cast<std::uint8_t>(std::lround(alpha * 255.0f));
        }
    }
    return img;
}

std::vector<std::uint8_t> MakeFurLockImage() {
    // Como el pelo de las peliculas de animacion visto de cerca: un mechon es un manojo de mechitas (de 5 a 7 por punta), cada
    // una un grupo de pelos finos que nacen juntos y se juntan en su propia punta. Las del centro llegan hasta la punta del
    // mechon; las de los lados acaban antes y algo mas hacia fuera, asi el contorno es una llama con picos y no un cono liso.
    // Cada mechita tiene su curva en S y su tono (de +-8 %): se leen los grupos de pelos, como en las referencias. De dentro afuera:
    //  - un manto suave bajo cada mechita, tupido en la raiz y fundido hacia su punta (sin el, entre pelo y pelo se veia lo de
    //    detras y el mechon parecia ralo);
    //  - subpelo: pelos cortos, mas gruesos y oscuros, que dan cuerpo a la raiz;
    //  - pelo principal: cientos de pelos finos (radio de 0,6 a 1,1 px), a medio opacar, que se juntan en la punta de su mechita;
    //  - pelos sueltos que se escapan hacia fuera cerca de la punta, y unos pocos de guarda, largos y claros, en el centro.
    // La raiz es mas oscura (0,8) y la punta mas clara (hasta 1,2): la luz atraviesa las puntas. Cada pelo se pinta entero de una
    // vez, por su cobertura (borde suave de 1 px), encima de lo ya pintado.
    constexpr int N = kFurLockImageSize, W = kFurLockImageSize / kFurLockVariants;
    std::vector<float> rgba(static_cast<std::size_t>(N) * N * 4, 0.0f);  // premultiplicado mientras se pinta
    std::vector<float> cover(static_cast<std::size_t>(W) * N, 0.0f);
    std::vector<std::size_t> touched;
    std::uint32_t s = 0x51F15EEDu;
    const auto rnd = [&]() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return static_cast<float>(s & 0xFFFFFF) / 16777216.0f; };
    const auto smooth = [](float e0, float e1, float x) {
        const float u = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
        return u * u * (3.0f - 2.0f * u);
    };
    // tips: puntas; half: medio ancho en la raiz (en anchos de la variante); tipV: donde acaba la mas larga; curve: cuanto se
    // tuerce hacia un lado al bajar; spread: cuanto se separan las puntas.
    struct Variant { int tips; float half, tipV, curve, spread; };
    constexpr Variant kVariants[kFurLockVariants] = {{1, 0.34f, 0.965f, 0.03f, 0.0f}, {1, 0.32f, 0.955f, 0.16f, 0.0f}, {2, 0.40f, 0.94f, 0.03f, 0.20f}, {3, 0.44f, 0.90f, 0.0f, 0.27f}};
    // Una mechita: de rootX (en la raiz) a tipX (en endV), con su vaiven en S, su medio ancho en la raiz y su tono.
    struct Clump { float rootX, tipX, endV, bend, half, tone; };
    struct Hair { int clump; float offset, rootV, endV, radius, alpha, tone, drift, wave, phase; };
    for (int variant = 0; variant < kFurLockVariants; ++variant) {
        const Variant& vt = kVariants[variant];
        const int x0 = variant * W;
        std::vector<Clump> clumps;
        const int perTip = vt.tips == 1 ? 7 : 5;
        for (int k = 0; k < vt.tips; ++k) {
            const float slot = vt.tips == 1 ? 0.0f : static_cast<float>(k) / static_cast<float>(vt.tips - 1) * 2.0f - 1.0f;  // -1 .. 1
            const float tipHalf = vt.half / static_cast<float>(vt.tips) * (vt.tips > 1 ? 1.15f : 1.0f);
            const float tipRoot = 0.5f + slot * (vt.half - tipHalf);
            const float tipEnd = vt.tipV * (vt.tips == 3 && k != 1 ? 0.84f : vt.tips == 2 && k == 1 ? 0.90f : 1.0f);
            const float tipAt = 0.5f + slot * vt.spread + (rnd() - 0.5f) * 0.02f;
            for (int c = 0; c < perTip; ++c) {
                const float f = std::clamp((static_cast<float>(c) + 0.5f) / static_cast<float>(perTip) * 2.0f - 1.0f + (rnd() - 0.5f) * 0.18f, -1.0f, 1.0f);
                Clump m;
                m.rootX = tipRoot + f * tipHalf * 0.80f;
                const float shorter = 0.42f * f * f + 0.12f * rnd();  // los de los lados, mas cortos
                m.endV = tipEnd * (1.0f - shorter);
                m.tipX = tipAt + f * (0.04f + 0.30f * shorter) * tipHalf / 0.34f;
                m.bend = (rnd() - 0.5f) * 0.05f;
                m.half = tipHalf / static_cast<float>(perTip) * 1.5f;
                m.tone = 0.95f + 0.10f * rnd();
                clumps.push_back(m);
            }
        }
        // Donde esta la mechita a la altura v (0 a 1 de su largo: u) y cuanto se ha juntado.
        const auto clumpX = [&](const Clump& m, float u, float v) { return m.rootX + (m.tipX - m.rootX) * std::pow(smooth(0.0f, 1.0f, u), 0.9f) + m.bend * std::sin(3.1416f * u) + vt.curve * v * v; };
        const auto gather = [&](float u) { return 1.0f - 0.94f * std::pow(smooth(0.0f, 0.90f, u), 0.85f); };
        // El manto de debajo: cada mechita, un huso suave.
        for (int py = 0; py < N; ++py) {
            const float v = static_cast<float>(py) / static_cast<float>(N - 1);
            for (int px = x0; px < x0 + W; ++px) {
                const float x = (static_cast<float>(px - x0) + 0.5f) / static_cast<float>(W);
                float a = 0.0f;
                for (const Clump& m : clumps) {
                    const float u = v / m.endV;
                    if (u >= 1.0f) continue;
                    const float h = m.half * 1.15f * gather(u);
                    const float d = std::fabs(x - clumpX(m, u, v)) / std::max(h, 1e-4f);
                    a = std::max(a, smooth(1.25f, 0.05f, d) * 0.80f * (1.0f - smooth(0.45f, 0.95f, u)) * smooth(0.0f, 0.16f, v));  // la raiz, fundida: sin esto se cortaba en recto
                }
                if (a <= 0.0f) continue;
                const float lit = 1.06f + 0.10f * v;
                float* p = &rgba[(static_cast<std::size_t>(py) * N + px) * 4];
                for (int c = 0; c < 3; ++c) p[c] = lit * a;
                p[3] = a;
            }
        }
        // Los pelos: subpelo primero, luego el principal, los sueltos y los de guarda (encima).
        std::vector<Hair> hairs;
        const int count = vt.tips == 3 ? 620 : 520;
        for (int pass = 0; pass < 4; ++pass) {
            const int many = pass == 0 ? count * 30 / 100 : pass == 1 ? count * 62 / 100 : pass == 2 ? count * 6 / 100 : std::max(3, count * 2 / 100);
            for (int i = 0; i < many; ++i) {
                Hair h;
                h.clump = std::min(static_cast<int>(rnd() * static_cast<float>(clumps.size())), static_cast<int>(clumps.size()) - 1);
                const Clump& m = clumps[static_cast<std::size_t>(h.clump)];
                const float side = rnd() * 2.0f - 1.0f;
                h.offset = side * m.half;
                h.rootV = 0.05f * rnd();
                h.drift = 0.0f, h.wave = 0.0025f * rnd(), h.phase = 6.28f * rnd();
                if (pass == 0) {  // subpelo
                    h.endV = m.endV * (0.30f + 0.30f * rnd());
                    h.radius = 1.2f + 0.5f * rnd(), h.alpha = 0.35f, h.tone = 0.90f * m.tone;
                } else if (pass == 1) {  // principal: los del borde de la mechita acaban algo antes
                    h.endV = m.endV * (1.0f - 0.16f * side * side * rnd() - 0.04f * rnd());
                    h.radius = 0.7f + 0.5f * rnd(), h.alpha = 0.40f + 0.25f * rnd(), h.tone = m.tone * (0.97f + 0.06f * rnd());
                } else if (pass == 2) {  // sueltos: se escapan hacia fuera del mechon cerca de la punta
                    h.endV = std::min(m.endV * (0.95f + 0.08f * rnd()), 0.99f);
                    h.drift = (m.rootX < 0.5f ? -1.0f : 1.0f) * (0.03f + 0.09f * rnd());
                    h.radius = 0.60f + 0.25f * rnd(), h.alpha = 0.35f, h.tone = 1.03f + 0.06f * rnd();
                } else {  // de guarda, en las mechitas largas
                    h.endV = std::min(m.endV * 1.03f, 0.99f);
                    h.offset *= 0.3f;
                    h.radius = 0.75f, h.alpha = 0.55f, h.tone = 1.10f + 0.06f * rnd();
                }
                hairs.push_back(h);
            }
        }
        for (const Hair& h : hairs) {
            const Clump& m = clumps[static_cast<std::size_t>(h.clump)];
            const float span = (h.endV - h.rootV) * static_cast<float>(N - 1);
            const int steps = std::max(24, static_cast<int>(span * 1.3f));
            for (int step = 0; step <= steps; ++step) {
                const float t = static_cast<float>(step) / static_cast<float>(steps);  // 0 raiz, 1 punta del pelo
                const float v = h.rootV + (h.endV - h.rootV) * t;
                const float u = std::min(v / m.endV, 1.0f);  // por donde va en su mechita
                const float x = clumpX(m, u, v) + h.offset * gather(u) + h.wave * std::sin(14.0f * t + h.phase) + h.drift * smooth(0.45f, 1.0f, t);
                const float fx = static_cast<float>(x0) + x * static_cast<float>(W - 1), fy = v * static_cast<float>(N - 1);
                const float r = h.radius * (1.0f - 0.55f * t);
                // Nace fundido (la raiz queda bajo la piel) y la punta del pelo se desvanece.
                const float along = smooth(0.0f, 0.12f, v) * (1.0f - 0.30f * t * t) * (1.0f - 0.6f * smooth(0.86f, 1.0f, t)) * h.alpha;
                for (int py = std::max(0, static_cast<int>(fy - r - 2)); py <= std::min(N - 1, static_cast<int>(fy + r + 2)); ++py)
                    for (int px = std::max(x0, static_cast<int>(fx - r - 2)); px <= std::min(x0 + W - 1, static_cast<int>(fx + r + 2)); ++px) {
                        const float d = std::hypot(static_cast<float>(px) + 0.5f - fx, static_cast<float>(py) + 0.5f - fy);
                        const float a = std::clamp(r + 0.5f - d, 0.0f, 1.0f) * along;
                        const std::size_t k = static_cast<std::size_t>(py) * W + static_cast<std::size_t>(px - x0);
                        if (a > cover[k]) {
                            if (cover[k] == 0.0f) touched.push_back(k);
                            cover[k] = a;
                        }
                    }
            }
            for (const std::size_t k : touched) {
                const int py = static_cast<int>(k / static_cast<std::size_t>(W)), px = x0 + static_cast<int>(k % static_cast<std::size_t>(W));
                const float v = static_cast<float>(py) / static_cast<float>(N - 1);
                const float t = std::clamp((v - h.rootV) / std::max(h.endV - h.rootV, 1e-3f), 0.0f, 1.0f);
                const float lit = (1.04f + 0.22f * std::pow(t, 0.9f)) * h.tone;
                const float col[3] = {lit * (0.97f + 0.05f * t), lit * (0.98f + 0.02f * t), lit * (1.01f - 0.06f * t)};
                const float a = cover[k];
                float* p = &rgba[(static_cast<std::size_t>(py) * N + px) * 4];
                for (int c = 0; c < 3; ++c) p[c] = col[c] * a + p[c] * (1.0f - a);
                p[3] = a + p[3] * (1.0f - a);
                cover[k] = 0.0f;
            }
            touched.clear();
        }
    }
    // Suavizado: dos pasadas de [1 2 1] de lado a lado (premultiplicado, dentro de cada variante; juntas, [1 4 6 4 1]). Pelos
    // de un pixel con tanto contraste chisporroteaban en pantalla y el mechon se veia tosco; asi se funden en mechitas sin
    // perder la forma. El borde del manto, mas ancho y gradual: el contorno del mechon es suave, no un recorte.
    for (int pass = 0; pass < 2; ++pass) {
        std::vector<float> row(static_cast<std::size_t>(N) * 4);
        for (int py = 0; py < N; ++py) {
            float* line = &rgba[static_cast<std::size_t>(py) * N * 4];
            std::copy(line, line + static_cast<std::size_t>(N) * 4, row.begin());
            for (int px = 0; px < N; ++px) {
                const int first = (px / W) * W, last = first + W - 1;
                const int l = std::max(px - 1, first), r = std::min(px + 1, last);
                for (int c = 0; c < 4; ++c)
                    line[px * 4 + c] = 0.25f * row[static_cast<std::size_t>(l) * 4 + c] + 0.5f * row[static_cast<std::size_t>(px) * 4 + c] + 0.25f * row[static_cast<std::size_t>(r) * 4 + c];
            }
        }
    }
    std::vector<std::uint8_t> img(static_cast<std::size_t>(N) * N * 4, 0);
    for (std::size_t i = 0; i < img.size(); i += 4) {
        const float a = rgba[i + 3];
        const float inv = a > 1e-4f ? 1.0f / a : 0.0f;
        for (int c = 0; c < 3; ++c) img[i + static_cast<std::size_t>(c)] = static_cast<std::uint8_t>(std::clamp((a > 1e-4f ? rgba[i + static_cast<std::size_t>(c)] * inv : 0.95f) * 255.0f / kFurCardImageScale, 0.0f, 255.0f));
        img[i + 3] = static_cast<std::uint8_t>(std::clamp(a * 255.0f + 0.5f, 0.0f, 255.0f));
    }
    return img;
}

eps::TextureId AvatarFurTexture() { return furTexture.load(); }

void ForceFurLayers(int shown) { forcedFurLayers = shown < 0 ? -1 : std::min(shown, kFurLayers); }

int FurLayersFor(float pixelsPerMetre) {
    if (const int forced = forcedFurLayers.load(); forced >= 0) return forced;
    // Una hebra mide 1/40 de baldosa (2,5 mm): con menos de unos 400 px por metro las capas de arriba ya no se distinguen.
    if (pixelsPerMetre >= 400.0f) return kFurLayers;
    if (pixelsPerMetre >= 160.0f) return kFurLayers / 2;
    if (pixelsPerMetre >= 60.0f) return kFurLayers / 4;
    return 0;
}

bool FurLayerShown(int layer, int shown) {
    if (layer < 1 || layer > kFurLayers || shown <= 0) return false;
    const int step = std::max(1, kFurLayers / std::min(shown, kFurLayers));
    return layer % step == 0;
}

void SetAvatarCoatMaps(AvatarRace race, CoatMaps maps) {
    const std::size_t r = static_cast<std::size_t>(race);
    if (r < coatMaps.size()) coatMaps[r] = std::move(maps);
}

const CoatMaps* AvatarCoatMaps(AvatarRace race) {
    const std::size_t r = static_cast<std::size_t>(race);
    if (r >= coatMaps.size()) return nullptr;
    const CoatMaps& m = coatMaps[r];
    return m.width > 0 && m.height > 0 && m.shape.size() == static_cast<std::size_t>(m.width) * static_cast<std::size_t>(m.height) * 4u ? &m : nullptr;
}

float CoatShapeAt(const CoatMaps* maps, float u, float v, int channel) {
    channel = std::clamp(channel, 0, 3);
    if (!maps) return channel == 0 ? 0.5f : channel == 1 ? 1.0f : 0.0f;
    const float x = std::clamp(u, 0.0f, 1.0f) * static_cast<float>(maps->width) - 0.5f, y = std::clamp(v, 0.0f, 1.0f) * static_cast<float>(maps->height) - 0.5f;
    const int x0 = std::clamp(static_cast<int>(std::floor(x)), 0, maps->width - 1), y0 = std::clamp(static_cast<int>(std::floor(y)), 0, maps->height - 1);
    const int x1 = std::min(x0 + 1, maps->width - 1), y1 = std::min(y0 + 1, maps->height - 1);
    const float fx = std::clamp(x - static_cast<float>(x0), 0.0f, 1.0f), fy = std::clamp(y - static_cast<float>(y0), 0.0f, 1.0f);
    const auto at = [&](int px, int py) { return static_cast<float>(maps->shape[(static_cast<std::size_t>(py) * static_cast<std::size_t>(maps->width) + static_cast<std::size_t>(px)) * 4u + static_cast<std::size_t>(channel)]) / 255.0f; };
    return (at(x0, y0) * (1.0f - fx) + at(x1, y0) * fx) * (1.0f - fy) + (at(x0, y1) * (1.0f - fx) + at(x1, y1) * fx) * fy;
}

void SetAvatarWetness(float wetness, bool instant) {
    coatWetnessTarget = std::clamp(wetness, 0.0f, 1.0f);
    if (instant) coatWetness = coatWetnessTarget.load();
}
void UpdateAvatarWetness(float seconds) {
    const float now = coatWetness.load(), target = coatWetnessTarget.load(), step = kWetnessPerSecond * std::max(seconds, 0.0f);
    coatWetness = now < target ? std::min(now + step, target) : std::max(now - step, target);
}
float AvatarWetness() { return coatWetness.load(); }
float AvatarWetnessTarget() { return coatWetnessTarget.load(); }

namespace {

// Ruido para las zonas de color: de valor, sobre una rejilla entera (repetible: la misma figura da siempre el mismo dibujo).
float ZoneHash(int x, int y, int z) {
    std::uint32_t h = static_cast<std::uint32_t>(x) * 73856093u ^ static_cast<std::uint32_t>(y) * 19349663u ^ static_cast<std::uint32_t>(z) * 83492791u;
    h ^= h >> 13;
    h *= 0x5BD1E995u;
    h ^= h >> 15;
    return static_cast<float>(h & 0xFFFFFFu) / 16777216.0f;
}
float ZoneNoise(Vec3f p) {
    const float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z);
    const int x = static_cast<int>(fx), y = static_cast<int>(fy), z = static_cast<int>(fz);
    const auto s = [](float t) { return t * t * (3.0f - 2.0f * t); };
    const float u = s(p.x - fx), v = s(p.y - fy), w = s(p.z - fz);
    const auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
    const float a = lerp(lerp(ZoneHash(x, y, z), ZoneHash(x + 1, y, z), u), lerp(ZoneHash(x, y + 1, z), ZoneHash(x + 1, y + 1, z), u), v);
    const float b = lerp(lerp(ZoneHash(x, y, z + 1), ZoneHash(x + 1, y, z + 1), u), lerp(ZoneHash(x, y + 1, z + 1), ZoneHash(x + 1, y + 1, z + 1), u), v);
    return lerp(a, b, w);
}
float ZoneFbm(Vec3f p) { return (ZoneNoise(p) * 0.57f + ZoneNoise(p * 2.03f + Vec3f{5.2f, 1.3f, 7.7f}) * 0.29f + ZoneNoise(p * 4.01f + Vec3f{2.9f, 8.1f, 3.3f}) * 0.14f); }
// Distancia (m) al punto mas cercano de una rejilla de celdas de lado cell con un punto al azar en cada una; luck, el azar de ese punto.
float ZoneSpot(Vec3f p, float cell, float& luck) {
    const Vec3f q = p * (1.0f / cell);
    const int cx = static_cast<int>(std::floor(q.x)), cy = static_cast<int>(std::floor(q.y)), cz = static_cast<int>(std::floor(q.z));
    float best = 1e9f;
    luck = 0.0f;
    for (int dz = -1; dz <= 1; ++dz)
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const int x = cx + dx, y = cy + dy, z = cz + dz;
                const Vec3f f{static_cast<float>(x) + ZoneHash(x, y, z), static_cast<float>(y) + ZoneHash(x + 31, y, z), static_cast<float>(z) + ZoneHash(x, y + 57, z)};
                const float d = Length(f - q);
                if (d < best) best = d, luck = ZoneHash(x, y, z + 91);
            }
    return best * cell;
}

}  // namespace

std::vector<std::uint8_t> MakeCoatZoneImage(const AvatarRig& rig, AvatarRace race, AvatarMarks marks, int size) {
    if (race != AvatarRace::Feline || size <= 0) return {};
    const auto ends = [](const std::string& n, const char* s) { const std::size_t k = std::strlen(s); return n.size() >= k && n.compare(n.size() - k, k, s) == 0; };
    std::vector<const AvatarRigPart*> parts;
    for (const AvatarRigPart& p : rig.parts)
        if ((ends(p.name, "_felino") || ends(p.name, "_felino_h") || ends(p.name, "_felina")) && !p.indices.empty() && p.uv.size() == p.positions.size() && p.normals.size() == p.positions.size()) parts.push_back(&p);
    if (parts.empty()) return {};
    // Medidas de la figura: la caja de la cabeza (alturas, -Y arriba) y el eje de la cola (de la raiz a la punta).
    // Cada cuerpo (macho «_felino» y hembra «_felino_h») tiene su cabeza: la de la pieza que se pinta (abajo, por pieza).
    float headTop = 1.80f, headBottom = 1.50f, headHeight = 0.30f;
    Vec3f headCentre{0.0f, -1.65f, 0.0f};
    const auto measureHead = [&](const char* name) {
        headTop = 1.80f, headBottom = 1.50f, headCentre = {0.0f, -1.65f, 0.0f};
        if (const AvatarRigPart* head = rig.Find(name); head && !head->positions.empty()) {
            headTop = -1e9f, headBottom = 1e9f;
            Vec3f lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
            for (const Vec3f& p : head->positions) {
                headTop = std::max(headTop, -p.y), headBottom = std::min(headBottom, -p.y);
                lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}, hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
            }
            headCentre = (lo + hi) * 0.5f;
        }
        headHeight = std::max(headTop - headBottom, 0.05f);
    };
    Vec3f tailRoot{0, 0, 0}, tailAxis{0, 0, -1};
    float tailLength = 0.8f;
    if (const AvatarRigPart* tail = rig.Find("cola_felina"); tail && tail->positions.size() > 8) {
        Vec3f mean{0, 0, 0};
        for (const Vec3f& p : tail->positions) mean = mean + p;
        mean = mean * (1.0f / static_cast<float>(tail->positions.size()));
        const auto farthest = [&](const Vec3f& from) {
            Vec3f best = tail->positions.front();
            for (const Vec3f& p : tail->positions)
                if (Length(p - from) > Length(best - from)) best = p;
            return best;
        };
        const Vec3f tip = farthest(mean);
        tailRoot = farthest(tip);
        tailAxis = Normalize(tip - tailRoot);
        tailLength = std::max(Length(tip - tailRoot), 0.1f);
    }
    enum class Zone { Head, Ears, Neck, Torso, Arms, Hands, Legs, Feet, Tail };
    const auto zoneOf = [](const std::string& n) {
        if (n.rfind("cabeza", 0) == 0) return Zone::Head;
        if (n.rfind("orejas", 0) == 0) return Zone::Ears;
        if (n.rfind("cola", 0) == 0) return Zone::Tail;
        if (n.find("cuello") != std::string::npos) return Zone::Neck;
        if (n.find("brazos") != std::string::npos) return Zone::Arms;
        if (n.find("manos") != std::string::npos) return Zone::Hands;
        if (n.find("piernas") != std::string::npos) return Zone::Legs;
        if (n.find("botas") != std::string::npos) return Zone::Feet;
        return Zone::Torso;
    };
    constexpr float kTwoPi = 6.2831853f, kNo = -0.08f;
    // Los dos campos de un punto de la piel: s > 0 dentro de la zona, en metros aproximados hasta el borde.
    const auto fields = [&](Zone zone, const Vec3f& p, const Vec3f& n, float& mark, float& light) {
        const float a = -p.y;                                // altura desde los pies
        const float hy = (headTop - a) / headHeight;         // en la cabeza: 0 arriba, 1 la barbilla
        const float inner = -n.x * (p.x >= 0.0f ? 1.0f : -1.0f);  // hacia el centro del cuerpo (cara interna)
        const float wobble = (ZoneFbm(p * 9.0f + Vec3f{3.1f, 0.7f, 5.3f}) - 0.5f) * 0.02f;  // el borde no es una regla
        // Zona clara: delante del tronco y el cuello, bajo la barbilla y el hocico, la cara interna de brazos y piernas, debajo
        // de la cola y dentro de las orejas.
        switch (zone) {
            // En el tronco, la zona clara se cierra antes de los hombros (unos 14 cm del centro; el brazo empieza a unos 18): si
            // no, el hombro quedaba claro y el brazo, oscuro, con un corte dentado en la costura de las dos piezas. La pieza del
            // cuello baja hasta los hombros: igual.
            case Zone::Torso:
            case Zone::Neck: light = std::min((n.z - 0.40f) * 0.08f, (0.14f - std::fabs(p.x)) * 0.4f); break;
            case Zone::Head: {
                // Con la normal suavizada hacia fuera del centro de la cabeza: con la de la malla, un pliegue de la mejilla
                // (la almohadilla de los bigotes) dejaba una rayita del color de fondo dentro de la zona clara.
                const Vec3f out = Normalize(n + Normalize(p - headCentre));
                light = std::max(std::min(hy - 0.58f, out.z - 0.05f) * 0.15f, (out.y - 0.30f) * 0.08f);
                break;
            }
            case Zone::Arms:
            case Zone::Legs: light = (inner - 0.45f) * 0.06f; break;
            case Zone::Tail: light = (n.y - 0.40f) * 0.06f; break;
            case Zone::Ears: light = (n.z - 0.35f) * 0.06f; break;
            default: light = kNo; break;
        }
        light += wobble;
        // Bandas a lo largo de un eje (la altura; en la cola, su eje): dentro donde el coseno pasa del umbral.
        const auto bands = [&](float period, float threshold, float warpAmount) {
            const float along = zone == Zone::Tail ? Dot(p - tailRoot, tailAxis) : a;
            const float warp = (ZoneFbm(p * 7.0f + Vec3f{1.7f, 4.4f, 2.2f}) - 0.5f) * warpAmount;
            const float phase = (along + warp + 0.012f * std::cos(2.0f * std::atan2(p.x, p.z))) / period;
            const float breakUp = (ZoneNoise(p * 23.0f + Vec3f{9.0f, 2.0f, 6.0f}) - 0.5f) * 0.30f;  // rayas que se cortan
            return (std::cos(kTwoPi * phase) - threshold - breakUp) * period / kTwoPi;
        };
        // Rayas de tigre y de atigrado (docs/diseno-herramienta-pelaje.md): cada raya es una banda con su centro, y el campo, la
        // distancia (m) a ese centro menos su medio grosor. Cada raya (por su numero) tiene su grosor y, segun splitChance, sale
        // doble: dos finas con un hueco en medio, como en el tigre. along ya va torcido por el ruido (separacion irregular).
        const auto stripe = [&](float along, float period, float halfWidth, float splitChance, int seed) {
            const float phase = along / period, k = std::floor(phase + 0.5f);
            const float d = std::fabs(phase - k) * period;
            const int ki = static_cast<int>(k);
            const float hw = halfWidth * (0.70f + 0.60f * ZoneHash(ki, seed, 7));
            float s = hw - d;
            if (ZoneHash(ki, seed, 13) < splitChance) s = std::min(s, d - hw * 0.32f);
            return s;
        };
        // Lo lejos que esta un punto del tronco de la espalda (0, el espinazo) hacia delante (1, el centro del pecho): +Z es delante.
        const float frontness = std::atan2(std::fabs(p.x), -p.z) / 3.14159265f;
        // Por el brazo (en reposo baja abierto unos 50 grados): a lo largo de el, para que las rayas lo crucen.
        const float alongArm = 0.77f * std::fabs(p.x) - 0.64f * a;
        const float alongTail = Dot(p - tailRoot, tailAxis);
        switch (marks) {
            case AvatarMarks::None: mark = kNo, light = kNo; break;
            case AvatarMarks::Gradient: mark = light, light = kNo; break;  // la marca es la zona clara, con su color
            case AvatarMarks::Stripes: {
                if (zone == Zone::Hands || zone == Zone::Feet || zone == Zone::Ears) { mark = kNo; break; }
                mark = bands(zone == Zone::Tail ? 0.060f : zone == Zone::Head ? 0.035f : 0.075f, 0.35f, 0.05f);
                // El vientre, limpio; no en los hombros (alli la raya sigue la del brazo, sin corte en la costura).
                if (zone == Zone::Torso || zone == Zone::Neck) mark -= std::max(0.0f, n.z - 0.25f) * 0.06f * std::clamp((0.17f - std::fabs(p.x)) / 0.04f, 0.0f, 1.0f);
                if (zone == Zone::Arms || zone == Zone::Legs) mark -= std::max(0.0f, inner - 0.30f) * 0.05f;
                if (zone == Zone::Head) {
                    // Las bandas, solo por los lados y la nuca (arriba y de cara se cruzarian con las lineas de la frente).
                    mark -= std::max(0.0f, hy - 0.45f) * 0.15f + std::max(0.0f, 0.55f - std::max(std::fabs(n.x), -n.z)) * 0.20f;
                    // Las lineas de la frente (la «M» de los gatos atigrados).
                    const float lines = (std::cos(kTwoPi * p.x / 0.018f) - 0.55f) * 0.018f / kTwoPi - std::max(0.0f, hy - 0.33f) * 0.12f - std::max(0.0f, -n.z) * 0.05f;
                    mark = std::max(mark, lines);
                }
                break;
            }
            case AvatarMarks::Spots: {
                if (zone == Zone::Ears) { mark = kNo; break; }
                float luck = 0.0f;
                const float cell = zone == Zone::Head ? 0.028f : zone == Zone::Hands || zone == Zone::Feet ? 0.025f : 0.050f;
                const float distance = ZoneSpot(p, cell, luck);
                mark = cell * (0.22f + 0.12f * luck) - distance;
                if (zone == Zone::Torso || zone == Zone::Neck) mark -= std::max(0.0f, n.z - 0.45f) * 0.04f;
                if (zone == Zone::Head) mark -= std::max(0.0f, hy - 0.55f) * 0.10f;
                break;
            }
            case AvatarMarks::Mask: {
                // Antifaz de lado a lado de los ojos, el dorso de las orejas, las manos y anillos en la cola (como un mapache).
                if (zone == Zone::Head) mark = std::min((0.075f - std::fabs(hy - 0.47f)) * headHeight, (n.z - 0.10f) * 0.06f);
                else if (zone == Zone::Ears) mark = (-n.z - 0.10f) * 0.06f;
                else if (zone == Zone::Hands) mark = 0.05f;
                else if (zone == Zone::Tail) mark = bands(0.070f, 0.0f, 0.01f);
                else mark = kNo;
                break;
            }
            case AvatarMarks::Tribal: {
                // Galones en uve por delante y por detras del tronco, anillos gruesos en brazos, piernas y cola, dos lineas en
                // cada mejilla.
                if (zone == Zone::Torso || zone == Zone::Neck) {
                    const float phase = (a + 0.9f * std::fabs(p.x)) / 0.11f + (ZoneFbm(p * 5.0f) - 0.5f) * 0.15f;
                    mark = (std::cos(kTwoPi * phase) - 0.70f) * 0.11f / kTwoPi;
                } else if (zone == Zone::Arms || zone == Zone::Legs || zone == Zone::Tail) {
                    mark = bands(0.10f, 0.72f, 0.0f);
                } else if (zone == Zone::Head) {
                    mark = (std::cos(kTwoPi * hy * headHeight / 0.022f) - 0.60f) * 0.022f / kTwoPi - std::max(0.0f, 0.45f - std::fabs(n.x)) * 0.10f -
                           std::max(0.0f, std::fabs(hy - 0.60f) - 0.15f) * 0.30f;
                } else {
                    mark = kNo;
                }
                break;
            }
            case AvatarMarks::Glow: {
                // Lineas finas por los costados, brazos y piernas, y por la frente y las mejillas (brillan en mesh.hlsl).
                if (zone == Zone::Hands || zone == Zone::Feet || zone == Zone::Ears) { mark = kNo; break; }
                mark = bands(0.09f, 0.82f, 0.03f) - std::max(0.0f, std::fabs(n.z) - 0.55f) * 0.05f;
                if (zone == Zone::Head) mark = std::max(mark - 0.02f, (std::cos(kTwoPi * p.x / 0.03f) - 0.85f) * 0.03f / kTwoPi - std::max(0.0f, hy - 0.70f) * 0.2f);
                break;
            }
            case AvatarMarks::Tiger: {
                // Tigre: rayas oscuras de grosor y separacion irregulares, muchas dobles, que bajan del espinazo hacia delante y se
                // afilan antes del vientre; bandas por fuera de brazos y piernas (menos abajo); anillos en la cola y la punta
                // negra; en la cara, lineas en la frente, tres rayas en cada mejilla y el blanco encima de los ojos, en las
                // mejillas y el hocico; el dorso de las orejas, negro.
                const float warp = (ZoneFbm(p * 3.0f + Vec3f{4.1f, 0.3f, 2.7f}) - 0.5f) * 0.09f + (ZoneFbm(p * 11.0f + Vec3f{0.6f, 7.2f, 1.9f}) - 0.5f) * 0.020f;
                const float ragged = (ZoneNoise(p * 31.0f + Vec3f{3.0f, 5.0f, 1.0f}) - 0.5f) * 0.006f;  // el borde, deshilachado
                switch (zone) {
                    case Zone::Torso:
                    case Zone::Neck: {
                        const float s = stripe(a + 0.10f * frontness + warp, 0.068f, 0.013f, 0.40f, 1);
                        const float k = std::floor((a + 0.10f * frontness + warp) / 0.068f + 0.5f);
                        const float reach = 0.50f + 0.22f * ZoneHash(static_cast<int>(k), 3, 5);  // hasta donde baja cada raya (el pecho, blanco)
                        mark = s - std::max(0.0f, frontness - reach) * 0.08f + ragged;
                        break;
                    }
                    case Zone::Arms:
                    case Zone::Legs: {
                        const float along = zone == Zone::Arms ? alongArm : a;
                        mark = stripe(along + warp, 0.060f, 0.011f, 0.30f, zone == Zone::Arms ? 2 : 4) - std::max(0.0f, inner + 0.15f) * 0.05f + ragged;
                        if (zone == Zone::Legs) mark -= std::max(0.0f, 0.40f - a) * 0.08f;  // abajo de la pierna, casi ninguna
                        break;
                    }
                    case Zone::Tail: {
                        mark = stripe(alongTail + warp * 0.3f, 0.070f, 0.016f, 0.0f, 5) + ragged;
                        mark = std::max(mark, (alongTail - 0.88f * tailLength) * 0.5f);  // la punta, negra
                        break;
                    }
                    case Zone::Head: {
                        const Vec3f rel = p - headCentre;
                        // Lineas de la frente: cortas, apiladas, solo entre los ojos y la coronilla.
                        const float forehead = stripe(a + warp * 0.2f, 0.013f, 0.0028f, 0.0f, 6) - std::max(0.0f, std::fabs(rel.x) - 0.030f) * 0.30f -
                                               std::max(0.0f, hy - 0.36f) * 0.25f - std::max(0.0f, 0.12f - hy) * 0.25f - std::max(0.0f, 0.25f - n.z) * 0.05f;
                        // Mejillas: tres rayas que van de detras del ojo hacia la oreja, bajando un poco.
                        const float cheekAlong = a + 0.45f * (headCentre.z - p.z);
                        // Solo por fuera (los lados de la cabeza, por detras del hocico): el hocico y la barbilla quedan blancos.
                        const float cheek = stripe(cheekAlong + warp * 0.2f, 0.024f, 0.0040f, 0.0f, 8) - std::max(0.0f, 0.62f - std::fabs(n.x)) * 0.10f -
                                            std::max(0.0f, 0.050f - std::fabs(rel.x)) * 0.40f - std::max(0.0f, std::fabs(hy - 0.60f) - 0.14f) * 0.25f;
                        // La nuca y la coronilla: bandas como las del cuerpo, mas juntas.
                        const float back = stripe(a + warp * 0.5f, 0.032f, 0.006f, 0.20f, 9) - std::max(0.0f, n.z + 0.20f) * 0.06f;
                        mark = std::max({forehead, cheek, back}) + ragged * 0.5f;
                        // El blanco del tigre: encima de cada ojo, en las mejillas y el hocico.
                        const float overEye = 0.011f - std::hypot(std::fabs(rel.x) - 0.024f, (hy - 0.40f) * headHeight) - std::max(0.0f, 0.30f - n.z) * 0.05f;
                        light = std::max({light, overEye, (hy - 0.52f) * 0.10f - std::max(0.0f, -0.15f - n.z) * 0.25f});  // la nuca, sin blanco
                        break;
                    }
                    case Zone::Ears: mark = (-n.z - 0.05f) * 0.06f; break;
                    default: mark = kNo; break;
                }
                break;
            }
            case AvatarMarks::Tabby: {
                // Atigrado (tabby caballa): rayas finas y regulares que bajan del lomo, una linea oscura por el espinazo, dos
                // collares cruzando el pecho, anillos en brazos, piernas y cola (la punta, oscura), la «M» de la frente y una linea
                // fina detras de cada ojo.
                const float warp = (ZoneFbm(p * 4.0f + Vec3f{2.3f, 6.1f, 0.4f}) - 0.5f) * 0.035f;
                const float ragged = (ZoneNoise(p * 27.0f + Vec3f{8.0f, 1.0f, 4.0f}) - 0.5f) * 0.004f;
                switch (zone) {
                    case Zone::Torso:
                    case Zone::Neck: {
                        mark = stripe(a + 0.05f * frontness + warp, 0.046f, 0.0075f, 0.0f, 11) - std::max(0.0f, frontness - 0.72f) * 0.08f + ragged;
                        // La linea del espinazo, de la nuca a la cola.
                        mark = std::max(mark, 0.012f - std::fabs(p.x) - std::max(0.0f, n.z + 0.35f) * 0.08f);
                        // Los collares: dos lineas por delante, bajo la garganta.
                        const float neck = headBottom;
                        const float collar = std::max(0.006f - std::fabs(a - (neck - 0.05f)), 0.005f - std::fabs(a - (neck - 0.10f))) - std::max(0.0f, 0.30f - n.z) * 0.05f;
                        mark = std::max(mark, collar + ragged);
                        break;
                    }
                    case Zone::Arms:
                    case Zone::Legs: mark = stripe((zone == Zone::Arms ? alongArm : a) + warp, 0.042f, 0.0065f, 0.0f, 12) - std::max(0.0f, inner - 0.20f) * 0.03f + ragged; break;
                    case Zone::Tail: mark = std::max(stripe(alongTail + warp * 0.3f, 0.050f, 0.010f, 0.0f, 13), (alongTail - 0.90f * tailLength) * 0.5f) + ragged; break;
                    case Zone::Head: {
                        const Vec3f rel = p - headCentre;
                        // La «M»: tres lineas verticales en la frente (la del centro, mas larga).
                        const float m = (std::cos(kTwoPi * rel.x / 0.016f) - 0.55f) * 0.016f / kTwoPi - std::max(0.0f, std::fabs(rel.x) - 0.026f) * 0.3f -
                                        std::max(0.0f, hy - (std::fabs(rel.x) < 0.006f ? 0.36f : 0.30f)) * 0.15f - std::max(0.0f, -n.z) * 0.05f;
                        // Detras de cada ojo, una linea fina hacia atras.
                        const float eyeLine = 0.0035f - std::fabs((hy - 0.47f) * headHeight) - std::max(0.0f, 0.45f - std::fabs(n.x)) * 0.06f -
                                              std::max(0.0f, p.z - headCentre.z - 0.02f) * 0.3f;
                        // Bandas por los lados y la nuca.
                        const float sides = stripe(a + warp * 0.5f, 0.026f, 0.0045f, 0.0f, 14) - std::max(0.0f, hy - 0.45f) * 0.15f -
                                            std::max(0.0f, 0.55f - std::max(std::fabs(n.x), -n.z)) * 0.20f;
                        mark = std::max({m, eyeLine, sides}) + ragged * 0.5f;
                        break;
                    }
                    default: mark = kNo; break;
                }
                break;
            }
            default: mark = kNo; break;
        }
        // Pruebas (EPS_REJILLA): en lugar de las rayas, una rejilla cada 8 cm por todo el cuerpo para ver como se pinta y se
        // estira el color: las lineas horizontales (altura) con el color de las marcas y las verticales (planos x y z) claras.
        static const bool grid = std::getenv("EPS_REJILLA") != nullptr;
        if (grid && marks == AvatarMarks::Stripes) {
            constexpr float kHalf = 0.005f;
            const auto off = [](float s) { return std::fabs(s - 0.08f * std::round(s / 0.08f)); };  // a la linea mas cercana
            mark = kHalf - off(a);
            light = kHalf - std::min(off(p.x), off(p.z));
        }
    };
    constexpr float kRamp = 0.05f;  // m: de la mitad (el borde) a 0 o a 1: el paso mas difuminado de mesh.hlsl llega a unos 5 cm
    const auto encode = [&](float s) { return static_cast<std::uint8_t>(std::lround(std::clamp(0.5f + s / (2.0f * kRamp), 0.0f, 1.0f) * 255.0f)); };
    // Hacia donde va el pelo en la piel (el mismo flujo que inclina las capas en GameModels.cpp): hacia abajo; en la cabeza y las
    // orejas, tambien hacia atras; en la cola, de la raiz a la punta. Sin su parte normal queda sobre la piel.
    // Igual que las capas (GameModels.cpp, furFlow): donde la piel mira arriba o abajo, hacia fuera (gradual en 6 cm del centro), y
    // con el peso de la punta (0,45). Sin eso, en el pecho y los hombros los pelos sueltos iban rectos y el pelaje en abanico.
    const auto flowOf = [&](Zone zone, const Vec3f& p, const Vec3f& n) {
        if (zone == Zone::Head || zone == Zone::Ears) {
            const Vec3f f{0.0f, 1.0f, -0.85f};
            return f - n * Dot(f, n);
        }
        if (zone != Zone::Tail) {
            const float upward = std::clamp((-n.y - 0.35f) / 0.5f, 0.0f, 1.0f), downward = std::clamp((n.y - 0.35f) / 0.5f, 0.0f, 1.0f);
            const float out = 0.9f * std::clamp(p.x / 0.06f, -1.0f, 1.0f);
            const Vec3f f = Vec3f{0.0f, 1.45f, 0.0f} + Vec3f{out, 0.0f, -0.6f} * upward + Vec3f{out, 0.0f, 0.0f} * downward;
            return f - n * Dot(f, n);
        }
        const Vec3f f = tailAxis;
        return f - n * Dot(f, n);
    };
    const std::size_t texels = static_cast<std::size_t>(size) * static_cast<std::size_t>(size);
    std::vector<std::uint8_t> img(texels * 4u, 0), covered(texels, 0);
    std::vector<float> flowU(texels, 0.0f), flowV(texels, 0.0f);
    const float fs = static_cast<float>(size);
    for (const AvatarRigPart* part : parts) {
        const Zone zone = zoneOf(part->name);
        measureHead(ends(part->name, "_felino_h") ? "cabeza_felino_h" : "cabeza_felino");
        for (std::size_t t = 0; t + 2 < part->indices.size(); t += 3) {
            const std::uint32_t i0 = part->indices[t], i1 = part->indices[t + 1], i2 = part->indices[t + 2];
            if (i0 >= part->positions.size() || i1 >= part->positions.size() || i2 >= part->positions.size()) continue;
            const float x0 = part->uv[i0].first * fs, y0 = part->uv[i0].second * fs, x1 = part->uv[i1].first * fs, y1 = part->uv[i1].second * fs;
            const float x2 = part->uv[i2].first * fs, y2 = part->uv[i2].second * fs;
            const float area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
            if (std::fabs(area) < 1e-9f) continue;
            // Como cambia la posicion con la UV en este triangulo (dP/du, dP/dv): con eso, el flujo de la piel pasa a la UV.
            const Vec3f e1 = part->positions[i1] - part->positions[i0], e2 = part->positions[i2] - part->positions[i0];
            const float du1 = (x1 - x0) / fs, dv1 = (y1 - y0) / fs, du2 = (x2 - x0) / fs, dv2 = (y2 - y0) / fs;
            const float det = du1 * dv2 - du2 * dv1;
            const Vec3f alongU = std::fabs(det) > 1e-12f ? (e1 * dv2 - e2 * dv1) * (1.0f / det) : Vec3f{1, 0, 0};
            const Vec3f alongV = std::fabs(det) > 1e-12f ? (e2 * du1 - e1 * du2) * (1.0f / det) : Vec3f{0, 1, 0};
            const float uu = Dot(alongU, alongU), uv = Dot(alongU, alongV), vv = Dot(alongV, alongV), gram = uu * vv - uv * uv;
            const int minX = std::max(0, static_cast<int>(std::floor(std::min({x0, x1, x2})))), maxX = std::min(size - 1, static_cast<int>(std::ceil(std::max({x0, x1, x2}))));
            const int minY = std::max(0, static_cast<int>(std::floor(std::min({y0, y1, y2})))), maxY = std::min(size - 1, static_cast<int>(std::ceil(std::max({y0, y1, y2}))));
            for (int py = minY; py <= maxY; ++py)
                for (int px = minX; px <= maxX; ++px) {
                    const float cx = static_cast<float>(px) + 0.5f, cy = static_cast<float>(py) + 0.5f;
                    const float w0 = ((x1 - cx) * (y2 - cy) - (x2 - cx) * (y1 - cy)) / area;
                    const float w1 = ((x2 - cx) * (y0 - cy) - (x0 - cx) * (y2 - cy)) / area;
                    const float w2 = 1.0f - w0 - w1;
                    if (w0 < -1e-4f || w1 < -1e-4f || w2 < -1e-4f) continue;
                    const Vec3f pos = part->positions[i0] * w0 + part->positions[i1] * w1 + part->positions[i2] * w2;
                    const Vec3f nrm = Normalize(part->normals[i0] * w0 + part->normals[i1] * w1 + part->normals[i2] * w2);
                    float mark = kNo, light = kNo;
                    fields(zone, pos, nrm, mark, light);
                    const std::size_t k = static_cast<std::size_t>(py) * static_cast<std::size_t>(size) + static_cast<std::size_t>(px);
                    img[k * 4u] = encode(mark);
                    img[k * 4u + 1u] = encode(light);
                    // El flujo en la UV: la combinacion de dP/du y dP/dv mas parecida a el (minimos cuadrados).
                    const Vec3f f = flowOf(zone, pos, nrm);
                    const float fu = Dot(alongU, f), fv = Dot(alongV, f);
                    float a = std::fabs(gram) > 1e-20f ? (vv * fu - uv * fv) / gram : 0.0f, b = std::fabs(gram) > 1e-20f ? (uu * fv - uv * fu) / gram : 1.0f;
                    const float len = std::hypot(a, b);
                    if (len > 1e-12f) a /= len, b /= len;
                    else a = 0.0f, b = 1.0f;
                    flowU[k] = a;
                    flowV[k] = b;
                    covered[k] = 1;
                }
        }
    }
    // El flujo de cada triangulo es uno: se suaviza dentro de las islas para que no cambie de golpe de un triangulo a otro.
    for (int pass = 0; pass < 3; ++pass) {
        std::vector<float> nu = flowU, nv = flowV;
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x) {
                const std::size_t k = static_cast<std::size_t>(y) * static_cast<std::size_t>(size) + static_cast<std::size_t>(x);
                if (!covered[k]) continue;
                float su = 0.0f, sv = 0.0f;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int nx = x + dx, ny = y + dy;
                        if (nx < 0 || ny < 0 || nx >= size || ny >= size) continue;
                        const std::size_t j = static_cast<std::size_t>(ny) * static_cast<std::size_t>(size) + static_cast<std::size_t>(nx);
                        if (covered[j]) su += flowU[j], sv += flowV[j];
                    }
                const float len = std::hypot(su, sv);
                if (len > 1e-6f) nu[k] = su / len, nv[k] = sv / len;
            }
        flowU.swap(nu);
        flowV.swap(nv);
    }
    for (std::size_t k = 0; k < texels; ++k)
        if (covered[k]) {
            img[k * 4u + 2u] = static_cast<std::uint8_t>(std::lround((0.5f + 0.5f * flowU[k]) * 255.0f));
            img[k * 4u + 3u] = static_cast<std::uint8_t>(std::lround((0.5f + 0.5f * flowV[k]) * 255.0f));
        }
    // Unos pixeles de relleno alrededor de cada isla: la media de los vecinos ya pintados (los cuatro canales).
    for (int pass = 0; pass < 6; ++pass) {
        std::vector<std::uint8_t> next = covered;
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x) {
                const std::size_t k = static_cast<std::size_t>(y) * static_cast<std::size_t>(size) + static_cast<std::size_t>(x);
                if (covered[k]) continue;
                int sum[4] = {0, 0, 0, 0}, count = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int nx = x + dx, ny = y + dy;
                        if (nx < 0 || ny < 0 || nx >= size || ny >= size) continue;
                        const std::size_t j = static_cast<std::size_t>(ny) * static_cast<std::size_t>(size) + static_cast<std::size_t>(nx);
                        if (!covered[j]) continue;
                        for (int c = 0; c < 4; ++c) sum[c] += img[j * 4u + static_cast<std::size_t>(c)];
                        ++count;
                    }
                if (count == 0) continue;
                for (int c = 0; c < 4; ++c) img[k * 4u + static_cast<std::size_t>(c)] = static_cast<std::uint8_t>(sum[c] / count);
                next[k] = 1;
            }
        covered.swap(next);
    }
    return img;
}

std::vector<std::uint8_t> MakeFurStrandImage() {
    // Una hebra por casilla de una rejilla fina (G x G, repetible), con el centro, la altura y el tono al azar; la altura y el
    // tono tambien siguen un reparto en mechones (rejilla gruesa), como el pelo real, que se junta en puntas. Cada pixel guarda
    // la hebra mas alta que lo cubre en la raiz (radio 0,47 casillas); mesh.hlsl (CoatStrand) decide en cada capa si sigue
    // ahi y la afina hacia su punta.
    constexpr int N = kFurImageSize, G = kStrandsPerTile, C = 6;  // C: casillas gruesas por lado (G debe ser multiplo)
    static_assert(G % C == 0, "los mechones deben cubrir hebras enteras");
    constexpr float kRootRadius = 0.42f;
    struct Strand { float x, y, height, tone, id; };
    std::vector<Strand> strands(static_cast<std::size_t>(G * G));
    std::vector<float> clumpHeight(static_cast<std::size_t>(C * C)), clumpTone(static_cast<std::size_t>(C * C));
    std::uint32_t s = 0x1234567u;
    const auto rnd = [&]() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return static_cast<float>(s & 0xFFFFFF) / 16777216.0f; };
    for (std::size_t i = 0; i < clumpHeight.size(); ++i) clumpHeight[i] = 0.82f + 0.18f * rnd(), clumpTone[i] = 0.94f + 0.06f * rnd();
    for (int gy = 0; gy < G; ++gy)
        for (int gx = 0; gx < G; ++gx) {
            Strand& st = strands[static_cast<std::size_t>(gy * G + gx)];
            const std::size_t clump = static_cast<std::size_t>((gy * C / G) * C + gx * C / G);
            st.x = 0.2f + 0.6f * rnd();
            st.y = 0.2f + 0.6f * rnd();
            st.height = std::min(1.0f, (0.45f + 0.55f * std::pow(rnd(), 0.7f)) * clumpHeight[clump]);
            // Poca diferencia de tono de una hebra a la de al lado (eso, de cerca, es ruido); la variacion de color de verdad
            // la pone el sombreado en manchas (mesh.hlsl), y algunas hebras claras resaltan.
            st.tone = (0.88f + 0.12f * rnd()) * clumpTone[clump];
            st.id = rnd();
            if (st.id > 0.93f) st.tone = std::min(1.0f, st.tone * 1.12f);
        }
    const auto byte = [](float x) { return static_cast<std::uint8_t>(std::clamp(x * 255.0f + 0.5f, 0.0f, 255.0f)); };
    std::vector<std::uint8_t> img(static_cast<std::size_t>(N * N * 4));
    for (int py = 0; py < N; ++py)
        for (int px = 0; px < N; ++px) {
            const float fx = (static_cast<float>(px) + 0.5f) / static_cast<float>(N) * static_cast<float>(G), fy = (static_cast<float>(py) + 0.5f) / static_cast<float>(N) * static_cast<float>(G);
            const int cx = static_cast<int>(fx), cy = static_cast<int>(fy);
            const Strand* best = nullptr;
            float bestDistance = 0.0f;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int gx = (cx + dx + G) % G, gy = (cy + dy + G) % G;
                    const Strand& st = strands[static_cast<std::size_t>(gy * G + gx)];
                    const float ex = static_cast<float>(cx + dx) + st.x - fx, ey = static_cast<float>(cy + dy) + st.y - fy;
                    const float d = std::sqrt(ex * ex + ey * ey);
                    if (d < kRootRadius && (!best || st.height > best->height)) best = &st, bestDistance = d;
                }
            std::uint8_t* p = &img[static_cast<std::size_t>((py * N + px) * 4)];
            if (best) {
                p[0] = byte(best->tone);
                p[1] = std::max<std::uint8_t>(byte(best->height), 8);  // nunca 0: el 0 es «no hay hebra»
                p[2] = byte(bestDistance / kRootRadius);
                p[3] = byte(best->id);
            } else {
                // Entre hebras, el fondo de la piel: gris medio en la base y nada en las capas.
                p[0] = 128;
                p[1] = 0;
                p[2] = 255;
                p[3] = 255;
            }
        }
    return img;
}

float AvatarBodyWidth(const AvatarLook& raw) {
    const AvatarLook look = Sanitized(raw);
    const auto t = [&](AvatarSlider s) { return (look.Slider(s) - 50) / 50.0f; };
    const float fat = t(AvatarSlider::Fat);
    const float w = 1.0f + (fat > 0 ? 0.20f : 0.10f) * fat + 0.08f * t(AvatarSlider::Muscle) + 0.05f * t(AvatarSlider::Shoulders);
    const float g = look.gender / 100.0f;
    return w * (1.0f + 0.05f * (g - 0.5f));
}

std::vector<AvatarPiece> AvatarPieces(const AvatarLook& raw) {
    AvatarLook look = Sanitized(raw);
    // Sin ropa (prueba): ni traje, ni armadura, ni nada a la espalda; la cabeza, como la lleve.
    const bool bare = bareTest;
    if (bare) {
        look.outfit = AvatarOutfit::Underwear;
        look.armor = AvatarArmor::None;
        look.pack = AvatarPack::Nothing;
    }
    std::vector<AvatarPiece> out;
    using A = AvatarPiece::Anchor;
    const auto add = [&](const std::string& part, const Color& c, float glow = 0.35f, bool body = false, AvatarPiece::Anchor anchor = AvatarPiece::Anchor::None) { out.push_back({part, c, glow, body, anchor}); };
    // Lo que va en la cabeza sigue a la cabeza mezclada.
    const auto head = [&](const std::string& part, const Color& c, float glow = 0.35f) { add(part, c, glow, false, A::Head); };
    const Color suit = Of(look.suit), trim = Of(look.trim), visor = Of(look.visor);
    const Color coat = Of(SkinTone(look.skin, look.race));
    const Color hair = Of(PaletteColor(AvatarPaint::Hair, look.hairColor));
    const bool closed = look.helmet == AvatarHelmet::Closed || look.helmet == AvatarHelmet::Crest;
    const bool civilian = look.outfit == AvatarOutfit::Civilian;
    const Color jacket = Of(110, 70, 40);
    // En ropa interior se ve la piel de todo el cuerpo (la base censurada) y la prenda va encima.
    const bool underwear = look.outfit == AvatarOutfit::Underwear;
    const auto worn = [&](const Color& c) { return underwear ? coat : c; };

    // El cuerpo, zona a zona, del color de la ropa.
    add("cuerpo_cuello", coat);
    add("cuerpo_manos", worn(look.helmet == AvatarHelmet::None || civilian ? coat : trim));
    add("cuerpo_botas", worn(trim));
    add("cuerpo_piernas", worn(civilian ? Of(50, 55, 70) : suit));
    add("cuerpo_cinturon", worn(trim));
    add("cuerpo_torso", worn(look.outfit == AvatarOutfit::PilotJacket ? jacket : suit));
    add("cuerpo_brazos", worn(civilian ? coat : look.outfit == AvatarOutfit::PilotJacket ? jacket : suit));
    switch (look.outfit) {
        case AvatarOutfit::Underwear:
            if (!bare) add("ropa_interior", trim);
            break;
        case AvatarOutfit::Science: add("ropa_bata", Of(235, 238, 240), 0.35f, true); break;
        case AvatarOutfit::PilotJacket: add("ropa_cuello", Of(225, 210, 185), 0.35f, true); break;
        case AvatarOutfit::Command: add("ropa_charreteras", Of(255, 210, 90), 0.6f, true); break;
        case AvatarOutfit::Engineer: add("ropa_cinto", Of(120, 100, 70), 0.35f, true); break;
        default: break;
    }

    // La cabeza (del cuerpo de MPFB) y lo que es de cada raza.
    add("cabeza", coat);
    // Hasta aqui solo hay piel (y la ropa interior, que la tapa): sin ella, todo lleva su desenfoque.
    if (bare)
        for (AvatarPiece& p : out) {
            p.bareSkin = true;
            p.coverChest = AvatarCensorsChest(look);
        }
    const char* ears = nullptr;
    const char* tail = nullptr;
    switch (look.race) {
        case AvatarRace::Feline: ears = "orejas_felina"; tail = "cola_felina"; break;
        case AvatarRace::Lupine: ears = "orejas_lupina"; tail = "cola_lupina"; break;
        case AvatarRace::Vulpine: ears = "orejas_vulpina"; tail = "cola_vulpina"; break;
        case AvatarRace::Leporid: ears = "orejas_leporida"; tail = "cola_leporida"; break;
        case AvatarRace::Saurian: ears = "aletas_sauria"; tail = "cola_sauria"; break;
        case AvatarRace::Avian: tail = "cola_aviar"; head("pico_aviar", Of(240, 170, 50)); if (!closed) head("cresta_aviar", hair); break;
        case AvatarRace::Cervid: ears = "orejas_cervida"; tail = "cola_cervida"; if (!closed) head("cuernas_cervida", Of(150, 115, 80)); break;
        case AvatarRace::Ursine:
        case AvatarRace::Rodent: break;
        case AvatarRace::Tiger:
        case AvatarRace::Lion: tail = "cola_felina"; break;
        case AvatarRace::Crocodile: tail = "cola_sauria"; break;
        default: ears = "orejas_humana"; break;  // el maniqui viejo; el humano de MPFB ya las lleva en la cabeza
    }
    if (tail) add(tail, look.race == AvatarRace::Leporid || look.race == AvatarRace::Cervid ? Of(245, 240, 232) : coat, 0.35f, false, A::Hips);
    if (ears && !closed) head(ears, look.race == AvatarRace::Saurian ? Of(look.markRgb) : coat);

    // Rasgos con forma.
    switch (look.trait) {
        case AvatarTrait::SmallHorns: if (!closed) head("cuernos_pequenos", Of(225, 215, 195)); break;
        case AvatarTrait::Whiskers: if (!closed) head("rasgo_bigotes", Of(240, 240, 235)); break;
        case AvatarTrait::Piercings: if (!closed) head("rasgo_pendientes", Of(255, 210, 90), 0.8f); break;
        case AvatarTrait::Fangs: if (!closed) head("rasgo_colmillos", Of(250, 250, 245)); break;
        default: break;
    }

    // Casco, ojos, pelo y sombrero.
    if (closed) {
        head("casco_cerrado", suit);
        head("visor_cerrado", visor, 2.2f);
        head("aro_casco", trim);
        if (look.helmet == AvatarHelmet::Crest) head("cresta_casco", trim, 0.6f);
    } else {
        if (look.helmet == AvatarHelmet::Visor) head("visor", visor, 2.0f);
        else {
            // Los ojos de MakeHuman: el blanco y el iris con su textura (ojo.png); el iris lleva el color
            // elegido. Traen las formas de la cara: no siguen a la cabeza mezclada, que ya va en ellas.
            add("ojos", Of(255, 255, 255), 0.04f);
            add("iris", Of(PaletteColor(AvatarPaint::Eyes, look.eyeColor)), 0.10f);
            if (look.lashes != AvatarLashes::None) {
                // Del color del pelo, mucho mas oscuras: las rubias y las de colores tambien se notan.
                const Rgb h = PaletteColor(AvatarPaint::Hair, look.hairColor);
                add("pestanas_" + std::to_string(static_cast<int>(look.lashes)), Of(h[0] * 2 / 5, h[1] * 2 / 5, h[2] * 2 / 5), 0.0f);
            }
            if (look.brows != AvatarBrows::None) {
                // Del color del pelo, algo mas oscuras.
                const Rgb h = PaletteColor(AvatarPaint::Hair, look.hairColor);
                add("cejas_" + std::to_string(static_cast<int>(look.brows)), Of(h[0] * 3 / 4, h[1] * 3 / 4, h[2] * 3 / 4), 0.0f);
            }
        }
        static const char* kHair[] = {"pelo_rapado", "pelo_corto", "pelo_melena", "pelo_coleta", "pelo_cresta", "pelo_rastas", "pelo_mono", "pelo_largo", "pelo_trenzas", nullptr,
                                      "pelo_revuelto", "pelo_flequillo", "pelo_atras", "pelo_recto", "pelo_afro"};
        static_assert(std::size(kHair) == static_cast<std::size_t>(AvatarHair::Count));
        const bool hatCovers = look.hat == AvatarHat::Beanie || look.hat == AvatarHat::Hood;
        if (const char* h = kHair[static_cast<int>(look.hair)]; h && !hatCovers) head(h, hair);
        switch (look.hat) {
            case AvatarHat::Cap: head("sombrero_gorra", suit); break;
            case AvatarHat::Beret: head("sombrero_boina", trim); break;
            case AvatarHat::WideBrim: head("sombrero_ala", Of(120, 85, 55)); break;
            case AvatarHat::Beanie: head("sombrero_lana", suit); break;
            case AvatarHat::Bandana: head("sombrero_panuelo", Of(190, 40, 40)); break;
            case AvatarHat::Hood: head("sombrero_capucha", suit); break;
            default: break;
        }
    }

    // Armadura y espalda.
    switch (look.armor) {
        case AvatarArmor::LightVest: add("armadura_chaleco", Of(70, 78, 70), 0.35f, true); break;
        case AvatarArmor::Assault: add("armadura_asalto", Of(140, 146, 156), 0.35f, true); break;
        case AvatarArmor::Exo: add("armadura_exo", Of(230, 190, 60), 0.5f, true); break;
        case AvatarArmor::Void: add("armadura_vacio", Of(225, 228, 232), 0.35f, true); break;
        case AvatarArmor::Alien:
            add("armadura_alien", Of(60, 30, 80), 0.35f, true);
            add("armadura_alien_brillo", Of(120, 255, 230), 2.4f, true);
            break;
        default: break;
    }
    if (look.pack == AvatarPack::Backpack) add("mochila", Of(102, 107, 117), 0.35f, true);
    if (look.pack == AvatarPack::Tanks) add("tanques", trim, 0.35f, true);
    return out;
}

// El ojo vivo. Las medidas, en radios del globo, las del prototipo de Blender (ojo_prototipo/prototipo_ojo.py) y las mismas que
// usa mesh.hlsl (kEye*): si se cambian, alli tambien. irisScale agranda el iris y la cornea con el (mesh.hlsl lo lee en surfaceC.z).
MeshData BuildLivingEyes(const MeshData& old, const MeshData* restAxis, float irisScale) {
    const double scale = std::clamp(static_cast<double>(irisScale), 0.5, 1.7);
    const double kLimbus = 0.4362 * scale, kCorneaR = 0.5689 * scale;
    const double corneaZ0 = std::sqrt(1.0 - kLimbus * kLimbus) - std::sqrt(kCorneaR * kCorneaR - kLimbus * kLimbus);
    constexpr int kRings = 44, kSegments = 56;
    // El eje de reposo viaja en v2, junto al lado: |v2| = 1 + a + 128 b, con a y b los grados de giro (hacia la nariz) e
    // inclinacion (arriba) mas 64. mesh.hlsl lo deshace.
    const auto pack = [](const Vec3f& rest) {
        const float yawDeg = std::atan2(rest.x, rest.z) * 57.29578f, pitchDeg = std::asin(std::clamp(rest.y, -1.0f, 1.0f)) * 57.29578f;
        return 1.0f + std::clamp(std::round(yawDeg + 64.0f), 0.0f, 127.0f) + 128.0f * std::clamp(std::round(pitchDeg + 64.0f), 0.0f, 127.0f);
    };
    MeshData out;
    for (int side = 0; side < 2; ++side) {
        std::vector<std::uint32_t> mine;
        for (std::uint32_t i = 0; i < old.vertices.size(); ++i)
            if ((old.vertices[i].position.x < 0.0f) == (side == 0)) mine.push_back(i);
        if (mine.size() < 8) return {};
        // ¿Un globo o una ventana? Los ojos de las razas de Tripo (construir_cuerpos_tripo.py, ojos) no son globos: son casquetes
        // pegados a la cabeza esculpida, que no tiene cuencas. En un globo todos los puntos quedan lejos de su centro de masas; en
        // un casquete, no. La ventana se queda como esta y detras va un globo virtual, que mesh.hlsl traza a lo largo del rayo de
        // la vista (como el ojo girado): el casquete hace de abertura de los parpados.
        Vec3f centroid{0, 0, 0}, normalSum{0, 0, 0};
        for (const std::uint32_t i : mine) centroid += old.vertices[i].position, normalSum += old.vertices[i].normal;
        centroid = centroid * (1.0f / static_cast<float>(mine.size()));
        float nearest = std::numeric_limits<float>::max(), farthest = 0.0f;
        for (const std::uint32_t i : mine) {
            const float d = Length(old.vertices[i].position - centroid);
            nearest = std::min(nearest, d), farthest = std::max(farthest, d);
        }
        if (nearest < 0.6f * farthest) {
            // Algunos puntos del casquete caen lejos (en el conejo, los rayos del guion dan en la cara o las orejas): se mide con
            // los que quedan a menos de 2,5 veces la mediana y su anchura sale de la mediana (anillos iguales: la mitad de los
            // puntos queda dentro de 0,58 del borde).
            const auto median = [](std::vector<float> v) {
                std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(v.size() / 2), v.end());
                return v[v.size() / 2];
            };
            std::vector<float> dist;
            for (const std::uint32_t i : mine) dist.push_back(Length(old.vertices[i].position - centroid));
            const float cut = 2.5f * median(dist);
            Vec3f inCentroid{0, 0, 0};
            normalSum = Vec3f{0, 0, 0};
            int inliers = 0;
            for (const std::uint32_t i : mine)
                if (Length(old.vertices[i].position - centroid) < cut) inCentroid += old.vertices[i].position, normalSum += old.vertices[i].normal, ++inliers;
            if (inliers > 0) centroid = inCentroid * (1.0f / static_cast<float>(inliers));
            Vec3f facing = Dot(normalSum, normalSum) > 1e-12f ? Normalize(normalSum) : Vec3f{0.0f, 0.0f, 1.0f};
            if (facing.z < 0.0f) facing = -facing;  // mira hacia delante (+Z)
            std::vector<float> planar;
            for (const std::uint32_t i : mine) {
                Vec3f v = old.vertices[i].position - centroid;
                if (Length(v) >= cut) continue;
                v = v - facing * Dot(v, facing);
                planar.push_back(Length(v));
            }
            const float halfWidth = planar.empty() ? 0.01f : median(planar) / 0.58f;
            // El globo, algo mas ancho que la ventana y con su frente justo detras de ella.
            const float radius = 1.1f * halfWidth;
            const Vec3f centre = centroid - facing * (0.97f * radius);
            const float nose = centre.x < 0.0f ? 1.0f : -1.0f;
            const float packed = pack(Normalize(Vec3f{nose * facing.x, -facing.y, facing.z}));
            if (std::getenv("EPS_OJO_DEPURA")) std::fprintf(stderr, "ventana %d: centro %.4f %.4f %.4f radio %.4f mira %.3f %.3f %.3f\n", side, centre.x, centre.y, centre.z, radius, facing.x, facing.y, facing.z);  // DEPURA
            std::vector<std::int64_t> remap(old.vertices.size(), -1);
            for (const std::uint32_t i : mine) {
                MeshVertex v = old.vertices[i];
                const Vec3f l = (v.position - centre) * (1.0f / radius);
                v.u = nose * l.x, v.v = -l.y, v.u2 = l.z, v.v2 = nose * packed;
                remap[i] = static_cast<std::int64_t>(out.vertices.size());
                out.vertices.push_back(v);
            }
            for (std::size_t t = 0; t + 2 < old.indices.size(); t += 3) {
                const std::int64_t a = remap[old.indices[t]], b = remap[old.indices[t + 1]], c = remap[old.indices[t + 2]];
                if (a >= 0 && b >= 0 && c >= 0) out.indices.insert(out.indices.end(), {static_cast<std::uint32_t>(a), static_cast<std::uint32_t>(b), static_cast<std::uint32_t>(c)});
            }
            continue;
        }
        // La esfera que mejor se ajusta a ese lado (minimos cuadrados: x^2+y^2+z^2 + a x + b y + c z + d = 0).
        double A[4][5] = {};
        for (const std::uint32_t i : mine) {
            const Vec3f& p = old.vertices[i].position;
            const double row[4] = {p.x, p.y, p.z, 1.0}, rhs = -(double(p.x) * p.x + double(p.y) * p.y + double(p.z) * p.z);
            for (int r = 0; r < 4; ++r) {
                for (int c = 0; c < 4; ++c) A[r][c] += row[r] * row[c];
                A[r][4] += row[r] * rhs;
            }
        }
        for (int c = 0; c < 4; ++c) {
            int pivot = c;
            for (int r = c + 1; r < 4; ++r)
                if (std::abs(A[r][c]) > std::abs(A[pivot][c])) pivot = r;
            if (std::abs(A[pivot][c]) < 1e-18) return {};
            for (int k = 0; k < 5; ++k) std::swap(A[c][k], A[pivot][k]);
            for (int r = 0; r < 4; ++r) {
                if (r == c) continue;
                const double f = A[r][c] / A[c][c];
                for (int k = c; k < 5; ++k) A[r][k] -= f * A[c][k];
            }
        }
        const double a = A[0][4] / A[0][0], b = A[1][4] / A[1][1], c = A[2][4] / A[2][2], d = A[3][4] / A[3][3];
        const Vec3f centre{static_cast<float>(-a / 2), static_cast<float>(-b / 2), static_cast<float>(-c / 2)};
        const double r2 = (a * a + b * b + c * c) / 4 - d;
        if (r2 <= 0.0) return {};
        const float radius = static_cast<float>(std::sqrt(r2));
        // x local hacia la nariz (el centro de la cara, x = 0), y arriba (-Y de la malla), z delante (+Z).
        const float nose = centre.x < 0.0f ? 1.0f : -1.0f;
        const auto toMesh = [&](const Vec3f& l) { return Vec3f{nose * l.x, -l.y, l.z}; };
        // Hacia donde mira en reposo: hacia el centro de la retina vieja de ese lado (las razas con los ojos a los lados miran
        // algo hacia fuera); sin ella, de frente. El ojo se hace en su propio marco (cornea hacia +z) y se gira a ese eje.
        Vec3f rest{0.0f, 0.0f, 1.0f};
        if (restAxis) {
            Vec3f sum{0, 0, 0};
            int count = 0;
            for (const MeshVertex& v : restAxis->vertices)
                if ((v.position.x < 0.0f) == (side == 0)) sum += v.position, ++count;
            if (count > 0) {
                const Vec3f a = sum * (1.0f / static_cast<float>(count)) - centre;
                const Vec3f l{nose * a.x, -a.y, a.z};
                if (Length(l) > 1e-6f && l.z > 0.3f * Length(l)) rest = Normalize(l);
            }
        }
        const Vec3f ze = rest, xe = Normalize(Cross(Vec3f{0.0f, 1.0f, 0.0f}, ze)), ye = Cross(ze, xe);
        const auto toLocal = [&](double x, double y, double z) { return xe * static_cast<float>(x) + ye * static_cast<float>(y) + ze * static_cast<float>(z); };
        const float packed = pack(rest);
        // La rejilla: anillos desde el frente (mas juntos en la cornea) hasta la nuca del globo.
        const auto first = static_cast<std::uint32_t>(out.vertices.size());
        std::vector<Vec3f> local;
        for (int k = 0; k <= kRings; ++k) {
            const double theta = 3.14159265358979 * std::pow(static_cast<double>(k) / kRings, 1.6);
            const double rho = std::sin(theta), zs = std::cos(theta);
            double z = zs;
            if (zs > 0.0 && rho < kCorneaR) {
                // La cornea, sobre su esfera, y un empalme suave con el globo en el limbo.
                const double zc = corneaZ0 + std::sqrt(kCorneaR * kCorneaR - rho * rho), blend = 0.015;
                const double h = std::max(blend - std::abs(zs - zc), 0.0) / blend;
                z = std::max(zs, zc) + h * h * blend * 0.25;
            }
            for (int s = 0; s <= kSegments; ++s) {
                const double phi = 6.28318530717959 * s / kSegments;
                local.push_back(toLocal(rho * std::cos(phi), rho * std::sin(phi), z));
            }
        }
        const auto row = static_cast<std::uint32_t>(kSegments + 1);
        const auto tri = [&](std::uint32_t i0, std::uint32_t i1, std::uint32_t i2) {
            const Vec3f n = Cross(local[i1] - local[i0], local[i2] - local[i0]);
            if (Dot(n, n) < 1e-14f) return;  // el polo
            // toMesh refleja la y (arriba es -Y) y, con nose < 0, tambien la x: con una sola reflexion (nose > 0) el giro de la normal
            // hacia fuera se invierte en la malla, con dos se conserva.
            if ((Dot(n, local[i0] + local[i1] + local[i2]) < 0.0f) != (nose > 0.0f)) std::swap(i1, i2);
            out.indices.insert(out.indices.end(), {first + i0, first + i1, first + i2});
        };
        for (std::uint32_t k = 0; k < static_cast<std::uint32_t>(kRings); ++k)
            for (std::uint32_t s = 0; s < static_cast<std::uint32_t>(kSegments); ++s) {
                const std::uint32_t i = k * row + s;
                tri(i, i + row, i + row + 1);
                tri(i, i + row + 1, i + 1);
            }
        for (std::size_t i = 0; i < local.size(); ++i) {
            MeshVertex v;
            // La normal, de la esfera que toque (globo o cornea): lisa tambien en la costura y el polo.
            const Vec3f cornea = local[i] - ze * static_cast<float>(corneaZ0);
            const bool onCornea = Dot(local[i], ze) > 0.0f && Length(cornea) > kCorneaR - 1e-3 && Length(local[i]) > 1.0f + 1e-4f;
            const Vec3f n = Normalize(onCornea ? cornea : local[i]);
            v.position = centre + toMesh(local[i]) * radius;
            v.normal = toMesh(n);
            v.u = local[i].x, v.v = local[i].y, v.u2 = local[i].z, v.v2 = nose * packed;
            // Los huesos, del vertice mas cercano de la malla vieja (todos siguen a la cabeza).
            float best = std::numeric_limits<float>::max();
            for (const std::uint32_t j : mine) {
                const Vec3f e = old.vertices[j].position - v.position;
                if (const float d2 = Dot(e, e); d2 < best) best = d2, v.boneIndices = old.vertices[j].boneIndices, v.boneWeights = old.vertices[j].boneWeights;
            }
            out.vertices.push_back(v);
        }
    }
    return out;
}

LivingEyeLook LivingEyeFor(AvatarRace race) {
    // Cifras iniciales para probar (docs/diseno-ojos.md, §8): la pupila de cada animal, cuanto iris ensena (1 = el humano) y su
    // tapetum. Los grandes felinos y el lobo tienen la pupila redonda; el gato, el zorro y los reptiles, en ranura; el ciervo, en barra.
    switch (race) {
    case AvatarRace::Feline: return {1.0f, 1.55f, 1.0f, Color{0.80f, 0.72f, 0.48f, 1.0f}};
    case AvatarRace::Tiger:
    case AvatarRace::Lion: return {0.0f, 1.45f, 1.0f, Color{0.76f, 0.66f, 0.46f, 1.0f}};
    case AvatarRace::Lupine: return {0.0f, 1.45f, 1.0f, Color{0.72f, 0.62f, 0.46f, 1.0f}};
    case AvatarRace::Vulpine: return {1.0f, 1.45f, 1.0f, Color{0.74f, 0.62f, 0.46f, 1.0f}};
    case AvatarRace::Leporid: return {0.0f, 1.60f, 0.0f, Color{0.45f, 0.30f, 0.22f, 1.0f}};
    case AvatarRace::Saurian: return {1.0f, 1.65f, 0.0f, Color{0.58f, 0.52f, 0.32f, 1.0f}};
    case AvatarRace::Crocodile: return {1.0f, 1.65f, 3.0f, Color{0.58f, 0.52f, 0.32f, 1.0f}};
    case AvatarRace::Avian: return {0.0f, 1.55f, 0.0f, Color{0.62f, 0.56f, 0.46f, 1.0f}};
    case AvatarRace::Cervid: return {2.0f, 1.60f, 2.0f, Color{0.45f, 0.32f, 0.25f, 1.0f}};
    case AvatarRace::Ursine: return {0.0f, 1.45f, 1.0f, Color{0.56f, 0.45f, 0.35f, 1.0f}};
    case AvatarRace::Rodent: return {0.0f, 1.65f, 0.0f, Color{0.30f, 0.22f, 0.18f, 1.0f}};
    default: return {};
    }
}

}  // namespace game
