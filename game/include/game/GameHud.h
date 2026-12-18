// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// GameHud.h - Interfaz de la partida.
//
// Dear ImGui solo se usa como lienzo y para las fuentes: los paneles y botones son propios. Con
// el cursor activo, cada panel responde al raton y lo que se pulsa llega como una HudAction.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "epsilon/Camera.h"
#include "epsilon/SdlGpuBackend.h"
#include "game/Session.h"
#include "game/Settings.h"

namespace game {

enum class HudActionType : int {
    Drive,          // value: DriveMode
    Go,
    Mine,           // drones mineros al objetivo, o de vuelta si ya estan fuera (la mina esta retirada)
    Power, Use, Scan, Upgrade, Stop,
    SelectContact,  // value: indice en los sensores
    NextDialogue,
    ToggleCursor, ToggleKeys,
    StartMode,      // value: GameModeId
    Continue,       // tras perder la nave
    Resume, Quit,
    Analyze,        // abre o cierra el analisis del objetivo
    LoadGame,       // sigue la partida guardada
    SaveGame,
    Fire,           // value: WeaponKind; -1 = todo lo que este listo
    Track,          // el rumbo sigue la solucion de tiro del canon espinal
    Orbit,          // circulariza alrededor de lo que domina aqui
    CloseWheel,     // cierra la rueda de opciones
    ToggleAtlas,    // abre o cierra el menu de sistemas
    AtlasSystem,    // value: sistema
    AtlasSelect,    // value: TargetRef::Kind; system e index dicen cual
    AtlasMode,      // value: 0 = sistema, 1 = astro, 2 = tabla periodica
    AtlasTarget,    // fija como objetivo lo elegido en el menu
    Dock,           // atraca en la estacion objetivo
    Undock,
    Disembark,      // baja a pie a la cubierta
    Board,          // vuelve a la nave
    Shield,         // value: ShieldKind; -1 = el siguiente; -2 = apagar
    Coolant,        // value: CoolantKind; cambia entre encendido y apagado
    RadarRange,     // value: +1 aleja el alcance del radar, -1 lo acerca
    ToggleTrajectory,  // muestra u oculta la linea de lo que va a recorrer la nave
    ToggleWorkshop,    // abre o cierra el taller de modulos (atracada)
    WorkshopSlot,      // value: ranura elegida en el taller
    InstallModule,     // value: ShipModuleKind; index: ranura
    ImpulseEngine,     // value: motor de impulso, 1..kImpulseEngineCount
    MenuPage,       // value: MenuPage
    Quality,        // value: GraphicsQuality; rellena todas las opciones de graficos
    Graphics,       // value: GraphicsOption; index: su nuevo valor (las de si o no solo cambian)
    ToggleFullscreen,
    ToggleVsync,
    UiVolume,       // value: nivel 0..4 = 0, 25, 50, 75 o 100 % del volumen de la interfaz
    MusicVolume,    // value: nivel 0..4 = 0, 25, 50, 75 o 100 % del volumen de la musica
    SetUiStyle,     // value: UiStyle (0 minimalista, 1 experto)
    UiScale,        // value: indice en kUiScales
    TogglePanel,    // value: HudPanel; pliega o despliega esa ventana
    Shipyard,       // suelta la estacion origami donde esta la nave
    ExtractElement, // value: numero atomico que extraen los drones; 0 = a granel
    ReplayTip,      // el tutorial vuelve a decir las lineas del paso actual
    NetHost,        // abre la partida a la red, o la cierra si ya esta abierta
    NetSearch,      // busca partidas en la red local
    NetJoin,        // value: indice en NetView::games; entra en esa partida
    NetLeave,       // vuelve de la partida de otro a la propia
    Look,           // value: AvatarField; index: su nuevo valor. Cambia el aspecto del jugador. system 1: arrastrando una barra
    WalkAboard,     // se levanta de los mandos y anda por dentro de la nave
    GiveCommand,    // value: CommandHolder; index: cual de los de a bordo, si se cede a un jugador
    AnswerCommand,  // value: 1 acepta el mando ofrecido, 0 lo rechaza
    FurCard,        // editor de tarjetas de pelo: value: FurCardField; index: su valor; system 1: arrastrando una barra
    FocusSilhouette,  // value: id de la anomalia; clic sobre su silueta (radar manual)
};

// Lo que cambia cada boton del editor de tarjetas de pelo (HudActionType::FurCard; FurCards.h).
enum class FurCardField : int {
    Symmetry,   // index 0/1
    Markers,    // index 0/1
    Remove,     // quita la elegida
    Clear,      // quita todas
    Click,      // un clic en la imagen: index = u * 1001 + v (cada una de 0 a 1000 sobre la vista cuadrada)
    View,       // index: 0 y 1 giran, 2 y 3 acercan, 4 y 5 suben y bajan, 6 restablece
    Length, Width, Opacity, Yaw, Lift, Sag, Bulge,  // las barras; index: su valor (mm, mm, %, grados, %, %, %)
    Variant,    // index: 0 al azar, 1 a kFurCardVariants
    Deselect,   // ninguna elegida
    Panel,      // index: que barras se ven (0 medidas, 1 curvas)
    Curl, Wave, Twist,   // index: -100 a 100
    Flick, Taper,        // index: 0 a 100
    Style,      // index: 0 imagen de mechones, 1 mechon detallado
    Preset,     // index: forma de partida (FurCardPresetName)
    Copy,       // guarda los valores de la elegida en la plantilla (sin su sitio)
    Paste,      // pone en la elegida los valores de la plantilla
    Drag,       // arrastrando la tarjeta elegida: index = u * 1001 + v, como Click
    Count
};

// Lo que cambia cada boton del editor de aspecto (HudActionType::Look).
enum class AvatarField : int {
    Build, Height, Skin, Helmet, Pack, Suit, Trim, Visor, Random,
    Race, Gender, Face, Eyes, EyeColor, Hair, HairColor, Trait, Marks, MarkColor, Hat, Outfit, Armor, Lashes, Wrinkles, Brows,
    Tab,    // no cambia el aspecto: la pestaña del editor (AvatarTab)
    Scene,  // tampoco: el escenario donde se ve (AvatarScene)
    Part,   // ni esta: el apartado de la pestaña del cuerpo (AvatarPart)
    ResetPart,        // las barras de un apartado, como las deja la complexion (la columna, recta)
    HairPage,         // tampoco cambia el aspecto: estilo o mechones en la pestaña del pelo (AvatarHairPage)
    HairLockPick,     // ni esta: que mechon se esta moviendo
    HairLockReset,    // un mechon vuelve a su sitio; index: cual
    FurLength, FurClump, FurThick, FurGrizzle, FurDark, CoatBlend,  // el pelaje de los hibridos (AvatarLook)
    MarkHue, MarkSaturation, MarkValue, MarkWidth, LightTone,      // el color libre de las marcas (tono, saturacion, brillo), su grosor y la zona clara
    BodyFirst = 100,  // a partir de aqui, las barras del cuerpo: BodyFirst + AvatarSlider
    LockFirst = 200,  // y despues los mechones del pelo: LockFirst + mechon * 8 + HairLockBar
};

// Pestañas del editor de aspecto y escenarios donde se contrasta la figura.
enum class AvatarTab : int { Body, Face, Hair, Gear, Colors, Count };
enum class AvatarScene : int { Hologram, Bridge, PlanetStorm, Count };
// Los apartados de la pestaña del cuerpo, cada uno con sus barras.
enum class AvatarPart : int { General, Torso, Legs, Spine, Count };
// Las barras de cada apartado (del primero al anterior al ultimo); las tres de General van con la
// raza, el genero y la altura.
inline constexpr AvatarSlider kPartSliders[static_cast<int>(AvatarPart::Count)][2] = {
    {AvatarSlider::Muscle, AvatarSlider::Shoulders},
    {AvatarSlider::Shoulders, AvatarSlider::Hips},
    {AvatarSlider::Hips, AvatarSlider::Lumbar},
    {AvatarSlider::Lumbar, AvatarSlider::ForeheadHeight},
};
// En la pestaña de la cara, los mismos apartados (AvatarPart) son otros: el primero, cara, ojos, cejas y
// pestañas; los demas, las barras de los rasgos.
inline constexpr AvatarSlider kFaceSliders[static_cast<int>(AvatarPart::Count)][2] = {
    {AvatarSlider::ForeheadHeight, AvatarSlider::ForeheadHeight},
    {AvatarSlider::ForeheadHeight, AvatarSlider::Cheekbones},
    {AvatarSlider::Cheekbones, AvatarSlider::Jaw},
    {AvatarSlider::Jaw, AvatarSlider::Count},
};
// La pestaña del pelo: el peinado y el color, los mechones que se mueven a mano, o el pelaje de los hibridos.
enum class AvatarHairPage : int { Style, Locks, Coat, Cards, Count };
// Una tarjeta de pelo vista desde la camara del editor (x, y de 0 a 1 sobre la vista cuadrada).
struct AvatarMarker {
    float x = 0, y = 0;
    int id = 0;
    bool selected = false;
};
// Las barras de cada mechon (las seis primeras son los dos juegos de tres de HairLock).
enum class HairLockBar : int { AtSide, AtHeight, AtFront, PushSide, PushUp, PushFront, Radius, Mirror, Count };
// El de la tormenta en un planeta espera a que el jugador pueda pisar planetas.
inline constexpr bool kPlanetSceneReady = false;

// Paginas del menu de inicio. La configuracion tambien se abre desde la pausa.
// Graphics es la pestaña de graficos de la configuracion: se entra desde Settings y se vuelve a ella.
// Interface es la eleccion entre modo minimalista y experto: sale sola la primera vez.
// Avatar: el editor del aspecto del jugador (TRIPULANTE).
enum class MenuPage : int { Main, NewGame, Settings, Credits, Graphics, Interface, Network, Avatar };

// Lo que la pagina de red del menu ensena. Lo rellena main.cpp.
struct NetGame {
    std::string name, address;
    int port = 0, players = 0, maxPlayers = 0, mode = 0;
};
struct NetView {
    bool available = false;   // el juego tiene red y va por servidor y cliente
    bool hosting = false;     // mi partida esta abierta a la red
    int port = 0, guests = 0; // en que puerto, y cuantos han entrado
    bool searching = false, searched = false;
    std::vector<NetGame> games;
    bool joined = false;      // estoy en la partida de otro
    bool canLeave = false;    // y puedo volver a la mia desde aqui
    std::string where;        // en la de quien
    std::string status;       // lo ultimo que paso: un error, una desconexion
};

// Alcances del radar, en km: de la escotilla de una estacion a otro sistema.
inline constexpr double kRadarRanges[] = {10.0, 100.0, 1.0e3, 1.0e4, 1.0e5, 1.0e6, 1.0e7, 1.0e8, 1.0e9, 1.0e11, 1.0e13};
inline constexpr int kRadarRangeCount = static_cast<int>(sizeof(kRadarRanges) / sizeof(kRadarRanges[0]));

struct HudAction {
    HudActionType type;
    int value = 0;
    int system = 0, index = 0;
};

// Estado del menu de sistemas. El arrastre y la rueda del raton los lleva main.cpp.
struct AtlasView {
    bool open = false;
    int system = 0;
    TargetRef selected;
    bool astro = false;      // false = el sistema entero; true = el astro elegido
    bool table = false;      // la tabla periodica de lo elegido, en lugar de la vista en 3D
    double yaw = 0.7, pitch = 0.55;
    double zoom = 1.0;
    int scroll = 0;          // filas de la lista
    bool realSphere = false; // el astro tiene su superficie real en memoria
};

enum class HudScreen : int { Menu, Playing, Paused };

struct HudInput {
    float mouseX = 0, mouseY = 0;
    bool clicked = false;
    bool mouseDown = false;   // el boton izquierdo sigue pulsado: arrastra las barras
    bool cursor = false;      // el raton maneja la interfaz, no la nave
    bool showKeys = true;
    int radarRange = 7;       // indice en kRadarRanges
    bool trajectory = false;  // linea de la ruta que lleva la nave, desde la rueda
    bool workshop = false;    // taller de modulos abierto
    int workshopSlot = 0;     // ranura elegida en el taller
    HudScreen screen = HudScreen::Playing;
    MenuPage page = MenuPage::Main;  // en el menu de inicio; en la pausa, Settings abre la configuracion
    double pageClock = 0;     // segundos reales desde que se abrio la pagina: anima su entrada
    GameSettings settings;
    double clock = 0;         // segundos reales: anima lo que se mueve
    bool consoleOpen = false;
    const std::string* console = nullptr;
    std::string savedGame;    // resumen de la partida guardada; vacio = no hay
    std::string saveProblem;  // por que no se pudo cargar la que habia (p. ej., de una version anterior)
    bool analysis = false;    // ventana de analisis del objetivo
    bool wheel = false;       // rueda de opciones abierta
    AtlasView atlas;
    NetView net;
    AvatarTab avatarTab = AvatarTab::Body;
    AvatarScene avatarScene = AvatarScene::Hologram;
    AvatarPart avatarPart = AvatarPart::General;
    AvatarHairPage avatarHairPage = AvatarHairPage::Style;
    int avatarLock = 0;   // el mechon que se esta moviendo
    int avatarDrag = -1;  // la barra que se esta arrastrando (AvatarField), o -1
    std::vector<AvatarMarker> avatarMarkers;  // las tarjetas de pelo, si la pagina TARJETAS esta abierta
    void* avatarImage = nullptr;  // el tripulante en 3D (SDL_GPUTexture*), cuadrado; nulo = se dibuja en plano
};

// Donde va la ventana de analisis y la esfera real que muestra.
struct AnalysisLayout {
    float x = 0, y = 0, w = 0, h = 0, scale = 1;
    int miniX = 0, miniY = 0, miniSize = 0;
};

AnalysisLayout ComputeAnalysis(int width, int height);

// El menu de sistemas: lista, vista en 3D y datos. La esfera crece con el zoom.
struct AtlasLayout {
    float x = 0, y = 0, w = 0, h = 0, scale = 1;
    float listX = 0, listW = 0, listY = 0, listH = 0;
    float viewX = 0, viewY = 0, viewW = 0, viewH = 0;
    float infoX = 0, infoW = 0;
    int miniX = 0, miniY = 0, miniSize = 0;
};

AtlasLayout ComputeAtlas(int width, int height, double zoom);

class GameHud final : public eps::IGpuOverlay {
public:
    ~GameHud() override;

    bool Initialize(eps::SdlGpuBackend& backend, const std::string& fontFolder);
    void Shutdown();

    void Set(const GameSession* session, const eps::Camera* camera, const TargetRef* target, const HudInput& input) {
        session_ = session;
        camera_ = camera;
        target_ = target;
        input_ = input;
    }

    // Lo pulsado desde la ultima llamada.
    std::vector<HudAction> TakeActions();

    // true una vez por cada elemento nuevo sobre el que entra el cursor (para el sonido de hover).
    bool TakeHoverSound() {
        const bool pending = hoverPending_;
        hoverPending_ = false;
        return pending;
    }

    void Prepare(SDL_GPUCommandBuffer* cmd) override;
    void Draw(SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass) override;

private:
    const GameSession* session_ = nullptr;
    const eps::Camera* camera_ = nullptr;
    const TargetRef* target_ = nullptr;
    HudInput input_;
    std::vector<HudAction> actions_;
    std::uint64_t lastHover_ = 0;
    bool hoverPending_ = false;
    int interestSeen_ = -1;        // GameSession::InterestCount() la ultima vez que se dibujo
    int interestShown_ = -1;       // el punto de interes recien declarado, para anunciarlo
    double interestAt_ = -1.0e9;   // reloj de la interfaz cuando se declaro
    void* textFont_ = nullptr;
    void* titleFont_ = nullptr;
    void* alienFont_ = nullptr;  // lo que viene de fuera: anomalias y alienigenas
    void* logoFont_ = nullptr;   // el EPSILON del menu, en Epsilon Xeno
    bool initialized_ = false, hasDrawData_ = false;
};

}  // namespace game
