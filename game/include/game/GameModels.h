// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// GameModels.h - Modelos provisionales del juego, hechos por codigo y medidos en metros.
//
// Son maquetas: dan silueta y tamano a cada cosa, y se sustituyen cargando un .glb con
// LoadGltf y BuildModel. Solo necesitan una funcion que suba mallas a la GPU, asi que tambien
// se pueden construir en las pruebas, sin ventana.
#pragma once

#include <functional>
#include <map>

#include "epsilon/Models.h"
#include "game/Anomalies.h"
#include "game/Avatar.h"
#include "game/HullZones.h"
#include "game/ShipModules.h"
#include "game/OnFoot.h"
#include "game/Stations.h"
#include "game/SurfaceMaterials.h"

namespace game {

// El puente modelado en Blender: sus piezas (en los ejes de la cubierta) y las texturas propias que traen (las
// pantallas, el suelo, la boveda...), por la ruta de su imagen. Las piezas con imagen conservan su UV del glTF;
// las demas llevan la textura de su Surface, proyectada en metros.
struct BridgeAsset {
    std::vector<eps::ImportedPart> parts;
    std::map<std::string, eps::TextureId> textures;
    // Los fotogramas de la animacion de las pantallas (pantallas_puente_color.png y _anim_N.png): en Ultra se ciclan.
    // El primero es la imagen fija. Vacio: pantallas quietas.
    std::vector<eps::TextureId> screenFrames;
};

// El apartamento A (apartamento.gltf): sus piezas, en sus ejes y en metros, y sus texturas por la ruta de su imagen.
// La pieza "ventanal" lleva UV de 0 a 1 y recibe la imagen de la camara de fuera (ApartmentView).
struct ApartmentAsset {
    std::vector<eps::ImportedPart> parts;
    std::map<std::string, eps::TextureId> textures;
};

// Las piezas de puente.gltf que no van en el interior fijo: las de las sillas de puesto (las coloca y gira el juego)
// y los cristales holograficos (se dibujan sumando su luz).
inline bool BridgeLivePart(const std::string& name) { return name.rfind("silla_puesto", 0) == 0 || name.rfind("holo_", 0) == 0; }

struct GameAssets {
    eps::ModelRef ship;      // cada pieza lleva sus triangulos en collision: ahi se clavan los crateres
    bool customShip = false; // la nave viene de un .glb y no de la maqueta
    // Lo que asoma de un crater y lo que sale despedido: vigas en I, chapas arrancadas y astillas.
    // Miden 1 de largo a lo largo de +Z y se escalan al dibujarlas.
    eps::MeshId girder = eps::kNoMesh, plate = eps::kNoMesh, shard = eps::kNoMesh;
    // Capsula de escape: 2 de largo a lo largo de +Z y 1 de diametro; se escala al dibujarla.
    eps::MeshId pod = eps::kNoMesh;
    // Modulos exteriores (por ShipModuleKind) y mejoras visibles, con la base en el origen y +Y hacia
    // fuera del casco, en metros.
    std::array<eps::MeshId, static_cast<std::size_t>(ShipModuleKind::Count)> moduleMeshes{};
    eps::MeshId dome = eps::kNoMesh, thrusterPod = eps::kNoMesh, heatCap = eps::kNoMesh;
    // Rendija de iones de los propulsores de maniobra (+Y hacia fuera) y caja de lado 1 para el ducto
    // de atraque, que se estira al dibujarlo.
    eps::MeshId rcsSlit = eps::kNoMesh, unitBox = eps::kNoMesh;
    eps::ModelRef powerStation;
    // Estacion origami (modelos/estacion.gltf) con su animacion "despliegue": la pose de reposo es la
    // plegada. origamiTrack dice, por cada parte, su indice en la animacion (-1 = no se mueve). Las
    // partes "andamio_" son el andamio provisional que la sujeta a las bodegas: va con la nave y se
    // desecha al soltarla (GameLayer::ScaffoldMotion).
    // Sin el archivo, origami es nulo y la estacion se dibuja con la maqueta de la central.
    eps::ModelRef origami;
    std::shared_ptr<const eps::ModelAnimation> origamiDeploy;
    std::vector<int> origamiTrack;
    // Estacion principal, de nivel 2 (modelos/estacion_principal.gltf): modular, con ocho huecos de
    // modulo (nodos hueco_1..hueco_8) y la esclusa de atraque (nodo atraque). Eje en Y; ~0,4 km de largo.
    // Sin el archivo, es nulo.
    eps::ModelRef mainStation;
    // Bahia de drones (modelos/bahia_drones.gltf) y dron minero (modelos/dron.gltf), en metros, ejes
    // del motor: la bahia con la base en el origen y -Y hacia fuera del casco; el dron con la proa a +Z
    // y -Y arriba. droneSpots son los puestos de los drones posados (nodos "dron_1", "dron_2").
    // Sin archivos: la bahia es moduleMeshes[DroneBay] y el dron, una maqueta.
    eps::ModelRef droneBay, drone;
    std::vector<eps::Vec3f> droneSpots{{-13.0f, -25.9f, 0.0f}, {13.0f, -25.9f, 0.0f}};
    eps::ModelRef hostileShip, neutralShip;
    // Modelos de las naves humanas por clase y variante (docs/naves/): corveta_ligera.gltf, corveta.gltf,
    // corveta_pesada.gltf... (LoadHumanShipModels). Los que no existen son nulos y HumanShipModel devuelve
    // `ship`, la nave de siempre.
    std::array<eps::ModelRef, static_cast<std::size_t>(kShipClassCount * kShipVariantCount)> humanClassShips{};
    // Naves de dron, corveta y fragata (por ShipClassId), de modelos/alien_dron.gltf, alien_corveta.gltf
    // y alien_fragata.gltf (LoadCombatModels). La neutral es la misma con otros colores. Sin archivo,
    // la maqueta de BuildAlienShip.
    std::array<eps::ModelRef, kAlienClassModelCount> hostileClassShips{}, neutralClassShips{};
    eps::ModelRef hostileStation, neutralStation;
    // Torretas humanas cuadradas de modelos/torretas.gltf (por ShipModuleKind), con la base en el origen
    // y -Y hacia fuera del casco, como la bahia de drones. Nulo: se dibuja moduleMeshes.
    std::array<eps::ModelRef, static_cast<std::size_t>(ShipModuleKind::Count)> moduleModels{};
    // Torretas pequenas de modelos/torretas_pequenas.gltf (zocalo de 16 m, no de 36): las del dron y la corveta.
    // Solo tienen los tipos que esas clases admiten; el resto es nulo (se usa moduleModels).
    std::array<eps::ModelRef, static_cast<std::size_t>(ShipModuleKind::Count)> smallModuleModels{};
    // Zonas de cada maqueta alienigena (por AlienModel): su forma, y la zona de cada pieza en su orden.
    std::array<std::shared_ptr<const ZoneLayout>, kAlienModelCount> alienZones{};
    std::array<std::vector<int>, kAlienModelCount> alienPartZones{};
    eps::ModelRef derelict;
    eps::ModelRef armorPlanet;  // el planeta coraza: una esfera blindada del tamano de Jupiter
    std::vector<eps::MeshId> debris;  // polvo de la nebulosa y restos
    eps::ModelRef powerDeck;              // la cubierta, en metros: lo mismo que se pisa
    eps::ModelRef pilot, crew;            // personas de 1,8 m, con los pies en el origen
    // Los modulos del interior de las naves (modelos/interior.gltf), sin subir: cada plano los coloca
    // y estira a su medida (BuildInteriorModel). Vacio: el interior se dibuja con sus cajas.
    std::shared_ptr<const std::vector<eps::ImportedPart>> interior;
    // El puente grande modelado en Blender (modelos/puente.gltf, assets/modelos/puente), en los ejes de la
    // cubierta. Vacio: el puente se dibuja con las piezas de MakeBridgeShell.
    std::shared_ptr<BridgeAsset> bridge;
    std::shared_ptr<ApartmentAsset> apartment;  // nulo sin apartamento.gltf
    // Texturas de material del interior (MakeSurfaceImages), por Surface, con sus mapas puestos con
    // SetTextureMaps. 0 = sin textura: la pieza se dibuja lisa.
    std::array<eps::TextureId, kSurfaceCount> surfaces{};
    // Mapas horneados de cada modulo (modelos/interior_horneado_<modulo>.png), por nombre de modulo:
    // relieve fino, oclusion y aristas vivas sobre la UV del glTF. Los modulos sin imagen no tienen.
    std::map<std::string, eps::TextureId> interiorBakes;
};

using MeshUpload = std::function<eps::MeshId(const eps::MeshData&)>;

// hull es una textura de chapas; 0 = color liso.
GameAssets BuildGameAssets(const MeshUpload& upload, eps::TextureId hull = 0);

// Una persona con ese aspecto (Avatar.h), de pies en el origen y mirando a +Z, en metros.
eps::ModelRef BuildAvatar(const MeshUpload& upload, const AvatarLook& look, const std::string& name);
// Pruebas (orden «muestrapelo»): un trozo de pelaje de ese aspecto sobre un cuadrado plano de 45 cm, centrado en el origen y
// de cara a +Z (arriba es -Y, como en la figura). Es la base y las capas, sin tiras ni mapa de zonas. El largo es un relieve:
// fondo de 3 mm y lomas de bordes suaves hasta 6 cm (el cuadruple del del cuerpo), con alturas distintas. El pelo cae hacia +Y.
eps::ModelRef BuildFurSwatch(const MeshUpload& upload, const AvatarLook& look, const std::string& name);
// La misma persona sentada: la cadera a 0,55 m sobre el origen (el asiento de una silla de puesto), mirando a +Z.
eps::ModelRef BuildSeatedAvatar(const MeshUpload& upload, const AvatarLook& look, const std::string& name);
// El arnes de cinco puntos de una silla de puesto, hecho a la medida de esa persona sentada (su altura y su
// complexion): tirantes sobre los hombros, cinturon, cincha y la hebilla del pecho. Mismo origen que BuildSeatedAvatar.
eps::ModelRef BuildSeatHarness(const MeshUpload& upload, const AvatarLook& look, const std::string& name);
// Una cubierta tal como se pisa: una caja por cada DeckBox, con algo de luz propia.
eps::ModelRef BuildDeckModel(const MeshUpload& upload, const DeckPlan& deck, const std::string& name);
// El interior de una nave con los modulos glTF en los sitios de deck.modules, estirados por encima de
// 3 m hasta deck.height. Junta las piezas de un mismo material en una sola malla; las «lampara» quedan
// sueltas, para que alumbren desde su sitio. Cada vertice lleva UV en metros / kSurfaceTile, proyectadas
// por la cara a la que mas mira; con surfaces, cada lote lleva la textura de su Surface. La UV del glTF
// pasa a la segunda UV: con bakes, las piezas de un modulo horneado llevan su mapa (ModelPart::bake).
// Con deck.bridge, el puente sale de bridge (puente.gltf) si lo hay, y de MakeBridgeShell lo que el glTF no
// trae (la esclusa); sin bridge, todo de MakeBridgeShell. nullptr si ningun modulo coincide.
eps::ModelRef BuildInteriorModel(const MeshUpload& upload, const std::vector<eps::ImportedPart>& modules, const DeckPlan& deck, const std::string& name,
                                 const std::array<eps::TextureId, kSurfaceCount>* surfaces = nullptr,
                                 const std::map<std::string, eps::TextureId>* bakes = nullptr,
                                 const BridgeAsset* bridge = nullptr);
// Lee folder + "interior.gltf" en assets.interior y folder + "puente.gltf" en assets.bridge; si falta
// alguno, deja una linea en log.
void LoadInteriorModules(GameAssets& assets, const std::string& folder, std::string* log = nullptr, const std::function<eps::TextureId(const std::string&)>& texture = {});

const eps::ModelRef& ModelFor(const GameAssets& assets, const Anomaly& anomaly);
const eps::ModelRef& AlienModelAsset(const GameAssets& assets, AlienModel model);

// Las zonas de una maqueta alienigena, por el nombre de sus piezas (AlienZoneOfPart), con los nombres
// que tienen en ella ("la cuchilla de babor").
std::shared_ptr<ZoneLayout> BuildAlienZoneLayout(const eps::ModelAsset& model, AlienModel kind);

// Hace que la sesion use las zonas de las maquetas alienigenas (SetAlienZones). Sin llamarla, los
// alienigenas solo tienen su casco entero, como antes.
void RegisterAlienZones(const GameAssets& assets);

// La nave desde un .glb o .gltf, en metros, con +Y arriba y la proa hacia -Z (en Blender: proa
// hacia +Y y arriba +Z). Cada nodo es una pieza; su nombre dice de que zona del casco es
// (ZoneOfPart). texture carga la textura de una pieza por su ruta; puede ser nula.
// Devuelve nullptr si no se pudo leer, con el motivo en error.
eps::ModelRef LoadShipModel(const std::string& path, const MeshUpload& upload, const std::function<eps::TextureId(const std::string&)>& texture, std::string* error = nullptr);

// Cualquier otro modelo glTF, en metros y ejes del motor: cada parte centrada en su caja, con su
// textura y su brillo, en el orden del archivo. Sin triangulos de choque.
eps::ModelRef LoadGltfModel(const std::string& path, const std::string& name, const MeshUpload& upload, const std::function<eps::TextureId(const std::string&)>& texture, std::string* error = nullptr);

// La estacion origami, la bahia de drones y el dron, de folder (con la barra final). Lo que no
// encuentre se queda con su maqueta; cada fallo deja una linea en log.
void LoadStationAndDrones(GameAssets& assets, const std::string& folder, const MeshUpload& upload, const std::function<eps::TextureId(const std::string&)>& texture, std::string* log = nullptr);

// Una nave alienigena de un .gltf: como LoadShipModel (piezas centradas, con sus triangulos de choque
// para las zonas y los crateres), con el nombre que se le de.
eps::ModelRef LoadAlienShipModel(const std::string& path, const std::string& name, const MeshUpload& upload, const std::function<eps::TextureId(const std::string&)>& texture, std::string* error = nullptr);

// La version neutral de un modelo hostil: las mismas mallas, con la piel verdosa y los cristales turquesa.
eps::ModelRef NeutralColors(const eps::ModelAsset& hostile);

// Prefijo de las piezas de cada arma en torretas.gltf ("coilgun_ligera"...); nullptr si no tiene.
const char* TurretModelName(ShipModuleKind kind);

// La torreta de un arma montada en una nave de esa clase: la pequena en el dron y la corveta (si existe),
// la de torretas.gltf en las demas. Nula si el arma no tiene modelo.
const eps::ModelRef& TurretModelFor(const GameAssets& assets, ShipModuleKind kind, ShipClassId classId);

// Las naves alienigenas por clase y las torretas humanas, de folder (con la barra final). Lo que no
// encuentre se queda con su maqueta; cada fallo deja una linea en log. Rehace las zonas de los modelos
// que cambien: despues hay que llamar a RegisterAlienZones.
// Nombre del archivo del modelo de una clase y variante: "<clase>_ligera.gltf", "<clase>.gltf" (la normal) y
// "<clase>_pesada.gltf"; la clase en minusculas y sin tildes ("capital_suprema"). Vacio para el dron, que tiene
// su propio modelo, y para la fragata normal, que es la nave inicial (`GameAssets::ship`).
std::string HumanShipFile(ShipClassId id, ShipVariant variant);
// Carga los modelos que haya en `folder` (con barra final). Los que faltan se quedan nulos.
void LoadHumanShipModels(GameAssets& assets, const std::string& folder, const MeshUpload& upload, const std::function<eps::TextureId(const std::string&)>& texture, std::string* log = nullptr);
// El modelo de esa clase y variante, o la nave inicial si no hay uno propio.
const eps::ModelRef& HumanShipModel(const GameAssets& assets, ShipClassId id, ShipVariant variant);
void LoadCombatModels(GameAssets& assets, const std::string& folder, const MeshUpload& upload, const std::function<eps::TextureId(const std::string&)>& texture, std::string* log = nullptr);

// La forma de las zonas de una nave cargada (SetZoneLayout): sus piezas, repartidas por zonas con
// ZoneOfPart, se cubren con bolas de unos 30 m. Necesita los triangulos de cada pieza (collision).
std::shared_ptr<ZoneLayout> BuildZoneLayout(const eps::ModelAsset& ship);
// Lo mismo con otro reparto de piezas (zoneOf) y otro tamano de bola (cell, m).
std::shared_ptr<ZoneLayout> BuildZoneLayout(const eps::ModelAsset& model, const std::function<int(const std::string&, const eps::Vec3f&)>& zoneOf, double cell);

// Las ranuras y las piezas de una nave (SetShipDesign). Una pieza por cada pieza del modelo, en su
// orden. Las ranuras exteriores son los nodos vacios "hp_..." del .glb (LoadGltfMarkers); sin
// ninguno, las de la maqueta. Las interiores, las bahias de cada zona: hace falta SetZoneLayout antes.
std::shared_ptr<ShipDesign> BuildShipDesign(const eps::ModelAsset& ship, const std::vector<eps::ImportedMarker>& markers);

}  // namespace game
