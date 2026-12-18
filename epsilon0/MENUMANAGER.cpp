// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric

/*#include "MenuManager.h"
#include <iostream>
#include <cstring>
#include <string>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <algorithm>

using namespace std;

// --- COLORES GLOBALES ---
const ALLEGRO_COLOR HOLO_ORANGE = al_map_rgb(255, 170, 30);
const ALLEGRO_COLOR HOLO_ORANGE_DIM = al_map_rgb(180, 110, 10);
const ALLEGRO_COLOR HOLO_RED_CLICK = al_map_rgb(255, 50, 50);
const ALLEGRO_COLOR HOLO_BG_SHADOW = al_map_rgba(5, 2, 0, 200);
const ALLEGRO_COLOR HOLO_GREEN = al_map_rgb(50, 255, 50);
const ALLEGRO_COLOR HOLO_CYAN = al_map_rgb(0, 255, 255);
const ALLEGRO_COLOR HOLO_GOLD = al_map_rgb(255, 215, 0);
const ALLEGRO_COLOR HOLO_GRAY_UNVISITED = al_map_rgb(60, 60, 65);

// 1. Barrido de Escaneo Rápido
void dibujarBarridoEscaneo(float w, float h, float time) {
    if (time < 9.0f || time > 10.0f) return;
    float progress = (time - 9.0f) / 1.0f;
    float scanY = h * progress;
    al_draw_line(0, scanY, w, scanY, al_map_rgb(255, 200, 50), 1);
    al_draw_filled_rectangle(0, scanY - 40, w, scanY, al_map_rgba(255, 100, 0, 20)); // Estela tenue
}

// 2. HUD Overlay
void dibujarHUDCombateOverlay(float cx, float cy, ALLEGRO_COLOR c, float expansion) {
    if (expansion <= 0.01f) return;
    float gap = 50.0f * expansion;
    float len = 150.0f * expansion;
    al_draw_line(cx - gap - len, cy, cx - gap, cy, c, 2);
    al_draw_line(cx + gap, cy, cx + gap + len, cy, c, 2);
    al_draw_line(cx, cy - gap - (len/2), cx, cy - gap, c, 2);
    al_draw_line(cx, cy + gap, cx, cy + gap + (len/2), c, 2);
    for(int i=1; i<=3; i++) {
        float off = i * 40.0f * expansion;
        al_draw_line(cx - gap - off, cy - 10, cx - gap - off, cy + 10, c, 1);
        al_draw_line(cx + gap + off, cy - 10, cx + gap + off, cy + 10, c, 1);
    }
}

MenuManager::MenuManager() :
    fuenteTitulo(nullptr), fuenteSubtitulo(nullptr), fuenteOpcion(nullptr),
    imgFondoNebulosa(nullptr), imgFondoZoom(nullptr), spriteAlienForContour(nullptr),
    sndSelect(nullptr), sndHover(nullptr), sndOpen(nullptr), sndClose(nullptr),
    sndAlerta(nullptr), sndLaser(nullptr), sndDisparo(nullptr),
    seleccionActual(-1), volumenSFXActual(1.0f), animTime(0.0f),
    scanProgress(0.0f), scanTextIndex(0), scanLineY(0.0f),
    hudRotation1(0.0f), hudRotation2(0.0f), hudRotation3(0.0f),
    mapRotX(30.0f), mapRotY(45.0f), mapZoom(0.8f),
    nodoHover(nullptr), nodoDestino(nullptr),
    mouseDragging(false), lastMouseX(0), lastMouseY(0),
    mouseX(0), mouseY(0),
    mouseClicked(false), mouseClickedOnce(false),
    transicionProgress(0.0f), isClosing(false),
    pendingState(JUEGO_ACTIVO)
{
    srand(time(0));
}

MenuManager::~MenuManager() {}

void MenuManager::configurarRecursos(ALLEGRO_FONT* t, ALLEGRO_FONT* s, ALLEGRO_FONT* o,
                                     ALLEGRO_BITMAP* fNormal, ALLEGRO_BITMAP* fZoom, ALLEGRO_BITMAP* sAlien,
                                     ALLEGRO_SAMPLE* s1, ALLEGRO_SAMPLE* s2, ALLEGRO_SAMPLE* s3,
                                     ALLEGRO_SAMPLE* sHover,
                                     ALLEGRO_SAMPLE* sAlerta, ALLEGRO_SAMPLE* sLaser, ALLEGRO_SAMPLE* sHit) {
    fuenteTitulo = t; fuenteSubtitulo = s; fuenteOpcion = o;
    imgFondoNebulosa = fNormal;
    imgFondoZoom = fZoom;
    spriteAlienForContour = sAlien;
    sndSelect = s1; sndOpen = s2; sndClose = s3; sndHover = sHover;
    sndAlerta = sAlerta; sndLaser = sLaser; sndDisparo = sHit;
    initStars(200);
}

void MenuManager::actualizarVolumenSFX(float volumen) { volumenSFXActual = volumen; }

void MenuManager::playSound(int tipo) {
    if(tipo==0 && sndSelect) al_play_sample(sndSelect, volumenSFXActual, 0.0, 1.0, ALLEGRO_PLAYMODE_ONCE, NULL);
    if(tipo==1 && sndOpen) al_play_sample(sndOpen, volumenSFXActual, 0.0, 1.0, ALLEGRO_PLAYMODE_ONCE, NULL);
    if(tipo==2 && sndClose) al_play_sample(sndClose, volumenSFXActual, 0.0, 1.0, ALLEGRO_PLAYMODE_ONCE, NULL);
    if(tipo==3 && sndHover) al_play_sample(sndHover, volumenSFXActual * 0.6f, 0.0, 1.0, ALLEGRO_PLAYMODE_ONCE, NULL);
}

bool MenuManager::actualizarLogicaAnimaciones(EstadoJuego& estadoGlobal) {
    float dt = 1.0f / 60.0f;
    animTime += dt;
    if (animTime > 30.0f) animTime = 0.0f;

    if (animTime > 15.0f && animTime < 25.0f) {
        if ((int)(animTime * 60) % 2 == 0) scanTextIndex++;
    } else {
        scanTextIndex = 0;
    }

    hudRotation1 += 0.005f;
    hudRotation2 -= 0.003f;

    if (!isClosing) {
        if (transicionProgress < 1.0f) { transicionProgress += 0.05f; if (transicionProgress > 1.0f) transicionProgress = 1.0f; }
    } else {
        if (transicionProgress > 0.0f) {
            transicionProgress -= 0.05f;
            if (transicionProgress <= 0.0f) {
                transicionProgress = 0.0f;
                estadoGlobal = pendingState;
                isClosing = false;
                return true;
            }
        }
    }
    return false;
}

void MenuManager::iniciarCierre(EstadoJuego siguienteEstado) {
    isClosing = true; pendingState = siguienteEstado; playSound(2);
}

void MenuManager::initStars(int cantidad) {
    estrellas.clear();
    for(int i=0; i<cantidad; i++) {
        Star s; s.x = rand()%1920; s.y = rand()%1080;
        s.alpha = (rand()%100)/100.0f; s.speed = 0.005f + ((rand()%100)/5000.0f);
        s.increasing = (rand()%2==0); s.size = (rand()%10>8)?2.0f:1.0f;
        estrellas.push_back(s);
    }
}

void MenuManager::updateStars() {
    for(auto &s : estrellas) {
        if(s.increasing) { s.alpha += s.speed; if(s.alpha >= 1.0f) { s.alpha=1.0f; s.increasing=false; } }
        else { s.alpha -= s.speed; if(s.alpha <= 0.1f) { s.alpha=0.1f; s.increasing=true; } }
    }
}

void MenuManager::dibujarSoloEstrellas() {
    updateStars();
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, ALLEGRO_ONE);
    for(const auto &s : estrellas) al_draw_filled_circle(s.x, s.y, s.size, al_map_rgba_f(s.alpha, s.alpha, s.alpha, s.alpha));
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_INVERSE_ALPHA);
}

void MenuManager::dibujarTrapecioHolo(float x, float y, float w, float h, ALLEGRO_COLOR cBorde, ALLEGRO_COLOR cRelleno, float corte, bool relleno) {
    float pts[] = { x + corte, y, x + w, y, x + w, y + h - corte, x + w - corte, y + h, x, y + h, x, y + corte };
    if (relleno) {
        ALLEGRO_VERTEX v[8];
        ALLEGRO_COLOR cSombra = al_map_rgba(0, 0, 0, 220);
        v[0].x = x + w/2; v[0].y = y + h/2; v[0].z = 0; v[0].color = cSombra;
        for(int i=0; i<6; i++) { v[i+1].x = pts[i*2]; v[i+1].y = pts[i*2+1]; v[i+1].z = 0; v[i+1].color = cRelleno; }
        v[7] = v[1];
        al_draw_prim(v, NULL, NULL, 0, 8, ALLEGRO_PRIM_TRIANGLE_FAN);
    } else {
        al_draw_polygon(pts, 6, ALLEGRO_LINE_JOIN_BEVEL, cBorde, 2.0f, 0.0f);
        al_draw_line(x, y+corte, x+corte, y, cBorde, 3.0f);
        al_draw_line(x+w, y+h-corte, x+w-corte, y+h, cBorde, 3.0f);
    }
}

void MenuManager::dibujarDetalleNebulosa(float alpha) {
    float targetW = 650;
    float targetH = 350;
    float finalX = 80;
    float finalY = 1080 - 400;

    // Animación de construcción
    float uiBuild = min(1.0f, alpha * 5.0f);

    // Animación de salida (Sincronizada con el resto)
    if (animTime > 25.0f) {
        uiBuild = alpha; // Usar el alpha global de fadeout
    }

    float currentW = targetW * uiBuild;
    float currentH = targetH * uiBuild;
    float centerX = finalX + targetW / 2;
    float centerY = finalY + targetH / 2;
    float drawX = centerX - currentW / 2;
    float drawY = centerY - currentH / 2;

    ALLEGRO_COLOR c = al_map_rgba_f(1.0f, 0.6f, 0.2f, uiBuild);
    ALLEGRO_COLOR cBg = al_map_rgba_f(0.1f, 0.05f, 0.0f, uiBuild * 0.5f);

    if (uiBuild > 0.01f) {
        dibujarTrapecioHolo(drawX, drawY, currentW, currentH, c, cBg, 20.0f, true);
        dibujarTrapecioHolo(drawX, drawY, currentW, currentH, c, cBg, 20.0f, false);
    }

    float centerScreenX = 1920/2; float centerScreenY = 1080/2;
    if (uiBuild > 0.5f) {
        ALLEGRO_COLOR cLine = al_map_rgba_f(1.0f, 0.6f, 0.2f, uiBuild * 0.5f);
        float endX = drawX + currentW;
        float endY = drawY;
        al_draw_line(centerScreenX - 300, centerScreenY + 200, endX, endY, cLine, 2);
        al_draw_filled_circle(endX, endY, 4, cLine);
    }

    if (uiBuild > 0.9f) {
        ALLEGRO_COLOR cText = al_map_rgba_f(1.0f, 0.5f, 0.0f, uiBuild);
        ALLEGRO_COLOR cGold = al_map_rgba_f(1.0f, 0.84f, 0.0f, uiBuild);

        al_draw_text(fuenteSubtitulo, cText, finalX + 30, finalY + 20, 0, "ANALISIS SECTOR N-42");

        string bloque1 =
            ">> CLASE: REMANENTE SUPERNOVA\n"
            ">> ESTADO: EXPANSION ACTIVA\n"
            ">> COMPONENTES DETECTADOS:";

        string bloque2 =
            "- HIDROGENO (70%)\n"
            "- HELIO (28%)\n"
            "- PARTICULAS AU (ORO)";

        al_draw_multiline_text(fuenteOpcion, cText, finalX + 30, finalY + 70, targetW - 60, 35, 0, bloque1.c_str());

        if (scanTextIndex > (int)bloque1.length()) {
            al_draw_multiline_text(fuenteOpcion, cGold, finalX + 50, finalY + 220, targetW - 60, 35, 0, bloque2.c_str());
        }
    }
}

void MenuManager::dibujarScopeCentral(float cx, float cy, ALLEGRO_BITMAP* imgZoom) {
    float expansion = 0.0f;
    float zoomLevel = 1.0f;

    if (animTime > 10.0f && animTime <= 15.0f) {
        expansion = (animTime - 10.0f) / 5.0f;
        zoomLevel = 1.0f + (expansion * 19.0f);
    } else if (animTime > 15.0f && animTime <= 25.0f) {
        expansion = 1.0f;
        zoomLevel = 20.0f;
    }

    // Fase 5: Salida
    if (animTime > 25.0f) {
        float exitTime = (animTime - 25.0f) / 1.0f;
        expansion = 1.0f - exitTime;
        zoomLevel = 20.0f - (exitTime * 19.0f);
        if (expansion < 0.0f) expansion = 0.0f;
    }

    float scopeW = 900; float scopeH = 500;
    float uiSize = min(1.0f, expansion * 10.0f);
    if (animTime > 25.0f) uiSize = expansion;

    float currentW = scopeW * uiSize;
    float currentH = scopeH * uiSize;
    float scopeX = cx - currentW / 2;
    float scopeY = cy - currentH / 2;

    ALLEGRO_COLOR c = al_map_rgba_f(1.0f, 0.6f, 0.1f, uiSize);

    // 1. Zoom
    if (imgZoom && uiSize > 0.05f) {
        al_set_clipping_rectangle(scopeX + 5, scopeY + 5, currentW - 10, currentH - 10);
        int bw = al_get_bitmap_width(imgZoom);
        int bh = al_get_bitmap_height(imgZoom);
        float scaleX = (1920.0f / bw) * zoomLevel;
        float scaleY = (1080.0f / bh) * zoomLevel;
        al_draw_scaled_rotated_bitmap(imgZoom, bw / 2, bh / 2, cx, cy, scaleX, scaleY, 0, 0);
        al_reset_clipping_rectangle();
    }

    // 2. Interfaz
    if (uiSize > 0.1f) {
        al_draw_rectangle(scopeX, scopeY, scopeX + currentW, scopeY + currentH, c, 2);

        float corner = 40;
        al_draw_line(scopeX, scopeY + corner, scopeX, scopeY, c, 5); al_draw_line(scopeX, scopeY, scopeX + corner, scopeY, c, 5);
        al_draw_line(scopeX + currentW - corner, scopeY, scopeX + currentW, scopeY, c, 5); al_draw_line(scopeX + currentW, scopeY, scopeX + currentW, scopeY + corner, c, 5);
        al_draw_line(scopeX, scopeY + currentH - corner, scopeX, scopeY + currentH, c, 5); al_draw_line(scopeX, scopeY + currentH, scopeX + corner, scopeY + currentH, c, 5);
        al_draw_line(scopeX + currentW - corner, scopeY + currentH, scopeX + currentW, scopeY + currentH, c, 5); al_draw_line(scopeX + currentW, scopeY + currentH - corner, scopeX + currentW, scopeY + currentH, c, 5);

        al_draw_line(cx - 30, cy, cx + 30, cy, c, 2);
        al_draw_line(cx, cy - 30, cx, cy + 30, c, 2);

        dibujarHUDCombateOverlay(cx, cy, al_map_rgba_f(1.0f, 0.6f, 0.2f, uiSize * 0.5f), uiSize);

        if (uiSize > 0.8f) {
            float barX = scopeX + currentW + 15;
            float barY = scopeY;
            float barW = 20;
            float barH = currentH;

            al_draw_rectangle(barX, barY, barX + barW, barY + barH, c, 2);
            float fillH = barH * expansion;
            if(fillH > barH) fillH = barH;

            al_draw_filled_rectangle(barX + 4, barY + barH - fillH + 4, barX + barW - 4, barY + barH - 4, c);
            al_draw_textf(al_create_builtin_font(), c, barX + 30, barY + barH - fillH, 0, "x%.1f", zoomLevel);
            al_draw_text(al_create_builtin_font(), c, scopeX + 10, scopeY - 20, 0, "[ OPTICAL ZOOM ARRAY ]");
        }
    }
}

// CORRECCIÓN: NAVE SINCRONIZADA Y VISIBLE
void MenuManager::dibujarContornoNave(float cx, float cy, ALLEGRO_FONT* font, float alpha) {
    // Si la fase de zoom está terminando (animTime > 24.0), cortamos el alpha
    if (animTime > 24.0f) {
        alpha = 0.0f; // Forzar desaparición ANTES de que el zoom se vaya
    }

    if (alpha <= 0.01f) return;

    ALLEGRO_COLOR cGlow = al_map_rgba_f(1.0f, 0.2f, 0.2f, alpha);

    // Posición dentro del Scope
    float dx = cx + 250;
    float dy = cy + 50;

    // --- FALLBACK ---
    if (!spriteAlienForContour) {
        al_draw_rectangle(dx - 50, dy - 25, dx + 50, dy + 25, cGlow, 3);
        al_draw_text(font, cGlow, dx, dy - 60, ALLEGRO_ALIGN_CENTER, "TARGET LOCKED");
    }
    else {
        int sw = al_get_bitmap_width(spriteAlienForContour);
        int sh = al_get_bitmap_height(spriteAlienForContour);
        float scale = 0.8f;
        float drawX = dx - (sw * scale) / 2;
        float drawY = dy - (sh * scale) / 2;

        // Mezcla para silueta roja plana
        al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, ALLEGRO_ONE);
        ALLEGRO_COLOR cSolid = al_map_rgba_f(alpha * 0.8f, 0.0f, 0.0f, alpha); // Solo rojo puro

        // Dibujo
        al_draw_tinted_scaled_rotated_bitmap(spriteAlienForContour, cSolid, 0, 0, drawX, drawY, scale, scale, 0, 0);
        al_draw_tinted_scaled_rotated_bitmap(spriteAlienForContour, cSolid, 0, 0, drawX-2, drawY, scale, scale, 0, 0);
        al_draw_tinted_scaled_rotated_bitmap(spriteAlienForContour, cSolid, 0, 0, drawX+2, drawY, scale, scale, 0, 0);

        al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_INVERSE_ALPHA);
    }

    // --- CUADRO DE DIÁLOGO "???" ---
    float dialogX = dx + 60;
    float dialogY = dy - 80;

    al_draw_filled_rectangle(dialogX, dialogY, dialogX + 100, dialogY + 40, al_map_rgba(0, 0, 0, 200 * alpha));
    al_draw_rectangle(dialogX, dialogY, dialogX + 100, dialogY + 40, cGlow, 2);
    al_draw_text(font, cGlow, dialogX + 50, dialogY + 5, ALLEGRO_ALIGN_CENTER, "???");
    al_draw_line(dialogX, dialogY + 20, dx, dy, cGlow, 2);
}

// --------------------------------------------------------------------------------
// CONTROLADOR PRINCIPAL
// --------------------------------------------------------------------------------
void MenuManager::dibujarFondoMenu(bool animado) {
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, ALLEGRO_ZERO);
    float centerX = 1920 / 2; float centerY = 1080 / 2;

    // 1. DIBUJAR FONDO BASE
    if (imgFondoNebulosa) {
        float baseZoom = 1.0f + (sin(animTime * 0.5f) + 1.0f) * 0.02f;
        int bw = al_get_bitmap_width(imgFondoNebulosa);
        int bh = al_get_bitmap_height(imgFondoNebulosa);
        al_draw_scaled_rotated_bitmap(imgFondoNebulosa, bw/2, bh/2, centerX, centerY,
                                      baseZoom * (1920.0/bw), baseZoom * (1080.0/bh), 0, 0);
    } else al_clear_to_color(al_map_rgb(10, 5, 0));

    // 2. DIBUJAR ESTRELLAS SOBRE EL FONDO
    dibujarSoloEstrellas();

    if (animado) {
        // --- MAQUINA DE ESTADOS VISUAL ---

        // Fase 1: Idle + Escaneo (0s - 10s)
        if (animTime <= 10.0f) {
            dibujarBarridoEscaneo(1920, 1080, animTime);
            // Detalles flotantes
            float alpha = (sin(animTime * 2.0f) + 1.0f) * 0.5f;
            ALLEGRO_COLOR c = al_map_rgba_f(1.0f, 0.6f, 0.2f, alpha * 0.5f);
            al_draw_text(al_create_builtin_font(), c, 1630, 270, 0, "SEC-09 [IDLE]");
        }

        // Fase 2, 3, 4: ZOOM Y HOLOGRAMAS (10s - 25s)
        else if (animTime > 10.0f && animTime <= 25.0f) {
            dibujarScopeCentral(centerX, centerY, imgFondoZoom);

            // Fase 3: Análisis (15s+)
            if (animTime > 15.0f) {
                float buildProgress = min(1.0f, (animTime - 15.0f) / 1.0f);
                dibujarDetalleNebulosa(buildProgress);
            }

            // Fase 4: Nave (20s+)
            if (animTime > 20.0f) {
                float shipAlpha = min(1.0f, (animTime - 20.0f) / 1.0f);
                dibujarContornoNave(centerX, centerY, fuenteOpcion, shipAlpha);
            }
        }
        // Fase 5: SALIDA SINCRONIZADA (25s - 30s)
        else if (animTime > 25.0f) {
            float fadeOut = 1.0f - ((animTime - 25.0f) / 1.5f);
            if (fadeOut < 0.0f) fadeOut = 0.0f;

            dibujarScopeCentral(centerX, centerY, imgFondoZoom);
            dibujarDetalleNebulosa(fadeOut);
            // Nave ya no se dibuja aquí para respetar el fadeout previo
        }
    }

    dibujarMarcoHolografico();
}

void MenuManager::dibujarMarcoHolografico() {
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_INVERSE_ALPHA);
    ALLEGRO_COLOR c = HOLO_ORANGE;
    float x1 = 40, y1 = 40, x2 = 1920 - 40, y2 = 1080 - 40;
    float alpha = transicionProgress;
    ALLEGRO_COLOR cFade = al_map_rgba_f(c.r * alpha, c.g * alpha, c.b * alpha, alpha);

    int cornerLen = 250; int diag = 40;

    // Sup Izq
    al_draw_filled_triangle(x1, y1, x1+diag, y1, x1, y1+diag, cFade);
    al_draw_line(x1+diag, y1, x1+cornerLen, y1, cFade, 4); al_draw_line(x1, y1+diag, x1, y1+cornerLen, cFade, 4);

    // Sup Der
    al_draw_filled_triangle(x2, y1, x2-diag, y1, x2, y1+diag, cFade);
    al_draw_line(x2-diag, y1, x2-cornerLen, y1, cFade, 4); al_draw_line(x2, y1+diag, x2, y1+cornerLen, cFade, 4);

    // Inf Izq
    al_draw_filled_triangle(x1, y2, x1+diag, y2, x1, y2-diag, cFade);
    al_draw_line(x1+diag, y2, x1+cornerLen, y2, cFade, 4); al_draw_line(x1, y2-diag, x1, y2-cornerLen, cFade, 4);

    // Inf Der
    al_draw_filled_triangle(x2, y2, x2-diag, y2, x2, y2-diag, cFade);
    al_draw_line(x2-diag, y2, x2-cornerLen, y2, cFade, 4); al_draw_line(x2, y2-diag, x2, y2-cornerLen, cFade, 4);

    ALLEGRO_COLOR cDim = al_map_rgba_f(c.r*0.3, c.g*0.3, c.b*0.3, alpha*0.4);
    al_draw_line(x1 + cornerLen + 20, y1 + 2, x2 - cornerLen - 20, y1 + 2, cDim, 1);
    al_draw_line(x1 + cornerLen + 20, y2 - 2, x2 - cornerLen - 20, y2 - 2, cDim, 1);
}

bool MenuManager::isMouseOver(int x, int y, int w, int h) {
    return (mouseX >= x && mouseX <= x + w && mouseY >= y && mouseY <= y + h);
}

bool MenuManager::dibujarBoton(int x, int y, int w, int h, const char* texto, int id, bool centrado, bool animarLateral) {
    if(centrado) x = (1920 - w) / 2;
    if(animarLateral) { float offset = (1.0f - transicionProgress) * 50.0f; x += (int)offset; }

    bool hover = isMouseOver(x, y, w, h);
    if (hover && seleccionActual != id) { seleccionActual = id; playSound(3); }

    bool esSeleccionado = (seleccionActual == id);
    ALLEGRO_COLOR colBorde = esSeleccionado ? HOLO_ORANGE : HOLO_ORANGE_DIM;
    ALLEGRO_COLOR colTexto = esSeleccionado ? HOLO_ORANGE : HOLO_ORANGE_DIM;
    ALLEGRO_COLOR colFondo = HOLO_BG_SHADOW;

    if (esSeleccionado && mouseClicked && hover) { colBorde = HOLO_RED_CLICK; colTexto = HOLO_RED_CLICK; }

    dibujarTrapecioHolo(x, y, w, h, colBorde, colFondo, 15.0f, true);
    dibujarTrapecioHolo(x, y, w, h, colBorde, colFondo, 15.0f, false);

    if (esSeleccionado) al_draw_filled_rectangle(x - 15, y + h/2 - 5, x - 5, y + h/2 + 5, colBorde);

    if (centrado) al_draw_text(fuenteOpcion, colTexto, x + w/2, y + h/2 - 12, ALLEGRO_ALIGN_CENTER, texto);
    else al_draw_text(fuenteOpcion, colTexto, x + 35, y + h/2 - 12, ALLEGRO_ALIGN_LEFT, texto);

    return (hover && mouseClickedOnce);
}

bool MenuManager::dibujarBotonPeque(int x, int y, int w, int h, const char* texto, bool activo) {
    bool hover = isMouseOver(x, y, w, h);
    ALLEGRO_COLOR colBorde = activo ? (hover ? HOLO_ORANGE : HOLO_ORANGE_DIM) : al_map_rgb(60,40,40);
    ALLEGRO_COLOR colTexto = activo ? HOLO_ORANGE : al_map_rgb(60,40,40);
    dibujarTrapecioHolo(x, y, w, h, colBorde, HOLO_BG_SHADOW, 5.0f, true);
    dibujarTrapecioHolo(x, y, w, h, colBorde, HOLO_BG_SHADOW, 5.0f, false);
    al_draw_text(fuenteOpcion, colTexto, x + w/2, y + h/2 - 12, ALLEGRO_ALIGN_CENTER, texto);
    return (hover && activo && mouseClickedOnce);
}

void MenuManager::dibujarVentana(int x, int y, int w, int h, const char* titulo) {
    float alpha = transicionProgress;
    if (x == 0 && y == 0) { x = (1920 - w) / 2; y = (1080 - h) / 2; }
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_INVERSE_ALPHA);
    ALLEGRO_COLOR cFondo = al_map_rgba(5, 2, 0, (int)(220 * alpha));
    ALLEGRO_COLOR cBorde = al_map_rgba(255, 170, 30, (int)(255 * alpha));
    dibujarTrapecioHolo(x, y, w, h, cBorde, cFondo, 30.0f, true);
    dibujarTrapecioHolo(x, y, w, h, cBorde, cFondo, 30.0f, false);
    al_draw_line(x + 30, y+50, x+w - 30, y+50, cBorde, 2);
    al_draw_text(fuenteSubtitulo, cBorde, x + w/2, y + 10, ALLEGRO_ALIGN_CENTER, titulo);
}

void MenuManager::dibujarBotonesPrincipales() {
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_INVERSE_ALPHA);
    int titleY = 60;
    al_draw_text(fuenteTitulo, HOLO_ORANGE, 100, titleY, ALLEGRO_ALIGN_LEFT, "PROYECTO EPSILON");
    int lineY = titleY + 70;
    int subY = lineY + 15;
    al_draw_line(100, lineY, 600, lineY, HOLO_ORANGE, 3);
    al_draw_filled_rectangle(600, lineY - 5, 610, lineY + 5, HOLO_ORANGE);
    al_draw_text(fuenteOpcion, HOLO_ORANGE_DIM, 100, subY, ALLEGRO_ALIGN_LEFT, "SYSTEM: ONLINE // V.5.9 FINAL");

    int btnW = 400; int btnH = 60;
    int startX = 1920 - 500; int startY = 400; int gap = 80;

    dibujarBoton(startX, startY, btnW, btnH, "COMENZAR MISION", 0, false, true);
    dibujarBoton(startX, startY + gap, btnW, btnH, "CONFIGURACION", 1, false, true);
    dibujarBoton(startX, startY + gap*2, btnW, btnH, "CREDITOS", 2, false, true);
    dibujarBoton(startX, startY + gap*3, btnW, btnH, "ABORTAR", 3, false, true);
}

void MenuManager::dibujarMenuSeleccionSlot(bool saves[4]) {
    int w = 800; int h = 600;
    dibujarVentana(0, 0, w, h, "SELECCIONAR RANURA");
    int startX = (1920 - 600)/2; int startY = (1080 - 600)/2 + 100;
    for(int i=0; i<4; i++) {
        string texto = "RANURA " + to_string(i+1) + (saves[i] ? " [DATOS DETECTADOS]" : " [VACIO]");
        dibujarBoton(startX, startY + i*80, 600, 60, texto.c_str(), i, false, false);
    }
    dibujarBoton(startX + 150, startY + 400, 300, 50, "VOLVER", 4, false, false);
}

void MenuManager::dibujarMenuAccionSlot(int slot) {
    dibujarVentana(0, 0, 600, 400, "OPCIONES DE DATOS");
    int cx = 1920/2; int cy = 1080/2;
    dibujarBoton(cx - 200, cy - 50, 400, 50, "CONTINUAR MISION", 0, false, false);
    dibujarBoton(cx - 200, cy + 20, 400, 50, "REINICIAR (BORRAR)", 1, false, false);
    dibujarBoton(cx - 150, cy + 120, 300, 50, "CANCELAR", 2, false, false);
}

void MenuManager::dibujarConfirmacionOverwrite() {
    dibujarVentana(0, 0, 800, 300, "ADVERTENCIA");
    al_draw_text(fuenteOpcion, HOLO_RED_CLICK, 1920/2, 1080/2 - 20, ALLEGRO_ALIGN_CENTER, "SE BORRARAN LOS DATOS ANTERIORES.");
    dibujarBoton(1920/2 - 250, 1080/2 + 50, 200, 50, "BORRAR", 0, false, false);
    dibujarBoton(1920/2 + 50, 1080/2 + 50, 200, 50, "CANCELAR", 1, false, false);
}

void MenuManager::dibujarConfiguracionNuevoJuego(const ConfiguracionPartida& config, int paso) {
    int w = 800; int h = 600; int winY = (1080 - h)/2;
    dibujarVentana(0, 0, w, h, "CONFIGURACION DE MISION");
    int startY = winY + 150; int spacing = 120; int cx = 1920/2;
    string t1 = "SISTEMAS A GENERAR: " + to_string(config.cantidadSistemas);
    dibujarBoton(cx - 200, startY, 400, 50, t1.c_str(), 0, false, false);
    dibujarBotonPeque(cx - 260, startY, 50, 50, "-", true); dibujarBotonPeque(cx + 210, startY, 50, 50, "+", true);
    string dif = (config.dificultad == 1) ? "FACIL" : (config.dificultad == 2) ? "NORMAL" : "DIFICIL";
    string t2 = "AMENAZA: " + dif;
    dibujarBoton(cx - 200, startY + spacing, 400, 50, t2.c_str(), 1, false, false);
    dibujarBotonPeque(cx - 260, startY + spacing, 50, 50, "-", true); dibujarBotonPeque(cx + 210, startY + spacing, 50, 50, "+", true);
    dibujarBoton(cx - 250, startY + spacing*2 + 50, 500, 60, "[ INICIAR DESPEGUE ]", 2, false, false);
    dibujarBoton(cx - 150, startY + spacing*3 + 50, 300, 50, "CANCELAR", 3, false, false);
}

void MenuManager::dibujarOpciones(const OpcionesGlobales& opciones) {
    dibujarVentana(0, 0, 900, 700, "AJUSTES DEL SISTEMA");
    int w = 900; int h = 700; int startY = (1080 - h)/2 + 100; int startX = (1920 - w)/2 + 50; int spacing = 80; int valX = startX + 400;
    const char* lbl[] = {"VOLUMEN MUSICA", "VOLUMEN SFX", "BRILLO HUD", "PANTALLA COMPLETA", "AYUDA", "REGRESAR"};
    for(int i=0; i<6; i++) {
        al_draw_text(fuenteOpcion, (seleccionActual == i) ? HOLO_ORANGE : HOLO_ORANGE_DIM, startX, startY + i*spacing + 10, ALLEGRO_ALIGN_LEFT, lbl[i]);
        if(i <= 2) {
            dibujarBotonPeque(valX, startY + i*spacing, 40, 40, "-", true);
            dibujarBotonPeque(valX + 300, startY + i*spacing, 40, 40, "+", true);
            int maxVal = 10; int val = (i==0)?(int)(opciones.volumenMusica*10):(i==1)?(int)(opciones.volumenSFX*10):opciones.brillo;
            for(int b=0; b<maxVal; b++) al_draw_filled_rectangle(valX + 50 + (b*24), startY + i*spacing + 5, valX + 50 + (b*24) + 20, startY + i*spacing + 35, (b < val) ? HOLO_ORANGE : al_map_rgb(50,30,0));
            if(isMouseOver(startX, startY + i*spacing, 700, 40)) seleccionActual = i;
        } else if (i==3) {
            al_draw_text(fuenteOpcion, HOLO_ORANGE, valX + 150, startY + i*spacing + 10, ALLEGRO_ALIGN_CENTER, opciones.pantallaCompleta ? "SI" : "NO");
            if(isMouseOver(startX, startY + i*spacing, 700, 40)) seleccionActual = i;
        } else dibujarBoton(valX, startY + i*spacing, 300, 40, "SELECCIONAR", i, false, false);
    }
}

void MenuManager::dibujarCreditos() {
    dibujarVentana(0, 0, 800, 600, "CREDITOS");
    al_draw_text(fuenteOpcion, HOLO_ORANGE, 1920/2, 1080/2 - 50, ALLEGRO_ALIGN_CENTER, "PROGRAMACION Y DISEÑO");
    al_draw_text(fuenteSubtitulo, HOLO_ORANGE_DIM, 1920/2, 1080/2 + 10, ALLEGRO_ALIGN_CENTER, "ALUMNO UNAQ");
    dibujarBoton(1920/2 - 150, 1080/2 + 200, 300, 50, "REGRESAR", 0, false, false);
}

void MenuManager::dibujarMenuPausa() {
    dibujarVentana(0, 0, 500, 500, "PAUSA");
    int startY = (1080 - 500)/2 + 100;
    const char* opts[] = {"CONTINUAR", "GUARDAR PROGRESO", "OPCIONES", "ABANDONAR"};
    for(int i=0; i<4; i++) dibujarBoton(1920/2 - 175, startY + i*80, 350, 50, opts[i], i, false, false);
}

void MenuManager::dibujarConfirmacionSalida() {
    dibujarVentana(0, 0, 700, 300, "CONFIRMAR SALIDA");
    al_draw_text(fuenteOpcion, HOLO_RED_CLICK, 1920/2, 1080/2 - 20, ALLEGRO_ALIGN_CENTER, "PERDERAS EL PROGRESO NO GUARDADO.");
    dibujarBoton(1920/2 - 220, 1080/2 + 50, 200, 50, "REGRESAR", 0, false, false);
    dibujarBoton(1920/2 + 20, 1080/2 + 50, 200, 50, "SALIR", 1, false, false);
}

Point2D MenuManager::proyectar3D(float x, float y, float z, int cx, int cy) {
    float dx = x; float dy = y; float dz = z;
    float radY = mapRotY * ALLEGRO_PI / 180.0f;
    float x1 = dx * cos(radY) - dz * sin(radY);
    float z1 = dx * sin(radY) + dz * cos(radY);
    float radX = mapRotX * ALLEGRO_PI / 180.0f;
    float y2 = dy * cos(radX) - z1 * sin(radX);
    float z2 = dy * sin(radX) + z1 * cos(radX);
    Point2D p; p.x = cx + x1 * mapZoom; p.y = cy + y2 * mapZoom; p.z_depth = z2;
    return p;
}

void MenuManager::dibujarMapaTactico(const CMAPA& mapa, const DatosJugador& jugador) {
    al_clear_to_color(al_map_rgb(5, 10, 20));
    dibujarSoloEstrellas();
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_INVERSE_ALPHA);

    al_draw_text(fuenteSubtitulo, HOLO_ORANGE, 50, 20, 0, "MAPA TACTICO");
    al_draw_text(fuenteOpcion, HOLO_ORANGE_DIM, 50, 70, 0, "[R CLICK] ROTAR  |  [RUEDA] ZOOM  |  [ESPACIO] VIAJAR A SELECCION");

    int cx = 1920 / 2; int cy = 1080 / 2;
    nodoHover = nullptr;
    const vector<NodoSector*>& nodos = mapa.GetGalaxia();

    for(auto nodo : nodos) {
        Point2D p1 = proyectar3D(nodo->x, nodo->y, nodo->z, cx, cy);
        for(auto vecino : nodo->conexiones) {
             if(vecino->id > nodo->id && (vecino->visitado || nodo->visitado || nodo == jugador.sectorActual || vecino == jugador.sectorActual)) {
                 Point2D p2 = proyectar3D(vecino->x, vecino->y, vecino->z, cx, cy);
                 ALLEGRO_COLOR cLinea = al_map_rgba(50, 100, 150, 50);
                 if(jugador.sectorActual && nodoDestino) {
                    if((nodo == jugador.sectorActual && vecino == nodoDestino) || (vecino == jugador.sectorActual && nodo == nodoDestino)) {
                        cLinea = al_map_rgba(100, 255, 100, 150);
                    }
                 }
                 al_draw_line(p1.x, p1.y, p2.x, p2.y, cLinea, 1);
             }
        }
    }

    for(auto nodo : nodos) {
        Point2D p = proyectar3D(nodo->x, nodo->y, nodo->z, cx, cy);
        ALLEGRO_COLOR cEstrella = al_map_rgb(255, 255, 255);

        if (!nodo->visitado && nodo != jugador.sectorActual) {
            cEstrella = HOLO_GRAY_UNVISITED;
        } else {
            switch(nodo->tipoEstrella) {
                case E_HIPERGIGANTE: cEstrella = al_map_rgb(200, 230, 255); break;
                case E_GIGANTE: cEstrella = al_map_rgb(255, 100, 50); break;
                case E_ENANA: cEstrella = al_map_rgb(255, 220, 0); break;
                case E_NEUTRONES: cEstrella = HOLO_CYAN; break;
                default: cEstrella = al_map_rgb(255, 255, 255); break;
            }
        }

        float radio = 6.0f;
        float distMouse = sqrt(pow(mouseX - p.x, 2) + pow(mouseY - p.y, 2));
        if (distMouse < radio + 8.0f) {
            nodoHover = nodo;
            al_draw_circle(p.x, p.y, radio + 8, HOLO_GREEN, 2);
            al_draw_filled_rectangle(mouseX + 15, mouseY, mouseX + 250, mouseY + 60, al_map_rgba(0,0,0,200));
            al_draw_rectangle(mouseX + 15, mouseY, mouseX + 250, mouseY + 60, HOLO_GREEN, 1);
            al_draw_textf(fuenteOpcion, HOLO_GREEN, mouseX + 25, mouseY + 5, 0, "SISTEMA %d", nodo->id);
            const char* nTipo = (!nodo->visitado && nodo != jugador.sectorActual) ? "DESCONOCIDO" : "IDENTIFICADO";
            al_draw_text(fuenteOpcion, HOLO_ORANGE_DIM, mouseX + 25, mouseY + 30, 0, nTipo);
        }

        if (nodo == nodoDestino) {
             al_draw_circle(p.x, p.y, radio + 5, al_map_rgb(255, 255, 0), 2);
             al_draw_line(p.x, p.y, p.x, p.y - 30, al_map_rgb(255, 255, 0), 1);
             al_draw_text(fuenteOpcion, al_map_rgb(255, 255, 0), p.x, p.y - 45, ALLEGRO_ALIGN_CENTER, "DESTINO");
        }
        if (nodo == jugador.sectorActual) {
            al_draw_circle(p.x, p.y, radio + 10, HOLO_RED_CLICK, 2);
            al_draw_text(fuenteOpcion, HOLO_RED_CLICK, p.x, p.y + 25, ALLEGRO_ALIGN_CENTER, "TU NAVE");
        }
        al_draw_filled_circle(p.x, p.y, radio, cEstrella);
    }
}

void MenuManager::abrirAyudaExterna() {
    #ifdef _WIN32
        system("start assets/manual.txt");
    #else
        system("xdg-open assets/manual.txt");
    #endif
}

EstadoJuego MenuManager::manejarInputPrincipal(const ALLEGRO_EVENT& ev) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && ev.mouse.button == 1) { mouseClicked = true; mouseClickedOnce = true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked = false;
    if (ev.type == ALLEGRO_EVENT_KEY_DOWN) {
        if (ev.keyboard.keycode == ALLEGRO_KEY_DOWN) { seleccionActual = (seleccionActual + 1) % 4; playSound(3); }
        else if (ev.keyboard.keycode == ALLEGRO_KEY_UP) { seleccionActual = (seleccionActual - 1 + 4) % 4; playSound(3); }
    }
    if ((ev.type == ALLEGRO_EVENT_KEY_DOWN && ev.keyboard.keycode == ALLEGRO_KEY_ENTER) || (mouseClickedOnce && seleccionActual != -1)) {
        playSound(0); int sel = seleccionActual; resetearSeleccion();
        if (sel == 0) return MENU_JUGAR;
        if (sel == 1) return MENU_OPCIONES;
        if (sel == 2) return MENU_CREDITOS;
        if (sel == 3) return SALIR;
    }
    mouseClickedOnce = false;
    return MENU_PRINCIPAL;
}

EstadoJuego MenuManager::manejarInputSeleccionSlot(const ALLEGRO_EVENT& ev, int& slotSeleccionado, bool saves[4]) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && ev.mouse.button == 1) { mouseClicked = true; mouseClickedOnce = true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked = false;
    if(mouseClickedOnce && seleccionActual != -1) {
        if(seleccionActual == 4) { playSound(2); resetearSeleccion(); return MENU_PRINCIPAL; }
        playSound(0); slotSeleccionado = seleccionActual + 1; mouseClickedOnce=false;
        return saves[seleccionActual] ? MENU_ACCION_SLOT : MENU_NUEVO_JUEGO;
    }
    mouseClickedOnce = false;
    return MENU_JUGAR;
}

EstadoJuego MenuManager::manejarInputAccionSlot(const ALLEGRO_EVENT& ev) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN) { mouseClicked = true; mouseClickedOnce = true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked = false;
    if(mouseClickedOnce && seleccionActual != -1) {
        playSound(0); int sel = seleccionActual; mouseClickedOnce = false;
        if(sel==0) return JUEGO_ACTIVO;
        if(sel==1) return MENU_CONFIRMAR_OVERWRITE;
        if(sel==2) return MENU_JUGAR;
    }
    mouseClickedOnce = false;
    return MENU_ACCION_SLOT;
}

EstadoJuego MenuManager::manejarInputOverwrite(const ALLEGRO_EVENT& ev) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN) { mouseClicked = true; mouseClickedOnce = true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked = false;
    if(mouseClickedOnce && seleccionActual != -1) {
        playSound(0); int sel = seleccionActual; mouseClickedOnce = false;
        return (sel==0) ? MENU_NUEVO_JUEGO : MENU_ACCION_SLOT;
    }
    mouseClickedOnce = false;
    return MENU_CONFIRMAR_OVERWRITE;
}

EstadoJuego MenuManager::manejarInputNuevoJuego(const ALLEGRO_EVENT& ev, ConfiguracionPartida& config, int& paso) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && ev.mouse.button == 1) { mouseClicked = true; mouseClickedOnce = true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked = false;
    int winY = (1080 - 600)/2; int startY = winY + 150; int spacing = 120; int cx = 1920/2;
    if (isMouseOver(cx - 260, startY, 50, 50) && mouseClickedOnce) { config.cantidadSistemas = max(10, config.cantidadSistemas - 5); playSound(0); mouseClickedOnce=false; }
    if (isMouseOver(cx + 210, startY, 50, 50) && mouseClickedOnce) { config.cantidadSistemas = min(100, config.cantidadSistemas + 5); playSound(0); mouseClickedOnce=false; }
    if (isMouseOver(cx - 260, startY + spacing, 50, 50) && mouseClickedOnce) { config.dificultad = (config.dificultad == 1) ? 3 : config.dificultad - 1; playSound(0); mouseClickedOnce=false; }
    if (isMouseOver(cx + 210, startY + spacing, 50, 50) && mouseClickedOnce) { config.dificultad = (config.dificultad % 3) + 1; playSound(0); mouseClickedOnce=false; }
    if (mouseClickedOnce && seleccionActual != -1) {
        paso = seleccionActual;
        if (paso == 2) { playSound(1); mouseClickedOnce = false; return JUEGO_ACTIVO; }
        if (paso == 3) { playSound(2); mouseClickedOnce = false; return MENU_PRINCIPAL; }
    }
    mouseClickedOnce = false;
    return MENU_NUEVO_JUEGO;
}

EstadoJuego MenuManager::manejarInputOpciones(const ALLEGRO_EVENT& ev, OpcionesGlobales& opciones, ALLEGRO_DISPLAY* display) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN) { mouseClicked = true; mouseClickedOnce = true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked = false;
    int startY = (1080 - 700)/2 + 100; int startX = (1920 - 900)/2 + 50; int spacing = 80; int valX = startX + 400;
    for(int i=0; i<3; i++) {
        if (isMouseOver(valX, startY + i*spacing, 40, 40) && mouseClickedOnce) {
            playSound(0);
            if(i==0) opciones.volumenMusica = max(0.0f, opciones.volumenMusica - 0.1f);
            if(i==1) opciones.volumenSFX = max(0.0f, opciones.volumenSFX - 0.1f);
            if(i==2) opciones.brillo = max(0, opciones.brillo - 1);
            mouseClickedOnce = false;
        }
        if (isMouseOver(valX + 300, startY + i*spacing, 40, 40) && mouseClickedOnce) {
            playSound(0);
            if(i==0) opciones.volumenMusica = min(1.0f, opciones.volumenMusica + 0.1f);
            if(i==1) opciones.volumenSFX = min(1.0f, opciones.volumenSFX + 0.1f);
            if(i==2) opciones.brillo = min(10, opciones.brillo + 1);
            mouseClickedOnce = false;
        }
    }
    if (mouseClickedOnce && seleccionActual != -1) {
        int sel = seleccionActual;
        if (sel == 3) { opciones.pantallaCompleta = !opciones.pantallaCompleta; al_set_display_flag(display, ALLEGRO_FULLSCREEN_WINDOW, opciones.pantallaCompleta); playSound(1); }
        if (sel == 4) { playSound(1); abrirAyudaExterna(); }
        if (sel == 5) { playSound(2); mouseClickedOnce=false; return MENU_PRINCIPAL; }
    }
    mouseClickedOnce = false;
    return MENU_OPCIONES;
}

EstadoJuego MenuManager::manejarInputPausa(const ALLEGRO_EVENT& ev) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN) { mouseClicked=true; mouseClickedOnce=true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked=false;
    if(mouseClickedOnce && seleccionActual != -1) {
        playSound(0); int s = seleccionActual; mouseClickedOnce=false;
        EstadoJuego destino = MENU_PAUSA;
        if(s==0) destino = JUEGO_ACTIVO;
        else if(s==1) { }
        else if(s==2) destino = MENU_OPCIONES;
        else if(s==3) destino = MENU_CONFIRMAR_SALIDA;
        if(destino != MENU_PAUSA) iniciarCierre(destino);
        if(s==1) return MENU_PAUSA;
    }
    if (ev.type == ALLEGRO_EVENT_KEY_DOWN && ev.keyboard.keycode == ALLEGRO_KEY_ESCAPE) { iniciarCierre(JUEGO_ACTIVO); }
    mouseClickedOnce=false;
    return MENU_PAUSA;
}

EstadoJuego MenuManager::manejarInputConfirmacion(const ALLEGRO_EVENT& ev) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN) { mouseClicked=true; mouseClickedOnce=true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked=false;
    if(mouseClickedOnce && seleccionActual != -1) {
        playSound(0); int s = seleccionActual; mouseClickedOnce=false;
        return (s==0) ? MENU_PAUSA : MENU_PRINCIPAL;
    }
    mouseClickedOnce=false;
    return MENU_CONFIRMAR_SALIDA;
}

EstadoJuego MenuManager::manejarInputCreditos(const ALLEGRO_EVENT& ev) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN) { mouseClicked=true; mouseClickedOnce=true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked=false;
    if(mouseClickedOnce && seleccionActual==0) {
        playSound(2); mouseClickedOnce=false; return MENU_PRINCIPAL;
    }
    mouseClickedOnce=false;
    return MENU_CREDITOS;
}

EstadoJuego MenuManager::manejarInputMapa(const ALLEGRO_EVENT& ev, const DatosJugador& jugador) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }

    if (ev.type == ALLEGRO_EVENT_KEY_DOWN && (ev.keyboard.keycode == ALLEGRO_KEY_ESCAPE || ev.keyboard.keycode == ALLEGRO_KEY_M)) {
        playSound(2); return JUEGO_ACTIVO;
    }

    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && ev.mouse.button == 2) {
        mouseDragging = true; lastMouseX = ev.mouse.x; lastMouseY = ev.mouse.y;
    }
    else if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP && ev.mouse.button == 2) {
        mouseDragging = false;
    }
    else if (ev.type == ALLEGRO_EVENT_MOUSE_AXES && mouseDragging) {
        float dx = ev.mouse.x - lastMouseX; float dy = ev.mouse.y - lastMouseY;
        mapRotY += dx * 0.5f; mapRotX += dy * 0.5f;
        lastMouseX = ev.mouse.x; lastMouseY = ev.mouse.y;
    }
    // CORREGIDO: Uso de llaves para el if
    else if (ev.type == ALLEGRO_EVENT_MOUSE_AXES && ev.mouse.dz != 0) {
        mapZoom += ev.mouse.dz * 0.1f;
        if(mapZoom < 0.2f) { mapZoom=0.2f; }
        if(mapZoom > 3.0f) { mapZoom=3.0f; }
    }

    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && ev.mouse.button == 1) {
        if (nodoHover) {
            playSound(3);
            nodoDestino = nodoHover;
        }
    }

    if (ev.type == ALLEGRO_EVENT_KEY_DOWN && ev.keyboard.keycode == ALLEGRO_KEY_SPACE) {
        if (nodoDestino && jugador.sectorActual) {
            bool conectados = false;
            for(auto v : jugador.sectorActual->conexiones) {
                if(v == nodoDestino) conectados = true;
            }
            if(conectados) {
                playSound(0);
                return INICIANDO_WARP;
            } else {
                playSound(2);
            }
        }
    }
    return MENU_MAPA;
}
void MenuManager::dibujarAlertaEnemigo(float tiempoRestante) {}
void MenuManager::dibujarHUDCombate(const DatosCombate& datos) {}
void MenuManager::dibujarPantallaDerrota() {}
void MenuManager::dibujarPantallaVictoria(int puntosGanados) {}

void MenuManager::resetearSeleccion() {
    seleccionActual = -1; transicionProgress = 0.0f; isClosing = false; mouseClicked = false; mouseClickedOnce = false;
    nodoDestino = nullptr;
}
*/


#include "MenuManager.h"
#include <iostream>
#include <cstring>
#include <string>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <algorithm>

using namespace std;

// --- COLORES GLOBALES ---
const ALLEGRO_COLOR HOLO_ORANGE = al_map_rgb(255, 170, 30);
const ALLEGRO_COLOR HOLO_ORANGE_DIM = al_map_rgb(180, 110, 10);
const ALLEGRO_COLOR HOLO_RED_CLICK = al_map_rgb(255, 50, 50);
const ALLEGRO_COLOR HOLO_BG_SHADOW = al_map_rgba(5, 2, 0, 200);
const ALLEGRO_COLOR HOLO_GREEN = al_map_rgb(50, 255, 50);
const ALLEGRO_COLOR HOLO_CYAN = al_map_rgb(0, 255, 255);
const ALLEGRO_COLOR HOLO_GOLD = al_map_rgb(255, 215, 0);
const ALLEGRO_COLOR HOLO_GRAY_UNVISITED = al_map_rgb(60, 60, 65);

// --- FUNCIONES AUXILIARES LOCALES ---

// 1. Barrido de Escaneo Rápido (1px, Naranja)
void dibujarBarridoEscaneo(float w, float h, float time) {
    if (time < 9.0f || time > 10.0f) return;
    float progress = (time - 9.0f) / 1.0f;
    float scanY = h * progress;
    al_draw_line(0, scanY, w, scanY, al_map_rgb(255, 200, 50), 1);
    al_draw_filled_rectangle(0, scanY - 20, w, scanY, al_map_rgba(255, 150, 0, 30));
}

// 2. HUD Overlay (Líneas de avión de combate)
void dibujarHUDCombateOverlay(float cx, float cy, ALLEGRO_COLOR c, float expansion) {
    if (expansion <= 0.01f) return;
    float gap = 50.0f * expansion;
    float len = 150.0f * expansion;

    // Miras laterales
    al_draw_line(cx - gap - len, cy, cx - gap, cy, c, 2);
    al_draw_line(cx + gap, cy, cx + gap + len, cy, c, 2);
    al_draw_line(cx, cy - gap - (len/2), cx, cy - gap, c, 2);
    al_draw_line(cx, cy + gap, cx, cy + gap + (len/2), c, 2);

    // Ticks verticales
    for(int i=1; i<=3; i++) {
        float off = i * 40.0f * expansion;
        al_draw_line(cx - gap - off, cy - 10, cx - gap - off, cy + 10, c, 1);
        al_draw_line(cx + gap + off, cy - 10, cx + gap + off, cy + 10, c, 1);
    }
}

MenuManager::MenuManager() :
    fuenteTitulo(nullptr), fuenteSubtitulo(nullptr), fuenteOpcion(nullptr),
    imgFondoNebulosa(nullptr), imgFondoZoom(nullptr), spriteAlienForContour(nullptr),
    sndSelect(nullptr), sndHover(nullptr), sndOpen(nullptr), sndClose(nullptr),
    sndAlerta(nullptr), sndLaser(nullptr), sndDisparo(nullptr),
    seleccionActual(-1), volumenSFXActual(1.0f), animTime(0.0f),
    scanProgress(0.0f), scanTextIndex(0), scanLineY(0.0f),
    hudRotation1(0.0f), hudRotation2(0.0f), hudRotation3(0.0f),
    mapRotX(30.0f), mapRotY(45.0f), mapZoom(0.8f),
    nodoHover(nullptr), nodoDestino(nullptr),
    mouseDragging(false), lastMouseX(0), lastMouseY(0),
    mouseX(0), mouseY(0),
    mouseClicked(false), mouseClickedOnce(false),
    transicionProgress(0.0f), isClosing(false),
    pendingState(JUEGO_ACTIVO)
{
    srand(time(0));
}

MenuManager::~MenuManager() {}

void MenuManager::configurarRecursos(ALLEGRO_FONT* t, ALLEGRO_FONT* s, ALLEGRO_FONT* o,
                                     ALLEGRO_BITMAP* fNormal, ALLEGRO_BITMAP* fZoom, ALLEGRO_BITMAP* sAlien,
                                     ALLEGRO_SAMPLE* s1, ALLEGRO_SAMPLE* s2, ALLEGRO_SAMPLE* s3,
                                     ALLEGRO_SAMPLE* sHover,
                                     ALLEGRO_SAMPLE* sAlerta, ALLEGRO_SAMPLE* sLaser, ALLEGRO_SAMPLE* sHit) {
    fuenteTitulo = t; fuenteSubtitulo = s; fuenteOpcion = o;
    imgFondoNebulosa = fNormal;
    imgFondoZoom = fZoom;
    spriteAlienForContour = sAlien;
    sndSelect = s1; sndOpen = s2; sndClose = s3; sndHover = sHover;
    sndAlerta = sAlerta; sndLaser = sLaser; sndDisparo = sHit;
    initStars(200);
}

void MenuManager::actualizarVolumenSFX(float volumen) { volumenSFXActual = volumen; }

void MenuManager::playSound(int tipo) {
    if(tipo==0 && sndSelect) al_play_sample(sndSelect, volumenSFXActual, 0.0, 1.0, ALLEGRO_PLAYMODE_ONCE, NULL);
    if(tipo==1 && sndOpen) al_play_sample(sndOpen, volumenSFXActual, 0.0, 1.0, ALLEGRO_PLAYMODE_ONCE, NULL);
    if(tipo==2 && sndClose) al_play_sample(sndClose, volumenSFXActual, 0.0, 1.0, ALLEGRO_PLAYMODE_ONCE, NULL);
    if(tipo==3 && sndHover) al_play_sample(sndHover, volumenSFXActual * 0.6f, 0.0, 1.0, ALLEGRO_PLAYMODE_ONCE, NULL);
}

bool MenuManager::actualizarLogicaAnimaciones(EstadoJuego& estadoGlobal) {
    float dt = 1.0f / 60.0f;
    animTime += dt;
    if (animTime > 30.0f) animTime = 0.0f;

    // Texto del escáner (Fases 3 y 4)
    if (animTime > 15.0f && animTime < 25.0f) {
        if ((int)(animTime * 60) % 2 == 0) scanTextIndex++;
    } else {
        scanTextIndex = 0;
    }

    hudRotation1 += 0.005f;
    hudRotation2 -= 0.003f;

    if (!isClosing) {
        if (transicionProgress < 1.0f) { transicionProgress += 0.05f; if (transicionProgress > 1.0f) transicionProgress = 1.0f; }
    } else {
        if (transicionProgress > 0.0f) {
            transicionProgress -= 0.05f;
            if (transicionProgress <= 0.0f) {
                transicionProgress = 0.0f;
                estadoGlobal = pendingState;
                isClosing = false;
                return true;
            }
        }
    }
    return false;
}

void MenuManager::iniciarCierre(EstadoJuego siguienteEstado) {
    isClosing = true; pendingState = siguienteEstado; playSound(2);
}

void MenuManager::initStars(int cantidad) {
    estrellas.clear();
    for(int i=0; i<cantidad; i++) {
        Star s; s.x = rand()%1920; s.y = rand()%1080;
        s.alpha = (rand()%100)/100.0f; s.speed = 0.005f + ((rand()%100)/5000.0f);
        s.increasing = (rand()%2==0); s.size = (rand()%10>8)?2.0f:1.0f;
        estrellas.push_back(s);
    }
}

void MenuManager::updateStars() {
    for(auto &s : estrellas) {
        if(s.increasing) { s.alpha += s.speed; if(s.alpha >= 1.0f) { s.alpha=1.0f; s.increasing=false; } }
        else { s.alpha -= s.speed; if(s.alpha <= 0.1f) { s.alpha=0.1f; s.increasing=true; } }
    }
}

void MenuManager::dibujarSoloEstrellas() {
    updateStars();
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, ALLEGRO_ONE);
    for(const auto &s : estrellas) al_draw_filled_circle(s.x, s.y, s.size, al_map_rgba_f(s.alpha, s.alpha, s.alpha, s.alpha));
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_INVERSE_ALPHA);
}

void MenuManager::dibujarTrapecioHolo(float x, float y, float w, float h, ALLEGRO_COLOR cBorde, ALLEGRO_COLOR cRelleno, float corte, bool relleno) {
    float pts[] = { x + corte, y, x + w, y, x + w, y + h - corte, x + w - corte, y + h, x, y + h, x, y + corte };
    if (relleno) {
        ALLEGRO_VERTEX v[8];
        ALLEGRO_COLOR cSombra = al_map_rgba(0, 0, 0, 150);
        v[0].x = x + w/2; v[0].y = y + h/2; v[0].z = 0; v[0].color = cSombra;
        for(int i=0; i<6; i++) { v[i+1].x = pts[i*2]; v[i+1].y = pts[i*2+1]; v[i+1].z = 0; v[i+1].color = cRelleno; }
        v[7] = v[1];
        al_draw_prim(v, NULL, NULL, 0, 8, ALLEGRO_PRIM_TRIANGLE_FAN);
    } else {
        al_draw_polygon(pts, 6, ALLEGRO_LINE_JOIN_BEVEL, cBorde, 2.0f, 0.0f);
        al_draw_line(x, y+corte, x+corte, y, cBorde, 3.0f);
        al_draw_line(x+w, y+h-corte, x+w-corte, y+h, cBorde, 3.0f);
    }
}

void MenuManager::dibujarDetalleNebulosa(float alpha) {
    float targetW = 650;
    float targetH = 350;
    float finalX = 80;
    float finalY = 1080 - 450; // SUBIDO MÁS para evitar cortes

    float uiBuild = min(1.0f, alpha * 5.0f);

    // Fade out en fase 5
    if (animTime > 25.0f) {
        uiBuild = alpha;
    }

    float currentW = targetW * uiBuild;
    float currentH = targetH * uiBuild;
    float centerX = finalX + targetW / 2;
    float centerY = finalY + targetH / 2;
    float drawX = centerX - currentW / 2;
    float drawY = centerY - currentH / 2;

    ALLEGRO_COLOR c = al_map_rgba_f(1.0f, 0.6f, 0.2f, uiBuild);
    ALLEGRO_COLOR cBg = al_map_rgba_f(0.1f, 0.05f, 0.0f, uiBuild * 0.5f);

    if (uiBuild > 0.01f) {
        dibujarTrapecioHolo(drawX, drawY, currentW, currentH, c, cBg, 20.0f, true);
        dibujarTrapecioHolo(drawX, drawY, currentW, currentH, c, cBg, 20.0f, false);
    }

    // Línea de conexión
    float centerScreenX = 1920/2; float centerScreenY = 1080/2;
    if (uiBuild > 0.5f) {
        ALLEGRO_COLOR cLine = al_map_rgba_f(1.0f, 0.6f, 0.2f, uiBuild * 0.5f);
        float endX = drawX + currentW;
        float endY = drawY;
        al_draw_line(centerScreenX - 300, centerScreenY + 200, endX, endY, cLine, 2);
        al_draw_filled_circle(endX, endY, 4, cLine);
    }

    if (uiBuild > 0.9f) {
        ALLEGRO_COLOR cText = al_map_rgba_f(1.0f, 0.5f, 0.0f, uiBuild);
        ALLEGRO_COLOR cGold = al_map_rgba_f(1.0f, 0.84f, 0.0f, uiBuild);

        // USANDO FUENTE GRANDE PARA EL TÍTULO
        al_draw_text(fuenteSubtitulo, cText, finalX + 30, finalY + 20, 0, "ANALISIS SECTOR N-42");

        string bloque1 =
            ">> CLASE: REMANENTE SUPERNOVA\n"
            ">> ESTADO: EXPANSION ACTIVA\n"
            ">> COMPONENTES DETECTADOS:";

        string bloque2 =
            "- HIDROGENO (70%)\n"
            "- HELIO (28%)\n"
            "- PARTICULAS AU (ORO)";

        al_draw_multiline_text(fuenteOpcion, cText, finalX + 30, finalY + 70, targetW - 60, 35, 0, bloque1.c_str());

        if (scanTextIndex > (int)bloque1.length()) {
            al_draw_multiline_text(fuenteOpcion, cGold, finalX + 50, finalY + 230, targetW - 60, 35, 0, bloque2.c_str());
        }
    }
}

void MenuManager::dibujarScopeCentral(float cx, float cy, ALLEGRO_BITMAP* imgZoom) {
    float expansion = 0.0f;
    float zoomLevel = 1.0f;

    // Fase 2: Construcción (10-15s)
    if (animTime > 10.0f && animTime <= 15.0f) {
        expansion = (animTime - 10.0f) / 5.0f;
        zoomLevel = 1.0f + (expansion * 19.0f);
    } else if (animTime > 15.0f && animTime <= 25.0f) {
        expansion = 1.0f;
        zoomLevel = 20.0f;
    }

    // Fase 5: Salida (25s+)
    if (animTime > 25.0f) {
        float exitTime = (animTime - 25.0f) / 1.0f;
        expansion = 1.0f - exitTime;
        zoomLevel = 20.0f - (exitTime * 19.0f);
        if (expansion < 0.0f) expansion = 0.0f;
    }

    float scopeW = 900; float scopeH = 500;
    float uiSize = min(1.0f, expansion * 10.0f);
    if (animTime > 25.0f) uiSize = expansion;

    float currentW = scopeW * uiSize;
    float currentH = scopeH * uiSize;
    float scopeX = cx - currentW / 2;
    float scopeY = cy - currentH / 2;

    ALLEGRO_COLOR c = al_map_rgba_f(1.0f, 0.6f, 0.1f, uiSize);

    // 1. DIBUJAR IMAGEN CON ZOOM DINÁMICO
    if (imgZoom && uiSize > 0.05f) {
        al_set_clipping_rectangle(scopeX + 5, scopeY + 5, currentW - 10, currentH - 10);
        int bw = al_get_bitmap_width(imgZoom);
        int bh = al_get_bitmap_height(imgZoom);
        float scaleX = (1920.0f / bw) * zoomLevel;
        float scaleY = (1080.0f / bh) * zoomLevel;
        al_draw_scaled_rotated_bitmap(imgZoom, bw / 2, bh / 2, cx, cy, scaleX, scaleY, 0, 0);
        al_reset_clipping_rectangle();
    }

    // 2. INTERFAZ MARCO
    if (uiSize > 0.1f) {
        al_draw_rectangle(scopeX, scopeY, scopeX + currentW, scopeY + currentH, c, 2);

        float corner = 40;
        al_draw_line(scopeX, scopeY + corner, scopeX, scopeY, c, 5); al_draw_line(scopeX, scopeY, scopeX + corner, scopeY, c, 5);
        al_draw_line(scopeX + currentW - corner, scopeY, scopeX + currentW, scopeY, c, 5); al_draw_line(scopeX + currentW, scopeY, scopeX + currentW, scopeY + corner, c, 5);
        al_draw_line(scopeX, scopeY + currentH - corner, scopeX, scopeY + currentH, c, 5); al_draw_line(scopeX, scopeY + currentH, scopeX + corner, scopeY + currentH, c, 5);
        al_draw_line(scopeX + currentW - corner, scopeY + currentH, scopeX + currentW, scopeY + currentH, c, 5); al_draw_line(scopeX + currentW, scopeY + currentH - corner, scopeX + currentW, scopeY + currentH, c, 5);

        al_draw_line(cx - 30, cy, cx + 30, cy, c, 2);
        al_draw_line(cx, cy - 30, cx, cy + 30, c, 2);

        dibujarHUDCombateOverlay(cx, cy, al_map_rgba_f(1.0f, 0.6f, 0.2f, uiSize * 0.5f), uiSize);

        if (uiSize > 0.8f) {
            float barX = scopeX + currentW + 15;
            float barY = scopeY;
            float barW = 20;
            float barH = currentH;

            al_draw_rectangle(barX, barY, barX + barW, barY + barH, c, 2);
            float fillH = barH * expansion;
            if(fillH > barH) fillH = barH;

            al_draw_filled_rectangle(barX + 4, barY + barH - fillH + 4, barX + barW - 4, barY + barH - 4, c);
            al_draw_textf(al_create_builtin_font(), c, barX + 30, barY + barH - fillH, 0, "x%.1f", zoomLevel);
            al_draw_text(al_create_builtin_font(), c, scopeX + 10, scopeY - 20, 0, "[ OPTICAL ZOOM ARRAY ]");
        }
    }
}

void MenuManager::dibujarContornoNave(float cx, float cy, ALLEGRO_FONT* font, float alpha) {
    if (alpha <= 0.01f) return;

    ALLEGRO_COLOR cGlow = al_map_rgba_f(1.0f, 0.2f, 0.2f, alpha);

    // Posición dentro del Scope (Desplazado a la derecha)
    float dx = cx + 250;
    float dy = cy + 50;

    // --- FALLBACK POR SI NO CARGA EL SPRITE ---
    if (!spriteAlienForContour) {
        al_draw_rectangle(dx - 50, dy - 25, dx + 50, dy + 25, cGlow, 3);
        al_draw_text(font, cGlow, dx, dy - 60, ALLEGRO_ALIGN_CENTER, "TARGET LOCKED");
    }
    else {
        int sw = al_get_bitmap_width(spriteAlienForContour);
        int sh = al_get_bitmap_height(spriteAlienForContour);
        float scale = 0.8f;
        float drawX = dx - (sw * scale) / 2;
        float drawY = dy - (sh * scale) / 2;

        al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, ALLEGRO_ONE);
        ALLEGRO_COLOR cSolid = al_map_rgba_f(alpha * 0.8f, 0.0f, 0.0f, alpha);

        al_draw_tinted_scaled_rotated_bitmap(spriteAlienForContour, cSolid, 0, 0, drawX-1, drawY, scale, scale, 0, 0);
        al_draw_tinted_scaled_rotated_bitmap(spriteAlienForContour, cSolid, 0, 0, drawX+1, drawY, scale, scale, 0, 0);
        al_draw_tinted_scaled_rotated_bitmap(spriteAlienForContour, cSolid, 0, 0, drawX, drawY-1, scale, scale, 0, 0);
        al_draw_tinted_scaled_rotated_bitmap(spriteAlienForContour, cSolid, 0, 0, drawX, drawY+1, scale, scale, 0, 0);

        al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_INVERSE_ALPHA);
    }

    // Diálogo "???" encima
    float dialogX = dx + 60;
    float dialogY = dy - 80;

    al_draw_filled_rectangle(dialogX, dialogY, dialogX + 100, dialogY + 40, al_map_rgba(0, 0, 0, 200 * alpha));
    al_draw_rectangle(dialogX, dialogY, dialogX + 100, dialogY + 40, cGlow, 2);
    al_draw_text(font, cGlow, dialogX + 50, dialogY + 5, ALLEGRO_ALIGN_CENTER, "???");
    al_draw_line(dialogX, dialogY + 20, dx, dy, cGlow, 2);
}

// --------------------------------------------------------------------------------
// CONTROLADOR PRINCIPAL
// --------------------------------------------------------------------------------
void MenuManager::dibujarFondoMenu(bool animado) {
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, ALLEGRO_ZERO);
    float centerX = 1920 / 2; float centerY = 1080 / 2;

    // FONDO BASE
    if (imgFondoNebulosa) {
        float baseZoom = 1.0f + (sin(animTime * 0.5f) + 1.0f) * 0.02f;
        int bw = al_get_bitmap_width(imgFondoNebulosa);
        int bh = al_get_bitmap_height(imgFondoNebulosa);
        al_draw_scaled_rotated_bitmap(imgFondoNebulosa, bw/2, bh/2, centerX, centerY,
                                      baseZoom * (1920.0/bw), baseZoom * (1080.0/bh), 0, 0);
    } else al_clear_to_color(al_map_rgb(10, 5, 0));

    if (animado) {
        // --- MAQUINA DE ESTADOS VISUAL ---

        // Fase 1: Idle + Escaneo (0s - 10s)
        if (animTime <= 10.0f) {
            dibujarBarridoEscaneo(1920, 1080, animTime);
            // Detalles flotantes
            float alpha = (sin(animTime * 2.0f) + 1.0f) * 0.5f;
            ALLEGRO_COLOR c = al_map_rgba_f(1.0f, 0.6f, 0.2f, alpha * 0.5f);
            al_draw_text(al_create_builtin_font(), c, 1630, 270, 0, "SEC-09 [IDLE]");
        }

        // Fase 2, 3, 4: ZOOM Y HOLOGRAMAS (10s - 25s)
        else if (animTime > 10.0f && animTime <= 25.0f) {
            dibujarScopeCentral(centerX, centerY, imgFondoZoom);

            // Fase 3: Análisis (15s+)
            if (animTime > 15.0f) {
                float buildProgress = min(1.0f, (animTime - 15.0f) / 1.0f);
                dibujarDetalleNebulosa(buildProgress);
            }

            // Fase 4: Nave (20s+)
            if (animTime > 20.0f) {
                float shipAlpha = min(1.0f, (animTime - 20.0f) / 1.0f);
                dibujarContornoNave(centerX, centerY, fuenteOpcion, shipAlpha);
            }
        }
        // Fase 5: SALIDA SINCRONIZADA (25s - 30s)
        else if (animTime > 25.0f) {
            float fadeOut = 1.0f - ((animTime - 25.0f) / 1.5f);
            if (fadeOut < 0.0f) fadeOut = 0.0f;

            dibujarScopeCentral(centerX, centerY, imgFondoZoom);
            dibujarDetalleNebulosa(fadeOut);
            dibujarContornoNave(centerX, centerY, fuenteOpcion, fadeOut);
        }
    }

    dibujarMarcoHolografico();
}

void MenuManager::dibujarMarcoHolografico() {
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_INVERSE_ALPHA);
    ALLEGRO_COLOR c = HOLO_ORANGE;
    float x1 = 40, y1 = 40, x2 = 1920 - 40, y2 = 1080 - 40;
    float alpha = transicionProgress;
    ALLEGRO_COLOR cFade = al_map_rgba_f(c.r * alpha, c.g * alpha, c.b * alpha, alpha);

    int cornerLen = 250; int diag = 40;

    // Sup Izq
    al_draw_filled_triangle(x1, y1, x1+diag, y1, x1, y1+diag, cFade);
    al_draw_line(x1+diag, y1, x1+cornerLen, y1, cFade, 4); al_draw_line(x1, y1+diag, x1, y1+cornerLen, cFade, 4);

    // Sup Der
    al_draw_filled_triangle(x2, y1, x2-diag, y1, x2, y1+diag, cFade);
    al_draw_line(x2-diag, y1, x2-cornerLen, y1, cFade, 4); al_draw_line(x2, y1+diag, x2, y1+cornerLen, cFade, 4);

    // Inf Izq
    al_draw_filled_triangle(x1, y2, x1+diag, y2, x1, y2-diag, cFade);
    al_draw_line(x1+diag, y2, x1+cornerLen, y2, cFade, 4); al_draw_line(x1, y2-diag, x1, y2-cornerLen, cFade, 4);

    // Inf Der
    al_draw_filled_triangle(x2, y2, x2-diag, y2, x2, y2-diag, cFade);
    al_draw_line(x2-diag, y2, x2-cornerLen, y2, cFade, 4); al_draw_line(x2, y2-diag, x2, y2-cornerLen, cFade, 4);

    ALLEGRO_COLOR cDim = al_map_rgba_f(c.r*0.3, c.g*0.3, c.b*0.3, alpha*0.4);
    al_draw_line(x1 + cornerLen + 20, y1 + 2, x2 - cornerLen - 20, y1 + 2, cDim, 1);
    al_draw_line(x1 + cornerLen + 20, y2 - 2, x2 - cornerLen - 20, y2 - 2, cDim, 1);
}

bool MenuManager::isMouseOver(int x, int y, int w, int h) {
    return (mouseX >= x && mouseX <= x + w && mouseY >= y && mouseY <= y + h);
}

bool MenuManager::dibujarBoton(int x, int y, int w, int h, const char* texto, int id, bool centrado, bool animarLateral) {
    if(centrado) x = (1920 - w) / 2;
    if(animarLateral) { float offset = (1.0f - transicionProgress) * 50.0f; x += (int)offset; }

    bool hover = isMouseOver(x, y, w, h);
    if (hover && seleccionActual != id) { seleccionActual = id; playSound(3); }

    bool esSeleccionado = (seleccionActual == id);
    ALLEGRO_COLOR colBorde = esSeleccionado ? HOLO_ORANGE : HOLO_ORANGE_DIM;
    ALLEGRO_COLOR colTexto = esSeleccionado ? HOLO_ORANGE : HOLO_ORANGE_DIM;
    ALLEGRO_COLOR colFondo = HOLO_BG_SHADOW;

    if (esSeleccionado && mouseClicked && hover) { colBorde = HOLO_RED_CLICK; colTexto = HOLO_RED_CLICK; }

    dibujarTrapecioHolo(x, y, w, h, colBorde, colFondo, 15.0f, true);
    dibujarTrapecioHolo(x, y, w, h, colBorde, colFondo, 15.0f, false);

    if (esSeleccionado) al_draw_filled_rectangle(x - 15, y + h/2 - 5, x - 5, y + h/2 + 5, colBorde);

    if (centrado) al_draw_text(fuenteOpcion, colTexto, x + w/2, y + h/2 - 12, ALLEGRO_ALIGN_CENTER, texto);
    else al_draw_text(fuenteOpcion, colTexto, x + 35, y + h/2 - 12, ALLEGRO_ALIGN_LEFT, texto);

    return (hover && mouseClickedOnce);
}

bool MenuManager::dibujarBotonPeque(int x, int y, int w, int h, const char* texto, bool activo) {
    bool hover = isMouseOver(x, y, w, h);
    ALLEGRO_COLOR colBorde = activo ? (hover ? HOLO_ORANGE : HOLO_ORANGE_DIM) : al_map_rgb(60,40,40);
    ALLEGRO_COLOR colTexto = activo ? HOLO_ORANGE : al_map_rgb(60,40,40);
    dibujarTrapecioHolo(x, y, w, h, colBorde, HOLO_BG_SHADOW, 5.0f, true);
    dibujarTrapecioHolo(x, y, w, h, colBorde, HOLO_BG_SHADOW, 5.0f, false);
    al_draw_text(fuenteOpcion, colTexto, x + w/2, y + h/2 - 12, ALLEGRO_ALIGN_CENTER, texto);
    return (hover && activo && mouseClickedOnce);
}

void MenuManager::dibujarVentana(int x, int y, int w, int h, const char* titulo) {
    float alpha = transicionProgress;
    if (x == 0 && y == 0) { x = (1920 - w) / 2; y = (1080 - h) / 2; }
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_INVERSE_ALPHA);
    ALLEGRO_COLOR cFondo = al_map_rgba(5, 2, 0, (int)(220 * alpha));
    ALLEGRO_COLOR cBorde = al_map_rgba(255, 170, 30, (int)(255 * alpha));
    dibujarTrapecioHolo(x, y, w, h, cBorde, cFondo, 30.0f, true);
    dibujarTrapecioHolo(x, y, w, h, cBorde, cFondo, 30.0f, false);
    al_draw_line(x + 30, y+50, x+w - 30, y+50, cBorde, 2);
    al_draw_text(fuenteSubtitulo, cBorde, x + w/2, y + 10, ALLEGRO_ALIGN_CENTER, titulo);
}

void MenuManager::dibujarBotonesPrincipales() {
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_INVERSE_ALPHA);
    int titleY = 60;
    al_draw_text(fuenteTitulo, HOLO_ORANGE, 100, titleY, ALLEGRO_ALIGN_LEFT, "PROYECTO EPSILON");
    int lineY = titleY + 70;
    int subY = lineY + 15;
    al_draw_line(100, lineY, 600, lineY, HOLO_ORANGE, 3);
    al_draw_filled_rectangle(600, lineY - 5, 610, lineY + 5, HOLO_ORANGE);
    al_draw_text(fuenteOpcion, HOLO_ORANGE_DIM, 100, subY, ALLEGRO_ALIGN_LEFT, "SYSTEM: ONLINE // V.5.9 FINAL");

    int btnW = 400; int btnH = 60;
    int startX = 1920 - 500; int startY = 400; int gap = 80;

    dibujarBoton(startX, startY, btnW, btnH, "COMENZAR MISION", 0, false, true);
    dibujarBoton(startX, startY + gap, btnW, btnH, "CONFIGURACION", 1, false, true);
    dibujarBoton(startX, startY + gap*2, btnW, btnH, "CREDITOS", 2, false, true);
    dibujarBoton(startX, startY + gap*3, btnW, btnH, "ABORTAR", 3, false, true);
}

void MenuManager::dibujarMenuSeleccionSlot(bool saves[4]) {
    int w = 800; int h = 600;
    dibujarVentana(0, 0, w, h, "SELECCIONAR RANURA");
    int startX = (1920 - 600)/2; int startY = (1080 - 600)/2 + 100;
    for(int i=0; i<4; i++) {
        string texto = "RANURA " + to_string(i+1) + (saves[i] ? " [DATOS DETECTADOS]" : " [VACIO]");
        dibujarBoton(startX, startY + i*80, 600, 60, texto.c_str(), i, false, false);
    }
    dibujarBoton(startX + 150, startY + 400, 300, 50, "VOLVER", 4, false, false);
}

void MenuManager::dibujarMenuAccionSlot(int slot) {
    dibujarVentana(0, 0, 600, 400, "OPCIONES DE DATOS");
    int cx = 1920/2; int cy = 1080/2;
    dibujarBoton(cx - 200, cy - 50, 400, 50, "CONTINUAR MISION", 0, false, false);
    dibujarBoton(cx - 200, cy + 20, 400, 50, "REINICIAR (BORRAR)", 1, false, false);
    dibujarBoton(cx - 150, cy + 120, 300, 50, "CANCELAR", 2, false, false);
}

void MenuManager::dibujarConfirmacionOverwrite() {
    dibujarVentana(0, 0, 800, 300, "ADVERTENCIA");
    al_draw_text(fuenteOpcion, HOLO_RED_CLICK, 1920/2, 1080/2 - 20, ALLEGRO_ALIGN_CENTER, "SE BORRARAN LOS DATOS ANTERIORES.");
    dibujarBoton(1920/2 - 250, 1080/2 + 50, 200, 50, "BORRAR", 0, false, false);
    dibujarBoton(1920/2 + 50, 1080/2 + 50, 200, 50, "CANCELAR", 1, false, false);
}

void MenuManager::dibujarConfiguracionNuevoJuego(const ConfiguracionPartida& config, int paso) {
    int w = 800; int h = 600; int winY = (1080 - h)/2;
    dibujarVentana(0, 0, w, h, "CONFIGURACION DE MISION");
    int startY = winY + 150; int spacing = 120; int cx = 1920/2;
    string t1 = "SISTEMAS A GENERAR: " + to_string(config.cantidadSistemas);
    dibujarBoton(cx - 200, startY, 400, 50, t1.c_str(), 0, false, false);
    dibujarBotonPeque(cx - 260, startY, 50, 50, "-", true); dibujarBotonPeque(cx + 210, startY, 50, 50, "+", true);
    string dif = (config.dificultad == 1) ? "FACIL" : (config.dificultad == 2) ? "NORMAL" : "DIFICIL";
    string t2 = "AMENAZA: " + dif;
    dibujarBoton(cx - 200, startY + spacing, 400, 50, t2.c_str(), 1, false, false);
    dibujarBotonPeque(cx - 260, startY + spacing, 50, 50, "-", true); dibujarBotonPeque(cx + 210, startY + spacing, 50, 50, "+", true);
    dibujarBoton(cx - 250, startY + spacing*2 + 50, 500, 60, "[ INICIAR DESPEGUE ]", 2, false, false);
    dibujarBoton(cx - 150, startY + spacing*3 + 50, 300, 50, "CANCELAR", 3, false, false);
}

void MenuManager::dibujarOpciones(const OpcionesGlobales& opciones) {
    dibujarVentana(0, 0, 900, 700, "AJUSTES DEL SISTEMA");
    int w = 900; int h = 700; int startY = (1080 - h)/2 + 100; int startX = (1920 - w)/2 + 50; int spacing = 80; int valX = startX + 400;
    const char* lbl[] = {"VOLUMEN MUSICA", "VOLUMEN SFX", "BRILLO HUD", "PANTALLA COMPLETA", "AYUDA", "REGRESAR"};
    for(int i=0; i<6; i++) {
        al_draw_text(fuenteOpcion, (seleccionActual == i) ? HOLO_ORANGE : HOLO_ORANGE_DIM, startX, startY + i*spacing + 10, ALLEGRO_ALIGN_LEFT, lbl[i]);
        if(i <= 2) {
            dibujarBotonPeque(valX, startY + i*spacing, 40, 40, "-", true);
            dibujarBotonPeque(valX + 300, startY + i*spacing, 40, 40, "+", true);
            int maxVal = 10; int val = (i==0)?(int)(opciones.volumenMusica*10):(i==1)?(int)(opciones.volumenSFX*10):opciones.brillo;
            for(int b=0; b<maxVal; b++) al_draw_filled_rectangle(valX + 50 + (b*24), startY + i*spacing + 5, valX + 50 + (b*24) + 20, startY + i*spacing + 35, (b < val) ? HOLO_ORANGE : al_map_rgb(50,30,0));
            if(isMouseOver(startX, startY + i*spacing, 700, 40)) seleccionActual = i;
        } else if (i==3) {
            al_draw_text(fuenteOpcion, HOLO_ORANGE, valX + 150, startY + i*spacing + 10, ALLEGRO_ALIGN_CENTER, opciones.pantallaCompleta ? "SI" : "NO");
            if(isMouseOver(startX, startY + i*spacing, 700, 40)) seleccionActual = i;
        } else dibujarBoton(valX, startY + i*spacing, 300, 40, "SELECCIONAR", i, false, false);
    }
}

void MenuManager::dibujarCreditos() {
    dibujarVentana(0, 0, 800, 600, "CREDITOS");
    al_draw_text(fuenteOpcion, HOLO_ORANGE, 1920/2, 1080/2 - 50, ALLEGRO_ALIGN_CENTER, "PROGRAMACION Y DISEÑO");
    al_draw_text(fuenteSubtitulo, HOLO_ORANGE_DIM, 1920/2, 1080/2 + 10, ALLEGRO_ALIGN_CENTER, "ALUMNO UNAQ");
    dibujarBoton(1920/2 - 150, 1080/2 + 200, 300, 50, "REGRESAR", 0, false, false);
}

void MenuManager::dibujarMenuPausa() {
    dibujarVentana(0, 0, 500, 500, "PAUSA");
    int startY = (1080 - 500)/2 + 100;
    const char* opts[] = {"CONTINUAR", "GUARDAR PROGRESO", "OPCIONES", "ABANDONAR"};
    for(int i=0; i<4; i++) dibujarBoton(1920/2 - 175, startY + i*80, 350, 50, opts[i], i, false, false);
}

void MenuManager::dibujarConfirmacionSalida() {
    dibujarVentana(0, 0, 700, 300, "CONFIRMAR SALIDA");
    al_draw_text(fuenteOpcion, HOLO_RED_CLICK, 1920/2, 1080/2 - 20, ALLEGRO_ALIGN_CENTER, "PERDERAS EL PROGRESO NO GUARDADO.");
    dibujarBoton(1920/2 - 220, 1080/2 + 50, 200, 50, "REGRESAR", 0, false, false);
    dibujarBoton(1920/2 + 20, 1080/2 + 50, 200, 50, "SALIR", 1, false, false);
}

Point2D MenuManager::proyectar3D(float x, float y, float z, int cx, int cy) {
    float dx = x; float dy = y; float dz = z;
    float radY = mapRotY * ALLEGRO_PI / 180.0f;
    float x1 = dx * cos(radY) - dz * sin(radY);
    float z1 = dx * sin(radY) + dz * cos(radY);
    float radX = mapRotX * ALLEGRO_PI / 180.0f;
    float y2 = dy * cos(radX) - z1 * sin(radX);
    float z2 = dy * sin(radX) + z1 * cos(radX);
    Point2D p; p.x = cx + x1 * mapZoom; p.y = cy + y2 * mapZoom; p.z_depth = z2;
    return p;
}

void MenuManager::dibujarMapaTactico(const CMAPA& mapa, const DatosJugador& jugador) {
    al_clear_to_color(al_map_rgb(5, 10, 20));
    dibujarSoloEstrellas();
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ALPHA, ALLEGRO_INVERSE_ALPHA);

    al_draw_text(fuenteSubtitulo, HOLO_ORANGE, 50, 20, 0, "MAPA TACTICO");
    al_draw_text(fuenteOpcion, HOLO_ORANGE_DIM, 50, 70, 0, "[R CLICK] ROTAR  |  [RUEDA] ZOOM  |  [ESPACIO] VIAJAR A SELECCION");

    int cx = 1920 / 2; int cy = 1080 / 2;
    nodoHover = nullptr;
    const vector<NodoSector*>& nodos = mapa.GetGalaxia();

    for(auto nodo : nodos) {
        Point2D p1 = proyectar3D(nodo->x, nodo->y, nodo->z, cx, cy);
        for(auto vecino : nodo->conexiones) {
             if(vecino->id > nodo->id && (vecino->visitado || nodo->visitado || nodo == jugador.sectorActual || vecino == jugador.sectorActual)) {
                 Point2D p2 = proyectar3D(vecino->x, vecino->y, vecino->z, cx, cy);
                 ALLEGRO_COLOR cLinea = al_map_rgba(50, 100, 150, 50);
                 if(jugador.sectorActual && nodoDestino) {
                    if((nodo == jugador.sectorActual && vecino == nodoDestino) || (vecino == jugador.sectorActual && nodo == nodoDestino)) {
                        cLinea = al_map_rgba(100, 255, 100, 150);
                    }
                 }
                 al_draw_line(p1.x, p1.y, p2.x, p2.y, cLinea, 1);
             }
        }
    }

    for(auto nodo : nodos) {
        Point2D p = proyectar3D(nodo->x, nodo->y, nodo->z, cx, cy);
        ALLEGRO_COLOR cEstrella = al_map_rgb(255, 255, 255);

        if (!nodo->visitado && nodo != jugador.sectorActual) {
            cEstrella = HOLO_GRAY_UNVISITED;
        } else {
            switch(nodo->tipoEstrella) {
                case E_HIPERGIGANTE: cEstrella = al_map_rgb(200, 230, 255); break;
                case E_GIGANTE: cEstrella = al_map_rgb(255, 100, 50); break;
                case E_ENANA: cEstrella = al_map_rgb(255, 220, 0); break;
                case E_NEUTRONES: cEstrella = HOLO_CYAN; break;
                default: cEstrella = al_map_rgb(255, 255, 255); break;
            }
        }

        float radio = 6.0f;
        float distMouse = sqrt(pow(mouseX - p.x, 2) + pow(mouseY - p.y, 2));
        if (distMouse < radio + 8.0f) {
            nodoHover = nodo;
            al_draw_circle(p.x, p.y, radio + 8, HOLO_GREEN, 2);
            al_draw_filled_rectangle(mouseX + 15, mouseY, mouseX + 250, mouseY + 60, al_map_rgba(0,0,0,200));
            al_draw_rectangle(mouseX + 15, mouseY, mouseX + 250, mouseY + 60, HOLO_GREEN, 1);
            al_draw_textf(fuenteOpcion, HOLO_GREEN, mouseX + 25, mouseY + 5, 0, "SISTEMA %d", nodo->id);
            const char* nTipo = (!nodo->visitado && nodo != jugador.sectorActual) ? "DESCONOCIDO" : "IDENTIFICADO";
            al_draw_text(fuenteOpcion, HOLO_ORANGE_DIM, mouseX + 25, mouseY + 30, 0, nTipo);
        }

        if (nodo == nodoDestino) {
             al_draw_circle(p.x, p.y, radio + 5, al_map_rgb(255, 255, 0), 2);
             al_draw_line(p.x, p.y, p.x, p.y - 30, al_map_rgb(255, 255, 0), 1);
             al_draw_text(fuenteOpcion, al_map_rgb(255, 255, 0), p.x, p.y - 45, ALLEGRO_ALIGN_CENTER, "DESTINO");
        }
        if (nodo == jugador.sectorActual) {
            al_draw_circle(p.x, p.y, radio + 10, HOLO_RED_CLICK, 2);
            al_draw_text(fuenteOpcion, HOLO_RED_CLICK, p.x, p.y + 25, ALLEGRO_ALIGN_CENTER, "TU NAVE");
        }
        al_draw_filled_circle(p.x, p.y, radio, cEstrella);
    }
}

void MenuManager::abrirAyudaExterna() {
    #ifdef _WIN32
        system("start assets/manual.txt");
    #else
        system("xdg-open assets/manual.txt");
    #endif
}

EstadoJuego MenuManager::manejarInputPrincipal(const ALLEGRO_EVENT& ev) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && ev.mouse.button == 1) { mouseClicked = true; mouseClickedOnce = true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked = false;
    if (ev.type == ALLEGRO_EVENT_KEY_DOWN) {
        if (ev.keyboard.keycode == ALLEGRO_KEY_DOWN) { seleccionActual = (seleccionActual + 1) % 4; playSound(3); }
        else if (ev.keyboard.keycode == ALLEGRO_KEY_UP) { seleccionActual = (seleccionActual - 1 + 4) % 4; playSound(3); }
    }
    if ((ev.type == ALLEGRO_EVENT_KEY_DOWN && ev.keyboard.keycode == ALLEGRO_KEY_ENTER) || (mouseClickedOnce && seleccionActual != -1)) {
        playSound(0); int sel = seleccionActual; resetearSeleccion();
        if (sel == 0) return MENU_JUGAR;
        if (sel == 1) return MENU_OPCIONES;
        if (sel == 2) return MENU_CREDITOS;
        if (sel == 3) return SALIR;
    }
    mouseClickedOnce = false;
    return MENU_PRINCIPAL;
}

EstadoJuego MenuManager::manejarInputSeleccionSlot(const ALLEGRO_EVENT& ev, int& slotSeleccionado, bool saves[4]) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && ev.mouse.button == 1) { mouseClicked = true; mouseClickedOnce = true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked = false;
    if(mouseClickedOnce && seleccionActual != -1) {
        if(seleccionActual == 4) { playSound(2); resetearSeleccion(); return MENU_PRINCIPAL; }
        playSound(0); slotSeleccionado = seleccionActual + 1; mouseClickedOnce=false;
        return saves[seleccionActual] ? MENU_ACCION_SLOT : MENU_NUEVO_JUEGO;
    }
    mouseClickedOnce = false;
    return MENU_JUGAR;
}

EstadoJuego MenuManager::manejarInputAccionSlot(const ALLEGRO_EVENT& ev) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN) { mouseClicked = true; mouseClickedOnce = true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked = false;
    if(mouseClickedOnce && seleccionActual != -1) {
        playSound(0); int sel = seleccionActual; mouseClickedOnce = false;
        if(sel==0) return JUEGO_ACTIVO;
        if(sel==1) return MENU_CONFIRMAR_OVERWRITE;
        if(sel==2) return MENU_JUGAR;
    }
    mouseClickedOnce = false;
    return MENU_ACCION_SLOT;
}

EstadoJuego MenuManager::manejarInputOverwrite(const ALLEGRO_EVENT& ev) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN) { mouseClicked = true; mouseClickedOnce = true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked = false;
    if(mouseClickedOnce && seleccionActual != -1) {
        playSound(0); int sel = seleccionActual; mouseClickedOnce = false;
        return (sel==0) ? MENU_NUEVO_JUEGO : MENU_ACCION_SLOT;
    }
    mouseClickedOnce = false;
    return MENU_CONFIRMAR_OVERWRITE;
}

EstadoJuego MenuManager::manejarInputNuevoJuego(const ALLEGRO_EVENT& ev, ConfiguracionPartida& config, int& paso) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && ev.mouse.button == 1) { mouseClicked = true; mouseClickedOnce = true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked = false;
    int winY = (1080 - 600)/2; int startY = winY + 150; int spacing = 120; int cx = 1920/2;
    if (isMouseOver(cx - 260, startY, 50, 50) && mouseClickedOnce) { config.cantidadSistemas = max(10, config.cantidadSistemas - 5); playSound(0); mouseClickedOnce=false; }
    if (isMouseOver(cx + 210, startY, 50, 50) && mouseClickedOnce) { config.cantidadSistemas = min(100, config.cantidadSistemas + 5); playSound(0); mouseClickedOnce=false; }
    if (isMouseOver(cx - 260, startY + spacing, 50, 50) && mouseClickedOnce) { config.dificultad = (config.dificultad == 1) ? 3 : config.dificultad - 1; playSound(0); mouseClickedOnce=false; }
    if (isMouseOver(cx + 210, startY + spacing, 50, 50) && mouseClickedOnce) { config.dificultad = (config.dificultad % 3) + 1; playSound(0); mouseClickedOnce=false; }
    if (mouseClickedOnce && seleccionActual != -1) {
        paso = seleccionActual;
        if (paso == 2) { playSound(1); mouseClickedOnce = false; return JUEGO_ACTIVO; }
        if (paso == 3) { playSound(2); mouseClickedOnce = false; return MENU_PRINCIPAL; }
    }
    mouseClickedOnce = false;
    return MENU_NUEVO_JUEGO;
}

EstadoJuego MenuManager::manejarInputOpciones(const ALLEGRO_EVENT& ev, OpcionesGlobales& opciones, ALLEGRO_DISPLAY* display) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN) { mouseClicked = true; mouseClickedOnce = true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked = false;
    int startY = (1080 - 700)/2 + 100; int startX = (1920 - 900)/2 + 50; int spacing = 80; int valX = startX + 400;
    for(int i=0; i<3; i++) {
        if (isMouseOver(valX, startY + i*spacing, 40, 40) && mouseClickedOnce) {
            playSound(0);
            if(i==0) opciones.volumenMusica = max(0.0f, opciones.volumenMusica - 0.1f);
            if(i==1) opciones.volumenSFX = max(0.0f, opciones.volumenSFX - 0.1f);
            if(i==2) opciones.brillo = max(0, opciones.brillo - 1);
            mouseClickedOnce = false;
        }
        if (isMouseOver(valX + 300, startY + i*spacing, 40, 40) && mouseClickedOnce) {
            playSound(0);
            if(i==0) opciones.volumenMusica = min(1.0f, opciones.volumenMusica + 0.1f);
            if(i==1) opciones.volumenSFX = min(1.0f, opciones.volumenSFX + 0.1f);
            if(i==2) opciones.brillo = min(10, opciones.brillo + 1);
            mouseClickedOnce = false;
        }
    }
    if (mouseClickedOnce && seleccionActual != -1) {
        int sel = seleccionActual;
        if (sel == 3) { opciones.pantallaCompleta = !opciones.pantallaCompleta; al_set_display_flag(display, ALLEGRO_FULLSCREEN_WINDOW, opciones.pantallaCompleta); playSound(1); }
        if (sel == 4) { playSound(1); abrirAyudaExterna(); }
        if (sel == 5) { playSound(2); mouseClickedOnce=false; return MENU_PRINCIPAL; }
    }
    mouseClickedOnce = false;
    return MENU_OPCIONES;
}

EstadoJuego MenuManager::manejarInputPausa(const ALLEGRO_EVENT& ev) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN) { mouseClicked=true; mouseClickedOnce=true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked=false;
    if(mouseClickedOnce && seleccionActual != -1) {
        playSound(0); int s = seleccionActual; mouseClickedOnce=false;
        EstadoJuego destino = MENU_PAUSA;
        if(s==0) destino = JUEGO_ACTIVO;
        else if(s==1) { }
        else if(s==2) destino = MENU_OPCIONES;
        else if(s==3) destino = MENU_CONFIRMAR_SALIDA;
        if(destino != MENU_PAUSA) iniciarCierre(destino);
        if(s==1) return MENU_PAUSA;
    }
    if (ev.type == ALLEGRO_EVENT_KEY_DOWN && ev.keyboard.keycode == ALLEGRO_KEY_ESCAPE) { iniciarCierre(JUEGO_ACTIVO); }
    mouseClickedOnce=false;
    return MENU_PAUSA;
}

EstadoJuego MenuManager::manejarInputConfirmacion(const ALLEGRO_EVENT& ev) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN) { mouseClicked=true; mouseClickedOnce=true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked=false;
    if(mouseClickedOnce && seleccionActual != -1) {
        playSound(0); int s = seleccionActual; mouseClickedOnce=false;
        return (s==0) ? MENU_PAUSA : MENU_PRINCIPAL;
    }
    mouseClickedOnce=false;
    return MENU_CONFIRMAR_SALIDA;
}

EstadoJuego MenuManager::manejarInputCreditos(const ALLEGRO_EVENT& ev) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN) { mouseClicked=true; mouseClickedOnce=true; }
    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP) mouseClicked=false;
    if(mouseClickedOnce && seleccionActual==0) {
        playSound(2); mouseClickedOnce=false; return MENU_PRINCIPAL;
    }
    mouseClickedOnce=false;
    return MENU_CREDITOS;
}

EstadoJuego MenuManager::manejarInputMapa(const ALLEGRO_EVENT& ev, const DatosJugador& jugador) {
    if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) { mouseX = ev.mouse.x; mouseY = ev.mouse.y; }

    if (ev.type == ALLEGRO_EVENT_KEY_DOWN && (ev.keyboard.keycode == ALLEGRO_KEY_ESCAPE || ev.keyboard.keycode == ALLEGRO_KEY_M)) {
        playSound(2); return JUEGO_ACTIVO;
    }

    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && ev.mouse.button == 2) {
        mouseDragging = true; lastMouseX = ev.mouse.x; lastMouseY = ev.mouse.y;
    }
    else if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP && ev.mouse.button == 2) {
        mouseDragging = false;
    }
    else if (ev.type == ALLEGRO_EVENT_MOUSE_AXES && mouseDragging) {
        float dx = ev.mouse.x - lastMouseX; float dy = ev.mouse.y - lastMouseY;
        mapRotY += dx * 0.5f; mapRotX += dy * 0.5f;
        lastMouseX = ev.mouse.x; lastMouseY = ev.mouse.y;
    }
    else if (ev.type == ALLEGRO_EVENT_MOUSE_AXES && ev.mouse.dz != 0) {
        mapZoom += ev.mouse.dz * 0.1f;
        if(mapZoom < 0.2f) { mapZoom=0.2f; }
        if(mapZoom > 3.0f) { mapZoom=3.0f; }
    }

    if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && ev.mouse.button == 1) {
        if (nodoHover) {
            playSound(3);
            nodoDestino = nodoHover;
        }
    }

    if (ev.type == ALLEGRO_EVENT_KEY_DOWN && ev.keyboard.keycode == ALLEGRO_KEY_SPACE) {
        if (nodoDestino && jugador.sectorActual) {
            bool conectados = false;
            for(auto v : jugador.sectorActual->conexiones) {
                if(v == nodoDestino) conectados = true;
            }
            if(conectados) {
                playSound(0);
                return INICIANDO_WARP;
            } else {
                playSound(2);
            }
        }
    }
    return MENU_MAPA;
}

void MenuManager::dibujarAlertaEnemigo(float tiempoRestante) {}
void MenuManager::dibujarHUDCombate(const DatosCombate& datos) {}
void MenuManager::dibujarPantallaDerrota() {}
void MenuManager::dibujarPantallaVictoria(int puntosGanados) {}

void MenuManager::resetearSeleccion() {
    seleccionActual = -1; transicionProgress = 0.0f; isClosing = false; mouseClicked = false; mouseClickedOnce = false;
    nodoDestino = nullptr;
}
