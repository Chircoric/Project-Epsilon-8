// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// SurfaceMaterials.h - Texturas de material del interior de las naves, hechas por codigo.
//
// Cada superficie tiene tres imagenes que se repiten sin costura: color (casi blanco: lo tine el
// color de la pieza), relieve (normal de tipo OpenGL) y oclusion-rugosidad-metal. mesh.hlsl ya
// sabe usarlas: con ellas el metal refleja las lamparas y la pintura tiene el brillo satinado de
// una pintura acrilica para metal. Solo se usan en calidad Alta y Ultra (luz >= 2).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace game {

enum class Surface : int {
    Plain,   // sin textura: lo que brilla por si mismo y lo desconocido
    Paint,   // chapa pintada con acrilico satinado: mamparas, paneles, carcasas
    Metal,   // acero cepillado: tuberias, pernos, rejillas
    Deck,    // chapa del suelo, gastada donde se pisa
    Rubber,  // goma y plastico negro
    Fabric,  // tapiceria de los asientos
    Glass,   // cristal de las ventanas: liso y brillante
    Powder,  // pintura en polvo de armarios y carcasas: grano fino y un brillo apagado
    Leather, // cuero del traje de vuelo (el avatar, no el interior)
    Count
};
inline constexpr int kSurfaceCount = static_cast<int>(Surface::Count);

// Metros que mide una repeticion de la textura: las UV del interior van en metros / kSurfaceTile.
inline constexpr float kSurfaceTile = 2.0f;

// La superficie de un material del interior, por su nombre en el glTF (construir_interior.py); si no
// lo conoce, por su metal y su rugosidad. Lo que brilla por si mismo (salvo el cristal) va liso.
Surface SurfaceOf(const std::string& material, float metallic, float roughness, float emissive);

struct SurfaceImages {
    int size = 0;  // lado en pixeles; 0 = Surface::Plain, sin imagenes
    // RGBA de 8 bits, con R en el byte bajo (lo que espera SdlGpuBackend::CreateTexture).
    std::vector<std::uint32_t> color, normal, orm;
};

// Las tres imagenes de una superficie. Siempre salen iguales: la semilla es fija.
SurfaceImages MakeSurfaceImages(Surface surface);

}  // namespace game
