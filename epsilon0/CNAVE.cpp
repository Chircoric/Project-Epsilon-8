// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric

#include "CNAVE.h"
/*#include <iostream>

using namespace std;

bool CNave::Mover(const CMAPA& mapa) {
    int nuevaX = posicion.x;
    int nuevaY = posicion.y;
    int nuevaZ = posicion.z;
    int ori = posicion.orientacion;

    // 1. CHEQUEO DE COLISIÓN
    // Verifica si hay pared en la dirección actual (incluyendo techo/piso)
    if (mapa.ObtenerContenido(posicion.x, posicion.y, posicion.z, ori) == 1) {
        cout << "Movimiento bloqueado: Pared/Obstaculo detectado." << endl;
        return false;
    }

    // 2. CALCULAR NUEVA POSICIÓN SEGÚN A DÓNDE MIRES
    switch (ori) {
        case 0: nuevaY++; break; // Norte
        case 1: nuevaX++; break; // Este
        case 2: nuevaY--; break; // Sur
        case 3: nuevaX--; break; // Oeste
        case 4: nuevaZ++; break; // Arriba (Mirando al techo)
        case 5: nuevaZ--; break; // Abajo (Mirando al piso)
        default: break;
    }

    // 3. CHEQUEO DE LÍMITES
    int limite = mapa.TamanoDeMapa();

    if (nuevaX >= limite || nuevaX < 0 ||
        nuevaY >= limite || nuevaY < 0 ||
        nuevaZ >= limite || nuevaZ < 0)
    {
        cout << "Movimiento bloqueado: Limites del sector." << endl;
        return false;
    }

    // 4. APLICAR MOVIMIENTO
    posicion.x = nuevaX;
    posicion.y = nuevaY;
    posicion.z = nuevaZ;

    cout << "Warp exitoso a: [" << posicion.x << ", " << posicion.y << ", " << posicion.z << "]" << endl;
    return true;
}

void CNave::RotarIzquierda() {
    // Si estamos mirando Arriba/Abajo, al rotar volvemos al horizonte
    if (posicion.orientacion > 3) {
        posicion.orientacion = ultimaOrientacionHorizontal;
    }

    // Rotación normal
    posicion.orientacion = (posicion.orientacion - 1 + 4) % 4;
    ultimaOrientacionHorizontal = posicion.orientacion;
}

void CNave::RotarDerecha() {
    // Si estamos mirando Arriba/Abajo, al rotar volvemos al horizonte
    if (posicion.orientacion > 3) {
        posicion.orientacion = ultimaOrientacionHorizontal;
    }

    // Rotación normal
    posicion.orientacion = (posicion.orientacion + 1) % 4;
    ultimaOrientacionHorizontal = posicion.orientacion;
}

void CNave::RotarArriba() {
    // Si ya miras arriba, no haces nada (o podrías dar la vuelta completa, pero dejémoslo simple)
    if (posicion.orientacion != 4) {
        // Guardamos la horizontal actual antes de mirar arriba
        if(posicion.orientacion <= 3) ultimaOrientacionHorizontal = posicion.orientacion;

        posicion.orientacion = 4; // 4 = Arriba
        cout << "Vista: ARRIBA" << endl;
    }
}

void CNave::RotarAbajo() {
    if (posicion.orientacion != 5) {
        if(posicion.orientacion <= 3) ultimaOrientacionHorizontal = posicion.orientacion;

        posicion.orientacion = 5; // 5 = Abajo
        cout << "Vista: ABAJO" << endl;
    }
}
*/
