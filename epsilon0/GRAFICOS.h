// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric

#ifndef GRAFICOS_H_INCLUDED
#define GRAFICOS_H_INCLUDED

#include <allegro5/allegro.h>
#include <allegro5/allegro_font.h>
#include <vector>
#include <string>
#include "Globales.h" // Para NodoSector y Tipos
#include "CNAVE.h"    // Para CNave

using namespace std;

// Estructuras de utilidad
struct PuntoProyectado {
    float x, y, escala, profundidad;
    bool visible;
};

// ESTRUCTURA QUE FALTABA
struct ParticulaEstrella {
    float x, y;
    float tamanoBase;
    float brillo;
    float velocidadTitileo;
    bool esHeroica;
};

// Estructuras para organizar los sprites
struct SpritesEstrellas {
    ALLEGRO_BITMAP* amarilla = nullptr;
    ALLEGRO_BITMAP* roja = nullptr;
    ALLEGRO_BITMAP* azul = nullptr;
    ALLEGRO_BITMAP* neutrones = nullptr;
    ALLEGRO_BITMAP* agujeroNegro = nullptr;
};

struct SpritesCuerpos {
    ALLEGRO_BITMAP* terra = nullptr;
    ALLEGRO_BITMAP* gas = nullptr;
    ALLEGRO_BITMAP* lava = nullptr;
    ALLEGRO_BITMAP* estacion = nullptr;
    ALLEGRO_BITMAP* asteroides = nullptr;
};

struct SpritesAliens {
    ALLEGRO_BITMAP* alien1 = nullptr;
    ALLEGRO_BITMAP* alien2 = nullptr;
    ALLEGRO_BITMAP* alien3 = nullptr;
    ALLEGRO_BITMAP* boss = nullptr;
    ALLEGRO_BITMAP* bossSecreto = nullptr;
};

class GRAFICOS {
private:
    ALLEGRO_BITMAP* imgCabina;
    ALLEGRO_BITMAP* imgFondoPanoramico;

    // Imágenes de Warp
    ALLEGRO_BITMAP* imgWarpStart;
    ALLEGRO_BITMAP* imgWarpLoop;
    ALLEGRO_BITMAP* imgWarpEnd;

    // Sprites organizados
    SpritesEstrellas sEstrellas;
    SpritesCuerpos sCuerpos;
    SpritesAliens sAliens;

    ALLEGRO_FONT* fuenteData;
    ALLEGRO_FONT* fuenteGrande;
    int screenW, screenH;
    float fov;

    // VECTOR QUE FALTABA
    vector<ParticulaEstrella> estrellasFondo;

    float escalaGlobalAliens;
    NodoSector* sistemaApuntado; // Puntero al sistema bajo la mira

public:
    GRAFICOS();
    ~GRAFICOS();

    bool Inicializar(int w = 1920, int h = 1080);
    void Limpiar();

    void DibujarVista3D(const CNave& nave, const vector<NodoSector*>& galaxia, TipoEstrella tipoActual);
    void DibujarEnemigo(int tipoEnemigo, int clicksActuales, int clicksTotales, float tiempoRestante);
    void DibujarEnemigo(const CNave& nave, const DatosCombate& datos); // Sobrecarga para 360

    void DibujarPantallaGameOver();
    void DibujarPantallaVictoria(int puntos);

    void InicializarEstrellas(int cantidad);
    void ActualizarEstrellas();

    void ReproducirAnimacionWarp(ALLEGRO_DISPLAY* disp, float distancia, const CNave& nave);
    void SetEscalaAliens(float nuevaEscala) { escalaGlobalAliens = nuevaEscala; }

    NodoSector* GetSistemaApuntado() const { return sistemaApuntado; }

    // Legacy
    void ActualizarEntorno(int x, int y, int z, int ori);
    void DibujarFondoEspacio();
    void DibujarCabinaYHUD(const DatosJugador& j, int enemigo);

private:
    ALLEGRO_BITMAP* CargarImagenSegura(string ruta);
    PuntoProyectado CalcularProyeccion(float objX, float objY, float objZ, const CNave& nave);
    void DibujarSkybox(const CNave& nave, ALLEGRO_COLOR tinte);

    // FUNCIÓN QUE FALTABA DECLARAR
    void DibujarEstrellasOverlay(const CNave& nave);

    void DibujarInterfazCabina(const CNave& nave);
    void DibujarCuerpoCeleste(NodoSector* nodo, float x, float y, float escala);
    void DibujarReticulaApuntado(float x, float y, const char* nombre, float distancia);
};

#endif // GRAFICOS_H_INCLUDED
