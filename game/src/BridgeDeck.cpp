// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// BridgeDeck.cpp - El puente grande de la nave y su esclusa triple. Ver BridgeDeck.h.
#include "game/BridgeDeck.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "game/OnFoot.h"
#include "game/PuenteChoques.h"

namespace game {

namespace {

using eps::Color;

struct V3 {
    double x = 0, y = 0, z = 0;
};
V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 operator*(V3 a, double k) { return {a.x * k, a.y * k, a.z * k}; }
double Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double Length(V3 a) { return std::sqrt(Dot(a, a)); }
V3 Unit(V3 a) {
    const double l = Length(a);
    return l > 1e-12 ? a * (1.0 / l) : V3{0, 1, 0};
}

constexpr double kHalf = kBridgeHalfWidth, kTop = kBridgeHeight, kRear = kBridgeRear;
constexpr double kWallThick = 0.4, kFloorThick = 0.4;
constexpr double kParapet = 0.9;      // m: alto del antepecho bajo el cristal
constexpr double kDoorHeight = 3.4;   // m: alto de las puertas de la esclusa y de la de la salida del puente
constexpr double kLockHalf = 1.7;     // m: la mitad del ancho del pasillo de la esclusa
constexpr double kBackDoor = 2.0;     // m: la mitad del ancho de la salida a popa (el pasillo)
constexpr double kBackDoorHeight = 3.2;
constexpr double kLockDoorStart = kLockZ - 1.5, kLockDoorEnd = kLockZ + 1.5;  // hueco en la pared de estribor
constexpr double kLockFarX = 38.6;  // m: donde acaba el pasillo de la esclusa: tras la compuerta exterior

// La malla en los ejes del motor (arriba es -Y). Cada triangulo se orienta para que su normal geometrica
// coincida con la que se le pide, sean cuales sean los puntos y su orden.
struct Mesher {
    eps::MeshData m;

    void Tri(V3 a, V3 b, V3 c, V3 n) {
        const auto engine = [](V3 p) { return eps::Vec3f{static_cast<float>(p.x), static_cast<float>(-p.y), static_cast<float>(p.z)}; };
        eps::Vec3f ea = engine(a), eb = engine(b), ec = engine(c);
        const eps::Vec3f en{static_cast<float>(n.x), static_cast<float>(-n.y), static_cast<float>(n.z)};
        if (Dot(eps::Cross(eb - ea, ec - ea), en) < 0.0f) std::swap(eb, ec);
        const auto first = static_cast<std::uint32_t>(m.vertices.size());
        for (const eps::Vec3f& p : {ea, eb, ec}) {
            eps::MeshVertex v;
            v.position = p;
            v.normal = en;
            m.vertices.push_back(v);
        }
        m.indices.insert(m.indices.end(), {first, first + 1, first + 2});
    }
    void Quad(V3 a, V3 b, V3 c, V3 d, V3 n) {
        Tri(a, b, c, n);
        Tri(a, c, d, n);
    }

    // Una caja con ejes cualesquiera: centro, tres ejes unitarios y media medida en cada uno.
    void Oriented(V3 c, const std::array<V3, 3>& ax, const std::array<double, 3>& half) {
        for (int i = 0; i < 3; ++i)
            for (const double s : {-1.0, 1.0}) {
                const int j = (i + 1) % 3, k = (i + 2) % 3;
                const V3 base = c + ax[static_cast<std::size_t>(i)] * (half[static_cast<std::size_t>(i)] * s);
                const auto corner = [&](double sj, double sk) {
                    return base + ax[static_cast<std::size_t>(j)] * (half[static_cast<std::size_t>(j)] * sj) + ax[static_cast<std::size_t>(k)] * (half[static_cast<std::size_t>(k)] * sk);
                };
                Quad(corner(-1, -1), corner(1, -1), corner(1, 1), corner(-1, 1), ax[static_cast<std::size_t>(i)] * s);
            }
    }
    void Box(V3 lo, V3 hi) {
        Oriented((lo + hi) * 0.5, {V3{1, 0, 0}, V3{0, 1, 0}, V3{0, 0, 1}}, {(hi.x - lo.x) * 0.5, (hi.y - lo.y) * 0.5, (hi.z - lo.z) * 0.5});
    }
    // Una viga de p0 a p1 con seccion w (horizontal, perpendicular) por h (alto).
    void Beam(V3 p0, V3 p1, double w, double h, double along = 0.0) {
        V3 f = Unit(p1 - p0), up{0, 1, 0};
        V3 r = Cross(up, f);
        if (Length(r) < 1e-6) {
            up = {0, 0, 1};
            r = Cross(up, f);
        }
        r = Unit(r);
        const V3 u = Cross(f, r);
        Oriented((p0 + p1) * 0.5, {f, r, u}, {Length(p1 - p0) * 0.5 + along, w * 0.5, h * 0.5});
    }
    // Un prisma convexo: el poligono (p, q) en los dos ejes que no son axis (0 = X, 1 = Y), extruido de lo a hi.
    void Prism(int axis, const std::vector<std::array<double, 2>>& poly, double lo, double hi) {
        const auto at = [&](const std::array<double, 2>& pq, double t) { return axis == 0 ? V3{t, pq[0], pq[1]} : V3{pq[0], t, pq[1]}; };
        const V3 along = axis == 0 ? V3{1, 0, 0} : V3{0, 1, 0};
        for (std::size_t i = 1; i + 1 < poly.size(); ++i) {
            Tri(at(poly[0], lo), at(poly[i], lo), at(poly[i + 1], lo), along * -1.0);
            Tri(at(poly[0], hi), at(poly[i], hi), at(poly[i + 1], hi), along);
        }
        std::array<double, 2> centre{0, 0};
        for (const auto& p : poly) centre = {centre[0] + p[0] / static_cast<double>(poly.size()), centre[1] + p[1] / static_cast<double>(poly.size())};
        for (std::size_t i = 0; i < poly.size(); ++i) {
            const auto& a = poly[i];
            const auto& b = poly[(i + 1) % poly.size()];
            V3 n = axis == 0 ? V3{0, b[1] - a[1], -(b[0] - a[0])} : V3{b[1] - a[1], 0, -(b[0] - a[0])};  // perpendicular a la arista
            const V3 mid = at({(a[0] + b[0]) * 0.5, (a[1] + b[1]) * 0.5}, lo), inside = at(centre, lo);
            if (Dot(n, mid - inside) < 0.0) n = n * -1.0;
            Quad(at(a, lo), at(b, lo), at(b, hi), at(a, hi), Unit(n));
        }
    }
};

BridgePiece Piece(const std::string& name, Mesher& mesh, const Color& color, Surface surface, float emissive = 0.0f) {
    return {name, std::move(mesh.m), color, emissive, surface};
}

// La curva del cristal a una altura, de babor a estribor.
std::vector<V3> Curve(double up, int segments = 48) {
    std::vector<V3> pts;
    for (int i = 0; i <= segments; ++i) {
        const double x = -kHalf + 2.0 * kHalf * i / segments;
        pts.push_back({x, up, BridgeGlassZ(x, up)});
    }
    return pts;
}

}  // namespace

double BridgeGlassZ(double x, double up) {
    // Medido sobre puente_ventanal (docs/interior_ventanal.md): una media elipse con centro en z = -443, que
    // al subir se encoge y se mete hacia popa: la punta pasa de -538,55 (suelo) a -524,77 (techo).
    const double t = std::clamp(up / kBridgeHeight, 0.0, 1.0);
    const double a = 53.0 - 4.5 * t, b = 95.55 - 13.78 * t;
    const double k = 1.0 - (x / a) * (x / a);
    return -443.0 - b * std::sqrt(std::max(k, 0.0));
}

std::vector<BridgePiece> MakeBridgeShell() {
    std::vector<BridgePiece> out;
    const Color paint{0.58f, 0.62f, 0.68f, 1.0f}, deckColor{0.40f, 0.43f, 0.48f, 1.0f}, metal{0.66f, 0.68f, 0.72f, 1.0f};
    const Color dark{0.30f, 0.33f, 0.38f, 1.0f}, hazard{1.0f, 0.72f, 0.20f, 1.0f}, ice{0.45f, 0.75f, 1.0f, 1.0f};
    const Color white{0.95f, 0.97f, 1.0f, 1.0f}, green{0.35f, 1.0f, 0.55f, 1.0f}, red{1.0f, 0.25f, 0.20f, 1.0f};
    // --- Suelo: todo el puente a nivel 0, de la curva del cristal a la pared de popa.
    {
        Mesher floor;
        std::vector<std::array<double, 2>> area;
        for (const V3& p : Curve(0.0)) area.push_back({p.x, p.z});
        area.push_back({kHalf, kRear});
        area.push_back({-kHalf, kRear});
        floor.Prism(1, area, -kFloorThick, 0.0);
        out.push_back(Piece("puente_suelo", floor, deckColor, Surface::Deck));
    }

    // --- Antepecho bajo el cristal, siguiendo la curva, con su tira de luz azul y ambar.
    {
        Mesher rail;
        const std::vector<V3> c = Curve(0.0);
        for (std::size_t i = 0; i + 1 < c.size(); ++i) {
            V3 f = Unit(c[i + 1] - c[i]);
            const V3 r = Unit(Cross({0, 1, 0}, f));  // hacia fuera (proa)
            const V3 shift = r * -0.5 + V3{0, kParapet * 0.5, 0};
            rail.Beam(c[i] + shift, c[i + 1] + shift, 1.0, kParapet, 0.02);
        }
        out.push_back(Piece("puente_antepecho", rail, dark, Surface::Paint));
        for (int k = 0; k < 2; ++k) {
            Mesher strip;
            for (std::size_t i = 0; i + 1 < c.size(); ++i) {
                if (static_cast<int>(i / 4) % 2 != k) continue;
                const V3 f = Unit(c[i + 1] - c[i]);
                const V3 r = Unit(Cross({0, 1, 0}, f));
                const V3 shift = r * -0.12 + V3{0, kParapet + 0.01, 0};
                strip.Beam(c[i] + shift, c[i + 1] + shift, 0.14, 0.04, 0.0);
            }
            out.push_back(Piece(k == 0 ? "puente_luz_azul" : "puente_luz_ambar", strip, k == 0 ? ice : hazard, Surface::Plain, 3.0f));
        }
    }

    // --- Marco del ventanal: montantes, travesanos y dintel. Entre ellos no hay nada: se ve el espacio.
    {
        Mesher frame;
        for (const double x : {-17.4, -6.4, 6.4, 17.4}) frame.Beam({x, 0.0, BridgeGlassZ(x, 0.0)}, {x, kTop, BridgeGlassZ(x, kTop)}, 0.5, 0.5, 0.15);
        for (const double up : {3.4, 7.4}) {
            const std::vector<V3> c = Curve(up);
            for (std::size_t i = 0; i + 1 < c.size(); ++i) frame.Beam(c[i], c[i + 1], 0.35, 0.40, 0.02);
        }
        const std::vector<V3> top = Curve(kTop);
        for (std::size_t i = 0; i + 1 < top.size(); ++i) frame.Beam(top[i], top[i + 1], 1.4, 1.1, 0.02);
        out.push_back(Piece("puente_marco", frame, metal, Surface::Metal));
    }

    // --- Techo, paredes de costado y de popa.
    {
        Mesher wall;
        std::vector<std::array<double, 2>> roof;
        for (const V3& p : Curve(kTop)) roof.push_back({p.x, p.z});
        roof.push_back({kHalf, kRear});
        roof.push_back({-kHalf, kRear});
        wall.Prism(1, roof, kTop, kTop + kWallThick);
        const double zf = BridgeGlassZ(kHalf, 0.0), zt = BridgeGlassZ(kHalf, kTop);
        wall.Prism(0, {{-kFloorThick, zf}, {kTop + kWallThick, zt}, {kTop + kWallThick, kRear}, {-kFloorThick, kRear}}, -kHalf - kWallThick, -kHalf);
        wall.Prism(0, {{-kFloorThick, zf}, {kTop + kWallThick, zt}, {kTop + kWallThick, kLockDoorStart}, {-kFloorThick, kLockDoorStart}}, kHalf, kHalf + kWallThick);
        wall.Box({kHalf, -kFloorThick, kLockDoorEnd}, {kHalf + kWallThick, kTop + kWallThick, kRear});
        wall.Box({kHalf, kDoorHeight, kLockDoorStart}, {kHalf + kWallThick, kTop + kWallThick, kLockDoorEnd});
        wall.Box({-kHalf - kWallThick, -kFloorThick, kRear}, {-kBackDoor, kTop + kWallThick, kRear + kWallThick});
        wall.Box({kBackDoor, -kFloorThick, kRear}, {kHalf + kWallThick, kTop + kWallThick, kRear + kWallThick});
        wall.Box({-kBackDoor, kBackDoorHeight, kRear}, {kBackDoor, kTop + kWallThick, kRear + kWallThick});
        out.push_back(Piece("puente_pared", wall, paint, Surface::Paint));
    }

    // --- Luces del techo: tiras a lo largo, con su luz de verdad.
    for (int i = -2; i <= 2; ++i) {
        Mesher lamp;
        lamp.Box({i * 7.0 - 0.3, kTop - 0.15, -520.0}, {i * 7.0 + 0.3, kTop, -502.0});
        out.push_back(Piece("lampara_techo_" + std::to_string(i + 2), lamp, white, Surface::Plain, 5.0f));
    }

    // --- Los muebles, sin el glTF: las mismas cajas que chocan (gradas, isla, escalera, puestos...).
    {
        Mesher furniture;
        for (const BridgeSolidBox& b : BridgeFurnitureSolids()) furniture.Box({b.x0, b.y0, b.z0}, {b.x1, b.y1, b.z1});
        out.push_back(Piece("puente_muebles", furniture, deckColor, Surface::Deck));
    }

    // --- Esclusa triple a estribor: del puente a la compuerta exterior, con tres puertas.
    {
        Mesher shell, frame, leaf;
        const double z0 = kLockZ - kLockHalf - 0.4, z1 = kLockZ + kLockHalf + 0.4, h = kDoorHeight + 0.2;
        shell.Box({kHalf, -kFloorThick, z0}, {kLockFarX, 0.0, z1});
        shell.Box({kHalf, h, z0}, {kLockFarX, h + kWallThick, z1});
        shell.Box({kHalf + kWallThick, 0.0, z0}, {kLockFarX, h, z0 + 0.4});
        shell.Box({kHalf + kWallThick, 0.0, z1 - 0.4}, {kLockFarX, h, z1});
        // Las puertas: la A al puente, la B entre las dos camaras, la C (compuerta exterior) al vacio.
        const std::array<double, 3> doors{kHalf + 0.5, (kHalf + kLockOuterX) * 0.5, kLockOuterX - 0.6};
        for (const double x : doors) {
            frame.Box({x - 0.3, 0.0, kLockZ - kLockHalf}, {x + 0.3, kDoorHeight, kLockZ - kLockHalf + 0.35});
            frame.Box({x - 0.3, 0.0, kLockZ + kLockHalf - 0.35}, {x + 0.3, kDoorHeight, kLockZ + kLockHalf});
            frame.Box({x - 0.3, kDoorHeight - 0.35, kLockZ - kLockHalf}, {x + 0.3, kDoorHeight, kLockZ + kLockHalf});
        }
        // Las hojas de A y B quedan abiertas, recogidas en los costados; la de C esta cerrada.
        for (const double x : {doors[0], doors[1]}) {
            leaf.Box({x - 0.12, 0.0, kLockZ - kLockHalf + 0.35}, {x + 0.12, kDoorHeight - 0.35, kLockZ - kLockHalf + 0.75});
            leaf.Box({x - 0.12, 0.0, kLockZ + kLockHalf - 0.75}, {x + 0.12, kDoorHeight - 0.35, kLockZ + kLockHalf - 0.35});
        }
        leaf.Box({doors[2] - 0.2, 0.0, kLockZ - kLockHalf + 0.35}, {doors[2] + 0.2, kDoorHeight - 0.35, kLockZ + kLockHalf - 0.35});
        out.push_back(Piece("esclusa_estructura", shell, paint, Surface::Paint));
        out.push_back(Piece("esclusa_marco", frame, metal, Surface::Metal));
        out.push_back(Piece("esclusa_hojas", leaf, dark, Surface::Paint));
        // Rayas de aviso en la hoja cerrada y los pilotos de cada puerta: verde abierta, rojo cerrada.
        Mesher stripes, ok, shut;
        for (int i = 0; i < 6; ++i) stripes.Box({doors[2] - 0.22, 0.4 + i * 0.45, kLockZ - kLockHalf + 0.45}, {doors[2] - 0.2, 0.6 + i * 0.45, kLockZ + kLockHalf - 0.45});
        for (const double x : {doors[0], doors[1]}) ok.Box({x - 0.32, kDoorHeight + 0.0, kLockZ - 0.15}, {x - 0.28, kDoorHeight + 0.2, kLockZ + 0.15});
        shut.Box({doors[2] - 0.32, kDoorHeight + 0.0, kLockZ - 0.15}, {doors[2] - 0.28, kDoorHeight + 0.2, kLockZ + 0.15});
        out.push_back(Piece("esclusa_rayas", stripes, hazard, Surface::Plain, 2.0f));
        out.push_back(Piece("esclusa_piloto_verde", ok, green, Surface::Plain, 4.0f));
        out.push_back(Piece("esclusa_piloto_rojo", shut, red, Surface::Plain, 4.0f));
        for (int i = 0; i < 2; ++i) {
            Mesher lamp;
            const double x = kHalf + (kLockFarX - kHalf) * (0.27 + 0.45 * i);
            lamp.Box({x - 1.2, h - 0.1, kLockZ - 0.2}, {x + 1.2, h, kLockZ + 0.2});
            out.push_back(Piece("lampara_esclusa_" + std::to_string(i), lamp, white, Surface::Plain, 4.0f));
        }
    }
    return out;
}

void AddBridgeSolids(DeckPlan& d) {
    const auto solid = [&](double x0, double y0, double z0, double x1, double y1, double z1) { d.area.solids.push_back({{x0, y0, z0}, {x1, y1, z1}}); };
    d.origin = {0.0, kBridgeFloorGltf, 0.0};
    d.bridge = true;
    const double top = kTop + kWallThick;

    // Suelo: el mismo que se dibuja.
    solid(-kHalf, -kFloorThick, BridgeGlassZ(0.0, 0.0) - 0.5, kHalf, 0.0, kRear);

    // Ventanal: una pared de trozos de 0,83 m a lo largo de la curva, a un metro del cristal, de suelo a techo.
    constexpr int kSlices = 48;
    for (int i = 0; i < kSlices; ++i) {
        const double xa = -kHalf + 2.0 * kHalf * i / kSlices, xb = -kHalf + 2.0 * kHalf * (i + 1) / kSlices;
        const double za = BridgeGlassZ(xa, 0.0), zb = BridgeGlassZ(xb, 0.0);
        solid(xa, -kFloorThick, std::min(za, zb) - 0.5, xb, top, std::max(za, zb) + 1.0);
    }

    // Costados y popa (los ventanales de los costados tienen cristal: tambien chocan).
    solid(-kHalf - kWallThick, -kFloorThick, BridgeGlassZ(kHalf, 0.0), -kHalf, top, kRear);
    solid(kHalf, -kFloorThick, BridgeGlassZ(kHalf, 0.0), kHalf + kWallThick, top, kLockDoorStart);
    solid(kHalf, -kFloorThick, kLockDoorEnd, kHalf + kWallThick, top, kRear);
    solid(kHalf, kDoorHeight, kLockDoorStart, kHalf + kWallThick, top, kLockDoorEnd);
    solid(-kHalf - kWallThick, -kFloorThick, kRear, -kBackDoor, top, kRear + kWallThick);
    solid(kBackDoor, -kFloorThick, kRear, kHalf + kWallThick, top, kRear + kWallThick);
    solid(-kBackDoor, kBackDoorHeight, kRear, kBackDoor, top, kRear + kWallThick);
    solid(-kHalf, top - 0.4, BridgeGlassZ(0.0, kTop), kHalf, top, kRear);

    // Los muebles: lo que escribe el guion de Blender (PuenteChoques.cpp).
    for (const BridgeSolidBox& b : BridgeFurnitureSolids()) solid(b.x0, b.y0, b.z0, b.x1, b.y1, b.z1);

    // Esclusa triple: suelo, techo, costados y la compuerta exterior cerrada.
    const double z0 = kLockZ - kLockHalf - 0.4, z1 = kLockZ + kLockHalf + 0.4, h = kDoorHeight + 0.2;
    solid(kHalf, -kFloorThick, z0, kLockFarX, 0.0, z1);
    solid(kHalf, h, z0, kLockFarX, h + kWallThick, z1);
    solid(kHalf, 0.0, z0, kLockFarX, h, z0 + 0.4);
    solid(kHalf, 0.0, z1 - 0.4, kLockFarX, h, z1);
    solid(kLockOuterX - 0.8, 0.0, z0, kLockOuterX - 0.4, kDoorHeight, z1);
    d.eva = {kLockOuterX - 3.0, 0.01, kLockZ};
}

const BridgeLayout& GetBridgeLayout() {
    static const BridgeLayout layout = [] {
        const BridgeFurnitureSpots& spots = BridgeSpots();
        BridgeLayout l;
        l.chair = spots.chair;
        // El pilotaje se toma en la silla del capitan, no en el frente: la consola, ante la silla, y quien se levanta
        // de los mandos aparece en lo alto de la isla, junto a ella.
        l.pilotage = {spots.chair.x, spots.chair.y, spots.chair.z - 1.8};
        l.spawn = {spots.chair.x, spots.chair.y, spots.chair.z - 3.3};
        l.weapons = spots.weapons;
        // Los cinco hologramas de la silla en arco ante ella: al nivel de la vista de quien se sienta.
        const double base = spots.chair.y - 0.3;
        const double arc[5][6] = {{-1.363, 1.25, -0.496, 1.222, 0.62, 0.68}, {-0.932, 1.05, -1.111, 0.698, 0.62, 0.36}, {0.0, 0.9, -1.45, 0.0, 1.1, 0.36},
                                  {0.932, 1.15, -1.111, -0.698, 0.62, 0.62}, {1.363, 1.25, -0.496, -1.222, 0.62, 0.31}};
        for (std::size_t i = 0; i < 5; ++i) l.holograms[i] = {arc[i][0], base + arc[i][1], spots.chair.z + arc[i][2], arc[i][3], arc[i][4], arc[i][5]};
        // Las tres camaras de la nave: pantallas colgadas de la boveda ante el tragaluz, mirando a la silla (a popa).
        // Su marco y sus tirantes los pone el glTF (CAMERAS de construir_puente.py).
        l.cameras = {BridgeScreenMark{-7.0, 9.0, -523.3, 0.0, 2.8, 1.6}, BridgeScreenMark{0.0, 9.0, -523.3, 0.0, 2.8, 1.6},
                     BridgeScreenMark{7.0, 9.0, -523.3, 0.0, 2.8, 1.6}};
        return l;
    }();
    return layout;
}

}  // namespace game
