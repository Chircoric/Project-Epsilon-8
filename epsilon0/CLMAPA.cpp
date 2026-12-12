// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric

#include "CLMAPA.h"
#include <iostream>
#include <cstdlib>
#include <ctime>
#include <string>
#include <algorithm>
#include <cmath>

using namespace std;

CMAPA::CMAPA() : nodoInicial(nullptr) {}

CMAPA::~CMAPA() {
    LimpiarMemoria();
}

void BorrarCuerpos(NodoCuerpoCeleste* nodo) {
    if (!nodo) return;
    for (auto hijo : nodo->orbitas) BorrarCuerpos(hijo);
    delete nodo;
}

void CMAPA::LimpiarMemoria() {
    for (auto sector : galaxia) {
        if(sector->estrellaCentral) BorrarCuerpos(sector->estrellaCentral);
        // Los planetas de la rama principal serán borrados con estrellaCentral si se implementa como arbol.
        // Asumiendo que la estructura es plana para esta versión de CLMAPA:
        for(auto p : sector->planetas) BorrarCuerpos(p);
        delete sector;
    }
    galaxia.clear();
    nodoInicial = nullptr;
}

float CMAPA::CalcularDistancia(NodoSector* a, NodoSector* b) {
    return sqrt(pow(b->x - a->x, 2) + pow(b->y - a->y, 2) + pow(b->z - a->z, 2));
}

// Función auxiliar para saber si estamos en la "Zona Segura" (Lejos del centro)
bool EsZonaHabitable(float x, float y, float z) {
    float dist = sqrt(x*x + y*y + z*z);
    return (dist > 800.0f); // 800 unidades de radio como zona peligrosa central
}

// Genera un planeta con propiedades orbitales aleatorias
NodoCuerpoCeleste* GenerarPlaneta(float distanciaBase, TipoCuerpo tipo) {
    float velocidad = (float)((rand() % 100) - 50) / 2000.0f; // Lento, entre -0.025 y +0.025
    if (abs(velocidad) < 0.005f) velocidad = 0.01f;
    float size = 0.5f + (rand()%20)/10.0f;

    return new NodoCuerpoCeleste(tipo, "Planeta", distanciaBase, velocidad, size);
}

void CMAPA::Inicializar(int cantidadSistemas, int dificultad) {
    LimpiarMemoria();
    cout << "Generando Universo Procedural..." << endl;

    // 1. Generar Sistemas Galácticos (Misma lógica de expansión)
    NodoSector* origen = new NodoSector(0, 0, 0, 0);
    galaxia.push_back(origen);
    int intentos = 0;

    while (galaxia.size() < (size_t)cantidadSistemas && intentos < 100000) {
        intentos++;
        float rango = 600.0f + (galaxia.size() * 60.0f);
        float rx = (float)(rand() % (int)(rango * 2)) - rango;
        float ry = (float)(rand() % (int)(rango)) - (rango/2);
        float rz = (float)(rand() % (int)(rango * 2)) - rango;

        NodoSector* padre = nullptr;
        bool colision = false;

        for(auto n : galaxia) {
            float d = sqrt(pow(n->x - rx, 2) + pow(n->y - ry, 2) + pow(n->z - rz, 2));
            if(d < 100.0f) { colision = true; break; }
        }
        if(colision) continue;

        vector<NodoSector*> pool = galaxia;
        random_shuffle(pool.begin(), pool.end());
        for(auto p : pool) {
            float d = sqrt(pow(p->x - rx, 2) + pow(p->y - ry, 2) + pow(p->z - rz, 2));
            if(d >= 100.0f && d <= 400.0f && p->conexiones.size() < 4) {
                padre = p; break;
            }
        }

        if(padre) {
            NodoSector* nuevo = new NodoSector(galaxia.size(), rx, ry, rz);
            nuevo->conexiones.push_back(padre);
            padre->conexiones.push_back(nuevo);
            galaxia.push_back(nuevo);
        }
    }

    // 2. Llenar cada sistema con su Estrella y Ramas (Planetas)
    if (galaxia.empty()) return;
    nodoInicial = galaxia[0];
    nodoInicial->visitado = true;

    for(auto sector : galaxia) {
        float distCentro = sqrt(sector->x*sector->x + sector->y*sector->y + sector->z*sector->z);

        // Calcular Densidad de Nebulosa (0.0 a 1.0)
        sector->densidadNebulosa = 1.0f - (distCentro / 1500.0f);
        if (sector->densidadNebulosa < 0) sector->densidadNebulosa = 0;

        // Tipo de estrella según la zona
        if (EsZonaHabitable(sector->x, sector->y, sector->z)) {
            // Zona Habitable (Bordes): Más Soles estables
            int r = rand() % 100;
            if (r < 50) sector->tipoEstrella = E_ENANA;
            else if (r < 80) sector->tipoEstrella = E_SUBGIGANTE;
            else sector->tipoEstrella = E_GIGANTE;
        } else {
            // Zona Central (Nebulosa): Gigantes, Agujeros, Radiación
            int r = rand() % 100;
            if(r < 40) sector->tipoEstrella = E_GIGANTE_LUM;
            else if(r < 70) sector->tipoEstrella = E_NEUTRONES;
            else sector->tipoEstrella = E_AGUJERO_NEGRO;
        }

        // Estrella central (Posición 0,0,0 local)
        sector->estrellaCentral = new NodoCuerpoCeleste(SOL_CENTRAL, "Estrella", 0, 0, 5.0f);

        // Generar ramas (1 a 12 planetas)
        int numPlanetas = 1 + rand() % 12;
        float distAcumulada = 300.0f; // Empezar lejos de la estrella

        for(int i=0; i<numPlanetas; i++) {
            distAcumulada += 150.0f + (rand() % 200); // Separación entre órbitas

            TipoCuerpo tipoP = GIGANTE_GASEOSO; // Base
            if (EsZonaHabitable(sector->x, sector->y, sector->z) && rand()%10 > 3) {
                 tipoP = PLANETA_ROCOSO; // Terra solo en zona habitable
            } else if (rand()%10 > 6) {
                 tipoP = ENEMIGO_CUERPO; // Más nidos enemigos en el centro
            }

            NodoCuerpoCeleste* p = GenerarPlaneta(distAcumulada, tipoP);
            p->anguloOrbita = (float)(rand() % 628) / 100.0f;
            sector->planetas.push_back(p);
        }
    }

    cout << "Galaxia generada: " << galaxia.size() << " sistemas." << endl;
}

NodoSector* CMAPA::ObtenerSectorPorID(int id) {
    if (id >= 0 && id < (int)galaxia.size()) return galaxia[id];
    return nullptr;
}
