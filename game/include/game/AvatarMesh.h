// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// AvatarMesh.h - El tripulante organico, hecho en Blender (assets/modelos/avatar).
//
// avatar.bin trae cada pieza (cuerpo partido en zonas, cabeza, orejas, colas, pelo, sombreros,
// armaduras...) con sus formas mezclables. Aqui se leen, se mezclan segun el aspecto (genero
// aparente, barras del cuerpo, cara) y se escogen las piezas que lleva cada uno.
#pragma once

#include "epsilon/Mesh.h"
#include "epsilon/RenderTypes.h"
#include "game/Avatar.h"

#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace game {

struct AvatarRigPart {
    std::string name;
    std::vector<eps::Vec3f> positions;  // m, en los ejes del motor: -Y arriba, +Z delante, pies en el origen
    std::vector<eps::Vec3f> normals;
    std::vector<std::uint32_t> indices;
    std::vector<std::pair<std::string, std::vector<eps::Vec3f>>> shapes;  // nombre y desplazamiento por vertice
    // Cuanto se desenfoca cada vertice cuando la piel esta a la vista, de 0 a 1. censor: entrepierna y
    // gluteos; censorChest: el pecho, que no se aplica a todos (AvatarCensorsChest). Vacio: la pieza no
    // tiene nada que tapar ahi.
    std::vector<float> censor, censorChest;
    // Peinados: la imagen que lleva (ruta desde la carpeta de modelos), sus coordenadas, una por
    // vertice, y la textura ya cargada. La imagen va en gris y la tine el color de la pieza; lo
    // transparente no se dibuja.
    std::string image;
    std::vector<std::pair<float, float>> uv;
    eps::TextureId texture = 0;
    // Los vertices que son la punta de cada pecho (solo el torso del cuerpo): sobre ellos se coloca la imagen
    // de los pezones de «Masculino» (ApplyNippleMap).
    std::vector<std::uint32_t> nipples;
};

struct AvatarRig {
    std::vector<AvatarRigPart> parts;
    eps::TextureId nippleTexture = 0;  // modelos/piel/areola.png, ya cargada; 0 si falta o no hay quien la cargue
    const AvatarRigPart* Find(const std::string& name) const;
};

// Lee avatar.bin. false (y error) si falta o no es del formato.
bool LoadAvatarRig(const std::string& path, AvatarRig& out, std::string* error = nullptr);
bool ParseAvatarRig(const std::string& bytes, AvatarRig& out, std::string* error = nullptr);

// El que usan los modelos del juego; nulo = los tripulantes se dibujan con cajas.
void SetAvatarRig(std::shared_ptr<const AvatarRig> rig);
std::shared_ptr<const AvatarRig> CurrentAvatarRig();

// Una pieza con sus formas mezcladas: weights da cuanto de cada forma (por nombre), scale la
// escala de todo (la altura) y widen ensancha en X y Z (las piezas que van sobre el cuerpo).
eps::MeshData BlendAvatarPart(const AvatarRigPart& part, const std::vector<std::pair<std::string, float>>& weights, float scale, float widen = 1.0f);

// Hace que una malla se vea por las dos caras (las tiras de pelo): repite sus vertices con la normal
// vuelta y sus triangulos al reves.
void ShowBothSides(eps::MeshData& mesh);

// Los mechones del jugador (AvatarLook::locks) sobre una pieza de pelo ya mezclada y escalada: cada uno
// empuja los vertices que tiene cerca (mas fuerte en el centro, nada en el borde) y las normales se
// rehacen. Debe llamarse antes de ShowBothSides. Devuelve cuantos mechones habia activos.
// Las medidas (m, en la figura de 1,80; arriba es -Y): el punto va de -0,18 a 0,18 a los lados, de 1,25 a
// 1,87 de altura y de -0,22 a 0,22 hacia delante; el empuje, hasta 0,20 por eje; el radio, de 4 a 20 cm.
int ApplyHairLocks(eps::MeshData& mesh, const AvatarLook& look, float scale);

// Lo que lleva puesto alguien con ese aspecto: la pieza, su color y su brillo.
struct AvatarPiece {
    enum class Anchor { None, Head, Hips };  // lo que sigue a la cabeza o a la cadera cuando el cuerpo cambia de forma
    std::string part;
    eps::Color color;
    float emissive = 0.35f;
    bool fitsBody = false;  // va sobre el tronco: si no trae formas propias, se ensancha con el cuerpo
    Anchor anchor = Anchor::None;
    bool bareSkin = false;  // piel sin ropa encima: sus zonas sensibles se ven muy borrosas
    bool coverChest = false;  // y entre ellas el pecho
};
std::vector<AvatarPiece> AvatarPieces(const AvatarLook& look);

// El radio del desenfoque, en altura de la figura.
inline constexpr float kCensorBlurPerHeight = 0.12f;

// La piel fotografica del humano (generar_piel_mh.py): multiplica el tono elegido; su media es esta y el
// color se compensa. Va en las coordenadas que trae el cuerpo (AvatarRigPart::uv, sin imagen propia).
inline constexpr float kSkinTextureMean = 0.72f;
// Pieles: [foto clara u oscura][arrugas]; la foto la decide el tono (SkinPhoto). Una que falte (0) toma
// la de menos arrugas de su foto.
inline constexpr int kSkinPhotos = 2;
void SetAvatarSkinTexture(int photo, int wrinkles, eps::TextureId texture);
eps::TextureId AvatarSkinTexture(int photo = 0, int wrinkles = 0);
int SkinPhoto(int tone);  // 0, la foto clara; 1, la oscura
// Ojos (blanco e iris comparten ojo.png, con el iris en gris de media kEyeTextureMean) y pestanas.
inline constexpr float kEyeTextureMean = 0.72f;
void SetAvatarEyeTextures(eps::TextureId eye, const std::array<eps::TextureId, 4>& lashes);
eps::TextureId AvatarEyeTexture();
eps::TextureId AvatarLashTexture(int lashes);  // 1..4
inline constexpr int kAvatarBrowStyles = static_cast<int>(AvatarBrows::Count) - 1;
void SetAvatarBrowTextures(const std::array<eps::TextureId, kAvatarBrowStyles>& brows);
eps::TextureId AvatarBrowTexture(int brows);  // 1..kAvatarBrowStyles

// Pruebas: todos los tripulantes sin ropa (el cuerpo base, siempre con su desenfoque). No se guarda ni
// viaja por la red; el editor y las partidas siguen ensenando la ropa de cada uno. AvatarModelKey es la
// clave del modelo de un aspecto teniendolo en cuenta.
// El pecho se desenfoca en todos menos en la categoria "Masculino" del genero aparente (GenderName).
bool AvatarCensorsChest(const AvatarLook& look);

// Los pezones de «Masculino» sin ropa: solo color, suave y apagado, pintado sobre la piel (la malla sigue
// alisada). La imagen (modelos/piel/areola.png, hecha por assets/modelos/avatar/generar_areola.py) es
// blanca con una mancha en cada punta del pecho; multiplica el color de la piel. Esto reparte las
// coordenadas del torso con un plano visto de frente, con las dos puntas a +-kNippleSpotOffset del centro
// de la imagen y a su altura (la mancha mide lo mismo que el pecho: crece con la separacion de las puntas).
// Lo que cae fuera de la zona o mira hacia atras va a la franja blanca del borde. false (y no toca
// nada) si no hay dos puntas validas.
inline constexpr float kNippleSpotOffset = 0.28f;
inline constexpr float kNippleEdge = 0.02f;  // las coordenadas se quedan dentro de [borde, 1 - borde]
bool ApplyNippleMap(eps::MeshData& mesh, const std::vector<std::uint32_t>& tips);
void SetAvatarBareTest(bool bare);
bool AvatarBareTest();
std::uint64_t AvatarModelKey(const AvatarLook& look);
// Las formas del cuerpo y de la cara para ese aspecto (tambien el hocico de la raza y las orejas
// humanas recogidas cuando lleva otras).
std::vector<std::pair<std::string, float>> AvatarShapeWeights(const AvatarLook& look);
// Cuanto se ensancha lo que va encima del tronco (armaduras, prendas, mochila).
float AvatarBodyWidth(const AvatarLook& look);

}  // namespace game
