// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// GameLayer.h - Lo que el juego anade a cada fotograma.
//
//   Modelos de la nave, las estaciones y las anomalias.
//   Motas de polvo alrededor de la nave: sin ellas, en la niebla no se notaria la velocidad.
//   Nubes cercanas que se quedan atras al avanzar.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <vector>

#include "epsilon/Layer.h"
#include "game/GameModels.h"
#include "game/Session.h"
#include "game/RigTest.h"

namespace game {

// De rojo a gris, pasando por naranja y amarillo: los colores de la nebulosa.
std::array<eps::Color, 4> NebulaRamp();
eps::Color NebulaColor(float tone);

// Lo que ilumina un punto: varia con lo que tenga cerca, y en la nave se nota.
struct SceneLight {
    eps::Vec3f direction, direction2;  // en vista
    eps::Color color, color2{0, 0, 0, 0};
    float ambient = 0.4f;
    eps::Color ambientColor;
};

class GameLayer final : public eps::IFrameLayer {
public:
    GameLayer(const GameSession& session, GameAssets assets, eps::TextureId glow, eps::TextureId ring, eps::Color fogColor) : session_(session), assets_(std::move(assets)), glow_(glow), ring_(ring), fogColor_(fogColor) {
        if (assets_.ship)
            for (const eps::ModelPart& p : assets_.ship->parts) {
                partZones_.push_back(ZoneOfPart(p.name, p.position));
                partSpin_.push_back(RotorOfPart(p.name));
                partLamp_.push_back(LampOfPart(p.name, static_cast<int>(partLamp_.size())));
            }
    }
    // Para montar al vuelo lo que depende de la partida: la figura de cada aspecto y el interior de cada
    // clase de nave. Sin ella, todos son el piloto de serie y no se dibuja el interior.
    void SetMeshUpload(MeshUpload upload) { upload_ = std::move(upload); }

    // Rotor al que pertenece una pieza de la nave: "rotor1_..." gira con el 1, "rotor2_..." con el
    // 2. 0 = va fija al casco. Los rotores impares giran en un sentido y los pares en el otro.
    static int RotorOfPart(const std::string& name);

    // Lamparas de la nave, por el nombre de la pieza: las balizas ("baliza") dan destellos blancos,
    // las luces de navegacion ("luz_babor", "luz_estribor") laten en rojo y verde, y los focos de
    // trabajo ("..._luces", salvo las franjas del anillo) alumbran fijos. Cada una ilumina lo que
    // tiene cerca (FramePacket::pointLights). Sus soportes y mastiles no son lamparas.
    enum class LampKind : int { None, Strobe, Navigation, Work };
    struct Lamp {
        LampKind kind = LampKind::None;
        eps::Color color{0, 0, 0, 0};  // color por intensidad de la luz que da
        float range = 0;               // m: hasta donde ilumina
        float phase = 0;               // s: cada una parpadea a su tiempo
    };
    static Lamp LampOfPart(const std::string& name, int index);
    // Cuanto brilla ahora, de 0 a 1.
    static float LampBlink(const Lamp& lamp, double seconds);
    void Collect(const eps::FrameContext& c, eps::FramePacket& out) override;
    // QualityProfile::hullDamage: cuanto ensena el casco danado. Con 0 no se calcula nada.
    void SetHullDetail(int detail) { hullDetail_ = detail; }
    // Texturas de material del interior (GameAssets::surfaces): metal que refleja, pintura satinada.
    // Apagadas, las piezas se ven lisas y mates.
    void SetSurfaceDetail(bool on) { surfaceDetail_ = on; }
    // Las pantallas del puente ciclan sus fotogramas (BridgeAsset::screenFrames): Ultra.
    void SetLiveScreens(bool on) { liveScreens_ = on; }
    // DestructionLevel: como se dibuja una nave que muere. Con 0, lo de siempre y nada mas.
    void SetDestruction(int level) { destruction_ = level; }
    int DestructionLevelNow() const { return destruction_; }
    // Vista de telescopio (menu): en lugar de la niebla que rodea la camara, la nebulosa entera,
    // lejos y delante, como vista desde la Tierra.
    // image: el fondo del menu es una imagen ya horneada, asi que no se calculan las nubes.
    void SetTelescope(bool on, bool image = false) { telescope_ = on; telescopeImage_ = on && image; }
    // Cuerpos sueltos que se dibujaron en el ultimo fotograma, entre todas las naves rotas. Para pruebas.
    std::size_t WreckBodyCount() const { return wreckBodies_; }

    // Crateres que ya se han clavado en el casco (solo con calidad maxima). Para pruebas.
    std::size_t CraterCount() const { return craters_.size(); }

    // Hasta donde llega el casco desde el centro de la nave en una direccion del modelo, en m: la
    // camara se queda mas alla para no meterse dentro de las piezas. 0 si por ahi no hay nada.
    float HullReach(const eps::Vec3f& direction) const;

private:
    // Un golpe ya situado sobre el casco: el rayo lo clava en la superficie de verdad del modelo.
    struct Crater {
        bool valid = false;
        int zone = -1;
        eps::Vec3f center, normal;  // m, en el modelo de la nave
        float radius = 0, depth = 0;
        std::uint32_t seed = 0;
        // En una pieza que gira, el crater va en el marco del rotor (center y normal, sin girar) y
        // gira con el; phase es el giro que llevaba al clavarse.
        int spin = 0;
        double phase = 0;
    };
    void DrawLostPieces(const eps::FrameContext& c, eps::FramePacket& out) const;
    // Destruccion detallada y maxima (ShipWreck.h): los restos de cada nave muerta, su explosion y las
    // capsulas de escape de la nave apagada.
    void DrawWrecks(const eps::FrameContext& c, eps::FramePacket& out) const;
    void DrawBlast(const eps::FrameContext& c, eps::FramePacket& out, const eps::Vec3d& center, const Wreck& wreck) const;
    void DrawEscapePods(const eps::FrameContext& c, eps::FramePacket& out) const;
    // El reparto en cuerpos de unos restos, hecho una vez: con que nivel, como estaban los anillos al
    // morir y que cuerpos ensenan el interior.
    struct WreckCache {
        WreckPlan plan;
        int level = 0;
        double ringPhase = 0;
        std::vector<int> opened;
    };
    // Un cuerpo ya colocado en este fotograma.
    struct WreckPlaced {
        eps::Vec3d offset;   // m, del centro de los restos al del cuerpo
        eps::Mat4d turn;
        eps::Quatf rotation;
        float heat = 0, free = 0;
    };
    void SyncCraters() const;
    bool RayShip(const eps::Vec3f& origin, const eps::Vec3f& direction, int onlyZone, eps::Vec3f& hit, eps::Vec3f& normal, int& zone, int* spin = nullptr, float* distance = nullptr) const;
    void PartCraters(const eps::ModelPart& p, int zone, int spin, eps::MeshInstance& m, eps::FramePacket& out) const;
    // Giro de un rotor alrededor del eje de la nave (+Z del modelo), ahora o con otra fase.
    eps::Quatf SpinOf(int spin) const { return SpinOf(spin, ringPhase_); }
    static eps::Quatf SpinOf(int spin, double phase);
    void UpdateRings(const eps::FrameContext& c);
    void DrawCraterDetail(const eps::FrameContext& c, eps::FramePacket& out, const eps::Vec3d& position, const eps::Quatd& rotation, const SceneLight& light) const;
    void DrawDebris(const eps::FrameContext& c, eps::FramePacket& out) const;
    void DrawAdrift(const eps::FrameContext& c, eps::FramePacket& out) const;
    void DrawModules(const eps::FrameContext& c, eps::FramePacket& out, const eps::Vec3d& position, const eps::Quatd& rotation, const SceneLight& light) const;
    SceneLight ShipLight(const eps::FrameContext& c, SceneLight light) const;  // luz relativista de la propia nave
    void DrawExhaust(const eps::FrameContext& c, eps::FramePacket& out) const;
    void DrawThrusters(const eps::FrameContext& c, eps::FramePacket& out, const SceneLight& light) const;
    void DrawDockTube(const eps::FrameContext& c, eps::FramePacket& out) const;
    bool UpgradeMount(int key, int zone, const eps::Vec3f& target, const eps::Vec3f& from, eps::Vec3f& at, eps::Vec3f& normal) const;
    // Que partes de un modelo se dibujan: todas, todas menos el andamio de transporte de la origami
    // ("andamio_"), o solo el.
    enum class PartFilter : int { All, NoScaffold, OnlyScaffold };
    // motion: lo que se ha movido cada parte respecto a su reposo (una animacion glTF), en el orden
    // de model.parts; nulo = en reposo.
    void DrawModel(const eps::FrameContext& c, eps::FramePacket& out, const eps::ModelAsset& model, const eps::Vec3d& position, const eps::Quatd& rotation, int modules, std::uint32_t id, double assembly = 1.0, const eps::Vec3d* origin = nullptr,
                   const std::vector<eps::PartMotion>* motion = nullptr, PartFilter filter = PartFilter::All, const Anomaly* anomaly = nullptr) const;
    // La estacion origami: plegada en las bodegas (s nulo) o una ya soltada, con su despliegue.
    void DrawOrigami(const eps::FrameContext& c, eps::FramePacket& out, const Station* s) const;
    // El andamio que la sujeta a las bodegas: con la nave mientras va a bordo (s nulo); al soltarla,
    // sus puntales se pliegan y, cuando la estacion se ha apartado, sale despedido por sectores.
    void DrawScaffold(const eps::FrameContext& c, eps::FramePacket& out, const Station* s) const;
public:
    // Como se mueve cada parte del andamio a los age segundos del despliegue (en el orden de las partes
    // del modelo; las que no son andamio, quietas). false cuando ya no queda nada que dibujar.
    static bool ScaffoldMotion(const eps::ModelAsset& origami, double age, std::vector<eps::PartMotion>& out);
private:
    // Los drones mineros: posados en sus bahias o fuera, volando o minando.
    void DrawDrones(const eps::FrameContext& c, eps::FramePacket& out, const SceneLight& light) const;
    void DrawClouds(const eps::FrameContext& c, eps::FramePacket& out) const;
    void DrawDust(const eps::FrameContext& c, eps::FramePacket& out) const;
    void DrawWreck(const eps::FrameContext& c, eps::FramePacket& out) const;
    SceneLight LightAt(const eps::FrameContext& c, const eps::Vec3d& position) const { return LightAt(c.viewRotation, position); }
    SceneLight LightAt(const eps::Mat4f& viewRotation, const eps::Vec3d& position) const;
    void CollectStarLights(const eps::FrameContext& c, eps::FramePacket& out) const;
    void CollectAtmospheres(const eps::FrameContext& c, eps::FramePacket& out) const;
    void DrawWarpLens(const eps::FrameContext& c, eps::FramePacket& out) const;
    void DrawScanPulse(const eps::FrameContext& c, eps::FramePacket& out) const;

    const GameSession& session_;
    GameAssets assets_;
    MeshUpload upload_;
    RigTestFigure rigTest_;  // maniqui de prueba de la piel por huesos (orden «rig»)
    std::map<std::uint64_t, eps::ModelRef> avatars_;   // por LookKey
    std::map<const DeckPlan*, eps::ModelRef> interiors_;  // por plano: la sesion los guarda y no cambian de sitio
    // Las pantallas vivas del puente (DeckScreen), por plano: las opacas (camaras, con su carcasa) y
    // los hologramas, que se dibujan sumando luz.
    std::map<const DeckPlan*, std::pair<eps::ModelRef, eps::ModelRef>> screens_;
    bool cockpit_ = false, cameraPass_ = false;
    eps::TextureId hudTexture_ = eps::kNoTexture;
    std::array<eps::TextureId, 3> cameraTextures_{eps::kNoTexture, eps::kNoTexture, eps::kNoTexture};
    void DrawScreens(const eps::FrameContext& c, eps::FramePacket& out, const DeckPlan& plan, const eps::Vec3d& origin, const eps::Quatd& turn);
    // Lo vivo del puente grande (GameLayerPuente.cpp): las sillas de puesto, que giran, se meten bajo el pupitre y ponen
    // el arnes a quien se sienta; el tripulante de cada puesto o el jugador que lo releva; los cristales holograficos; y,
    // en Ultra, los fotogramas de las pantallas desde out.meshes[deckFirst].
    void DrawBridgeLife(const eps::FrameContext& c, eps::FramePacket& out, const DeckPlan& plan, const eps::Vec3d& origin, const eps::Quatd& turn, std::size_t deckFirst);
    struct SeatMotion {
        double phase = 1.0;     // 0 vuelta hacia fuera, 0,5 de cara al pupitre, 1 metida y con el arnes puesto
        bool crew = true;       // su tripulante esta sentado
        double away = 0.0;      // s que lleva fuera su tripulante (vuelve a los 20 s si nadie la ocupa)
        int player = -1;        // el jugador que la ocupa
    };
    std::vector<SeatMotion> seatMotion_;
    eps::ModelRef seatBase_, seatSwivel_, seatHarness_, bridgeHolo_, seatedCrew_;
    std::map<int, std::pair<AvatarLook, eps::ModelRef>> seatedPlayers_;  // por jugador: su aspecto y su modelo sentado
    std::map<int, std::pair<AvatarLook, eps::ModelRef>> playerHarness_;  // y su arnes, a su medida
    double bridgeClock_ = -1.0;  // s: el reloj de las sillas y de las pantallas
public:
    // Modo realista: se pilota desde la silla del capitan y la vista es la de dentro del puente.
    void SetCockpit(bool on) { cockpit_ = on; }
    // Mientras se arma lo que ve una camara de la nave: se dibuja el casco y no el interior.
    void SetCameraPass(bool on) { cameraPass_ = on; }
    // El apartamento A del jugador (rotor 1, fila 1, primera ventana; docs del modelo en assets/modelos/pasillo).
    // Sus ejes son los del glTF ya cargado, en metros: X a lo largo de la fachada (0 a 10), Y hacia abajo (suelo en
    // 0) y Z hacia dentro desde el ventanal (0) hasta la galeria (30). ApartmentRotation lleva de ellos al mundo
    // (gira con el anillo, a la fase de ahora mismo) y ApartmentPoint da un punto suyo en el mundo, en km.
    eps::Quatd ApartmentRotation(double time) const;
    eps::Vec3d ApartmentPoint(const eps::Vec3d& metres, double time) const;
    // La luz que llega a un punto del mundo, con las direcciones en el mundo (hacia la estrella).
    SceneLight WorldLight(const eps::Vec3d& position) const { return LightAt(eps::Mat4f::Identity(), position); }
    // Lo que muestran las pantallas: la interfaz (hologramas) y las tres camaras (babor, popa, estribor).
    void SetLiveTextures(eps::TextureId hud, const std::array<eps::TextureId, 3>& cameras) {
        if (hud == hudTexture_ && cameras == cameraTextures_) return;  // sin cambios: valen las pantallas ya montadas
        hudTexture_ = hud;
        cameraTextures_ = cameras;
        screens_.clear();
    }
private:
    const eps::ModelAsset& AvatarModel(const AvatarLook& look);
    eps::TextureId glow_, ring_;
    eps::Color fogColor_;
    eps::Quatd wreckRotation_;  // ultima orientacion de la nave, para que se rompa desde ahi
    int hullDetail_ = 2;
    bool surfaceDetail_ = true;
    bool liveScreens_ = false;
    int destruction_ = 0;
    bool telescope_ = false;
    bool telescopeImage_ = false;
    mutable std::map<int, WreckCache> wreckPlans_;  // por Wreck::id
    mutable std::vector<WreckPlaced> wreckPlaced_;
    mutable std::size_t wreckBodies_ = 0;
    std::vector<int> partZones_;  // zona del casco de cada pieza del modelo de la nave
    std::vector<int> partSpin_;   // rotor de cada pieza (RotorOfPart)
    std::vector<Lamp> partLamp_;  // lampara de cada pieza (LampOfPart)
    double ringPhase_ = 0.0;      // rad que llevan girados los anillos
    double ringRate_ = -1.0;      // rad/s reales; < 0 hasta el primer fotograma
    double lastTime_ = -1.0;
    mutable std::map<int, Crater> craters_;  // por HullHit::id
    mutable float shipLights_ = 1.0f;        // las luces de la nave: se apagan al perder la energia
    mutable std::map<int, std::pair<eps::Vec3f, eps::Vec3f>> upgradeMounts_;  // sitio y normal de cada mejora visible
    mutable std::vector<eps::PartMotion> origamiPose_, origamiMotion_, scaffoldMotion_;  // despliegue de la origami en este fotograma
};


}  // namespace game
