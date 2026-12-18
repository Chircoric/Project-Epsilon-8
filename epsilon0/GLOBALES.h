// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric

#ifndef GLOBALES_H_INCLUDED
#define GLOBALES_H_INCLUDED

#include <vector>
#include <string>

using namespace std;

// Constantes
const int SCREEN_W = 1920;
const int SCREEN_H = 1080;

// Enums
enum EstadoJuego {
    MENU_PRINCIPAL, MENU_JUGAR, MENU_ACCION_SLOT, MENU_CONFIRMAR_OVERWRITE,
    MENU_NUEVO_JUEGO, MENU_OPCIONES, MENU_CREDITOS,
    JUEGO_ACTIVO, MENU_PAUSA, MENU_MAPA, MENU_CONFIRMAR_SALIDA,
    ALERTA_ENEMIGO, COMBATE, VICTORIA_COMBATE, DERROTA_COMBATE, SALIR,
    COMBATE_BOSS, VICTORIA_BOSS,
    INICIANDO_WARP
};

enum TipoEstrella {
    E_HIPERGIGANTE, E_SUPERGIGANTE_LUM, E_SUPERGIGANTE_POCO_LUM, E_GIGANTE_LUM,
    E_GIGANTE, E_SUBGIGANTE, E_ENANA, E_ENANA_BLANCA, E_SUBENANA,
    E_MAGNETAR, E_NEUTRONES, E_AGUJERO_NEGRO
};

enum TipoCuerpo {
    NADA, SOL_CENTRAL, PLANETA_ROCOSO, GIGANTE_GASEOSO, LUNA,
    ESTACION_ESPACIAL, ANOMALIA, ENEMIGO_CUERPO, ASTEROIDE
};

// Configs
struct ConfiguracionPartida {
    int cantidadSistemas = 30;
    int dificultad = 1;
};

struct OpcionesGlobales {
    float volumenMusica = 1.0f;
    float volumenSFX = 1.0f;
    int brillo = 10;
    bool pantallaCompleta = true;
};

struct PosicionNave {
    float x, y, z;
    float yaw, pitch;
};

// Estructuras del Mapa
struct NodoCuerpoCeleste {
    TipoCuerpo tipo;
    string nombre;

    // Datos Orbitales
    float radioOrbita;
    float anguloOrbita;
    float velocidadOrbita;
    float tamanio;

    vector<NodoCuerpoCeleste*> orbitas;

    NodoCuerpoCeleste(TipoCuerpo t, string n, float r, float v, float s)
        : tipo(t), nombre(n), radioOrbita(r), anguloOrbita(0), velocidadOrbita(v), tamanio(s) {}
};

struct NodoSector {
    int id;
    float x, y, z;
    bool visitado;
    TipoEstrella tipoEstrella;

    // VARIABLES QUE FALTABAN:
    float densidadNebulosa;
    NodoCuerpoCeleste* estrellaCentral;
    vector<NodoCuerpoCeleste*> planetas;

    vector<NodoSector*> conexiones;

    NodoSector(int _id, float _x, float _y, float _z)
        : id(_id), x(_x), y(_y), z(_z), visitado(false), tipoEstrella(E_ENANA),
          densidadNebulosa(0.0f), estrellaCentral(nullptr) {}
};

struct DatosJugador {
    int puntuacion = 0;
    int clicksTotales = 0;
    NodoSector* sectorActual = nullptr;
    NodoCuerpoCeleste* cuerpoActual = nullptr;
    PosicionNave posicion;
};

struct DatosCombate {
    int tipoEnemigo;
    int clicksRequeridos;
    int clicksActuales;
    float tiempoTotal;
    float tiempoRestante;
    bool enemigoEncontrado;
    float enemyYaw;
    float enemyPitch;
};

#endif // GLOBALES_H_INCLUDED
