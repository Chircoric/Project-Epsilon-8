// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// Settings.h - Configuracion del jugador: calidad grafica, pantalla completa y sincronizacion.
//
// Se guarda aparte de la partida, en texto, para que valga en todas. Cada nivel de calidad es un
// perfil: lo que cuesta mas en una tarjeta modesta es la resolucion de la escena, despues el
// detalle del ruido de los planetas y el bloom.
#pragma once

#include <string>

#include "game/Avatar.h"

namespace game {

// Seis niveles, del mas ligero al mas pesado. Minima, para graficas integradas; Cinematica, para fotos y
// video: supermuestreo y todo al maximo, sin buscar 60 fps. En ajustes.txt va como "graficos N" (0..5);
// la linea antigua "calidad N" (0 Baja .. 3 Ultra) se sigue leyendo.
enum class GraphicsQuality : int { Minimal, Low, Medium, High, Ultra, Cinematic, Count };

struct QualityProfile {
    const char* name;
    const char* description;
    float renderScale;      // parte de la resolucion de la ventana a la que se pinta la escena
    bool bloom;             // el brillo que desborda de lo luminoso
    bool film;              // grano y aberracion cromatica
    float maxOctaves;       // capas de ruido por pixel en las superficies
    float detailBias;       // positivo, mas nitido; negativo, mas difuso
    float sphereMinPixels;  // por debajo, un planeta es un punto
    // Lo que ensena el casco danado: 0 nada (las piezas perdidas si desaparecen), 1 quemaduras,
    // 2 ademas grietas al rojo, 3 ademas agujeros que dejan ver a traves.
    int hullDamage;
    // Como se rompe una nave al morir: 0 simple, 1 detallada, 2 maxima (DestructionProfile).
    int destruction;
};

const QualityProfile& Profile(GraphicsQuality quality);

// Destruccion de naves: lo que se ve cuando una nave muere. La partida es la misma en los tres
// niveles (cuando muere, que pierde, que dano recibe); solo cambia cuanto se dibuja.
//   Simple: la nave se deshace con una animacion fija y una alienigena desaparece con un destello.
//   Detallada: se parte por sus piezas en pocos cuerpos, de vida corta, con su velocidad y su giro.
//   Maxima: mas cuerpos, escombros, fuego, chispas y explosiones secundarias.
enum class DestructionLevel : int { Simple, Detailed, Maximum, Count };
inline constexpr int kDestructionLevels = static_cast<int>(DestructionLevel::Count);

struct DestructionProfile {
    const char* name;
    int bodies;        // cuerpos independientes en que se parte una nave, como mucho
    int debris;        // escombros sueltos por nave (vigas, chapas, astillas), como mucho
    float life;        // s reales que se dibujan los restos de una nave
    int wrecks;        // naves rotas que se dibujan a la vez; de las demas, solo el destello
    int opened;        // cuerpos que ensenan el interior por el corte, los mas grandes
    int decks;         // pisos que asoman en cada uno
    int girders;       // vigas que asoman en cada uno
    bool fire;         // fuego, chispas, fugas de plasma y explosiones secundarias
};
const DestructionProfile& Destruction(int level);

// Lo que el jugador puede cambiar por separado en la pestaña de gráficos. Elegir una calidad lo
// rellena todo de golpe; tocar despues una opcion deja la calidad como "Personalizada".
struct GraphicsOptions {
    int renderScale = 100;  // % de la resolucion de la ventana a la que se pinta la escena
    bool bloom = true;
    bool film = true;       // grano y aberracion cromatica
    int surfaces = 2;       // 0..3: detalle del ruido de planetas y estrellas (el de cada calidad)
    int lighting = 2;       // 0..3: luz de los shaders y pasos de la nebulosa
    int hullDamage = 2;     // 0..3: como QualityProfile::hullDamage
    bool shadows = true;    // la nave se da sombra a si misma
    int destruction = 1;    // 0..2: DestructionLevel
    // Las camaras de la nave en las pantallas del puente (modo realista): tres vistas mas que dibujar.
    // Apagadas, los monitores se quedan en negro.
    bool shipCameras = true;
    // Suavizado temporal (SdlGpuBackend::SetTaa): junta los fotogramas para quitar dientes y parpadeos.
    bool taa = true;
    // Oclusion ambiental en pantalla (SdlGpuBackend::SetAmbientOcclusion): rincones y juntas mas oscuros.
    bool ambientOcclusion = true;
    // Horneado de los planetas cercanos (SdlGpuBackend::SetPlanetBake): al acercarse, la superficie de un planeta
    // solido se pinta una vez en una textura y se lee en vez de calcularla en cada fotograma. planetBake es el
    // indice en kPlanetBakeWidths (0 = apagado) y bakeDistance el de kBakeDistances (a cuantos radios empieza).
    int planetBake = 3;
    int bakeDistance = 1;
    // Pelaje de los hibridos (AvatarMesh.h, FurQuality): 0 texturizado (3 capas de volumen), 1 semirrealista (todas las capas).
    int fur = 1;  // de serie, los de Alta (OptionsOf)
    // Brillo del pelaje (kFurSheens): 0 mate, 1 satinado, 2 brillante. Es de gusto, no de rendimiento: no cuenta para
    // la calidad (Custom) y ninguna calidad lo cambia.
    int furSheen = 0;
    bool operator==(const GraphicsOptions&) const = default;
};

// Cada opcion de la pestaña, para HudActionType::Graphics.
enum class GraphicsOption : int { RenderScale, Bloom, Film, Surfaces, Lighting, HullDamage, Shadows, Destruction, ShipCameras, PlanetBake, BakeDistance, Taa, AmbientOcclusion, Fur, FurSheen, FurGroomed, FurStyle };
// Cuanto brilla la hebra con cada opcion (0 mate .. 1 el brillo entero de HairShine); el agua lo sube igual.
inline constexpr float kFurSheens[] = {0.15f, 0.45f, 1.0f};

// Por encima de 100, supermuestreo: la escena se pinta mas grande y se reduce al componer.
inline constexpr int kRenderScales[] = {50, 67, 75, 100, 150, 200};
inline constexpr int kRenderScaleCount = static_cast<int>(sizeof(kRenderScales) / sizeof(kRenderScales[0]));
inline constexpr int kMaxRenderScale = kRenderScales[kRenderScaleCount - 1];
inline constexpr int kPlanetBakeWidths[] = {0, 1024, 2048, 4096};   // ancho de la textura; el alto es la mitad
inline constexpr int kBakeDistances[] = {4, 8, 16, 32};             // en radios del planeta

GraphicsOptions OptionsOf(GraphicsQuality quality);

// Dos formas de ver la nave. Minimalista: poco detalle, letra grande, porcentajes y unidades
// sencillas; las cifras reales quedan en la ventana de detalles. Experta: todos los paneles, con
// unidades reales y graficas. Unset = aun no se ha elegido: el juego pregunta al abrir el menu.
enum class UiStyle : int { Unset = -1, Minimal = 0, Expert = 1 };

// Tamaño de toda la interfaz (letra incluida), en %.
inline constexpr int kUiScales[] = {100, 115, 130, 150};
inline constexpr int kUiScaleCount = static_cast<int>(sizeof(kUiScales) / sizeof(kUiScales[0]));

// Ventanas que se pliegan pulsando su cabecera. Cada una es un bit de GameSettings::folded.
enum class HudPanel : int {
    Ship, Cargo, Sensors, Target, Radar, Structure, Suns,   // modo experto
    MiniShip, MiniSignals, MiniTarget, MiniDetails,          // modo minimalista
    Captain, MiniCaptain,                                    // quien manda la nave; las nuevas, siempre al final
    Count
};

inline constexpr unsigned PanelBit(HudPanel p) { return 1u << static_cast<int>(p); }
// De serie, todo abierto menos la ventana de detalles del modo minimalista y la del capitan.
inline constexpr unsigned kDefaultFolded = PanelBit(HudPanel::MiniDetails) | PanelBit(HudPanel::Captain) | PanelBit(HudPanel::MiniCaptain);
// Las que habia antes de que ajustes.txt dijera cuantas conocia: las posteriores salen como de serie.
inline constexpr int kPanelsBeforeCount = static_cast<int>(HudPanel::Captain);

struct GameSettings {
    GraphicsQuality quality = GraphicsQuality::High;
    GraphicsOptions graphics;  // de serie, las de Alta
    // true si alguna opcion ya no es la de la calidad elegida.
    bool Custom() const {
        GraphicsOptions preset = OptionsOf(quality);
        preset.furSheen = graphics.furSheen;  // el brillo del pelaje es de gusto: no hace la calidad «personalizada»
        return !(graphics == preset);
    }
    bool fullscreen = false;
    bool vsync = true;
    // Pelaje cuidado (AvatarMesh.h, SetAvatarFurGroomed): los mechones cortos peinados y parejos y menos pelos sueltos
    // claros. Es de gusto, no de calidad: va aparte de las opciones de graficos y ninguna calidad lo cambia.
    bool furGroomed = false;
    // Estilo del pelaje, tambien de gusto: 0 mechones, 1 textura (solo capas, contorno suave), 2 textura con picos de dibujo.
    int furStyle = 1;
    int uiVolume = 50;  // 0..100: volumen de los sonidos de la interfaz
    int musicVolume = 50;  // 0..100: volumen de la musica
    UiStyle uiStyle = UiStyle::Unset;
    int uiScale = 115;  // uno de kUiScales: la letra de serie ya es algo mas grande que antes
    unsigned folded = kDefaultFolded;
    // Identificador de este jugador en las partidas (su archivo en jugadores/). El juego lo crea al
    // azar la primera vez; vacio = aun no tiene.
    std::string playerId;
    std::string playerName;  // vacio: "Piloto"
    // Su aspecto a pie (Avatar.h): el mismo en todas las partidas, propias o de otros.
    AvatarLook look;
    // Armaduras desbloqueadas, un bit por AvatarArmor. Las de serie (kArmorFree) siempre lo estan.
    std::uint32_t armorUnlocked = kArmorFree;
    // Sin elegir, la partida se ve como siempre: en modo experto.
    bool Minimal() const { return uiStyle == UiStyle::Minimal; }
    bool Folded(HudPanel p) const { return (folded & PanelBit(p)) != 0; }
};

// Pliega o despliega una ventana. La del capitan no cabe en su columna con otra grande abierta (la
// bodega en experto, la nave en minimalista): al abrir una de las dos se pliega la otra.
void TogglePanel(GameSettings& settings, HudPanel panel);

// Una linea por dato, como la partida. Lo que no se entiende se ignora y queda por defecto.
std::string WriteSettings(const GameSettings& settings);
GameSettings ReadSettings(const std::string& text);

bool SaveSettings(const std::string& path, const GameSettings& settings);
GameSettings LoadSettings(const std::string& path);  // por defecto si no hay archivo

}  // namespace game
