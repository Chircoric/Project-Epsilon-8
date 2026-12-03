// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// Stations.h - Estaciones automaticas que despliega la nave.
//
//   (La estacion de mineria ya no existe: la mineria la hacen los drones, GameSession::DeployDrones.
//   Las partidas viejas que la tenian la pierden al cargarse.)
//   Principal: la estacion de nivel 2, producto de la origami (que la fabrica con el material que lleve
//            o se le entregue). Se coloca en la orbita de una estrella o un agujero negro y nace con un
//            generador de antimateria: con la energia de la estrella mueve aceleradores de particulas
//            que fabrican antimateria, y acumula esta y la materia que suelta la estrella.
//   (La central ya no existe: era el mismo papel, desplegado desde la nave.)
//   Origami: la estacion de nivel 1. Viaja plegada alrededor de las bodegas de la nave y se despliega
//            una sola vez, en cualquier punto de un sistema: un anillo de 1 km con esclusas y brazos
//            que construiran naves con el material que se le entregue. No es modular todavia.
//
// La central guarda lo producido hasta que la nave lo recoge. Produce por tiempo, asi que sigue
// trabajando aunque su sistema este descargado o el jugador este lejos. Tiene huecos para modulos, y
// un modulo tiene nivel: asi se mejora sin cambiar de estacion.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "epsilon/Math3D.h"
#include "game/Balance.h"
#include "game/Economy.h"

namespace game {

// Los numeros son los de las partidas guardadas: 0 era la mina, y los modulos 0 y 1 el taladro y la tolva.
// Main es la estacion principal (nivel 2): la fabrica la origami y lleva modulos, entre ellos el
// generador de antimateria. La central (1) se retiro: las partidas viejas la pierden al cargarse.
enum class StationKind : int { Main = 3, Shipyard = 2 };
constexpr int kRetiredMiningKind = 0;
constexpr int kRetiredPowerKind = 1;

// En que punto de su vida esta (docs/multijugador.md, 9.1). Los numeros van al guardado.
enum class StationState : int {
    Active = 0,     // en servicio
    Upgrading = 1,  // mejora en curso: vulnerable (P6)
    Debris = 2,     // destruida: casco 0, sigue en la lista y no produce (reponerla, P7)
    Folded = 3      // origami plegada y anclada a una nave (P9)
};
inline bool Vulnerable(StationState state) { return state == StationState::Active || state == StationState::Upgrading; }

enum class ModuleKind : int {
    Generator = 2,  // generador de antimateria: sin el la estacion no fabrica; cada nivel aprovecha mas energia
    Capacitor,      // guarda mas
    Scoop,          // recoge mas materia
    Count
};

const char* Name(ModuleKind kind);
bool Fits(ModuleKind module, StationKind station);

struct Module {
    ModuleKind kind = ModuleKind::Generator;
    int level = 1;
};

// Donde esta. Se guarda con indices estables del generador: sobreviven a descargar el sistema.
struct StationSite {
    int system = 0;
    int body = -1;    // planeta: indice en StarSystemData::bodies
    int belt = -1;    // campo: indice en StarSystemData::belts
    int family = 0;   // cumulo del campo
    int star = -1;    // estrella: indice para StarAt
    // Origami: donde quedo, en km, respecto al planeta (body) o, sin el, al centro del sistema. No orbita.
    eps::Vec3d offset;
};

struct Station {
    int id = 0;
    StationKind kind = StationKind::Main;
    StationSite site;
    std::string name;
    std::vector<Module> modules;
    StarYield yield;        // energia
    Inventory stored;       // recursos en espera
    double storedAntimatter = 0;  // kt
    double angle = 0;       // posicion en su orbita
    double deployAge = 1.0e9;  // segundos reales desde que salio de la nave; no se guarda
    eps::Quatd attitude;    // origami: la de la nave al soltarla; su eje es el de la nave (+Z del modelo girado)
    eps::Vec3d launch;      // origami: km, como site.offset: donde se abrio, antes de apartarse; no se guarda
    double producedUntil = -1.0;  // reloj (s) hasta el que ha producido; < 0: aun sin sello. No se guarda

    // Defensa. Casco y escudo son la fraccion que queda de su maximo (que sale del nivel): 1 = entero.
    int level = 1;          // 1 a StationRules::maxLevel
    StationState state = StationState::Active;
    double hull = 1.0;
    double shield = 1.0;
    std::string owner;      // id del jugador que la desplego; vacio = de nadie
    double cooldown = 0;    // s simulados hasta la proxima salva de sus torretas. No se guarda
};

// Lo que dejo un impacto en una estacion.
struct StationHit {
    double shield = 0;      // lo que paro el escudo (en unidades de dano)
    double hull = 0;        // lo que llego al casco
    bool destroyed = false; // este impacto la dejo en escombros
};

class StationNetwork {
public:
    explicit StationNetwork(const StationRules& rules) : rules_(rules) {}

    int Count(StationKind kind) const;
    bool NextIsFree(StationKind kind) const;
    Inventory DeployCost(StationKind kind) const;  // vacio si es gratis

    // Comprueba que hay sitio y cobra. Devuelve el id o -1, con el motivo en error.
    int Deploy(StationKind kind, const StationSite& site, const std::string& name, const StarYield& yield, Inventory& cargo, std::string* error = nullptr);

    // Avanza la produccion de todas.
    void Produce(double hours);
    // Lo mismo, por sello de tiempo: cada estacion produce lo que le falte hasta el instante time (s) y
    // lo anota, asi que da igual cada cuanto se la mire o con que reloj (docs/multijugador.md, 2.3). Una
    // que aun no tiene sello empieza a contar en from. El tiempo de una estacion nunca retrocede.
    void ProduceUntil(double time, double from);
    // Solo las que acepte el filtro: con varios relojes, cada estacion sigue al de su sistema.
    void ProduceUntil(double time, double from, const std::function<bool(const Station&)>& accept);
    void Age(double realSeconds);

    // Vacia una estacion en la nave, hasta donde quepa.
    void Collect(int id, Inventory& cargo, double cargoCapacity, double& antimatter, double antimatterTank);

    Inventory ModuleCost(const Station& station, ModuleKind kind) const;
    bool AddOrUpgradeModule(int id, ModuleKind kind, Inventory& cargo, std::string* error = nullptr);

    double ModuleBonus(const Station& s, ModuleKind kind, double perLevel) const;
    double EnergyPerHour(const Station& s) const;
    double AntimatterFrom(double energyPerHour) const;  // kt por hora que dan los aceleradores
    double AntimatterPerHour(const Station& s) const;
    double MatterPerHour(const Station& s) const;
    double AntimatterCapacity(const Station& s) const;
    double MatterCapacity(const Station& s) const;

    // Casco y escudo maximos, en unidades de dano: salen del nivel.
    double MaxHull(const Station& s) const;
    double MaxShield(const Station& s) const;
    // Un impacto: primero el escudo y luego el casco. Con el duenio ausente solo cuenta la parte
    // StationRules::absentFactor. Una estacion sin casco queda en escombros (Debris), no desaparece.
    StationHit Hurt(int id, double amount, bool ownerPresent);
    // Las torretas de serie hasta que P5 monte armas por huecos.
    int Turrets(const Station& s) const;

    const std::vector<Station>& All() const { return stations_; }
    int NextId() const { return nextId_; }
    void Restore(std::vector<Station> stations, int nextId) {
        stations_ = std::move(stations);
        nextId_ = nextId;
    }
    Station* Find(int id);
    const Station* Find(int id) const;

private:
    void ProduceOne(Station& s, double hours);
    StationRules rules_;
    std::vector<Station> stations_;
    int nextId_ = 1;
};

}  // namespace game
