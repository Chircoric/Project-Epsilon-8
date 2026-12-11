// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#include "game/ApartmentView.h"

#include <algorithm>
#include <cmath>

#include "epsilon/Engine.h"

using namespace eps;

namespace game {

namespace {
constexpr float kM = 0.001f;                    // m > km
constexpr double kPi = 3.14159265358979323846;
// El ventanal: X de 0,8 a 9,2, alto de 0,1 a 4,0 m (Y de -0,1 a -4,0) y el cristal en Z -0,25 a -0,2.
constexpr double kWinX0 = 0.8, kWinX1 = 9.2, kWinTop = -4.0, kWinBottom = -0.1, kWinZ = -0.2;
constexpr double kRoomX = 10.0, kRoomDeep = 30.0, kRoomHigh = 5.5;
constexpr int kSlices = 72;                     // laminas de cada haz
constexpr int kMotes = 220;                     // motas de polvo en el haz

double Fract(double x) { return x - std::floor(x); }
double Hash(int i, int k) { return Fract(std::sin(i * 12.9898 + k * 78.233) * 43758.5453); }

MeshData Quad(const Vec3f& a, const Vec3f& b, const Vec3f& c, const Vec3f& d) {
    MeshData m;
    const Vec3f n = Normalize(Cross(b - a, d - a));
    m.vertices = {{a, n, 0, 0, 0, 0}, {b, n, 1, 0, 1, 0}, {c, n, 1, 1, 1, 1}, {d, n, 0, 1, 0, 1}};
    m.indices = {0, 1, 2, 0, 2, 3};
    return m;
}
}  // namespace

ApartmentView::~ApartmentView() {
    if (!release_) return;
    for (const Part& p : parts_) release_(p.mesh);
    if (slice_ != kNoMesh) release_(slice_);
    if (patch_ != kNoMesh) release_(patch_);
}

Camera ApartmentView::WindowCamera(const GameLayer& layer, double time, int width, int height) const {
    Camera view;
    // Unos 100 grados de ancho: lo que abarca un ventanal de 8,4 m visto desde dentro de la sala.
    view.SetViewport(width, height, static_cast<float>(width) * 0.5f / std::tan(0.87f), kNearPlaneKm);
    view.SetPosition(layer.ApartmentPoint({5.0, -2.05, -0.34}, time));
    // Mira hacia fuera (-Z del apartamento) con la cabeza hacia el eje (-Y): media vuelta alrededor de Y.
    view.SetOrientation(Quatf::Cast(layer.ApartmentRotation(time) * Quatd::FromAxisAngle({0, 1, 0}, kPi)));
    return view;
}

// El mismo eje que el modelo (apartamento_a.py): x = 7 + 0,45 sen(2 pi (z - 2) / 3,7).
double ApartmentView::RiverCentre(double z, double* normalX, double* normalZ) {
    const double k = 2.0 * kPi / 3.7;
    const double dx = 0.45 * k * std::cos(k * (z - kRiverZ0));
    const double len = std::sqrt(1.0 + dx * dx);
    if (normalX) *normalX = 1.0 / len;
    if (normalZ) *normalZ = -dx / len;
    return 7.0 + 0.45 * std::sin(k * (z - kRiverZ0));
}

// Cada koi recorre el cauce de punta a punta y vuelve por el otro lado (una elipse sobre el eje: va despacio y
// gira en los extremos), a su ritmo y profundidad, con un leve balanceo de nado.
void ApartmentView::FishPose(int index, double time, Vec3d& position, Vec3d& heading) {
    const auto rnd = [index](int salt) {
        std::uint32_t h = static_cast<std::uint32_t>(index) * 2654435761u + static_cast<std::uint32_t>(salt) * 40503u;
        h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
        return (h & 0xFFFFFF) / 16777216.0;
    };
    const double period = 38.0 + 34.0 * rnd(1), phase = rnd(2), across = 0.06 + 0.11 * rnd(3);
    const double depth = 0.16 + 0.14 * rnd(4), sense = rnd(5) < 0.5 ? 1.0 : -1.0;
    const double mid = (kRiverZ0 + kRiverZ1) * 0.5, half = (kRiverZ1 - kRiverZ0) * 0.5 - 0.4;
    const auto at = [&](double t) {
        const double u = 2.0 * kPi * (sense * t / period + phase);
        const double z = mid + half * std::sin(u), off = across * std::cos(u);
        double nx = 1, nz = 0;
        const double x = RiverCentre(z, &nx, &nz);
        return Vec3d{x + nx * off, depth + 0.015 * std::sin(t * 1.3 + 6.0 * phase), z + nz * off};
    };
    position = at(time);
    Vec3d d = at(time + 0.05) - position;
    d.y = 0;
    const double len = Length(d);
    heading = len > 1e-9 ? d * (1.0 / len) : Vec3d{0, 0, 1};
    const double wiggle = 0.16 * std::sin(time * 9.0 + 20.0 * phase);  // coletazo
    const double c = std::cos(wiggle), s = std::sin(wiggle);
    heading = {heading.x * c + heading.z * s, 0, heading.z * c - heading.x * s};
}

void ApartmentView::UploadParts(const ApartmentAsset& asset) {
    for (const Part& p : parts_)
        if (release_) release_(p.mesh);
    parts_.clear();
    uploaded_ = &asset;
    int fishCount = 0;
    for (const ImportedPart& ip : asset.parts) {
        if (ip.mesh.vertices.empty() || ip.mesh.indices.empty()) continue;
        if (ip.material.find("blindaje") != std::string::npos) continue;  // las puertas de acero son de la nave
        // la puerta de la entreplanta y la hoja de la del vestibulo, abiertas: el apartamento da al vestibulo del anillo
        if (ip.name == "puerta_entrada" || ip.name.rfind("gal_apto_1_hoja", 0) == 0) continue;
        Part p;
        if (ip.name == "ventanal") {
            // Visto desde dentro, X crece hacia la izquierda: la imagen de la camara va con u al reves.
            MeshData flipped = ip.mesh;
            for (MeshVertex& v : flipped.vertices) v.u = 1.0f - v.u;
            p.mesh = upload_(flipped);
        } else {
            p.mesh = upload_(ip.mesh);
        }
        p.color = ip.color;
        p.emissive = std::min(ip.emissive, 2.0f);
        p.window = ip.name == "ventanal";
        p.glass = ip.material == "apto_baranda" || ip.material == "apto_vidrio_filtro" || ip.material == "apto_vidrio_rio";
        p.water = ip.material == "apto_agua";
        p.lamp = ip.material == "apto_luz" && ip.emissive > 0.05f;
        // el vestibulo del anillo (galeria_anillo.gltf): la cornisa de luz y una franja del techo del pasillo
        if (ip.name.rfind("gal_", 0) == 0 && ip.emissive > 0.05f && ip.name.find("marco") == std::string::npos &&
            (ip.name.find("cornisa_luz") != std::string::npos || ip.name.find("luz_techo_0.") != std::string::npos)) {
            p.lamp = p.hall = true;
            p.color = {1.0f, 0.85f, 0.65f, 1.0f};  // la luz calida de Blender (su color base es el de la pieza apagada)
        }
        if (ip.name.rfind("rio_pez", 0) == 0) p.fish = fishCount++;
        Vec3f low = ip.mesh.vertices[0].position, high = low;
        for (const MeshVertex& v : ip.mesh.vertices) {
            low = {std::min(low.x, v.position.x), std::min(low.y, v.position.y), std::min(low.z, v.position.z)};
            high = {std::max(high.x, v.position.x), std::max(high.y, v.position.y), std::max(high.z, v.position.z)};
        }
        p.centre = (low + high) * 0.5f;
        if (!ip.texturePath.empty())
            if (const auto found = asset.textures.find(ip.texturePath); found != asset.textures.end()) p.texture = found->second;
        parts_.push_back(p);
    }
    const float hx = static_cast<float>((kWinX1 - kWinX0) * 0.5), hy = static_cast<float>((kWinBottom - kWinTop) * 0.5);
    slice_ = upload_(Quad({-hx, -hy, 0}, {hx, -hy, 0}, {hx, hy, 0}, {-hx, hy, 0}));
}

// La mancha del ventanal donde acaba el haz: cada esquina del cristal llevada a lo largo del haz hasta el suelo
// (o hasta el techo si la luz sube), recortada a la sala.
void ApartmentView::UpdatePatch(const Vec3d& beam) {
    if (patch_ != kNoMesh && Dot(beam, patchBeam_) > 0.99998) return;  // menos de medio grado: vale la de antes
    if (patch_ != kNoMesh && release_) release_(patch_);
    patchBeam_ = beam;
    const double plane = beam.y > 0.0 ? -0.012 : -kRoomHigh + 0.012;
    const auto land = [&](double x, double y) {
        const double t = (plane - y) / beam.y;
        Vec3d p{x + beam.x * t, plane, kWinZ + beam.z * t};
        p.x = std::clamp(p.x, 0.02, kRoomX - 0.02);
        p.z = std::clamp(p.z, 0.05, kRoomDeep - 0.05);
        return p;
    };
    const Vec3d a = land(kWinX0, kWinTop), b = land(kWinX1, kWinTop), c = land(kWinX1, kWinBottom), d = land(kWinX0, kWinBottom);
    patchCentre_ = (a + b + c + d) * 0.25;
    patch_ = upload_(Quad(Vec3f(a), Vec3f(b), Vec3f(c), Vec3f(d)));
}

void ApartmentView::Build(const GameLayer& layer, const ApartmentAsset& asset, double time, TextureId feed, bool shutters, Camera& camera, FramePacket& out) {
    if (!upload_) return;
    if (uploaded_ != &asset) UploadParts(asset);

    const Quatd look = Quatd::FromAxisAngle({0, 1, 0}, yawDegrees * kPi / 180.0) * Quatd::FromAxisAngle({1, 0, 0}, pitchDegrees * kPi / 180.0);
    camera.SetOrientation(Quatf::Cast(look));
    camera.SetPosition(layer.ApartmentPoint(eye, time));
    const Mat4f view = camera.ViewRotation();  // de los ejes del apartamento a la vista
    out.width = camera.Width();
    out.height = camera.Height();
    out.focalPx = camera.FocalPx();
    out.nearZ = camera.NearZ();
    out.viewRotation = view;
    out.projection = camera.Projection();
    out.time = time;
    out.clearColor = {0, 0, 0, 1};
    out.screenTint = {0, 0, 0, 0};
    out.fogDistance = 0;
    out.fogScale = 0;
    out.sky = nullptr;
    out.skyTexture = kNoTexture;
    out.meshes.clear();
    out.meshBatches.clear();
    out.pointLights.clear();
    out.sprites.clear();
    out.batches.clear();
    out.spheres.clear();
    out.lines.clear();
    out.craters.clear();
    out.bones.clear();
    out.nebulae.clear();
    out.blackHoles.clear();
    out.starLights.clear();
    out.atmospheres.clear();
    out.lightBlockers.clear();
    out.hasMiniature = false;

    // --- La estrella, vista desde la sala: entra si cae del lado del ventanal (-Z) y las puertas estan abiertas.
    const Quatd toWorld = layer.ApartmentRotation(time);
    const SceneLight sun = layer.WorldLight(layer.ApartmentPoint({5.0, -2.0, 0.0}, time));
    const Vec3d toStar = Normalize(toWorld.Conjugate().ToMatrix().TransformDirection(Vec3d(sun.direction)));
    const float power = std::max(std::max(sun.color.r, sun.color.g), sun.color.b);
    const double facing = -toStar.z;  // coseno entre la estrella y la normal del ventanal (hacia fuera)
    sunInside_ = !shutters && facing > 0.03 && power > 0.02f && std::abs(toStar.y) > 0.02;
    beam_ = -toStar;
    // Cuanto entra: el ventanal visto de lado deja pasar menos (coseno), y se apaga suave al rozar.
    const float strength = sunInside_ ? power * static_cast<float>(std::min(facing * 4.0, 1.0)) : 0.0f;
    const Color tint = power > 0.0f ? Color{sun.color.r / power, sun.color.g / power, sun.color.b / power, 1.0f} : Color{1, 1, 1, 1};
    const Vec3f sunView = Normalize(view.TransformDirection(Vec3f(toStar)));
    const Vec3f windowView = Normalize(view.TransformDirection(Vec3f{0, -0.3f, -1}));
    const Vec3f origin = view.TransformDirection(Vec3f(-eye) * kM);  // el origen del apartamento, en vista

    // --- Las piezas: luz calida de las lamparas, la del cielo por el ventanal y la del sol (sin sombras: floja; lo
    // que se nota es el haz y su mancha).
    std::uint32_t id = 1;
    for (const Part& p : parts_) {
        MeshInstance mi;
        mi.viewPosition = origin;
        mi.scale = kM;
        mi.rotation = Quatf::Cast(look.Conjugate());
        mi.mesh = p.mesh;
        mi.texture = p.texture;
        mi.color = p.color;
        mi.emissive = p.emissive;
        mi.lightDirection = sunView;
        mi.lightColor = {tint.r * strength * 0.22f, tint.g * strength * 0.22f, tint.b * strength * 0.22f, 1.0f};
        mi.light2Direction = windowView;
        mi.light2Color = {0.10f, 0.11f, 0.14f, 1.0f};
        mi.ambient = 0.42f;
        mi.ambientColor = {1.0f, 0.86f, 0.70f, 1.0f};
        mi.id = id++;
        if (p.fish >= 0) {
            // El pez va de su sitio de reposo (mirando a +Z) a donde nada ahora, girado hacia su rumbo.
            Vec3d at, heading;
            FishPose(p.fish, time, at, heading);
            const Quatd turn = Quatd::FromAxisAngle({0, 1, 0}, std::atan2(heading.x, heading.z));
            const Vec3d moved = at - turn.ToMatrix().TransformDirection(Vec3d(p.centre));
            mi.viewPosition = view.TransformDirection(Vec3f(moved - eye) * kM);
            mi.rotation = Quatf::Cast(look.Conjugate() * turn);
        }
        if (p.window) {
            // La pantalla del ventanal: la camara de fuera, sin luz propia de la sala encima.
            mi.texture = feed;
            mi.color = {1, 1, 1, 1};
            mi.emissive = 1.0f;
            mi.ambient = 0.0f;
            mi.lightColor = {0, 0, 0, 1};
            mi.light2Color = {0, 0, 0, 0};
        } else if (p.water) {
            // El agua de la urna: un velo azul que suma su luz, para que se vean los cantos y los peces de dentro.
            mi.glow = true;
            mi.doubleSided = true;
            mi.texture = kNoTexture;
            mi.color = {0.02f, 0.06f, 0.08f, 1.0f};   // tenue: que se vea la silleria del fondo
            mi.emissive = 1.0f;
            mi.ambient = 0.0f;
        } else if (p.glass) {
            // Cristal: suma un reflejo tenue y deja ver lo de detras.
            mi.glow = true;
            mi.doubleSided = true;
            mi.color = {0.035f, 0.045f, 0.05f, 1.0f};
            mi.emissive = 1.0f;
            mi.ambient = 0.0f;
        }
        out.meshes.push_back(mi);
    }

    // --- El haz: laminas con la forma del ventanal, cada vez mas adentro a lo largo de la luz, que suman su luz
    // y se apagan al alejarse del cristal; detras del suelo y las paredes no se ven (prueba de profundidad).
    if (sunInside_ && slice_ != kNoMesh) {
        UpdatePatch(beam_);
        const double reach = std::min({(kWinBottom - kWinTop + 0.4) / std::max(std::abs(beam_.y), 0.05), (kRoomDeep - 0.5) / std::max(beam_.z, 0.05), 40.0});
        const Vec3d centre{(kWinX0 + kWinX1) * 0.5, (kWinTop + kWinBottom) * 0.5, kWinZ - 0.02};
        // Mirando a lo largo del haz las laminas se apilan todas y la imagen se quema: cada una pesa menos cuanto mas
        // de frente se ve (de lado, el haz es una cortina fina y hace falta mas luz por lamina para notarlo).
        const Vec3d gaze = look.ToMatrix().TransformDirection(Vec3d{0, 0, 1});
        const double along = std::abs(Dot(gaze, Vec3d{0, 0, 1}));  // las laminas miran a Z
        const float stack = static_cast<float>(0.05 * (1.0 - along) + 0.01 * along);
        for (int i = 0; i < kSlices; ++i) {
            const double f = (i + 0.5) / kSlices;
            const Vec3d at = centre + beam_ * (f * reach);
            const float fade = static_cast<float>((1.0 - f) * (1.0 - f) * 0.7 + 0.3 * (1.0 - f)) * strength * stack;
            MeshInstance mi;
            mi.viewPosition = view.TransformDirection(Vec3f(at - eye) * kM);
            mi.scale = kM;
            mi.rotation = Quatf::Cast(look.Conjugate());
            mi.mesh = slice_;
            mi.texture = kNoTexture;
            mi.color = {tint.r * fade, tint.g * fade * 0.93f, tint.b * fade * 0.8f, 1.0f};
            mi.emissive = 1.0f;
            mi.ambient = 0.0f;
            mi.lightColor = {0, 0, 0, 1};
            mi.glow = true;
            mi.doubleSided = true;
            mi.id = id++;
            out.meshes.push_back(mi);
        }
        // La mancha del ventanal en el suelo: la luz directa, algo mas fuerte cuanto mas de frente cae.
        const float spot = strength * static_cast<float>(0.55 + 0.6 * std::abs(beam_.y));
        MeshInstance mi;
        mi.viewPosition = origin;
        mi.scale = kM;
        mi.rotation = Quatf::Cast(look.Conjugate());
        mi.mesh = patch_;
        mi.texture = kNoTexture;
        mi.color = {tint.r * spot, tint.g * spot * 0.95f, tint.b * spot * 0.85f, 1.0f};
        mi.emissive = 1.0f;
        mi.ambient = 0.0f;
        mi.lightColor = {0, 0, 0, 1};
        mi.glow = true;
        mi.doubleSided = true;
        mi.id = id++;
        out.meshes.push_back(mi);

        // Motas de polvo que flotan en el haz y se encienden al cruzarlo.
        for (int k = 0; k < kMotes; ++k) {
            const double u = Hash(k, 1), v = Hash(k, 2);
            const double t = Fract(Hash(k, 3) + time * (0.004 + 0.006 * Hash(k, 4))) * reach;
            Vec3d at{kWinX0 + (kWinX1 - kWinX0) * u, kWinTop + (kWinBottom - kWinTop) * v, kWinZ};
            at = at + beam_ * t + Vec3d{std::sin(time * 0.3 + k) * 0.05, std::sin(time * 0.2 + k * 1.7) * 0.04, 0.0};
            if (at.x < 0.1 || at.x > kRoomX - 0.1 || at.y > -0.05 || at.y < -kRoomHigh + 0.05 || at.z > kRoomDeep) continue;
            const Vec3f v3 = view.TransformDirection(Vec3f(at - eye) * kM);
            if (v3.z < 0.0002f) continue;
            const float twinkle = static_cast<float>(0.6 + 0.4 * std::sin(time * (1.0 + Hash(k, 5) * 2.0) + k));
            const float bright = strength * twinkle * static_cast<float>(1.0 - t / reach) * 1.2f;
            SpriteInstance s;
            s.viewPosition = v3;
            s.pixelRadius = std::max(0.004f * kM / v3.z * camera.FocalPx(), 1.2f);
            s.tint = {tint.r * bright, tint.g * bright * 0.95f, tint.b * bright * 0.85f, 1.0f};
            s.texture = glow_;
            s.blend = BlendMode::Additive;
            s.id = static_cast<std::uint32_t>(k);
            out.sprites.push_back(s);
        }
        // La mancha devuelve su luz a la sala: una luz calida cerca del suelo.
        PointLight bounce;
        bounce.viewPosition = view.TransformDirection(Vec3f(patchCentre_ + Vec3d{0, beam_.y > 0.0 ? -0.4 : 0.4, 0} - eye) * kM);
        bounce.range = 12.0f * kM;
        bounce.color = {tint.r * strength * 0.9f, tint.g * strength * 0.8f, tint.b * strength * 0.65f, 1.0f};
        out.pointLights.push_back(bounce);
    }

    // --- Las lamparas del techo y de las mesas: las mas cercanas al ojo.
    std::vector<std::pair<double, const Part*>> lamps;
    for (const Part& p : parts_)
        if (p.lamp) lamps.emplace_back(Length(Vec3d(p.centre) - eye), &p);
    std::sort(lamps.begin(), lamps.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [distance, p] : lamps) {
        if (static_cast<int>(out.pointLights.size()) >= kMaxPointLights) break;
        PointLight l;
        l.viewPosition = view.TransformDirection((p->centre + Vec3f{0, 0.15f, 0} - Vec3f(eye)) * kM);
        l.range = 10.0f * kM;
        l.color = {p->color.r * 2.6f, p->color.g * 2.4f, p->color.b * 2.0f, 1.0f};
        if (p->hall) {
            // el vestibulo del anillo mide 14 x 9 m: su cornisa alumbra desde cuatro puntos, bajo el techo
            for (const Vec3f d : {Vec3f{-3.0f, 0.4f, -4.0f}, Vec3f{3.0f, 0.4f, -4.0f}, Vec3f{-3.0f, 0.4f, 4.0f}, Vec3f{3.0f, 0.4f, 4.0f}}) {
                PointLight h = l;
                h.viewPosition = view.TransformDirection((p->centre + d - Vec3f(eye)) * kM);
                h.range = 8.0f * kM;
                h.color = {2.4f, 2.0f, 1.5f, 1.0f};
                out.pointLights.push_back(h);
            }
            continue;
        }
        out.pointLights.push_back(l);
    }

    // Por malla y textura, lo que suma luz al final (como Engine::Build).
    std::sort(out.meshes.begin(), out.meshes.end(), [](const MeshInstance& a, const MeshInstance& b) {
        return a.glow != b.glow ? b.glow : a.mesh != b.mesh ? a.mesh < b.mesh : a.texture != b.texture ? a.texture < b.texture : a.id < b.id;
    });
    for (std::uint32_t i = 0; i < out.meshes.size(); ++i) {
        const MeshInstance& mi = out.meshes[i];
        MeshBatch* last = out.meshBatches.empty() ? nullptr : &out.meshBatches.back();
        if (last && last->mesh == mi.mesh && last->texture == mi.texture && last->glow == mi.glow && last->doubleSided == mi.doubleSided) ++last->count;
        else out.meshBatches.push_back({i, 1, mi.mesh, mi.texture, mi.bake, false, mi.doubleSided, mi.glow, mi.soft, FurWritesDepth(mi)});
    }
    if (!out.sprites.empty()) out.batches.push_back({0, static_cast<std::uint32_t>(out.sprites.size()), glow_, BlendMode::Additive});
}

}  // namespace game
