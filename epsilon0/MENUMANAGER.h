// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric

#ifndef MENUMANAGER_H_INCLUDED
#define MENUMANAGER_H_INCLUDED

#include <allegro5/allegro.h>
#include <allegro5/allegro_font.h>
#include <allegro5/allegro_audio.h>
#include <allegro5/allegro_primitives.h>
#include <vector>
#include <string>
#include "Globales.h"
#include "CLMAPA.h"

using namespace std;

struct Star { float x, y, alpha, speed, size; bool increasing; };
struct Point2D { float x, y; float z_depth; bool visible; };

class MenuManager {
private:
    ALLEGRO_FONT* fuenteTitulo;
    ALLEGRO_FONT* fuenteSubtitulo;
    ALLEGRO_FONT* fuenteOpcion;

    // IMAGENES
    ALLEGRO_BITMAP* imgFondoNebulosa;
    ALLEGRO_BITMAP* imgFondoZoom;
    ALLEGRO_BITMAP* spriteAlienForContour;

    ALLEGRO_SAMPLE* sndSelect;
    ALLEGRO_SAMPLE* sndHover;
    ALLEGRO_SAMPLE* sndOpen;
    ALLEGRO_SAMPLE* sndClose;
    ALLEGRO_SAMPLE* sndAlerta;
    ALLEGRO_SAMPLE* sndLaser;
    ALLEGRO_SAMPLE* sndDisparo;

    vector<Star> estrellas;
    int seleccionActual;
    float volumenSFXActual;
    float animTime;

    // Variables animación
    float scanProgress;
    int scanTextIndex;
    float scanLineY;

    float hudRotation1;
    float hudRotation2;
    float hudRotation3;

    float mapRotX;
    float mapRotY;
    float mapZoom;

    NodoSector* nodoHover;
    NodoSector* nodoDestino;

    bool mouseDragging;
    int lastMouseX; int lastMouseY;
    int mouseX; int mouseY;
    bool mouseClicked;
    bool mouseClickedOnce;

    float transicionProgress;
    bool isClosing;
    EstadoJuego pendingState;

public:
    MenuManager();
    ~MenuManager();

    void configurarRecursos(ALLEGRO_FONT* t, ALLEGRO_FONT* s, ALLEGRO_FONT* o,
                            ALLEGRO_BITMAP* fNormal, ALLEGRO_BITMAP* fZoom, ALLEGRO_BITMAP* sAlien,
                            ALLEGRO_SAMPLE* s1, ALLEGRO_SAMPLE* s2, ALLEGRO_SAMPLE* s3,
                            ALLEGRO_SAMPLE* sHover,
                            ALLEGRO_SAMPLE* sAlerta, ALLEGRO_SAMPLE* sLaser, ALLEGRO_SAMPLE* sHit);

    void actualizarVolumenSFX(float volumen);
    bool actualizarLogicaAnimaciones(EstadoJuego& estadoGlobal);
    void iniciarCierre(EstadoJuego siguienteEstado);

    void initStars(int cantidad);
    void dibujarSoloEstrellas();
    void dibujarFondoMenu(bool animado);

    // Visuales
    void dibujarMarcoHolografico();
    void dibujarEnfoqueHolografico();
    void dibujarTrapecioHolo(float x, float y, float w, float h, ALLEGRO_COLOR cBorde, ALLEGRO_COLOR cRelleno, float corte, bool relleno);
    void dibujarDetalleNebulosa(float alpha);

    // --- ESTAS SON LAS FUNCIONES ACTUALIZADAS ---
    void dibujarScopeCentral(float cx, float cy, ALLEGRO_BITMAP* imgZoom);
    // Se añade el parametro alpha con valor por defecto
    void dibujarContornoNave(float cx, float cy, ALLEGRO_FONT* font, float alpha = 1.0f);

    // UI
    bool dibujarBoton(int x, int y, int w, int h, const char* texto, int id, bool centrado = false, bool animarLateral = true);
    bool dibujarBotonPeque(int x, int y, int w, int h, const char* texto, bool activo);
    void dibujarVentana(int x, int y, int w, int h, const char* titulo);

    // Pantallas
    void dibujarBotonesPrincipales();
    void dibujarMenuSeleccionSlot(bool saves[4]);
    void dibujarMenuAccionSlot(int slot);
    void dibujarConfirmacionOverwrite();
    void dibujarConfiguracionNuevoJuego(const ConfiguracionPartida& config, int paso);
    void dibujarOpciones(const OpcionesGlobales& opciones);
    void dibujarCreditos();
    void dibujarMenuPausa();
    void dibujarConfirmacionSalida();

    // MAPA
    void dibujarMapaTactico(const CMAPA& mapa, const DatosJugador& jugador);
    NodoSector* GetNodoDestino() const { return nodoDestino; }
    int GetSeleccionActual() const { return seleccionActual; }

    // Combate
    void dibujarAlertaEnemigo(float tiempoRestante);
    void dibujarHUDCombate(const DatosCombate& datos);
    void dibujarPantallaDerrota();
    void dibujarPantallaVictoria(int puntosGanados);

    // Inputs
    EstadoJuego manejarInputPrincipal(const ALLEGRO_EVENT& ev);
    EstadoJuego manejarInputSeleccionSlot(const ALLEGRO_EVENT& ev, int& slotSeleccionado, bool saves[4]);
    EstadoJuego manejarInputAccionSlot(const ALLEGRO_EVENT& ev);
    EstadoJuego manejarInputOverwrite(const ALLEGRO_EVENT& ev);
    EstadoJuego manejarInputNuevoJuego(const ALLEGRO_EVENT& ev, ConfiguracionPartida& config, int& paso);
    EstadoJuego manejarInputOpciones(const ALLEGRO_EVENT& ev, OpcionesGlobales& opciones, ALLEGRO_DISPLAY* display);
    EstadoJuego manejarInputCreditos(const ALLEGRO_EVENT& ev);
    EstadoJuego manejarInputPausa(const ALLEGRO_EVENT& ev);
    EstadoJuego manejarInputConfirmacion(const ALLEGRO_EVENT& ev);
    EstadoJuego manejarInputMapa(const ALLEGRO_EVENT& ev, const DatosJugador& jugador);

    void resetearSeleccion();
    void updateMousePos(int x, int y) { mouseX = x; mouseY = y; }

    friend class GRAFICOS;

private:
    void updateStars();
    void playSound(int tipo);
    void abrirAyudaExterna();
    Point2D proyectar3D(float x, float y, float z, int centroX, int centroY);
    bool isMouseOver(int x, int y, int w, int h);
};

#endif // MENUMANAGER_H_INCLUDED
