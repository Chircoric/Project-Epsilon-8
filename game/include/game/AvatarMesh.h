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
#include "epsilon/Skeleton.h"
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
    // Piel por huesos (rig.bin): un VertexSkin por vertice, en el mismo orden. Vacio: la pieza no se mueve con los huesos.
    std::vector<eps::VertexSkin> skin;
};

struct AvatarRig {
    std::vector<AvatarRigPart> parts;
    eps::TextureId nippleTexture = 0;  // modelos/piel/areola.png, ya cargada; 0 si falta o no hay quien la cargue
    // El esqueleto, los pesos y los clips de rig.bin (eps::RigFile), si estaba junto a avatar.bin; hasMotion dice si se cargo.
    eps::RigFile motion;
    bool hasMotion = false;
    const AvatarRigPart* Find(const std::string& name) const;
};

// Lee avatar.bin y, si esta en la misma carpeta, rig.bin (esqueleto, pesos y clips: docs/rig_avatar.md). false (y error) si
// falta avatar.bin o no es del formato; un rig.bin que falta no es un fallo, y uno roto o que no casa deja el cuerpo sin piel
// (la causa va en error, y se devuelve true).
bool LoadAvatarRig(const std::string& path, AvatarRig& out, std::string* error = nullptr);
bool ParseAvatarRig(const std::string& bytes, AvatarRig& out, std::string* error = nullptr);
// Pone en cada pieza los pesos de rig (por nombre). Una pieza cuyos vertices no coinciden se deja sin piel y se cuenta en error.
// Devuelve cuantas piezas recibieron piel.
int AttachAvatarMotion(AvatarRig& avatar, eps::RigFile rig, std::string* error = nullptr);
// Pruebas (orden «postura»): la paleta de piel de una postura fija del avatar, para ver como se dobla en el juego. posture:
// rodillas, sentado, agachado, zancada, cadera, brazos, codos, cintura o cabeza; degrees, el angulo principal (0: el suyo).
// Vacia si no la conoce.
std::vector<eps::BoneMatrix> AvatarTestPalette(const eps::Skeleton& skeleton, const std::string& posture, float degrees);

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
// Pelaje de los hibridos, por capas: sobre la piel se pintan copias de la malla hinchadas a lo largo de la normal, todas
// con la misma textura de hebras; mesh.hlsl decide en cada capa que hebras llegan a su altura (las mas cortas se acaban
// antes y todas se afinan hacia la punta). Dos calidades: «Texturizado» (la piel ya lleva el dibujo de las hebras y 3 capas
// dan algo de volumen) y «Semirrealista» (kFurLayers capas, hebras sueltas que se ven de perfil). La base es opaca.
// Diseno: docs/diseno-herramienta-pelaje.md.
inline constexpr int kFurLayers = 12;
inline constexpr int kFurImageSize = 512;
inline constexpr int kStrandsPerTile = 72;  // hebras por lado de la textura (mesh.hlsl tiene la misma cifra): ~1,4 mm cada una
enum class FurQuality : int { Textured, Detailed, Count };
void SetAvatarFur(FurQuality quality, eps::TextureId strands);
void SetAvatarFurQuality(FurQuality quality);
// Cuanto brilla la hebra (opcion de graficos «Brillo del pelaje», kFurSheens): 0 mate .. 1 todo; va a MeshInstance::surfaceB.x.
void SetAvatarFurSheen(float sheen);
float AvatarFurSheen();
// Pelaje cuidado (ajuste «pelaje-cuidado»): los mechones cortos del cuerpo (GameModels.cpp, AddFurTufts) salen peinados y
// parejos, con la variedad suave entre zonas y no de un mechon al de al lado, y los pelos sueltos claros (furThick) y
// oscuros (furDark) del aspecto se atenuan. Cambia AvatarModelKey: los modelos se rehacen.
void SetAvatarFurGroomed(bool groomed);
bool AvatarFurGroomed();
FurQuality AvatarFurQuality();
eps::TextureId AvatarFurTexture();  // la de hebras; 0 si no se ha cargado
// La textura de hebras (RGBA, kFurImageSize de lado, repetible; se genera sin archivos): R tono de la hebra, G su altura
// (0 a 1; 0 donde no hay hebra), B distancia al centro de la hebra en su raiz (0 a 1) y A su numero al azar (0 a 1), que
// decide la densidad y la banda «aguti». Lo lee CoatStrand en mesh.hlsl.
std::vector<std::uint8_t> MakeFurStrandImage();
// Cuantas capas se dibujan segun lo grande que se ve el tripulante (pixeles por metro): de cerca todas; luego la mitad, un
// cuarto y, lejos, solo la base. FurLayerShown dice si la capa k (1..kFurLayers) entra con esas.
int FurLayersFor(float pixelsPerMetre);
bool FurLayerShown(int layer, int shown);
void ForceFurLayers(int shown);  // pruebas (orden «capaspelo»): FurLayersFor da siempre esas; -1, segun la distancia
// Los mechones tumbados (tira con altura 1; GameModels.cpp, AddFurTufts), por el pelaje de su pieza (ModelPart::coat).
inline bool IsFurTuftCoat(const eps::Color& coat) { return coat.r > 2.5f && coat.g > 0.5f; }
// Con mechones a la vista basta la mitad de las capas: los mechones tapan las de arriba y solo asoman en los huecos. Cada
// capa cuesta casi lo mismo que todos los mechones juntos, y lo ahorrado va a mas mechones.
inline int FurShellsShown(int shown, bool tuftsShown) { return tuftsShown && shown > kFurLayers / 2 ? kFurLayers / 2 : shown; }
// Los mechones se dibujan en dos pasadas (como el pelo en los juegos): la parte maciza (alfa >= 0,9) con las piezas opacas,
// escribiendo profundidad, y luego solo lo semitransparente, fundido. Asi lo que queda detras de un mechon, otro mechon o
// las capas, se descarta antes de calcular su luz. instance: la de la pieza, ya rellena (blanda); devuelve la maciza, y
// marca la blanda para que no repita lo macizo (mesh.hlsl: altura 1,5 la blanda, 2,5 la maciza).
inline eps::MeshInstance SplitFurTuft(eps::MeshInstance& instance) {
    instance.surfaceC.g = 1.5f;
    eps::MeshInstance solid = instance;
    solid.soft = false;
    solid.surfaceC.g = 2.5f;
    return solid;
}
// Una hebra de la textura cubre kFurStrandTile m de piel. En la UV de caja (uv_pelaje.py) una unidad es una baldosa; en la UV
// unica de una raza (tools/cobertura, «atlas»), una unidad mide lo que diga su mapa: la hebra se repite mas.
inline constexpr float kFurStrandTile = 0.10f;
// Los mapas de cobertura de una raza (modelos/cobertura/<raza>_*.png), sobre su UV unica: el de color, ya subido (va en el
// hueco del mapa horneado), y el de forma en memoria (R largo: 0,5 el de la zona, 0 sin pelo, 1 el doble; G densidad), que se
// lee por vertice al montar las capas. metresPerUv: lo que mide una unidad de la UV sobre el cuerpo.
struct CoatMaps {
    eps::TextureId color = 0;
    // El mapa de zonas de color de cada marca (AvatarMarks), ya en la GPU: lo que se pinta sobre la UV unica (MakeCoatZoneImage).
    std::array<eps::TextureId, static_cast<std::size_t>(AvatarMarks::Count)> zones{};
    int width = 0, height = 0;
    std::vector<std::uint8_t> shape;  // RGBA, fila 0 arriba (v = 0)
    float metresPerUv = 1.0f;
};
// Las zonas de color del pelaje de una raza con UV unica (por ahora, el felino), size x size en RGBA, fila 0 arriba (v = 0):
// R, la marca (marks); G, la zona clara (vientre, pecho, garganta, hocico, cara interna de brazos y piernas, dentro de las
// orejas); B y A, hacia donde va el pelo en la UV (0,5 + 0,5·direccion; ninguno de los dos a 0 donde hay piel). R y G son campos
// continuos: 0,5 es el borde y de 0 a 1 van unos 10 cm, para que mesh.hlsl haga el paso de nitido a difuminado sin otra imagen. Se calcula con las piezas del rig en reposo (posicion y normal de cada texel) y se rellenan unos
// pixeles alrededor de cada isla (que el filtro no traiga negro de fuera). Sin marcas (None), todo 0: un solo color.
// Vacio si la raza no tiene UV unica.
std::vector<std::uint8_t> MakeCoatZoneImage(const AvatarRig& rig, AvatarRace race, AvatarMarks marks, int size);
// Se ponen al cargar, antes de montar ningun tripulante.
void SetAvatarCoatMaps(AvatarRace race, CoatMaps maps);
const CoatMaps* AvatarCoatMaps(AvatarRace race);  // nulo si la raza no tiene
// Un canal (0 R .. 3 A) del mapa de forma en (u, v), de 0 a 1, con interpolacion bilineal; sin mapa, neutro (0,5 el largo, 1 lo demas).
float CoatShapeAt(const CoatMaps* maps, float u, float v, int channel);
// La humedad del pelaje (0 seco, 1 empapado), igual para todos por ahora: la pone la orden «humedad». Se llega a ella poco a
// poco (UpdateAvatarWetness, en cada fotograma: kWetnessPerSecond), salvo con instant.
inline constexpr float kWetnessPerSecond = 0.5f;
void SetAvatarWetness(float wetness, bool instant = false);
void UpdateAvatarWetness(float seconds);
float AvatarWetness();        // la de ahora
float AvatarWetnessTarget();  // a la que va
// Tiras de pelo (hair cards) para el pelo largo del felino (gola del cuello, mejillas y punta de la cola) y los mechones
// tumbados sobre las capas. Un atlas RGBA de kFurCardVariants mechones lado a lado (la raiz arriba, v = 0, fundida; la punta
// abajo), cada uno con subpelo corto y oscuro, pelo principal junto en una a tres puntas y unos pocos pelos de guarda largos y
// claros que marcan la direccion. Se funden por su alfa (como cejas y pestanas), a dos caras, con brillo de hebra. El color va dividido por
// kFurCardImageScale (para que quepan los pelos claros): quien la usa lo multiplica.
inline constexpr int kFurCardImageSize = 1024;
inline constexpr float kFurCardImageScale = 1.80f;  // con 1,25 los de guarda (1,55 a 1,75) se recortaban
inline constexpr int kFurCardVariants = 4;
void SetAvatarFurCards(eps::TextureId atlas);
eps::TextureId AvatarFurCardsTexture();
std::vector<std::uint8_t> MakeFurCardImage();
// Mechones detallados (pelo largo, mejillas, flequillos): como los del pelaje de las peliculas de animacion. Cientos de pelos
// finos que nacen juntos y se juntan en una punta (o dos o tres), con los bordes deshilachados, pelos sueltos que se escapan,
// la raiz mas oscura y tupida y la punta mas clara y translucida (la luz la atraviesa). Mismo formato que el de mechones
// (kFurLockVariants lado a lado, raiz arriba, color dividido por kFurCardImageScale): 0 una punta recta, 1 una punta curvada,
// 2 dos puntas, 3 tres puntas mullidas. Las curvas grandes las hace la malla (GameModels.cpp, EmitLock).
inline constexpr int kFurLockImageSize = 1024;
inline constexpr int kFurLockVariants = 4;
void SetAvatarFurLocks(eps::TextureId atlas);
eps::TextureId AvatarFurLocksTexture();
std::vector<std::uint8_t> MakeFurLockImage();
// Mechones 3D (prototipo, orden «mechones3d»): los mechones largos son tubos macizos y opacos que crecen desde la piel
// (GameModels.cpp, EmitSolidLock), en vez de tarjetas con transparencia. Cambia AvatarModelKey.
void SetAvatarFurSolid(bool solid);
bool AvatarFurSolid();
// Con los mechones 3D, hijos interpolados entre guias (orden «mechones3d interp») en vez de un grupo por guia.
void SetAvatarFurInterpolated(bool interpolated);
bool AvatarFurInterpolated();
// Pelaje de textura (prototipo, orden «pelotextura»): solo capas, sin mechones, tiras ni tarjetas; mas capas, el pelo largo de
// mejillas y gola tambien en capas, y aletas en el contorno. Cambia AvatarModelKey.
void SetAvatarFurTextured(bool textured);
bool AvatarFurTextured();
// Estilo «Mechones»: las capas del pelaje de textura y, encima, los mechones sueltos donde el pelo es largo (mejillas, melena).
void SetAvatarFurLocks(bool locks);
bool AvatarFurLocks();
// Sus ajustes (orden «pelotextura»): cuantas capas (6 a 24, de serie 14) y si lleva aletas en el contorno. Y el estilo del
// contorno (orden «contornopelo»): 0 suave (hebras), 1 picos de dibujo (mechones en punta, como en una ilustracion).
void SetAvatarFurTexturedLayers(int layers);
int AvatarFurTexturedLayers();
void SetAvatarFurFins(bool fins);
bool AvatarFurFins();
void SetAvatarFurOutline(int style);
int AvatarFurOutline();
// Su textura de surcos (RGBA, kFurGrooveImageSize de lado; se repite alrededor del tubo): U alrededor, V de la raiz a la
// punta. kFurGrooveStrands hebras gruesas alrededor, cada una con su relieve (claro en el centro, oscuro en el surco), su
// tono y su largo: el alfa es 1 salvo en la punta, donde cada hebra acaba en punta a su altura (mesh.hlsl lo trama).
// Color guardado entre kFurCardImageScale, como las otras imagenes de pelo.
inline constexpr int kFurGrooveImageSize = 256;
inline constexpr int kFurGrooveStrands = 22;
void SetAvatarFurGroove(eps::TextureId image);
eps::TextureId AvatarFurGrooveTexture();
std::vector<std::uint8_t> MakeFurGrooveImage();
// Ojos (blanco e iris comparten ojo.png, con el iris en gris de media kEyeTextureMean) y pestanas.
inline constexpr float kEyeTextureMean = 0.72f;
void SetAvatarEyeTextures(eps::TextureId eye, const std::array<eps::TextureId, 4>& lashes);
eps::TextureId AvatarEyeTexture();
// El ojo vivo (docs/diseno-ojos.md): la esclerotica (ojo_esclerotica.png) con el iris en el hueco del relieve (ojo_iris.png) y
// el alfa 0,60 en el del ORM (ojo_vivo_orm.png), que mesh.hlsl toma por este material. 0: sin el, el ojo de MakeHuman.
void SetAvatarLivingEyeTexture(eps::TextureId eye);
eps::TextureId AvatarLivingEyeTexture();
// El globo del ojo vivo, uno por lado, ajustado a una malla con los dos globos ya mezclada (GameModels.cpp: «ojos» de MakeHuman
// o «globo_<raza>»): con la cornea abombada y, en sus coordenadas, el marco del ojo que lee mesh.hlsl (ShadeLivingEye). Los
// huesos, del vertice mas cercano de la malla vieja. restAxis (la retina vieja de la raza): hacia su centro mira cada ojo en
// reposo; sin ella, de frente. irisScale: el iris y la cornea, mas grandes (los animales apenas ensenan blanco). Vacio si la
// malla no da dos esferas.
eps::MeshData BuildLivingEyes(const eps::MeshData& eyes, const eps::MeshData* restAxis = nullptr, float irisScale = 1.0f);
// Lo propio del ojo vivo de cada raza (docs/diseno-ojos.md, §8). pupil: 0 redonda, 1 ranura vertical, 2 barra horizontal;
// tapetum (el brillo de los ojos a contraluz): 0 sin, 1 verde dorado, 2 azul verdoso, 3 rojizo. sclera: el tono del blanco.
struct LivingEyeLook {
    float pupil = 0.0f, irisScale = 1.0f, tapetum = 0.0f;
    eps::Color sclera{1.0f, 1.0f, 1.0f, 1.0f};
};
LivingEyeLook LivingEyeFor(AvatarRace race);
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
// La textura de cuero del traje de vuelo (SurfaceMaterials.h); 0 si no se ha cargado.
void SetAvatarLeatherTexture(eps::TextureId leather);
eps::TextureId AvatarLeatherTexture();
std::uint64_t AvatarModelKey(const AvatarLook& look);
// Las formas del cuerpo y de la cara para ese aspecto (tambien el hocico de la raza y las orejas
// humanas recogidas cuando lleva otras).
std::vector<std::pair<std::string, float>> AvatarShapeWeights(const AvatarLook& look);
// Cuanto se ensancha lo que va encima del tronco (armaduras, prendas, mochila).
float AvatarBodyWidth(const AvatarLook& look);

}  // namespace game
