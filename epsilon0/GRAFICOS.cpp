// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric

#include "GRAFICOS.h"
#include <allegro5/allegro.h>
#include <allegro5/allegro_primitives.h>
#include <iostream>
#include <algorithm>
#include <cmath>
#include <string>
#include <fstream>
#include <cstdlib>

using namespace std;

GRAFICOS::GRAFICOS() {
    imgCabina = nullptr; imgFondoPanoramico = nullptr;
    imgWarpStart = nullptr; imgWarpLoop = nullptr; imgWarpEnd = nullptr;

    fuenteData = nullptr; fuenteGrande = nullptr;
    screenW = 1920; screenH = 1080; fov = 800.0f;

    escalaGlobalAliens = 0.6f;
    sistemaApuntado = nullptr;
}

GRAFICOS::~GRAFICOS() { Limpiar(); }

// --- FUNCIÓN DE CARGA ROBUSTA ---
ALLEGRO_BITMAP* GRAFICOS::CargarImagenSegura(string ruta) {
    ALLEGRO_BITMAP* bmp = nullptr;

    // Rutas de búsqueda
    vector<string> posibles_rutas = {
        ruta,
        "../" + ruta,
        "../../" + ruta,
        "bin/Debug/" + ruta
    };

    for (const string& p : posibles_rutas) {
        bmp = al_load_bitmap(p.c_str());
        if (bmp) return bmp;
    }

    // No mostramos error en consola para no saturar si es un intento de generación
    return nullptr;
}

bool GRAFICOS::Inicializar(int w, int h) {
    screenW = w; screenH = h; fov = (float)w / 2.0f;

    // Función Lambda para Cargar o Generar (Resuelve el acceso a miembros privados)
    auto CargarOGenerar = [&](string nombreArchivo, string tipoAstro, int seed, ALLEGRO_BITMAP* fallback) -> ALLEGRO_BITMAP* {
        // 1. Intentar cargar
        string rutaRelativa = "assets/images/sprites/" + nombreArchivo;
        ALLEGRO_BITMAP* bmp = CargarImagenSegura(rutaRelativa);
        if (bmp) return bmp;

        // 2. Si no existe, llamar a Python
        cout << "[C++] Generando " << nombreArchivo << "..." << endl;

        // Ajuste de modo
        string modo = (tipoAstro == "yellow" || tipoAstro == "red" || tipoAstro == "blue" || tipoAstro == "neutron" || tipoAstro == "blackhole") ? "star" : "planet";

        string cmd = "python astro_gen_v2.py " + modo + " " + to_string(seed) + " " + tipoAstro + " \"" + rutaRelativa + "\"";

        // CORRECCIÓN WARNING: Usar el resultado o cast a void
        if (system(cmd.c_str()) != 0) {
            cout << "[AVISO] No se pudo ejecutar el script de Python." << endl;
        }

        // 3. Cargar de nuevo
        bmp = CargarImagenSegura(rutaRelativa);
        if (bmp) return bmp;

        // 4. Fallback
        if (fallback) return al_clone_bitmap(fallback);
        return nullptr;
    };

    // --- CARGA DE ASSETS ---
    imgCabina = CargarImagenSegura("assets/images/cockpit/cabina_sentinel.png");
    if(imgCabina) al_convert_mask_to_alpha(imgCabina, al_map_rgb(255, 255, 255));

    imgFondoPanoramico = CargarImagenSegura("assets/images/backgrounds/fondo_panoramico.png");
    if(!imgFondoPanoramico) {
        imgFondoPanoramico = al_create_bitmap(2048, 1024);
        al_set_target_bitmap(imgFondoPanoramico);
        al_clear_to_color(al_map_rgb(10, 10, 20));
        al_set_target_bitmap(al_get_backbuffer(al_get_current_display()));
    }

    imgWarpStart = CargarImagenSegura("assets/images/ui/warp_start.png");
    imgWarpLoop = CargarImagenSegura("assets/images/ui/warp_loop.png");
    imgWarpEnd = CargarImagenSegura("assets/images/ui/warp_end.png");

    // Fallbacks Warp
    if(!imgWarpStart) { imgWarpStart = al_create_bitmap(w, h); al_set_target_bitmap(imgWarpStart); al_clear_to_color(al_map_rgb(50,50,200)); al_set_target_bitmap(al_get_backbuffer(al_get_current_display())); }
    if(!imgWarpLoop) { imgWarpLoop = al_create_bitmap(w, h); al_set_target_bitmap(imgWarpLoop); al_clear_to_color(al_map_rgb(100,100,255)); al_set_target_bitmap(al_get_backbuffer(al_get_current_display())); }
    if(!imgWarpEnd) { imgWarpEnd = al_create_bitmap(w, h); al_set_target_bitmap(imgWarpEnd); al_clear_to_color(al_map_rgb(200,200,255)); al_set_target_bitmap(al_get_backbuffer(al_get_current_display())); }

    // --- CARGA DE ASTROS ---
    sEstrellas.amarilla = CargarOGenerar("sol_amarillo.png", "yellow", 100, nullptr);
    sEstrellas.roja     = CargarOGenerar("sol_rojo.png",     "red",    101, sEstrellas.amarilla);
    sEstrellas.azul     = CargarOGenerar("sol_azul.png",     "blue",   102, sEstrellas.amarilla);
    sEstrellas.neutrones= CargarOGenerar("sol_neutrones.png","neutron",103, sEstrellas.amarilla);
    sEstrellas.agujeroNegro = CargarOGenerar("agujero_negro.png", "blackhole", 104, sEstrellas.neutrones);

    sCuerpos.terra = CargarOGenerar("planeta_terra.png", "terran", 200, nullptr);
    sCuerpos.gas   = CargarOGenerar("planeta_gas.png",   "gas",    201, sCuerpos.terra);
    sCuerpos.lava  = CargarOGenerar("planeta_lava.png",  "lava",   202, sCuerpos.terra);

    sCuerpos.estacion = CargarImagenSegura("assets/images/sprites/estacion.png");
    if(!sCuerpos.estacion && sCuerpos.terra) sCuerpos.estacion = al_clone_bitmap(sCuerpos.terra);

    sCuerpos.asteroides = CargarImagenSegura("assets/images/sprites/asteroides.png");
    if(!sCuerpos.asteroides && sCuerpos.terra) sCuerpos.asteroides = al_clone_bitmap(sCuerpos.terra);

    // --- ALIENS (Carga con fallback de clonación manual) ---
    sAliens.alien1 = CargarImagenSegura("assets/images/sprites/alien_tipo1.png");
    if(!sAliens.alien1) sAliens.alien1 = CargarImagenSegura("assets/images/sprites/alien1.png");

    // Función local simple para clonar
    auto CargarOClonarAlien = [&](string ruta, ALLEGRO_BITMAP* base) -> ALLEGRO_BITMAP* {
        ALLEGRO_BITMAP* b = CargarImagenSegura(ruta);
        return b ? b : (base ? al_clone_bitmap(base) : nullptr);
    };

    sAliens.alien2 = CargarOClonarAlien("assets/images/sprites/alien2.png", sAliens.alien1);
    sAliens.alien3 = CargarOClonarAlien("assets/images/sprites/alien3.png", sAliens.alien1);
    sAliens.boss = CargarOClonarAlien("assets/images/sprites/boss.png", sAliens.alien1);
    sAliens.bossSecreto = CargarOClonarAlien("assets/images/sprites/boss_secreto.png", sAliens.alien1);

    fuenteData = al_load_font("assets/fonts/F1.ttf", 20, 0);
    fuenteGrande = al_load_font("assets/fonts/eyeclipse.ttf", 70, 0);
    if (!fuenteData) fuenteData = al_create_builtin_font();
    if (!fuenteGrande) fuenteGrande = al_create_builtin_font();

    InicializarEstrellas(400);
    return true;
}

void GRAFICOS::Limpiar() {
    if (imgCabina) al_destroy_bitmap(imgCabina);
    if (imgFondoPanoramico) al_destroy_bitmap(imgFondoPanoramico);
    if (imgWarpStart) al_destroy_bitmap(imgWarpStart);
    if (imgWarpLoop) al_destroy_bitmap(imgWarpLoop);
    if (imgWarpEnd) al_destroy_bitmap(imgWarpEnd);

    if (sEstrellas.amarilla) al_destroy_bitmap(sEstrellas.amarilla);
    if (sEstrellas.roja) al_destroy_bitmap(sEstrellas.roja);
    if (sEstrellas.azul) al_destroy_bitmap(sEstrellas.azul);
    if (sEstrellas.neutrones) al_destroy_bitmap(sEstrellas.neutrones);
    if (sEstrellas.agujeroNegro) al_destroy_bitmap(sEstrellas.agujeroNegro);

    if (sCuerpos.terra) al_destroy_bitmap(sCuerpos.terra);
    if (sCuerpos.gas) al_destroy_bitmap(sCuerpos.gas);
    if (sCuerpos.lava) al_destroy_bitmap(sCuerpos.lava);
    if (sCuerpos.estacion) al_destroy_bitmap(sCuerpos.estacion);
    if (sCuerpos.asteroides) al_destroy_bitmap(sCuerpos.asteroides);

    if (sAliens.alien1) al_destroy_bitmap(sAliens.alien1);
    if (sAliens.alien2) al_destroy_bitmap(sAliens.alien2);
    if (sAliens.alien3) al_destroy_bitmap(sAliens.alien3);
    if (sAliens.boss) al_destroy_bitmap(sAliens.boss);
    if (sAliens.bossSecreto) al_destroy_bitmap(sAliens.bossSecreto);

    if (fuenteData) al_destroy_font(fuenteData);
    if (fuenteGrande) al_destroy_font(fuenteGrande);
}

void GRAFICOS::InicializarEstrellas(int cantidad) {
    estrellasFondo.clear();
    for(int i=0; i<cantidad; i++) {
        ParticulaEstrella p;
        float theta = (float)(rand() % 628) / 100.0f;
        float phi = (float)(rand() % 314) / 100.0f;
        float radio = 2000.0f;
        p.x = radio * cos(theta);
        p.y = radio * sin(phi);
        p.velocidadTitileo = (float)(rand()%100)/1000.0f;
        p.tamanoBase = (rand() % 10 < 2) ? 3.0f : 1.0f;
        p.brillo = (rand() % 100) / 100.0f;
        estrellasFondo.push_back(p);
    }
}

void GRAFICOS::ActualizarEstrellas() {
    for(auto &p : estrellasFondo) {
        p.brillo += p.velocidadTitileo;
        if(p.brillo >= 1.0f || p.brillo <= 0.2f) p.velocidadTitileo *= -1;
    }
}

void GRAFICOS::DibujarSkybox(const CNave& nave, ALLEGRO_COLOR tinte) {
    if (!imgFondoPanoramico) return;
    float anguloX = nave.GetYaw() / (2 * ALLEGRO_PI);
    float anguloY = nave.GetPitch() / (2 * ALLEGRO_PI);
    int texW = al_get_bitmap_width(imgFondoPanoramico);
    int texH = al_get_bitmap_height(imgFondoPanoramico);
    float offsetX = fmod(anguloX * texW, (float)texW); if(offsetX < 0) offsetX += texW;
    float offsetY = fmod(anguloY * texH, (float)texH); if(offsetY < 0) offsetY += texH;
    float startX = -offsetX; float startY = -offsetY;
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) {
            float drawX = startX + (i * texW); float drawY = startY + (j * texH);
            if (drawX < screenW && drawX + texW > 0 && drawY < screenH && drawY + texH > 0)
                al_draw_tinted_bitmap(imgFondoPanoramico, tinte, drawX, drawY, 0);
        }
    }
}

void GRAFICOS::DibujarEstrellasOverlay(const CNave& nave) {
    float shiftX = (nave.GetYaw() / (2 * ALLEGRO_PI)) * 4096.0f;
    float shiftY = (nave.GetPitch() / (2 * ALLEGRO_PI)) * 2048.0f;
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_ONE);
    for (const auto& p : estrellasFondo) {
        float baseX = p.x - shiftX; float baseY = p.y - shiftY;
        float vW = 4096.0f; float vH = 2048.0f;
        float finalX = fmod(baseX, vW); if(finalX < 0) finalX += vW;
        float finalY = fmod(baseY, vH); if(finalY < 0) finalY += vH;
        for(int i=-1; i<=1; i++) {
            for(int j=-1; j<=1; j++) {
                float sx = finalX + (i * vW); float sy = finalY + (j * vH);
                if(sx > -50 && sx < screenW + 50 && sy > -50 && sy < screenH + 50) {
                    ALLEGRO_COLOR col = al_map_rgba_f(p.brillo, p.brillo, p.brillo, p.brillo);
                    if(p.esHeroica) {
                        al_draw_filled_circle(sx, sy, p.tamanoBase, col);
                        al_draw_circle(sx, sy, p.tamanoBase*2, al_map_rgba_f(p.brillo*0.3, p.brillo*0.3, 0.5, 0), 2);
                    } else al_draw_filled_circle(sx, sy, p.tamanoBase, col);
                }
            }
        }
    }
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, ALLEGRO_INVERSE_ALPHA);
}

PuntoProyectado GRAFICOS::CalcularProyeccion(float objX, float objY, float objZ, const CNave& nave) {
    float camX, camY, camZ; nave.GetPosicionAbsoluta(camX, camY, camZ);
    float dx = objX - camX; float dy = objY - camY; float dz = objZ - camZ;
    float yaw = nave.GetYaw(); float pitch = nave.GetPitch(); float roll = nave.GetRoll();
    float x1 = dx * cos(-yaw) - dz * sin(-yaw); float y1 = dy; float z1 = dx * sin(-yaw) + dz * cos(-yaw);
    float x2 = x1; float y2 = y1 * cos(-pitch) - z1 * sin(-pitch); float z2 = y1 * sin(-pitch) + z1 * cos(-pitch);
    float x3 = x2 * cos(-roll) - y2 * sin(-roll); float y3 = x2 * sin(-roll) + y2 * cos(-roll); float z3 = z2;
    if (z3 <= 1.0f) return {0, 0, 0, z3, false};
    float screenX = (x3 / z3) * fov + (screenW / 2.0f); float screenY = (y3 / z3) * fov + (screenH / 2.0f);
    float escala = 1000.0f / z3;
    if (escala > 100.0f) escala = 100.0f; if (escala < 1.0f) escala = 1.0f;
    return {screenX, screenY, escala, z3, true};
}

void GRAFICOS::DibujarCuerpoCeleste(NodoSector* nodo, float x, float y, float escala) {
    ALLEGRO_BITMAP* sprite = nullptr;
    ALLEGRO_COLOR haloColor = al_map_rgba(255,255,255,0);

    switch(nodo->tipoEstrella) {
        case E_HIPERGIGANTE:
        case E_SUPERGIGANTE_LUM:
        case E_GIGANTE_LUM:
        case E_GIGANTE:
            sprite = sEstrellas.azul;
            haloColor = al_map_rgba(50, 100, 255, 60);
            break;
        case E_SUBGIGANTE:
            sprite = sEstrellas.roja;
            haloColor = al_map_rgba(255, 50, 50, 50);
            break;
        case E_ENANA:
        case E_ENANA_BLANCA:
        case E_SUBENANA:
            sprite = sEstrellas.amarilla;
            haloColor = al_map_rgba(255, 200, 50, 60);
            break;
        case E_NEUTRONES:
        case E_MAGNETAR:
            sprite = sEstrellas.neutrones;
            haloColor = al_map_rgba(100, 255, 255, 80);
            break;
        case E_AGUJERO_NEGRO:
            sprite = sEstrellas.agujeroNegro;
            haloColor = al_map_rgba(200, 50, 200, 60);
            break;
        default:
            sprite = sEstrellas.amarilla;
            haloColor = al_map_rgba(255, 255, 200, 40);
            break;
    }

    if (sprite) {
        int sw = al_get_bitmap_width(sprite); int sh = al_get_bitmap_height(sprite);
        float escalaFinal = (escala * 4.0f) / (float)sw;
        float radio = (sw/2) * escalaFinal;

        float pulse = 1.0f + sin(al_get_time() * 2.0f) * 0.05f;
        al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_ONE);
        al_draw_filled_circle(x, y, radio * 1.5f * pulse, haloColor);
        al_draw_filled_circle(x, y, radio * 0.3f, al_map_rgba(255,255,255,40));
        al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_INVERSE_ALPHA);

        if (escala > 0.5f) {
            ALLEGRO_COLOR cOrbita = al_map_rgba(255, 255, 255, 30);
            float radioOrbita = (sw/2 * escalaFinal) * 2.5f;
            al_draw_ellipse(x, y, radioOrbita, radioOrbita * 0.3f, cOrbita, 1);
        }

        float rotacion = al_get_time() * 0.1f;
        al_draw_scaled_rotated_bitmap(sprite, sw/2, sh/2, x, y, escalaFinal, escalaFinal, rotacion, 0);

    } else {
        al_draw_filled_circle(x, y, 10 * escala, al_map_rgb(255, 10, 10));
        al_draw_text(fuenteData, al_map_rgb(255, 255, 255), x, y, ALLEGRO_ALIGN_CENTER, "MISSING SPRITE");
    }
}

void GRAFICOS::DibujarReticulaApuntado(float x, float y, const char* nombre, float distancia) {
    ALLEGRO_COLOR c = al_map_rgb(0, 255, 255);
    float t = al_get_time() * 2.0f;
    float off = 30.0f + sin(t) * 5.0f;
    al_draw_line(x - off, y, x - off + 15, y - 15, c, 2);
    al_draw_line(x - off, y, x - off + 15, y + 15, c, 2);
    al_draw_line(x + off, y, x + off - 15, y - 15, c, 2);
    al_draw_line(x + off, y, x + off - 15, y + 15, c, 2);
    al_draw_text(fuenteData, c, x, y - off - 30, ALLEGRO_ALIGN_CENTER, "DESTINO VALIDO");
    al_draw_textf(fuenteData, al_map_rgb(255, 255, 255), x, y - off - 10, ALLEGRO_ALIGN_CENTER, "DIST: %.0f AL", distancia);
    al_draw_text(fuenteData, al_map_rgb(255, 200, 0), x, y + off + 10, ALLEGRO_ALIGN_CENTER, "[ESPACIO] INICIAR SALTO");
}

void GRAFICOS::DibujarVista3D(const CNave& nave, const vector<NodoSector*>& galaxia, TipoEstrella tipoActual) {
    ALLEGRO_COLOR tinte = al_map_rgb(255, 255, 255);
    switch(tipoActual) {
        case E_HIPERGIGANTE:
        case E_GIGANTE: tinte = al_map_rgb(200, 230, 255); break;
        case E_ENANA: tinte = al_map_rgb(255, 255, 200); break;
        case E_NEUTRONES: tinte = al_map_rgb(100, 255, 255); break;
        case E_AGUJERO_NEGRO: tinte = al_map_rgb(150, 50, 50); break;
        default: tinte = al_map_rgb(255, 255, 255); break;
    }

    DibujarSkybox(nave, tinte);
    ActualizarEstrellas();
    DibujarEstrellasOverlay(nave);

    // NIEBLA
    NodoSector* actual = nave.GetUbicacion();
    if(actual) {
        float niebla = actual->densidadNebulosa;
        ALLEGRO_COLOR colorNiebla = al_map_rgba_f(0.8f*niebla, 0.4f*niebla, 0.1f*niebla, niebla*0.4f);
        al_draw_filled_rectangle(0, 0, screenW, screenH, colorNiebla);
    }

    sistemaApuntado = nullptr;
    float minDistCentro = 150.0f;
    float cx = screenW/2; float cy = screenH/2;

    if (actual) {
        for (NodoSector* vecino : actual->conexiones) {
            PuntoProyectado p = CalcularProyeccion(vecino->x, vecino->y, vecino->z, nave);

            if (p.visible) {
                 al_draw_line(cx, cy, p.x, p.y, al_map_rgba(50,100,200,30), 1);
            }

            if (p.visible && p.x > -200 && p.x < screenW + 200 && p.y > -200 && p.y < screenH + 200) {
                if(p.escala > 5.0f) {
                    al_draw_line(cx, cy+200, p.x, p.y, al_map_rgba(50,100,200,30), 1);
                }
                DibujarCuerpoCeleste(vecino, p.x, p.y, p.escala);

                float dx = p.x - (screenW / 2);
                float dy = p.y - (screenH / 2);
                float distCentro = sqrt(dx*dx + dy*dy);
                if (distCentro < minDistCentro) {
                    sistemaApuntado = vecino;
                    minDistCentro = distCentro;
                } else {
                    if(vecino->visitado) al_draw_textf(fuenteData, al_map_rgba(50,255,50,100), p.x, p.y+p.escala*2, ALLEGRO_ALIGN_CENTER, "SYS-%d", vecino->id);
                    else al_draw_textf(fuenteData, al_map_rgba(200,200,200,100), p.x, p.y+p.escala*2, ALLEGRO_ALIGN_CENTER, "???");
                }
            }
        }
    }

    if (sistemaApuntado) {
        PuntoProyectado p = CalcularProyeccion(sistemaApuntado->x, sistemaApuntado->y, sistemaApuntado->z, nave);
        float distFisica = sqrt(pow(sistemaApuntado->x - actual->x, 2) + pow(sistemaApuntado->y - actual->y, 2) + pow(sistemaApuntado->z - actual->z, 2));
        DibujarReticulaApuntado(p.x, p.y, "SISTEMA", distFisica);
    }
    DibujarInterfazCabina(nave);
}

void GRAFICOS::DibujarInterfazCabina(const CNave& nave) {
    if (imgCabina) {
        int bw = al_get_bitmap_width(imgCabina);
        int bh = al_get_bitmap_height(imgCabina);

        float nuevaAltura = screenH / 3.0f;
        float escalaX = (float)screenW / bw;
        float escalaY = nuevaAltura / bh;

        al_draw_scaled_bitmap(imgCabina, 0, 0, bw, bh, 0, screenH - nuevaAltura, bw * escalaX, bh * escalaY, 0);

        float hudY = screenH - nuevaAltura - 30;
        ALLEGRO_COLOR cHol = al_map_rgb(255, 120, 0);
        al_draw_textf(fuenteData, cHol, 50, hudY, 0, "RUMBO: %.0f | %.0f", nave.GetYaw()*57.29, nave.GetPitch()*57.29);
        al_draw_text(fuenteData, al_map_rgb(50, 200, 50), 50, 50, 0, "[M] MAPA TACTICO");

        float cx = screenW/2; float cy = screenH/2;
        al_draw_circle(cx, cy, 5, cHol, 2);
        al_draw_line(cx-20, cy, cx-10, cy, cHol, 2); al_draw_line(cx+10, cy, cx+20, cy, cHol, 2);
        al_draw_line(cx, cy-20, cx, cy-10, cHol, 2); al_draw_line(cx, cy+10, cx, cy+20, cHol, 2);
    }
}

void GRAFICOS::DibujarEnemigo(const CNave& nave, const DatosCombate& datos) {
    ALLEGRO_BITMAP* sprite = nullptr;
    if (datos.tipoEnemigo == 99) sprite = sAliens.bossSecreto;
    else if (datos.tipoEnemigo == 10) sprite = sAliens.boss;
    else if (datos.tipoEnemigo == 1) sprite = sAliens.alien1;
    else if (datos.tipoEnemigo == 2) sprite = sAliens.alien2;
    else sprite = sAliens.alien3;

    float yawPlayer = nave.GetYaw();
    float pitchPlayer = nave.GetPitch();
    float diffYaw = datos.enemyYaw - yawPlayer;
    float diffPitch = datos.enemyPitch - pitchPlayer;

    while (diffYaw > ALLEGRO_PI) diffYaw -= 2 * ALLEGRO_PI;
    while (diffYaw < -ALLEGRO_PI) diffYaw += 2 * ALLEGRO_PI;

    float x = (screenW / 2) + (diffYaw * fov);
    float y = (screenH / 2) + (diffPitch * fov);

    if (x > -400 && x < screenW + 400 && y > -400 && y < screenH + 400) {
        if (sprite) {
            int sw = al_get_bitmap_width(sprite);
            int sh = al_get_bitmap_height(sprite);
            float escalaFinal = (datos.tipoEnemigo >= 10 ? 1.5f : 0.8f) * escalaGlobalAliens;
            float time = al_get_time();
            float shakeX = (sin(time * 20) * 5);

            al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_ONE);
            al_draw_tinted_scaled_rotated_bitmap(sprite, al_map_rgba(255,0,0,100), sw/2, sh/2, x+shakeX+5, y, escalaFinal, escalaFinal, 0, 0);
            al_draw_tinted_scaled_rotated_bitmap(sprite, al_map_rgba(0,0,255,100), sw/2, sh/2, x+shakeX-5, y, escalaFinal, escalaFinal, 0, 0);
            al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, ALLEGRO_INVERSE_ALPHA);
            al_draw_scaled_rotated_bitmap(sprite, sw/2, sh/2, x+shakeX, y, escalaFinal, escalaFinal, 0, 0);
        } else {
            al_draw_filled_circle(x, y, 50, al_map_rgb(255, 0, 0));
        }

        if (abs(x - screenW/2) < 100 && abs(y - screenH/2) < 100) {
            al_draw_rectangle(x-50, y-50, x+50, y+50, al_map_rgb(255,0,0), 2);
            al_draw_text(fuenteData, al_map_rgb(255,0,0), x, y-70, ALLEGRO_ALIGN_CENTER, "TARGET LOCKED");
        }
    } else {
        float arrowX = screenW / 2;
        float arrowY = screenH / 2;
        float angle = atan2(y - screenH/2, x - screenW/2);
        float radiusX = screenW/2 - 50; float radiusY = screenH/2 - 50;
        arrowX += cos(angle) * radiusX; arrowY += sin(angle) * radiusY;
        al_draw_filled_circle(arrowX, arrowY, 10, al_map_rgba(255,0,0,150));
    }

    float pct = 1.0f - ((float)datos.clicksActuales / (float)datos.clicksRequeridos); if(pct<0) pct=0;
    float bx = (screenW-600)/2; float by = 150;
    al_draw_filled_rectangle(bx, by, bx+600, by+30, al_map_rgb(50,0,0));
    al_draw_filled_rectangle(bx, by, bx+(600*pct), by+30, al_map_rgb(255,50,50));
    al_draw_rectangle(bx, by, bx+600, by+30, al_map_rgb(255,255,255), 2);
    al_draw_textf(fuenteData, al_map_rgb(255, 100, 100), screenW/2, by-40, ALLEGRO_ALIGN_CENTER, "AMENAZA DETECTADA - %.1f s", datos.tiempoRestante);
    al_draw_textf(fuenteData, al_map_rgb(255, 255, 255), screenW/2, by+40, ALLEGRO_ALIGN_CENTER, "DISPAROS: %d", datos.clicksRequeridos - datos.clicksActuales);
}

void GRAFICOS::DibujarPantallaGameOver() {
    al_clear_to_color(al_map_rgb(20, 0, 0));
    al_draw_text(fuenteGrande, al_map_rgb(255, 0, 0), screenW/2, screenH/2 - 80, ALLEGRO_ALIGN_CENTER, "SEÑAL PERDIDA");
    al_draw_text(fuenteData, al_map_rgb(200, 200, 200), screenW/2, screenH/2 + 50, ALLEGRO_ALIGN_CENTER, "[ENTER] CARGAR / [ESC] SALIR");
}

void GRAFICOS::DibujarPantallaVictoria(int puntos) {
    al_draw_filled_rectangle(0, screenH/2-100, screenW, screenH/2+100, al_map_rgba(0,50,0,200));
    al_draw_text(fuenteGrande, al_map_rgb(100, 255, 100), screenW/2, screenH/2 - 40, ALLEGRO_ALIGN_CENTER, "AMENAZA ELIMINADA");
    al_draw_textf(fuenteData, al_map_rgb(255, 255, 255), screenW/2, screenH/2 + 40, ALLEGRO_ALIGN_CENTER, "+%d PUNTOS", puntos);
}

void GRAFICOS::ReproducirAnimacionWarp(ALLEGRO_DISPLAY* disp, float distancia, const CNave& nave) {
    if(!imgWarpStart || !imgWarpLoop || !imgWarpEnd) return;

    int totalFrames = (int)(distancia / 10.0f);
    if (totalFrames < 60) totalFrames = 60;
    if (totalFrames > 300) totalFrames = 300;

    int framesStart = totalFrames * 0.2;
    int framesLoop = totalFrames * 0.6;

    for(int i = 0; i < totalFrames; i++) {
        al_clear_to_color(al_map_rgb(0,0,0));
        ALLEGRO_BITMAP* currentFrame = nullptr;

        if (i < framesStart) currentFrame = imgWarpStart;
        else if (i < framesStart + framesLoop) {
            currentFrame = imgWarpLoop;
            float shake = (rand() % 10) - 5;
            al_draw_scaled_bitmap(currentFrame, 0, 0, al_get_bitmap_width(currentFrame), al_get_bitmap_height(currentFrame), shake, shake, screenW, screenH, 0);
            currentFrame = nullptr;
        } else {
            currentFrame = imgWarpEnd;
        }

        if (currentFrame) {
             al_draw_scaled_bitmap(currentFrame, 0, 0, al_get_bitmap_width(currentFrame), al_get_bitmap_height(currentFrame), 0, 0, screenW, screenH, 0);
        }

        DibujarInterfazCabina(nave);

        al_flip_display();
        al_rest(1.0 / 60.0);
    }
    al_clear_to_color(al_map_rgb(0,0,0));
    al_flip_display();
    al_rest(0.2);
}

void GRAFICOS::ActualizarEntorno(int, int, int, int) {}
void GRAFICOS::DibujarFondoEspacio() {}
void GRAFICOS::DibujarCabinaYHUD(const DatosJugador&, int) {}
