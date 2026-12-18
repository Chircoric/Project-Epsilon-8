// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric

#include <allegro5/allegro.h>
#include <allegro5/allegro_primitives.h>
#include <allegro5/allegro_image.h>
#include <allegro5/allegro_audio.h>
#include <allegro5/allegro_acodec.h>
#include <allegro5/allegro_font.h>
#include <allegro5/allegro_ttf.h>
#include <math.h>
#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <ctime>
#include <direct.h>

#include "Globales.h"
#include "MenuManager.h"
#include "CLMAPA.h"
#include "CNAVE.h"
#include "GRAFICOS.h"

#define GRAD_A_RAD(angle)((angle)*ALLEGRO_PI/180.0)

using namespace std;

// --- VARIABLES GLOBALES ---
ALLEGRO_BITMAP* fondoMenu = nullptr;
ALLEGRO_BITMAP* fondoZoom = nullptr;
ALLEGRO_BITMAP* spriteAlienUI = nullptr;

ALLEGRO_FONT* fuenteTitulo = nullptr;
ALLEGRO_FONT* fuenteSubtitulo = nullptr;
ALLEGRO_FONT* fuenteTexto = nullptr;

ALLEGRO_SAMPLE* musicaFondo = nullptr;
ALLEGRO_SAMPLE* sfxWarp = nullptr;
ALLEGRO_SAMPLE* sfxSelect = nullptr;
ALLEGRO_SAMPLE* sfxOpen = nullptr;
ALLEGRO_SAMPLE* sfxClose = nullptr;
ALLEGRO_SAMPLE* sfxHover = nullptr;
ALLEGRO_SAMPLE* sfxAlerta = nullptr;
ALLEGRO_SAMPLE* sfxLaser = nullptr;
ALLEGRO_SAMPLE* sfxHit = nullptr;

ALLEGRO_SAMPLE_INSTANCE* musicaInstance = nullptr;

DatosJugador jugador;
EstadoJuego estadoActual = MENU_PRINCIPAL;
EstadoJuego estadoAnteriorOpciones = MENU_PRINCIPAL;
ConfiguracionPartida configJuego;
OpcionesGlobales opcionesJuego;
int slotActual = 1;

long gameSeed = 0;
bool bossSecretoDerrotado = false;

DatosCombate combateActual;
MenuManager menuManager;
CMAPA mapa;
CNave nave;
GRAFICOS graficosJuego;

// --- FUNCIONES AUXILIARES ---

bool todosSistemasVisitados(const CMAPA& mapa) {
    const vector<NodoSector*>& galaxia = mapa.GetGalaxia();
    for(auto nodo : galaxia) {
        if(!nodo->visitado) return false;
    }
    return true;
}

// --- RESETEO DE COMBATE ---
void reiniciarDatosCombate() {
    combateActual.clicksActuales = 0;
    combateActual.enemigoEncontrado = false;
    combateActual.tiempoRestante = 10.0f;
    combateActual.enemyYaw = 0;
    combateActual.enemyPitch = 0;
}

// --- SISTEMA DE GUARDADO ---
void guardarJuego(int slot) {
    string nombreArchivo = "savegame_" + to_string(slot) + ".txt";
    ofstream archivo(nombreArchivo);
    if (archivo.is_open()) {
        int idSector = nave.GetUbicacion() ? nave.GetUbicacion()->id : 0;
        archivo << gameSeed << " " << bossSecretoDerrotado << endl;
        archivo << jugador.puntuacion << " " << jugador.clicksTotales << " "
                << idSector << " " << nave.GetYaw() << " " << nave.GetPitch() << " "
                << configJuego.cantidadSistemas << " " << configJuego.dificultad << endl;
        const vector<NodoSector*>& nodos = mapa.GetGalaxia();
        for(auto nodo : nodos) { archivo << nodo->visitado << " "; }
        archivo.close();
        cout << "Sistema: Juego guardado en slot " << slot << endl;
    }
}

bool cargarJuego(int slot) {
    string nombreArchivo = "savegame_" + to_string(slot) + ".txt";
    ifstream archivo(nombreArchivo);
    if (archivo.is_open()) {
        int idSector; float loadYaw, loadPitch;
        archivo >> gameSeed >> bossSecretoDerrotado;
        srand(gameSeed);
        archivo >> jugador.puntuacion >> jugador.clicksTotales >> idSector >> loadYaw >> loadPitch
                >> configJuego.cantidadSistemas >> configJuego.dificultad;
        mapa.Inicializar(configJuego.cantidadSistemas, configJuego.dificultad);
        NodoSector* sectorRecuperado = mapa.ObtenerSectorPorID(idSector);
        if (sectorRecuperado) nave.SetUbicacion(sectorRecuperado);
        else nave.SetUbicacion(mapa.GetNodoInicial());
        const vector<NodoSector*>& nodos = mapa.GetGalaxia();
        bool visitadoTemp;
        for(size_t i = 0; i < nodos.size(); i++) {
            if(archivo >> visitadoTemp) nodos[i]->visitado = visitadoTemp;
        }
        archivo.close();

        reiniciarDatosCombate();
        return true;
    }
    return false;
}

void verificarSaves(bool saves[4]) {
    for(int i=0; i<4; i++) {
        ifstream f("savegame_" + to_string(i+1) + ".txt");
        saves[i] = f.good();
    }
}

// --- INICIALIZACIÓN ---
bool iniciarAllegro() {
    if(!al_init()) return false;
    ALLEGRO_PATH *path = al_get_standard_path(ALLEGRO_RESOURCES_PATH);
    al_change_directory(al_path_cstr(path, '/'));
    al_destroy_path(path);
    if(!al_install_keyboard()) return false;
    if(!al_install_mouse()) return false;
    if(!al_init_primitives_addon()) return false;
    if(!al_init_image_addon()) return false;
    if(!al_init_font_addon()) return false;
    if(!al_init_ttf_addon()) return false;
    if(!al_install_audio()) return false;
    if(!al_init_acodec_addon()) return false;
    return true;
}

// FUNCION DE AYUDA PARA ENCONTRAR PREFIJO
string GetAssetsPrefix() {
    if (al_filename_exists("assets/images/ui/menu_fondo_principal.png")) return "";
    if (al_filename_exists("../assets/images/ui/menu_fondo_principal.png")) return "../";
    if (al_filename_exists("../../assets/images/ui/menu_fondo_principal.png")) return "../../";
    return "";
}

void cargarRecursos() {
    string prefix = GetAssetsPrefix();

    fondoMenu = al_load_bitmap((prefix + "assets/images/ui/menu_fondo_principal.png").c_str());
    if (!fondoMenu) fondoMenu = al_load_bitmap((prefix + "assets/images/ui/menu_fondo_principal.jpg").c_str());

    fondoZoom = al_load_bitmap((prefix + "assets/images/ui/fondo_zoom.png").c_str());
    if(!fondoZoom) fondoZoom = al_clone_bitmap(fondoMenu);

    spriteAlienUI = al_load_bitmap((prefix + "assets/images/sprites/alien_tipo1.png").c_str());

    fuenteTitulo = al_load_font((prefix + "assets/fonts/eyeclipse.ttf").c_str(), 60, 0);
    fuenteSubtitulo = al_load_font((prefix + "assets/fonts/scifi_subtitle.ttf").c_str(), 48, 0);
    fuenteTexto = al_load_font((prefix + "assets/fonts/F1.ttf").c_str(), 32, 0);

    if(!fuenteTitulo) fuenteTitulo = al_create_builtin_font();
    if(!fuenteSubtitulo) fuenteSubtitulo = al_create_builtin_font();
    if(!fuenteTexto) fuenteTexto = al_create_builtin_font();

    al_reserve_samples(16);
    musicaFondo = al_load_sample((prefix + "assets/music/musica_fondo.ogg").c_str());
    sfxWarp = al_load_sample((prefix + "assets/music/warp_sfx.ogg").c_str());
    sfxSelect = al_load_sample((prefix + "assets/music/sfx_select.ogg").c_str());
    sfxOpen = al_load_sample((prefix + "assets/music/sfx_open.ogg").c_str());
    sfxClose = al_load_sample((prefix + "assets/music/sfx_close.ogg").c_str());
    sfxHover = al_load_sample((prefix + "assets/music/sfx_hover.ogg").c_str());
    if(!sfxHover) sfxHover = al_load_sample((prefix + "assets/music/sfx_select.ogg").c_str());
    sfxAlerta = al_load_sample((prefix + "assets/music/sfx_alerta.ogg").c_str());
    sfxLaser = al_load_sample((prefix + "assets/music/sfx_laser.ogg").c_str());
    sfxHit = al_load_sample((prefix + "assets/music/sfx_hit.ogg").c_str());

    if(musicaFondo) {
        musicaInstance = al_create_sample_instance(musicaFondo);
        al_set_sample_instance_playmode(musicaInstance, ALLEGRO_PLAYMODE_LOOP);
        al_attach_sample_instance_to_mixer(musicaInstance, al_get_default_mixer());
        al_play_sample_instance(musicaInstance);
    }

    menuManager.configurarRecursos(
        fuenteTitulo, fuenteSubtitulo, fuenteTexto,
        fondoMenu, fondoZoom, spriteAlienUI,
        sfxSelect, sfxOpen, sfxClose, sfxHover,
        sfxAlerta, sfxLaser, sfxHit
    );

    if (!graficosJuego.Inicializar(SCREEN_W, SCREEN_H)) cout << "Error inicializando graficos." << endl;
}

void limpiar() {
    graficosJuego.Limpiar();
    if(fondoMenu) al_destroy_bitmap(fondoMenu);
    if(fondoZoom) al_destroy_bitmap(fondoZoom);
    if(spriteAlienUI) al_destroy_bitmap(spriteAlienUI);
    if(musicaFondo) al_destroy_sample(musicaFondo);
    if(musicaInstance) al_destroy_sample_instance(musicaInstance);
}

void iniciarCombate(int tipoEnemigo, int direccion) {
    combateActual.tipoEnemigo = tipoEnemigo;
    combateActual.enemigoEncontrado = false;
    combateActual.clicksActuales = 0;

    combateActual.enemyYaw = (float)(rand() % 628) / 100.0f;
    combateActual.enemyPitch = (float)((rand() % 100) - 50) / 100.0f;

    float multDif = configJuego.dificultad;
    if (tipoEnemigo == 99) { combateActual.clicksRequeridos = 50 * multDif; combateActual.tiempoTotal = 25.0f; }
    else if (tipoEnemigo == 10) { combateActual.clicksRequeridos = 30 * multDif; combateActual.tiempoTotal = 20.0f; }
    else { combateActual.clicksRequeridos = 10 * multDif; combateActual.tiempoTotal = 8.0f; }

    combateActual.tiempoRestante = 5.0f;
    estadoActual = ALERTA_ENEMIGO;
    if(sfxAlerta) al_play_sample(sfxAlerta, opcionesJuego.volumenSFX, 0.0, 1.0, ALLEGRO_PLAYMODE_LOOP, NULL);
}

// --- SISTEMA DE VIAJE ---
void ejecutarViaje(NodoSector* destino) {
    if (!destino) return;

    if (estadoActual == COMBATE || estadoActual == ALERTA_ENEMIGO) return;

    float dist = mapa.CalcularDistancia(nave.GetUbicacion(), destino);

    if(sfxWarp) al_play_sample(sfxWarp, opcionesJuego.volumenSFX, 0.0, 1.0, ALLEGRO_PLAYMODE_ONCE, NULL);

    graficosJuego.ReproducirAnimacionWarp(al_get_current_display(), dist, nave);

    nave.ViajarA(destino);
    destino->visitado = true;

    if (destino == mapa.GetNodoInicial() && todosSistemasVisitados(mapa) && !bossSecretoDerrotado) {
         destino->tipoEstrella = E_AGUJERO_NEGRO; iniciarCombate(99, 0);
    } else if (destino->tipoEstrella == E_NEUTRONES || destino->tipoEstrella == E_MAGNETAR) {
        iniciarCombate(10, 0);
    }
    else {
        if (rand() % 100 < 30) iniciarCombate(1, 0);
    }
}

int main() {
    if(!iniciarAllegro()) return -1;

    // --- CORRECCIÓN CRÍTICA DE RUTA (BUSCA EL DIRECTORIO RAIZ) ---
    // Si el ejecutable está en una subcarpeta (bin/Debug), intenta subir dos niveles.
    if (!al_filename_exists("assets/images/ui/menu_fondo_principal.png")) {
        if (!al_change_directory("../")) {
             al_change_directory("../../");
        }
    }

    if (opcionesJuego.pantallaCompleta) al_set_new_display_flags(ALLEGRO_FULLSCREEN_WINDOW);
    else al_set_new_display_flags(ALLEGRO_WINDOWED);
    ALLEGRO_DISPLAY* display = al_create_display(SCREEN_W, SCREEN_H);
    al_set_window_title(display, "PROYECTO EPSILON: FINAL");

    ALLEGRO_EVENT_QUEUE* queue = al_create_event_queue();
    ALLEGRO_TIMER* timer = al_create_timer(1.0 / 60.0);
    al_register_event_source(queue, al_get_display_event_source(display));
    al_register_event_source(queue, al_get_keyboard_event_source());
    al_register_event_source(queue, al_get_mouse_event_source());
    al_register_event_source(queue, al_get_timer_event_source(timer));

    cargarRecursos();
    al_start_timer(timer);
    bool running = true; bool redraw = true; bool saves[4]; int pasoConfig = 0;

    int centroX = SCREEN_W / 2;
    int centroY = SCREEN_H / 2;
    bool mouseAtrapado = false;

    ALLEGRO_MOUSE_STATE mouseState;
    ALLEGRO_KEYBOARD_STATE keyState;

    while(running) {
        ALLEGRO_EVENT ev;
        al_wait_for_event(queue, &ev);
        if(ev.type == ALLEGRO_EVENT_DISPLAY_CLOSE) running = false;

        else if(ev.type == ALLEGRO_EVENT_TIMER) {
            redraw = true;

            // CONTROL DE MOUSE
            if (estadoActual == JUEGO_ACTIVO) {
                if (!mouseAtrapado) {
                    al_hide_mouse_cursor(display);
                    al_set_mouse_xy(display, centroX, centroY);
                    mouseAtrapado = true;
                }

                al_get_mouse_state(&mouseState);
                int dx = mouseState.x - centroX;
                int dy = mouseState.y - centroY;

                if (dx != 0 || dy != 0) {
                    float sens = 0.002f;
                    nave.RotarYaw(dx * sens);
                    nave.RotarPitch(dy * sens);
                    al_set_mouse_xy(display, centroX, centroY);
                }

                al_get_keyboard_state(&keyState);
                if (al_key_down(&keyState, ALLEGRO_KEY_W)) nave.Acelerar(0.01f);
                if (al_key_down(&keyState, ALLEGRO_KEY_S)) nave.Acelerar(-0.01f);
                if (al_key_down(&keyState, ALLEGRO_KEY_A)) nave.RotarYaw(0.02f);
                if (al_key_down(&keyState, ALLEGRO_KEY_D)) nave.RotarYaw(-0.02f);

                nave.ActualizarFisica();
            }
            // COMBATE 360
            else if (estadoActual == COMBATE || estadoActual == ALERTA_ENEMIGO) {
                 if (!mouseAtrapado) {
                    al_hide_mouse_cursor(display);
                    al_set_mouse_xy(display, centroX, centroY);
                    mouseAtrapado = true;
                }
                al_get_mouse_state(&mouseState);
                int dx = mouseState.x - centroX;
                int dy = mouseState.y - centroY;
                if (dx != 0 || dy != 0) {
                    nave.RotarYaw(dx * 0.002f);
                    nave.RotarPitch(dy * 0.002f);
                    al_set_mouse_xy(display, centroX, centroY);
                }
            }
            else {
                if (mouseAtrapado) {
                    al_show_mouse_cursor(display);
                    mouseAtrapado = false;
                }
            }
        }

        if(musicaInstance) al_set_sample_instance_gain(musicaInstance, opcionesJuego.volumenMusica);
        menuManager.actualizarVolumenSFX(opcionesJuego.volumenSFX);

        // ESTADOS
        if(estadoActual == MENU_PRINCIPAL) {
            estadoAnteriorOpciones = MENU_PRINCIPAL;
            estadoActual = menuManager.manejarInputPrincipal(ev);
            if(estadoActual == MENU_JUGAR) verificarSaves(saves);
            if(estadoActual == SALIR) running = false;
        }
        else if(estadoActual == MENU_JUGAR) estadoActual = menuManager.manejarInputSeleccionSlot(ev, slotActual, saves);
        else if(estadoActual == MENU_ACCION_SLOT) {
            EstadoJuego res = menuManager.manejarInputAccionSlot(ev);
            if (res == JUEGO_ACTIVO) {
                 if(cargarJuego(slotActual)) estadoActual = JUEGO_ACTIVO; else estadoActual = MENU_PRINCIPAL;
            } else estadoActual = res;
        }
        else if(estadoActual == MENU_CONFIRMAR_OVERWRITE) estadoActual = menuManager.manejarInputOverwrite(ev);
        else if(estadoActual == MENU_NUEVO_JUEGO) {
            estadoActual = menuManager.manejarInputNuevoJuego(ev, configJuego, pasoConfig);
            if(estadoActual == JUEGO_ACTIVO) {
                gameSeed = time(0); srand(gameSeed);
                mapa.Inicializar(configJuego.cantidadSistemas, configJuego.dificultad);
                nave.SetUbicacion(mapa.GetNodoInicial());
                jugador.puntuacion = 0; jugador.clicksTotales = 0;
                guardarJuego(slotActual);
            }
        }
        else if(estadoActual == MENU_OPCIONES) {
            estadoActual = menuManager.manejarInputOpciones(ev, opcionesJuego, display);
            if(estadoActual == MENU_PRINCIPAL && estadoAnteriorOpciones == MENU_PAUSA) estadoActual = MENU_PAUSA;
        }
        else if(estadoActual == MENU_PAUSA) {
            estadoAnteriorOpciones = MENU_PAUSA;
            EstadoJuego res = menuManager.manejarInputPausa(ev);
            if(res == MENU_PAUSA && menuManager.GetSeleccionActual() == 1) {
                guardarJuego(slotActual);
            }
            estadoActual = res;
        }
        else if(estadoActual == MENU_CONFIRMAR_SALIDA) estadoActual = menuManager.manejarInputConfirmacion(ev);
        else if(estadoActual == MENU_CREDITOS) estadoActual = menuManager.manejarInputCreditos(ev);
        else if(estadoActual == MENU_MAPA) {
            EstadoJuego resultado = menuManager.manejarInputMapa(ev, jugador);
            if (resultado == INICIANDO_WARP) {
                NodoSector* target = menuManager.GetNodoDestino();
                ejecutarViaje(target);
                estadoActual = JUEGO_ACTIVO;
            }
            else {
                estadoActual = resultado;
            }
        }

        else if (estadoActual == ALERTA_ENEMIGO) {
            combateActual.tiempoRestante -= 1.0/60.0;
            if (combateActual.tiempoRestante <= 0) { estadoActual = COMBATE; combateActual.tiempoRestante = combateActual.tiempoTotal; }
        }
        else if (estadoActual == COMBATE) {
             combateActual.tiempoRestante -= 1.0/60.0;
             if (combateActual.tiempoRestante <= 0) estadoActual = DERROTA_COMBATE;

             if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && ev.mouse.button == 1) {
                 if(sfxLaser) al_play_sample(sfxLaser, opcionesJuego.volumenSFX, 0.0, 1.0, ALLEGRO_PLAYMODE_ONCE, NULL);
                 al_rest(0.07);

                 float diffYaw = fabs(combateActual.enemyYaw - nave.GetYaw());
                 while(diffYaw > ALLEGRO_PI) diffYaw -= 2*ALLEGRO_PI;
                 diffYaw = fabs(diffYaw);
                 float diffPitch = fabs(combateActual.enemyPitch - nave.GetPitch());

                 if (diffYaw < 0.2f && diffPitch < 0.2f) {
                     combateActual.clicksActuales++;
                     if(sfxHit) al_play_sample(sfxHit, opcionesJuego.volumenSFX, 0.0, 1.0, ALLEGRO_PLAYMODE_ONCE, NULL);
                 }

                 if (combateActual.clicksActuales >= combateActual.clicksRequeridos) {
                     estadoActual = VICTORIA_COMBATE;
                     if(combateActual.tipoEnemigo == 99) bossSecretoDerrotado = true;
                 }
             }
        }
        else if (estadoActual == DERROTA_COMBATE) {
            if (ev.type == ALLEGRO_EVENT_KEY_DOWN) {
                if (ev.keyboard.keycode == ALLEGRO_KEY_ENTER) {
                    cargarJuego(slotActual);
                    reiniciarDatosCombate();
                    estadoActual = JUEGO_ACTIVO;
                }
                if (ev.keyboard.keycode == ALLEGRO_KEY_ESCAPE) {
                    reiniciarDatosCombate();
                    estadoActual = MENU_PRINCIPAL;
                }
            }
        }
        else if (estadoActual == VICTORIA_COMBATE) {
            if (ev.type == ALLEGRO_EVENT_KEY_DOWN || ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN) {
                estadoActual = JUEGO_ACTIVO;
                jugador.puntuacion += 100 * configJuego.dificultad;
            }
        }

        else if(estadoActual == JUEGO_ACTIVO) {
            jugador.sectorActual = nave.GetUbicacion();
            if (ev.type == ALLEGRO_EVENT_KEY_DOWN) {
                if(ev.keyboard.keycode == ALLEGRO_KEY_ESCAPE) { menuManager.resetearSeleccion(); estadoActual = MENU_PAUSA; }
                if(ev.keyboard.keycode == ALLEGRO_KEY_G) guardarJuego(slotActual);

                if(ev.keyboard.keycode == ALLEGRO_KEY_M) {
                    menuManager.resetearSeleccion();
                    estadoActual = MENU_MAPA;
                }

                if(ev.keyboard.keycode == ALLEGRO_KEY_SPACE) {
                    NodoSector* objetivo = graficosJuego.GetSistemaApuntado();
                    if(objetivo) {
                        ejecutarViaje(objetivo);
                    }
                }
            }
        }

        if(redraw && al_is_event_queue_empty(queue)) {
            redraw = false;
            al_clear_to_color(al_map_rgb(0,0,0));

            if(estadoActual != MENU_MAPA) {
                menuManager.dibujarSoloEstrellas();
                if (menuManager.actualizarLogicaAnimaciones(estadoActual)) {}
            }

            if (estadoActual == JUEGO_ACTIVO || estadoActual == ALERTA_ENEMIGO ||
                estadoActual == COMBATE || estadoActual == VICTORIA_COMBATE ||
                estadoActual == MENU_PAUSA || estadoActual == MENU_CONFIRMAR_SALIDA ||
                (estadoActual == MENU_OPCIONES && estadoAnteriorOpciones == MENU_PAUSA))
            {
                TipoEstrella tipo = E_ENANA;
                if(nave.GetUbicacion()) tipo = nave.GetUbicacion()->tipoEstrella;

                graficosJuego.DibujarVista3D(nave, mapa.GetGalaxia(), tipo);

                if(estadoActual == COMBATE || estadoActual == ALERTA_ENEMIGO) {
                    graficosJuego.DibujarEnemigo(nave, combateActual);
                }
            }
            else if (estadoActual == DERROTA_COMBATE) graficosJuego.DibujarPantallaGameOver();
            else if (estadoActual == VICTORIA_COMBATE) graficosJuego.DibujarPantallaVictoria(100);
            else if (estadoActual != MENU_MAPA) menuManager.dibujarFondoMenu(estadoActual == MENU_PRINCIPAL);

            if(estadoActual == MENU_PRINCIPAL) menuManager.dibujarBotonesPrincipales();
            else if(estadoActual == MENU_JUGAR) menuManager.dibujarMenuSeleccionSlot(saves);
            else if(estadoActual == MENU_ACCION_SLOT) menuManager.dibujarMenuAccionSlot(slotActual);
            else if(estadoActual == MENU_CONFIRMAR_OVERWRITE) menuManager.dibujarConfirmacionOverwrite();
            else if(estadoActual == MENU_NUEVO_JUEGO) menuManager.dibujarConfiguracionNuevoJuego(configJuego, pasoConfig);
            else if(estadoActual == MENU_OPCIONES) { if(estadoAnteriorOpciones != MENU_PAUSA) menuManager.dibujarMarcoHolografico(); menuManager.dibujarOpciones(opcionesJuego); }
            else if(estadoActual == MENU_CREDITOS) menuManager.dibujarCreditos();
            else if(estadoActual == MENU_PAUSA) menuManager.dibujarMenuPausa();
            else if(estadoActual == MENU_CONFIRMAR_SALIDA) menuManager.dibujarConfirmacionSalida();
            else if(estadoActual == MENU_MAPA) menuManager.dibujarMapaTactico(mapa, jugador);

            if (opcionesJuego.brillo < 10) {
                al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_INVERSE_ALPHA);
                al_draw_filled_rectangle(0, 0, SCREEN_W, SCREEN_H, al_map_rgba(0, 0, 0, (10 - opcionesJuego.brillo) * 25));
            }
            al_flip_display();
        }
    }
    limpiar();
    al_destroy_display(display); al_destroy_event_queue(queue); al_destroy_timer(timer);
    return 0;
}
