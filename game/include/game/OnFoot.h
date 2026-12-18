// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// OnFoot.h - A pie: las cubiertas de las estaciones y la gente que las pisa.
//
// Todo va en metros, con Y hacia arriba, como en el motor de personas (Humanoid.h). Una cubierta
// sale de una lista de cajas: las mismas sirven para chocar y para dibujarse, asi lo que se ve es
// lo que se pisa. Este modo es la base: mas adelante tendra sus propias mecanicas.
#pragma once

#include <array>
#include <random>
#include <string>
#include <vector>

#include "epsilon/Humanoid.h"
#include "epsilon/RenderTypes.h"
#include "game/Stations.h"

namespace game {

struct DeckBox {
    eps::Vec3d center, size;   // m
    eps::Color color;
    float emissive = 0.0f;
    bool solid = true;         // las luces y las marcas no estorban
};

// Una consola de la nave: acercarse y pulsar E ocupa su puesto (el numero de Seat: 0 pilotaje,
// 1 armas y escudos, 2 ingenieria). La de pilotaje devuelve al jugador a los mandos.
struct DeckConsole {
    eps::Vec3d position;       // m, en el suelo frente a la consola
    int seat = 0;
    std::string name;
};

// Un puesto del puente con su silla (BridgeSeats): en cada uno trabaja un tripulante, y un jugador puede relevarlo
// (E junto a la silla). position es el pie de la silla, en el suelo de su grada; face, hacia donde mira quien se
// sienta (como HumanoidState::yaw).
struct DeckStation {
    eps::Vec3d position;
    double face = 0;
};

// Un sitio de una sala donde cubrir una necesidad (la barra del comedor o la cama de un camarote) o, con Elevator, la
// puerta de un elevador residencial del recorrido al anillo (Recorrido.h).
enum class SpotKind : int { Meal, Bed, Elevator };
struct DeckSpot {
    eps::Vec3d position;       // m, en el suelo, donde se planta quien lo usa
    SpotKind kind = SpotKind::Meal;
};

// Un modulo del interior (assets/modelos/interior/construir_interior.py): «puente», «tramo»,
// «esclusa», «ingenieria» o una sala junto al pasillo («camarote», «comedor», «enfermeria»,
// «almacen»). Su Y = 0 del modelo va en esta z de la cubierta. Sus cajas de choque y sus sitios con
// nombre salen del mismo guion (InteriorModulos.h); si el modelo no esta, se dibujan las cajas.
struct DeckModule {
    std::string kind;
    double z = 0;              // m
    bool mirror = false;       // espejado en X: las salas se modelan a estribor y se copian a babor
};

// Una pantalla del puente que muestra algo vivo: lo que ve una camara de la nave (source 0 babor,
// 1 popa, 2 estribor) o, con source -1, un trozo de la interfaz (uv, en fracciones de la pantalla).
// Los hologramas son de cristal: suman su luz a lo de detras. yaw 0 mira hacia popa (+Z).
struct DeckScreen {
    eps::Vec3d center;         // m
    double yaw = 0;
    double width = 1, height = 1;  // m
    int source = -1;
    std::array<float, 4> uv{0, 0, 1, 1};
    bool hologram = false;
};

struct DeckPlan {
    std::vector<DeckBox> boxes;
    std::vector<DeckScreen> screens;   // solo en las naves
    eps::Vec3d chair;                  // la silla del capitan: el asiento, en el suelo de su tarima
    std::vector<DeckModule> modules;  // solo en las naves
    double height = 0;         // m, alto del techo: los modulos se estiran por encima de 3 m
    eps::WalkArea area;
    eps::Vec3d spawn;          // junto a la esclusa (en la nave, en el puente)
    eps::Vec3d airlock;        // por donde se vuelve a la nave (en la nave, por donde se baja a la estacion)
    std::vector<DeckConsole> consoles;  // solo en las naves
    std::vector<DeckStation> stations;  // los puestos del puente con silla y tripulante (solo con el puente grande)
    std::vector<DeckSpot> spots;       // donde comer y donde dormir (solo en las naves con esas salas)
    std::string name;
    std::string style;         // juego de modulos de las naves: de momento, «humano»
    // Donde esta el origen de la cubierta respecto al de la nave, en ejes de cubierta (m): el interior
    // no esta en el centro del modelo sino en el puente, justo tras el ventanal. Ver BridgeDeck.h.
    eps::Vec3d origin;
    bool bridge = false;       // lleva el puente grande de BridgeDeck.h (geometria hecha por codigo)
    bool route = false;        // con el recorrido al anillo abierto (Recorrido.h): cabe sobre el primer tramo
    eps::Vec3d eva;            // ante la compuerta exterior de la esclusa triple, mirando a +X
};

DeckPlan MakeDeck(StationKind kind);

// El interior de una nave, segun su clase (el numero de ShipClassId) y su eslora en km. Un puente a
// proa con sus tres consolas, un pasillo central con camarotes a los lados, la ingenieria a popa con
// el reactor, y la esclusa a babor. Cuanto mayor la clase, mas tramos de pasillo y mas alto el techo:
// un dron casi no tiene interior y una capital es una ciudad. Va en metros, con la proa hacia -Z.
DeckPlan MakeShipDeck(int shipClass, double lengthKm);
// El apartamento A y el vestibulo del anillo (Recorrido.h): sus choques y los elevadores de vuelta al casco.
DeckPlan MakeRingDeck();

// La consola a menos de range metros de at (en el suelo), o nullptr.
const DeckConsole* ConsoleNear(const DeckPlan& deck, const eps::Vec3d& at, double range);
// El sitio para comer o dormir a menos de range metros de at (en el suelo), o nullptr.
const DeckSpot* SpotNear(const DeckPlan& deck, const eps::Vec3d& at, double range);

// Alguien que no es el jugador: anda hasta un punto, espera y busca otro.
struct Person {
    eps::HumanoidState body;
    std::string name;
    eps::Vec3d goal;
    double wait = 0;           // segundos que le quedan parado
    double walked = 0;         // segundos andando hacia este punto
};

std::vector<Person> MakeCrew(const DeckPlan& deck, const eps::HumanoidRules& rules, int count, std::mt19937& rng);
void StepPerson(Person& p, const DeckPlan& deck, const eps::HumanoidRules& rules, double gravity, double dt, std::mt19937& rng);

// De metros de cubierta a km del mundo, respecto al origen de la cubierta. En el mundo, arriba es -Y.
inline eps::Vec3d DeckToWorld(const eps::Vec3d& metres) { return eps::Vec3d{metres.x, -metres.y, metres.z} * 0.001; }

}  // namespace game
