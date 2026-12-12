// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric

#ifndef CLMAPA_H_INCLUDED
#define CLMAPA_H_INCLUDED

#include "Globales.h" // Necesario para NodoSector
#include <vector>
#include <cmath>

class CMAPA {
private:
    vector<NodoSector*> galaxia;
    NodoSector* nodoInicial;

public:
    CMAPA();
    ~CMAPA();

    void Inicializar(int cantidadSistemas, int dificultad);
    void LimpiarMemoria();

    NodoSector* GetNodoInicial() const { return nodoInicial; }
    const vector<NodoSector*>& GetGalaxia() const { return galaxia; }

    float CalcularDistancia(NodoSector* a, NodoSector* b);
    NodoSector* ObtenerSectorPorID(int id);

private:
    NodoCuerpoCeleste* GenerarArbolSistema(int profundidad, int maxHijos);
    bool ValidarPosicion(float x, float y, float z);
};

#endif // CLMAPA_H_INCLUDED
