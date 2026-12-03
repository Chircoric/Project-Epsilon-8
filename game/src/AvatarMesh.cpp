// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#include "game/AvatarMesh.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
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
    return ParseAvatarRig(all.str(), out, error);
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
    for (const auto& [name, w] : weights) {
        if (w == 0.0f) continue;
        for (const auto& [shape, deltas] : part.shapes)
            if (shape == name)
                for (std::size_t i = 0; i < pos.size(); ++i) pos[i] = pos[i] + deltas[i] * w;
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
    mesh.indices = part.indices;
    return mesh;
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
                                 {"piernas", false}, {"muslos", false},  {"pantorrillas", false}, {"lumbar", false},  {"dorsal", false},  {"cuello_avance", false}};
    for (int i = 0; i < kAvatarSliders; ++i) {
        const float t = (look.body[static_cast<std::size_t>(i)] - 50) / 50.0f;
        if (t == 0.0f) continue;
        const std::string shape = std::string(kShapes[i].name) + (t > 0 ? "_mas" : "_menos");
        const float amount = std::abs(t);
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
std::uint64_t AvatarModelKey(const AvatarLook& look) { return LookKey(look) ^ (bareTest ? 0x9E3779B97F4A7C15ull : 0ull); }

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
        default: ears = "orejas_humana"; break;  // el maniqui viejo; el humano de MPFB ya las lleva en la cabeza
    }
    if (tail) add(tail, look.race == AvatarRace::Leporid || look.race == AvatarRace::Cervid ? Of(245, 240, 232) : coat, 0.35f, false, A::Hips);
    if (ears && !closed) head(ears, look.race == AvatarRace::Saurian ? Of(PaletteColor(AvatarPaint::Marks, look.markColor)) : coat);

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
            if (look.race == AvatarRace::Feline) {
                // Los ojos de la cabeza de Tripo3D (construir_ojos_raza.py): globo, iris y pupila de ranura. Sin esa
                // cabeza en el avatar.bin no se dibujan (el juego se salta lo que no encuentra).
                add("globo_felino", Of(238, 234, 222), 0.04f);
                add("retina_felino", Of(PaletteColor(AvatarPaint::Eyes, look.eyeColor)), 0.12f);
                add("pupila_felino", Of(8, 8, 10), 0.0f);
            }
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

}  // namespace game
