// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// Session.h - Una partida: une la nave, las estaciones, las anomalias y el universo.
//
// No conoce la ventana. Recibe lo que hace el jugador y deja listo lo que hay que mostrar, asi
// que una prueba puede jugar una partida entera sin GPU.
#pragma once

#include <deque>
#include <functional>
#include <memory>
#include <map>
#include <set>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "epsilon/Engine.h"
#include "game/Anomalies.h"
#include "game/Avatar.h"
#include "game/Balance.h"
#include "game/Combat.h"
#include "game/Crew.h"
#include "game/Defense.h"
#include "game/Economy.h"
#include "game/Needs.h"
#include "game/OnFoot.h"
#include "game/Ship.h"
#include "game/ShipWreck.h"
#include "game/SaveGame.h"
#include "game/Stations.h"
#include "game/Tutorial.h"

namespace game {

// Algo a lo que se puede apuntar. Usa indices estables: sobrevive a descargar un sistema.
struct TargetRef {
    enum class Kind : int { None, Star, Planet, Belt, Station, Anomaly, Ship } kind = Kind::None;
    int system = 0;
    int index = -1;  // estrella: StarAt; planeta: bodies; campo: belts; el resto: su id (Ship: Vessel::id de otra nave de la flota)
    bool operator==(const TargetRef&) const = default;
};

struct TargetInfo {
    eps::Vec3d position;  // km
    eps::Vec3d velocity;  // km/s
    double radius = 0;    // km
    double arrival = 0;   // km del centro donde se considera que se ha llegado
    std::string name;
    std::string detail;
};

// Lo que muestran los sensores.
struct Contact {
    TargetRef target;
    std::string name;
    std::string detail;
    eps::Vec3d position;
    double distance = 0;
    bool identified = false;
    bool coarse = false;  // eco de masa a escala de sistema: solo se sabe que hay algo grande
    Stance stance = Stance::None;
};

// Lo que pesa un contacto cuando hay mas de los que caben: 0 es lo mas relevante (lo que puede
// disparar o acercarse), luego el sistema actual y al final lo de otros sistemas.
int ContactRelevance(const Contact& c, int currentSystem);
// Se queda con los limit mas relevantes y los devuelve ordenados de cerca a lejos.
std::vector<Contact> KeepRelevantContacts(std::vector<Contact> all, int currentSystem, std::size_t limit);

// Un dron minero (Balance.h, DroneRules). Sale de su bahia, vuela al sitio, mina hasta llenarse,
// vuelve, descarga en la bodega de la nave y repite mientras tenga sitio asignado.
enum class DroneState : int { Docked, Outbound, Mining, Returning };

struct MiningDrone {
    int slot = -1;        // ranura de su bahia (ShipDesign::slots)
    int index = 0;        // puesto en la bahia: 0 o 1
    DroneState state = DroneState::Docked;
    eps::Vec3d position;  // km, en el mundo, cuando esta fuera
    eps::Vec3d heading{0, 0, 1};  // hacia donde mira, en el mundo
    double load = 0;      // kt de mineral a bordo
    int element = 0;      // extraccion selectiva: numero atomico de lo que saca de ese mineral; 0 = a granel
    double yield = 0;     // fraccion del mineral que es ese elemento una vez recuperado (fraccion x recuperacion)
};

// Una fila del menu de sistemas. depth 1 es una luna.
struct AtlasRow {
    TargetRef target;
    int depth = 0;
    std::string name;
    std::string detail;
    bool known = false;
};

enum class DockPhase : int { None, Approaching, Docked };

// A pie: lo que se manda en este paso.
struct FootControls {
    eps::HumanoidInput move;
    double yaw = 0, pitch = 0;  // radianes que gira la cabeza
};

struct ShipControls {
    FootControls foot;
    float turnYaw = 0, turnPitch = 0;  // radianes de apuntado
    float turnRoll = 0;                // radianes de alabeo: positivo, a la derecha
    eps::Quatd view;                   // camara respecto a la nave: el raton gira sobre sus ejes
    double throttleChange = 0;         // por segundo real
    bool manualBrake = false;
};

// Una orden del jugador a su nave, como dato: lo que la interfaz y la consola le mandan a la sesion
// (GameSession::Apply). Es lo que en multijugador viaja del cliente al servidor (docs/multijugador.md),
// asi que solo lleva numeros y un objetivo. El mando continuo (giro, gases) va aparte, en ShipControls.
enum class CommandType : int {
    SetDrive,         // value: DriveMode
    SetThrottle,      // amount: de -1 a 1
    HoldPosition,     // mando a cero y la nave quieta
    Autopilot,        // target
    CancelAutopilot,
    Orbit,            // circulariza alrededor de lo que domina aqui
    DeployPower,      // target: la estrella
    DeployShipyard,
    Interact,         // target
    UpgradeStation,   // value: id de la estacion; index: ModuleKind
    DeployDrones,     // target
    RecallDrones,
    ExtractElement,   // value: numero atomico; 0 = a granel
    StartScan,
    CancelScan,
    Fire,             // value: WeaponKind; target
    FireAll,          // target; el resultado lleva en count cuantas armas dispararon
    FireModule,       // value: ranura; target
    Aim,              // value: WeaponKind; target
    Track,            // target
    StopTracking,
    SetShield,        // value: ShieldKind
    ShieldOn,         // value: 0 apaga, 1 enciende
    CycleShield,      // el resultado lleva en count el campo que queda
    Coolant,          // value: CoolantKind; index: 0 apaga, 1 enciende
    Dock,             // target; value: 1 = sin esperar al haz (pruebas)
    Undock,
    Disembark,
    Board,            // value: 1 = desde cualquier punto de la cubierta
    InstallModule,    // index: ranura; value: ShipModuleKind
    MoveModule,       // value: ranura de origen; index: ranura de destino
    ImpulseEngine,    // value: motor
    Blueprint,        // value: plano
    Missiles,         // value: ranura; index: cantidad (0 = hasta llenar); count: los fabricados
    PointDefense,     // value: puntos
    Continue,         // sigue tras perder la nave
    NextDialogue,
    ReplayTip,
    AnalysisUsed,
    CursorUsed,
    Cinematic,        // value: 0 o 1
    WalkAboard,       // levantarse y andar por dentro de la nave
    GiveCommand,      // el dueño cede el mando: value: CommandHolder; index: cual de los de a bordo (CrewAboard), desde 0
    AnswerCommand,    // value: 1 acepta el mando que le han ofrecido, 0 lo rechaza
    Eat,              // come en el comedor de su nave. value: 1 = desde cualquier punto (pruebas)
    Sleep,            // duerme en un camarote de su nave. value: 1 = desde cualquier punto (pruebas)
    FocusSilhouette,  // value: id de la anomalia cuya silueta se enfoca; -1 cancela el enfoque
    Count
};

struct ShipCommand {
    CommandType type = CommandType::Count;
    TargetRef target;
    int value = 0, index = 0;
    double amount = 0;
};

inline ShipCommand Order(CommandType type, int value = 0, int index = 0) { return {type, {}, value, index, 0.0}; }
inline ShipCommand Order(CommandType type, const TargetRef& target, int value = 0) { return {type, target, value, 0, 0.0}; }

// Lo que responde la sesion a una orden. why solo se rellena en las ordenes del taller.
struct CommandResult {
    bool ok = false;
    int count = 0;
    std::string why;
    explicit operator bool() const { return ok; }
};

// Adrift: una zona roja ha apagado la nave. Va a la deriva, a oscuras, hasta la pantalla final.
// Away: fuera del mundo mientras su jugador no esta conectado. Ni se mueve, ni se la ve, ni se le puede
// disparar; vuelve donde estaba cuando el jugador entra otra vez.
enum class GamePhase : int { Flying, Exploding, GameOver, Adrift, Away };

enum class RoutePhase : int { None, Aligning, Cruising, Rounding, Braking };

struct RouteReport {
    RoutePhase phase = RoutePhase::None;
    std::string target;
    double seconds = 0;   // reales hasta llegar, con la velocidad de ahora
    double distance = 0;  // km
};

struct OrbitReport {
    bool valid = false;
    bool locked = false;       // orbita asistida: no decae
    bool escaping = false;     // no esta ligada: se marcha
    std::string body;
    double periapsis = 0, apoapsis = 0;  // km de altura
    double period = 0;         // segundos simulados
};

struct CollisionWarning {
    std::string name;
    double seconds = 0;  // reales
    bool heat = false;
};

// Lo que manda en este punto: el cuerpo con cuya gravedad se vuela, y con el que se viaja.
struct LocalFrame {
    int body = -1;        // indice en World::bodies
    int belt = -1, family = -1;  // o un cumulo de asteroides
    double mu = 0;        // km3/s2
    double radius = 0;
    double reach = 0;     // km: hasta donde domina
    eps::Vec3d position, velocity;
};

// Lo que el ultimo barrido oyo de algo frio que no alcanzo a resolver: un rumbo y una distancia
// aproximados, mejores cuanto mas nivel tiene el escaner. En el paso de la estructura del tutorial
// es exacto y llega aunque el eco no alcance.
struct EchoHint {
    bool active = false;     // hay rumbo y distancia
    bool exact = false;      // sin error (lo garantiza el tutorial)
    int system = -1;
    eps::Vec3d offset;       // km: el punto estimado, desde el centro del sistema
    double distance = 0;     // km estimados desde donde se hizo el barrido
    double bearing = 0;      // grados, de 0 a 360, en el plano del sistema (desde +X hacia +Z)
    double elevation = 0;    // grados sobre ese plano
    double error = 0;        // km: radio de la zona donde puede estar
    int weak = 0;            // ecos de firma superior al nivel: solo dan "senal debil", sin rumbo
    int needTier = 0;        // el nivel que pide el mas fuerte de ellos
};

// Una silueta: algo frio y sin revelar dentro del alcance del escaner. No sale en los sensores ni en
// el radar: se adivina en pantalla, en su sitio, y hay que buscarla mirando alrededor. clarity va de 0
// (al borde del alcance) a 1 (de cerca); weak, si pide mas nivel de escaner del que hay.
struct Silhouette {
    int id = -1;             // la anomalia
    eps::Vec3d position;     // en el mundo
    double distance = 0;     // km
    double clarity = 0;
    double radius = 0;       // km: el tamano de lo que hay alli
    bool weak = false;
    int needTier = 0;        // el nivel que pide si es debil
};

// Orientacion de una camara que mira hacia forward (no hace falta que sea unitaria), sin alabeo:
// su +Z va hacia forward y su -Y queda lo mas cerca posible del arriba del mundo (-Y).
eps::Quatd CameraLooking(const eps::Vec3d& forward);

// La estacion mas cercana a menos de 3000 km, y la velocidad maxima que permite ahora.
struct ApproachInfo {
    std::string station;
    double distance = 0, top = 0;  // km, km/s
    bool zone = false;             // dentro de la zona de atraque
};

// Una zona del casco que se ha soltado: se aleja girando y se pierde.
struct LostPiece {
    int zone = 0;
    int piece = -1;           // >= 0: solo esa pieza del modelo; -1: la zona entera
    int model = -1;           // >= 0: es de una anomalia, con esa maqueta (AlienModel); -1: de la nave
    eps::Vec3d pivot;         // m, en el modelo: el centro de lo que se ha soltado
    eps::Vec3d absolute;      // km, sin restar el origen del mundo
    eps::Vec3d velocity;      // km/s
    eps::Quatd orientation;   // la de la nave al soltarse, mas lo que ha girado
    eps::Vec3d spinAxis{0, 1, 0};
    double spin = 0;          // rad/s
    double age = 0;           // segundos reales
};

// El ultimo impacto del jugador en una anomalia: lo sigue la camara del modo cinematica.
struct StrikeMark {
    int serial = 0;        // crece con cada impacto: asi se sabe que hay uno nuevo
    int anomaly = -1;      // id de la anomalia
    int zone = -1;
    eps::Vec3d point;      // m, en el modelo de la anomalia
    // Donde estaba el blanco la ultima vez que se vio: la toma sigue aunque acabe de estallar.
    eps::Vec3d target;     // km, sin restar el origen del mundo
    double yaw = 0;
    double size = 0.3;     // km: media diagonal de su modelo
};

// Un golpe que llego al casco sin que lo pararan los escudos. La sesion solo lo anota: el crater,
// los escombros y las vigas los calcula GameLayer, y solo con la calidad maxima.
struct HullHit {
    int id = 0;
    int zone = 0;
    eps::Vec3d from{0, 0, 1};  // unitaria, en el modelo: de donde llego
    double intensity = 0;      // parte del casco entero que se llevo
    bool blunt = false;        // un choque: abolla mas ancho y no perfora
    bool located = false;      // se sabe donde dio: la trayectoria del proyectil
    eps::Vec3d point;          // m, en el modelo, si located
    double time = 0;           // reloj de la burbuja en el golpe
    double age = 0;            // segundos reales desde el golpe
    eps::Vec3d absolute;       // km: centro de la nave entonces, sin restar el origen del mundo
    eps::Vec3d velocity;       // km/s de la nave entonces
    eps::Quatd orientation;    // de la nave entonces
};

// ---- El estado de una partida, repartido segun de quien es (docs/multijugador.md, apartado 1) ----
// Hoy hay una nave, un jugador y una burbuja; estan separados para que deje de ser asi.

// Una nave: lo que lleva, por donde va y lo que le pasa.
struct Vessel {
    int id = 1;  // estable: es como la nombran el guardado y, en red, las ordenes
    int bubble = 0;  // la burbuja en la que esta: indice en GameSession::bubbles_
    int settled = -1;  // el sistema dentro del que estaba al acabar el ultimo paso; -1: en espacio abierto
    ShipState ship;
    // Clase y cifras de ESTA nave (decision 12, fase 3a.6): casco, radio, bodega, maniobra... La sesion
    // guarda en rules_.ship las de serie, de las que parte cada nave nueva (RulesForClass).
    ShipRules rules;

    // Vuelo, ruta y orbita.
    std::optional<TargetRef> autopilot, orbiting, tracking;
    eps::Vec3d orbitOffset;
    eps::Vec3d orbitNormal{0, -1, 0};
    double orbitRate = 0;  // rad/s simulados; 0 = se queda quieta junto a su objetivo
    LocalFrame frame;
    RoutePhase routePhase = RoutePhase::None;
    double routeDistance = 0;
    bool fuelWarned = false;  // ya se aviso de que esta ruta no puede formar burbuja
    std::optional<CollisionWarning> warning;
    double exteriorFactor = 1.0;  // cuantas veces mas rapido pasa el tiempo fuera que a bordo
    double timeFocus = 1.0;       // la parte del tiempo normal que esta nave pide ahora; la burbuja usa la menor
    int nearestSystem = 0;
    bool inHeatZone = false;
    bool creative = false;

    // Quien manda (docs/diseno-mantenimiento-avatar.md, apartado 3): las mejoras de su ficha se aplican a la nave.
    std::string owner;         // el id del jugador dueño
    CommandHolder commander = CommandHolder::Owner;
    std::string delegate;      // con CommandHolder::Player, el jugador que lo lleva
    std::string commandOffer;  // a quien se le ha ofrecido y aun no ha contestado
    Subcaptain subcaptain;     // el NPC de esta nave: manda cuando no lo hace un jugador

    // Viveres (apartado 7): lo que come su personal, segun el reloj de a bordo.
    double supplies = 0;       // kt
    int suppliesWarned = 0;    // cuantos avisos de escasez lleva dados: no se guarda

    // Atraque.
    DockPhase dockPhase = DockPhase::None;
    int dockWanted = -1;       // estacion a la que atracar al acabar la ruta
    int undockGrace = -1;      // estacion recien soltada: no choca hasta que la nave salga de ella
    double dockedAge = 0;      // s reales atracada: el ducto se despliega en los primeros
    std::optional<ApproachInfo> approach;
    int homeStation = -1;      // la ultima estacion propia donde atraco: ahi reaparece si se pierde
    bool respawnPending = false;  // ha reaparecido en el sistema de su estacion y aun no ha podido atracar
    bool leashWarned = false;     // ya se le aviso de que no puede salir del sistema de la flota (fase 3a)
    double combatAge = 1.0e9;     // s reales desde la ultima vez que estuvo en combate (recibir o hacer fuego, un hostil a tiro)
    bool leaving = false;         // no le queda nadie conectado a bordo: saldra del mundo cuando lleve un rato sin combate

    // Danos, calor y perdida.
    int hitStreak = 0;
    double hitDamage = 0, hitShield = 0;
    double directedLoss = 0;     // casco perdido en este paso por golpes con direccion
    HullZones zoneHeat{};
    std::vector<HullHit> hullHits;
    int nextHit = 1;
    int failedZone = -1;
    eps::Vec3d driftVelocity;    // km/s reales de la nave apagada, para la cinematica
    double lastWarpCharge = 0;   // para calentar mientras se forma la burbuja
    double radiators = 1.0;
    bool ramming = false, ramWarned = false, overheatWarned = false;
    bool gasWarned = false;      // ya se aviso de que no queda gas para maniobrar
    GamePhase phase = GamePhase::Flying;
    double wreckAge = 0;
    eps::Vec3d wreckPosition;
    std::string lossReason;

    // Drones mineros.
    std::vector<MiningDrone> drones;
    std::optional<TargetRef> droneSite;
    Deposit droneDeposit;
    bool dronesFullWarned = false;
    int extractZ = 0;           // elemento elegido para la extraccion selectiva; 0 = a granel
    double droneYield = 0;      // fraccion x recuperacion del elegido en el sitio de los drones

    // Sensores, barrido y exploracion.
    std::vector<Contact> contacts;
    double scanProgress = -1.0;
    std::string lastScan;
    EchoHint echo;
    int echoTarget = -1;        // la anomalia de la pista: al revelarse, la pista se borra
    int scansDone = 0;          // cambia el error de la pista de un barrido a otro
    int silhouetteFocus = -1;       // la anomalia cuya silueta se esta enfocando, o -1
    double silhouetteProgress = 0;   // de 0 a 1: el enfoque dura ScannerRules::focusSeconds reales
    int interest = -1;          // el ultimo punto de interes declarado (id de anomalia)
    int interestCount = 0;      // sube con cada uno: la interfaz lo nota y lo fija como objetivo
    int exploring = -1;
};

// Los puestos de una nave con varios jugadores (fase 3b de docs/multijugador.md). Cada orden pide uno
// (SeatOf); quien va solo los ocupa todos. Un puesto libre lo puede ocupar cualquiera de a bordo.
enum class Seat : int {
    Pilot,        // motor, mando, rumbo, piloto automatico, orbita, atraque
    Tactical,     // armas y escudos
    Engineering,  // escaner, drones, estaciones, refrigerantes y taller
    Count
};
inline constexpr unsigned SeatBit(Seat seat) { return 1u << static_cast<int>(seat); }
inline constexpr unsigned kAllSeats = (1u << static_cast<int>(Seat::Count)) - 1u;
const char* Name(Seat seat);
Seat SeatOf(CommandType type);  // Seat::Count: no pide puesto (bajar a pie, el tutorial, la camara)

// Un jugador: lo que sabe, lo que le han dicho y su cuerpo cuando va a pie.
struct PlayerState {
    int vessel = 0;              // la nave en la que va: indice en la flota
    bool connected = true;       // false: se ha desconectado; su sitio le espera
    unsigned seats = kAllSeats;  // los puestos que ocupa en ella (bits de Seat)
    FootControls footInput;      // su mando de andar en este paso
    std::string id = "local";    // su archivo en la partida: jugadores/<id>.sav
    std::string name = "Piloto";
    Dialogue dialogue;
    bool analysisUsed = false, cursorUsed = false;
    int collected = 0;          // veces que se ha recogido de una estacion
    std::deque<std::string> log;
    std::vector<char> known;    // uno por sistema
    std::vector<char> visited;  // donde la nave ha estado de verdad
    std::set<std::uint64_t> scanned;
    int kills = 0;
    bool onFoot = false, firstPerson = false;
    // Su apartamento en el anillo: el ventanal rotor1_anillo_ventana_jugador_N del modelo (N = indice + 1). Con la
    // luz encendida y la persiana abierta brilla por fuera mas que los vecinos; si no, se ve apagado.
    bool apartmentLight = false, apartmentBlindOpen = true;
    // A pie dentro de su propia nave (la cubierta interior de su clase, InteriorOf) y no en la estacion.
    // Se puede ir por dentro con la nave volando: no la retiene ni frena el tiempo.
    bool aboard = false;
    // En el anillo (dentro de la nave): bajo por el elevador del recorrido, anda por el vestibulo y su apartamento.
    // Su avatar va entonces en los ejes del anillo (MakeRingDeck), no en los de la cubierta.
    bool inRing = false;
    eps::HumanoidState avatar;
    // Sentado en un puesto del puente (indice en DeckPlan::stations), relevando a su tripulante; -1, de pie. Sentado no
    // anda: mira alrededor y E le levanta.
    int station = -1;
    AvatarLook look;            // como se le ve a pie (Avatar.h): lo elige el jugador
    CrewSheet sheet;            // sus cuatro estadisticas; empiezan a cero (Crew.h)
    Needs needs;                // nutricion y descanso (Needs.h); empiezan llenas
    Activity activity = Activity::None;
    double activityLeft = 0;    // s para acabar de comer o de dormir
    // Los avisos: hasta que marca se ha avisado de cada barra y cuanto hace del ultimo. No se guardan.
    std::array<NeedLevel, kNeedCount> warned{};
    std::array<double, kNeedCount> remind{};
    StrikeMark lastStrike;
    double strikeAge = 1e9;     // s reales desde su ultimo impacto en una anomalia
    bool cinematic = false;
};

// Lo que existe aunque no haya nadie mirando.
struct WorldState {
    WorldState(const Balance& rules, std::uint32_t s, GameModeId m) : seed(s), mode(m), stations(rules.stations), timeScale(rules.world.timeScale) {}
    std::uint32_t seed;
    GameModeId mode;
    StationNetwork stations;
    std::vector<Anomaly> anomalies;
    SpeciesState species;
    double timeScale = 60.0;
};

// Una zona simulada: su reloj y lo que vuela o flota en ella.
struct Bubble {
    explicit Bubble(std::uint32_t seed) : rng(seed), stationRng(seed ^ 0x51ED270Bu), fx(seed ^ 0x9E3779B9u) {}
    // Su mundo cargado: cada burbuja tiene su motor, con su origen flotante y sus sistemas. La primera
    // usa el que recibio la sesion; las demas, uno propio (owned) que hace la fabrica de motores.
    eps::Engine* engine = nullptr;
    std::unique_ptr<eps::Engine> owned;
    bool active = true;   // false: vacia, con su motor guardado para la siguiente que haga falta
    int system = -1;      // con dos naves o mas, el sistema donde estan: la que salga de el se lleva otra burbuja
    double simTime = 0;
    double timeFocus = 1.0;
    int steps = 0;
    std::vector<Projectile> projectiles;
    std::vector<ImpactFlash> impacts;
    std::vector<LostPiece> lostPieces;
    // Las naves que han muerto aqui hace poco (ShipWreck.h): solo para dibujar como se rompen.
    std::vector<Wreck> wrecks;
    int nextWreck = 1;
    std::map<std::uint32_t, std::vector<eps::AsteroidRock>> rocks;
    std::vector<int> pins;
    // Dos generadores: rng decide lo que cuenta (punteria, zona del impacto, defensa puntual, anomalias)
    // y solo lo usara el servidor; fx es para lo que solo se ve (como giran los trozos, por donde pasea
    // la tripulacion) y cada cliente tendra el suyo. Gastar de fx no cambia la partida.
    std::mt19937 rng;
    std::mt19937 stationRng;  // la punteria y las recargas del combate de estaciones: aparte, para no mover la de las naves
    std::mt19937 fx;
    // La cubierta de la estacion donde hay alguien a pie.
    DeckPlan deck;
    StationKind deckKind = StationKind::Main;
    std::vector<Person> crew;
};

// ---- Lo que el servidor le manda a un jugador (fase 5 de docs/multijugador.md) ----
// Un jugador, tal como viaja: como PlayerState, pero con el id de su nave y el estado del tutorial en
// lugar del tutorial entero.
struct PlayerWire {
    std::string id, name;
    int vesselId = 0;
    unsigned seats = 0;
    Dialogue::State dialogue;
    bool analysisUsed = false, cursorUsed = false;
    int collected = 0, kills = 0;
    std::deque<std::string> log;
    std::vector<char> known, visited;
    std::set<std::uint64_t> scanned;
    bool onFoot = false, aboard = false, inRing = false;
    eps::HumanoidState avatar;
    AvatarLook look;
    CrewSheet sheet;
    Needs needs;
    Activity activity = Activity::None;
    double activityLeft = 0;
    bool apartmentLight = false, apartmentBlindOpen = true;
    bool connected = true;
    StrikeMark lastStrike;
    double strikeAge = 1e9;
    bool cinematic = false;
};

// La instantanea: todo lo que un jugador puede ver ahora, que es el mundo y su burbuja. Las naves y los
// jugadores de otras burbujas no van. Las posiciones son las del mundo del servidor, con su origen.
struct SnapshotData {
    std::uint32_t seed = 0;
    GameModeId mode = GameModeId::Normal;
    double timeScale = 60.0;
    eps::Vec3d origin;  // el origen flotante del mundo del servidor para esta burbuja
    double simTime = 0, timeFocus = 1.0;
    int steps = 0;
    std::vector<Projectile> projectiles;
    std::vector<ImpactFlash> impacts;
    std::vector<LostPiece> lostPieces;
    std::vector<Wreck> wrecks;
    StationKind deckKind = StationKind::Main;
    std::vector<Person> crew;
    std::vector<Station> stations;
    int nextStation = 1;
    std::vector<Anomaly> anomalies;
    SpeciesState species;
    std::vector<Vessel> vessels;
    std::vector<PlayerWire> players;
    int me = 0;  // quien la recibe: indice en players
};

class GameSession {
public:
    GameSession(eps::Engine& engine, const Balance& rules, std::uint32_t seed = 20261105, GameModeId mode = GameModeId::Normal);

    // Avanza la partida. Llama a Engine::Advance: el juego no debe llamarlo por su cuenta.
    void Step(double realSeconds, const ShipControls& controls, float focalPixels = 800.0f);
    // Con varias naves: un mando por nave, en el orden de la flota (las que falten, sin mando). El de
    // arriba le da el suyo a la nave del foco.
    void StepAll(double realSeconds, const std::vector<ShipControls>& controls, float focalPixels = 800.0f);
    // Y con varios jugadores: un mando por jugador, en su orden. La nave obedece el de quien ocupa el
    // puesto de piloto; cada uno anda a pie con el suyo.
    void StepPlayers(double realSeconds, const std::vector<ShipControls>& controls, float focalPixels = 800.0f);

    // ---- Flota (fase 3a de docs/multijugador.md): varias naves en el mismo mundo ----
    // Todo lo demas de esta clase (Ship(), Apply(), Contacts(), Route()...) habla de UNA nave: la del
    // foco, que es la que se mira y se maneja desde fuera. SetFocus cambia cual es.
    int VesselCount() const { return static_cast<int>(fleet_.size()); }
    // ---- Burbujas (fase 4): las naves que no estan en el mismo sistema van cada una con su mundo ----
    // Para que una nave pueda salir del sistema donde hay otras, la sesion necesita poder crear mas
    // motores: una funcion que devuelva uno nuevo, igual que el que recibio. Sin ella sigue el limite de
    // la fase 3a (ninguna nave sale del sistema mientras haya varias).
    void SetEngineFactory(std::function<std::unique_ptr<eps::Engine>()> factory) { engineFactory_ = std::move(factory); }
    int BubbleCount() const;                             // las que tienen alguna nave
    int BubbleOf(int vessel) const { return fleet_[static_cast<std::size_t>(vessel)].bubble; }
    double ClockOf(int vessel) const { return bubbles_[static_cast<std::size_t>(BubbleOf(vessel))].simTime; }
    double WorldTime() const;                            // la fecha del mundo: el reloj mas adelantado
    eps::Engine& ViewEngine() { return *engine_; }       // el motor de la burbuja del foco: el que hay que dibujar
    int Focus() const { return focus_; }
    bool SetFocus(int index);
    int VesselId() const { return vessel_->id; }
    const Vessel& VesselAt(int index) const { return fleet_[static_cast<std::size_t>(index)]; }
    const PlayerState& PlayerAt(int index) const { return players_[static_cast<std::size_t>(index)]; }
    void SetApartment(int player, bool light, bool blindOpen) {
        PlayerState& p = players_[static_cast<std::size_t>(player)];
        p.apartmentLight = light;
        p.apartmentBlindOpen = blindOpen;
    }
    // Las puertas de acero de los ventanales del anillo (parachoques): cerradas mientras la nave del foco
    // esta en combate; la consola las puede forzar para pruebas.
    bool WindowShuttersClosed() const { return shutterTest_ || InCombat(IndexOf(*vessel_)); }
    void SetShutterTest(bool closed) { shutterTest_ = closed; }

    // ---- Tripulacion (fase 3b): varios jugadores en la misma nave ----
    // El jugador del foco es el que mira y maneja desde fuera: suyos son Log(), el tutorial, el cuerpo a
    // pie y las ordenes de Apply(). SetFocus(nave) pasa a quien la pilota.
    int PlayerCount() const { return static_cast<int>(players_.size()); }
    int FocusPlayer() const { return focusPlayer_; }
    bool SetFocusPlayer(int player);
    // Otro jugador en una nave (0 = la del foco). Con dos, el primero pilota y el segundo lleva lo demas.
    // Devuelve su indice, o -1 si la nave no existe.
    int AddPlayer(const std::string& name = "", int vesselId = 0);
    bool TakeSeat(int player, Seat seat);   // solo si esta libre
    bool LeaveSeat(int player, Seat seat);
    int SeatHolder(Seat seat) const { return HolderOf(pilot_->vessel, seat); }  // en la nave del foco; -1 = libre
    // La orden de un jugador concreto: se cumple solo si ocupa el puesto que pide.
    CommandResult ApplyAs(int player, const ShipCommand& command);
    int IndexOfVessel(int id) const { return IndexOfId(id); }  // -1 si no existe
    // Una nave mas, a km del costado de la del foco, parada, con su jugador. Devuelve su id. Mientras
    // haya varias, ninguna puede salir del sistema donde estan (limite provisional hasta las burbujas).
    // classId < 0: la clase de serie. Con clase, la nave sale con sus cifras (RulesForClass) y el diseno de serie.
    int AddVessel(double km = 20.0, int classId = -1, int variant = 0);
    // Una orden para una nave concreta, por su id.
    CommandResult ApplyTo(int vesselId, const ShipCommand& command);
    GameSession(const GameSession&) = delete;  // guarda punteros a sus propias naves
    GameSession& operator=(const GameSession&) = delete;

    // Como Step, pero a paso fijo: acumula el tiempo real y da los pasos enteros de kFixedStep que
    // quepan (ninguno si aun no llega). Asi la partida no depende de los fotogramas por segundo, y es
    // como avanzara el servidor. Los giros que lleguen entre dos pasos se suman y no se pierden.
    // Devuelve los pasos dados.
    static constexpr double kFixedStep = 1.0 / 60.0;
    int StepFixed(double realSeconds, const ShipControls& controls, float focalPixels = 800.0f);

    // ---- Servidor y cliente (fase 5) ----
    // El servidor saca de su sesion lo que ve cada jugador; el cliente lo aplica a la suya, que es una
    // REPLICA: no simula nada. En una replica, Apply() y Step() no tocan la partida: mandan la orden y el
    // mando por donde diga SetRemote, y Step solo mantiene cargado el mundo alrededor de la nave.
    SnapshotData MakeSnapshot(int player) const;
    void ApplySnapshot(const SnapshotData& data);
    // En una replica, mueve el mundo (orbitas, origen) con la ultima instantanea ya aplicada. Se llama
    // despues de recibirla: si el mundo avanzase antes, la nave saldria de un paso y los planetas de
    // otro, y lo rapido (los planetas junto al sol) temblaria. Gasta el tiempo real que Step ha guardado.
    void PresentReplica(float focalPixels);
    struct Remote {
        std::function<void(const ShipCommand&)> command;
        std::function<void(const ShipControls&)> controls;
    };
    void SetRemote(Remote remote) {
        remote_ = std::move(remote);
        replica_ = true;
    }
    bool Replica() const { return replica_; }
    // Un jugador se desconecta o vuelve (el servidor). Al irse deja libres sus puestos. Si no queda nadie
    // conectado a bordo, la nave se queda parada y sale del mundo cuando lleve WorldRules::logoutCalm
    // segundos sin combate; hasta entonces sigue siendo vulnerable, para que desconectarse en mitad de un
    // combate no salve a nadie. Al volver, la nave reaparece donde estaba.
    void PlayerLeft(int player);
    void PlayerBack(int player);
    bool InCombat(int vessel) const;  // ha estado en combate hace menos de logoutCalm
    bool FocusInCombat() const { return InCombat(IndexOf(*vessel_)); }  // lo mismo, para la nave del foco (la musica)
    // Lo que un jugador guardo (su archivo de la partida) pasa a ese jugador: nombre, lo que conoce, su
    // tutorial y sus cuentas. No toca en que nave va.
    void RestorePlayer(int player, const PlayerSave& saved);
    // Un mundo guardado sin nadie dentro, para un servidor: todas las naves quedan fuera hasta que entre
    // su jugador.
    bool RestoreWorld(const WorldSave& world, std::string* error = nullptr);
    // El identificador y el nombre de un jugador cualquiera (el servidor, al entrar uno nuevo).
    void NamePlayer(int player, const std::string& id, const std::string& name) {
        Rename(player, SafePlayerId(id));
        players_[static_cast<std::size_t>(player)].name = name;
    }
    std::uint32_t Seed() const { return world_.seed; }

    // ---- Ficha y mando (docs/diseno-mantenimiento-avatar.md, apartado 3) ----
    // Quien lleva el mando de una nave: el jugador (su indice) o -1, el sub capitan NPC. Lo lleva su dueño
    // si va a bordo y conectado, o aquel a quien se lo haya cedido; si no, el sub capitan.
    int CommanderOf(int vessel) const;
    CrewBonus VesselBonus(int vessel) const;  // lo que su mando le suma a la nave
    // Los otros jugadores conectados a bordo, a quienes el dueño puede ceder el mando (indices en orden).
    std::vector<int> CrewAboard(int vessel) const;
    int PlayerById(const std::string& id) const;  // -1 si no esta en la partida
    bool OwnsVessel(int player, int vessel) const { return players_[static_cast<std::size_t>(player)].id == fleet_[static_cast<std::size_t>(vessel)].owner; }
    // La ficha de un jugador o la del sub capitan de una nave. Por ahora solo las cambian la consola y las pruebas.
    void SetSheet(int player, const CrewSheet& sheet) { players_[static_cast<std::size_t>(player)].sheet = sheet; }
    void SetSubcaptainSheet(int vessel, const CrewSheet& sheet) { fleet_[static_cast<std::size_t>(vessel)].subcaptain.sheet = sheet; }

    // ---- Nutricion, descanso y viveres (mismo documento, apartados 4 y 7) ----
    Condition ConditionOfPlayer(int player) const { return ConditionOf(players_[static_cast<std::size_t>(player)].needs, rules_.needs); }
    // El sitio para comer o dormir que el jugador del foco tiene a mano dentro de su nave, o nullptr.
    const DeckSpot* NearSpot() const;
    // E ante un elevador residencial del recorrido (Recorrido.h) lo pide; el juego lo recoge una vez y lleva al
    // jugador al vestibulo del anillo, ante su apartamento.
    // En el anillo (bajo por el elevador del recorrido): la vista es la del apartamento, con el ojo en el avatar.
    bool InRing() const { return pilot_->onFoot && pilot_->aboard && pilot_->inRing; }
    // Si el jugador del foco puede comer o dormir ahora, esté donde esté dentro de la nave; si no, why dice por que.
    bool CanEat(std::string* why = nullptr) const;
    bool CanSleep(std::string* why = nullptr) const;
    // Por ahora solo las cambian la consola y las pruebas.
    void SetNeeds(int player, const Needs& needs) { players_[static_cast<std::size_t>(player)].needs = needs; }
    void SetSupplies(int vessel, double kilotonnes) { fleet_[static_cast<std::size_t>(vessel)].supplies = std::max(kilotonnes, 0.0); }

    // Ejecuta una orden del jugador. Es la unica puerta por la que la interfaz y la consola cambian
    // la partida; los metodos de abajo siguen ahi para las pruebas y para la propia sesion.
    CommandResult Apply(const ShipCommand& command);

    void SetMode(GameModeId mode) { world_.mode = mode; }
    GameModeId Mode() const { return world_.mode; }

    // Motor.
    bool SetDrive(DriveMode mode);
    void SetThrottle(double value);

    // Piloto automatico: orienta, acelera, frena y se queda en orbita del objetivo.
    bool SetAutopilot(const TargetRef& target);
    void CancelAutopilot();
    const std::optional<TargetRef>& Autopilot() const { return vessel_->autopilot; }
    const std::optional<TargetRef>& Orbiting() const { return vessel_->orbiting; }

    // Acciones sobre el objetivo. Devuelven false y dejan el motivo en los mensajes.
    bool DeployPower(const TargetRef& target);
    // Recoge de una central, entrega material a la origami o explora una estructura.
    bool Interact(const TargetRef& target);
    bool UpgradeStation(int id, ModuleKind module);

    // Estacion origami: se suelta de las bodegas donde esta la nave, dentro de un sistema, con la
    // nave casi parada. Se abre alrededor de la nave, se aparta hacia popa y saca los brazos.
    bool DeployShipyard();
    bool CanDeployShipyard(std::string* why = nullptr) const;
    // Segundos reales que dura todo el despliegue, y como esta una origami en el instante age:
    // ring de 0 a 1 es la apertura del anillo; slide, lo que se ha apartado; arms, los brazos.
    struct ShipyardPhase { double ring = 0, slide = 0, arms = 0; };
    static ShipyardPhase ShipyardDeploy(double age);
    // Donde estaba la nave al soltarla: ahi se queda el andamio de transporte, que se desecha.
    eps::Vec3d ShipyardLaunchPosition(const Station& s) const;
    static constexpr double kShipyardOpenSeconds = 9.0, kShipyardSlideSeconds = 12.0, kShipyardArmsSeconds = 6.0;

    // Drones mineros: a un planeta o un campo analizado y a su alcance. Repiten viajes hasta que se
    // recogen, la nave se aleja demasiado o enciende algo mas que el impulso.
    bool DeployDrones(const TargetRef& target);
    void RecallDrones();
    const std::vector<MiningDrone>& Drones() const { return vessel_->drones; }
    const std::optional<TargetRef>& DroneSite() const { return vessel_->droneSite; }
    int DronesOut() const;
    // Extraccion selectiva: el elemento (1 a 118) que sacan los drones al volver a cargar; 0 = a
    // granel. Se elige en la ventana de analisis. Lo extraido va al inventario de elementos, en kg.
    void SetExtractElement(int z);
    int ExtractElement() const { return vessel_->extractZ; }
    // Los 118 elementos de un astro analizado (con la semilla del astro), o nada si no se conoce.
    std::optional<eps::astro::PeriodicShares> ElementSharesOf(const TargetRef& target) const;
    // kt/h de ese elemento por dron en ese astro: ritmo x riqueza x fraccion x recuperacion. 0 si no se mina.
    double ElementYieldRate(const TargetRef& target, int z) const;
    // Donde esta la bahia de un dron, en el mundo (km), y hacia donde mira.
    eps::Vec3d DroneBayPosition(int slot) const;
    eps::Vec3d DroneBayNormal(int slot) const;
    // Donde trabajan, en el mundo: la superficie del planeta del lado de la nave, o el cumulo.
    std::optional<eps::Vec3d> DroneWorkPoint() const;

    // Combate. Se dispara contra una nave o un bastion fijado como objetivo. El computador de
    // punteria resuelve el tiro con la gravedad de los astros que conoce; el canon espinal sale por
    // donde mira el casco, asi que hay que girar hasta la solucion antes de disparar.
    bool Fire(WeaponKind kind, const TargetRef& target);
    int FireAll(const TargetRef& target);       // todo lo que este listo; devuelve cuantas armas
    std::optional<FiringSolution> Solution(const TargetRef& target, WeaponKind kind) const;
    bool AimAtSolution(const TargetRef& target, WeaponKind kind);  // apunta el rumbo a la solucion
    const std::vector<Projectile>& Projectiles() const { return bubble_->projectiles; }
    const std::vector<ImpactFlash>& Impacts() const { return bubble_->impacts; }
    double WeaponRange(WeaponKind kind) const;
    bool WeaponReady(WeaponKind kind) const;     // alguna de esa familia ha recargado
    double WeaponCooldown(WeaponKind kind) const;  // segundos simulados hasta la primera que recargue
    int WeaponTier(WeaponKind kind) const;

    // El rumbo sigue la solucion del canon espinal hasta que el raton lo mueva o el blanco desaparezca.
    void TrackTarget(const TargetRef& target);
    void StopTracking() { vessel_->tracking.reset(); }
    const std::optional<TargetRef>& Tracking() const { return vessel_->tracking; }
    double ShipRadius() const { return vessel_->rules.radius; }
    // Las cifras y el diseno de la nave en curso (la del foco, fuera de Step).
    const ShipRules& ShipSpec() const { return vessel_->rules; }
    eps::Vec3d ShipVelocity() const;             // en el mundo
    std::vector<GravitySource> GravitySources() const;  // astros que tiran de los proyectiles aqui
    int Kills() const { return pilot_->kills; }

    // Escudos y calor (Defense.h). Solo un campo encendido a la vez; los conos van siempre puestos.
    bool SetShield(ShieldKind kind);            // elige el campo y lo enciende; false si no se tiene
    void SetShieldOn(bool on);
    ShieldKind CycleShield();                   // siguiente campo que se tenga; tras el ultimo, apagado
    bool FieldActive() const;                   // encendido, con energia, con polvo y sin sobrecalentar
    bool Overheated() const;
    void SetCoolant(CoolantKind kind, bool on);
    double RadiatorEfficiency() const { return vessel_->radiators; }  // 0 junto a una estrella, 1 lejos
    bool Ramming() const { return vessel_->ramming; }   // en curvatura, con la presion de ariete encima

    // Atraque en estaciones propias. Si esta lejos, primero va la ruta. Un haz guia los ultimos km:
    // no hay rebotes ni forma de pasarse. Al dar mando, o con Undock, la nave se suelta.
    bool Dock(const TargetRef& target, bool instant = false);
    void Undock();
    DockPhase Docking() const { return vessel_->dockPhase; }
    bool Docked() const { return vessel_->dockPhase == DockPhase::Docked; }
    // La estacion mas cercana a menos de 3000 km, y la velocidad maxima que permite ahora.
    using ApproachInfo = game::ApproachInfo;
    const std::optional<ApproachInfo>& Approach() const { return vessel_->approach; }
    const Station* DockedStation() const;

    // A pie, en la cubierta de la estacion donde esta atracada.
    bool Disembark();
    bool Board(bool anywhere = false);
    bool OnFoot() const { return pilot_->onFoot; }
    bool CanBoard() const;
    const eps::HumanoidState& Player() const { return pilot_->avatar; }
    eps::HumanoidState& Player() { return pilot_->avatar; }  // para las pruebas (comando «pisar»)
    const eps::HumanoidRules& PersonRules() const { return body_; }
    const std::vector<Person>& Crew() const { return bubble_->crew; }
    // La cubierta que pisa el jugador del foco: el interior de su nave o la de la estacion.
    const DeckPlan& Deck() const { return pilot_->aboard ? (pilot_->inRing ? RingDeck() : InteriorOf(IndexOf(*vessel_))) : bubble_->deck; }

    // Por dentro de la nave: levantarse de los mandos y andar por su interior, tambien en vuelo. La nave
    // sigue con lo que llevaba (rumbo, piloto automatico); nadie la gira mientras el piloto no vuelva a
    // su consola. Con E junto a una consola se ocupa su puesto (la de pilotaje devuelve a los mandos);
    // junto a la esclusa, con la nave atracada, se baja a la estacion.
    bool WalkAboard();
    bool Aboard() const { return pilot_->onFoot && pilot_->aboard; }
    const DeckPlan& InteriorOf(int vessel) const;
    const DeckConsole* NearConsole() const;  // la del jugador del foco, a mano
    // El puesto con silla del puente que el jugador del foco tiene a mano para relevar a su tripulante (-1, ninguno), y
    // en el que esta sentado (-1, de pie).
    int NearStation() const;
    int SeatedStation() const { return pilot_->station; }
    bool NearAirlock() const;                // en la nave: junto a la esclusa y atracada

    // El aspecto de cada jugador. Lo pone el servidor con lo que dice el cliente (saludo o mensaje Look).
    void SetLook(int player, const AvatarLook& look);
    const AvatarLook& Look() const { return pilot_->look; }
    StationKind DeckKind() const { return bubble_->deckKind; }
    eps::Vec3d DeckOrigin() const { return vessel_->ship.position; }  // km: la cubierta va donde esta la nave
    // Giro de la cubierta en el mundo. A bordo va con la nave (su proa, +Z, es la -Z de la cubierta),
    // asi que por las ventanas se ve lo que la nave tiene delante y a los lados. En una estacion, ninguno.
    eps::Quatd DeckRotation() const { return Aboard() ? ShipDeckRotation() : eps::Quatd{}; }
    // Un punto de la cubierta (m) en el mundo (km).
    eps::Vec3d DeckPoint(const eps::Vec3d& metres) const { return (Aboard() ? ShipDeckOrigin() : DeckOrigin()) + DeckRotation().ToMatrix().TransformDirection(DeckToWorld(metres)); }
    // Lo mismo para el interior de la nave aunque no se ande por el: la vista desde la silla del capitan.
    eps::Quatd ShipDeckRotation() const { return vessel_->ship.orientation * eps::Quatd::FromAxisAngle({0, 1, 0}, 3.14159265358979); }
    // El origen de la cubierta de la nave (km): no es el de la nave sino el del puente, que esta tras el ventanal
    // (DeckPlan::origin). Lo que se dibuje con el giro de la cubierta de la nave parte de aqui.
    eps::Vec3d ShipDeckOrigin() const { return DeckOrigin() + ShipDeckRotation().ToMatrix().TransformDirection(DeckToWorld(ShipInterior().origin)); }
    eps::Vec3d ShipDeckPoint(const eps::Vec3d& metres) const { return ShipDeckOrigin() + ShipDeckRotation().ToMatrix().TransformDirection(DeckToWorld(metres)); }
    const DeckPlan& ShipInterior() const { return InteriorOf(IndexOf(*vessel_)); }
    bool FirstPerson() const { return pilot_->firstPerson; }
    void ToggleFootView() { pilot_->firstPerson = !pilot_->firstPerson; }

    // Escaner: gasta mucha energia, exige la nave parada y encuentra lo que alcance su nivel.
    bool StartScan();
    void CancelScan();
    bool Scanning() const { return vessel_->scanProgress >= 0.0; }
    double ScanProgress() const { return vessel_->scanProgress; }
    double ScanRange() const;
    // Radar pasivo: km a los que se notan las naves, estructuras y anomalias, y a los que se notan los
    // cuerpos grandes como eco de masa. Los dos dependen de la niebla; el segundo, ademas, del escaner.
    double PassiveRange() const;
    double PassiveBodyRange() const;
    double EchoRange() const;    // hasta donde oye el eco de lo frio: ScannerRules::echoFactor veces el alcance
    const std::string& LastScan() const { return vessel_->lastScan; }
    const EchoHint& Echo() const { return vessel_->echo; }
    std::optional<eps::Vec3d> EchoPosition() const;  // el punto estimado, en el mundo; nada sin pista
    bool EchoGuaranteed() const;  // el tutorial esta en el paso de la estructura: pista exacta
    // Radar manual: lo frio dentro del alcance se ve como silueta. Un clic encima la enfoca (gasta
    // focusEnergy y dura focusSeconds reales, sin parar la nave) y, al terminar, la declara punto de
    // interes: queda revelada, sale en los sensores y la interfaz la fija como objetivo.
    std::vector<Silhouette> Silhouettes() const;
    bool StartSilhouetteFocus(int anomalyId);
    void CancelSilhouetteFocus();
    bool SilhouetteFocusing() const { return vessel_->silhouetteFocus >= 0; }
    int SilhouetteFocusTarget() const { return vessel_->silhouetteFocus; }
    double SilhouetteFocusProgress() const { return vessel_->silhouetteProgress; }
    std::optional<eps::Vec3d> SilhouetteFocusPosition() const;  // donde esta lo que se enfoca; nada sin enfoque
    int Interest() const { return vessel_->interest; }
    int InterestCount() const { return vessel_->interestCount; }

    // Perder la nave.
    GamePhase Phase() const { return vessel_->phase; }
    double WreckAge() const { return vessel_->wreckAge; }
    const eps::Vec3d& WreckPosition() const { return vessel_->wreckPosition; }
    void SaveCheckpoint(const std::string& reason);  // avisa y pide guardar la partida; no hay vuelta atras
    // La nave reaparece reparada en la ultima estacion propia donde atraco (o en el punto de partida),
    // con la bodega que deje el modo; el mundo sigue como esta. En modo realista, todo a cero.
    void ContinueAfterDefeat();

    // Partidas guardadas. Si la nave acaba de perderse, se guarda como esta, con una marca: al cargar, reaparece.
    // Quien juega: su identificador (el nombre de su archivo en la partida) y como se llama.
    void SetPlayer(const std::string& id, const std::string& name) {
        Rename(static_cast<int>(IndexOfPlayer(*pilot_)), SafePlayerId(id));
        pilot_->name = name;
    }
    const std::string& PlayerId() const { return pilot_->id; }
    // El mundo con sus naves y lo de este jugador (SaveGame.h).
    SaveData Snapshot() const;
    PlayerSave SnapshotPlayer(int index) const;  // lo del jugador de esa nave (indice en la flota)
    bool Restore(const SaveData& data, std::string* error = nullptr);
    bool TakeSaveRequest();      // hay algo nuevo que guardar: ha pasado un punto de control
    bool TakeSaveDeletion();     // modo realista: la partida se ha perdido para siempre
    void Announce(const std::string& text) { Say(text, Audience::Player); }

    // Solo se conocen los sistemas alcanzados por un barrido o visitados.
    bool KnownSystem(int system) const;
    int KnownSystems() const;
    bool Visited(int system) const;
    int VisitedSystems() const;
    std::string SystemName(int system) const;

    // Lo que se sabe de un sistema, en orden: estrellas, planetas con sus lunas, campos, anomalias
    // vistas y estaciones propias. No necesita tener el sistema cargado.
    std::vector<AtlasRow> AtlasRows(int system) const;

    // Un astro no se conoce hasta analizarlo: nombre, recursos y estadisticas salen del barrido.
    bool Scanned(const TargetRef& target) const;
    int ScannedCount() const { return static_cast<int>(pilot_->scanned.size()); }
    void MarkScanned(int system);  // para pruebas y comandos
    void MarkKnown(int system);    // localiza un sistema y analiza todo lo que tiene

    // Modo creativo, desde la consola: nave invulnerable, energia, antimateria y materiales sin fin,
    // todos los motores y niveles, y todos los sistemas localizados. No se guarda.
    void SetCreative(bool on);
    bool Creative() const { return vessel_->creative; }
    // Crea una anomalia a km de la nave, delante de ella. Devuelve su id, o -1.
    // level: nivel de estacion (1 a 6; 6 es el planeta coraza, 0 lo elige su id). shipClass: clase de
    // la nave (-1, la que le toque por su id), en su variante normal.
    int SpawnAnomaly(AnomalyKind kind, Stance stance, double km, int level = 0, int shipClass = -1);
    // Alerta de la especie por sistema, rendicion temporal y revancha (fase F).
    const SpeciesState& Species() const { return world_.species; }
    SpeciesState& Species() { return world_.species; }
    double SystemAlert(int system) const;
    bool Surrender() const { return Surrendered(world_.species, bubble_->simTime); }
    void MarkAnalysisUsed() { pilot_->analysisUsed = true; }
    bool AnalysisUsed() const { return pilot_->analysisUsed; }

    // Parte del tiempo normal que corre ahora: se frena en los momentos criticos.
    double TimeFocus() const { return bubble_->timeFocus; }

    // Atencion: mueve la nave directamente. Es para pruebas y capturas.
    bool JumpTo(const TargetRef& target, double distance);

    std::optional<TargetInfo> Resolve(const TargetRef& target) const;
    bool InRange(const TargetRef& target, double range) const;
    double Visibility() const;  // km; depende de lo espesa que este la nebulosa aqui
    float NebulaTone() const;   // de 0 a 1: punto de la paleta de la nebulosa en esta zona

    const ShipState& Ship() const { return vessel_->ship; }
    ShipState& Ship() { return vessel_->ship; }
    const StationNetwork& Stations() const { return world_.stations; }
    StationNetwork& Stations() { return world_.stations; }
    const std::vector<Anomaly>& Anomalies() const { return world_.anomalies; }
    std::vector<Anomaly>& Anomalies() { return world_.anomalies; }
    const std::vector<Contact>& Contacts() const { return vessel_->contacts; }
    const std::deque<std::string>& Log() const { return pilot_->log; }
    const Balance& Rules() const { return rules_; }
    double SimTime() const { return bubble_->simTime; }
    double& TimeScale() { return world_.timeScale; }
    int NearestSystem() const { return vessel_->nearestSystem; }
    bool InHeatZone() const { return vessel_->inHeatZone; }
    bool Exploring() const { return vessel_->exploring >= 0; }

    // Tiempo: cuantas veces mas rapido pasa fuera que a bordo, por velocidad y por gravedad.
    double ExteriorFactor() const { return vessel_->exteriorFactor; }

    // Vuelo. Espacio frena y mantiene la nave quieta. En orbita no hace falta motor.
    void HoldPosition();
    bool CanScan() const;
    bool EnterOrbitHere();                        // circulariza alrededor de lo que domina aqui
    std::string DominantName() const;             // vacio = espacio abierto
    RouteReport Route() const;
    OrbitReport OrbitNow() const;
    const std::optional<CollisionWarning>& Warning() const { return vessel_->warning; }
    std::vector<eps::Vec3d> PredictedPath() const;  // lo que va a recorrer, para dibujarlo
    const std::string& LossReason() const { return vessel_->lossReason; }
    eps::World& GetWorld() { return engine_->GetWorld(); }
    const eps::World& GetWorld() const { return engine_->GetWorld(); }

    Dialogue& Conversation() { return pilot_->dialogue; }
    const Dialogue& Conversation() const { return pilot_->dialogue; }
    void MarkCursorUsed() { pilot_->cursorUsed = true; }
    bool CursorUsed() const { return pilot_->cursorUsed; }
    int Collected() const { return pilot_->collected; }      // veces que se ha recogido de una estacion
    int RevealedStructures() const;

    eps::Vec3d StationPosition(const Station& s) const;  // km; solo vale con su sistema cargado
    bool StationVisible(const Station& s) const;
    eps::Quatd StationRotation(const Station& s) const;  // la central mira a su estrella
    static double StationRadius(StationKind kind);       // km: la esfera que la envuelve
    // La escotilla de atraque, en el mundo: donde esta y hacia donde mira. La proa se arrima a ella.
    struct DockPort { eps::Vec3d position, normal; };
    DockPort Port(const Station& s) const;
    // Atracada, la nave va de costado: su compuerta de estribor mira a la escotilla.
    eps::Quatd DockAttitude(const Station& s) const;
    // El ducto origami que une la compuerta de la nave con la escotilla: sus dos extremos (km) y
    // cuanto se ha desplegado (0 a 1). active es false si no esta atracada.
    struct DockTube { bool active = false; eps::Vec3d shipEnd, stationEnd; double extension = 0; };
    DockTube Tube() const;
    // Lo que va a recorrer la nave en los proximos segundos reales con el mando y el giro que lleva.
    std::vector<eps::Vec3d> ManeuverPath(double realSeconds) const;
    eps::Vec3d AnomalyPosition(const Anomaly& a) const;

    using LostPiece = game::LostPiece;
    const std::vector<LostPiece>& LostPieces() const { return bubble_->lostPieces; }
    // Las naves que han muerto hace poco en esta burbuja, de la mas antigua a la mas reciente.
    const std::vector<Wreck>& Wrecks() const { return bubble_->wrecks; }
    // De 0 a 1 por zona: lo recien golpeado, que aun brilla. Se enfria en unos segundos.
    const HullZones& ZoneHeat() const { return vessel_->zoneHeat; }
    // Golpe en una zona concreta, en unidades de casco: para pruebas y la consola. Con from (unitaria,
    // en el modelo de la nave), cuenta como un impacto sin escudos que deja su crater.
    void DamageZone(int zone, double hullAmount, const eps::Vec3d* from = nullptr);
    // Un proyectil que recorre start -> end (m, en el modelo de la nave) y da donde lo lleve su
    // trayectoria, sin escudos de por medio: para pruebas y la consola. Devuelve la zona.
    int ShootHull(const eps::Vec3d& start, const eps::Vec3d& end, double hullAmount);
    // Lo mismo contra una anomalia (start y end en su modelo, m), como si disparase el jugador.
    // Devuelve la zona, o -1 si no existe o no tiene zonas.
    int ShootAnomaly(int id, const eps::Vec3d& start, const eps::Vec3d& end, double hullAmount);
    // Golpe del jugador en una zona concreta de una anomalia, sin escudos: para pruebas y la consola.
    bool DamageAnomalyZone(int id, int zone, double hullAmount);
    // Golpe del jugador contra una anomalia, con su escudo y sin zona: para pruebas.
    bool StrikeAnomaly(int id, DamageType type, double amount);

    using StrikeMark = game::StrikeMark;
    const StrikeMark& LastStrike() const { return pilot_->lastStrike; }
    // Modo cinematica (CinematicRules): tras cada impacto del jugador en un blanco, la camara lo rodea
    // mirando al punto del golpe y el tiempo va mas despacio. Se activa con la N o con la consola.
    bool Cinematic() const { return pilot_->cinematic; }
    void SetCinematic(bool on);
    // La toma esta en marcha: modo activo e impacto reciente (segundos reales).
    bool CinematicView() const;
    // Modo foto (orden "foto" de la consola): sin interfaz, sin nave, sin niebla y con la camara
    // en el ojo de la nave, para comparar el aspecto de un astro con otras imagenes.
    // Es compartido entre sesiones: la consola actua sobre la autoridad y el dibujo lee la del cliente.
    static inline bool photo = false;
    // Vista cine (tecla P, orden "cine"): esconde la interfaz, la reticula y la propia nave para mirar
    // o capturar el paisaje. A diferencia del modo foto no mueve la nave ni quita la niebla, y se sigue
    // pilotando con las mismas teclas.
    static inline bool cinema = false;
    double StrikeAge() const { return pilot_->strikeAge; }
    // Donde va la camara de la toma y hacia donde mira (+Z adelante, -Y arriba). false sin toma.
    bool CinematicShot(eps::Vec3d& eye, eps::Quatd& look) const;

    // Taller: se cambian modulos y motor atracado en una estacion propia (ShipModules.h). Montar
    // cuesta metal y silicato de la bodega; lo que se quita devuelve la mitad. why dice por que no.
    bool CanRefit() const { return Docked() || vessel_->creative; }  // en creativo, en cualquier sitio
    void Notice(const std::string& text) { Say(text, Audience::Player); }  // una linea en el registro, desde fuera
    bool InstallModule(int slot, ShipModuleKind kind, std::string* why = nullptr);
    bool SetImpulseEngine(int tier, std::string* why = nullptr);

    // Armamento humano (Armament.h). Montar un arma pide su plano, metal con su masa real y elementos del
    // inventario; la clase de la nave decide si la admite. Las bahias de drones de serie se mueven de
    // hueco (MoveModule) pero no salen de la nave.
    bool MoveModule(int from, int to, std::string* why = nullptr);
    // Plano de un arma: se fabrica atracada en la estacion origami (en creativo, donde sea).
    bool FabricateBlueprint(int id, std::string* why = nullptr);
    // Fabrica misiles para una bahia (atracada, con energia, metal y elementos); count 0 = hasta llenarla.
    int ManufactureMissiles(int slot, int count, std::string* why = nullptr);
    // Puntos de defensa puntual montados (0 hasta DefensePoints de la clase); montar cuesta metal.
    bool SetPointDefense(int points, std::string* why = nullptr);
    int PointDefenseCapacity() const;
    double PointDefenseRate() const;  // probabilidad por segundo de derribar un guiado cercano
    // Dispara el arma humana de una ranura contra un blanco fijado; FireAll tambien lo hace con todas las listas.
    // quiet: no escribe en el registro si no puede (FireAll prueba todas cada vez).
    bool FireModule(int slot, const TargetRef& target, std::string* why = nullptr, bool quiet = false);
    // Tras fijar otra ShipDesign: ajusta los modulos y las piezas de la nave a ella.
    void RefitToDesign();

    using HullHit = game::HullHit;
    const std::vector<HullHit>& HullHits() const { return vessel_->hullHits; }

    // La zona roja que acabo con la nave (-1 = ninguna) y si la apago o la hizo estallar.
    int FailedZone() const { return vessel_->failedZone; }
    bool ShutDown() const { return vessel_->failedZone >= 0 && ZoneInfo(vessel_->failedZone).red == RedZone::Shutdown; }
    eps::Vec3d DriftVelocity() const { return vessel_->driftVelocity; }

private:
    // A quien va un mensaje del registro. Hoy todos acaban en el del unico jugador; con varios, Crew
    // llegara a quienes van en la nave, Player solo a quien hizo algo y Everyone a todos.
    enum class Audience : int { Crew, Player, Everyone };
    void Say(const std::string& text, Audience audience = Audience::Crew);
    void Steer(const ShipControls& controls, double realSeconds);
    DriveInput FlyRoute(double seconds, eps::Vec3d& wanted);
    void CheckRocks(const eps::Vec3d& from);
    void CheckFieldRocks(const eps::Vec3d& from);
    void Impact(const std::string& name, const eps::Vec3d& normal, const eps::Vec3d& bodyVelocity, bool star);
    void LoseShipTo(const std::string& reason);
    void UpdateFrame();
    void RefreshFrame(LocalFrame& frame) const;
    double GravityWell() const;
    std::optional<CollisionWarning> FindWarning() const;
    void UpdateFocus(double realSeconds);
    void ScanBodies(double range, int& found);
    double ObjectMass(const eps::Body& body) const;
    eps::Vec3d WorldVelocity(const eps::Body& body) const;
    void EnterOrbit(const TargetRef& target, const TargetInfo& info, double radius);
    void LeaveOrbit();
    double OrbitMu(const TargetRef& target) const;
    void KeepOutOfBodies(const eps::Vec3d& from);
    void KeepOutOfStructures(const eps::Vec3d& from);
    void BeginDock(const TargetRef& target);
    void StepDock(double realSeconds);
    void LimitNearStations(double realSeconds);
    eps::Vec3d DockGoal(const Station& s) const;  // donde queda el centro de la nave atracada, respecto a la estacion
    double StationTop(double distance, bool closing) const;  // km/s respecto a una estacion a esa distancia
    // La estacion propia mas cercana dentro de stationNear, o -1. Junto a ella la nave vuela en su
    // marco: la estacion la lleva consigo y su gravedad no la separa.
    int StationFrame() const;
    // Lo que lleva a la nave consigo: la estacion propia de StationFrame o, a menos de stationCarry,
    // una estacion alienigena. Sin piloto automatico.
    std::optional<TargetRef> CarrierFrame() const;
    // La velocidad que la nave suma en el marco de ese portador: la suya respecto al cuerpo que domina.
    // Una estacion alienigena no suma nada: la nave conserva su movimiento y solo la lleva consigo.
    eps::Vec3d CarrierMatch(const TargetRef& carrier, const TargetInfo& info) const;
    void UpdateAnomalies(double seconds);
    void UpdateCombat(double seconds);
    void StepProjectiles(double seconds);
    void FireAlien(Anomaly& a, const eps::Vec3d& position);
    // Estaciones en combate (docs/multijugador.md, 8 reglas 2 a 4): los hostiles las atacan y ellas se defienden.
    void UpdateStations(double seconds);
    bool StationHosted(const Station& s) const;  // su sistema esta en la burbuja en curso, con una nave en vuelo
    bool OwnerPresent(const Station& s) const;   // su duenio esta en la partida; sin el recibe 1/10 del dano
    void HurtStation(Station& s, double amount, const std::string& source);
    void FireAtStation(Anomaly& a, const eps::Vec3d& at, const eps::Vec3d& velocity);
    void StationVolley(Station& s, const eps::Vec3d& at, const eps::Vec3d& velocity, const Anomaly& target);
    void OnAlienDestroyed(const Anomaly& a);  // alerta, rendicion
    // toward: direccion desde la nave hacia donde viene el golpe (los conos solo cubren la proa).
    // attacker: id de la anomalia que lo causa, o -1.
    // impact: donde dio el proyectil, por su trayectoria; sin el, la zona sale de toward.
    void Hurt(DamageType type, double amount, const std::string& source, const eps::Vec3d& toward, int attacker = -1, const ZoneImpact* impact = nullptr);
    // Reparte en las zonas el casco perdido. worldFrom: direccion desde la nave hacia el golpe.
    void WoundHull(double amount, const eps::Vec3d& worldFrom, bool blunt = false);
    void WoundAt(double amount, const ZoneImpact& impact);  // donde dio de verdad
    void WoundPiece(int zone, const eps::Vec3d& point, double fraction);  // la pieza que recibe el golpe
    void DetachPiece(int piece);
    void LoseModules(int zone, int piece);  // lo montado en esa zona o en esa pieza se pierde
    void SyncModuleWeapons();               // las torretas de los modulos, en vessel_->ship.weapons
    void WoundZone(int zone, double fraction);  // fraction: parte de la integridad de la zona
    void RecordHit(int zone, const eps::Vec3d& localFrom, double intensity, bool blunt, const eps::Vec3d* point = nullptr);
    void FailRedZone(int zone);
    void ShutDownShip(const std::string& reason);
    void SpreadWound(double amount);            // sin direccion: calor, presion
    void UpdateLostPieces(double seconds, double realSeconds);
    void RecordWreck(Wreck wreck);  // anota una nave muerta: le pone id y semilla
    void ReapAnomalies();           // anota y retira las anomalias que se han quedado sin casco
    void Strike(Anomaly& a, const Projectile& p, const ZoneImpact* impact = nullptr);
    // impact: donde dio, en el modelo de la anomalia (m); sin el, solo baja su casco entero.
    void DamageAnomaly(Anomaly& a, DamageType type, double amount, int team, const ZoneImpact* impact = nullptr);
    void WoundAnomaly(Anomaly& a, int zone, double fraction, int team);  // como WoundZone, en la anomalia
    void FailAnomalyZone(Anomaly& a, int zone, int team);
    void HitAnomalyUnshielded(Anomaly& a, const ZoneImpact& impact, double hullAmount);
    void UpdateThermal(double proper, double realSeconds);
    Anomaly* FindAnomaly(int id);
    const Anomaly* FindAnomaly(int id) const;
    void UpdateHeat(double seconds);
    void UpdateRepair(double seconds);
    void UpdateExploration(double hours);
    void UpdateDrones(double seconds, double hours);
    void SyncDrones();                       // un dron por puesto de cada bahia que funcione
    void UpdateScan(double realSeconds);
    void UpdateSilhouetteFocus(double realSeconds);
    void ListenForEcho(double range);
    void UpdateContacts();
    void RefreshContacts();
    void LoseShip();
    void ResetCampaign();
    void PlaceAtStart();
    void PlaceInSystem(int system);
    void Respawn();          // la nave perdida reaparece en su ultima estacion (ver Session.cpp)
    bool FinishRespawn();    // la atraca en cuanto el sistema de la estacion esta cargado

    void TrackStrike();           // el blanco de la toma, donde esta ahora

    // Los tramos de Step (ver Session.cpp). StepClock es lo que dura el paso en cada medida de tiempo;
    // VesselStep, lo que una nave tiene que recordar de un tramo a otro.
    struct StepClock {
        double real = 0;     // segundos reales (ya frenados por la toma cinematica)
        double proper = 0;   // segundos a bordo
        double seconds = 0;  // segundos de fuera: lo que avanza el reloj de la burbuja
        double hours = 0;
    };
    struct VesselStep {
        bool flying = false;
        double hullStart = 0;          // el casco al empezar: lo perdido sin direccion se reparte al final
        eps::Vec3d before;             // donde estaba la nave
        eps::Vec3d frameBefore;        // y el cuerpo que domina
        bool hadFrame = false;
        std::optional<TargetRef> anchorCandidate;  // la estacion junto a la que vuela, y donde estaba antes del reloj
        eps::Vec3d anchorStart;
        std::optional<TargetRef> anchor;           // la estacion en cuyo marco se ha movido en este paso
        eps::Vec3d anchorBefore, anchorOffset;
        eps::Vec3d shift;              // lo que se ha movido el origen del mundo
    };
    void PrepareVessel(double realSeconds, VesselStep& t);
    void StepVessel(const ShipControls& controls, const StepClock& k, VesselStep& t);
    void AdvanceBubble(int bubble, double realSeconds, double seconds, std::vector<VesselStep>& t, float focalPixels);
    bool SettleVessel(const StepClock& k, VesselStep& t);
    void FinishVessel(const StepClock& k, VesselStep& t);

    eps::Engine* engine_;  // el motor de la burbuja en curso
    Balance rules_;
    eps::HumanoidRules body_;
    WorldState world_;
    // Las burbujas (fase 4 de docs/multijugador.md): cada zona con naves tiene su mundo cargado, su reloj
    // y lo que vuela en ella. bubble_ y engine_ son los de la nave en curso, como vessel_ y pilot_.
    std::deque<Bubble> bubbles_;
    Bubble* bubble_ = nullptr;
    std::function<std::unique_ptr<eps::Engine>()> engineFactory_;
    bool replica_ = false;  // esta sesion es la copia de un cliente: la manda el servidor
    double replicaSeconds_ = 0.0;  // tiempo real que la replica aun no ha presentado (PresentReplica)
    Remote remote_;
    void ReplicaFrame(double realSeconds, float focalPixels);
    bool Here(const Vessel& v) const { return &bubbles_[static_cast<std::size_t>(v.bubble)] == bubble_; }  // en la burbuja en curso
    int EyeOf(int bubble) const;        // la nave que hace de camara del motor de esa burbuja; -1 si no tiene naves
    int CountIn(int bubble) const;
    int ActiveIn(int bubble) const;     // las que estan en el mundo: sin contar las ausentes
    int AboardConnected(int vessel) const;
    void StepBubble(int bubble, double realSeconds, const std::vector<ShipControls>& controls, float focalPixels);
    void Regroup();                     // las naves que salen de una burbuja o entran en otra
    int OpenBubble(const Bubble& from, const eps::Vec3d& absolute);  // -1 si no hay fabrica de motores
    void Transfer(int vessel, int bubble);
    // Las naves y sus jugadores (fase 3a: un jugador por nave, en el mismo orden). En deque: sus
    // direcciones no cambian al anadir. Cada jugador dice en que nave va (PlayerState::vessel); una nave
    // tiene siempre al menos uno. vessel_ y pilot_ son la nave y el jugador EN CURSO: todo el
    // codigo de la sesion trabaja sobre ellos, y Use() los cambia. Fuera de Step son siempre los del
    // foco (focus_): la nave que se mira y se maneja desde fuera.
    std::deque<Vessel> fleet_;
    std::deque<PlayerState> players_;
    Vessel* vessel_ = nullptr;
    PlayerState* pilot_ = nullptr;
    int focus_ = 0;
    int nextVessel_ = 1;  // id de la proxima nave
    int IndexOfId(int id) const;  // -1 si no hay nave con ese id
    eps::Vec3d VelocityOf(const Vessel& v) const;  // en el mundo
    void LeashToFleet();
    void RestoreVessel(const ShipSave& v);
    int focusPlayer_ = 0;  // el jugador del foco; focus_ es su nave
    void Use(int index);         // la nave, con quien la pilota
    void UsePlayer(int player);  // el jugador, con su nave
    int HolderOf(int vessel, Seat seat) const;
    int PrimaryOf(int vessel) const;
    bool AnyOnFoot() const;   // alguien de la nave en curso, a pie en la estacion (no dentro de la nave)
    bool AnyWalking() const;  // alguien de la nave en curso, a pie donde sea
    const DeckPlan& DeckOf(const PlayerState& p) const { return p.aboard ? (p.inRing ? RingDeck() : InteriorOf(p.vessel)) : bubble_->deck; }
    static const DeckPlan& RingDeck();
    mutable std::map<int, DeckPlan> interiors_;  // un interior por clase y tamano: sale de la clase, no viaja
    void BoardAll();
    void StepCrewOnFoot(double realSeconds);
    void SyncCrew(int vessel);
    std::size_t IndexOfPlayer(const PlayerState& p) const;
    // Cambia el id de un jugador: sus naves y lo que tenga del mando pasan al nuevo.
    void Rename(int player, const std::string& id);
    bool PresentAboard(const std::string& id, int vessel) const;  // jugador conectado en esa nave
    void CheckCommand(int vessel);  // si quien tenia el mando ya no esta, vuelve a su dueño
    CommandResult GiveCommand(CommandHolder holder, int mate);
    CommandResult AnswerCommand(bool accept);
    // Nutricion, descanso y viveres, sobre el jugador y la nave en curso.
    bool SafeToSleep() const;
    CommandResult StartActivity(Activity activity, bool anywhere);
    void StepNeeds(double seconds);       // s reales jugados
    void StepSupplies(double shipHours);  // horas del reloj de a bordo
    CommandResult Execute(const ShipCommand& command);  // la orden, ya comprobado quien la da
    int IndexOf(const Vessel& v) const;
    // Trabaja sobre otra nave mientras viva, y luego vuelve a la que estaba en curso.
    struct Using {
        Using(GameSession& s, int index) : session(s), vessel(s.vessel_), pilot(s.pilot_) { s.Use(index); }
        ~Using() {
            session.vessel_ = vessel;
            session.pilot_ = pilot;
        }
        Using(const Using&) = delete;
        Using& operator=(const Using&) = delete;
        GameSession& session;
        Vessel* vessel;
        PlayerState* pilot;
    };
    bool saveWanted_ = false, saveLost_ = false;
    static inline bool shutterTest_ = false;  // prueba de consola: vale para todo el proceso (servidor y copia que se dibuja)

    // Paso fijo: tiempo real aun sin simular y mando acumulado desde el ultimo paso.
    double fixedPending_ = 0;
    ShipControls fixedControls_;
};

}  // namespace game
