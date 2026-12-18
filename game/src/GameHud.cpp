// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#include "game/GameHud.h"
#include "game/AvatarMesh.h"
#include "game/FurCards.h"
#include "game/Units.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdlgpu3.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace game {

using namespace eps;
using Kind = TargetRef::Kind;

namespace {

constexpr float kTau = 6.2831853f;
constexpr float kLeftWidth = 372.0f;   // ancho de los paneles de la izquierda: dejan sitio a la letra
constexpr float kHeadingSpacing = 0.18f;  // separacion extra entre letras de una cabecera, en partes de su tamano
constexpr float kObjectiveTop = 112.0f;  // el objetivo del tutorial, bajo el nombre del sistema
constexpr float kCursorNotice = kObjectiveTop + 48.0f;  // y el aviso del cursor, bajo el objetivo
constexpr float kShipPanelHeight = 410.0f;  // con la defensa: escudo, conos y calor
constexpr float kRightWidth = 376.0f;

// Tema de la interfaz (portado de Engineer Genesis). En vez de tocar cada color, Rgba() los gira
// todos por su matiz, asi que la paleta entera se cambia aqui. Estilo limpio y elegante: lineas
// finas y tenues, velos oscuros translucidos, texto claro y un unico acento.
// Aqui el acento es un naranja rojizo (en Genesis era blanco frio). Lo que NO se toca: el rojo
// de peligro, el naranja vivo de lo pulsado, el verde y el violeta, que siguen diciendo lo mismo.
struct HudTheme {
    float accentHue = 14.0f;       // matiz del acento (0 rojo, 30 naranja)
    float lineSat = 0.78f;         // saturacion de lineas y marcos
    float lineFade = 0.62f;        // opacidad relativa de lineas: finas, casi translucidas
    float activeHue = 22.0f;       // lo activo: naranja claro casi blanco
    float activeSat = 0.40f;
    float textSat = 0.10f;         // el texto es un blanco calido apenas teñido
    float textHue = 20.0f;
    float veilSat = 0.30f;         // fondos: velo oscuro de tono rojizo
    float veilValue = 0.65f;
    float veilFade = 0.55f;        // y mas transparente
    float signalSat = 0.75f;       // las senales sobre el espacio siguen siendo cian, algo suavizado
    float signalFade = 0.92f;
};
constexpr HudTheme kTheme{};

void HsvToRgb(float h, float s, float v, int& r, int& g, int& b) {
    const float c = v * s, x = c * (1.0f - std::fabs(std::fmod(h / 60.0f, 2.0f) - 1.0f)), m = v - c;
    float r1 = 0, g1 = 0, b1 = 0;
    const int sector = static_cast<int>(h / 60.0f) % 6;
    switch (sector) {
        case 0: r1 = c; g1 = x; break;
        case 1: r1 = x; g1 = c; break;
        case 2: g1 = c; b1 = x; break;
        case 3: g1 = x; b1 = c; break;
        case 4: r1 = x; b1 = c; break;
        default: r1 = c; b1 = x; break;
    }
    r = static_cast<int>(std::lround((r1 + m) * 255.0f));
    g = static_cast<int>(std::lround((g1 + m) * 255.0f));
    b = static_cast<int>(std::lround((b1 + m) * 255.0f));
}

// Gira (r, g, b) al tema y devuelve por cuanto se multiplica la opacidad.
float Themed(int& r, int& g, int& b) {
    const float rf = r / 255.0f, gf = g / 255.0f, bf = b / 255.0f;
    const float high = std::max({rf, gf, bf}), low = std::min({rf, gf, bf});
    const float delta = high - low;
    if (high <= 0.0f || delta / high < 0.15f) return 1.0f;  // grises y negros, tal cual
    float hue = 0.0f;
    if (high == rf) hue = 60.0f * std::fmod((gf - bf) / delta, 6.0f);
    else if (high == gf) hue = 60.0f * ((bf - rf) / delta + 2.0f);
    else hue = 60.0f * ((rf - gf) / delta + 4.0f);
    if (hue < 0.0f) hue += 360.0f;
    const float sat = delta / high;
    const bool background = high < 0.3f && hue >= 10.0f && hue <= 46.0f;
    const bool amber = !background && hue >= 26.0f && hue <= 46.0f;
    const bool yellow = !background && hue > 46.0f && hue <= 62.0f;
    const bool cyan = hue >= 175.0f && hue <= 200.0f;
    if (!background && !amber && !yellow && !cyan) return 1.0f;
    const HudTheme& t = kTheme;
    float newHue = t.accentHue, newSat = t.lineSat, value = high, fade = 1.0f;
    if (background) {
        newSat = std::min(sat, t.veilSat);
        value = high * t.veilValue;
        fade = t.veilFade;
    } else if (amber && sat < 0.40f) {  // texto claro (255,232,188): blanco calido
        newHue = t.textHue;
        newSat = t.textSat;
    } else if (amber) {
        newSat = t.lineSat * std::min(1.0f, sat + 0.2f);
        fade = t.lineFade;
        if (sat < 0.7f) {  // el texto apagado (206,146,74): mas legible que una linea
            value = std::min(1.0f, high * 1.2f);
            newSat = 0.45f;
            fade = 0.95f;
        }
    } else if (yellow) {
        newHue = t.activeHue;
        newSat = t.activeSat;
        value = 1.0f;
    } else {
        newHue = hue;
        newSat = sat * t.signalSat;
        fade = t.signalFade;
    }
    HsvToRgb(newHue, newSat, value, r, g, b);
    return fade;
}

ImU32 Rgba(int r, int g, int b, float a = 1.0f) {
    const float fade = Themed(r, g, b);
    return IM_COL32(r, g, b, static_cast<int>(std::clamp(a * fade, 0.0f, 1.0f) * 255.0f));
}

ImU32 WithAlpha(ImU32 color, float a) {
    const float old = static_cast<float>((color >> IM_COL32_A_SHIFT) & 0xFF);
    return (color & ~IM_COL32_A_MASK) | (static_cast<ImU32>(std::clamp(old * a, 0.0f, 255.0f)) << IM_COL32_A_SHIFT);
}

// --- Texto de holograma -------------------------------------------------------------------------
// El logotipo y todo lo alienigena (Epsilon Xeno y Epsilon Holo) se cortan en franjas horizontales
// de alto irregular, como las que ya traen esas fuentes (tools/fuentes_holograma.py). Cada franja,
// y cada mitad de ella en el logotipo, salta de lado, se atenua o desaparece segun el tiempo: unos
// nueve cortes por segundo, y cada pocos segundos un fogonazo en el que todo se descompone a la vez.
// Todo sale de un hash del tiempo y de la semilla, asi que no hay estado que guardar.
std::uint32_t GlitchHash(std::uint32_t a, std::uint32_t b) {
    std::uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu;
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;
    return h;
}
float GlitchUnit(std::uint32_t a, std::uint32_t b) { return static_cast<float>(GlitchHash(a, b) & 0xFFFFFFu) / 16777216.0f; }
std::uint32_t GlitchSeed(const char* s) {
    std::uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ static_cast<unsigned char>(*s)) * 16777619u;
    return h;
}
// 1 durante un instante cada pocos segundos, 0 el resto.
float GlitchBurst(double t, std::uint32_t seed) {
    const double period = 2.2 + 1.1 * GlitchUnit(seed, 3u);
    return std::fmod(t + GlitchUnit(seed, 9u) * period, period) < 0.16 ? 1.0f : 0.0f;
}

// Dibuja text con su esquina superior izquierda en pos. chaos va de 0 (casi quieto) a 1 (el logotipo).
void GlitchText(ImDrawList* d, ImFont* font, float px, ImVec2 pos, ImU32 color, const char* text, double t, float chaos, std::uint32_t seed) {
    const float width = font->CalcTextSizeA(px, 1.0e6f, 0.0f, text).x;
    const std::uint32_t jitter = static_cast<std::uint32_t>(t * 9.0), fade = static_cast<std::uint32_t>(t * 4.0);
    const float burst = GlitchBurst(t, seed);
    const float base = std::max(px / 9.0f, 3.0f), end = px * 1.12f;
    float y = -0.12f * px;
    for (std::uint32_t k = 0; y < end; ++k) {
        const float h = base * (0.5f + 1.2f * GlitchUnit(seed, k));
        const float top = pos.y + y, bottom = pos.y + std::min(y + h, end);
        y += h;
        const bool split = chaos >= 0.6f && width > px * 2.0f && GlitchUnit(seed + 11u, k) < 0.45f;
        const float cut = pos.x + width * (0.25f + 0.5f * GlitchUnit(seed + 5u, k));
        for (std::uint32_t seg = 0; seg < (split ? 2u : 1u); ++seg) {
            const std::uint32_t id = seed + k * 131u + seg * 17u;
            float dx = 0.0f, alpha = 1.0f;
            if (GlitchUnit(id, jitter) < 0.30f * chaos + 0.55f * burst) {
                dx = (GlitchUnit(id, jitter + 7919u) - 0.5f) * 2.0f * px * 0.12f * chaos * (1.0f + 2.0f * burst);
            }
            const float q = GlitchUnit(id + 3u, fade);
            const float gone = 0.10f * chaos + 0.25f * burst * chaos, dim = 0.30f * chaos;
            if (q < gone) continue;
            if (q < gone + dim) alpha = 0.3f;
            const float x0 = seg == 0 ? pos.x - px * 1.5f : cut;
            const float x1 = split && seg == 0 ? cut : pos.x + width + px * 1.5f;
            d->PushClipRect(ImVec2(x0, top), ImVec2(x1, bottom), true);
            d->AddText(font, px, ImVec2(pos.x + dx, pos.y), alpha < 1.0f ? WithAlpha(color, alpha) : color, text);
            d->PopClipRect();
        }
    }
}

// Ambar sobre negro tostado, con amarillo para lo activo.
const ImU32 kAmber = Rgba(255, 170, 40), kAmberDim = Rgba(255, 150, 40, 0.34f), kAmberFaint = Rgba(255, 150, 40, 0.12f);
const ImU32 kYellow = Rgba(255, 228, 96), kOrange = Rgba(255, 110, 24);
const ImU32 kText = Rgba(255, 232, 188), kMuted = Rgba(206, 146, 74);
const ImU32 kPanel = Rgba(18, 10, 4, 0.82f), kPanelDeep = Rgba(8, 4, 2, 0.88f), kShadow = Rgba(0, 0, 0, 0.85f);
const ImU32 kHostile = Rgba(255, 58, 40), kNeutral = Rgba(208, 240, 120), kVoid = Rgba(204, 132, 255), kOwn = Rgba(255, 228, 96);
// Lo que se pinta sobre el espacio no puede ser blanco: la nebulosa es roja, amarilla y gris, y el
// blanco se pierde en el gris y en las estrellas. El cian es el contrario del rojo y del naranja y
// no existe en la nebulosa, asi que se ve en las tres. Lleva debajo un trazo de tinta oscura.
const ImU32 kSignal = Rgba(70, 232, 255), kSignalDim = Rgba(70, 232, 255, 0.38f), kSignalFaint = Rgba(70, 232, 255, 0.14f), kInk = Rgba(0, 12, 28, 0.85f);
const ImU32 kUnknown = kSignal;

std::string Format(const char* format, ...) {
    char text[220];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    return text;
}

std::string Distance(double km) {
    if (km >= 9.46e11) return Format("%.2f al", km / 9.4607304725808e12);
    if (km >= 7.5e6) return Format("%.2f UA", km / 1.495978707e8);
    if (km >= 1.0e6) return Format("%.2f M km", km / 1.0e6);
    return Format("%.0f km", km);
}

std::string Speed(double kmPerSecond) {
    if (kmPerSecond >= kLightSpeed * 1.0001) return Format("%.0f c", kmPerSecond / kLightSpeed);
    if (kmPerSecond >= kLightSpeed * 0.01) return Format("%.4f c", kmPerSecond / kLightSpeed);
    return Format("%.0f km/s", kmPerSecond);
}

// Donde ha quedado este fotograma cada cosa que el tutorial puede senalar. Cada panel, tecla u
// opcion de la rueda apunta aqui su rectangulo al dibujarse; al final, la guia los busca.
struct Spots {
    struct Spot {
        bool seen = false;
        bool folded = false;  // es la cabecera de una ventana plegada: hay que desplegarla
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    };
    std::array<Spot, static_cast<std::size_t>(Highlight::Count)> at{};
    Highlight want = Highlight::None;  // lo que senala el paso ahora
    const Spot& operator[](Highlight h) const { return at[static_cast<std::size_t>(h)]; }
};

// Lienzo con el estado del raton: un boton se dibuja y se comprueba en la misma llamada.
struct Ui {
    ImDrawList* d;
    float s;
    double t;
    ImFont* text;
    ImFont* title;
    ImFont* alien;
    ImFont* logo;
    const HudInput& in;
    std::vector<HudAction>& actions;
    std::uint64_t& hovered;  // primer elemento bajo el cursor del fotograma; 0 = ninguno
    Spots* spots = nullptr;  // donde apuntar lo que el tutorial puede senalar; nulo = no se apunta
    // Curvatura del visor (menu): lo dibujado se abomba desde el centro de una pantalla de
    // curveW x curveH; el raton se endereza con la curva inversa. 0 = plano.
    float curve = 0.0f, curveW = 0.0f, curveH = 0.0f;

    // Donde estaria el raton antes de curvar: se invierte p' = c + (p - c)(1 + k r^2) iterando.
    ImVec2 Mouse() const {
        if (curve <= 0.0f) return ImVec2(in.mouseX, in.mouseY);
        const float cx = curveW * 0.5f, cy = curveH * 0.5f;
        ImVec2 p(in.mouseX, in.mouseY);
        for (int i = 0; i < 4; ++i) {
            const float nx = (p.x - cx) / cx, ny = (p.y - cy) / cy;
            const float bend = 1.0f + curve * (nx * nx + ny * ny);
            p = ImVec2(cx + (in.mouseX - cx) / bend, cy + (in.mouseY - cy) / bend);
        }
        return p;
    }

    // Apunta donde ha quedado algo que el tutorial puede senalar.
    void Mark(Highlight h, float x, float y, float w, float hh, bool folded = false) const {
        if (!spots || h == Highlight::None || h == Highlight::Count) return;
        spots->at[static_cast<std::size_t>(h)] = {true, folded, x, y, x + w, y + hh};
    }
    // La opcion de la rueda que el paso senala; Count = ninguna.
    WheelOption WantedOption() const {
        if (!spots) return WheelOption::Count;
        const HighlightTarget where = Locate(spots->want);
        return where.where == HighlightTarget::Where::Wheel ? where.option : WheelOption::Count;
    }

    void Label(float x, float y, float size, ImU32 color, const std::string& value) const { LabelIn(text, x, y, size, color, value); }
    void LabelIn(ImFont* font, float x, float y, float size, ImU32 color, const std::string& value) const {
        if (font == alien && alien != text) {  // lo alienigena tiembla: es un holograma (ver GlitchText)
            const float chaos = size >= 20.0f ? 0.6f : size >= 14.0f ? 0.4f : 0.25f;
            const std::uint32_t seed = GlitchSeed(value.c_str());
            GlitchText(d, font, size * s, ImVec2(std::floor(x) + 1.0f, std::floor(y) + 1.0f), kShadow, value.c_str(), t, chaos, seed);
            GlitchText(d, font, size * s, ImVec2(std::floor(x), std::floor(y)), color, value.c_str(), t, chaos, seed);
            return;
        }
        d->AddText(font, size * s, ImVec2(std::floor(x) + 1.0f, std::floor(y) + 1.0f), kShadow, value.c_str());
        d->AddText(font, size * s, ImVec2(std::floor(x), std::floor(y)), color, value.c_str());
    }
    float WidthIn(ImFont* font, float size, const std::string& value) const { return font->CalcTextSizeA(size * s, 1.0e6f, 0.0f, value.c_str()).x; }

    // Cabeceras con las letras separadas, como en una consola de a bordo. ImGui no sabe espaciar,
    // asi que se pinta letra a letra; en UTF-8 una letra empieza en un byte que no es 10xxxxxx.
    void Spaced(float x, float y, float size, ImU32 color, const std::string& value) const {
        const float gap = size * kHeadingSpacing * s;
        const char* p = value.c_str();
        const char* end = p + value.size();
        while (p < end) {
            const char* next = p + 1;
            while (next < end && (static_cast<unsigned char>(*next) & 0xC0) == 0x80) ++next;
            d->AddText(text, size * s, ImVec2(std::floor(x) + 1.0f, std::floor(y) + 1.0f), kShadow, p, next);
            d->AddText(text, size * s, ImVec2(std::floor(x), std::floor(y)), color, p, next);
            x += text->CalcTextSizeA(size * s, 1.0e6f, 0.0f, p, next).x + gap;
            p = next;
        }
    }
    float SpacedWidth(float size, const std::string& value) const {
        int letters = 0;
        for (const char c : value) letters += (static_cast<unsigned char>(c) & 0xC0) == 0x80 ? 0 : 1;
        return Width(size, value) + size * kHeadingSpacing * s * static_cast<float>(std::max(letters - 1, 0));
    }
    void Title(float x, float y, float size, ImU32 color, const std::string& value) const {
        d->AddText(title, size * s, ImVec2(std::floor(x) + 2.0f, std::floor(y) + 2.0f), kShadow, value.c_str());
        d->AddText(title, size * s, ImVec2(std::floor(x), std::floor(y)), color, value.c_str());
    }
    float Width(float size, const std::string& value) const { return text->CalcTextSizeA(size * s, 1.0e6f, 0.0f, value.c_str()).x; }
    float TitleWidth(float size, const std::string& value) const { return title->CalcTextSizeA(size * s, 1.0e6f, 0.0f, value.c_str()).x; }
    void Right(float x, float y, float size, ImU32 color, const std::string& value) const { Label(x - Width(size, value), y, size, color, value); }
    void Center(float x, float y, float size, ImU32 color, const std::string& value) const { Label(x - Width(size, value) * 0.5f, y, size, color, value); }

    bool Hover(float x, float y, float w, float h) const {
        const ImVec2 m = Mouse();
        const bool over = in.cursor && m.x >= x && m.x <= x + w && m.y >= y && m.y <= y + h;
        // Se identifica el rectangulo para saber si el cursor acaba de entrar en otro elemento.
        if (over && hovered == 0) {
            const std::int64_t key = static_cast<std::int64_t>(x) * 1000003 + static_cast<std::int64_t>(y) * 7919 + static_cast<std::int64_t>(w) * 31 + static_cast<std::int64_t>(h);
            hovered = static_cast<std::uint64_t>(key) | 1u;  // nunca 0
        }
        return over;
    }

    bool Folded(HudPanel p) const { return in.settings.Folded(p); }

    // Flecha de plegar: hacia abajo si la ventana esta abierta, hacia la derecha si esta plegada.
    void Chevron(float cx, float cy, float r, bool open, ImU32 color) const {
        if (open) d->AddTriangleFilled(ImVec2(cx - r, cy - r * 0.5f), ImVec2(cx + r, cy - r * 0.5f), ImVec2(cx, cy + r * 0.6f), color);
        else d->AddTriangleFilled(ImVec2(cx - r * 0.5f, cy - r), ImVec2(cx + r * 0.6f, cy), ImVec2(cx - r * 0.5f, cy + r), color);
    }

    // La cabecera de una ventana plegable: pulsarla la pliega o la despliega. Devuelve el ancho que
    // ocupa la flecha, para que el codigo de la derecha se aparte.
    float FoldHeader(float x, float y, float w, float headerH, HudPanel panel) const {
        const bool open = !Folded(panel);
        const bool over = Hover(x, y, w, headerH);
        const float r = 4.0f * s, cx = x + w - 16.0f * s, cy = y + headerH * 0.5f + 1.0f * s;
        if (over) Glow(x + 6.0f * s, y + 3.0f * s, w - 12.0f * s, headerH - 6.0f * s, 4.0f * s, 0.8f);
        Chevron(cx, cy, r, open, over ? kYellow : kAmberDim);
        if (over && in.clicked) actions.push_back({HudActionType::TogglePanel, static_cast<int>(panel)});
        return 30.0f * s;
    }

    // Resplandor suave (blur falso: capas translucidas cada vez mas anchas) alrededor de un
    // rectangulo. Lo usan los botones al pasar el cursor y las cabeceras.
    void Glow(float x, float y, float w, float h, float round, float strength, ImU32 color = kAmber) const {
        constexpr int layers = 6;
        for (int i = layers; i >= 1; --i) {
            const float e = static_cast<float>(i) * 2.2f * s;
            const float a = strength * 0.22f * static_cast<float>(layers + 1 - i) / static_cast<float>(layers);
            d->AddRectFilled(ImVec2(x - e, y - e), ImVec2(x + w + e, y + h + e), WithAlpha(color, a), round + e);
        }
    }

    // Trazo con halo: dos pasadas anchas y casi transparentes bajo la linea fina.
    void GlowLine(ImVec2 a, ImVec2 b, ImU32 color, float thick = 1.0f, float strength = 1.0f) const {
        d->AddLine(a, b, WithAlpha(color, 0.12f * strength), thick * s * 6.0f);
        d->AddLine(a, b, WithAlpha(color, 0.22f * strength), thick * s * 3.2f);
        d->AddLine(a, b, color, thick * s);
    }

    // Fondo de ventana: opaco en el borde que da al exterior de la pantalla y desvanecido hacia el
    // centro, que es donde esta la vista. Devuelve de que lado esta el borde: 0 izq, 1 der, 2 arriba, 3 abajo.
    int Backdrop(float x, float y, float w, float h) const {
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        const float dx = (size.x * 0.5f - (x + w * 0.5f)) / size.x, dy = (size.y * 0.5f - (y + h * 0.5f)) / size.y;
        const ImU32 solid = WithAlpha(kPanel, 1.35f), clear = WithAlpha(kPanel, 0.20f);
        if (std::fabs(dx) * 1.2f >= std::fabs(dy)) {
            const bool edgeLeft = dx >= 0.0f;
            d->AddRectFilledMultiColor(ImVec2(x, y), ImVec2(x + w, y + h), edgeLeft ? solid : clear, edgeLeft ? clear : solid, edgeLeft ? clear : solid, edgeLeft ? solid : clear);
            return edgeLeft ? 0 : 1;
        }
        const bool edgeTop = dy >= 0.0f;
        d->AddRectFilledMultiColor(ImVec2(x, y), ImVec2(x + w, y + h), edgeTop ? solid : clear, edgeTop ? solid : clear, edgeTop ? clear : solid, edgeTop ? clear : solid);
        return edgeTop ? 2 : 3;
    }

    // El unico marco de la ventana: una linea fina en el borde exterior, con su halo de luz.
    void EdgeLine(float x, float y, float w, float h, int side) const {
        ImVec2 a, b;
        if (side == 0) { a = {x, y}; b = {x, y + h}; }
        else if (side == 1) { a = {x + w, y}; b = {x + w, y + h}; }
        else if (side == 2) { a = {x, y}; b = {x + w, y}; }
        else { a = {x, y + h}; b = {x + w, y + h}; }
        GlowLine(a, b, WithAlpha(kAmber, 0.85f));
    }

    // Ventana minimalista: fondo que se desvanece hacia el centro, una linea de borde con luz y la
    // cabecera en letra espaciada. Con fold, la cabecera pliega la ventana.
    void Panel(float x, float y, float w, float h, const char* heading, const char* code, int fold = -1) const {
        EdgeLine(x, y, w, h, Backdrop(x, y, w, h));
        if (!heading) return;
        const float hy = y + 7.0f * s;
        const float chevron = fold >= 0 ? FoldHeader(x, y, w, 26.0f * s, static_cast<HudPanel>(fold)) : 0.0f;
        Spaced(x + 16.0f * s, hy, 14.0f, kYellow, heading);
        const float codeLeft = x + w - 12.0f * s - chevron - Width(10.5f, code);
        if (codeLeft > x + 28.0f * s + SpacedWidth(14.0f, heading)) Right(x + w - 12.0f * s - chevron, hy + 3.0f * s, 10.5f, kMuted, code);  // si no cabe, solo el titulo
    }

    // Ventana del modo minimalista: esquinas redondas, un solo borde y nada que se mueva. La
    // cabecera, en letra grande, la pliega. Devuelve el alto de la cabecera.
    float Soft(float x, float y, float w, float h, const std::string& heading, const std::string& note, HudPanel panel) const {
        EdgeLine(x, y, w, h, Backdrop(x, y, w, h));
        const float headerH = 40.0f * s;
        const bool open = !Folded(panel);
        const bool over = Hover(x, y, w, headerH);
        if (over) Glow(x + 8.0f * s, y + 4.0f * s, w - 16.0f * s, headerH - 8.0f * s, 6.0f * s, 0.8f);
        Label(x + 20.0f * s, y + 9.0f * s, 18.0f, over ? kYellow : kText, heading);
        const float cx = x + w - 22.0f * s, cy = y + headerH * 0.5f;
        Chevron(cx, cy, 5.0f * s, open, over ? kYellow : kAmberDim);
        if (!note.empty()) Right(cx - 18.0f * s, y + 12.0f * s, 14.0f, kMuted, note);
        if (over && in.clicked) actions.push_back({HudActionType::TogglePanel, static_cast<int>(panel)});
        return headerH;
    }

    // Barra gruesa y redonda con su porcentaje: la forma de medir del modo minimalista.
    void Bar(float x, float y, float w, const std::string& name, double value, ImU32 color, const std::string& reading = std::string()) const {
        const double v = std::clamp(value, 0.0, 1.0);
        Label(x, y, 16.0f, kText, name);
        Right(x + w, y, 16.0f, color, reading.empty() ? Format("%.0f %%", v * 100.0) : reading);
        const float by = y + 24.0f * s, bh = 10.0f * s;
        d->AddRectFilled(ImVec2(x, by), ImVec2(x + w, by + bh), Rgba(255, 150, 40, 0.12f), bh * 0.5f);
        if (v > 0.0) d->AddRectFilled(ImVec2(x, by), ImVec2(x + std::max(static_cast<float>(v) * w, bh), by + bh), color, bh * 0.5f);
    }

    // Boton redondo y grande del modo minimalista.
    bool Pill(float x, float y, float w, float h, const std::string& caption, HudAction action, bool enabled = true, bool active = false) const {
        const bool hover = enabled && Hover(x, y, w, h);
        // Sin marco: solo texto; al pasar el cursor, un brillo difuso.
        if (hover) Glow(x, y, w, h, h * 0.5f, 1.0f);
        else if (active) Glow(x, y, w, h, h * 0.5f, 0.55f);
        const float size = 15.0f;
        Center(x + w * 0.5f, y + (h - size * s * 1.15f) * 0.5f, size, !enabled ? kMuted : hover || active ? kYellow : kText, caption);
        if (hover && in.clicked) {
            actions.push_back(action);
            return true;
        }
        return false;
    }

    // Barra de segmentos inclinados.
    void Segments(float x, float y, float w, float h, double value, ImU32 color, int count = 26) const {
        // Minimalista: una linea fina con su relleno, en vez de segmentos.
        (void)count;
        const float bh = std::max(h * 0.4f, 2.0f * s), by = y + (h - bh) * 0.5f;
        d->AddRectFilled(ImVec2(x, by), ImVec2(x + w, by + bh), kAmberFaint, bh * 0.5f);
        const float fill = static_cast<float>(std::clamp(value, 0.0, 1.0)) * w;
        if (fill > 0.0f) {
            d->AddRectFilled(ImVec2(x, by - 1.0f * s), ImVec2(x + fill, by + bh + 1.0f * s), WithAlpha(color, 0.18f), bh);
            d->AddRectFilled(ImVec2(x, by), ImVec2(x + std::max(fill, bh), by + bh), color, bh * 0.5f);
        }
    }

    void Meter(float x, float y, float w, const char* name, double value, ImU32 color, const std::string& reading) const {
        Label(x, y, 12.5f, kMuted, name);
        Right(x + w, y, 12.5f, kText, reading);
        Segments(x, y + 16.0f * s, w, 7.0f * s, value, color);
    }

    bool Button(float x, float y, float w, float h, const std::string& caption, const char* key, HudAction action, bool enabled = true, bool active = false) const {
        const bool hover = enabled && Hover(x, y, w, h);
        // Sin marco: solo texto; al pasar el cursor, un brillo difuso.
        if (hover) Glow(x, y, w, h, 4.0f * s, 1.0f);
        else if (active) Glow(x, y, w, h, 4.0f * s, 0.55f);
        const float size = 13.0f;
        const ImU32 color = !enabled ? kMuted : hover || active ? kYellow : kText;
        const float textY = y + (h - size * s * 1.15f) * 0.5f;
        if (key) {
            Label(x + 9.0f * s, textY, size, color, caption);
            Right(x + w - 8.0f * s, textY + 1.0f * s, 11.0f, kMuted, key);
        } else {
            Center(x + w * 0.5f, textY, size, color, caption);
        }
        if (hover && in.clicked) {
            actions.push_back(action);
            return true;
        }
        return false;
    }

    // Arco de radianes a a b, con grosor.
    void Arc(float cx, float cy, float r, float a, float b, ImU32 color, float thick) const {
        d->PathClear();
        d->PathArcTo(ImVec2(cx, cy), r, a, b, 48);
        d->PathStroke(color, 0, thick);
    }

    void Key(float x, float y, const char* key, const std::string& caption, float* width) const {
        const float keyW = std::max(Width(12.5f, key) + 12.0f * s, 22.0f * s);
        const float h = 20.0f * s;
        Glow(x, y, keyW, h, 4.0f * s, 0.35f);  // la tecla, sin marco: solo una luz tenue
        Center(x + keyW * 0.5f, y + 2.5f * s, 12.5f, kYellow, key);
        Label(x + keyW + 6.0f * s, y + 2.5f * s, 12.5f, kText, caption);
        *width = keyW + 6.0f * s + Width(12.5f, caption) + 16.0f * s;
    }
};

// Lo alienigena se escribe con su propia letra, rota como una senal que llega mal.
bool Alien(const Contact& c) { return c.identified && c.target.kind == Kind::Anomaly; }
ImFont* NameFont(const Ui& u, const Contact& c) { return Alien(c) ? u.alien : u.text; }

ImU32 ContactColor(const Contact& c) {
    if (!c.identified) return kUnknown;
    if (c.target.kind == Kind::Station) return kOwn;
    if (c.stance == Stance::Hostile) return kHostile;
    if (c.stance == Stance::Neutral) return kNeutral;
    if (c.target.kind == Kind::Anomaly) return kVoid;
    return kSignal;
}

// Reloj de velocidad a escala logaritmica: 1 km/s, c y mas alla.
void SpeedGauge(const Ui& u, const GameSession& g, float cx, float cy, float r) {
    const ShipState& ship = g.Ship();
    const float s = u.s, start = kTau * 0.375f, sweep = kTau * 0.75f;
    const auto fraction = [](double v) { return static_cast<float>(std::clamp(std::log10(std::max(v, 1.0)) / 9.0, 0.0, 1.0)); };

    u.d->AddCircleFilled(ImVec2(cx, cy), r + 8.0f * s, kPanelDeep, 64);
    u.Arc(cx, cy, r, start, start + sweep, kAmberFaint, 7.0f * s);
    u.Arc(cx, cy, r, start, start + sweep * fraction(ship.speed), ship.speed >= kLightSpeed ? kVoid : kAmber, 7.0f * s);
    for (int i = 0; i <= 18; ++i) {
        const float a = start + sweep * static_cast<float>(i) / 18.0f;
        const float inner = r - (i % 2 == 0 ? 13.0f : 9.0f) * s;
        u.d->AddLine(ImVec2(cx + std::cos(a) * inner, cy + std::sin(a) * inner), ImVec2(cx + std::cos(a) * (r - 5.0f * s), cy + std::sin(a) * (r - 5.0f * s)), kAmberDim);
    }
    // Marca de la velocidad de la luz: el crucero se queda justo antes.
    const float c = start + sweep * fraction(kLightSpeed);
    u.d->AddLine(ImVec2(cx + std::cos(c) * (r - 12.0f * s), cy + std::sin(c) * (r - 12.0f * s)), ImVec2(cx + std::cos(c) * (r + 8.0f * s), cy + std::sin(c) * (r + 8.0f * s)), kYellow, 2.0f * s);
    u.Label(cx + std::cos(c) * (r + 10.0f * s) - 2.0f * s, cy + std::sin(c) * (r + 10.0f * s) - 9.0f * s, 11.0f, kYellow, "LUZ");

    // Mando por dentro.
    u.Arc(cx, cy, r - 18.0f * s, start, start + sweep, kAmberFaint, 3.0f * s);
    u.Arc(cx, cy, r - 18.0f * s, start, start + sweep * static_cast<float>(ship.throttle), kYellow, 3.0f * s);

    // Giro lento de decoracion: sensacion de instrumento vivo.
    const float spin = static_cast<float>(u.t * 0.4);
    u.Arc(cx, cy, r - 26.0f * s, spin, spin + 1.0f, kAmberDim, 1.0f);
    u.Arc(cx, cy, r - 26.0f * s, spin + 3.14f, spin + 4.14f, kAmberDim, 1.0f);

    u.Center(cx, cy - 26.0f * s, 12.5f, kMuted, Name(ship.mode));
    u.Center(cx, cy - 9.0f * s, 16.0f, kYellow, Speed(ship.speed));
    u.Center(cx, cy + 12.0f * s, 11.5f, kMuted, Format("MANDO %.0f %%", ship.throttle * 100.0));
    const double gamma = g.ExteriorFactor();
    if (gamma > 1.01) u.Center(cx, cy + 27.0f * s, 11.5f, kOrange, Format("EXTERIOR x%.1f", gamma));
    else if (ship.warpCharge > 0.0 && ship.warpCharge < 1.0) u.Center(cx, cy + 27.0f * s, 11.5f, kOrange, Format("BURBUJA %.0f %%", ship.warpCharge * 100.0));
}

// Alto de una ventana plegada: solo la cabecera.
constexpr float kFoldedHeight = 30.0f;

float ShipPanel(const Ui& u, const GameSession& g, float x, float y) {
    const ShipState& ship = g.Ship();
    const Balance& rules = g.Rules();
    const float s = u.s, w = kLeftWidth * s, h = kShipPanelHeight * s;
    const char* code = g.Creative() ? "CREATIVO  EPS-07" : "EPS-07";
    if (u.Folded(HudPanel::Ship)) {
        u.Panel(x, y, w, kFoldedHeight * s, "NAVE", (std::string(Name(ship.mode)) + "  " + Speed(ship.speed)).c_str(), static_cast<int>(HudPanel::Ship));
        for (const Highlight inside : {Highlight::ShipPanel, Highlight::ScanButton, Highlight::HybridButton}) u.Mark(inside, x, y, w, kFoldedHeight * s, true);
        return kFoldedHeight * s;
    }
    u.Panel(x, y, w, h, "NAVE", code, static_cast<int>(HudPanel::Ship));
    u.Mark(Highlight::ShipPanel, x, y, w, h);
    SpeedGauge(u, g, x + 92.0f * s, y + 104.0f * s, 68.0f * s);

    const float mx = x + 182.0f * s, mw = w - 198.0f * s;
    u.Meter(mx, y + 44.0f * s, mw, "ENERGÍA", ship.energy / g.ShipSpec().energy, ship.energy < g.ShipSpec().energy * 0.2 ? kHostile : kYellow, EnergyText(ship.energy));
    // Hibrida no existe hasta sacar el emisor de la estructura; Hiper, hasta tener el segundo.
    const bool curves = HybridUnlocked(ship), hyper = HyperUnlocked(ship, rules.drive);
    const DriveMode curve = hyper ? DriveMode::Hyper : DriveMode::Warp;
    u.Meter(mx, y + 86.0f * s, mw, "ANTIMATERIA", ship.antimatter / g.ShipSpec().antimatterTank, !curves || CanCurve(ship, curve, rules.drive) ? kVoid : kHostile, MassText(ship.antimatter));
    u.Meter(mx, y + 128.0f * s, mw, "CASCO", ship.hull / g.ShipSpec().hull, ship.hull < g.ShipSpec().hull * 0.3 ? kHostile : kAmber, Format("%.0f", ship.hull));

    // Cada boton, a la medida de su nombre: la letra es ancha.
    const float by = y + 184.0f * s, gap = 4.0f * s, bh = 30.0f * s;
    const float wide = 80.0f * s, widest = 104.0f * s, narrow = w - 32.0f * s - gap * 3.0f - wide * 2.0f - widest;
    float bx = x + 16.0f * s;
    if (hyper) {
        u.Button(bx, by, wide, bh, "IMPULSO", nullptr, {HudActionType::Drive, 0}, true, ship.mode == DriveMode::Impulse);
        u.Button(bx += wide + gap, by, wide, bh, "CRUCERO", nullptr, {HudActionType::Drive, 1}, true, ship.mode == DriveMode::Cruise);
        u.Mark(Highlight::HybridButton, bx + wide + gap, by, widest, bh);
        u.Button(bx += wide + gap, by, widest, bh, "HÍBRIDA", nullptr, {HudActionType::Drive, 2}, CanCurve(ship, DriveMode::Warp, rules.drive), ship.mode == DriveMode::Warp);
        u.Button(bx += widest + gap, by, narrow, bh, "HIPER", nullptr, {HudActionType::Drive, 3}, true, ship.mode == DriveMode::Hyper);
    } else if (curves) {
        const float third = (w - 32.0f * s - gap * 2.0f) / 3.0f;
        u.Button(bx, by, third, bh, "IMPULSO", nullptr, {HudActionType::Drive, 0}, true, ship.mode == DriveMode::Impulse);
        u.Button(bx += third + gap, by, third, bh, "CRUCERO", nullptr, {HudActionType::Drive, 1}, true, ship.mode == DriveMode::Cruise);
        u.Mark(Highlight::HybridButton, bx + third + gap, by, third, bh);
        u.Button(bx += third + gap, by, third, bh, "HÍBRIDA", nullptr, {HudActionType::Drive, 2}, CanCurve(ship, DriveMode::Warp, rules.drive), ship.mode == DriveMode::Warp);
    } else {
        const float half = (w - 32.0f * s - gap) * 0.5f;
        u.Button(bx, by, half, bh, "IMPULSO", nullptr, {HudActionType::Drive, 0}, true, ship.mode == DriveMode::Impulse);
        u.Button(bx + half + gap, by, half, bh, "CRUCERO", nullptr, {HudActionType::Drive, 1}, true, ship.mode == DriveMode::Cruise);
    }

    // Lo caro es formar la burbuja; una vez estable, se ve lo poco que cuesta sostenerla.
    const float line = by + 38.0f * s;
    const bool stable = Curves(ship.mode) && ship.warpCharge >= 1.0 && ship.warpSpeed > rules.drive.impulseSpeed;
    if (curves) {
        const std::string bubble = stable ? "Mantener " + PowerText(MaintenancePower(ship, rules.drive) * 3600.0) + Format("  1:%.0f mil", MaintenanceRatio(ship, rules.drive) / 1000.0)
                                          : "Formar burbuja " + EnergyText(FormationEnergy(ship, curve, rules.drive));
        u.Label(x + 16.0f * s, line, 13.0f, stable ? kVoid : kMuted, bubble);
        u.Right(x + w - 16.0f * s, line, 13.0f, kVoid, hyper ? Format("Hiper %.0f c", HyperFactor(ship, rules.drive)) : Format("Híbrida %.0f c", rules.drive.warpFactor));
    }
    u.Label(x + 16.0f * s, line + 17.0f * s, 12.5f, kMuted, Format("Blindaje %d   Maniobra %d   Escáner %d", ship.heatShieldTier, ship.handlingTier, ship.scannerTier));
    u.Right(x + w - 16.0f * s, line + 17.0f * s, 12.5f, kMuted, ModeInfo(g.Mode()).name);
    u.Label(x + 16.0f * s, line + 34.0f * s, 12.5f, kMuted, Format("Vista %s", Distance(g.Visibility()).c_str()));
    u.Right(x + w - 16.0f * s, line + 34.0f * s, 12.5f, kMuted, Format("Día %.2f   nave %.2f", g.SimTime() / 86400.0, ship.shipHours / 24.0));
    u.Mark(Highlight::ScanButton, x + 16.0f * s, line + 55.0f * s, w - 32.0f * s, 26.0f * s);
    u.Button(x + 16.0f * s, line + 55.0f * s, w - 32.0f * s, 26.0f * s, g.Scanning() ? "BARRIENDO..." : std::string("ESCÁNER  -") + EnergyText(rules.scanner.energy), nullptr, {HudActionType::Scan}, g.CanScan() && !g.Scanning());

    // Defensa: el campo encendido (K cambia), las placas de proa y el calor con sus refrigerantes.
    const DefenseState& d = ship.defense;
    const float dy = line + 90.0f * s, half = (w - 32.0f * s - 12.0f * s) * 0.5f;
    const std::size_t f = static_cast<std::size_t>(d.field);
    const double fieldCap = ShieldCapacity(rules.defense, d.field, d.shieldTier[f]);
    const bool active = g.FieldActive();
    const std::string fieldName = !d.fieldOn ? "ESCUDO" : d.field == ShieldKind::Dust ? "ARENA" : d.field == ShieldKind::Plasma ? "PLASMA" : d.field == ShieldKind::EM ? "EM" : "AMOR";
    const std::string fieldReading = !d.fieldOn ? std::string("APAGADO") : !active ? std::string(g.Overheated() ? "CALIENTE" : d.field == ShieldKind::Dust ? "SIN POLVO" : "SIN ENERGÍA") : d.field == ShieldKind::Love ? std::string("TODO") : Format("%.0f", d.charge[f]);
    u.Meter(x + 16.0f * s, dy, half, fieldName.c_str(), d.fieldOn && fieldCap > 0.0 ? d.charge[f] / fieldCap : 0.0, active ? kVoid : kHostile, fieldReading);
    const std::size_t a = static_cast<std::size_t>(ShieldKind::Ablative);
    const double plateCap = ShieldCapacity(rules.defense, ShieldKind::Ablative, d.shieldTier[a]);
    u.Meter(x + 28.0f * s + half, dy, half, "CONOS DE PROA", plateCap > 0.0 ? d.charge[a] / plateCap : 0.0, g.Ramming() && d.charge[a] <= 0.0 ? kHostile : kAmber, plateCap > 0.0 ? Format("%.0f", d.charge[a]) : std::string("—"));
    const double heat = d.heat / rules.thermal.limit;
    const ImU32 heatColor = heat > 1.0 ? kHostile : heat > rules.thermal.coolStart ? kOrange : kNeutral;
    u.Meter(x + 16.0f * s, dy + 40.0f * s, w - 32.0f * s, "CALOR", heat, heatColor,
            Format("%.0f %%   agua %.0f  N2 %.0f  rad %.0f %%", heat * 100.0, d.water, d.nitrogen, g.RadiatorEfficiency() * 100.0));
    return h;
}

// Los elementos que se tienen, de mas a menos masa, hasta max.
std::vector<int> OwnedElements(const ElementStock& stock, std::size_t max) {
    std::vector<int> owned;
    for (int z = 1; z <= ElementStock::kCount; ++z)
        if (stock.Get(z) > 0.0) owned.push_back(z);
    std::stable_sort(owned.begin(), owned.end(), [&](int a, int b) { return stock.Get(a) > stock.Get(b); });
    if (owned.size() > max) owned.resize(max);
    return owned;
}

// Los prefijos del SI de la masa (mg, g, kg, t, kt, Mt) en una tira; se encienden los de lit (un bit por unidad).
void MassPrefixes(const Ui& u, float x, float y, float w, unsigned lit) {
    const float s = u.s, cell = w / static_cast<float>(kMassUnitCount), h = 20.0f * s;
    for (int i = 0; i < kMassUnitCount; ++i) {
        const bool on = ((lit >> i) & 1u) != 0u;
        const float x0 = x + cell * static_cast<float>(i);
        u.d->AddRectFilled(ImVec2(x0 + 1.0f * s, y), ImVec2(x0 + cell - 1.0f * s, y + h), on ? Rgba(255, 170, 40, 0.38f) : kPanelDeep);
        u.d->AddRect(ImVec2(x0 + 1.0f * s, y), ImVec2(x0 + cell - 1.0f * s, y + h), on ? kYellow : kAmberDim, 0.0f, 0, on ? 1.6f : 1.0f);
        u.Center(x0 + cell * 0.5f, y + h * 0.5f, 12.0f, on ? kYellow : kMuted, kMassUnits[i]);
    }
}

float CargoPanel(const Ui& u, const GameSession& g, float x, float y) {
    const float s = u.s, w = kLeftWidth * s;
    const int shown = std::min(static_cast<int>(g.Stations().All().size()), 5);
    constexpr std::size_t kShownElements = 8;
    const std::vector<int> owned = OwnedElements(g.Ship().elements, kShownElements);
    const float elementsBlock = 22.0f + 17.0f * static_cast<float>((owned.size() + 1) / 2) + 30.0f;  // titulo, filas y diagrama
    const float h = (164.0f + elementsBlock + 18.0f * static_cast<float>(shown)) * s;  // con la linea de los drones
    const std::string code = MassText(g.Ship().cargo.Total()) + " / " + MassText(CargoCapacity(g.Ship(), g.ShipSpec()));
    if (u.Folded(HudPanel::Cargo)) {
        u.Panel(x, y, w, kFoldedHeight * s, "BODEGA", code.c_str(), static_cast<int>(HudPanel::Cargo));
        return kFoldedHeight * s;
    }
    u.Panel(x, y, w, h, "BODEGA", code.c_str(), static_cast<int>(HudPanel::Cargo));
    const float ix = x + 16.0f * s, iw = w - 32.0f * s;
    float line = y + 32.0f * s;
    const float half = iw * 0.5f;
    for (int r = 0; r < static_cast<int>(Resource::Count); ++r) {
        const Resource resource = static_cast<Resource>(r);
        const float rx = ix + half * static_cast<float>(r % 2);
        u.Label(rx, line, 13.0f, kMuted, Name(resource));
        u.Right(rx + half - 10.0f * s, line, 13.0f, kText, MassText(g.Ship().cargo.Get(resource)));
        if (r % 2 == 1) line += 18.0f * s;
    }
    // Los emisores de energia negativa van montados en el motor, no en la bodega.
    {
        const float rx = ix + half;
        u.Label(rx, line, 13.0f, kVoid, "Emisores E<0");
        u.Right(rx + half - 10.0f * s, line, 13.0f, kText, Format("%d", g.Ship().emitters));
        line += 18.0f * s;
    }
    line += 8.0f * s;
    // Elementos: inventario aparte, cada cantidad en su unidad mas cercana, y la tira de prefijos del SI
    // con encendidas las unidades que aparecen.
    {
        int count = 0;
        for (int z = 1; z <= ElementStock::kCount; ++z) count += g.Ship().elements.Get(z) > 0.0 ? 1 : 0;
        u.Label(ix, line, 13.0f, kYellow, Format("ELEMENTOS %d", count));
        u.Right(ix + iw, line + 1.0f * s, 11.5f, count > 0 ? kNeutral : kMuted, count > 0 ? ElementMassText(g.Ship().elements.Total()) : std::string("Sin elementos"));
        line += 22.0f * s;
        unsigned lit = 0;
        for (std::size_t i = 0; i < owned.size(); ++i) {
            const double kilograms = g.Ship().elements.Get(owned[i]);
            lit |= 1u << MassUnitIndex(kilograms);
            const float rx = ix + half * static_cast<float>(i % 2);
            u.Label(rx, line, 13.0f, kMuted, astro::Periodic(owned[i]).symbol);
            u.Right(rx + half - 10.0f * s, line, 13.0f, kText, ElementMassText(kilograms));
            if (i % 2 == 1) line += 17.0f * s;
        }
        if (owned.size() % 2 == 1) line += 17.0f * s;
        MassPrefixes(u, ix, line + 4.0f * s, iw, lit);
        line += 30.0f * s;
    }
    // Drones: cuantos hay y cuantos estan fuera; y la origami, si sigue plegada en las bodegas.
    {
        const int total = static_cast<int>(g.Drones().size()), out = g.DronesOut();
        u.Label(ix, line, 13.0f, kYellow, Format("DRONES %d", total));
        u.Right(ix + iw, line + 1.0f * s, 11.5f, out > 0 ? kNeutral : kMuted, total == 0 ? "Sin bahías" : out > 0 ? Format("%d minando", out) : g.DroneSite() ? "Descargando" : "En sus bahías");
        line += 18.0f * s;
    }
    const bool freePower = g.Stations().NextIsFree(StationKind::Main);
    u.Label(ix, line, 13.0f, kYellow, Format("ESTACIONES %d", static_cast<int>(g.Stations().All().size())));
    u.Right(ix + iw, line + 1.0f * s, 11.5f, g.Ship().stationAboard || freePower ? kNeutral : kMuted,
            g.Ship().stationAboard ? (freePower ? "Origami a bordo, principal gratis" : "Origami a bordo") : freePower ? "Principal gratis" : "Con coste");
    line += 18.0f * s;
    int count = 0;
    for (const Station& st : g.Stations().All()) {
        if (++count > 5) break;
        const bool origami = st.kind == StationKind::Shipyard;
        const double fill = origami ? st.stored.Total() / g.Rules().stations.shipyardGoal
                                    : st.storedAntimatter / g.Stations().AntimatterCapacity(st);
        u.Label(ix, line, 12.0f, kMuted, origami ? "ORIGAMI" : "CENTRAL");
        u.Segments(ix + 66.0f * s, line + 4.0f * s, iw - 120.0f * s, 6.0f * s, std::min(fill, 1.0), origami ? kAmber : kYellow, 18);
        u.Right(ix + iw, line, 12.0f, kText, MassText(origami ? st.stored.Total() : st.storedAntimatter));
        line += 17.0f * s;
    }
    return h;
}

// Radar en 3D: un disco visto en perspectiva con cinco capas de altura, en los ejes de la nave
// (delante es el fondo del disco, arriba es lo que la nave tiene encima). Cada senal va en su capa
// con un tallo hasta el plano de la nave. Distancia en escala logaritmica: cuatro decadas hasta el
// alcance elegido; mas lejos queda en el borde, hueca. Con el cursor se elige una senal pinchandola.
constexpr float kRadarWidth = 420.0f, kRadarHeight = 214.0f;

void Radar3D(const Ui& u, const GameSession& g, const TargetRef* target, float x, float y) {
    const float s = u.s, w = kRadarWidth * s, h = kRadarHeight * s;
    const int index = std::clamp(u.in.radarRange, 0, kRadarRangeCount - 1);
    const double top = kRadarRanges[index], low = top * 1.0e-4;
    if (u.Folded(HudPanel::Radar)) {
        u.Panel(x, y, w, kFoldedHeight * s, "RADAR 3D", Format("%zu SEÑALES", g.Contacts().size()).c_str(), static_cast<int>(HudPanel::Radar));
        u.Mark(Highlight::RadarPanel, x, y, w, kFoldedHeight * s, true);
        return;
    }
    u.Panel(x, y, w, h, "RADAR 3D", ("ALCANCE " + Distance(top)).c_str(), static_cast<int>(HudPanel::Radar));
    u.Mark(Highlight::RadarPanel, x, y, w, h);

    // Alcance: menos y mas.
    const float bw = 24.0f * s, bh = 20.0f * s, by = y + 30.0f * s;
    u.Button(x + w - 14.0f * s - bw * 2.0f - 4.0f * s, by, bw, bh, "-", nullptr, {HudActionType::RadarRange, -1}, index > 0);
    u.Button(x + w - 14.0f * s - bw, by, bw, bh, "+", nullptr, {HudActionType::RadarRange, 1}, index < kRadarRangeCount - 1);

    const float cx = x + w * 0.46f, cy = y + h * 0.60f;
    const float rx = w * 0.36f, ry = rx * 0.30f, gap = h * 0.14f;
    const auto ellipse = [&](float ey, float scale, ImU32 color, float thick) {
        u.d->AddEllipse(ImVec2(cx, ey), ImVec2(rx * scale, ry * scale), color, 0.0f, 64, thick);
    };
    // Las capas, de abajo arriba. La del medio es el plano de la nave, con su reticula.
    static const char* const kLayers[] = {"-2", "-1", "0", "+1", "+2"};
    for (int k = -2; k <= 2; ++k) {
        const float ey = cy - static_cast<float>(k) * gap;
        if (k == 0) {
            u.d->AddEllipseFilled(ImVec2(cx, ey), ImVec2(rx, ry), kPanelDeep, 0.0f, 64);
            for (int i = 1; i <= 3; ++i) ellipse(ey, static_cast<float>(i) / 3.0f, kAmberDim, 1.0f);
            u.d->AddLine(ImVec2(cx - rx, ey), ImVec2(cx + rx, ey), kAmberFaint);
            u.d->AddLine(ImVec2(cx, ey - ry), ImVec2(cx, ey + ry), kAmberFaint);
            // Lo que tiene delante: una cuna abierta hacia el fondo.
            u.d->AddLine(ImVec2(cx, ey), ImVec2(cx - rx * 0.5f, ey - ry * 0.87f), kAmberDim);
            u.d->AddLine(ImVec2(cx, ey), ImVec2(cx + rx * 0.5f, ey - ry * 0.87f), kAmberDim);
        } else {
            ellipse(ey, 1.0f, Rgba(255, 150, 40, 0.16f + 0.04f * static_cast<float>(2 - std::abs(k))), 1.0f);
        }
        u.Label(cx + rx + 10.0f * s, ey - 7.0f * s, 11.0f, k == 0 ? kYellow : kMuted, kLayers[k + 2]);
    }
    u.d->AddLine(ImVec2(cx - rx, cy - gap * 2.0f), ImVec2(cx - rx, cy + gap * 2.0f), kAmberFaint);
    u.d->AddLine(ImVec2(cx + rx, cy - gap * 2.0f), ImVec2(cx + rx, cy + gap * 2.0f), kAmberFaint);
    u.Label(cx + rx + 36.0f * s, cy - gap * 2.0f - 6.0f * s, 10.0f, kMuted, "ENCIMA");
    u.Label(cx + rx + 36.0f * s, cy + gap * 2.0f - 6.0f * s, 10.0f, kMuted, "DEBAJO");

    // Barrido por el plano.
    const float sweep = static_cast<float>(std::fmod(u.t * (g.Scanning() ? 4.0 : 1.0), static_cast<double>(kTau)));
    for (int i = 0; i < 16; ++i) {
        const float a = sweep - static_cast<float>(i) * 0.05f;
        u.d->AddLine(ImVec2(cx, cy), ImVec2(cx + std::cos(a) * rx, cy + std::sin(a) * ry), Rgba(255, 170, 40, 0.16f * (1.0f - static_cast<float>(i) / 16.0f)));
    }

    const ShipState& ship = g.Ship();
    const Mat4d toShip = ship.orientation.Conjugate().ToMatrix();
    int hovered = -1;
    float hoverX = 0, hoverY = 0, best = 9.0f * s;
    struct Blip { float x, y, foot; int layer; bool beyond; ImU32 color; bool selected; bool coarse; };
    std::vector<Blip> blips;
    int masses = 0;
    for (std::size_t i = 0; i < g.Contacts().size(); ++i) {
        const Contact& k = g.Contacts()[i];
        // En la nave arriba es -Y: el puente esta encima.
        const Vec3d rel = toShip.TransformDirection(k.position - ship.position);
        const double flat = std::sqrt(rel.x * rel.x + rel.z * rel.z), distance = std::max(Length(rel), 1e-3);
        const double elevation = std::atan2(-rel.y, flat) * 180.0 / 3.14159265358979;
        const int layer = std::clamp(static_cast<int>(std::lround(elevation / 36.0)), -2, 2);
        const bool beyond = distance > top;
        const float reach = static_cast<float>(std::clamp(std::log10(distance / low) / 4.0, 0.04, 1.0));
        const double nx = flat > 1e-9 ? rel.x / flat : 0.0, nz = flat > 1e-9 ? rel.z / flat : 0.0;
        const float px = cx + static_cast<float>(nx) * reach * rx, foot = cy - static_cast<float>(nz) * reach * ry;
        const float py = foot - static_cast<float>(layer) * gap;
        const bool selected = target && k.target == *target;
        blips.push_back({px, py, foot, layer, beyond, selected ? kYellow : ContactColor(k), selected, k.coarse});
        masses += k.coarse ? 1 : 0;
        const float dx = u.in.mouseX - px, dy = u.in.mouseY - py, near = std::sqrt(dx * dx + dy * dy);
        if (u.in.cursor && near < best) {
            best = near;
            hovered = static_cast<int>(i);
            hoverX = px;
            hoverY = py;
        }
    }
    for (const Blip& b : blips) {
        if (b.layer != 0) u.d->AddLine(ImVec2(b.x, b.foot), ImVec2(b.x, b.y), (b.color & 0x00FFFFFFu) | 0x90000000u, 1.0f * s);
        u.d->AddCircleFilled(ImVec2(b.x, b.foot), 1.4f * s, (b.color & 0x00FFFFFFu) | 0x70000000u);
        const float r = (b.selected ? 4.2f : 3.0f) * s;
        // Un eco de masa no tiene forma: un anillo ancho y tenue con un punto, sea cual sea su capa.
        if (b.coarse) {
            const ImU32 faint = (b.color & 0x00FFFFFFu) | (b.beyond ? 0x60000000u : 0xB0000000u);
            u.d->AddCircle(ImVec2(b.x, b.y), r + 2.6f * s, faint, 20, 1.3f * s);
            u.d->AddCircleFilled(ImVec2(b.x, b.y), 1.3f * s, faint);
        } else if (b.layer > 0) {
        // Encima, un triangulo hacia arriba; debajo, hacia abajo; en el plano, un rombo.
            if (b.beyond) u.d->AddTriangle(ImVec2(b.x, b.y - r), ImVec2(b.x - r, b.y + r * 0.7f), ImVec2(b.x + r, b.y + r * 0.7f), b.color, 1.2f * s);
            else u.d->AddTriangleFilled(ImVec2(b.x, b.y - r), ImVec2(b.x - r, b.y + r * 0.7f), ImVec2(b.x + r, b.y + r * 0.7f), b.color);
        } else if (b.layer < 0) {
            if (b.beyond) u.d->AddTriangle(ImVec2(b.x, b.y + r), ImVec2(b.x - r, b.y - r * 0.7f), ImVec2(b.x + r, b.y - r * 0.7f), b.color, 1.2f * s);
            else u.d->AddTriangleFilled(ImVec2(b.x, b.y + r), ImVec2(b.x - r, b.y - r * 0.7f), ImVec2(b.x + r, b.y - r * 0.7f), b.color);
        } else {
            const ImVec2 q[4] = {{b.x, b.y - r}, {b.x + r, b.y}, {b.x, b.y + r}, {b.x - r, b.y}};
            if (b.beyond) u.d->AddPolyline(q, 4, b.color, ImDrawFlags_Closed, 1.2f * s);
            else u.d->AddConvexPolyFilled(q, 4, b.color);
        }
        if (b.selected) u.d->AddCircle(ImVec2(b.x, b.y), 8.0f * s, kYellow, 24, 1.2f * s);
    }
    // La pista del escaner: un anillo violeta de trazos donde cae el punto estimado, con su tallo.
    if (const std::optional<Vec3d> echo = g.EchoPosition()) {
        const Vec3d rel = toShip.TransformDirection(*echo - ship.position);
        const double flat = std::sqrt(rel.x * rel.x + rel.z * rel.z), distance = std::max(Length(rel), 1e-3);
        const int layer = std::clamp(static_cast<int>(std::lround(std::atan2(-rel.y, flat) * 180.0 / 3.14159265358979 / 36.0)), -2, 2);
        const float reach = static_cast<float>(std::clamp(std::log10(distance / low) / 4.0, 0.04, 1.0));
        const double nx = flat > 1e-9 ? rel.x / flat : 0.0, nz = flat > 1e-9 ? rel.z / flat : 0.0;
        const float px = cx + static_cast<float>(nx) * reach * rx, foot = cy - static_cast<float>(nz) * reach * ry;
        const float py = foot - static_cast<float>(layer) * gap;
        if (layer != 0) u.d->AddLine(ImVec2(px, foot), ImVec2(px, py), Rgba(204, 132, 255, 0.6f), 1.0f * s);
        const float r = 7.0f * s;
        for (int i = 0; i < 8; ++i) {
            const float a = static_cast<float>(u.t * 0.8) + kTau * static_cast<float>(i) / 8.0f;
            u.Arc(px, py, r, a, a + kTau / 8.0f * 0.55f, kVoid, 1.6f * s);
        }
        u.d->AddCircleFilled(ImVec2(px, py), 2.0f * s, kVoid);
        u.Label(px + r + 4.0f * s, py - 7.0f * s, 10.5f, kVoid, "ECO");
        u.Mark(Highlight::EchoMarker, px - r - 3.0f * s, py - r - 3.0f * s, (r + 3.0f * s) * 2.0f, (r + 3.0f * s) * 2.0f);
    }

    // La nave, en el centro, apuntando al fondo.
    u.d->AddTriangleFilled(ImVec2(cx, cy - 7.0f * s), ImVec2(cx - 5.0f * s, cy + 4.0f * s), ImVec2(cx + 5.0f * s, cy + 4.0f * s), kYellow);

    if (hovered >= 0) {
        const Contact& k = g.Contacts()[static_cast<std::size_t>(hovered)];
        u.d->AddCircle(ImVec2(hoverX, hoverY), 9.0f * s, kText, 24, 1.0f * s);
        const std::string text = k.name + "  " + Distance(k.distance);
        const float tw = u.WidthIn(NameFont(u, k), 12.0f, text) + 12.0f * s;
        const float tx = std::min(hoverX + 12.0f * s, x + w - tw - 6.0f * s), ty = hoverY - 24.0f * s;
        u.d->AddRectFilled(ImVec2(tx, ty), ImVec2(tx + tw, ty + 18.0f * s), kPanelDeep);
        u.d->AddRect(ImVec2(tx, ty), ImVec2(tx + tw, ty + 18.0f * s), kAmberDim);
        u.LabelIn(NameFont(u, k), tx + 6.0f * s, ty + 2.0f * s, 12.0f, ContactColor(k), text);
        if (u.in.clicked) u.actions.push_back({HudActionType::SelectContact, hovered});
    }
    u.Label(x + 16.0f * s, y + h - 22.0f * s, 10.5f, kMuted, u.in.cursor ? "Pincha una señal para fijarla" : "C: cursor para elegir señales");
    // Leyenda de los ecos de masa, con el alcance a que se notan los cuerpos grandes.
    if (masses > 0) {
        const std::string text = Format("%d %s  %s", masses, masses == 1 ? "MASA" : "MASAS", Distance(g.PassiveBodyRange()).c_str());
        const float tw = u.Width(10.5f, text);
        const float lx = x + w - 16.0f * s - tw, ly = y + h - 22.0f * s;
        u.d->AddCircle(ImVec2(lx - 9.0f * s, ly + 7.0f * s), 5.0f * s, (kUnknown & 0x00FFFFFFu) | 0xB0000000u, 16, 1.3f * s);
        u.Label(lx, ly, 10.5f, kMuted, text);
    }
}

float ContactList(const Ui& u, const GameSession& g, const TargetRef* target, float x, float y) {
    const float s = u.s, w = kRightWidth * s;
    const std::size_t rows = std::min<std::size_t>(g.Contacts().size(), 9);
    const float h = 40.0f * s + 18.0f * s * static_cast<float>(rows);
    if (u.Folded(HudPanel::Sensors)) {
        u.Panel(x, y, w, kFoldedHeight * s, "SENSORES", Format("%zu SEÑALES", g.Contacts().size()).c_str(), static_cast<int>(HudPanel::Sensors));
        u.Mark(Highlight::SensorsPanel, x, y, w, kFoldedHeight * s, true);
        if (target) u.Mark(Highlight::PinnedContact, x, y, w, kFoldedHeight * s, true);
        return kFoldedHeight * s;
    }
    u.Panel(x, y, w, h, "SENSORES", Format("%zu SEÑALES", g.Contacts().size()).c_str(), static_cast<int>(HudPanel::Sensors));
    u.Mark(Highlight::SensorsPanel, x, y, w, h);

    const float ix = x + 14.0f * s, iw = w - 28.0f * s;
    float line = y + 36.0f * s;
    for (std::size_t i = 0; i < rows; ++i) {
        const Contact& k = g.Contacts()[i];
        const bool selected = target && k.target == *target;
        const float rowH = 18.0f * s;
        const bool hover = u.Hover(x + 4.0f * s, line - 1.0f * s, w - 8.0f * s, rowH);
        if (selected || hover) u.d->AddRectFilled(ImVec2(x + 4.0f * s, line - 1.0f * s), ImVec2(x + w - 4.0f * s, line + rowH - 2.0f * s), Rgba(255, 170, 40, selected ? 0.22f : 0.12f));
        if (selected) u.Mark(Highlight::PinnedContact, x + 4.0f * s, line - 1.0f * s, w - 8.0f * s, rowH - 1.0f * s);
        if (hover && u.in.clicked) u.actions.push_back({HudActionType::SelectContact, static_cast<int>(i)});
        if (k.coarse) u.d->AddCircle(ImVec2(ix + 4.0f * s, line + 7.0f * s), 3.6f * s, ContactColor(k), 12, 1.2f * s);  // eco de masa, como en el radar
        else u.d->AddQuadFilled(ImVec2(ix + 4.0f * s, line + 3.0f * s), ImVec2(ix + 8.0f * s, line + 7.0f * s), ImVec2(ix + 4.0f * s, line + 11.0f * s), ImVec2(ix, line + 7.0f * s), ContactColor(k));
        u.LabelIn(NameFont(u, k), ix + 14.0f * s, line, 13.0f, selected ? kYellow : ContactColor(k), k.name);
        u.Right(ix + iw, line + 1.0f * s, 12.0f, kMuted, Distance(k.distance));
        line += rowH;
    }
    return h;
}

// Lo que se puede destruir: una nave o un bastion. Las estructuras no tienen casco.
const Anomaly* Attackable(const GameSession& g, const TargetRef* target) {
    if (!target || target->kind != Kind::Anomaly) return nullptr;
    for (const Anomaly& a : g.Anomalies())
        if (a.id == target->index && a.maxHull > 0.0) return &a;
    return nullptr;
}

// Lo que le falta a un arma para disparar a ese blanco. Vacio = esta lista.
std::string WeaponState(const GameSession& g, WeaponKind kind, double distance, double aimError) {
    const WeaponRules spec = Scaled(g.Rules().combat, kind, g.WeaponTier(kind));
    const ShipState& ship = g.Ship();
    if (!g.WeaponReady(kind)) return Format("%.0f s", std::ceil(g.WeaponCooldown(kind)));
    if (distance > spec.range) return "LEJOS";
    if (ship.energy < spec.energy) return "SIN ENERGÍA";
    if (ship.antimatter < spec.antimatter) return "SIN ANTIMATERIA";
    if (ship.cargo.Get(Resource::Metal) < spec.metal) return "SIN METAL";
    if (kind == WeaponKind::Spinal && aimError * distance > spec.proximity) return Format("GIRA %.1f°", aimError * 180.0 / 3.14159265358979);
    return "";
}

void TargetPanel(const Ui& u, const GameSession& g, const TargetRef& target, float x, float y) {
    const std::optional<TargetInfo> info = g.Resolve(target);
    if (!info) return;
    const float s = u.s, w = kRightWidth * s;
    const Anomaly* enemy = Attackable(g, &target);
    std::vector<std::string> lines;
    const Station* station = target.kind == Kind::Station ? g.Stations().Find(target.index) : nullptr;
    if (station && station->kind == StationKind::Shipyard) {
        lines.push_back("Material: " + MassText(station->stored.Get(Resource::Metal)) + " de metal, " + MassText(station->stored.Get(Resource::Silicate)) + " de silicato");
        lines.push_back("Ocho brazos con impresoras 3D y láseres; ocho esclusas");
        lines.push_back("No es modular hasta construir la primera nave minera");
    } else if (station) {
        lines.push_back("Capta " + PowerText(g.Stations().EnergyPerHour(*station)) + "   antimateria " + MassRateText(g.Stations().AntimatterPerHour(*station)));
        lines.push_back("Guarda " + MassText(g.Stations().AntimatterCapacity(*station)) + "   materia " + MassRateText(g.Stations().MatterPerHour(*station)));
        std::string modules = "Módulos:";
        for (const Module& m : station->modules) modules += Format(" %s %d", Name(m.kind), m.level);
        if (station->modules.empty()) modules += " ninguno";
        lines.push_back(modules);
    }
    const bool astroTarget = target.kind == Kind::Star || target.kind == Kind::Planet || target.kind == Kind::Belt;
    const float h = (118.0f + 16.0f * static_cast<float>(lines.size()) + (astroTarget ? 36.0f : 0.0f) + (enemy ? 168.0f : 0.0f)) * s;
    const bool known = g.Scanned(target);
    if (u.Folded(HudPanel::Target)) {
        const std::string name = known || target.kind == Kind::Star ? info->name : std::string("Señal");
        u.Panel(x, y, w, kFoldedHeight * s, "OBJETIVO", (name + "  " + Distance(Length(info->position - g.Ship().position))).c_str(), static_cast<int>(HudPanel::Target));
        u.Mark(Highlight::TargetPanel, x, y, w, kFoldedHeight * s, true);
        return;
    }
    u.Panel(x, y, w, h, "OBJETIVO", Distance(Length(info->position - g.Ship().position)).c_str(), static_cast<int>(HudPanel::Target));
    u.Mark(Highlight::TargetPanel, x, y, w, h);
    const float ix = x + 16.0f * s;
    u.LabelIn(target.kind == Kind::Anomaly ? u.alien : u.text, ix, y + 30.0f * s, 16.0f, kYellow, known || target.kind == Kind::Star ? info->name : std::string("Señal sin identificar"));
    u.Label(ix, y + 50.0f * s, 12.5f, known ? kText : kOrange, known ? info->detail : std::string("Sin datos: usa el escáner"));
    float line = y + 67.0f * s;
    for (const std::string& text : lines) {
        u.Label(ix, line, 12.0f, kMuted, text);
        line += 16.0f * s;
    }
    if (enemy) {
        const float iw = w - 32.0f * s;
        // Su escudo, y debajo su casco. Cada boton dice que parte de esa arma lo atraviesa.
        const bool shielded = enemy->shieldMax > 0.0 && enemy->shieldCharge > 0.5;
        u.Label(ix, line, 12.0f, kMuted, enemy->shieldMax > 0.0 ? Format("Escudo %s", Name(enemy->shield)) : std::string("Sin escudo"));
        if (enemy->shieldMax > 0.0) u.Right(ix + iw, line, 12.0f, kText, Format("%.0f / %.0f", enemy->shieldCharge, enemy->shieldMax));
        line += 16.0f * s;
        if (enemy->shieldMax > 0.0) u.Segments(ix, line + 2.0f * s, iw, 5.0f * s, enemy->shieldCharge / enemy->shieldMax, kVoid);
        line += 12.0f * s;
        u.Segments(ix, line + 2.0f * s, iw, 7.0f * s, enemy->hull / enemy->maxHull, enemy->stance == Stance::Hostile ? kHostile : kNeutral);
        line += 16.0f * s;
        const double distance = Length(info->position - g.Ship().position);
        const std::optional<FiringSolution> solution = g.Solution(target, WeaponKind::Spinal);
        const double aimError = solution ? std::acos(std::clamp(Dot(game::Heading(g.Ship()), solution->direction), -1.0, 1.0)) : 3.14159265358979;
        for (int k = 0; k < static_cast<int>(WeaponKind::Count); ++k) {
            const WeaponKind kind = static_cast<WeaponKind>(k);
            const std::string state = WeaponState(g, kind, distance, aimError);
            const DamageType type = g.Rules().combat.weapons[k].type;
            const double pass = 1.0 - g.Rules().defense.shields[static_cast<int>(enemy->shield)].absorb[static_cast<int>(type)];
            const std::string caption = shielded ? Format("%s  N%d   pasa %.0f %%", Name(kind), g.WeaponTier(kind), pass * 100.0) : Format("%s  N%d", Name(kind), g.WeaponTier(kind));
            u.Button(ix, line, iw, 24.0f * s, caption, state.empty() ? "LISTA" : state.c_str(), {HudActionType::Fire, k}, state.empty());
            line += 28.0f * s;
        }
    }

    if (astroTarget) u.Button(ix, y + h - 76.0f * s, w - 32.0f * s, 30.0f * s, "ANÁLISIS", nullptr, {HudActionType::Analyze});
    const float by = y + h - 40.0f * s, bh = 30.0f * s, bw = (w - 32.0f * s - 8.0f * s) / 2.0f;
    u.Button(ix, by, bw, bh, g.Autopilot() ? "PARAR" : "IR", nullptr, {g.Autopilot() ? HudActionType::Stop : HudActionType::Go});
    if (target.kind == Kind::Planet || target.kind == Kind::Belt) {
        const bool here = g.DroneSite() && *g.DroneSite() == target;
        u.Button(ix + bw + 8.0f * s, by, bw, bh, here ? "RECOGER DRONES" : "DRONES", nullptr, {HudActionType::Mine}, true, here);
    } else if (target.kind == Kind::Star) u.Button(ix + bw + 8.0f * s, by, bw, bh, "CENTRAL", nullptr, {HudActionType::Power});
    else if (station && station->kind == StationKind::Shipyard) u.Button(ix + bw + 8.0f * s, by, bw, bh, "ENTREGAR", nullptr, {HudActionType::Use});
    else if (station) {
        u.Button(ix + bw + 8.0f * s, by, bw * 0.5f - 2.0f * s, bh, "RECOGER", nullptr, {HudActionType::Use});
        u.Button(ix + bw * 1.5f + 10.0f * s, by, bw * 0.5f - 2.0f * s, bh, "MEJORA", nullptr, {HudActionType::Upgrade});
    } else if (enemy) {
        const bool tracking = g.Tracking() && *g.Tracking() == target;
        u.Button(ix + bw + 8.0f * s, by, bw, bh, "ALINEAR", "B", {HudActionType::Track}, true, tracking);
    } else if (target.kind == Kind::Anomaly) u.Button(ix + bw + 8.0f * s, by, bw, bh, "EXPLORAR", nullptr, {HudActionType::Use});
}

// Cinta de rumbo, arriba, con la marca del objetivo.
void Compass(const Ui& u, const GameSession& g, const TargetRef* target, float width) {
    const float s = u.s, cx = width * 0.5f, y = 14.0f * s, half = 280.0f * s, h = 30.0f * s;
    const ShipState& ship = g.Ship();
    const Vec3d forward = Heading(ship);
    const float heading = static_cast<float>(std::atan2(forward.x, forward.z)) * 360.0f / kTau;
    const float degree = half / 60.0f;

    u.d->AddRectFilledMultiColor(ImVec2(cx - half, y), ImVec2(cx, y + h), Rgba(18, 10, 4, 0.0f), kPanel, kPanel, Rgba(18, 10, 4, 0.0f));
    u.d->AddRectFilledMultiColor(ImVec2(cx, y), ImVec2(cx + half, y + h), kPanel, Rgba(18, 10, 4, 0.0f), Rgba(18, 10, 4, 0.0f), kPanel);
    const int first = static_cast<int>(std::floor(heading / 5.0f)) * 5 - 60;
    for (int d = first; d <= first + 125; d += 5) {
        const float at = cx + (static_cast<float>(d) - heading) * degree;
        if (std::abs(at - cx) > half) continue;
        const float fade = 1.0f - std::abs(at - cx) / half;
        const bool major = d % 15 == 0;
        u.d->AddLine(ImVec2(at, y + h - (major ? 12.0f : 6.0f) * s), ImVec2(at, y + h), Rgba(255, 170, 40, fade * (major ? 0.9f : 0.45f)));
        if (d % 30 == 0) {
            int shown = d % 360;
            if (shown < 0) shown += 360;
            u.Center(at, y + 1.0f * s, 11.5f, Rgba(255, 215, 150, fade), Format("%03d", shown));
        }
    }
    u.d->AddTriangleFilled(ImVec2(cx, y + h - 1.0f * s), ImVec2(cx - 6.0f * s, y + h + 8.0f * s), ImVec2(cx + 6.0f * s, y + h + 8.0f * s), kYellow);

    if (target && target->kind != Kind::None) {
        if (const std::optional<TargetInfo> info = g.Resolve(*target)) {
            const Vec3d rel = ship.orientation.Conjugate().ToMatrix().TransformDirection(info->position - ship.position);
            const float delta = static_cast<float>(std::atan2(rel.x, rel.z)) * 360.0f / kTau;
            const float at = cx + std::clamp(delta, -58.0f, 58.0f) * degree;
            u.d->AddQuadFilled(ImVec2(at, y + 12.0f * s), ImVec2(at + 5.0f * s, y + 18.0f * s), ImVec2(at, y + 24.0f * s), ImVec2(at - 5.0f * s, y + 18.0f * s), kOrange);
        }
    }

    const World& w = g.GetWorld();
    const astro::StarSystemData& system = *w.systems[static_cast<std::size_t>(g.NearestSystem())];
    const std::string title = Format("SYS-%d", g.NearestSystem());
    const float size = 26.0f;
    u.Title(cx - u.TitleWidth(size, title) * 0.5f, y + h + 14.0f * s, size, kAmber, title);
    u.Center(cx, y + h + 46.0f * s, 12.0f, kMuted, astro::LayoutName(system));
}

std::string Duration(double seconds) {
    const double abs = std::abs(seconds);
    if (abs >= 86400.0 * 365.25) return Format("%.2f años", seconds / (86400.0 * 365.25));
    if (abs >= 86400.0) return Format("%.1f días", seconds / 86400.0);
    if (abs >= 3600.0) return Format("%.1f h", seconds / 3600.0);
    return Format("%.0f s", seconds);
}

void Row(const Ui& u, float x, float y, float w, const std::string& name, const std::string& value) {
    u.Label(x, y, 12.5f, kMuted, name);
    u.Right(x + w, y, 12.5f, kText, value);
}

void Heading(const Ui& u, float x, float y, float w, const std::string& text) {
    u.Label(x, y, 13.5f, kYellow, text);
    u.d->AddLine(ImVec2(x, y + 18.0f * u.s), ImVec2(x + w, y + 18.0f * u.s), kAmberDim);
}

// Holograma del sistema: orbitas en escala logaritmica, girando despacio, con el astro resaltado.
void Hologram(const Ui& u, const GameSession& g, const TargetRef& target, float cx, float cy, float radius) {
    const World& w = g.GetWorld();
    const astro::StarSystemData& system = *w.systems[static_cast<std::size_t>(target.system)];
    const astro::StarData& star = system.StarAt(0);
    const auto skip = [](const astro::BodyData& p) { return p.parent >= 0 || p.kind == astro::PlanetClass::Comet || p.kind == astro::PlanetClass::Asteroid || p.destroyed; };
    double closest = star.habitableInner, outer = star.snowLine * 1.2;
    for (const astro::BodyData& p : system.bodies) {
        if (skip(p)) continue;
        closest = std::min(closest, Periapsis(p.orbit));
        outer = std::max(outer, Periapsis(p.orbit) * 1.6);
    }
    const double inner = std::max(star.radius, closest * 0.4);
    const double spin = u.t * 0.14, cs = std::cos(spin), sn = std::sin(spin);
    const float tilt = 0.40f, lift = 0.9f;
    const auto project = [&](const Vec3d& p) {
        const double r = std::max(std::sqrt(p.x * p.x + p.z * p.z), 1.0);
        const double scaled = std::log(std::max(r, inner) / inner) / std::log(outer / inner) * radius;
        const double x = p.x / r * scaled, z = p.z / r * scaled;
        return ImVec2(cx + static_cast<float>(x * cs - z * sn), cy + static_cast<float>(x * sn + z * cs) * tilt - static_cast<float>(p.y / r * scaled) * lift);
    };

    // Rejilla del plano.
    for (int ring = 1; ring <= 4; ++ring) u.d->AddEllipse(ImVec2(cx, cy), ImVec2(radius * static_cast<float>(ring) / 4.0f, radius * tilt * static_cast<float>(ring) / 4.0f), kAmberFaint, 0.0f, 64);
    for (int i = 0; i < 12; ++i) {
        const float a = kTau * static_cast<float>(i) / 12.0f + static_cast<float>(spin);
        u.d->AddLine(ImVec2(cx, cy), ImVec2(cx + std::cos(a) * radius, cy + std::sin(a) * radius * tilt), kAmberFaint);
    }
    // Barrido de luz, como un proyector.
    const float sweep = static_cast<float>(std::fmod(u.t * 0.35, 1.0));
    u.d->AddEllipse(ImVec2(cx, cy), ImVec2(radius * sweep, radius * tilt * sweep), Rgba(255, 228, 96, 0.28f * (1.0f - sweep)), 0.0f, 64, 2.0f * u.s);

    constexpr int kPoints = 72;
    for (std::size_t b = 0; b < system.bodies.size(); ++b) {
        const astro::BodyData& p = system.bodies[b];
        if (skip(p)) continue;
        const bool chosen = target.kind == Kind::Planet && static_cast<std::size_t>(target.index) == b;
        const KeplerOrbit orbit = MakeOrbit(kNoNode, p.orbit);
        ImVec2 line[kPoints];
        for (int i = 0; i < kPoints; ++i) line[i] = project(OrbitPositionFromEccentric(orbit, kPi * 2.0 * i / kPoints));
        u.d->AddPolyline(line, kPoints, chosen ? kYellow : Rgba(255, 170, 40, 0.42f), (chosen ? 1.8f : 1.0f) * u.s, ImDrawFlags_Closed);
        const ImVec2 now = project(OrbitPosition(orbit, g.SimTime()));
        const Vec3d flat = OrbitPosition(orbit, g.SimTime());
        const ImVec2 base = project(Vec3d{flat.x, 0.0, flat.z});
        u.d->AddLine(base, now, kAmberDim);
        u.d->AddCircleFilled(now, (chosen ? 4.5f : 2.5f) * u.s, chosen ? kYellow : kAmber);
        if (chosen) u.d->AddCircle(now, 9.0f * u.s, kYellow, 0, 1.2f * u.s);
    }
    const Vec3f color = astro::BlackbodyColor(star.temperature);
    u.d->AddCircleFilled(ImVec2(cx, cy), 7.0f * u.s, Rgba(static_cast<int>(color.x * 255.0f), static_cast<int>(color.y * 255.0f), static_cast<int>(color.z * 255.0f), target.kind == Kind::Star ? 1.0f : 0.8f));
    u.d->AddCircle(ImVec2(cx, cy), 11.0f * u.s, target.kind == Kind::Star ? kYellow : kAmberDim);

    // Lineas de barrido sobre todo el holograma.
    const float top = cy - radius * 0.75f;
    for (float line = 0; line < radius * 1.5f; line += 4.0f * u.s) u.d->AddLine(ImVec2(cx - radius, top + line), ImVec2(cx + radius, top + line), Rgba(18, 10, 4, 0.16f));
}

float ElementGrid(const Ui& u, const astro::Composition& c, float x, float y, float w);

void StarStats(const Ui& u, const GameSession& g, const astro::StarData& star, const astro::StarSystemData& system, float x, float y, float w) {
    const float row = 19.0f * u.s;
    const bool hole = star.kind == astro::StarClass::BlackHole;
    const StarYield yield = YieldOf(star);
    Heading(u, x, y, w, hole ? "AGUJERO NEGRO" : "ESTRELLA");
    y += 26.0f * u.s;
    Row(u, x, y, w, "Clase", astro::Info(star.kind).name); y += row;
    Row(u, x, y, w, "Sistema", Format("%s, %d estrellas", astro::LayoutName(system), system.StarCount())); y += row;
    Row(u, x, y, w, "Masa", Format("%.3g masas solares", star.mass / astro::kSolarMass)); y += row;
    if (hole) {
        Row(u, x, y, w, "Radio de Schwarzschild", Distance(star.radius)); y += row;
        Row(u, x, y, w, "Giro a/M", star.blackHoleSpin > 0.0 ? Format("%.2f", star.blackHoleSpin) : std::string("sin rotación")); y += row;
    } else {
        Row(u, x, y, w, "Radio", Format("%.3g radios solares", star.radius / astro::kSolarRadius)); y += row;
        Row(u, x, y, w, "Temperatura", Format("%.0f K", star.temperature)); y += row;
        Row(u, x, y, w, "Giro", Duration(2.0 * kPi / star.spinRate)); y += row;
        Row(u, x, y, w, "Zona habitable", Format("%.2f a %.2f UA", star.habitableInner / astro::kAstronomicalUnit, star.habitableOuter / astro::kAstronomicalUnit)); y += row;
        Row(u, x, y, w, "Línea de hielo", Format("%.2f UA", star.snowLine / astro::kAstronomicalUnit)); y += row;
    }
    Row(u, x, y, w, "Luminosidad", Format("%.3g soles", star.luminosity)); y += row + 8.0f * u.s;

    if (!hole) {
        Heading(u, x, y, w, "COMPOSICIÓN");
        y += 26.0f * u.s;
        u.Meter(x, y, w, "Hidrógeno", star.hydrogen, Rgba(150, 200, 255), Format("%.0f %%", star.hydrogen * 100.0)); y += 29.0f * u.s;
        u.Meter(x, y, w, "Helio", star.helium, Rgba(255, 220, 140), Format("%.0f %%", star.helium * 100.0)); y += 29.0f * u.s;
        u.Meter(x, y, w, "Metales", star.metals * 20.0, kOrange, Format("%.1f %%", star.metals * 100.0)); y += 30.0f * u.s;
        y = ElementGrid(u, astro::ElementsOf(star), x, y, w);
    }
    Heading(u, x, y, w, "PARA UNA CENTRAL");
    y += 26.0f * u.s;
    Row(u, x, y, w, "Potencia", PowerText(yield.energyPerHour)); y += row;
    Row(u, x, y, w, "Antimateria", MassRateText(g.Stations().AntimatterFrom(yield.energyPerHour))); y += row;
    Row(u, x, y, w, "Materia estelar", MassRateText(yield.matterPerHour)); y += row;
    Row(u, x, y, w, "Blindaje necesario", Format("nivel %d (tienes %d)", yield.requiredTier, g.Ship().heatShieldTier)); y += row;
    Row(u, x, y, w, "Órbita de trabajo", Distance(yield.orbitRadius));
}

// Todos los elementos, en tres columnas: simbolo y porcentaje en masa. Lo que es traza se marca asi.
float ElementGrid(const Ui& u, const astro::Composition& c, float x, float y, float w) {
    const float s = u.s, row = 17.0f * s, column = w / 3.0f;
    Heading(u, x, y, w, "ELEMENTOS");
    y += 24.0f * s;
    for (std::size_t e = 0; e < astro::kElementCount; ++e) {
        const float cx = x + column * static_cast<float>(e % 3), cy = y + row * static_cast<float>(e / 3);
        const double share = c.share[e] * 100.0;
        const std::string value = share >= 0.1 ? Format("%.1f %%", share) : share > 0.0 ? std::string("traza") : std::string("-");
        u.Label(cx, cy, 12.0f, share >= 1.0 ? kText : kMuted, astro::ElementSymbol(static_cast<astro::Element>(e)));
        u.Right(cx + column - 10.0f * s, cy, 12.0f, share >= 1.0 ? kText : kMuted, value);
    }
    return y + row * 4.0f + 6.0f * s;
}

// De que esta hecho el aire, deducido de la clase del astro y sus materiales.
std::string AirText(const astro::BodyData& d) {
    const astro::Materials& m = d.materials;
    if (m.pressure <= 1.0e-6) return "Sin atmósfera";
    const char* gases = "dióxido de carbono";
    switch (d.kind) {
        case astro::PlanetClass::GasGiant: case astro::PlanetClass::HotJupiter: return "Envolvente: hidrógeno y helio";
        case astro::PlanetClass::IceGiant: return "Envolvente: hidrógeno, helio y metano";
        case astro::PlanetClass::Terran: gases = m.life ? "nitrógeno y oxígeno" : "nitrógeno y CO2"; break;
        case astro::PlanetClass::Lava: gases = m.sulfur > 0.2 ? "vapor de roca y azufre" : "vapor de roca"; break;
        case astro::PlanetClass::Ice: gases = m.methane > 0.25 ? "nitrógeno y metano" : "nitrógeno"; break;
        default: break;
    }
    const char* thickness = m.pressure < 0.01 ? "Tenue" : m.pressure < 0.5 ? "Fina" : m.pressure < 5.0 ? "Densa" : "Muy densa";
    return Format("%s: %s", thickness, gases);
}

void BodyStats(const Ui& u, const GameSession& g, const astro::BodyData& data, const astro::StarSystemData& system, int index, float x, float y, float w) {
    const float s = u.s, row = 18.0f * s, half = (w - 16.0f * s) * 0.5f, x2 = x + half + 16.0f * s;
    const astro::Materials& m = data.materials;
    Heading(u, x, y, w, "DATOS");
    y += 25.0f * s;
    const double moons = static_cast<double>(std::count_if(system.bodies.begin(), system.bodies.end(), [&](const astro::BodyData& o) { return o.parent == index; }));
    Row(u, x, y, half, "Masa", Format("%.3g Tierras", data.mass / astro::kEarthMass));
    Row(u, x2, y, half, "Radio", Distance(data.radius)); y += row;
    Row(u, x, y, half, "Densidad", Format("%.2f g/cm3", data.mass / (4.0 / 3.0 * kPi * std::pow(data.radius, 3.0)) / 1.0e12));
    Row(u, x2, y, half, "Gravedad", Format("%.2f g", (data.mass / astro::kEarthMass) / std::pow(data.radius / astro::kEarthRadius, 2.0))); y += row;
    Row(u, x, y, half, "Temperatura", Format("%.0f K", m.surfaceTemperature > 0.0 ? m.surfaceTemperature : data.temperature));
    Row(u, x2, y, half, "Presión", m.gas > 0.05 || m.ices > 0.3 ? std::string("sin suelo") : m.pressure <= 1.0e-6 ? std::string("vacío") : Format("%.3g bar", m.pressure)); y += row;
    Row(u, x, y, w, "Atmósfera", AirText(data)); y += row;
    Row(u, x, y, half, "Giro", data.tidallyLocked ? std::string("acoplado") : Duration(2.0 * kPi / data.spin.rate));
    Row(u, x2, y, half, "Lunas", Format("%.0f", moons)); y += row;
    // La variante de aspecto (PlanetColor.h), si el astro tiene una.
    const World& world = g.GetWorld();
    for (std::size_t s2 = 0; s2 < world.systems.size(); ++s2) {
        if (world.systems[s2].get() != &system) continue;
        if (const astro::VariantInfo* look = astro::InfoOf(VariantOf(world, static_cast<int>(s2), index))) { Row(u, x, y, w, "Aspecto", std::string(look->name)); y += row; }
        if (const astro::RingInfo ring = RingsOf(world, static_cast<int>(s2), index); ring.Present()) { Row(u, x, y, w, "Anillos", Format("%s, hasta %.1f radios", astro::RingStyleName(ring.style), ring.outer)); y += row; }
        break;
    }
    y += 8.0f * s;

    Heading(u, x, y, w, "MATERIALES");
    y += 25.0f * s;
    const struct { const char* name; double value; ImU32 color; } rows[] = {
        {"Hierro", m.iron, Rgba(190, 190, 205)}, {"Silicatos", m.silicate, Rgba(210, 165, 120)}, {"Agua", m.water, Rgba(90, 160, 255)},
        {"Hielos", m.ices, Rgba(170, 235, 255)}, {"Hidrógeno y helio", m.gas, kYellow}};
    for (const auto& r : rows) {
        u.Meter(x, y, w, r.name, r.value, r.color, Format("%.1f %%", r.value * 100.0));
        y += 24.0f * s;
    }
    y += 4.0f * s;
    y = ElementGrid(u, astro::ElementsOf(m), x, y, w);

    Heading(u, x, y, w, "PARA LOS DRONES");
    y += 25.0f * s;
    Deposit deposit;
    if (DepositOf(data, deposit)) {
        Row(u, x, y, half, "Riqueza", Format("x%.2f", deposit.richness));
        Row(u, x2, y, half, "Cada dron", MassRateText(g.Rules().drones.rate * deposit.richness)); y += row;
        std::string yields;
        for (int r = 0; r < static_cast<int>(Resource::Count); ++r) {
            const double share = deposit.share[static_cast<std::size_t>(r)];
            if (share > 0.01) yields += Format("%s%s %.0f %%", yields.empty() ? "" : "   ", Name(static_cast<Resource>(r)), share * 100.0);
        }
        u.Label(x, y, 12.0f, kNeutral, yields);
    } else {
        u.Label(x, y, 12.5f, kMuted, "Aquí no hay nada que extraer.");
    }
    y += row + 6.0f * s;

    Heading(u, x, y, w, "ÓRBITA");
    y += 25.0f * s;
    const OrbitalElements& e = data.orbit;
    Row(u, x, y, half, "Semieje", Distance(e.semiMajorAxis));
    Row(u, x2, y, half, "Excentricidad", Format("%.3f", e.eccentricity)); y += row;
    Row(u, x, y, half, "Periodo", Duration(OrbitPeriod(e)));
    Row(u, x2, y, half, "Inclinación", Format("%.1f°", e.inclination * 180.0 / kPi));
}

std::string ShortPercent(double share);

// Extraccion selectiva: se elige el elemento que sacan los drones y se ve cuanto rinde aqui.
void ExtractionControl(const Ui& u, const GameSession& g, const TargetRef& target, float x, float y, float w) {
    const float s = u.s;
    const int z = g.ExtractElement();
    u.d->AddRectFilled(ImVec2(x - 6.0f * s, y - 6.0f * s), ImVec2(x + w + 6.0f * s, y + 92.0f * s), Rgba(8, 4, 2, 0.92f));
    Heading(u, x, y, w, "EXTRACCIÓN SELECTIVA");
    y += 24.0f * s;
    u.Label(x, y, 13.0f, z > 0 ? kYellow : kText, z > 0 ? Format("%s  %s  (Z %d)", astro::Periodic(z).symbol, astro::Periodic(z).name, z) : std::string("A granel (metal, silicato, hielo, gas)"));
    y += 20.0f * s;
    const float bw = (w - 4.0f * 6.0f * s) / 5.0f, bh = 24.0f * s;
    const char* labels[] = {"-10", "-1", "+1", "+10", "GRANEL"};
    const int next[] = {std::max(z - 10, 0), std::max(z - 1, 0), std::min(z + 1, astro::kPeriodicCount), std::min(z + 10, astro::kPeriodicCount), 0};
    for (int i = 0; i < 5; ++i) u.Button(x + (bw + 6.0f * s) * static_cast<float>(i), y, bw, bh, labels[i], nullptr, {HudActionType::ExtractElement, next[i]}, true, i == 4 && z == 0);
    y += bh + 6.0f * s;
    if (z > 0) {
        const std::optional<astro::PeriodicShares> shares = g.ElementSharesOf(target);
        const double fraction = shares ? (*shares)[static_cast<std::size_t>(z - 1)] : 0.0;
        if (fraction > 0.0) u.Label(x, y, 12.0f, kNeutral, Format("%s %% en masa   rinde %s por dron", ShortPercent(fraction).c_str(), MassRateText(g.ElementYieldRate(target, z)).c_str()));
        else u.Label(x, y, 12.0f, kOrange, "No hay aquí: los drones minarán a granel.");
    }
}

void AnalysisWindow(const Ui& u, const GameSession& g, const TargetRef& target, const AnalysisLayout& l) {
    const float s = u.s;
    const World& w = g.GetWorld();
    const std::optional<TargetInfo> info = g.Resolve(target);
    const bool astroTarget = target.kind == Kind::Star || target.kind == Kind::Planet || target.kind == Kind::Belt;
    u.d->AddRectFilled(ImVec2(l.x, l.y), ImVec2(l.x + l.w, l.y + l.h), Rgba(8, 4, 2, 0.72f));
    u.Panel(l.x, l.y, l.w, l.h, "ANÁLISIS", "ESC  CERRAR");
    if (!info || !astroTarget) {
        u.Center(l.x + l.w * 0.5f, l.y + l.h * 0.45f, 16.0f, kText, "Elige una estrella, un planeta o un campo.");
        return;
    }
    u.Title(l.x + 18.0f * s, l.y + 32.0f * s, 22.0f, kAmber, info->name);
    if (!g.Scanned(target)) {
        u.Center(l.x + l.w * 0.5f, l.y + l.h * 0.42f, 18.0f, kOrange, "SIN DATOS");
        u.Center(l.x + l.w * 0.5f, l.y + l.h * 0.42f + 30.0f * s, 14.0f, kText, "Frena con Espacio y usa Escáner, en la rueda (T), para conocer este astro.");
        return;
    }

    // Esfera real a la izquierda; holograma debajo; datos a la derecha.
    const float size = static_cast<float>(l.miniSize);
    const ImVec2 center(static_cast<float>(l.miniX) + size * 0.5f, static_cast<float>(l.miniY) + size * 0.5f);
    if (l.miniSize > 0 && target.kind != Kind::Belt) {
        u.d->AddCircleFilled(center, size * 0.5f, kPanelDeep, 64);
        u.d->AddCircle(center, size * 0.5f, kAmberDim, 64);
        const float spin = static_cast<float>(u.t * 0.4);
        for (int i = 0; i < 3; ++i) u.Arc(center.x, center.y, size * 0.54f, spin + static_cast<float>(i) * 2.09f, spin + static_cast<float>(i) * 2.09f + 1.0f, kAmber, 1.5f * s);
    }
    const float left = l.w * 0.46f;
    const float holoY = static_cast<float>(l.miniY) + size + (l.y + l.h - static_cast<float>(l.miniY) - size) * 0.5f;
    Hologram(u, g, target, l.x + left * 0.5f, holoY, left * 0.46f);
    u.Label(l.x + 18.0f * s, l.y + l.h - 26.0f * s, 11.5f, kMuted, "Órbitas en escala logarítmica");

    const float x = l.x + left + 12.0f * s, y = l.y + 64.0f * s, width = l.w - left - 30.0f * s;
    const astro::StarSystemData& system = *w.systems[static_cast<std::size_t>(target.system)];
    u.Label(l.x + 18.0f * s, l.y + 62.0f * s, 12.5f, kText, info->detail);
    if (target.kind == Kind::Star) {
        StarStats(u, g, system.StarAt(target.index), system, x, y, width);
    } else if (target.kind == Kind::Planet) {
        BodyStats(u, g, system.bodies[static_cast<std::size_t>(target.index)], system, target.index, x, y, width);
    } else {
        const AsteroidBelt* belt = nullptr;
        const SystemState& state = w.state[static_cast<std::size_t>(target.system)];
        if (static_cast<std::size_t>(target.index) < state.beltBodies.size() && state.beltBodies[static_cast<std::size_t>(target.index)] >= 0) belt = &w.belts[static_cast<std::size_t>(w.bodies[static_cast<std::size_t>(state.beltBodies[static_cast<std::size_t>(target.index)])].belt)];
        float line = y;
        const float row = 19.0f * s;
        Heading(u, x, line, width, "CAMPO DE ASTEROIDES");
        line += 26.0f * s;
        if (belt) {
            Row(u, x, line, width, "Tipo", ProfileInfo(belt->profile).name); line += row;
            Row(u, x, line, width, "Radio interior", Distance(belt->inner)); line += row;
            Row(u, x, line, width, "Radio exterior", Distance(belt->outer)); line += row;
            Row(u, x, line, width, "Cúmulos", Format("%zu", belt->families.size())); line += row + 8.0f * s;
            line = ElementGrid(u, BeltElements(belt->profile), x, line, width);
            const Deposit deposit = DepositOf(belt->profile);
            Heading(u, x, line, width, "PARA LOS DRONES");
            line += 26.0f * s;
            Row(u, x, line, width, "Riqueza", Format("x%.2f", deposit.richness)); line += row;
            for (int r = 0; r < static_cast<int>(Resource::Count); ++r) {
                const double share = deposit.share[static_cast<std::size_t>(r)];
                if (share <= 0.01) continue;
                u.Meter(x, line, width, Name(static_cast<Resource>(r)), share, kAmber, Format("%.0f %%", share * 100.0));
                line += 27.0f * s;
            }
        }
    }
    if (target.kind == Kind::Planet || target.kind == Kind::Belt) ExtractionControl(u, g, target, x, l.y + l.h - 104.0f * s, width);
}

// Lo que va a recorrer: la orbita, la inercia o la ruta. Se dibuja sobre el espacio.
void FlightPath(const Ui& u, const GameSession& g, const Camera& camera) {
    const std::vector<Vec3d> path = g.PredictedPath();
    const bool route = g.Autopilot().has_value();
    const float width = static_cast<float>(camera.Width()), height = static_cast<float>(camera.Height());
    ScreenPoint last;
    for (const Vec3d& point : path) {
        const ScreenPoint p = camera.WorldToScreen(point);
        if (p.visible && last.visible && std::abs(p.x - last.x) < width && std::abs(p.y - last.y) < height) u.d->AddLine(ImVec2(last.x, last.y), ImVec2(p.x, p.y), route ? Rgba(255, 215, 90, 0.75f) : Rgba(70, 232, 255, 0.70f), 1.4f * u.s);
        last = p;
    }
}

// Lo que va a recorrer la nave con el mando y el giro que lleva: se enciende en la rueda. Una marca
// cada cinco segundos reales, y el final dice cuanto falta para llegar ahi.
void Trajectory(const Ui& u, const GameSession& g, const Camera& camera) {
    constexpr double kSeconds = 30.0;
    const std::vector<Vec3d> path = g.ManeuverPath(kSeconds);
    if (path.size() < 2) return;
    const float s = u.s, width = static_cast<float>(camera.Width()), height = static_cast<float>(camera.Height());
    const ImU32 color = Rgba(120, 255, 170, 0.85f), faint = Rgba(120, 255, 170, 0.35f);
    const std::size_t every = std::max<std::size_t>((path.size() - 1) / 6, 1);
    ScreenPoint last = camera.WorldToScreen(path.front());
    for (std::size_t i = 1; i < path.size(); ++i) {
        const ScreenPoint p = camera.WorldToScreen(path[i]);
        if (p.visible && last.visible && std::abs(p.x - last.x) < width && std::abs(p.y - last.y) < height) {
            u.d->AddLine(ImVec2(last.x, last.y), ImVec2(p.x, p.y), i % 2 == 0 ? color : faint, 2.0f * s);
            if (i % every == 0) u.d->AddCircleFilled(ImVec2(p.x, p.y), 2.6f * s, color);
        }
        last = p;
    }
    if (last.visible) u.Label(last.x + 8.0f * s, last.y - 8.0f * s, 11.5f, color, Format("+%.0f s", kSeconds));
}

// Un anillo fijo en el centro de la pantalla: la flecha dice hacia donde gira la nave ahora mismo,
// aunque el punto de mira se haya salido de la pantalla. La marca hueca, hacia donde va a girar
// (lo apuntado); el arco de arriba, el alabeo.
void TurnRing(const Ui& u, const GameSession& g, const Camera& camera, float width, float height) {
    const ShipState& ship = g.Ship();
    const float s = u.s, cx = width * 0.5f, cy = height * 0.5f, r = 70.0f * s;
    u.d->AddCircle(ImVec2(cx, cy), r, Rgba(255, 150, 40, 0.18f), 72, 1.2f * s);
    for (int i = 0; i < 4; ++i) {
        const float a = kTau * 0.25f * static_cast<float>(i);
        u.d->AddLine(ImVec2(cx + std::cos(a) * (r - 4.0f * s), cy + std::sin(a) * (r - 4.0f * s)), ImVec2(cx + std::cos(a) * (r + 4.0f * s), cy + std::sin(a) * (r + 4.0f * s)), kAmberDim, 1.0f * s);
    }
    const Mat4f view = camera.ViewRotation();
    const auto screen = [&](const Vec3d& world) {
        const Vec3f v = view.TransformDirection(Vec3f(world));
        return ImVec2(v.x, v.y);  // en pantalla, x e y van como en la vista (WorldToScreen)
    };
    const Vec3d heading = Heading(ship);

    // Lo apuntado: hacia alli girara.
    const double error = AimError(ship);
    if (error > 0.01) {
        const ImVec2 d = screen(AimHeading(ship) - heading);
        const float len = std::sqrt(d.x * d.x + d.y * d.y);
        if (len > 1e-6f) {
            const float a = std::atan2(d.y, d.x), px = cx + std::cos(a) * r, py = cy + std::sin(a) * r;
            const float tx = std::cos(a), ty = std::sin(a);
            u.d->AddTriangle(ImVec2(px + tx * 7.0f * s, py + ty * 7.0f * s), ImVec2(px - ty * 5.0f * s, py + tx * 5.0f * s), ImVec2(px + ty * 5.0f * s, py - tx * 5.0f * s), kNeutral, 1.2f * s);
        }
    }

    // El giro de verdad: la proa se mueve hacia la flecha. Cuanto mas deprisa, mas larga y opaca.
    const Vec3d spin = ship.angularRate;
    const double fraction = std::clamp(Length(spin) / std::max(g.ShipSpec().turnRate, 1e-6), 0.0, 1.0);
    const ImVec2 nose = screen(Cross(spin, heading));
    const float noseLen = std::sqrt(nose.x * nose.x + nose.y * nose.y);
    if (noseLen > 1e-5f && fraction > 0.01) {
        const float a = std::atan2(nose.y, nose.x), tx = std::cos(a), ty = std::sin(a);
        const float alpha = 0.45f + 0.55f * static_cast<float>(fraction);
        const ImU32 color = Rgba(255, 228, 96, alpha);
        u.Arc(cx, cy, r, a - 0.35f, a + 0.35f, color, 3.0f * s);
        const float px = cx + tx * r, py = cy + ty * r, head = (10.0f + 10.0f * static_cast<float>(fraction)) * s;
        u.d->AddTriangleFilled(ImVec2(px + tx * head, py + ty * head), ImVec2(px - ty * 6.0f * s, py + tx * 6.0f * s), ImVec2(px + ty * 6.0f * s, py - tx * 6.0f * s), color);
        u.Center(px + tx * (head + 14.0f * s), py + ty * (head + 14.0f * s) - 7.0f * s, 11.0f, color, Format("%.1f°/s", Length(spin) * 180.0 / 3.14159265358979));
    }
    // Alabeo: un arco que sale de donde queda el techo de la nave y va hacia donde se mueve al rodar.
    const double roll = Dot(spin, heading);
    const Vec3d up = ship.orientation.ToMatrix().TransformDirection(Vec3d{0, -1, 0});
    const ImVec2 roof = screen(up), moving = screen(Cross(heading * roll, up));
    if (std::abs(roll) > 0.004 && roof.x * roof.x + roof.y * roof.y > 1e-6f) {
        const float sweep = static_cast<float>(std::clamp(std::abs(roll) / g.ShipSpec().turnRate, 0.15, 1.0)) * 0.9f;
        const float side = roof.x * moving.y - roof.y * moving.x > 0.0f ? 1.0f : -1.0f;
        const float from = std::atan2(roof.y, roof.x), to = from + side * sweep;
        u.Arc(cx, cy, r + 9.0f * s, std::min(from, to), std::max(from, to), kVoid, 2.0f * s);
        const float tx = -std::sin(to) * side, ty = std::cos(to) * side;
        const float px = cx + std::cos(to) * (r + 9.0f * s), py = cy + std::sin(to) * (r + 9.0f * s);
        u.d->AddTriangleFilled(ImVec2(px + tx * 8.0f * s, py + ty * 8.0f * s), ImVec2(px - ty * 4.5f * s, py + tx * 4.5f * s), ImVec2(px + ty * 4.5f * s, py - tx * 4.5f * s), kVoid);
    }
}

// ---- Soles ------------------------------------------------------------------------------------
// Donde queda cada estrella del sistema respecto a hacia donde mira la camara, sea cual sea.

struct SunSight {
    std::string name;
    Vec3f view;        // direccion en la vista: x derecha, y abajo, z hacia delante
    double distance;   // km
    ImU32 color;       // el de su luz
    ScreenPoint screen;
};

ImU32 StarTint(const astro::StarData& star, float alpha) {
    const Vec3f c = astro::BlackbodyColor(star.temperature);
    const float top = std::max({c.x, c.y, c.z, 1e-3f});  // a pleno brillo: el tono, no la luz
    return Rgba(static_cast<int>(c.x / top * 255.0f), static_cast<int>(c.y / top * 255.0f), static_cast<int>(c.z / top * 255.0f), alpha);
}

std::vector<SunSight> SunSights(const GameSession& g, const Camera& camera) {
    std::vector<SunSight> out;
    const int index = g.NearestSystem();
    const World& world = g.GetWorld();
    if (index < 0 || static_cast<std::size_t>(index) >= world.systems.size()) return out;
    const astro::StarSystemData& system = *world.systems[static_cast<std::size_t>(index)];
    const Mat4f view = camera.ViewRotation();
    for (int i = 0; i < system.StarCount(); ++i) {
        const std::optional<TargetInfo> info = g.Resolve(TargetRef{Kind::Star, index, i});
        if (!info) continue;
        const Vec3d rel = info->position - g.Ship().position;
        const double distance = Length(rel);
        if (distance < 1.0) continue;
        const Vec3f v = view.TransformDirection(Vec3f(rel * (1.0 / distance)));
        const float len = std::max(std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z), 1e-6f);
        out.push_back({info->name, Vec3f{v.x / len, v.y / len, v.z / len}, distance, StarTint(system.StarAt(i), 1.0f), camera.WorldToScreen(info->position)});
    }
    return out;
}

// Un sol pequeno: disco con su color, aro cian y rayos que giran.
void SunGlyph(const Ui& u, ImVec2 at, float r, ImU32 color, bool behind, float spin) {
    const float s = u.s;
    for (int i = 0; i < 8; ++i) {
        const float a = spin + kTau * static_cast<float>(i) / 8.0f;
        const ImVec2 from(at.x + std::cos(a) * r * 1.35f, at.y + std::sin(a) * r * 1.35f), to(at.x + std::cos(a) * r * (i % 2 ? 1.75f : 2.05f), at.y + std::sin(a) * r * (i % 2 ? 1.75f : 2.05f));
        u.d->AddLine(from, to, kInk, 3.0f * s);
        u.d->AddLine(from, to, behind ? kSignalDim : kSignal, 1.3f * s);
    }
    u.d->AddCircleFilled(at, r + 1.5f * s, kInk);
    if (behind) {
        u.d->AddCircle(at, r, color, 0, 1.6f * s);
    } else {
        u.d->AddCircleFilled(at, r, color);
        u.d->AddCircle(at, r, kSignal, 0, 1.2f * s);
    }
}

std::string Bearing(const SunSight& sun) {
    const float off = std::acos(std::clamp(sun.view.z, -1.0f, 1.0f)) * 360.0f / kTau;
    if (off < 3.0f) return "a proa";
    if (off > 177.0f) return "a popa";
    return Format("%s %.0f°", sun.view.z >= 0.0f ? "delante" : "detrás", off);
}

// Sobre el espacio: un anillo holografico alrededor de cada estrella que se ve, y una flecha con su
// sol junto al anillo de giro para la que queda fuera de la pantalla o detras.
void SunPointers(const Ui& u, const GameSession& g, const Camera& camera, float width, float height) {
    const float s = u.s, cx = width * 0.5f, cy = height * 0.5f, ring = 104.0f * s;
    const float margin = 40.0f * s, spin = static_cast<float>(u.t * 0.6);
    for (const SunSight& sun : SunSights(g, camera)) {
        const bool onScreen = sun.screen.visible && sun.screen.x > margin && sun.screen.x < width - margin && sun.screen.y > margin && sun.screen.y < height - margin;
        if (onScreen) {
            const ImVec2 at(sun.screen.x, sun.screen.y);
            const float r = 24.0f * s;
            for (int i = 0; i < 4; ++i) {
                const float a = spin + kTau * 0.25f * static_cast<float>(i);
                u.Arc(at.x, at.y, r, a, a + 0.9f, kInk, 4.0f * s);
                u.Arc(at.x, at.y, r, a, a + 0.9f, kSignal, 1.6f * s);
            }
            const float pulse = static_cast<float>(std::fmod(u.t * 0.8, 1.0));
            u.d->AddCircle(at, r * (1.0f + pulse * 0.6f), Rgba(70, 232, 255, 0.5f * (1.0f - pulse)), 0, 1.2f * s);
            u.Label(at.x + r + 8.0f * s, at.y - 16.0f * s, 12.5f, kSignal, sun.name);
            u.Label(at.x + r + 8.0f * s, at.y, 11.0f, kSignalDim, Distance(sun.distance));
            continue;
        }
        // Hacia donde hay que girar: en la pantalla, la direccion es la de su proyeccion; justo
        // detras no hay una mejor que otra y se pone abajo.
        float a = std::atan2(sun.view.y, sun.view.x);
        if (sun.view.x * sun.view.x + sun.view.y * sun.view.y < 1e-6f) a = kTau * 0.25f;
        const float tx = std::cos(a), ty = std::sin(a);
        const ImVec2 at(cx + tx * ring, cy + ty * ring);
        const bool behind = sun.view.z < 0.0f;
        SunGlyph(u, at, 6.0f * s, sun.color, behind, spin);
        const ImVec2 tip(cx + tx * (ring + 24.0f * s), cy + ty * (ring + 24.0f * s));
        const ImVec2 l(cx + tx * (ring + 16.0f * s) - ty * 5.5f * s, cy + ty * (ring + 16.0f * s) + tx * 5.5f * s);
        const ImVec2 r(cx + tx * (ring + 16.0f * s) + ty * 5.5f * s, cy + ty * (ring + 16.0f * s) - tx * 5.5f * s);
        u.d->AddTriangleFilled(ImVec2(tip.x + tx * 1.5f * s, tip.y + ty * 1.5f * s), ImVec2(l.x - tx * 1.5f * s, l.y - ty * 1.5f * s), ImVec2(r.x - tx * 1.5f * s, r.y - ty * 1.5f * s), kInk);
        u.d->AddTriangleFilled(tip, l, r, kSignal);
        const std::string text = sun.name + "  " + Bearing(sun);
        const float lx = tx >= 0.0f ? at.x + 34.0f * s : at.x - 34.0f * s - u.Width(11.5f, text);
        u.Label(lx, at.y - 7.0f * s, 11.5f, kSignal, text);
    }
}

// La pista del eco frio: donde la ve, un circulo de trazos violeta sobre la zona; si queda fuera o
// detras, una flecha junto al anillo de giro, como las de los soles. Siempre con su distancia.
void EchoPointer(const Ui& u, const GameSession& g, const Camera& camera, float width, float height) {
    const std::optional<Vec3d> echo = g.EchoPosition();
    if (!echo) return;
    const EchoHint& hint = g.Echo();
    const float s = u.s, cx = width * 0.5f, cy = height * 0.5f, ring = 104.0f * s, margin = 40.0f * s;
    const Vec3d rel = *echo - g.Ship().position;
    const double distance = Length(rel);
    const std::string text = Format("ECO FRÍO  %s%s", hint.exact ? "" : "~", Distance(distance).c_str()) + (hint.exact ? std::string() : "  ±" + Distance(hint.error));
    const ScreenPoint p = camera.WorldToScreen(*echo);
    const bool onScreen = p.visible && p.x > margin && p.x < width - margin && p.y > margin && p.y < height - margin;
    const float pulse = static_cast<float>(std::fmod(u.t * 0.7, 1.0));
    if (onScreen) {
        const float r = (hint.exact ? 12.0f : 22.0f) * s;
        constexpr int kDashes = 12;
        for (int i = 0; i < kDashes; ++i) {
            const float a = static_cast<float>(u.t * 0.4) + kTau * static_cast<float>(i) / kDashes;
            u.Arc(p.x, p.y, r, a, a + kTau / kDashes * 0.55f, kInk, 4.0f * s);
            u.Arc(p.x, p.y, r, a, a + kTau / kDashes * 0.55f, kVoid, 1.6f * s);
        }
        u.d->AddCircle(ImVec2(p.x, p.y), r * (1.0f + pulse * 0.8f), Rgba(204, 132, 255, 0.5f * (1.0f - pulse)), 0, 1.2f * s);
        u.Label(p.x + r + 8.0f * s, p.y - 8.0f * s, 12.5f, kVoid, text);
        u.Mark(Highlight::EchoMarker, p.x - r - 4.0f * s, p.y - r - 4.0f * s, (r + 4.0f * s) * 2.0f, (r + 4.0f * s) * 2.0f);
        return;
    }
    const Vec3f v = camera.ViewRotation().TransformDirection(Vec3f(rel * (1.0 / std::max(distance, 1.0))));
    float a = std::atan2(v.y, v.x);
    if (v.x * v.x + v.y * v.y < 1e-6f) a = kTau * 0.25f;
    const float tx = std::cos(a), ty = std::sin(a);
    const ImVec2 at(cx + tx * ring, cy + ty * ring);
    u.d->AddCircle(at, 6.0f * s, kInk, 0, 4.0f * s);
    u.d->AddCircle(at, 6.0f * s, kVoid, 0, 1.6f * s);
    const ImVec2 tip(cx + tx * (ring + 24.0f * s), cy + ty * (ring + 24.0f * s));
    const ImVec2 l(cx + tx * (ring + 16.0f * s) - ty * 5.5f * s, cy + ty * (ring + 16.0f * s) + tx * 5.5f * s);
    const ImVec2 r(cx + tx * (ring + 16.0f * s) + ty * 5.5f * s, cy + ty * (ring + 16.0f * s) - tx * 5.5f * s);
    u.d->AddTriangleFilled(ImVec2(tip.x + tx * 1.5f * s, tip.y + ty * 1.5f * s), ImVec2(l.x - tx * 1.5f * s, l.y - ty * 1.5f * s), ImVec2(r.x - tx * 1.5f * s, r.y - ty * 1.5f * s), kInk);
    u.d->AddTriangleFilled(tip, l, r, kVoid);
    const float lx = tx >= 0.0f ? at.x + 34.0f * s : at.x - 34.0f * s - u.Width(11.5f, text);
    u.Label(lx, at.y - 7.0f * s, 11.5f, kVoid, text);
    u.Mark(Highlight::EchoMarker, at.x - 10.0f * s, at.y - 10.0f * s, 20.0f * s, 20.0f * s);
}

// ---- Radar manual: siluetas ----------------------------------------------------------------------
// Lo frio al alcance del escaner no sale en el radar ni en la lista: se adivina en pantalla, en su
// sitio, como una sombra con interferencias. De lejos es pequena y casi transparente; de cerca, mas
// grande y nitida. No lleva flecha en el borde: hay que buscarla girando la vista (boton derecho).
// Con el cursor (C) se pincha encima; sin el, cuenta lo que queda en el centro de la pantalla. Un clic
// la enfoca y, al terminar, la sesion la declara punto de interes.

namespace {

std::uint32_t SilhouetteHash(std::uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

// La forma: un casco anguloso y algo torcido, el mismo siempre para cada anomalia. Tiembla un poco,
// como una lectura de sensor que no acaba de cerrarse; cuanto mas nitida, menos tiembla.
void SilhouetteShape(const Ui& u, int id, float cx, float cy, float size, float clarity, ImU32 fill, ImU32 edge) {
    constexpr int kCorners = 9;
    ImVec2 points[kCorners];
    const float wobble = (1.0f - clarity) * 0.22f;
    for (int i = 0; i < kCorners; ++i) {
        const std::uint32_t h = SilhouetteHash(static_cast<std::uint32_t>(id) * 2654435761u + static_cast<std::uint32_t>(i) * 40503u);
        const float base = 0.55f + 0.45f * static_cast<float>(h & 0xffu) / 255.0f;  // unas esquinas salen mas que otras
        const float shake = wobble * std::sin(static_cast<float>(u.t) * (3.0f + static_cast<float>((h >> 8) & 7u)) + static_cast<float>(i));
        const float a = kTau * static_cast<float>(i) / kCorners + static_cast<float>((h >> 12) & 0xffu) / 255.0f * 0.35f;
        const float r = size * (base + shake);
        points[i] = ImVec2(cx + std::cos(a) * r * 1.35f, cy + std::sin(a) * r * 0.75f);  // mas larga que alta, como una estructura
    }
    u.d->AddConvexPolyFilled(points, kCorners, fill);
    u.d->AddPolyline(points, kCorners, edge, ImDrawFlags_Closed, 1.3f * u.s);
    // Dos lineas de interferencia que la cruzan y suben despacio.
    for (int k = 0; k < 2; ++k) {
        const float phase = static_cast<float>(std::fmod(u.t * (0.35 + 0.2 * k) + id * 0.37 + k * 0.5, 1.0));
        const float y = cy - size * 0.8f + phase * size * 1.6f;
        u.d->AddLine(ImVec2(cx - size * 1.5f, y), ImVec2(cx + size * 1.5f, y), WithAlpha(edge, 0.35f), 1.0f * u.s);
    }
}

// Las cuatro esquinas de un recuadro de fijacion, a r del centro.
void FocusCorners(const Ui& u, float cx, float cy, float r, ImU32 color, float thick) {
    const float l = r * 0.45f;
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sy = -1; sy <= 1; sy += 2) {
            const ImVec2 c(cx + sx * r, cy + sy * r);
            u.d->AddLine(c, ImVec2(c.x - sx * l, c.y), color, thick);
            u.d->AddLine(c, ImVec2(c.x, c.y - sy * l), color, thick);
        }
    }
}

}  // namespace

void Silhouettes(const Ui& u, const GameSession& g, const Camera& camera, float width, float height) {
    const float s = u.s, margin = 24.0f * s;
    const bool pointer = u.in.cursor;
    const ImVec2 aim = pointer ? u.Mouse() : ImVec2(width * 0.5f, height * 0.5f);
    const std::vector<Silhouette> shapes = g.Silhouettes();
    // Primero, cual queda mas cerca del raton (o del centro): solo esa responde al clic.
    int chosen = -1;
    float best = 1.0e9f;
    struct Seen {
        const Silhouette* shape;
        ScreenPoint p;
        float size;
    };
    std::vector<Seen> seen;
    for (const Silhouette& k : shapes) {
        const ScreenPoint p = camera.WorldToScreen(k.position);
        if (!p.visible || p.x < margin || p.x > width - margin || p.y < margin || p.y > height - margin) continue;
        const float clarity = static_cast<float>(k.clarity);
        const float size = (7.0f + 19.0f * clarity) * s;
        seen.push_back({&k, p, size});
        const float reach = std::max(size * 1.6f, (pointer ? 16.0f : 28.0f) * s);
        const float dx = p.x - aim.x, dy = p.y - aim.y, d = std::sqrt(dx * dx + dy * dy);
        if (d <= reach && d < best) {
            best = d;
            chosen = k.id;
        }
    }
    bool marked = false;
    for (const Seen& v : seen) {
        const Silhouette& k = *v.shape;
        const float x = v.p.x, y = v.p.y, size = v.size, clarity = static_cast<float>(k.clarity);
        const bool focusing = g.SilhouetteFocusTarget() == k.id;
        const bool hover = chosen == k.id && !focusing;
        // La lectura parpadea; la debil, mas, y se queda gris.
        const float flicker = 0.75f + 0.25f * std::sin(static_cast<float>(u.t) * (k.weak ? 9.0f : 2.3f) + k.id * 1.7f);
        float alpha = (0.16f + 0.5f * clarity) * flicker * (k.weak ? 0.55f : 1.0f);
        if (hover || focusing) alpha = std::max(alpha, 0.75f);
        const ImU32 edge = k.weak ? Rgba(170, 160, 190, alpha) : Rgba(204, 150, 255, alpha);
        SilhouetteShape(u, k.id, x, y, size, clarity, Rgba(12, 6, 20, alpha * 0.8f), edge);
        if (!marked && !k.weak) {
            u.Mark(Highlight::Silhouette, x - size * 1.6f, y - size * 1.2f, size * 3.2f, size * 2.4f);
            marked = true;
        }
        if (focusing) {
            // Fijandose: el recuadro se cierra sobre ella y el anillo se llena.
            const float progress = static_cast<float>(std::clamp(g.SilhouetteFocusProgress(), 0.0, 1.0));
            const float r = size * 1.7f + (1.0f - progress) * 40.0f * s;
            FocusCorners(u, x, y, r, kInk, 4.0f * s);
            FocusCorners(u, x, y, r, kVoid, 1.8f * s);
            u.Arc(x, y, size * 2.2f, -kTau * 0.25f, -kTau * 0.25f + kTau * progress, kInk, 4.0f * s);
            u.Arc(x, y, size * 2.2f, -kTau * 0.25f, -kTau * 0.25f + kTau * progress, kVoid, 1.8f * s);
            u.Label(x + size * 2.2f + 10.0f * s, y - 9.0f * s, 13.0f, kVoid, Format("ENFOCANDO  %d %%", static_cast<int>(progress * 100.0f)));
            u.Label(x + size * 2.2f + 10.0f * s, y + 8.0f * s, 11.0f, kMuted, "~" + Distance(k.distance));
            continue;
        }
        if (!hover) continue;
        FocusCorners(u, x, y, size * 1.8f, kInk, 3.6f * s);
        FocusCorners(u, x, y, size * 1.8f, k.weak ? kMuted : kVoid, 1.5f * s);
        const float tx = x + size * 1.8f + 10.0f * s;
        u.Label(tx, y - 16.0f * s, 12.5f, k.weak ? kMuted : kVoid, "SILUETA  ~" + Distance(k.distance));
        if (k.weak) {
            u.Label(tx, y + 1.0f * s, 11.0f, kMuted, Format("Señal débil: pide escáner de nivel %d", k.needTier));
        } else {
            u.Label(tx, y + 1.0f * s, 11.0f, kText, "Clic: enfocar");
            if (u.in.clicked) u.actions.push_back({HudActionType::FocusSilhouette, k.id});
        }
    }
}

// Al declararse un punto de interes, su marca lo anuncia unos segundos con un anillo que se abre.
void InterestFlash(const Ui& u, const GameSession& g, const Camera& camera, int id, double age) {
    if (id < 0 || age < 0.0 || age > 3.0) return;
    for (const Anomaly& a : g.Anomalies()) {
        if (a.id != id) continue;
        const ScreenPoint p = camera.WorldToScreen(g.AnomalyPosition(a));
        if (!p.visible) return;
        const float s = u.s, fade = static_cast<float>(1.0 - age / 3.0);
        const float grow = static_cast<float>(std::min(age / 0.6, 1.0));
        u.d->AddCircle(ImVec2(p.x, p.y), (14.0f + 46.0f * grow) * s, Rgba(204, 150, 255, 0.8f * fade * (1.0f - grow * 0.6f)), 0, 2.0f * s);
        u.Center(p.x, p.y - 44.0f * s, 15.0f, WithAlpha(kYellow, fade), "PUNTO DE INTERÉS");
        u.Center(p.x, p.y + 30.0f * s, 11.5f, WithAlpha(kText, fade), a.name);
        return;
    }
}

// El holograma: una esfera vista desde la nave. El centro es hacia donde mira la camara; lo de
// delante se pinta lleno y lo de detras hueco y apagado. La rejilla es la del plano del sistema,
// asi que gira cuando gira la nave. Abajo, el proyector que lo emite.
void SunHologram(const Ui& u, const GameSession& g, const Camera& camera, float x, float y, float w, float h) {
    const std::vector<SunSight> suns = SunSights(g, camera);
    if (suns.empty()) return;
    const float s = u.s, t = static_cast<float>(u.t);
    const int count = static_cast<int>(suns.size());
    const std::string code = count == 1 ? "1 ESTRELLA" : Format("%d ESTRELLAS", count);
    if (u.Folded(HudPanel::Suns)) {
        u.Panel(x, y + h - kFoldedHeight * s, w, kFoldedHeight * s, "SOLES", code.c_str(), static_cast<int>(HudPanel::Suns));
        return;
    }
    u.Panel(x, y, w, h, "SOLES", code.c_str(), static_cast<int>(HudPanel::Suns));

    const bool list = w >= 250.0f * s;
    const float radius = std::min((h - 62.0f * s) * 0.5f, (list ? w * 0.5f : w) * 0.5f - 18.0f * s);
    const float cx = x + (list ? 18.0f * s + radius : w * 0.5f), cy = y + 34.0f * s + radius;
    const float flicker = 0.88f + 0.12f * std::sin(t * 17.0f) * std::sin(t * 5.3f);
    const auto holo = [&](float a) { return Rgba(70, 232, 255, a * flicker); };
    const Mat4f view = camera.ViewRotation();
    const auto project = [&](const Vec3f& v) { return ImVec2(cx + v.x * radius, cy + v.y * radius); };

    // Proyector: un disco bajo la esfera y la luz que sube hasta ella.
    const float py = cy + radius + 14.0f * s;
    u.d->AddTriangleFilled(ImVec2(cx - radius * 0.35f, py), ImVec2(cx + radius * 0.35f, py), ImVec2(cx, cy), Rgba(70, 232, 255, 0.05f));
    u.d->AddEllipseFilled(ImVec2(cx, py), ImVec2(radius * 0.38f, 4.0f * s), Rgba(70, 232, 255, 0.35f));
    u.d->AddEllipse(ImVec2(cx, py), ImVec2(radius * 0.55f, 6.0f * s), holo(0.45f), 0.0f, 32, 1.0f * s);
    u.d->AddCircleFilled(ImVec2(cx, cy), radius, Rgba(0, 20, 34, 0.55f), 64);

    // Rejilla: paralelos y meridianos del plano del sistema (el arriba es +y).
    const auto gridLine = [&](auto point, int steps, float alpha) {
        ImVec2 last{};
        bool lastFront = false;
        for (int i = 0; i <= steps; ++i) {
            const Vec3f v = view.TransformDirection(point(kTau * static_cast<float>(i) / static_cast<float>(steps)));
            const ImVec2 p = project(v);
            const bool front = v.z >= 0.0f;
            if (i > 0) u.d->AddLine(last, p, holo(front && lastFront ? alpha : alpha * 0.28f), (front && lastFront ? 1.1f : 0.8f) * s);
            last = p;
            lastFront = front;
        }
    };
    for (int k = -2; k <= 2; ++k) {
        const float lat = static_cast<float>(k) * 0.52f, c = std::cos(lat), sn = std::sin(lat);
        gridLine([&](float a) { return Vec3f{c * std::cos(a), sn, c * std::sin(a)}; }, 48, k == 0 ? 0.75f : 0.32f);
    }
    for (int m = 0; m < 6; ++m) {
        const float lon = kTau * static_cast<float>(m) / 12.0f, c = std::cos(lon), sn = std::sin(lon);
        gridLine([&](float a) { return Vec3f{c * std::cos(a), std::sin(a), sn * std::cos(a)}; }, 48, 0.30f);
    }
    u.d->AddCircle(ImVec2(cx, cy), radius, holo(0.8f), 64, 1.4f * s);
    // Polo de arriba del sistema, para saber donde esta el techo.
    const Vec3f pole = view.TransformDirection(Vec3f{0.0f, 1.0f, 0.0f});
    if (pole.z >= 0.0f) u.Center(project(pole).x, project(pole).y - 7.0f * s, 10.0f, holo(0.7f), "N");

    // La proa: el centro.
    u.d->AddLine(ImVec2(cx - 7.0f * s, cy), ImVec2(cx - 3.0f * s, cy), holo(0.9f), 1.2f * s);
    u.d->AddLine(ImVec2(cx + 3.0f * s, cy), ImVec2(cx + 7.0f * s, cy), holo(0.9f), 1.2f * s);
    u.d->AddLine(ImVec2(cx, cy - 7.0f * s), ImVec2(cx, cy - 3.0f * s), holo(0.9f), 1.2f * s);
    u.d->AddLine(ImVec2(cx, cy + 3.0f * s), ImVec2(cx, cy + 7.0f * s), holo(0.9f), 1.2f * s);

    // Los soles, primero los de detras.
    std::vector<const SunSight*> order;
    for (const SunSight& sun : suns) order.push_back(&sun);
    std::sort(order.begin(), order.end(), [](const SunSight* a, const SunSight* b) { return a->view.z < b->view.z; });
    for (const SunSight* sun : order) {
        const ImVec2 at = project(sun->view);
        const bool behind = sun->view.z < 0.0f;
        if (behind) {
            for (float k = 0.0f; k < 1.0f; k += 0.16f) u.d->AddLine(ImVec2(cx + (at.x - cx) * k, cy + (at.y - cy) * k), ImVec2(cx + (at.x - cx) * (k + 0.08f), cy + (at.y - cy) * (k + 0.08f)), holo(0.45f), 1.0f * s);
        } else {
            u.d->AddLine(ImVec2(cx, cy), at, holo(0.7f), 1.2f * s);
            u.d->AddCircleFilled(at, 11.0f * s, (sun->color & 0x00FFFFFFu) | (40u << 24));
        }
        SunGlyph(u, at, (behind ? 4.0f : 5.5f) * s, sun->color, behind, t * 0.6f);
    }

    // Lineas de barrido del holograma y una franja que sube.
    for (float line = cy - radius; line < cy + radius; line += 3.0f * s) u.d->AddLine(ImVec2(cx - radius, line), ImVec2(cx + radius, line), Rgba(0, 12, 28, 0.18f));
    const float band = cy + radius - std::fmod(t * 0.5f, 1.0f) * radius * 2.0f;
    const float half = std::sqrt(std::max(radius * radius - (band - cy) * (band - cy), 0.0f));
    u.d->AddLine(ImVec2(cx - half, band), ImVec2(cx + half, band), holo(0.35f), 2.0f * s);

    if (!list) return;
    float ly = y + 36.0f * s;
    const float lx = cx + radius + 18.0f * s;
    for (const SunSight& sun : suns) {
        if (ly > y + h - 46.0f * s) break;
        u.d->AddCircleFilled(ImVec2(lx + 5.0f * s, ly + 8.0f * s), 4.5f * s, sun.color);
        u.Label(lx + 15.0f * s, ly, 12.5f, kText, sun.name);
        u.Label(lx + 15.0f * s, ly + 16.0f * s, 11.5f, kSignal, Distance(sun.distance));
        u.Label(lx + 15.0f * s, ly + 31.0f * s, 11.0f, kMuted, Bearing(sun));
        ly += 52.0f * s;
    }
}

// Ruta y orbita, en el lateral; la alarma, en el centro, por debajo del punto de mira.
void FlightStatus(const Ui& u, const GameSession& g, float width, float x, float top) {
    const float s = u.s;
    float y = top;
    const ShipState& ship = g.Ship();
    const RouteReport route = g.Route();
    if (route.phase != RoutePhase::None) {
        static const char* const names[] = {"", "Orientando", "En crucero", "Rodeando", "Frenando"};
        u.Label(x, y, 14.0f, kYellow, Format("RUTA A %s", route.target.c_str()));
        y += 18.0f * s;
        const std::string left = route.seconds > 0.0 && route.seconds < 3600.0 ? Format("   %.0f s", route.seconds) : std::string();
        u.Label(x, y, 12.5f, kText, Format("%s   %s%s", names[static_cast<int>(route.phase)], Distance(route.distance).c_str(), left.c_str()));
        y += 20.0f * s;
    }
    const OrbitReport orbit = g.OrbitNow();
    if (orbit.valid && ship.warpSpeed <= 0.0 && ship.speed >= 1.0) {
        if (orbit.locked) {
            u.Label(x, y, 14.0f, kNeutral, Format("ÓRBITA DE %s", orbit.body.c_str()));
            y += 18.0f * s;
            if (orbit.period > 0.0) u.Label(x, y, 12.5f, kText, Format("Altura %s   vuelta %.1f h", Distance(orbit.periapsis).c_str(), orbit.period / 3600.0));
        } else if (orbit.escaping) {
            u.Label(x, y, 13.0f, kMuted, Format("Saliendo de %s", orbit.body.c_str()));
        } else {
            u.Label(x, y, 13.0f, kText, Format("Trayectoria en %s", orbit.body.c_str()));
            y += 18.0f * s;
            u.Label(x, y, 12.5f, orbit.periapsis < 0.0 ? kOrange : kText, orbit.periapsis < 0.0 ? Format("Cae a la superficie   máx %s", Distance(orbit.apoapsis).c_str()) : Format("Mín %s   máx %s", Distance(orbit.periapsis).c_str(), Distance(orbit.apoapsis).c_str()));
        }
        y += 20.0f * s;
    }
    if (ship.holding && ship.speed < 1.0 && !g.Orbiting() && !g.Autopilot()) {
        u.Label(x, y, 12.5f, kMuted, "Manteniendo posición");
        y += 18.0f * s;
    }
    if (g.TimeFocus() < 0.9) u.Label(x, y, 12.5f, kOrange, Format("Tiempo reducido: x%.0f", g.TimeFocus() * 60.0));

    if (const std::optional<CollisionWarning> warning = g.Warning()) {
        const float blink = 0.6f + 0.4f * static_cast<float>(std::sin(u.t * 9.0));
        u.Center(width * 0.5f, 212.0f * s, 17.0f, Rgba(255, 58, 40, blink), Format("%s: %s EN %.0f s", warning->heat ? "CALOR LETAL" : "RUMBO DE COLISIÓN", warning->name.c_str(), warning->seconds));
    }
}

// ---- Hologramas (estilo Blame!) ---------------------------------------------------------------
// Primitivas de lineas y letras con halo. Cada holograma es una funcion que las combina; para
// anadir otro basta con componer Line / Dashed / Brackets / Ring / Tag / Scale en una funcion nueva
// y llamarla desde Prepare. Todo se dibuja en el color de acento del tema y parpadea un poco.
namespace holo {

// 1 casi siempre; un parpadeo suave y, de vez en cuando, un corte breve de la senal.
float Flicker(double t, std::uint32_t seed) {
    const float wave = 0.9f + 0.1f * static_cast<float>(std::sin(t * 7.0 + seed));
    const bool cut = GlitchUnit(seed, static_cast<std::uint32_t>(t * 11.0)) < 0.03f;
    return cut ? 0.35f : wave;
}

void Line(const Ui& u, ImVec2 a, ImVec2 b, ImU32 c, float thick = 1.0f) { u.GlowLine(a, b, c, thick, 0.8f); }

// Linea de trazos, con un punto brillante al final.
void Dashed(const Ui& u, ImVec2 a, ImVec2 b, ImU32 c, float dash = 6.0f, float gap = 5.0f) {
    const float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
    if (len < 1.0f) return;
    const float ux = dx / len, uy = dy / len, step = (dash + gap) * u.s;
    for (float k = 0.0f; k < len; k += step) {
        const float e = std::min(k + dash * u.s, len);
        u.d->AddLine(ImVec2(a.x + ux * k, a.y + uy * k), ImVec2(a.x + ux * e, a.y + uy * e), c, 1.0f);
    }
}

// Las cuatro esquinas de un recuadro de seleccion.
void Brackets(const Ui& u, ImVec2 c, float half, float arm, ImU32 color) {
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sy = -1; sy <= 1; sy += 2) {
            const ImVec2 k(c.x + half * static_cast<float>(sx), c.y + half * static_cast<float>(sy));
            Line(u, k, ImVec2(k.x - arm * static_cast<float>(sx), k.y), color);
            Line(u, k, ImVec2(k.x, k.y - arm * static_cast<float>(sy)), color);
        }
}

// Anillo graduado: circulo fino, marcas (cada cinco, mas largas) y un arco brillante que gira.
void Ring(const Ui& u, ImVec2 c, float r, ImU32 color, int ticks, float spin, float arcSpan = 1.2f) {
    u.d->AddCircle(c, r, WithAlpha(color, 0.55f), 64, 1.2f * u.s);
    for (int i = 0; i < ticks; ++i) {
        const float a = spin * 0.3f + 6.2831853f * static_cast<float>(i) / static_cast<float>(ticks);
        const float len = (i % 5 == 0 ? 7.0f : 3.5f) * u.s;
        const float ca = std::cos(a), sa = std::sin(a);
        u.d->AddLine(ImVec2(c.x + ca * r, c.y + sa * r), ImVec2(c.x + ca * (r + len), c.y + sa * (r + len)), WithAlpha(color, i % 5 == 0 ? 0.8f : 0.4f), 1.0f);
    }
    u.d->PathClear();
    u.d->PathArcTo(c, r, spin, spin + arcSpan, 24);
    u.d->PathStroke(WithAlpha(color, 0.25f), 0, 5.0f * u.s);
    u.d->PathArcTo(c, r, spin, spin + arcSpan, 24);
    u.d->PathStroke(color, 0, 1.6f * u.s);
}

// Regla con marcas: de a hacia b, una marca larga cada five.
void Scale(const Ui& u, ImVec2 a, ImVec2 b, ImU32 color, int ticks) {
    const float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
    if (len < 1.0f) return;
    const float nx = -dy / len, ny = dx / len;
    u.d->AddLine(a, b, WithAlpha(color, 0.5f), 1.0f);
    for (int i = 0; i <= ticks; ++i) {
        const float k = static_cast<float>(i) / static_cast<float>(ticks), l = (i % 5 == 0 ? 5.0f : 2.5f) * u.s;
        const ImVec2 p(a.x + dx * k, a.y + dy * k);
        u.d->AddLine(p, ImVec2(p.x + nx * l, p.y + ny * l), WithAlpha(color, 0.7f), 1.0f);
    }
}

struct TagLine {
    std::string text;
    ImU32 color;
    float size = 12.5f;
    ImFont* font = nullptr;
};

// Etiqueta con linea de llamada: sale de from en diagonal, se hace horizontal y lleva debajo y
// encima las lineas de texto. side = +1 hacia la derecha, -1 hacia la izquierda.
void Tag(const Ui& u, ImVec2 from, float side, const std::vector<TagLine>& lines, ImU32 color, float rise = -1.0f) {
    const float s = u.s;
    float width = 0.0f;
    for (const TagLine& l : lines) width = std::max(width, u.WidthIn(l.font ? l.font : u.text, l.size, l.text));
    const ImVec2 elbow(from.x + side * 26.0f * s, from.y + rise * 26.0f * s);
    const ImVec2 end(elbow.x + side * (width + 16.0f * s), elbow.y);
    Line(u, from, elbow, color);
    Line(u, elbow, end, color);
    u.d->AddCircleFilled(end, 2.2f * s, color);
    float y = elbow.y + 5.0f * s;
    const float x = side > 0.0f ? elbow.x + 8.0f * s : end.x + 8.0f * s;
    for (const TagLine& l : lines) {
        u.LabelIn(l.font ? l.font : u.text, x, y, l.size, l.color, l.text);
        y += (l.size + 3.5f) * s;
    }
}

// Rumbo y elevacion de un punto del mundo vistos desde la camara, en grados.
void Bearing(const Camera& camera, const Vec3d& world, float& azimuth, float& elevation) {
    const Vec3f v = camera.ToViewSpace(world);
    azimuth = std::atan2(v.x, v.z) * 57.29578f;
    elevation = -std::atan2(v.y, std::sqrt(v.x * v.x + v.z * v.z)) * 57.29578f;
}

// El contacto elegido: recuadro, anillo graduado, lineas de mira y etiqueta con sus datos.
void Selection(const Ui& u, const Camera& camera, const Contact& k, ImVec2 p, ImU32 color, ImFont* font) {
    const float s = u.s;
    const float f = Flicker(u.t, GlitchSeed(k.name.c_str()));
    const ImU32 c = WithAlpha(color, f);
    const float r = 15.0f * s, ringR = 30.0f * s;
    Brackets(u, p, r, 6.0f * s, c);
    Ring(u, p, ringR, c, 40, static_cast<float>(u.t) * 0.9f);
    Dashed(u, ImVec2(p.x - ringR - 90.0f * s, p.y), ImVec2(p.x - ringR - 10.0f * s, p.y), WithAlpha(c, 0.5f));
    Dashed(u, ImVec2(p.x + ringR + 10.0f * s, p.y), ImVec2(p.x + ringR + 90.0f * s, p.y), WithAlpha(c, 0.5f));
    Dashed(u, ImVec2(p.x, p.y + ringR + 10.0f * s), ImVec2(p.x, p.y + ringR + 60.0f * s), WithAlpha(c, 0.5f));

    float az = 0.0f, el = 0.0f;
    Bearing(camera, k.position, az, el);
    const float side = p.x > ImGui::GetIO().DisplaySize.x - 280.0f * s ? -1.0f : 1.0f;
    const float rise = p.y < 170.0f * s ? 1.0f : -1.0f;  // si el contacto esta arriba del todo, la etiqueta baja
    const ImVec2 from(p.x + side * ringR * 0.7f, p.y + rise * ringR * 0.7f);  // sale del anillo en diagonal
    std::vector<TagLine> lines;
    lines.push_back({k.name, c, 14.0f, font});
    lines.push_back({Format("DIST  %s", Distance(k.distance).c_str()), WithAlpha(kText, f), 11.5f, nullptr});
    lines.push_back({Format("AZ %+06.1f   EL %+05.1f", az, el), WithAlpha(kMuted, f), 11.0f, nullptr});
    lines.push_back({Format("ID %04X-%04X", GlitchHash(GlitchSeed(k.name.c_str()), 1u) & 0xFFFFu, GlitchHash(static_cast<std::uint32_t>(k.distance), 7u) & 0xFFFFu), WithAlpha(kMuted, 0.7f * f), 10.5f, nullptr});
    Tag(u, from, side, lines, c, rise);
}

// La posicion y orientacion de la camara: anillo de rumbo, plano del mundo proyectado como
// alambre, ejes y lecturas de coordenadas. Es un holograma que gira con la nave.
void CameraGizmo(const Ui& u, const Camera& camera, float width, float height, float textX, float textY) {
    const float s = u.s;
    const ImU32 col = WithAlpha(kAmber, Flicker(u.t, 77u));
    const Vec3f fwd = camera.Forward();
    const float heading = std::atan2(fwd.x, fwd.z);
    const float incl = std::asin(std::clamp(fwd.y, -1.0f, 1.0f));
    const float deg = 57.29578f;
    const Vec3d eye = camera.Position();

    // Una direccion del mundo, proyectada en la pantalla real (el punto esta "en el infinito").
    struct P { ImVec2 at; bool ok; };
    auto project = [&](float azimuth, float elevation) {
        const float ce = std::cos(elevation);
        const Vec3d d(ce * std::sin(azimuth), std::sin(elevation), ce * std::cos(azimuth));
        const ScreenPoint p = camera.WorldToScreen(eye + d * 1.0e7);
        return P{ImVec2(p.x, p.y), p.visible && std::fabs(p.x - width * 0.5f) < width && std::fabs(p.y - height * 0.5f) < height};
    };
    // Una curva de elevacion constante, a trazos si dashed. Se corta donde sale de la pantalla.
    auto curve = [&](float elevation, ImU32 color, float thick, bool dashed) {
        P prev{};
        for (int i = 0; i <= 180; ++i) {
            const P q = project(6.2831853f * static_cast<float>(i) / 180.0f, elevation);
            const bool jump = prev.ok && q.ok && std::fabs(prev.at.x - q.at.x) + std::fabs(prev.at.y - q.at.y) > 0.4f * width;
            if (i > 0 && prev.ok && q.ok && !jump && (!dashed || i % 3 != 0)) u.d->AddLine(prev.at, q.at, color, thick);
            prev = q;
        }
    };

    // Horizonte: la circunferencia del plano del mundo, que cruza media pantalla, con su regla de rumbo.
    curve(0.0f, WithAlpha(col, 0.22f), 6.0f * s, false);
    curve(0.0f, WithAlpha(col, 0.7f), 1.2f * s, false);
    for (int e = -60; e <= 60; e += 30) {
        if (e != 0) curve(static_cast<float>(e) / deg, WithAlpha(col, 0.28f), 1.0f, true);
    }
    static const char* const cardinal[4] = {"N", "E", "S", "O"};
    for (int a = 0; a < 360; a += 5) {
        const float az = static_cast<float>(a) / deg;
        const bool major = a % 30 == 0;
        const P base = project(az, 0.0f), tip = project(az, (major ? 2.4f : 1.2f) / deg);
        if (!base.ok || !tip.ok || base.at.x < width * 0.28f || base.at.x > width * 0.72f) continue;  // la regla solo en el centro, sin pisar las ventanas
        u.d->AddLine(base.at, tip.at, WithAlpha(col, major ? 0.85f : 0.45f), 1.0f);
        if (major) {
            const P below = project(az, -3.6f / deg);
            if (below.ok) u.Center(below.at.x, below.at.y - 6.0f * s, 11.0f, a % 90 == 0 ? kYellow : kMuted, a % 90 == 0 ? cardinal[a / 90] : Format("%d", a));
        }
    }
    // Escalera de inclinacion: la altura de cada paralelo, justo delante de la camara.
    for (int e = -60; e <= 60; e += 30) {
        if (e == 0) continue;
        const P at = project(heading, static_cast<float>(e) / deg);
        if (at.ok && at.at.x > width * 0.28f && at.at.x < width * 0.72f && at.at.y > height * 0.12f && at.at.y < height * 0.66f) u.Center(at.at.x, at.at.y - 14.0f * s, 11.0f, WithAlpha(kMuted, 0.9f), Format("%+d", e));
    }

    // Lecturas, discretas, junto al centro.
    float hdg = heading * deg;
    if (hdg < 0.0f) hdg += 360.0f;
    u.Label(textX, textY, 12.5f, WithAlpha(kYellow, 0.95f), Format("CAM  RUMBO %05.1f   INCL %+05.1f", hdg, incl * deg));
    u.Label(textX, textY + 17.0f * s, 10.5f, kMuted, Format("X %+.3e   Y %+.3e   Z %+.3e  km", eye.x, eye.y, eye.z));
}

}  // namespace holo

void Markers(const Ui& u, const GameSession& g, const Camera& camera, const TargetRef* target) {
    const float s = u.s;
    for (const Contact& k : g.Contacts()) {
        const ScreenPoint p = camera.WorldToScreen(k.position);
        if (!p.visible) continue;
        const bool selected = target && k.target == *target;
        const ImU32 color = selected ? kYellow : ContactColor(k);
        const float r = (selected ? 14.0f : 6.0f) * s;
        if (selected) {
            holo::Selection(u, camera, k, ImVec2(p.x, p.y), color, NameFont(u, k));
        } else {
            u.d->AddQuad(ImVec2(p.x, p.y - r), ImVec2(p.x + r, p.y), ImVec2(p.x, p.y + r), ImVec2(p.x - r, p.y), kInk, 3.2f * s);
            u.d->AddQuad(ImVec2(p.x, p.y - r), ImVec2(p.x + r, p.y), ImVec2(p.x, p.y + r), ImVec2(p.x - r, p.y), color, 1.4f * s);
        }
        if (!selected && k.distance < 2.0e7) u.LabelIn(NameFont(u, k), p.x + r + 6.0f * s, p.y - 8.0f * s, 12.5f, color, Format("%s  %s", k.name.c_str(), Distance(k.distance).c_str()));
    }

    // Cada proyectil cercano lleva su marca: rojo si viene a por ti, amarillo si es tuyo.
    for (const Projectile& shot : g.Projectiles()) {
        const double away = Length(shot.position - g.Ship().position);
        if (away > 1.0e6) continue;
        const ScreenPoint p = camera.WorldToScreen(shot.position);
        if (!p.visible) continue;
        const ImU32 color = shot.team != 0 ? kHostile : kYellow;
        const float r = (shot.guided ? 4.0f : 2.5f) * s;
        u.d->AddQuad(ImVec2(p.x, p.y - r), ImVec2(p.x + r, p.y), ImVec2(p.x, p.y + r), ImVec2(p.x - r, p.y), color, 1.2f);
    }

    // Adonde debe mirar el casco para que el canon espinal acierte.
    if (Attackable(g, target)) {
        if (const std::optional<FiringSolution> solution = g.Solution(*target, WeaponKind::Spinal)) {
            const ScreenPoint p = camera.WorldToScreen(g.Ship().position + solution->direction * Length(solution->impact - g.Ship().position));
            if (p.visible) {
                const float r = 5.0f * s;
                u.d->AddQuad(ImVec2(p.x, p.y - r), ImVec2(p.x + r, p.y), ImVec2(p.x, p.y + r), ImVec2(p.x - r, p.y), kNeutral, 1.4f);
                u.d->AddLine(ImVec2(p.x - r * 2.0f, p.y), ImVec2(p.x - r, p.y), kNeutral, 1.2f);
                u.d->AddLine(ImVec2(p.x + r, p.y), ImVec2(p.x + r * 2.0f, p.y), kNeutral, 1.2f);
            }
        }
    }
}

// ---- Menu de sistemas ------------------------------------------------------------------------


ImU32 BodyColor(const astro::BodyData& b) {
    const astro::Materials& m = b.materials;
    if (m.gas > 0.3) return Rgba(222, 190, 140);
    if (m.ices > 0.3) return Rgba(170, 220, 250);
    if (m.water > 0.3) return Rgba(70, 130, 220);
    if (m.iron > 0.4) return Rgba(180, 130, 100);
    return Rgba(170, 150, 130);
}

// Respecto a la estrella. Una luna va con su planeta.
Vec3d BodyPoint(const astro::StarSystemData& system, int index, double time) {
    const astro::BodyData& b = system.bodies[static_cast<std::size_t>(index)];
    Vec3d at = OrbitPosition(MakeOrbit(kNoNode, b.orbit), time);
    if (b.parent >= 0) at += BodyPoint(system, b.parent, time);
    return at;
}

// Una camara simple sobre el lienzo: gira alrededor del pivote y proyecta en perspectiva real.
struct AtlasCamera {
    Vec3d pivot;
    double distance, focal, cy, sy, cp, sp;
    float x, y;

    struct Point {
        ImVec2 at;
        float scale = 0;    // pixeles por km aqui
        double depth = 0;
        bool front = false;
    };

    Point Project(const Vec3d& world) const {
        const Vec3d r = world - pivot;
        const double x1 = r.x * cy - r.z * sy, z1 = r.x * sy + r.z * cy;
        const double y1 = r.y * cp - z1 * sp, z2 = r.y * sp + z1 * cp;
        const double depth = distance + z2;
        Point p;
        p.depth = depth;
        p.front = depth > distance * 0.02;
        const double scale = focal / std::max(depth, distance * 0.02);
        p.scale = static_cast<float>(scale);
        p.at = ImVec2(x + static_cast<float>(x1 * scale), y - static_cast<float>(y1 * scale));
        return p;
    }
};

void DrawRing(const Ui& u, const AtlasCamera& camera, const KeplerOrbit& orbit, const Vec3d& center, ImU32 color, float thick) {
    constexpr int kPoints = 180;
    AtlasCamera::Point last = camera.Project(center + OrbitPositionFromEccentric(orbit, 0.0));
    for (int i = 1; i <= kPoints; ++i) {
        const AtlasCamera::Point now = camera.Project(center + OrbitPositionFromEccentric(orbit, kPi * 2.0 * i / kPoints));
        if (last.front && now.front) u.d->AddLine(last.at, now.at, color, thick);
        last = now;
    }
}

void DrawGlobe(const Ui& u, const ImVec2& at, float radius, ImU32 color, const ImVec2& light) {
    u.d->AddCircleFilled(at, radius, IM_COL32_BLACK);
    if (radius < 4.0f) {
        u.d->AddCircleFilled(at, radius, color);
        return;
    }
    // Del lado de la sombra al de la luz, en capas.
    constexpr int kLayers = 10;
    for (int i = 0; i < kLayers; ++i) {
        const float t = static_cast<float>(i) / kLayers;
        const ImU32 layer = (color & 0x00FFFFFFu) | (static_cast<ImU32>(90.0f + 165.0f * t) << 24);
        u.d->AddCircleFilled(ImVec2(at.x + light.x * radius * t * 0.45f, at.y + light.y * radius * t * 0.45f), radius * (1.0f - t * 0.55f), layer, 48);
    }
}

const AtlasRow* FindRow(const std::vector<AtlasRow>& rows, const TargetRef& target) {
    for (const AtlasRow& row : rows)
        if (row.target == target) return &row;
    return nullptr;
}

// El sistema entero a escala real, con sus orbitas inclinadas y excentricas. Lo que se ve minusculo
// se ve minusculo: la rueda acerca hacia lo elegido.
void AtlasSystemView(const Ui& u, const GameSession& g, const AtlasView& a, const AtlasLayout& l, const std::vector<AtlasRow>& rows) {
    const float s = u.s;
    const astro::StarSystemData& system = *g.GetWorld().systems[static_cast<std::size_t>(a.system)];
    const double time = g.SimTime();
    const auto skip = [](const astro::BodyData& p) { return p.destroyed || p.kind == astro::PlanetClass::Comet || p.kind == astro::PlanetClass::Asteroid; };

    double outer = system.star.snowLine;
    for (const astro::BodyData& p : system.bodies)
        if (p.parent < 0 && !skip(p)) outer = std::max(outer, p.orbit.semiMajorAxis * (1.0 + p.orbit.eccentricity));
    const bool planetChosen = a.selected.kind == Kind::Planet && a.selected.system == a.system && static_cast<std::size_t>(a.selected.index) < system.bodies.size();

    AtlasCamera camera;
    camera.pivot = planetChosen ? BodyPoint(system, a.selected.index, time) : Vec3d{};
    // La rueda cambia el enfoque, no la distancia: acercar la camara deformaba las orbitas al pasar entre ellas.
    camera.distance = outer * 2.8;
    camera.focal = static_cast<double>(std::min(l.viewW, l.viewH)) * 1.1 * a.zoom;
    camera.cy = std::cos(a.yaw);
    camera.sy = std::sin(a.yaw);
    camera.cp = std::cos(a.pitch);
    camera.sp = std::sin(a.pitch);
    camera.x = l.viewX + l.viewW * 0.5f;
    camera.y = l.viewY + l.viewH * 0.5f;

    u.d->PushClipRect(ImVec2(l.viewX, l.viewY), ImVec2(l.viewX + l.viewW, l.viewY + l.viewH), true);
    for (const astro::BeltData& belt : system.belts) {
        for (const double radius : {belt.inner, belt.outer}) {
            OrbitalElements e;
            e.semiMajorAxis = radius;
            DrawRing(u, camera, MakeOrbit(kNoNode, e), Vec3d{}, Rgba(255, 170, 40, 0.14f), 1.0f);
        }
    }

    struct Dot {
        int index;       // -1 = la estrella
        AtlasCamera::Point p;
        float radius;
    };
    std::vector<Dot> dots;
    const AtlasCamera::Point sun = camera.Project(Vec3d{});
    dots.push_back({-1, sun, std::max(5.0f * s, static_cast<float>(system.star.radius) * sun.scale)});
    for (int b = 0; b < static_cast<int>(system.bodies.size()); ++b) {
        const astro::BodyData& p = system.bodies[static_cast<std::size_t>(b)];
        if (skip(p)) continue;
        const Vec3d center = p.parent >= 0 ? BodyPoint(system, p.parent, time) : Vec3d{};
        const AtlasCamera::Point host = camera.Project(center);
        // Una luna solo aparece cuando su orbita se distingue de su planeta.
        if (p.parent >= 0 && static_cast<float>(p.orbit.semiMajorAxis) * host.scale < 7.0f) continue;
        const bool chosen = planetChosen && a.selected.index == b;
        DrawRing(u, camera, MakeOrbit(kNoNode, p.orbit), center, chosen ? kYellow : Rgba(255, 170, 40, p.parent >= 0 ? 0.24f : 0.42f), (chosen ? 1.6f : 1.0f) * s);
        const AtlasCamera::Point at = camera.Project(BodyPoint(system, b, time));
        if (at.front) dots.push_back({b, at, std::max((p.parent >= 0 ? 2.0f : 3.0f) * s, static_cast<float>(p.radius) * at.scale)});
    }
    std::sort(dots.begin(), dots.end(), [](const Dot& x, const Dot& y) { return x.p.depth > y.p.depth; });

    const bool inside = u.Hover(l.viewX, l.viewY, l.viewW, l.viewH);
    const Dot* hovered = nullptr;
    float closest = 1.0e9f;
    for (const Dot& d : dots) {
        const ImVec2 toSun(sun.at.x - d.p.at.x, sun.at.y - d.p.at.y);
        const float reach = std::max(std::sqrt(toSun.x * toSun.x + toSun.y * toSun.y), 1.0f);
        if (d.index < 0) {
            const Vec3f c = astro::BlackbodyColor(system.star.temperature);
            const ImU32 color = Rgba(static_cast<int>(c.x * 255.0f), static_cast<int>(c.y * 255.0f), static_cast<int>(c.z * 255.0f));
            u.d->AddCircleFilled(d.p.at, std::min(d.radius * 1.5f, l.viewW), (color & 0x00FFFFFFu) | 0x30000000u, 48);
            u.d->AddCircleFilled(d.p.at, std::min(d.radius, l.viewW), color, 48);
        } else {
            DrawGlobe(u, d.p.at, std::min(d.radius, l.viewW), BodyColor(system.bodies[static_cast<std::size_t>(d.index)]), ImVec2(toSun.x / reach, toSun.y / reach));
        }
        const float dx = u.in.mouseX - d.p.at.x, dy = u.in.mouseY - d.p.at.y, away = std::sqrt(dx * dx + dy * dy) - d.radius;
        if (inside && away < 9.0f * s && away < closest) {
            closest = away;
            hovered = &d;
        }
    }
    const auto label = [&](const Dot& d, ImU32 color) {
        const TargetRef t = d.index < 0 ? TargetRef{Kind::Star, a.system, 0} : TargetRef{Kind::Planet, a.system, d.index};
        const AtlasRow* row = FindRow(rows, t);
        if (row) u.Label(d.p.at.x + d.radius + 8.0f * s, d.p.at.y - 8.0f * s, 12.5f, color, row->name);
    };
    for (const Dot& d : dots) {
        const bool chosen = d.index < 0 ? a.selected.kind == Kind::Star && a.selected.system == a.system : planetChosen && a.selected.index == d.index;
        if (chosen) {
            u.d->AddCircle(d.p.at, d.radius + 6.0f * s, kYellow, 32, 1.4f * s);
            label(d, kYellow);
        }
    }
    // Lo que hay en el sistema aparte de los astros: lo visto, y la propia nave si esta aqui.
    const World& world = g.GetWorld();
    const Vec3d center = world.scene.WorldPosition(world.sectors[static_cast<std::size_t>(a.system)]);
    for (const Anomaly& other : g.Anomalies()) {
        if (other.system != a.system || !(other.discovered || other.revealed)) continue;
        const AtlasCamera::Point p = camera.Project(other.offset);
        if (!p.front) continue;
        const float r = 3.5f * s;
        const ImU32 color = other.kind == AnomalyKind::Derelict ? kVoid : other.stance == Stance::Hostile ? kHostile : kNeutral;
        u.d->AddQuad(ImVec2(p.at.x, p.at.y - r), ImVec2(p.at.x + r, p.at.y), ImVec2(p.at.x, p.at.y + r), ImVec2(p.at.x - r, p.at.y), color, 1.2f);
    }
    if (g.NearestSystem() == a.system) {
        const AtlasCamera::Point p = camera.Project(g.Ship().position - center);
        if (p.front) {
            const float r = 5.0f * s;
            u.d->AddTriangleFilled(ImVec2(p.at.x, p.at.y - r), ImVec2(p.at.x - r * 0.8f, p.at.y + r * 0.7f), ImVec2(p.at.x + r * 0.8f, p.at.y + r * 0.7f), kYellow);
            u.Label(p.at.x + r + 4.0f * s, p.at.y - 7.0f * s, 11.5f, kYellow, "TÚ");
        }
    }
    if (hovered) {
        label(*hovered, kText);
        if (u.in.clicked) {
            if (hovered->index < 0) u.actions.push_back({HudActionType::AtlasSelect, static_cast<int>(Kind::Star), a.system, 0});
            else u.actions.push_back({HudActionType::AtlasSelect, static_cast<int>(Kind::Planet), a.system, hovered->index});
        }
    }
    u.d->PopClipRect();
    u.Label(l.viewX + 8.0f * s, l.viewY + l.viewH - 20.0f * s, 11.5f, kMuted, Format("Escala real   %s de lado", Distance(camera.distance * l.viewW / camera.focal).c_str()));
}

// El astro elegido, con su superficie real si esta en memoria, y sus lunas en su orbita.
void AtlasBodyView(const Ui& u, const GameSession& g, const AtlasView& a, const AtlasLayout& l, const std::vector<AtlasRow>& rows) {
    const float s = u.s, cx = l.viewX + l.viewW * 0.5f, cy = l.viewY + l.viewH * 0.5f;
    const astro::StarSystemData& system = *g.GetWorld().systems[static_cast<std::size_t>(a.system)];
    const bool planet = a.selected.kind == Kind::Planet && a.selected.system == a.system && static_cast<std::size_t>(a.selected.index) < system.bodies.size();
    const bool star = a.selected.kind == Kind::Star && a.selected.system == a.system;
    if (!planet && !star) {
        u.Center(cx, cy, 14.0f, kMuted, "Elige una estrella o un planeta en la lista.");
        return;
    }
    if (!g.Scanned(a.selected)) {
        u.Center(cx, cy - 10.0f * s, 16.0f, kOrange, "SIN DATOS");
        u.Center(cx, cy + 14.0f * s, 12.5f, kText, "Hay que analizar este astro con el escáner.");
        return;
    }
    const float radius = static_cast<float>(l.miniSize) * 0.41f;
    const double realRadius = planet ? system.bodies[static_cast<std::size_t>(a.selected.index)].radius : system.StarAt(a.selected.index).radius;

    // La camara queda fuera de todas las orbitas: desde dentro, las cercanas se deforman de golpe.
    double outermost = realRadius;
    if (planet) {
        for (const astro::BodyData& moon : system.bodies)
            if (moon.parent == a.selected.index && !moon.destroyed) outermost = std::max(outermost, moon.orbit.semiMajorAxis * (1.0 + moon.orbit.eccentricity));
    }
    AtlasCamera camera;
    camera.pivot = {};
    camera.distance = std::max(realRadius * 3.2, outermost * 2.8);
    camera.focal = static_cast<double>(radius) * camera.distance / realRadius;
    camera.cy = std::cos(a.yaw);
    camera.sy = std::sin(a.yaw);
    camera.cp = std::cos(a.pitch);
    camera.sp = std::sin(a.pitch);
    camera.x = cx;
    camera.y = cy;

    u.d->PushClipRect(ImVec2(l.viewX, l.viewY), ImVec2(l.viewX + l.viewW, l.viewY + l.viewH), true);
    // La corona de una estrella la pinta la GPU con el mismo calculo que en el juego (main.cpp).
    int moons = 0;
    if (planet) {
        for (int b = 0; b < static_cast<int>(system.bodies.size()); ++b) {
            const astro::BodyData& moon = system.bodies[static_cast<std::size_t>(b)];
            if (moon.parent != a.selected.index || moon.destroyed) continue;
            ++moons;
            const KeplerOrbit orbit = MakeOrbit(kNoNode, moon.orbit);
            DrawRing(u, camera, orbit, Vec3d{}, Rgba(255, 170, 40, 0.5f), 1.0f * s);
            const AtlasCamera::Point p = camera.Project(OrbitPosition(orbit, g.SimTime()));
            if (!p.front) continue;
            DrawGlobe(u, p.at, std::max(3.0f * s, static_cast<float>(moon.radius) * p.scale), BodyColor(moon), ImVec2(-0.7f, -0.7f));
            if (const AtlasRow* row = FindRow(rows, {Kind::Planet, a.system, b})) u.Label(p.at.x + 8.0f * s, p.at.y - 8.0f * s, 11.5f, kText, row->name);
        }
    }
    u.d->PopClipRect();
    if (!a.realSphere) {
        // Sin la superficie en memoria, un globo con su color: el sistema queda lejos.
        if (planet) {
            DrawGlobe(u, ImVec2(cx, cy), radius, BodyColor(system.bodies[static_cast<std::size_t>(a.selected.index)]), ImVec2(-0.7f, -0.7f));
        } else {
            const Vec3f c = astro::BlackbodyColor(system.StarAt(a.selected.index).temperature);
            u.d->AddCircleFilled(ImVec2(cx, cy), radius, Rgba(static_cast<int>(c.x * 255.0f), static_cast<int>(c.y * 255.0f), static_cast<int>(c.z * 255.0f)), 64);
        }
        u.Label(l.viewX + 8.0f * s, l.viewY + 8.0f * s, 11.5f, kMuted, "Superficie real solo en el sistema donde estás");
    }
    u.Label(l.viewX + 8.0f * s, l.viewY + l.viewH - 20.0f * s, 11.5f, kMuted, moons > 0 ? Format("%d lunas: aleja con la rueda para ver sus órbitas", moons) : std::string("Sin lunas"));
}

void AtlasInfo(const Ui& u, const GameSession& g, const AtlasView& a, const AtlasLayout& l, const std::vector<AtlasRow>& rows) {
    const float s = u.s, x = l.infoX, width = l.infoW;
    float y = l.listY;
    const astro::StarSystemData& system = *g.GetWorld().systems[static_cast<std::size_t>(a.system)];
    const AtlasRow* row = FindRow(rows, a.selected);
    if (!row) {
        u.Label(x, y, 13.0f, kMuted, "Elige algo de la lista.");
        return;
    }
    u.Label(x, y, 15.0f, kYellow, row->name);
    y += 24.0f * s;
    if (!row->known) {
        u.Label(x, y, 13.0f, kOrange, "Sin analizar: usa el escáner cerca de aquí.");
    } else if (a.selected.kind == Kind::Star) {
        StarStats(u, g, system.StarAt(a.selected.index), system, x, y, width);
    } else if (a.selected.kind == Kind::Planet) {
        BodyStats(u, g, system.bodies[static_cast<std::size_t>(a.selected.index)], system, a.selected.index, x, y, width);
    } else if (a.selected.kind == Kind::Belt) {
        const astro::BeltData& belt = system.belts[static_cast<std::size_t>(a.selected.index)];
        const float line = 19.0f * s;
        Heading(u, x, y, width, "CAMPO DE ASTEROIDES");
        y += 26.0f * s;
        Row(u, x, y, width, "Tipo", row->detail); y += line;
        Row(u, x, y, width, "Radio interior", Distance(belt.inner)); y += line;
        Row(u, x, y, width, "Radio exterior", Distance(belt.outer)); y += line + 8.0f * s;
        ElementGrid(u, BeltElements(belt.profile), x, y, width);
    } else {
        u.Label(x, y, 13.0f, kText, row->detail);
    }
    const bool composition = row->known && (a.selected.kind == Kind::Star || a.selected.kind == Kind::Planet || a.selected.kind == Kind::Belt);
    if (composition && !a.table) u.Button(x, l.y + l.h - 78.0f * s, width, 30.0f * s, "VER LOS 118 ELEMENTOS", nullptr, {HudActionType::AtlasMode, 2}, true);
    u.Button(x, l.y + l.h - 42.0f * s, width, 30.0f * s, "FIJAR COMO OBJETIVO", nullptr, {HudActionType::AtlasTarget}, g.Resolve(a.selected).has_value());
}

// Lista por secciones: lo visitado, y lo localizado pero aun sin visitar. El sistema elegido se abre.
void AtlasList(const Ui& u, const GameSession& g, const AtlasView& a, const AtlasLayout& l, const std::vector<AtlasRow>& rows) {
    const float s = u.s, rowH = 20.0f * s;
    struct Item {
        int kind;        // 0 titulo, 1 sistema, 2 fila
        int system = 0;
        const AtlasRow* row = nullptr;
        std::string text;
    };
    std::vector<Item> items;
    const int total = static_cast<int>(g.GetWorld().systems.size());
    const auto section = [&](const char* title, bool visited, int count) {
        items.push_back({0, 0, nullptr, Format("%s  %d", title, count)});
        for (int i = 0; i < total; ++i) {
            if (!g.KnownSystem(i) || g.Visited(i) != visited) continue;
            items.push_back({1, i, nullptr, g.SystemName(i)});
            if (i != a.system) continue;
            for (const AtlasRow& row : rows) items.push_back({2, i, &row, row.name});
        }
    };
    section("VISITADOS", true, g.VisitedSystems());
    section("LOCALIZADOS", false, g.KnownSystems() - g.VisitedSystems());

    const int capacity = std::max(static_cast<int>(l.listH / rowH), 1);
    const int first = std::clamp(a.scroll, 0, std::max(static_cast<int>(items.size()) - capacity, 0));
    float y = l.listY;
    for (int i = first; i < static_cast<int>(items.size()) && i < first + capacity; ++i) {
        const Item& item = items[static_cast<std::size_t>(i)];
        if (item.kind == 0) {
            u.Label(l.listX, y + 2.0f * s, 12.0f, kAmber, item.text);
            u.d->AddLine(ImVec2(l.listX, y + rowH - 3.0f * s), ImVec2(l.listX + l.listW, y + rowH - 3.0f * s), kAmberDim);
            y += rowH;
            continue;
        }
        const bool chosen = item.kind == 1 ? item.system == a.system : item.row->target == a.selected;
        const bool hover = u.Hover(l.listX, y, l.listW, rowH);
        if (chosen || hover) u.d->AddRectFilled(ImVec2(l.listX, y), ImVec2(l.listX + l.listW, y + rowH - 2.0f * s), Rgba(255, 170, 40, chosen ? 0.22f : 0.12f));
        if (item.kind == 1) {
            const bool here = g.NearestSystem() == item.system;
            u.Label(l.listX + 6.0f * s, y + 2.0f * s, 13.0f, chosen ? kYellow : kText, (item.system == a.system ? "- " : "+ ") + item.text);
            if (here) u.Right(l.listX + l.listW - 6.0f * s, y + 3.0f * s, 11.0f, kNeutral, "AQUÍ");
            if (hover && u.in.clicked) u.actions.push_back({HudActionType::AtlasSystem, item.system});
        } else {
            const float indent = (16.0f + 14.0f * static_cast<float>(item.row->depth)) * s;
            u.Label(l.listX + indent, y + 3.0f * s, 12.0f, chosen ? kYellow : item.row->known ? kText : kMuted, item.text);
            u.Right(l.listX + l.listW - 6.0f * s, y + 4.0f * s, 10.5f, kMuted, item.row->detail.size() > 15 ? item.row->detail.substr(0, 14) + "." : item.row->detail);
            if (hover && u.in.clicked) u.actions.push_back({HudActionType::AtlasSelect, static_cast<int>(item.row->target.kind), item.row->target.system, item.row->target.index});
        }
        y += rowH;
    }
    if (static_cast<int>(items.size()) > capacity) u.Right(l.listX + l.listW, l.y + l.h - 24.0f * s, 11.0f, kMuted, Format("%d/%zu", first + 1, items.size()));
}

// Los 118 elementos de lo elegido en el mapa, o false si no hay datos.
bool SelectedElements(const GameSession& g, const AtlasView& a, astro::PeriodicShares& out) {
    if (a.selected.system != a.system) return false;
    const std::optional<astro::PeriodicShares> shares = g.ElementSharesOf(a.selected);
    if (!shares) return false;
    out = *shares;
    return true;
}

// Porcentaje en masa en poco sitio: 31.2, 0.45, 3e-5. Cero es que no existe en la naturaleza.
std::string ShortPercent(double share) {
    const double p = share * 100.0;
    if (p <= 0.0) return "-";
    if (p >= 9.95) return Format("%.0f", p);
    if (p >= 0.995) return Format("%.1f", p);
    if (p >= 0.00995) return Format("%.2f", p);
    const int exponent = static_cast<int>(std::floor(std::log10(p)));
    if (exponent <= -10) return Format("e%d", exponent);  // en una casilla no cabe mas: el detalle, al pasar el raton
    return Format("%.0fe%d", p / std::pow(10.0, exponent), exponent);
}

// La tabla periodica entera de lo elegido: cada casilla con su porcentaje en masa, y el color dice
// cuanto hay en escala logaritmica. Sirve para disenar piezas: lo que existe y lo que escasea.
void PeriodicView(const Ui& u, const GameSession& g, const AtlasView& a, const AtlasLayout& l, const std::vector<AtlasRow>& rows) {
    const float s = u.s;
    astro::PeriodicShares shares{};
    if (!SelectedElements(g, a, shares)) {
        const bool known = FindRow(rows, a.selected) != nullptr;
        u.Center(l.viewX + l.viewW * 0.5f, l.viewY + l.viewH * 0.5f, 14.0f, known ? kOrange : kMuted,
                 known && (a.selected.kind == Kind::Planet || a.selected.kind == Kind::Star || a.selected.kind == Kind::Belt) ? "Sin analizar: usa el escáner cerca de aquí." : "Elige una estrella, un planeta o un campo en la lista.");
        return;
    }
    const AtlasRow* row = FindRow(rows, a.selected);
    const float pad = 10.0f * s, top = l.viewY + 30.0f * s, footer = 46.0f * s;
    const float cellW = (l.viewW - pad * 2.0f) / 18.0f;
    const float cellH = std::min(cellW * 1.45f, (l.viewH - (top - l.viewY) - footer - pad) / 9.5f);
    const float left = l.viewX + pad;
    u.Label(left, l.viewY + 8.0f * s, 13.0f, kYellow, row ? row->name : std::string("Composición"));
    u.Right(l.viewX + l.viewW - pad, l.viewY + 9.0f * s, 11.5f, kMuted, "% en masa de los 118 elementos   pasa el ratón por una casilla");

    int hovered = 0;
    const auto cellAt = [&](int r, int c, float& x, float& y) {
        x = left + cellW * static_cast<float>(c - 1);
        y = top + cellH * static_cast<float>(r <= 7 ? r - 1 : r - 1.5f);  // los lantanidos y actinidos, algo separados
    };
    for (int z = 1; z <= astro::kPeriodicCount; ++z) {
        const astro::PeriodicInfo p = astro::Periodic(z);
        float x = 0, y = 0;
        cellAt(p.row, p.column, x, y);
        const double share = shares[static_cast<std::size_t>(z - 1)];
        // De 1e-12 a 1, de apagado a encendido.
        const float level = share > 0.0 ? std::clamp(static_cast<float>((std::log10(share) + 12.0) / 12.0), 0.0f, 1.0f) : 0.0f;
        const ImU32 fill = share > 0.0 ? Rgba(static_cast<int>(40.0f + 215.0f * level), static_cast<int>(18.0f + 150.0f * level * level), static_cast<int>(8.0f + 30.0f * level), 0.35f + 0.55f * level)
                                       : Rgba(40, 40, 46, 0.5f);
        const ImVec2 a0(x + 1.0f * s, y + 1.0f * s), a1(x + cellW - 1.0f * s, y + cellH - 1.0f * s);
        u.d->AddRectFilled(a0, a1, fill);
        const bool main = z == 1 || z == 2 || z == 6 || z == 7 || z == 8 || z == 12 || z == 13 || z == 14 || z == 16 || z == 20 || z == 26 || z == 28;
        const bool over = u.Hover(x, y, cellW, cellH);
        if (over) hovered = z;
        u.d->AddRect(a0, a1, over ? kYellow : main ? kAmber : kAmberDim, 0.0f, 0, over ? 2.0f : 1.0f);
        const ImU32 ink = level > 0.55f ? kText : share > 0.0 ? kNeutral : kMuted;
        u.Label(x + 3.0f * s, y + 2.0f * s, 9.0f, kMuted, Format("%d", z));
        u.Center(x + cellW * 0.5f, y + cellH * 0.44f, cellH > 50.0f * s ? 17.0f : cellH > 34.0f * s ? 14.0f : 12.0f, ink, p.symbol);
        u.Center(x + cellW * 0.5f, y + cellH * 0.80f, cellH > 50.0f * s ? 11.0f : 9.5f, ink, ShortPercent(share));
    }
    // Donde irian los lantanidos y actinidos dentro de la tabla.
    for (int r = 6; r <= 7; ++r) {
        float x = 0, y = 0;
        cellAt(r, 3, x, y);
        u.d->AddRect(ImVec2(x + 1.0f * s, y + 1.0f * s), ImVec2(x + cellW - 1.0f * s, y + cellH - 1.0f * s), kAmberDim);
        u.Center(x + cellW * 0.5f, y + cellH * 0.5f, 9.5f, kMuted, r == 6 ? "57-71" : "89-103");
    }

    // La casilla bajo el raton, con todo el detalle.
    const float fy = l.viewY + l.viewH - footer + 8.0f * s;
    if (hovered > 0) {
        const astro::PeriodicInfo p = astro::Periodic(hovered);
        const double share = shares[static_cast<std::size_t>(hovered - 1)];
        std::string amount;
        if (share <= 0.0) amount = "no existe en la naturaleza: solo se fabrica";
        else if (share >= 1e-4) amount = Format("%.4g %% en masa", share * 100.0);
        else if (share >= 1e-7) amount = Format("%.4g %% en masa   (%.3g ppm)", share * 100.0, share * 1e6);
        else amount = Format("%.3g %% en masa   (%.3g ppb)", share * 100.0, share * 1e9);
        u.Label(left, fy, 14.0f, kYellow, Format("%s  %s", p.symbol, p.name));
        u.Label(left + 190.0f * s, fy + 1.0f * s, 13.0f, kText, Format("Z %d", hovered));
        u.Label(left + 250.0f * s, fy + 1.0f * s, 13.0f, kText, amount);
    } else {
        double main = 0;
        for (const int z : {1, 2, 6, 7, 8, 12, 13, 14, 16, 20, 26, 28}) main += shares[static_cast<std::size_t>(z - 1)];
        u.Label(left, fy, 12.5f, kMuted, Format("Los doce principales suman %.2f %%; el resto, trazas. Del 95 en adelante, solo sintéticos.", main * 100.0));
    }
}

void AtlasWindow(const Ui& u, const GameSession& g, const AtlasView& a, const AtlasLayout& l) {
    const float s = u.s;
    u.d->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(l.x * 2.0f + l.w, l.y * 2.0f + l.h), Rgba(8, 4, 2, 0.55f));
    u.d->AddRectFilled(ImVec2(l.x, l.y), ImVec2(l.x + l.w, l.y + l.h), Rgba(8, 4, 2, 0.9f));
    u.Panel(l.x, l.y, l.w, l.h, "MAPA", "M  CERRAR");
    const std::vector<AtlasRow> rows = g.AtlasRows(a.system);
    AtlasList(u, g, a, l, rows);

    // La vista en 3D y sus dos modos.
    const float bw = 130.0f * s, by = l.listY;
    u.Button(l.viewX, by, bw, 26.0f * s, "SISTEMA", nullptr, {HudActionType::AtlasMode, 0}, true, !a.astro && !a.table);
    u.Button(l.viewX + bw + 6.0f * s, by, bw, 26.0f * s, "ASTRO", nullptr, {HudActionType::AtlasMode, 1}, true, a.astro && !a.table);
    u.Button(l.viewX + (bw + 6.0f * s) * 2.0f, by, bw * 1.35f, 26.0f * s, "TABLA PERIÓDICA", nullptr, {HudActionType::AtlasMode, 2}, true, a.table);
    if (!a.table) u.Right(l.viewX + l.viewW, by + 7.0f * s, 11.5f, kMuted, "Arrastra: girar   Rueda: acercar");
    u.d->AddRectFilled(ImVec2(l.viewX, l.viewY), ImVec2(l.viewX + l.viewW, l.viewY + l.viewH), kPanelDeep);
    u.d->AddRect(ImVec2(l.viewX, l.viewY), ImVec2(l.viewX + l.viewW, l.viewY + l.viewH), kAmberDim);
    if (a.table) PeriodicView(u, g, a, l, rows);
    else if (a.astro) AtlasBodyView(u, g, a, l, rows);
    else AtlasSystemView(u, g, a, l, rows);
    AtlasInfo(u, g, a, l, rows);
}

// Rueda de opciones: todo lo que antes iba en teclas. Las diez estan siempre en su sitio, asi la mano
// se las aprende; lo que no sirve ahora se ve apagado.
void OptionWheel(const Ui& u, const GameSession& g, const TargetRef* target, float width, float height) {
    const float s = u.s, cx = width * 0.5f, cy = height * 0.5f, outer = 210.0f * s, inner = 78.0f * s;
    const Kind kind = target ? target->kind : Kind::None;
    const bool astroTarget = kind == Kind::Star || kind == Kind::Planet || kind == Kind::Belt;
    const bool ruin = kind == Kind::Anomaly && !Attackable(g, target);
    struct Option {
        const char* name;
        HudAction action;
        bool enabled;
    };
    const bool attached = g.Docking() != DockPhase::None;
    const Option options[] = {
        {"Escáner", {HudActionType::Scan}, g.CanScan() && !g.Scanning()},
        {g.Autopilot() ? "Parar" : "Ir", {g.Autopilot() ? HudActionType::Stop : HudActionType::Go}, g.Autopilot().has_value() || kind != Kind::None},
        {"Órbita", {HudActionType::Orbit}, !g.Orbiting() && !g.DominantName().empty()},
        {attached ? "Soltar" : "Atracar", {attached ? HudActionType::Undock : HudActionType::Dock}, attached || kind == Kind::Station},
        {g.Docked() ? "A pie" : "Por dentro", {g.Docked() ? HudActionType::Disembark : HudActionType::WalkAboard}, g.Docked() || g.Phase() == GamePhase::Flying},
        {"Usar", {HudActionType::Use}, kind == Kind::Station || ruin},
        {g.DronesOut() > 0 || g.DroneSite() ? "Recoger drones" : "Drones", {HudActionType::Mine}, kind == Kind::Planet || kind == Kind::Belt || g.DronesOut() > 0 || g.DroneSite().has_value()},
        {"Principal", {HudActionType::Power}, kind == Kind::Star},
        {"Estación", {HudActionType::Shipyard}, g.CanDeployShipyard()},
        {"Mejorar", {HudActionType::Upgrade}, kind == Kind::Station},
        {"Análisis", {HudActionType::Analyze}, astroTarget},
        {"Mapa", {HudActionType::ToggleAtlas}, true},
        {"Disparar", {HudActionType::Fire, -1}, Attackable(g, target) != nullptr},
        {u.in.trajectory ? "Quitar ruta" : "Trayectoria", {HudActionType::ToggleTrajectory}, true},
        {"Taller", {HudActionType::ToggleWorkshop}, g.CanRefit()},
    };
    constexpr int kCount = static_cast<int>(sizeof(options) / sizeof(options[0]));
    static_assert(kCount == static_cast<int>(WheelOption::Count), "la rueda sigue el orden de WheelOption (Tutorial.h)");
    const float step = kTau / static_cast<float>(kCount);
    const int wanted = static_cast<int>(u.WantedOption());  // la que senala el tutorial
    const float beat = 0.5f + 0.5f * static_cast<float>(std::sin(u.t * 6.0));

    u.d->AddCircleFilled(ImVec2(cx, cy), outer + 8.0f * s, kPanel, 96);
    const float dx = u.in.mouseX - cx, dy = u.in.mouseY - cy, reach = std::sqrt(dx * dx + dy * dy);
    int hovered = -1;
    if (reach > inner) {
        // El primer sector va centrado arriba.
        float angle = std::atan2(dy, dx) + kTau * 0.25f + step * 0.5f;
        while (angle < 0.0f) angle += kTau;
        hovered = static_cast<int>(angle / step) % kCount;
    }
    for (int i = 0; i < kCount; ++i) {
        const Option& o = options[i];
        const float a = -kTau * 0.25f + step * static_cast<float>(i);
        const float from = a - step * 0.5f + 0.012f, to = a + step * 0.5f - 0.012f;
        const bool lit = i == hovered && o.enabled;
        const bool guided = i == wanted;
        // Un sector de corona no es convexo: se rellena a tiras.
        const ImU32 fill = lit ? Rgba(255, 170, 40, 0.42f) : guided ? Rgba(70, 232, 255, 0.16f + 0.22f * beat) : Rgba(255, 150, 40, o.enabled ? 0.12f : 0.04f);
        constexpr int kStrips = 10;
        for (int k = 0; k < kStrips; ++k) {
            const float t0 = from + (to - from) * static_cast<float>(k) / kStrips, t1 = from + (to - from) * static_cast<float>(k + 1) / kStrips;
            u.d->AddQuadFilled(ImVec2(cx + std::cos(t0) * inner, cy + std::sin(t0) * inner), ImVec2(cx + std::cos(t0) * outer, cy + std::sin(t0) * outer),
                               ImVec2(cx + std::cos(t1) * outer, cy + std::sin(t1) * outer), ImVec2(cx + std::cos(t1) * inner, cy + std::sin(t1) * inner), fill);
        }
        u.d->PathClear();
        u.d->PathArcTo(ImVec2(cx, cy), outer, from, to, 18);
        u.d->PathArcTo(ImVec2(cx, cy), inner, to, from, 12);
        u.d->PathStroke(lit ? kYellow : guided ? kSignal : kAmberDim, ImDrawFlags_Closed, (guided ? 2.0f : 1.0f) * s);
        const float at = (outer + inner) * 0.5f;
        const float lx = cx + std::cos(a) * at, ly = cy + std::sin(a) * at - 8.0f * s;
        u.Center(lx, ly, 14.0f, lit ? kYellow : guided ? kSignal : o.enabled ? kText : kMuted, o.name);
        // Cada opcion queda apuntada por si el tutorial la senala.
        for (int k = static_cast<int>(Highlight::WheelScan); k <= static_cast<int>(Highlight::WheelAnalysis); ++k) {
            if (Locate(static_cast<Highlight>(k)).option != static_cast<WheelOption>(i)) continue;
            const float lw = u.Width(14.0f, o.name) + 16.0f * s;
            u.Mark(static_cast<Highlight>(k), lx - lw * 0.5f, ly - 4.0f * s, lw, 26.0f * s);
        }
    }
    u.d->AddCircle(ImVec2(cx, cy), inner - 6.0f * s, kAmberDim, 64);
    u.Center(cx, cy - 18.0f * s, 12.5f, kYellow, "OPCIONES");
    const std::string name = target && g.Resolve(*target) ? g.Resolve(*target)->name : std::string("Sin objetivo");
    u.Center(cx, cy + 2.0f * s, 11.5f, kMuted, name.size() > 16 ? name.substr(0, 15) + "." : name);
    // Una opcion de estacion apagada dice por que, debajo de la rueda.
    if (hovered >= 0 && !options[hovered].enabled && options[hovered].action.type == HudActionType::Shipyard) {
        std::string why;
        g.CanDeployShipyard(&why);
        u.Center(cx, cy + outer + 18.0f * s, 14.0f, kAmber, why);
    }

    if (!u.in.clicked) return;
    if (hovered >= 0 && options[hovered].enabled) u.actions.push_back(options[hovered].action);
    u.actions.push_back({HudActionType::CloseWheel});
}

std::string Upper(const std::string& text);

// ---- Nutricion y descanso (docs/diseno-mantenimiento-avatar.md, apartado 4) ---------------------

// El color de una barra segun su marca; a cero, parpadea.
ImU32 NeedColor(const Ui& u, NeedLevel level) {
    if (level >= NeedLevel::Empty) return Rgba(255, 58, 40, 0.55f + 0.45f * static_cast<float>(std::sin(u.t * 6.0)));
    if (level == NeedLevel::Bad) return kHostile;
    if (level == NeedLevel::Poor) return kOrange;
    return level == NeedLevel::Low ? kYellow : kNeutral;
}

ImU32 ConditionColor(Condition state) {
    return state == Condition::Critical ? kHostile : state == Condition::Neglected ? kOrange : state == Condition::Optimal ? kNeutral : kText;
}

// "Óptimo +5 %", o solo el nombre si no suma ni resta.
std::string ConditionText(const GameSession& g, int player) {
    const Condition state = g.ConditionOfPlayer(player);
    const double bonus = ConditionBonus(state, g.Mode(), g.Rules().needs) * 100.0;
    if (std::abs(bonus) < 0.05) return Name(state);
    return Format(std::abs(bonus - std::round(bonus)) < 0.05 ? "%s %+.0f %%" : "%s %+.1f %%", Name(state), bonus);
}

// Las dos barras en una linea, cada una con su nombre delante: caben en la cabecera de una ventana.
void NeedStrip(const Ui& u, const Needs& needs, const NeedRules& rules, float x, float y, float w, float size) {
    const float s = u.s, gap = 10.0f * s, half = (w - gap) * 0.5f, bh = 6.0f * s;
    for (int i = 0; i < kNeedCount; ++i) {
        const Need need = static_cast<Need>(i);
        const NeedLevel level = LevelOf(needs, need, rules);
        const ImU32 color = NeedColor(u, level);
        const float left = x + static_cast<float>(i) * (half + gap);
        const std::string name = Upper(Name(need));
        u.Label(left, y, size, level == NeedLevel::Fine ? kMuted : color, name);
        const float bx = left + u.Width(size, name) + 5.0f * s, bw = left + half - bx, by = y + size * s * 0.58f - bh * 0.5f;
        if (bw < bh) continue;
        u.d->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + bh), kAmberFaint, bh * 0.5f);
        const float fill = static_cast<float>(needs.Get(need) / 100.0) * bw;
        if (fill > 0.0f) u.d->AddRectFilled(ImVec2(bx, by), ImVec2(bx + std::max(fill, bh), by + bh), color, bh * 0.5f);
        else u.d->AddRect(ImVec2(bx, by), ImVec2(bx + bw, by + bh), color, bh * 0.5f);
    }
}

// En el centro, cuando algo ya no puede esperar: una barra por debajo de la marca insistente o la
// nave sin viveres.
void NeedAlerts(const Ui& u, const GameSession& g, float width, float y) {
    const PlayerState& self = g.PlayerAt(g.FocusPlayer());
    for (int i = 0; i < kNeedCount; ++i) {
        const Need need = static_cast<Need>(i);
        const NeedLevel level = LevelOf(self.needs, need, g.Rules().needs);
        const bool food = need == Need::Nutrition;
        // De lo que se esta remediando ya no se avisa.
        if (level < NeedLevel::Bad || self.activity == (food ? Activity::Eating : Activity::Sleeping)) continue;
        const char* text = level == NeedLevel::Critical ? (food ? "ESTADO CRÍTICO: COME YA" : "ESTADO CRÍTICO: DUERME YA")
                           : level == NeedLevel::Empty  ? (food ? "NUTRICIÓN A CERO: VE AL COMEDOR" : "DESCANSO A CERO: VE A UN CAMAROTE")
                                                        : (food ? "NUTRICIÓN BAJA: VE A COMER" : "DESCANSO BAJO: VE A DORMIR");
        u.Center(width * 0.5f, y, 14.0f, NeedColor(u, level), text);
        y += 20.0f * u.s;
    }
    if (g.VesselAt(g.Focus()).supplies <= 0.0) u.Center(width * 0.5f, y, 14.0f, kHostile, "SIN VÍVERES: ATRACA PARA REPONERLOS");
}

// A pie: sin paneles de vuelo. Lo que importa es donde se esta, como se mueve y como volver.
void FootHud(const Ui& u, const GameSession& g, const Camera& camera, float width, float height) {
    const float s = u.s;
    const HumanoidState& me = g.Player();
    const Station* station = g.DockedStation();
    const bool aboard = g.Aboard();
    const float w = 300.0f * s, h = 218.0f * s, x = 14.0f * s, y = 14.0f * s;
    u.Panel(x, y, w, h, aboard ? "A BORDO" : "A PIE", aboard ? g.Deck().name.c_str() : station ? station->name.c_str() : "");
    const double speed = std::sqrt(me.velocity.x * me.velocity.x + me.velocity.z * me.velocity.z);
    const float ix = x + 16.0f * s, iw = w - 32.0f * s;
    Row(u, ix, y + 32.0f * s, iw, "Velocidad", Format("%.1f m/s", speed));
    Row(u, ix, y + 51.0f * s, iw, "Gravedad", Format("%.2f g", g.Rules().foot.gravity / 9.81));
    Row(u, ix, y + 70.0f * s, iw, "Altura", Format("%.2f m  %s", g.PersonRules().height, me.grounded ? "en el suelo" : "en el aire"));
    Row(u, ix, y + 89.0f * s, iw, "Vista", g.FirstPerson() ? "primera persona" : "tercera persona");
    const PlayerState& self = g.PlayerAt(g.FocusPlayer());
    for (int i = 0; i < kNeedCount; ++i) {
        const Need need = static_cast<Need>(i);
        u.Meter(ix, y + (110.0f + 30.0f * static_cast<float>(i)) * s, iw, Upper(Name(need)).c_str(), self.needs.Get(need) / 100.0,
                NeedColor(u, LevelOf(self.needs, need, g.Rules().needs)), Format("%.0f %%", std::floor(self.needs.Get(need))));
    }
    u.Label(ix, y + 174.0f * s, 13.0f, kMuted, "Estado");
    u.Right(ix + iw, y + 174.0f * s, 13.0f, ConditionColor(g.ConditionOfPlayer(g.FocusPlayer())), ConditionText(g, g.FocusPlayer()));
    const SupplyRules& stores = g.Rules().supplies;
    const double months = SupplyMonths(stores, stores.shipCrew, g.VesselAt(g.Focus()).supplies);
    u.Label(ix, y + 193.0f * s, 13.0f, kMuted, "Víveres de la nave");
    u.Right(ix + iw, y + 193.0f * s, 13.0f, months <= 0.0 ? kHostile : months < stores.warnMonths[0] ? kOrange : kText, Format("%.1f meses", months));
    NeedAlerts(u, g, width, 60.0f * s);

    // La gente lleva su nombre encima, de cerca.
    for (const Person& p : g.Crew()) {
        Vec3d head = p.body.position;
        head.y += g.PersonRules().height + 0.35;
        const ScreenPoint at = camera.WorldToScreen(g.DeckPoint(head));
        Vec3d gap = p.body.position - me.position;
        if (!at.visible || Length(gap) > 18.0) continue;
        if (!aboard) u.Center(at.x, at.y - 8.0f * s, 12.0f, kNeutral, p.name);
    }
    // Y los demas jugadores que andan por la misma cubierta.
    const int focus = g.FocusPlayer();
    for (int i = 0; i < g.PlayerCount(); ++i) {
        const PlayerState& mate = g.PlayerAt(i);
        if (i == focus || !mate.onFoot || mate.aboard != aboard || mate.vessel != g.PlayerAt(focus).vessel) continue;
        Vec3d head = mate.avatar.position;
        head.y += mate.look.heightCm * 0.01 + 0.35;
        const ScreenPoint at = camera.WorldToScreen(g.DeckPoint(head));
        if (at.visible && Length(mate.avatar.position - me.position) < 30.0) u.Center(at.x, at.y - 8.0f * s, 12.0f, kOwn, mate.name);
    }

    if (g.FirstPerson()) u.d->AddCircleFilled(ImVec2(width * 0.5f, height * 0.5f), 2.2f * s, kYellow);
    if (aboard) {
        // Dentro de la nave: el nombre de cada consola y, a mano, lo que hace E.
        for (const DeckConsole& c : g.Deck().consoles) {
            const ScreenPoint at = camera.WorldToScreen(g.DeckPoint(c.position + Vec3d{0, 1.6, 0}));
            if (at.visible) u.Center(at.x, at.y, 12.0f, kOwn, Upper(c.name));
        }
        if (g.Docked()) {
            const ScreenPoint door = camera.WorldToScreen(g.DeckPoint(g.Deck().airlock + Vec3d{0, 1.5, 0}));
            if (door.visible) u.Center(door.x, door.y - 20.0f * s, 12.0f, kOwn, "ESCLUSA");
        }
        if (self.activity != Activity::None) {
            // Comiendo o durmiendo: nada mas que hacer hasta acabar (o dejarlo). Se pinta al final.
        } else if (g.SeatedStation() >= 0)
            u.Center(width * 0.5f, height * 0.62f, 15.0f, kYellow, "E   LEVANTARSE DEL PUESTO");
        else if (const DeckConsole* c = g.NearConsole())
            u.Center(width * 0.5f, height * 0.62f, 15.0f, kYellow, c->seat == 0 ? std::string("E   A LOS MANDOS") : "E   OCUPAR " + Upper(c->name));
        else if (const DeckSpot* spot = g.NearSpot(); spot && spot->kind == SpotKind::Elevator)
            u.Center(width * 0.5f, height * 0.62f, 15.0f, kYellow, g.InRing() ? "E   ELEVADOR AL PUENTE" : "E   ELEVADOR AL ANILLO");
        else if (const DeckSpot* spot = g.NearSpot()) {
            const bool food = spot->kind == SpotKind::Meal;
            std::string why;
            const bool can = food ? g.CanEat(&why) : g.CanSleep(&why);
            u.Center(width * 0.5f, height * 0.62f, 15.0f, can ? kYellow : kMuted, can ? std::string(food ? "E   COMER" : "E   DORMIR") : why);
        } else if (g.NearStation() >= 0)
            u.Center(width * 0.5f, height * 0.62f, 15.0f, kYellow, "E   RELEVAR AL TRIPULANTE");
        else if (g.NearAirlock())
            u.Center(width * 0.5f, height * 0.62f, 15.0f, kYellow, "E   BAJAR A LA ESTACIÓN");
    } else if (g.CanBoard()) u.Center(width * 0.5f, height * 0.62f, 15.0f, kYellow, "E   VOLVER A LA NAVE");
    else {
        const ScreenPoint door = camera.WorldToScreen(g.DeckPoint(g.Deck().airlock + Vec3d{0, 1.5, 0}));
        if (door.visible) u.Center(door.x, door.y - 20.0f * s, 12.0f, kOwn, "ESCLUSA");
    }

    struct Hint { const char* key; const char* text; };
    const Hint hints[] = {{"WASD", "Andar"}, {"Ratón", "Mirar"}, {"Mayús", "Correr"}, {"Espacio", "Saltar"}, {"V", "Vista"}, {"X", "Nave"}, {"E", "A bordo"}, {"M", "Mapa"}};
    float total = 0, step = 0;
    for (const Hint& hint : hints) {
        u.Key(-1000.0f, 0.0f, hint.key, hint.text, &step);
        total += step;
    }
    float hx = (width - total) * 0.5f;
    for (const Hint& hint : hints) {
        u.Key(hx, height - 32.0f * s, hint.key, hint.text, &step);
        hx += step;
    }

    if (self.activity == Activity::None) return;
    const double length = Duration(self.activity, g.Rules().needs);
    const double done = length > 0.0 ? std::clamp(1.0 - self.activityLeft / length, 0.0, 1.0) : 1.0;
    const bool asleep = self.activity == Activity::Sleeping;
    // Al dormir la vista se funde a negro y vuelve al despertar (dos segundos cada fundido).
    if (asleep) {
        const double fade = std::clamp(std::min(length - self.activityLeft, self.activityLeft) / 2.0, 0.0, 1.0);
        u.d->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(width, height), Rgba(0, 0, 0, static_cast<float>(0.96 * fade)));
    }
    const float bw = 260.0f * s, bh = 8.0f * s, bx = (width - bw) * 0.5f, by = height * 0.62f;
    u.Center(width * 0.5f, by - 26.0f * s, 16.0f, kYellow, asleep ? "DURMIENDO" : "COMIENDO");
    u.d->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + bh), kAmberFaint, bh * 0.5f);
    u.d->AddRectFilled(ImVec2(bx, by), ImVec2(bx + std::max(static_cast<float>(done) * bw, bh), by + bh), kNeutral, bh * 0.5f);
    u.Center(width * 0.5f, by + 18.0f * s, 12.5f, kMuted, asleep ? "E para levantarte" : "E para dejarlo");
}

// Las teclas que sirven ahora mismo, segun lo que este haciendo el jugador.
void KeyBar(const Ui& u, const GameSession& g, const TargetRef* target, float width, float height) {
    const float s = u.s;
    struct Hint { const char* key; const char* text; };
    std::vector<Hint> hints;
    const Kind kind = target ? target->kind : Kind::None;
    if (u.in.cursor) hints.push_back({"C", "Volver a los mandos"});
    else {
        hints.push_back({"WASD", "Rumbo"});
        hints.push_back({"Q E", "Girar"});
        hints.push_back({"R F", "Mando"});
    }
    hints.push_back({"Tab", "Objetivo"});
    hints.push_back({"T", "Opciones"});
    hints.push_back({"M", "Mapa"});
    if (Attackable(g, target)) {
        hints.push_back({"G", "Disparar"});
        hints.push_back({"B", g.Tracking() ? "Soltar rumbo" : "Alinear cañón"});
        hints.push_back({"N", g.Cinematic() ? "Cinemática: sí" : "Cinemática"});
    }
    hints.push_back({"K", "Escudo"});
    hints.push_back({"P", "Vista cine"});
    hints.push_back({"Espacio", "Frenar"});
    hints.push_back({HyperUnlocked(g.Ship(), g.Rules().drive) ? "1 2 3 4" : HybridUnlocked(g.Ship()) ? "1 2 3" : "1 2", "Motor"});
    (void)kind;
    if (!u.in.cursor) hints.push_back({"C", "Cursor"});
    hints.push_back({"V", "Centrar vista"});
    hints.push_back({"X", "Avatar"});
    hints.push_back({"H", "Ocultar"});

    float total = 0, step = 0;
    for (const Hint& h : hints) {
        u.Key(-1000.0f, 0.0f, h.key, h.text, &step);
        total += step;
    }
    const float y = height - 32.0f * s;
    u.d->AddRectFilledMultiColor(ImVec2((width - total) * 0.5f - 60.0f * s, y - 6.0f * s), ImVec2(width * 0.5f, y + 26.0f * s), Rgba(18, 10, 4, 0.0f), kPanel, kPanel, Rgba(18, 10, 4, 0.0f));
    u.d->AddRectFilledMultiColor(ImVec2(width * 0.5f, y - 6.0f * s), ImVec2((width + total) * 0.5f + 60.0f * s, y + 26.0f * s), kPanel, Rgba(18, 10, 4, 0.0f), Rgba(18, 10, 4, 0.0f), kPanel);
    float x = (width - total) * 0.5f;
    for (const Hint& h : hints) {
        // Las teclas que el tutorial puede senalar: "R F" vale para la R, "1 2 3" para el 3.
        const float keyW = std::max(u.Width(12.5f, h.key) + 12.0f * s, 22.0f * s);
        for (int k = static_cast<int>(Highlight::KeyThrottle); k <= static_cast<int>(Highlight::KeyHybrid); ++k) {
            const std::string cap = Locate(static_cast<Highlight>(k)).key;
            const std::string keys = std::string(" ") + h.key + " ";
            if (keys.find(" " + cap + " ") != std::string::npos) u.Mark(static_cast<Highlight>(k), x, y, keyW, 20.0f * s);
        }
        u.Key(x, y, h.key, h.text, &step);
        x += step;
    }
}

// bottom: hasta donde puede bajar (encima del radar). Devuelve donde acaba el objetivo, por arriba.
float DialogueBox(const Ui& u, const GameSession& g, const Guidance& guide, float width, float bottom) {
    const Dialogue& talk = g.Conversation();
    const float s = u.s;
    const float w = std::clamp(width - (kLeftWidth + kRightWidth + 60.0f) * s, 520.0f * s, 820.0f * s);
    const float x = (width - w) * 0.5f;

    if (const DialogueLine* line = talk.Line()) {
        const float h = 128.0f * s, y = bottom - h - 8.0f * s;
        u.Panel(x, y, w, h, line->speaker.c_str(), "ENLACE // CANAL 1");

        // Retrato: un nucleo que late mientras habla.
        const float cx = x + 52.0f * s, cy = y + 66.0f * s, pulse = 0.5f + 0.5f * static_cast<float>(std::sin(u.t * (talk.LineComplete() ? 1.5 : 9.0)));
        u.d->AddCircleFilled(ImVec2(cx, cy), 30.0f * s, kPanelDeep, 48);
        u.d->AddCircle(ImVec2(cx, cy), 30.0f * s, kAmber, 48, 1.5f * s);
        u.d->AddCircleFilled(ImVec2(cx, cy), (8.0f + pulse * 7.0f) * s, Rgba(255, 170, 40, 0.65f), 32);
        u.d->AddCircleFilled(ImVec2(cx, cy), 4.0f * s, kYellow, 16);
        const float spin = static_cast<float>(u.t * 1.2);
        u.Arc(cx, cy, 23.0f * s, spin, spin + 2.0f, kAmberDim, 1.5f * s);
        u.Arc(cx, cy, 23.0f * s, spin + 3.14f, spin + 5.14f, kAmberDim, 1.5f * s);

        const std::string shown = talk.VisibleText();
        const float tx = x + 96.0f * s, wrap = w - 112.0f * s;
        const ImVec2 at(tx, y + 34.0f * s);
        const ImVec4 clip(x, y, x + w, y + h);
        u.d->AddText(u.text, 17.0f * s, ImVec2(at.x + 1.0f, at.y + 1.0f), kShadow, shown.c_str(), nullptr, wrap, &clip);
        u.d->AddText(u.text, 17.0f * s, at, kText, shown.c_str(), nullptr, wrap, &clip);

        const bool blink = std::fmod(u.t, 1.0) < 0.6;
        if (talk.LineComplete() && blink) u.Right(x + w - 16.0f * s, y + h - 22.0f * s, 12.0f, kYellow, "ENTER  continuar");
        if (u.Hover(x, y, w, h) && u.in.clicked) u.actions.push_back({HudActionType::NextDialogue});
    }

    // Debajo del nombre del sistema, que acaba en y = 104, y con la etiqueta en su propia linea.
    // Debajo del objetivo, lo que aun falta para cumplirlo; a la derecha, repetir el consejo.
    float below = kObjectiveTop * s;
    if (!talk.Objective().empty()) {
        const std::string text = talk.Objective();
        const float buttonW = 190.0f * s, rowH = 17.0f * s;
        float textW = std::max(u.Width(14.0f, text), u.Width(11.0f, "OBJETIVO"));
        for (const std::string& b : guide.blockers) textW = std::max(textW, u.Width(12.5f, b) + 14.0f * s);
        const float ow = std::min(textW + 44.0f * s + buttonW, width - 24.0f * s);
        const float oh = 40.0f * s + (guide.blockers.empty() ? 0.0f : rowH * static_cast<float>(guide.blockers.size()) + 4.0f * s);
        const float ox = (width - ow) * 0.5f, oy = kObjectiveTop * s;
        u.d->AddRectFilled(ImVec2(ox, oy), ImVec2(ox + ow, oy + oh), kPanel);
        u.d->AddRect(ImVec2(ox, oy), ImVec2(ox + ow, oy + oh), kAmberDim);
        u.d->AddRectFilled(ImVec2(ox, oy), ImVec2(ox + 4.0f * s, oy + oh), kYellow);
        u.Spaced(ox + 16.0f * s, oy + 4.0f * s, 11.0f, kMuted, talk.Optional() ? "OBJETIVO OPCIONAL" : "OBJETIVO");
        u.Label(ox + 16.0f * s, oy + 19.0f * s, 14.0f, kYellow, text);
        float line = oy + 40.0f * s;
        for (const std::string& b : guide.blockers) {
            u.d->AddCircleFilled(ImVec2(ox + 20.0f * s, line + 7.0f * s), 2.5f * s, kOrange);
            u.Label(ox + 30.0f * s, line, 12.5f, kOrange, b);
            line += rowH;
        }
        u.Button(ox + ow - buttonW - 10.0f * s, oy + 8.0f * s, buttonW, 24.0f * s, "REPETIR", "Retroceso", {HudActionType::ReplayTip});
        below = oy + oh;
    }

    // Objetivo cumplido: un destello en el borde de la pantalla y el aviso, que se apaga solo.
    const double since = talk.SinceCompleted();
    if (since < 2.6 && !talk.LastCompleted().empty()) {
        const float flash = static_cast<float>(std::max(0.0, 1.0 - since / 0.7));
        if (flash > 0.0f) {
            const float edge = 14.0f * s;
            u.d->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(width, edge), Rgba(70, 232, 255, 0.45f * flash), Rgba(70, 232, 255, 0.45f * flash), Rgba(70, 232, 255, 0.0f), Rgba(70, 232, 255, 0.0f));
            u.d->AddRect(ImVec2(2.0f, 2.0f), ImVec2(width - 2.0f, ImGui::GetIO().DisplaySize.y - 2.0f), Rgba(70, 232, 255, 0.55f * flash), 0.0f, 0, 3.0f * s);
        }
        const float fade = static_cast<float>(std::clamp((2.6 - since) / 0.6, 0.0, 1.0));
        const std::string head = "OBJETIVO CUMPLIDO";
        const float bw = std::max(u.Width(14.0f, talk.LastCompleted()), u.SpacedWidth(11.0f, head)) + 56.0f * s, bh = 40.0f * s;
        const float bx = (width - bw) * 0.5f, by = talk.Objective().empty() ? kObjectiveTop * s : below + 8.0f * s;
        u.d->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + bh), Rgba(4, 22, 30, 0.88f * fade));
        u.d->AddRect(ImVec2(bx, by), ImVec2(bx + bw, by + bh), Rgba(70, 232, 255, fade), 0.0f, 0, 1.5f * s);
        // Una marca de visto bueno, dibujada: la letra no la tiene.
        const float cx = bx + 20.0f * s, cy = by + bh * 0.5f;
        u.d->AddLine(ImVec2(cx - 7.0f * s, cy), ImVec2(cx - 2.0f * s, cy + 6.0f * s), Rgba(70, 232, 255, fade), 3.0f * s);
        u.d->AddLine(ImVec2(cx - 2.0f * s, cy + 6.0f * s), ImVec2(cx + 8.0f * s, cy - 7.0f * s), Rgba(70, 232, 255, fade), 3.0f * s);
        u.Spaced(bx + 38.0f * s, by + 4.0f * s, 11.0f, Rgba(70, 232, 255, fade), head);
        u.Label(bx + 38.0f * s, by + 19.0f * s, 14.0f, Rgba(255, 232, 188, fade), talk.LastCompleted());
        if (talk.Objective().empty()) below = std::max(below, by + bh);
    }
    return below;
}

// La guia del tutorial: un marco que late alrededor de lo que hay que usar y una flecha hacia el.
// Una opcion de la rueda con la rueda cerrada senala la T; una ventana plegada, su cabecera y como
// desplegarla. Lo que no esta en pantalla (la barra de teclas oculta, el radar en el minimalista)
// sale en una etiqueta bajo el objetivo. chipY: donde acaba el objetivo.
void GuideOverlay(const Ui& u, const Spots& spots, const Guidance& guide, bool wheelOpen, float width, float height, float chipY) {
    if (guide.highlight == Highlight::None) return;
    const float s = u.s;
    const HighlightTarget where = Locate(guide.highlight);
    Highlight shown = guide.highlight;
    std::string label = where.label;
    if (where.where == HighlightTarget::Where::Wheel && !wheelOpen) {
        shown = Highlight::KeyWheel;
        label = std::string("T, y en la rueda: ") + where.label;
    }
    if (shown == Highlight::PinnedContact && !spots[shown].seen) {
        shown = Highlight::KeyTarget;
        label = Locate(shown).label;
    }
    const Spots::Spot& spot = spots[shown];
    const float pulse = 0.5f + 0.5f * static_cast<float>(std::sin(u.t * 6.0));
    const ImU32 cyan = Rgba(70, 232, 255, 0.55f + 0.45f * pulse);

    if (!spot.seen) {
        const HighlightTarget there = Locate(shown);
        const std::string text = there.where == HighlightTarget::Where::Panel ? label + ": no está a la vista" : label;
        const float tw = u.Width(13.0f, text) + 28.0f * s, th = 26.0f * s;
        const float tx = (width - tw) * 0.5f, ty = chipY + 8.0f * s;
        u.d->AddRectFilled(ImVec2(tx, ty), ImVec2(tx + tw, ty + th), Rgba(4, 22, 30, 0.88f), th * 0.5f);
        u.d->AddRect(ImVec2(tx, ty), ImVec2(tx + tw, ty + th), cyan, th * 0.5f, 0, 1.6f * s);
        u.Center(width * 0.5f, ty + 5.0f * s, 13.0f, kSignal, text);
        return;
    }
    if (spot.folded) label = (u.in.cursor ? "Pulse la cabecera para desplegar: " : "C y clic en la cabecera: ") + label;
    // Dentro de la rueda abierta, el sector de la opcion ya late en cian (OptionWheel).
    if (where.where == HighlightTarget::Where::Wheel && wheelOpen && shown == guide.highlight) return;

    // El marco: tinta debajo, cian encima, y un eco que se expande. Sin redondear: una linea gruesa
    // con esquinas de pocos pixeles deja picos que cruzan el interior y tapan lo senalado.
    const float m = 5.0f * s;
    const ImVec2 a(spot.x0 - m, spot.y0 - m), b(spot.x1 + m, spot.y1 + m);
    u.d->AddRect(a, b, kInk, 0.0f, 0, 4.0f * s);
    u.d->AddRect(a, b, cyan, 0.0f, 0, 2.0f * s);
    const float ping = static_cast<float>(std::fmod(u.t * 1.2, 1.0)), grow = ping * 12.0f * s;
    u.d->AddRect(ImVec2(a.x - grow, a.y - grow), ImVec2(b.x + grow, b.y + grow), Rgba(70, 232, 255, 0.6f * (1.0f - ping)), 6.0f * s, 0, 1.2f * s);

    // La flecha llega desde el centro de la pantalla hasta el borde mas cercano del marco.
    const float cx = width * 0.5f, cy = height * 0.5f;
    const float tipX = std::clamp(cx, a.x - 4.0f * s, b.x + 4.0f * s), tipY = std::clamp(cy, a.y - 4.0f * s, b.y + 4.0f * s);
    float dx = tipX - cx, dy = tipY - cy;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len < 1.0f) {
        dx = 0.0f;
        dy = 1.0f;
    } else {
        dx /= len;
        dy /= len;
    }
    const float bob = (6.0f + 6.0f * pulse) * s, shaft = 34.0f * s;
    const ImVec2 tip(tipX - dx * bob, tipY - dy * bob);
    const ImVec2 base(tip.x - dx * shaft, tip.y - dy * shaft);
    const ImVec2 head(tip.x - dx * 12.0f * s, tip.y - dy * 12.0f * s);
    const ImVec2 l(head.x - dy * 8.0f * s, head.y + dx * 8.0f * s), r(head.x + dy * 8.0f * s, head.y - dx * 8.0f * s);
    u.d->AddLine(base, head, kInk, 7.0f * s);
    u.d->AddLine(base, head, kSignal, 3.0f * s);
    u.d->AddTriangleFilled(ImVec2(tip.x + dx * 2.0f * s, tip.y + dy * 2.0f * s), ImVec2(l.x - dy * 2.0f * s, l.y + dx * 2.0f * s), ImVec2(r.x + dy * 2.0f * s, r.y - dx * 2.0f * s), kInk);
    u.d->AddTriangleFilled(tip, l, r, kSignal);

    // La etiqueta, detras de la flecha y dentro de la pantalla.
    const float tw = u.Width(13.0f, label) + 20.0f * s, th = 24.0f * s;
    float lx = base.x - dx * 8.0f * s - tw * 0.5f, ly = base.y - dy * 8.0f * s - th * 0.5f;
    if (std::abs(dy) >= std::abs(dx)) ly = dy > 0.0f ? base.y - th - 6.0f * s : base.y + 6.0f * s;
    else lx = dx > 0.0f ? base.x - tw - 6.0f * s : base.x + 6.0f * s;
    lx = std::clamp(lx, 8.0f * s, width - tw - 8.0f * s);
    ly = std::clamp(ly, 8.0f * s, height - th - 8.0f * s);
    u.d->AddRectFilled(ImVec2(lx, ly), ImVec2(lx + tw, ly + th), Rgba(4, 22, 30, 0.88f), th * 0.5f);
    u.d->AddRect(ImVec2(lx, ly), ImVec2(lx + tw, ly + th), kSignalDim, th * 0.5f, 0, 1.0f * s);
    u.Label(lx + 10.0f * s, ly + 4.0f * s, 13.0f, kSignal, label);
}

constexpr float kScanWindowHeight = 124.0f;

// El barrido, en una ventana a la izquierda: un ecualizador que suena con lo que encuentra y una
// linea de progreso. Cada barra es un rumbo alrededor de la nave (de popa por babor a popa por
// estribor); cuando la linea pasa por el rumbo de una senal, su barra da un golpe. Las barras se
// agitan si la nave gira y crecen bajo el cursor. Devuelve la altura que ocupa.
float ScanWindow(const Ui& u, const GameSession& g, float x, float y) {
    if (!g.Scanning()) return 0.0f;
    const float s = u.s, w = kLeftWidth * s, h = kScanWindowHeight * s;
    const float progress = std::clamp(static_cast<float>(g.ScanProgress()), 0.0f, 1.0f);
    const float t = static_cast<float>(u.t);
    u.Panel(x, y, w, h, "SONDEO", "MICROONDAS / UV");

    const float ix = x + 16.0f * s, iw = w - 32.0f * s;
    const float base = y + 76.0f * s, tall = 40.0f * s;
    const float head = ix + iw * progress;

    // Golpes: el rumbo de cada senal al alcance, de 0 a 1 a lo ancho de la ventana.
    constexpr int kBars = 46;
    float hit[kBars] = {};
    int found = 0;
    const ShipState& ship = g.Ship();
    const Mat4d toShip = ship.orientation.Conjugate().ToMatrix();
    for (const Contact& c : g.Contacts()) {
        if (c.distance > g.ScanRange()) continue;
        const Vec3d rel = toShip.TransformDirection(c.position - ship.position);
        const float at = static_cast<float>(std::atan2(rel.x, rel.z)) / kTau + 0.5f;
        if (at > progress) continue;
        ++found;
        const float since = progress - at;  // cuanto hace que la linea paso por ahi
        const int bar = std::clamp(static_cast<int>(at * kBars), 0, kBars - 1);
        for (int k = -2; k <= 2; ++k) {
            const int b = bar + k;
            if (b < 0 || b >= kBars) continue;
            const float strength = (0.35f + 0.65f * std::exp(-since * 9.0f)) * (k == 0 ? 1.0f : k == -1 || k == 1 ? 0.55f : 0.22f);
            hit[b] = std::max(hit[b], strength);
        }
    }
    const float turning = static_cast<float>(std::clamp(Length(ship.angularRate) / std::max(g.ShipSpec().turnRate, 1e-6), 0.0, 1.0));
    const bool over = u.in.cursor && u.in.mouseX >= x && u.in.mouseX <= x + w && u.in.mouseY >= y && u.in.mouseY <= y + h;
    const float beat = std::pow(0.5f + 0.5f * std::sin(t * kTau * 2.1f), 8.0f);  // un pulso, como un bombo

    const float step = iw / static_cast<float>(kBars);
    for (int i = 0; i < kBars; ++i) {
        const float bx = ix + step * static_cast<float>(i);
        const float f = static_cast<float>(i);
        // Tres ondas que se cruzan: parece musica y nunca se repite igual.
        float level = 0.20f + 0.42f * (0.5f + 0.5f * std::sin(t * 6.3f + f * 0.83f)) * (0.5f + 0.5f * std::sin(t * 2.7f - f * 0.31f));
        level += 0.22f * beat * (0.5f + 0.5f * std::sin(f * 1.7f));
        level += turning * 0.30f * (0.5f + 0.5f * std::sin(t * 23.0f + f * 2.9f));
        if (over) level += 0.45f * std::exp(-std::pow((bx + step * 0.5f - u.in.mouseX) / (34.0f * s), 2.0f));
        level += hit[i] * 0.75f;
        const bool swept = bx + step * 0.5f <= head;
        if (!swept) level *= 0.6f;  // lo que falta por barrer escucha, mas bajo
        level = std::clamp(level, 0.05f, 1.0f);
        const float top = base - tall * level, bw = std::max(step - 2.0f * s, 1.0f);
        const ImU32 color = !swept ? Rgba(255, 150, 40, 0.30f) :hit[i] > 0.5f ? kSignal : hit[i] > 0.0f ? Rgba(70, 232, 255, 0.7f) : level > 0.55f ? kYellow : kAmber;
        u.d->AddRectFilled(ImVec2(bx, top), ImVec2(bx + bw, base), color);
        // Reflejo hacia abajo, mas corto y apagado.
        u.d->AddRectFilled(ImVec2(bx, base + 2.0f * s), ImVec2(bx + bw, base + 2.0f * s + tall * level * 0.28f), swept ? Rgba(255, 150, 40, 0.22f) : Rgba(255, 150, 40, 0.06f));
        if (swept && hit[i] > 0.5f) u.d->AddRectFilled(ImVec2(bx, top - 4.0f * s), ImVec2(bx + bw, top - 2.5f * s), kSignal);
    }

    // Osciloscopio sobre lo barrido: la senal en bruto, en violeta como el ultravioleta.
    ImVec2 wave[96];
    int points = 0;
    for (int i = 0; i < 96 && points < 96; ++i) {
        const float px = ix + iw * static_cast<float>(i) / 95.0f;
        if (px > head) break;
        const float bar = std::clamp((px - ix) / step, 0.0f, static_cast<float>(kBars - 1));
        const float amp = (6.0f + 14.0f * hit[static_cast<int>(bar)] + 6.0f * turning) * s;
        wave[points++] = ImVec2(px, base - tall * 0.5f + std::sin(px * 0.09f / s + t * 9.0f) * amp * (0.6f + 0.4f * std::sin(px * 0.013f / s - t * 3.0f)));
    }
    if (points > 1) u.d->AddPolyline(wave, points, Rgba(204, 132, 255, 0.55f), 0, 1.3f * s);

    // La linea de progreso, con marcas cada diez por ciento y la cabeza encendida.
    const float ly = y + 98.0f * s;
    u.d->AddLine(ImVec2(ix, ly), ImVec2(ix + iw, ly), kAmberFaint, 2.0f * s);
    for (int k = 0; k <= 10; ++k) {
        const float tx = ix + iw * static_cast<float>(k) / 10.0f;
        u.d->AddLine(ImVec2(tx, ly - (k % 5 == 0 ? 5.0f : 3.0f) * s), ImVec2(tx, ly + (k % 5 == 0 ? 5.0f : 3.0f) * s), tx <= head ? kAmber : kAmberDim, 1.0f);
    }
    u.d->AddLine(ImVec2(ix, ly), ImVec2(head, ly), Rgba(255, 228, 96, 0.25f), 7.0f * s);
    u.d->AddLine(ImVec2(ix, ly), ImVec2(head, ly), kYellow, 2.0f * s);
    u.d->AddLine(ImVec2(head, base - tall - 4.0f * s), ImVec2(head, ly), Rgba(255, 228, 96, 0.55f), 1.0f * s);
    const float glow = 0.6f + 0.4f * std::sin(t * 14.0f);
    u.d->AddCircleFilled(ImVec2(head, ly), 6.0f * s, Rgba(255, 228, 96, 0.25f * glow));
    u.d->AddQuadFilled(ImVec2(head, ly - 4.5f * s), ImVec2(head + 4.5f * s, ly), ImVec2(head, ly + 4.5f * s), ImVec2(head - 4.5f * s, ly), kYellow);

    const float ty = y + 105.0f * s;
    u.Label(ix, ty, 11.5f, kMuted, Format("Alcance %s   nivel %d", Distance(g.ScanRange()).c_str(), ship.scannerTier));
    u.Right(ix + iw, ty, 11.5f, found > 0 ? kSignal : kMuted, Format("%d %s   %.0f %%", found, found == 1 ? "eco" : "ecos", progress * 100.0f));
    return h;
}

// Las lineas que quedarian por encima de minY (una ventana ocupa ese sitio) no se pintan.
void Log(const Ui& u, const GameSession& g, float x, float y, float minY = 0.0f) {
    float line = y;
    for (const std::string& text : g.Log()) {
        if (line >= minY) u.Label(x, line, 12.5f, kText, text);
        line += 16.0f * u.s;
    }
}

// ---------------------------------------------------------------------------------------------
// Menu de inicio: una consola de navegacion, como la de Epsilon 0 pero mas cargada. A la izquierda
// la carta del sector y el archivo que se descifra; a la derecha, los botones; todo enmarcado.
// ---------------------------------------------------------------------------------------------

const ImU32 kHot = Rgba(255, 84, 24), kHotDim = Rgba(255, 84, 24, 0.38f), kCyan = Rgba(90, 225, 255), kCyanDim = Rgba(90, 225, 255, 0.32f);

// Numero entre 0 y 1 que sale siempre igual para el mismo n: el mapa no tiembla.
float Hash(int n) {
    unsigned x = static_cast<unsigned>(n) * 2654435761u + 0x9E3779B9u;
    x ^= x >> 15;
    x *= 2246822519u;
    x ^= x >> 13;
    return static_cast<float>(x & 0xFFFFFFu) / 16777215.0f;
}

// Los primeros n caracteres de un texto en UTF-8, sin partir una letra con tilde.
std::string FirstLetters(const std::string& text, int n) {
    std::size_t i = 0;
    for (int letters = 0; i < text.size() && letters < n; ++letters) {
        ++i;
        while (i < text.size() && (static_cast<unsigned char>(text[i]) & 0xC0) == 0x80) ++i;
    }
    return text.substr(0, i);
}

// Mayusculas en UTF-8, tildes y enes incluidas: en Latin-1, la minuscula es la mayuscula mas 0x20.
std::string Upper(const std::string& text) {
    std::string out = text;
    for (std::size_t i = 0; i < out.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(out[i]);
        if (c >= 'a' && c <= 'z') out[i] = static_cast<char>(c - 0x20);
        else if (c == 0xC3 && i + 1 < out.size()) {
            const unsigned char next = static_cast<unsigned char>(out[i + 1]);
            if (next >= 0xA0 && next <= 0xBE && next != 0xB7) out[i + 1] = static_cast<char>(next - 0x20);
            ++i;
        }
    }
    return out;
}

// Texto que salta de linea al llegar al ancho dado.
void Wrapped(const Ui& u, float x, float y, float size, float width, ImU32 color, const std::string& text) {
    u.d->AddText(u.text, size * u.s, ImVec2(std::floor(x) + 1.0f, std::floor(y) + 1.0f), kShadow, text.c_str(), nullptr, width);
    u.d->AddText(u.text, size * u.s, ImVec2(std::floor(x), std::floor(y)), color, text.c_str(), nullptr, width);
}

// El simbolo de infinito del juego: dos ganchos con chaflan, uno el giro de 180 grados del otro, que
// forman un infinito angular de tres de ancho por uno de alto. Cada gancho abre un corchete junto
// al centro, donde hay un infinito pequeno, y deja su extremo suelto. Cuatro trazos sueltos hacen
// de esquinas y otros dos de chaflanes. Todo con linea fina, simetrico por el giro de 180 grados.
// (cx, cy) es el centro y h el alto. Va derecho: slant y base lo inclinarian como el texto, pero asi pierde la simetria.
void InfinityMark(const Ui& u, float cx, float cy, float h, float slant, float base, ImU32 color) {
    const float thick = std::max(1.0f, h * 0.035f);
    const auto at = [&](float nx, float ny) {
        const float x = cx + nx * h, y = cy + ny * h;
        return ImVec2(x + (base - y) * slant, y);
    };
    const auto line = [&](std::initializer_list<std::array<float, 2>> pts, float sign, bool closed, ImU32 col) {
        ImVec2 p[8];
        int n = 0;
        for (const auto& q : pts) p[n++] = at(q[0] * sign, q[1] * sign);
        u.d->AddPolyline(p, n, col, closed ? ImDrawFlags_Closed : ImDrawFlags_None, thick);
    };
    for (const float sign : {1.0f, -1.0f}) {
        line({{-0.30f, 0.14f}, {-0.30f, -0.20f}, {0.00f, -0.50f}, {1.50f, -0.50f}, {1.50f, 0.50f}, {1.10f, 0.50f}}, sign, false, color);
        // Trazos sueltos: uno en la esquina de fuera, perpendicular a su diagonal, y otro junto al chaflan.
        const float pulse = 0.45f + 0.55f * static_cast<float>(std::sin(u.t * 2.6 + (sign > 0 ? 0.0 : 1.7)));
        const ImU32 dash = WithAlpha(color, pulse);
        line({{1.20f, -0.38f}, {1.36f, -0.22f}}, sign, false, dash);
        line({{0.12f, -0.30f}, {0.24f, -0.42f}}, sign, false, dash);
    }
    // El infinito pequeno del centro, que late.
    const float beat = 0.6f + 0.4f * static_cast<float>(std::sin(u.t * 3.4));
    line({{0.0f, 0.0f}, {0.07f, -0.11f}, {0.15f, -0.11f}, {0.21f, 0.0f}, {0.15f, 0.11f}, {0.07f, 0.11f}}, 1.0f, true, WithAlpha(color, beat));
    line({{0.0f, 0.0f}, {0.07f, -0.11f}, {0.15f, -0.11f}, {0.21f, 0.0f}, {0.15f, 0.11f}, {0.07f, 0.11f}}, -1.0f, true, WithAlpha(color, beat));
}

// Dos lineas sobre el logotipo y dos debajo que se van contrayendo hacia el centro, cada una a su
// ritmo, y vuelven a abrirse de golpe. mid es el centro, half la mitad de su largo maximo.
void ContractingLines(const Ui& u, float mid, float half, float top, float bottom, float slant, float base) {
    const float s = u.s;
    for (int side = 0; side < 2; ++side) {
        for (int j = 0; j < 2; ++j) {
            const float phase = static_cast<float>(std::fmod(u.t * 0.42 + j * 0.5 + side * 0.17, 1.0));
            const float len = half * (1.0f - phase * phase);  // despacio al principio, rapido al final
            const float y = side == 0 ? top - (7.0f + 6.0f * j) * s : bottom + (7.0f + 6.0f * j) * s;
            const float shear = (base - y) * slant;
            const ImU32 col = WithAlpha(j == 0 ? kAmber : kHot, 1.0f - 0.55f * phase);
            u.d->AddLine(ImVec2(mid - len + shear, y), ImVec2(mid + len + shear, y), col, std::max(1.0f, 1.6f * s));
        }
    }
}

// El logotipo de Epsilon Infinite, en Epsilon Xeno: letra ancha, espaciada y de holograma, que ya viene
// estirada y con su barra de escritura ajena bajo cada letra. Aqui solo se inclina hacia delante,
// como si fuera rapido, y se le puede dar un estiramiento extra (stretch) desde x, que es su borde
// izquierdo o, con centered, su centro.
void Logo(const Ui& u, float x, float y, float size, bool centered) {
    const std::string title = "EPSILON";
    const float stretch = 1.0f, slant = 0.22f;
    const float width = u.WidthIn(u.logo, size, title);
    const float left = std::floor(centered ? x - width * 0.5f : x), top = std::floor(y);
    const float baseline = top + size * u.s * 0.8f;
    const auto draw = [&](float dx, float dy, ImU32 color, std::uint32_t seed) {
        const int first = u.d->VtxBuffer.Size;
        GlitchText(u.d, u.logo, size * u.s, ImVec2(left + dx, top + dy), color, title.c_str(), u.t, 1.0f, seed);
        for (int i = first; i < u.d->VtxBuffer.Size; ++i) {
            ImVec2& p = u.d->VtxBuffer[i].pos;
            p.x = x + (p.x - x) * stretch + (baseline - p.y) * slant;
        }
    };
    draw(4.0f, 4.0f, kShadow, 7u);
    // Un eco rojo detras, con sus propios cortes: la imagen vibra y, en cada fogonazo, se separa.
    draw(-2.0f - 9.0f * GlitchBurst(u.t, 19u), 0.0f, kHotDim, 19u);
    draw(0.0f, 0.0f, kAmber, 7u);

    // Letras: de la altura de las mayusculas (0.19 del cuerpo bajo el borde de arriba) a sus barras.
    const float inkTop = top + 0.19f * size * u.s, inkBottom = top + 0.95f * size * u.s;
    ContractingLines(u, left + width * 0.5f, width * 0.5f * stretch + size * u.s * 0.2f, inkTop, inkBottom, slant, baseline);
    const float h = 0.80f * size * u.s;
    const float cx = left + width * stretch + 0.45f * size * u.s + 1.5f * h, cy = 0.5f * (inkTop + inkBottom);
    InfinityMark(u, cx - 2.0f - 9.0f * GlitchBurst(u.t, 19u), cy, h, 0.0f, baseline, kHotDim);
    InfinityMark(u, cx, cy, h, 0.0f, baseline, kAmber);
}

// Paralelogramo inclinado hacia delante, como el logotipo: la forma de los botones del menu.
void Slanted(const Ui& u, float x, float y, float w, float h, ImU32 fill, ImU32 edge, float thick) {
    const float lean = u.curve > 0.0f ? 0.0f : h * 0.35f;  // en el visor, rectos
    const ImVec2 p[4] = {{x + lean, y}, {x + w, y}, {x + w - lean, y + h}, {x, y + h}};
    u.d->AddConvexPolyFilled(p, 4, fill);
    u.d->AddPolyline(p, 4, edge, ImDrawFlags_Closed, thick);
}

// Boton grande del menu. Entra deslizandose, por orden, al abrir la pagina.
void MenuButton(const Ui& u, float x, float y, float w, float h, const std::string& caption, const std::string& detail, const char* key, HudAction action, int order, bool enabled = true) {
    const float s = u.s;
    const float arrive = std::clamp(static_cast<float>((u.in.pageClock - 0.05 * order) / 0.28), 0.0f, 1.0f);
    const float ease = 1.0f - (1.0f - arrive) * (1.0f - arrive);
    x += (1.0f - ease) * 90.0f * s;
    if (arrive <= 0.0f) return;
    const bool hover = enabled && u.Hover(x, y, w, h);
    const float pulse = 0.5f + 0.5f * static_cast<float>(std::sin(u.t * 5.0));
    Slanted(u, x, y, w, h, hover ? Rgba(255, 110, 24, 0.30f + 0.08f * pulse) : Rgba(40, 14, 4, 0.78f), !enabled ? kAmberFaint : hover ? kYellow : kAmberDim, (hover ? 2.0f : 1.2f) * s);
    // Una franja caliente en el borde de entrada, y un marcador delante del elegido.
    const float lean = u.curve > 0.0f ? 0.0f : h * 0.35f;
    u.d->AddQuadFilled(ImVec2(x + lean, y), ImVec2(x + lean + 6.0f * s, y), ImVec2(x + 6.0f * s, y + h), ImVec2(x, y + h), hover ? kYellow : kHot);
    if (hover) u.d->AddRectFilled(ImVec2(x - 18.0f * s, y + h * 0.5f - 5.0f * s), ImVec2(x - 8.0f * s, y + h * 0.5f + 5.0f * s), kYellow);
    const ImU32 color = !enabled ? kMuted : hover ? kYellow : kText;
    const bool twoLines = !detail.empty();
    u.Spaced(x + lean + 18.0f * s, y + (twoLines ? 8.0f : (h / s - 17.0f) * 0.5f) * s, 17.0f, color, caption);
    if (twoLines) u.Label(x + lean + 10.0f * s, y + h - 21.0f * s, 11.5f, hover ? kText : kMuted, detail);
    if (key) u.Right(x + w - lean - 6.0f * s, y + 9.0f * s, 11.5f, hover ? kYellow : kMuted, key);
    if (hover && u.in.clicked) u.actions.push_back(action);
}

// Lineas del visor: rojizas y apenas visibles.
const ImU32 kVisor = Rgba(255, 70, 56, 0.16f), kVisorDim = Rgba(255, 70, 56, 0.08f), kVisorLit = Rgba(255, 90, 70, 0.42f);


// Forma del visor: una superelipse, de arriba casi plana y esquinas redondeadas, como una careta.
// a es el angulo y scale cuanto se abre respecto al borde del cristal.
ImVec2 VisorPoint(float cx, float cy, float rx, float ry, float a, float scale) {
    constexpr float kPower = 2.0f / 3.6f;  // exponente 3.6: entre elipse (2) y rectangulo
    const float c = std::cos(a), sn = std::sin(a);
    const float x = std::copysign(std::pow(std::abs(c), kPower), c), y = std::copysign(std::pow(std::abs(sn), kPower), sn);
    return ImVec2(cx + x * rx * scale, cy + y * ry * scale);
}

// Pasa al color del visor lo dibujado desde first con los colores calidos de la interfaz: lo
// claro (texto, elegido) queda casi blanco, lo medio en rojo tenue y los fondos en rojo muy oscuro
// y mas transparentes. Los colores frios (cian, violeta) no se tocan.
void TintHologram(const Ui& u, int first) {
    for (int i = first; i < u.d->VtxBuffer.Size; ++i) {
        ImU32& c = u.d->VtxBuffer[i].col;
        const int r = static_cast<int>(c & 0xFF), g = static_cast<int>((c >> 8) & 0xFF), b = static_cast<int>((c >> 16) & 0xFF);
        float a = static_cast<float>((c >> 24) & 0xFF) / 255.0f;
        if (b > r) continue;  // frio: se queda
        int nr, ng, nb;
        if (r < 90) {  // fondo
            nr = r / 2 + 4; ng = r / 8; nb = r / 8;
            a *= 0.6f;
        } else if (g > 200) {  // texto claro y lo elegido
            nr = 244; ng = 232; nb = 224;
        } else if (g > 130) {  // ambar: lineas y titulos
            nr = 255; ng = 96; nb = 80;
            a *= 0.75f;
        } else {  // naranja intenso: los rellenos (semitransparentes) se quedan en un velo
            nr = 255; ng = 70; nb = 56;
            a *= a < 0.7f ? 0.35f : 0.6f;
        }
        c = static_cast<ImU32>(nr) | (static_cast<ImU32>(ng) << 8) | (static_cast<ImU32>(nb) << 16) | (static_cast<ImU32>(std::clamp(a, 0.0f, 1.0f) * 255.0f) << 24);
    }
}

// El holograma va proyectado en el cristal curvo: todo lo dibujado desde first se abomba hacia
// fuera desde el centro, como en un visor. Las lineas rectas se ven curvas solo por esto.
void CurveHologram(const Ui& u, int first) {
    const float cx = u.curveW * 0.5f, cy = u.curveH * 0.5f;
    for (int i = first; i < u.d->VtxBuffer.Size; ++i) {
        ImVec2& p = u.d->VtxBuffer[i].pos;
        const float nx = (p.x - cx) / cx, ny = (p.y - cy) / cy;
        const float bend = 1.0f + u.curve * (nx * nx + ny * ny);
        p.x = cx + (p.x - cx) * bend;
        p.y = cy + (p.y - cy) * bend;
    }
}

// El visor de un casco: los bordes se oscurecen con la forma de una careta y unos arcos finos
// marcan el cristal.
void HelmetVisor(const Ui& u, float width, float height) {
    const float s = u.s, cx = width * 0.5f, cy = height * 0.5f;
    const float rx = width * 0.50f, ry = height * 0.47f;
    // Oscurecido continuo: una malla de anillos que comparten vertices, con el color interpolado
    // entre ellos, para que no se vean escalones.
    {
        constexpr int kRings = 24, kSegs = 160;
        const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
        const auto ringAlpha = [](int i) {
            const float f = static_cast<float>(i) / kRings;
            const float g = std::min(1.0f, f * 1.5f);
            return 0.96f * g * g * (3.0f - 2.0f * g);
        };
        u.d->PrimReserve(kRings * kSegs * 6, (kRings + 1) * kSegs);
        const ImDrawIdx base = static_cast<ImDrawIdx>(u.d->_VtxCurrentIdx);
        for (int i = 0; i <= kRings; ++i) {
            const float grow = 0.84f + 0.50f * static_cast<float>(i) / kRings;
            const ImU32 col = Rgba(4, 1, 1, ringAlpha(i));
            for (int k = 0; k < kSegs; ++k) u.d->PrimWriteVtx(VisorPoint(cx, cy, rx, ry, kTau * static_cast<float>(k) / kSegs, grow), uv, col);
        }
        for (int i = 0; i < kRings; ++i) {
            for (int k = 0; k < kSegs; ++k) {
                const int k1 = (k + 1) % kSegs;
                const ImDrawIdx a = static_cast<ImDrawIdx>(base + i * kSegs + k), b = static_cast<ImDrawIdx>(base + i * kSegs + k1);
                const ImDrawIdx c = static_cast<ImDrawIdx>(base + (i + 1) * kSegs + k), e = static_cast<ImDrawIdx>(base + (i + 1) * kSegs + k1);
                u.d->PrimWriteIdx(a); u.d->PrimWriteIdx(b); u.d->PrimWriteIdx(e);
                u.d->PrimWriteIdx(a); u.d->PrimWriteIdx(e); u.d->PrimWriteIdx(c);
            }
        }
    }
    // El cristal: el borde de la careta, partido, y dos tramos mas gruesos arriba.
    (void)s;
    // Lineas rectas de cristal partido, que cruzan el visor de lado a lado.
    u.d->AddLine(ImVec2(0, height * 0.18f), ImVec2(width, height * 0.06f), kVisorDim);
    u.d->AddLine(ImVec2(width * 0.08f, height), ImVec2(width * 0.62f, 0), kVisorDim);
    u.d->AddLine(ImVec2(0, height * 0.86f), ImVec2(width, height * 0.92f), kVisorDim);
}


// Un corchete de esquina: brazo horizontal y vertical desde (x, y) hacia (dx, dy).
void Bracket(const Ui& u, float x, float y, float dx, float dy, float arm, ImU32 color, float thick) {
    u.d->AddLine(ImVec2(x, y), ImVec2(x + arm * dx, y), color, thick);
    u.d->AddLine(ImVec2(x, y), ImVec2(x, y + arm * dy), color, thick);
}

// Glifos ajenos (Epsilon Holo) que cambian de vez en cuando, como en un terminal que no es humano.
std::string Glyphs(int seed, int count) {
    std::string out;
    for (int i = 0; i < count; ++i) out += static_cast<char>('A' + static_cast<int>(Hash(seed * 31 + i) * 26.0f));
    return out;
}

// El escaneo de la nebulosa: una mira que salta de un punto a otro, se cierra sobre el y lo marca;
// lineas de referencia de lado a lado, una barra que barre y marcadores que parpadean.
void NebulaScan(const Ui& u, float width, float height) {
    const float s = u.s, t = static_cast<float>(u.t);
    // Cada blanco dura 4 s: se desplaza, se cierra y se fija.
    constexpr float kCycle = 4.0f;
    const int target = static_cast<int>(t / kCycle);
    const float phase = std::fmod(t, kCycle) / kCycle;
    const auto spot = [&](int n) { return ImVec2(width * (0.42f + 0.40f * Hash(n * 13 + 1)), height * (0.22f + 0.52f * Hash(n * 17 + 5))); };
    const ImVec2 from = spot(target - 1), to = spot(target);
    const float travel = std::clamp(phase / 0.25f, 0.0f, 1.0f);
    const float ease = travel * travel * (3.0f - 2.0f * travel);
    const ImVec2 f(from.x + (to.x - from.x) * ease, from.y + (to.y - from.y) * ease);

    // Lineas de referencia que pasan por la mira.
    u.d->AddLine(ImVec2(0, f.y), ImVec2(width, f.y), kVisorDim);
    u.d->AddLine(ImVec2(f.x, 0), ImVec2(f.x, height), kVisorDim);
    u.d->AddLine(ImVec2(0, 0), f, kVisorDim);
    for (float x = std::fmod(f.x, 40.0f * s); x < width; x += 40.0f * s) u.d->AddLine(ImVec2(x, f.y - 3.0f * s), ImVec2(x, f.y + 3.0f * s), kVisorDim);

    // La mira se cierra sobre el blanco y, fija, lo rodea con un cuadro y su ficha.
    const float close = std::clamp((phase - 0.25f) / 0.25f, 0.0f, 1.0f);
    const float box = (110.0f - 70.0f * close * close) * s;
    const bool locked = close >= 1.0f;
    const ImU32 col = locked ? kVisorLit : kVisor;
    const float arm = 14.0f * s;
    Bracket(u, f.x - box, f.y - box, 1, 1, arm, col, 1.4f * s);
    Bracket(u, f.x + box, f.y - box, -1, 1, arm, col, 1.4f * s);
    Bracket(u, f.x - box, f.y + box, 1, -1, arm, col, 1.4f * s);
    Bracket(u, f.x + box, f.y + box, -1, -1, arm, col, 1.4f * s);
    u.d->AddLine(ImVec2(f.x - 4.0f * s, f.y), ImVec2(f.x + 4.0f * s, f.y), col);
    u.d->AddLine(ImVec2(f.x, f.y - 4.0f * s), ImVec2(f.x, f.y + 4.0f * s), col);
    if (locked) {
        // Cuadro interior que parpadea al fijar y la ficha con su linea guia.
        if (std::fmod(t, 0.3f) < 0.2f || phase > 0.6f) u.d->AddRect(ImVec2(f.x - 8.0f * s, f.y - 8.0f * s), ImVec2(f.x + 8.0f * s, f.y + 8.0f * s), kVisorLit);
        const float reveal = std::clamp((phase - 0.5f) / 0.2f, 0.0f, 1.0f);
        const ImVec2 tag(f.x + box + 30.0f * s, f.y - box - 20.0f * s);
        u.d->AddLine(ImVec2(f.x + box, f.y - box), ImVec2(f.x + box + 30.0f * s * reveal, f.y - box - 20.0f * s * reveal), kVisor);
        if (reveal >= 1.0f) {
            u.d->AddLine(tag, ImVec2(tag.x + 150.0f * s, tag.y), kVisor);
            u.d->AddText(u.alien, 15.0f * s, ImVec2(tag.x, tag.y - 20.0f * s), kVisorLit, Glyphs(target, 5).c_str());
            u.Label(tag.x, tag.y + 4.0f * s, 10.5f, Rgba(255, 140, 120, 0.55f), FirstLetters(Format("OBJ-%03d  DENS %.2f  T %04d K", target % 1000, 0.1f + Hash(target) * 0.9f, 400 + static_cast<int>(Hash(target + 3) * 9000.0f)), static_cast<int>((phase - 0.7f) * 160.0f) + 1));
            // Barras de lectura cortas, como en un analisis.
            for (int k = 0; k < 4; ++k) {
                const float w = (20.0f + 90.0f * Hash(target * 5 + k + static_cast<int>(t * 4.0f) % 3)) * s;
                u.d->AddLine(ImVec2(tag.x, tag.y + (22.0f + 6.0f * k) * s), ImVec2(tag.x + w, tag.y + (22.0f + 6.0f * k) * s), k == 1 ? Rgba(255, 120, 90, 0.40f) : kVisor, 2.0f * s);
            }
        }
    }

    // Barra de barrido que baja por toda la pantalla.
    const float band = std::fmod(t * 0.09f, 1.0f) * height;
    u.d->AddRectFilledMultiColor(ImVec2(0, band - 60.0f * s), ImVec2(width, band), Rgba(255, 60, 40, 0.0f), Rgba(255, 60, 40, 0.0f), Rgba(255, 60, 40, 0.035f), Rgba(255, 60, 40, 0.035f));
    u.d->AddLine(ImVec2(0, band), ImVec2(width, band), kVisor);

    // Marcadores sueltos: pequenos cuadros que se encienden y apagan con su codigo.
    for (int i = 0; i < 9; ++i) {
        const float x = width * (0.36f + 0.58f * Hash(i * 7 + 400)), y = height * (0.10f + 0.80f * Hash(i * 11 + 401));
        const float on = std::sin(t * (0.7f + Hash(i + 402)) + i * 1.7f);
        if (on < 0.2f) continue;
        const float r = 5.0f * s;
        u.d->AddRect(ImVec2(x - r, y - r), ImVec2(x + r, y + r), WithAlpha(kVisorLit, 0.4f + 0.6f * (on - 0.2f)));
        u.d->AddText(u.alien, 11.0f * s, ImVec2(x + 9.0f * s, y - 7.0f * s), kVisor, Glyphs(i + static_cast<int>(t * 0.5f), 3).c_str());
    }

    // Columna de lecturas a la derecha, junto al borde del casco.
    const int tick = static_cast<int>(t * 2.0f);
    for (int i = 0; i < 10; ++i) {
        const int n = tick + i;
        const float y = height * 0.30f + i * 14.0f * s;
        u.Right(width - 60.0f * s, y, 9.5f, i == 9 ? kVisorLit : kVisor, Format("%02X%02X  %05.1f", static_cast<int>(Hash(n) * 255.0f), static_cast<int>(Hash(n + 1) * 255.0f), Hash(n + 2) * 999.0f));
    }
}

// Opcion del menu principal: solo texto, como en un visor. La elegida se aclara y avanza un poco.
void MenuItem(const Ui& u, float x, float y, const std::string& caption, const std::string& detail, HudAction action, int order, std::string& hint, bool enabled = true) {
    const float s = u.s;
    const float arrive = std::clamp(static_cast<float>((u.in.pageClock - 0.05 * order) / 0.30), 0.0f, 1.0f);
    if (arrive <= 0.0f) return;
    const float size = 20.0f, h = 30.0f * s, w = 360.0f * s;
    const bool hover = enabled && u.Hover(x - 20.0f * s, y - 4.0f * s, w, h);
    const float dx = (hover ? 14.0f : 0.0f) * s - (1.0f - arrive) * 30.0f * s;
    const ImU32 color = !enabled ? Rgba(200, 170, 160, 0.30f) : hover ? Rgba(255, 244, 236) : WithAlpha(Rgba(236, 222, 210), 0.72f * arrive);
    if (hover) {
        u.d->AddRectFilledMultiColor(ImVec2(x - 20.0f * s, y - 4.0f * s), ImVec2(x + w, y + h - 4.0f * s), Rgba(255, 70, 56, 0.16f), Rgba(255, 70, 56, 0.0f), Rgba(255, 70, 56, 0.0f), Rgba(255, 70, 56, 0.16f));
        u.d->AddRectFilled(ImVec2(x - 20.0f * s, y - 4.0f * s), ImVec2(x - 17.0f * s, y + h - 4.0f * s), kVisorLit);
        hint = detail;
    }
    u.Spaced(x + dx, y, size, color, caption);
    if (hover && u.in.clicked) u.actions.push_back(action);
}

// Fondo de las paginas de menu (configuracion, ajustes): un velo oscuro, sin el visor.
void MenuBackdrop(const Ui& u, float width, float height) {
    const float s = u.s;
    u.d->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(width, height), Rgba(46, 10, 2, 0.80f), Rgba(14, 4, 2, 0.50f), Rgba(10, 3, 2, 0.62f), Rgba(52, 12, 2, 0.86f));
    for (float y = 0.0f; y < height; y += 3.0f * s) u.d->AddLine(ImVec2(0, y), ImVec2(width, y), Rgba(0, 0, 0, 0.16f));
    const float band = static_cast<float>(std::fmod(u.t * 70.0, static_cast<double>(height) + 200.0)) - 100.0f;
    u.d->AddRectFilledMultiColor(ImVec2(0, band), ImVec2(width, band + 90.0f * s), Rgba(255, 120, 30, 0.0f), Rgba(255, 120, 30, 0.0f), Rgba(255, 120, 30, 0.07f), Rgba(255, 120, 30, 0.07f));

    const float x1 = 22.0f * s, y1 = 22.0f * s, x2 = width - 22.0f * s, y2 = height - 22.0f * s;
    const float arm = 200.0f * s, cut = 26.0f * s, thick = 3.0f * s;
    const auto corner = [&](float cx, float cy, float dx, float dy) {
        u.d->AddTriangleFilled(ImVec2(cx, cy), ImVec2(cx + cut * dx, cy), ImVec2(cx, cy + cut * dy), kHot);
        u.d->AddLine(ImVec2(cx + cut * dx, cy), ImVec2(cx + arm * dx, cy), kAmber, thick);
        u.d->AddLine(ImVec2(cx, cy + cut * dy), ImVec2(cx, cy + arm * dy), kAmber, thick);
    };
    corner(x1, y1, 1, 1);
    corner(x2, y1, -1, 1);
    corner(x1, y2, 1, -1);
    corner(x2, y2, -1, -1);
    u.d->AddLine(ImVec2(x1 + arm + 20.0f * s, y1 + 2.0f * s), ImVec2(x2 - arm - 20.0f * s, y1 + 2.0f * s), kAmberFaint);
    u.d->AddLine(ImVec2(x1 + arm + 20.0f * s, y2 - 2.0f * s), ImVec2(x2 - arm - 20.0f * s, y2 - 2.0f * s), kAmberFaint);
    for (float x = x1 + arm + 40.0f * s; x < x2 - arm - 20.0f * s; x += 32.0f * s) u.d->AddLine(ImVec2(x, y1 + 2.0f * s), ImVec2(x, y1 + 8.0f * s), kAmberDim);
}

// Alto de la configuracion, sin escalar: la interfaz y la letra, la calidad, la pantalla y el volumen.
constexpr float SettingsHeight() { return 604.0f; }

// La configuracion: en el menu de inicio y en la pausa. Devuelve su alto.
float SettingsPanel(const Ui& u, float x, float y, float w, bool fromPause) {
    const float s = u.s;
    const GameSettings& settings = u.in.settings;
    const QualityProfile& profile = Profile(settings.quality);
    const float h = SettingsHeight() * s;
    u.Panel(x, y, w, h, "AJUSTES DEL SISTEMA", "SE GUARDAN PARA TODAS LAS PARTIDAS");
    const float ix = x + 18.0f * s, iw = w - 36.0f * s;
    float line = y + 40.0f * s;

    // Una fila de botones inclinados; el activo, encendido.
    const auto choices = [&](int count, int active, float bh, auto caption, auto action) {
        const float cgap = 8.0f * s, cw = (iw - cgap * static_cast<float>(count - 1)) / static_cast<float>(count);
        for (int i = 0; i < count; ++i) {
            const float bx = ix + (cw + cgap) * static_cast<float>(i);
            const bool on = i == active;
            const bool hover = u.Hover(bx, line, cw, bh);
            // En el visor el elegido no se rellena de claro (sus letras se perdian sobre el gas): placa
            // oscura, marco grueso y letra clara, que se distingue por el marco.
            const ImU32 onFill = u.curve > 0.0f ? Rgba(46, 12, 4, 0.86f) : Rgba(255, 110, 24, 0.42f);
            Slanted(u, bx, line, cw, bh, on ? onFill : hover ? Rgba(255, 150, 40, 0.20f) : Rgba(40, 14, 4, 0.78f), on ? kYellow : hover ? kAmber : kAmberDim, (on ? 2.0f : 1.2f) * s);
            u.Center(bx + cw * 0.5f, line + (bh / s - 15.0f) * 0.5f * s, 13.5f, on ? kYellow : hover ? kText : kMuted, caption(i));
            if (hover && u.in.clicked && !on) u.actions.push_back(action(i));
        }
        line += bh + 10.0f * s;
    };

    // La interfaz: lo primero, porque es lo que mas cambia la partida.
    u.Spaced(ix, line, 13.0f, kAmber, "INTERFAZ");
    u.Right(ix + iw, line + 1.0f * s, 11.0f, kMuted, settings.Minimal() ? "Porcentajes y letra grande" : "Unidades reales y gráficas");
    line += 22.0f * s;
    choices(2, settings.Minimal() ? 0 : 1, 36.0f * s, [](int i) { return std::string(i == 0 ? "MINIMALISTA" : "EXPERTA"); },
            [](int i) { return HudAction{HudActionType::SetUiStyle, i}; });
    u.Spaced(ix, line, 13.0f, kAmber, "TAMAÑO DE LETRA");
    u.Right(ix + iw, line + 1.0f * s, 11.0f, kMuted, "Toda la interfaz crece con ella");
    line += 22.0f * s;
    int scale = 0;
    for (int i = 0; i < kUiScaleCount; ++i)
        if (settings.uiScale >= kUiScales[i]) scale = i;
    choices(kUiScaleCount, scale, 32.0f * s, [](int i) { return Format("%d %%", kUiScales[i]); }, [](int i) { return HudAction{HudActionType::UiScale, i}; });
    line += 6.0f * s;

    u.Spaced(ix, line, 13.0f, kAmber, "CALIDAD GRÁFICA");
    line += 24.0f * s;
    const int count = static_cast<int>(GraphicsQuality::Count);
    const float gap = 8.0f * s, bw = (iw - gap * static_cast<float>(count - 1)) / static_cast<float>(count), bh = 40.0f * s;
    for (int i = 0; i < count; ++i) {
        const GraphicsQuality q = static_cast<GraphicsQuality>(i);
        const float bx = ix + (bw + gap) * static_cast<float>(i);
        const bool active = q == settings.quality && !settings.Custom();
        const bool hover = u.Hover(bx, line, bw, bh);
        Slanted(u, bx, line, bw, bh, active ? (u.curve > 0.0f ? Rgba(46, 12, 4, 0.86f) : Rgba(255, 110, 24, 0.42f)) : hover ? Rgba(255, 150, 40, 0.20f) : Rgba(40, 14, 4, 0.78f), active ? kYellow : hover ? kAmber : kAmberDim, (active ? 2.0f : 1.2f) * s);
        u.Center(bx + bw * 0.5f, line + 11.0f * s, 14.0f, active ? kYellow : hover ? kText : kMuted, Profile(q).name);
        if (hover && u.in.clicked) u.actions.push_back({HudActionType::Quality, i});
    }
    line += bh + 12.0f * s;
    const GraphicsOptions& g = settings.graphics;
    Wrapped(u, ix, line, 12.5f, iw, kText, settings.Custom() ? "Personalizada: las opciones se han cambiado una a una en GRÁFICOS. Elegir una calidad las vuelve a poner todas." : profile.description);
    line += 38.0f * s;
    u.Label(ix, line, 11.5f, kMuted, Format("Escena al %d %%   Bloom %s   Grano %s   Sombras %s", g.renderScale, g.bloom ? "sí" : "no", g.film ? "sí" : "no", g.shadows ? "sí" : "no"));
    line += 30.0f * s;

    const auto toggle = [&](const char* name, bool on, HudActionType action) {
        const bool hover = u.Hover(ix, line, iw, 34.0f * s);
        u.d->AddRectFilled(ImVec2(ix, line), ImVec2(ix + iw, line + 34.0f * s), hover ? Rgba(255, 150, 40, 0.16f) : Rgba(255, 150, 40, 0.05f));
        u.d->AddRect(ImVec2(ix, line), ImVec2(ix + iw, line + 34.0f * s), hover ? kAmber : kAmberFaint);
        u.Spaced(ix + 12.0f * s, line + 9.0f * s, 13.0f, hover ? kYellow : kText, name);
        const float sw = 60.0f * s, sx = ix + iw - sw - 10.0f * s;
        Slanted(u, sx, line + 6.0f * s, sw, 22.0f * s, on ? Rgba(255, 110, 24, 0.55f) : Rgba(40, 14, 4, 0.9f), on ? kYellow : kAmberDim, 1.2f * s);
        u.Center(sx + sw * 0.5f, line + 9.0f * s, 12.5f, on ? kYellow : kMuted, on ? "SÍ" : "NO");
        if (hover && u.in.clicked) u.actions.push_back({action});
        line += 42.0f * s;
    };
    toggle("PANTALLA COMPLETA", settings.fullscreen, HudActionType::ToggleFullscreen);
    toggle("SINCRONIZACIÓN VERTICAL", settings.vsync, HudActionType::ToggleVsync);

    // Volumen de los sonidos de la interfaz: cinco niveles.
    u.Spaced(ix, line, 13.0f, kAmber, "VOLUMEN DE LA INTERFAZ");
    line += 22.0f * s;
    const int levels = 5;
    const float vgap = 6.0f * s, vw = (iw - vgap * static_cast<float>(levels - 1)) / static_cast<float>(levels), vh = 30.0f * s;
    for (int i = 0; i < levels; ++i) {
        const int value = i * 25;
        const float bx = ix + (vw + vgap) * static_cast<float>(i);
        const bool active = settings.uiVolume == value;
        const bool hover = u.Hover(bx, line, vw, vh);
        Slanted(u, bx, line, vw, vh, active ? (u.curve > 0.0f ? Rgba(46, 12, 4, 0.86f) : Rgba(255, 110, 24, 0.42f)) : hover ? Rgba(255, 150, 40, 0.20f) : Rgba(40, 14, 4, 0.78f), active ? kYellow : hover ? kAmber : kAmberDim, (active ? 2.0f : 1.2f) * s);
        u.Center(bx + vw * 0.5f, line + 8.0f * s, 12.5f, active ? kYellow : hover ? kText : kMuted, value == 0 ? std::string("NO") : Format("%d %%", value));
        if (hover && u.in.clicked) u.actions.push_back({HudActionType::UiVolume, i});
    }
    line += vh + 8.0f * s;

    // Volumen de la musica: los mismos cinco niveles.
    u.Spaced(ix, line, 13.0f, kAmber, "VOLUMEN DE LA MÚSICA");
    line += 22.0f * s;
    for (int i = 0; i < levels; ++i) {
        const int value = i * 25;
        const float bx = ix + (vw + vgap) * static_cast<float>(i);
        const bool active = settings.musicVolume == value;
        const bool hover = u.Hover(bx, line, vw, vh);
        Slanted(u, bx, line, vw, vh, active ? (u.curve > 0.0f ? Rgba(46, 12, 4, 0.86f) : Rgba(255, 110, 24, 0.42f)) : hover ? Rgba(255, 150, 40, 0.20f) : Rgba(40, 14, 4, 0.78f), active ? kYellow : hover ? kAmber : kAmberDim, (active ? 2.0f : 1.2f) * s);
        u.Center(bx + vw * 0.5f, line + 8.0f * s, 12.5f, active ? kYellow : hover ? kText : kMuted, value == 0 ? std::string("NO") : Format("%d %%", value));
        if (hover && u.in.clicked) u.actions.push_back({HudActionType::MusicVolume, i});
    }
    line += vh + 8.0f * s;

    const float back = 220.0f * s;
    MenuButton(u, x + w - back - 18.0f * s, y + h - 52.0f * s, back, 38.0f * s, "VOLVER", "", "ESC", {HudActionType::MenuPage, static_cast<int>(MenuPage::Main)}, 0);
    // La pestaña de graficos: cada opcion por separado.
    (void)fromPause;
    MenuButton(u, ix, y + h - 52.0f * s, w - back - 54.0f * s, 38.0f * s, "GRÁFICOS", "", nullptr, {HudActionType::MenuPage, static_cast<int>(MenuPage::Graphics)}, 1);
    return h;
}

// La pestaña de graficos: lo que cada calidad cambia de golpe, aqui opcion a opcion. Devuelve su alto.
float GraphicsPanel(const Ui& u, float x, float y, float w) {
    const float s = u.s;
    const GameSettings& settings = u.in.settings;
    const GraphicsOptions& g = settings.graphics;
    const float h = 738.0f * s;
    u.Panel(x, y, w, h, "GRÁFICOS", settings.Custom() ? "PERSONALIZADA" : Upper(Profile(settings.quality).name).c_str());
    const float ix = x + 18.0f * s, iw = w - 36.0f * s;
    float line = y + 40.0f * s;

    // Una fila de botones: el nombre, para que sirve y sus valores.
    const auto choice = [&](const char* name, const char* hint, GraphicsOption option, int current, const char* const* labels, const int* values, int count = 4) {
        u.Spaced(ix, line, 12.5f, kAmber, name);
        u.Right(ix + iw, line + 1.0f * s, 10.5f, kMuted, hint);
        line += 20.0f * s;
        const float gap = 6.0f * s, bw = (iw - gap * static_cast<float>(count - 1)) / static_cast<float>(count), bh = 28.0f * s;
        for (int i = 0; i < count; ++i) {
            const float bx = ix + (bw + gap) * static_cast<float>(i);
            const bool active = current == values[i];
            const bool hover = u.Hover(bx, line, bw, bh);
            Slanted(u, bx, line, bw, bh, active ? (u.curve > 0.0f ? Rgba(46, 12, 4, 0.86f) : Rgba(255, 110, 24, 0.42f)) : hover ? Rgba(255, 150, 40, 0.20f) : Rgba(40, 14, 4, 0.78f), active ? kYellow : hover ? kAmber : kAmberDim, (active ? 2.0f : 1.2f) * s);
            u.Center(bx + bw * 0.5f, line + 7.0f * s, 12.5f, active ? kYellow : hover ? kText : kMuted, labels[i]);
            if (hover && u.in.clicked && !active) u.actions.push_back({HudActionType::Graphics, static_cast<int>(option), 0, values[i]});
        }
        line += bh + 12.0f * s;
    };
    static const char* const kScale[kRenderScaleCount] = {"50 %", "67 %", "75 %", "100 %", "150 %", "200 %"};
    static const char* const kLevel[4] = {"BAJO", "MEDIO", "ALTO", "ULTRA"};
    static const char* const kHull[4] = {"NADA", "QUEMADO", "GRIETAS", "AGUJEROS"};
    static const int kSteps[4] = {0, 1, 2, 3};
    choice("RESOLUCIÓN DE LA ESCENA", "menos, más rápida; más de 100 %, más fina", GraphicsOption::RenderScale, g.renderScale, kScale, kRenderScales, kRenderScaleCount);
    // "SUPERFICIES" ya no se ensena: los astros se dibujan siempre con el perfil mas alto (main.cpp, applySettings)
    // y el horneado de los planetas cercanos es lo que alivia de verdad. El valor se sigue guardando.
    choice("LUZ Y NEBULOSA", "pasos de la nube y luz fina", GraphicsOption::Lighting, g.lighting, kLevel, kSteps);
    choice("DAÑO DEL CASCO", "solo lo que se ve; el daño es el mismo", GraphicsOption::HullDamage, g.hullDamage, kHull, kSteps);
    static const char* const kDestruction[3] = {"SIMPLE", "DETALLADA", "MÁXIMA"};
    choice("DESTRUCCIÓN DE NAVES", "cómo se rompe una nave; pide procesador", GraphicsOption::Destruction, g.destruction, kDestruction, kSteps, 3);
    static const char* const kBake[4] = {"NO", "MEDIO", "ALTO", "ULTRA"};
    static const char* const kBakeAt[4] = {"4 RADIOS", "8 RADIOS", "16 RADIOS", "32 RADIOS"};
    choice("PLANETAS CERCANOS", "su superficie se guarda en una textura: mucho más rápido de cerca", GraphicsOption::PlanetBake, g.planetBake, kBake, kSteps);
    choice("DISTANCIA DEL GUARDADO", "a qué distancia del planeta empieza", GraphicsOption::BakeDistance, g.bakeDistance, kBakeAt, kSteps);
    static const char* const kFur[2] = {"TEXTURIZADO", "SEMIRREALISTA"};
    choice("PELAJE DE LOS HÍBRIDOS", "texturizado: poco volumen, más rápido; semirrealista: hebras de perfil", GraphicsOption::Fur, g.fur, kFur, kSteps, 2);
    static const char* const kSheen[3] = {"MATE", "SATINADO", "BRILLANTE"};
    choice("BRILLO DEL PELAJE", "cuánto reflejan las hebras; mojado brilla igual", GraphicsOption::FurSheen, g.furSheen, kSheen, kSteps, 3);

    // Los si o no, de dos en dos: con las opciones del horneado ya no cabian uno debajo de otro.
    const auto toggle = [&](const char* name, bool on, GraphicsOption option, int column) {
        const float th = 30.0f * s, gap = 8.0f * s, tw = (iw - gap) * 0.5f, tx = ix + (tw + gap) * static_cast<float>(column);
        const bool hover = u.Hover(tx, line, tw, th);
        u.d->AddRectFilled(ImVec2(tx, line), ImVec2(tx + tw, line + th), hover ? Rgba(255, 150, 40, 0.16f) : Rgba(255, 150, 40, 0.05f));
        u.d->AddRect(ImVec2(tx, line), ImVec2(tx + tw, line + th), hover ? kAmber : kAmberFaint);
        u.Spaced(tx + 10.0f * s, line + 8.0f * s, 11.5f, hover ? kYellow : kText, name);
        const float sw = 46.0f * s, sx = tx + tw - sw - 8.0f * s;
        Slanted(u, sx, line + 5.0f * s, sw, 20.0f * s, on ? Rgba(255, 110, 24, 0.55f) : Rgba(40, 14, 4, 0.9f), on ? kYellow : kAmberDim, 1.2f * s);
        u.Center(sx + sw * 0.5f, line + 7.0f * s, 12.0f, on ? kYellow : kMuted, on ? "SÍ" : "NO");
        if (hover && u.in.clicked) u.actions.push_back({HudActionType::Graphics, static_cast<int>(option)});
        if (column == 1) line += th + 6.0f * s;
    };
    toggle("BLOOM", g.bloom, GraphicsOption::Bloom, 0);
    toggle("GRANO Y ABERRACIÓN", g.film, GraphicsOption::Film, 1);
    toggle("SOMBRAS DE LA NAVE", g.shadows, GraphicsOption::Shadows, 0);
    toggle("CÁMARAS EN EL PUENTE", g.shipCameras, GraphicsOption::ShipCameras, 1);
    toggle("SUAVIZADO TEMPORAL", g.taa, GraphicsOption::Taa, 0);
    toggle("OCLUSIÓN AMBIENTAL", g.ambientOcclusion, GraphicsOption::AmbientOcclusion, 1);

    const float back = 220.0f * s;
    MenuButton(u, x + w - back - 18.0f * s, y + h - 52.0f * s, back, 38.0f * s, "VOLVER", "", "ESC", {HudActionType::MenuPage, static_cast<int>(MenuPage::Settings)}, 0);
    return h;
}

void CreditsPanel(const Ui& u, float x, float y, float w) {
    const float s = u.s, h = 330.0f * s;
    u.Panel(x, y, w, h, "CRÉDITOS", "EPSILON INFINITE");
    const float ix = x + 18.0f * s;
    float line = y + 40.0f * s;
    const auto row = [&](const char* role, const char* who) {
        u.Spaced(ix, line, 11.0f, kMuted, role);
        u.Label(ix, line + 16.0f * s, 15.0f, kText, who);
        line += 44.0f * s;
    };
    row("PROGRAMACIÓN Y DISEÑO", "Alumno UNAQ");
    row("LÍNEA DE JUEGOS", "Epsilon-0 a Epsilon Infinite, sobre la Nebulosa Naranja");
    row("LETRAS", "Epsilon Basics y Epsilon Holo (Chircoric)");
    row("LOGOTIPO", "Epsilon Xeno (Chircoric)");
    u.Label(ix, line, 11.0f, kMuted, "Las tres letras son propias, con licencia SIL Open Font License 1.1.");
    MenuButton(u, x + w - 238.0f * s, y + h - 52.0f * s, 220.0f * s, 38.0f * s, "VOLVER", "", "ESC", {HudActionType::MenuPage, static_cast<int>(MenuPage::Main)}, 0);
}

// La pagina de red: abrir la partida propia, buscar las de la red local y entrar en una.
void NetworkPanel(const Ui& u, float x, float y, float w) {
    const float s = u.s;
    const NetView& n = u.in.net;
    const int shown = static_cast<int>(std::min<std::size_t>(n.games.size(), 4));
    const float h = (318.0f + 56.0f * shown) * s;
    u.Panel(x, y, w, h, "PARTIDA EN RED", "ENLACE");
    const float ix = x + 18.0f * s, iw = w - 36.0f * s;
    float line = y + 40.0f * s;
    std::string state = "Solo en este equipo";
    if (!n.available) state = "Este juego no tiene red";
    else if (n.joined) state = "En la partida de " + n.where;
    else if (n.hosting) state = Format("Abierta en el puerto %d  ·  %d dentro", n.port, n.guests);
    u.Spaced(ix, line, 11.0f, kMuted, "ESTADO");
    u.Label(ix, line + 16.0f * s, 15.0f, n.hosting || n.joined ? kAmber : kText, state);
    line += 50.0f * s;
    if (n.available && n.joined) {
        if (n.canLeave) MenuButton(u, ix, line, iw, 48.0f * s, "VOLVER A MI PARTIDA", "Sales de esta; tu nave se queda donde está", nullptr, {HudActionType::NetLeave}, 1);
        line += 56.0f * s;
    } else if (n.available) {
        MenuButton(u, ix, line, iw, 48.0f * s, n.hosting ? "CERRAR MI PARTIDA A LA RED" : "ABRIR MI PARTIDA A LA RED", n.hosting ? "Los que estén dentro salen" : "Otros podrán entrar con su nave o en la tuya", nullptr,
                   {HudActionType::NetHost}, 1);
        line += 56.0f * s;
        MenuButton(u, ix, line, iw, 48.0f * s, n.searching ? "BUSCANDO..." : "BUSCAR PARTIDAS", "En la red local", nullptr, {HudActionType::NetSearch}, 2, !n.searching);
        line += 56.0f * s;
        for (int i = 0; i < shown; ++i) {
            const NetGame& g = n.games[static_cast<std::size_t>(i)];
            MenuButton(u, ix, line, iw, 48.0f * s, Upper(g.name), Format("%s:%d  ·  %d de %d  ·  %s", g.address.c_str(), g.port, g.players, g.maxPlayers, ModeInfo(static_cast<GameModeId>(std::clamp(g.mode, 0, 4))).name), nullptr,
                       {HudActionType::NetJoin, i}, 3 + i);
            line += 56.0f * s;
        }
        if (n.searched && !n.searching && n.games.empty()) u.Label(ix, line, 12.0f, kMuted, "No hay ninguna partida abierta en la red local.");
    }
    if (!n.status.empty()) {
        const ImVec4 clip(ix, y + h - 104.0f * s, ix + iw, y + h - 60.0f * s);
        u.d->AddText(u.text, 12.0f * s, ImVec2(ix, y + h - 104.0f * s), kHot, n.status.c_str(), nullptr, iw, &clip);
    }
    MenuButton(u, x + w - 238.0f * s, y + h - 52.0f * s, 220.0f * s, 38.0f * s, "VOLVER", "", "ESC", {HudActionType::MenuPage, static_cast<int>(MenuPage::Main)}, 0);
}

// --- Tripulante: el aspecto del jugador a pie ----------------------------------------------------

ImU32 RgbColor(const Rgb& c, float alpha = 1.0f) { return Rgba(c[0], c[1], c[2], alpha); }

// La figura de frente, en plano, con todo lo que se puede elegir. En el holograma se dibuja en
// tonos de cian y semitransparente; en el puente, con sus colores de verdad.
void AvatarPreview(const Ui& u, const AvatarLook& look, float cx, float feet, float tall, bool holo = false) {
    const float hs = look.heightCm / 180.0f;
    const float K = tall / (2.15f * (205.0f / 180.0f));  // pixeles por metro: la mas alta, con orejas largas, cabe
    const float wb = AvatarBodyWidth(look);
    const float g = look.gender / 100.0f;  // 0 femenino, 1 masculino
    const float flicker = holo ? 0.85f + 0.15f * std::sin(static_cast<float>(u.in.clock) * 9.0f) : 1.0f;
    const auto C = [&](const Rgb& c, float a = 1.0f) -> ImU32 {
        if (!holo) return RgbColor(c, a);
        const float lum = (0.30f * c[0] + 0.59f * c[1] + 0.11f * c[2]) / 255.0f;
        return Rgba(static_cast<int>(50 + lum * 110), static_cast<int>(170 + lum * 80), 255, (0.30f + 0.55f * lum) * a * flicker);
    };
    const auto C3 = [&](int r, int gg, int b, float a = 1.0f) { return C(Rgb{static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(gg), static_cast<std::uint8_t>(b)}, a); };
    const auto P = [&](float bx, float by) { return ImVec2(cx + bx * K * wb, feet - by * K * hs); };
    const auto box = [&](float bx, float by, float bw, float bh, ImU32 c, float round = 2.0f) {  // centro y medidas en metros
        u.d->AddRectFilled(P(bx - bw * 0.5f, by + bh * 0.5f), P(bx + bw * 0.5f, by - bh * 0.5f), c, round * u.s);
    };
    const auto quad = [&](ImVec2 a, ImVec2 b, ImVec2 c, ImVec2 d, ImU32 col) { u.d->AddQuadFilled(a, b, c, d, col); };
    const auto tri = [&](float x0, float y0, float x1, float y1, float x2, float y2, ImU32 col) { u.d->AddTriangleFilled(P(x0, y0), P(x1, y1), P(x2, y2), col); };
    const auto line = [&](float x0, float y0, float x1, float y1, ImU32 col, float thick) { u.d->AddLine(P(x0, y0), P(x1, y1), col, thick * K * 0.01f); };
    const auto ellipse = [&](float bx, float by, float rx, float ry, ImU32 col) { u.d->AddEllipseFilled(P(bx, by), ImVec2(rx * K * wb, ry * K * hs), col, 0.0f, 28); };
    const auto curve = [&](float x0, float y0, float x1, float y1, float x2, float y2, ImU32 col, float thick) {
        u.d->AddBezierQuadratic(P(x0, y0), P(x1, y1), P(x2, y2), col, thick * K * 0.01f, 20);
    };

    const AvatarRace race = look.race;
    const bool human = race == AvatarRace::Human;
    const ImU32 suit = C(look.suit), trim = C(look.trim), visor = C(look.visor);
    const Rgb coatRgb = SkinTone(look.skin, race);
    const ImU32 coat = C(coatRgb);
    const ImU32 hair = C(PaletteColor(AvatarPaint::Hair, look.hairColor));
    const ImU32 mark = C(look.markRgb, look.marks == AvatarMarks::Glow ? 1.0f : 0.85f);
    const ImU32 dark = C3(15, 12, 10);
    const bool closed = look.helmet == AvatarHelmet::Closed || look.helmet == AvatarHelmet::Crest;
    const bool showHead = !closed;  // con el casco cerrado no se ve ni pelo, ni orejas, ni sombrero
    const float sh = (0.20f + 0.05f * g), hip = (0.13f + 0.05f * (1.0f - g)), waist = 0.12f + 0.02f * g;
    const float headY = 1.62f;

    // --- Detras del cuerpo: cola, mochila, pelo largo y capucha ---
    switch (race) {
        case AvatarRace::Feline:
        case AvatarRace::Tiger:
        case AvatarRace::Lion: curve(0.10f, 0.88f, 0.55f, 0.70f, 0.42f, 1.20f, coat, 4.0f); break;
        case AvatarRace::Lupine: curve(0.10f, 0.88f, 0.40f, 0.75f, 0.45f, 0.45f, coat, 8.0f); break;
        case AvatarRace::Vulpine:
            curve(0.10f, 0.88f, 0.55f, 0.85f, 0.50f, 0.45f, coat, 11.0f);
            ellipse(0.50f, 0.42f, 0.07f, 0.06f, C3(245, 240, 232));
            break;
        case AvatarRace::Leporid: ellipse(0.16f, 0.86f, 0.06f, 0.05f, C3(245, 240, 232)); break;
        case AvatarRace::Crocodile:
        case AvatarRace::Saurian: u.d->AddTriangleFilled(P(0.04f, 0.95f), P(0.18f, 0.80f), P(0.60f, 0.04f), coat); break;
        case AvatarRace::Avian:
            for (int i = -2; i <= 2; ++i) tri(-0.05f + i * 0.03f, 0.90f, 0.05f + i * 0.03f, 0.90f, i * 0.10f, 0.50f, coat);
            break;
        case AvatarRace::Cervid: ellipse(0.0f, 0.90f, 0.05f, 0.05f, C3(245, 240, 232)); break;
        default: break;
    }
    if (look.pack == AvatarPack::Backpack) box(0, 1.15f, 0.40f, 0.44f, C3(102, 107, 117));
    if (look.pack == AvatarPack::Tanks) {
        box(-0.16f, 1.15f, 0.12f, 0.50f, trim);
        box(0.16f, 1.15f, 0.12f, 0.50f, trim);
    }
    if (showHead && look.hat != AvatarHat::Hood) {
        if (look.hair == AvatarHair::Long) box(0, 1.47f, 0.30f, 0.36f, hair, 6.0f);
        if (look.hair == AvatarHair::Ponytail) curve(0.08f, 1.70f, 0.22f, 1.60f, 0.16f, 1.36f, hair, 5.0f);
        if (look.hair == AvatarHair::Braids) {
            line(-0.12f, 1.62f, -0.14f, 1.30f, hair, 4.0f);
            line(0.12f, 1.62f, 0.14f, 1.30f, hair, 4.0f);
        }
        if (look.hair == AvatarHair::Locks)
            for (int i = -3; i <= 3; ++i) line(i * 0.035f, 1.66f, i * 0.045f, 1.36f, hair, 3.0f);
        if (look.hair == AvatarHair::Bob || look.hair == AvatarHair::Blunt) box(0, 1.60f, 0.29f, 0.16f, hair, 6.0f);
    }
    if (showHead && look.hat == AvatarHat::Hood) ellipse(0, 1.63f, 0.17f, 0.18f, suit);

    // --- El cuerpo segun el traje ---
    const bool civilian = look.outfit == AvatarOutfit::Civilian;
    const bool underwear = look.outfit == AvatarOutfit::Underwear;  // piel a la vista y la prenda encima
    const ImU32 body = underwear ? coat : suit;
    const ImU32 legs = civilian ? C3(50, 55, 70) : body;
    box(-hip + 0.05f, 0.43f, 0.15f, 0.82f, legs);
    box(hip - 0.05f, 0.43f, 0.15f, 0.82f, legs);
    box(-hip + 0.05f, 0.07f, 0.19f, 0.14f, underwear ? coat : trim);
    box(hip - 0.05f, 0.07f, 0.19f, 0.14f, underwear ? coat : trim);
    // Torso en dos trapecios: de la cadera a la cintura y de la cintura a los hombros.
    quad(P(-hip - 0.03f, 0.84f), P(hip + 0.03f, 0.84f), P(waist + 0.04f, 1.08f), P(-waist - 0.04f, 1.08f), body);
    quad(P(-waist - 0.04f, 1.08f), P(waist + 0.04f, 1.08f), P(sh, 1.42f), P(-sh, 1.42f), body);
    if (g < 0.45f && !underwear) {  // pecho: una sombra suave, sin mas
        ellipse(-0.075f, 1.28f, 0.065f, 0.045f, C3(0, 0, 0, 0.16f * (0.45f - g) / 0.45f + 0.04f));
        ellipse(0.075f, 1.28f, 0.065f, 0.045f, C3(0, 0, 0, 0.16f * (0.45f - g) / 0.45f + 0.04f));
    }
    if (!underwear) box(0, 0.84f, hip * 2 + 0.08f, 0.07f, trim);  // cinturon
    // Brazos: de serie con manga larga; la ropa de calle los deja al aire desde el codo.
    const float ax = sh + 0.04f;
    for (const float side : {-1.0f, 1.0f}) {
        box(side * ax, 1.12f, 0.11f, 0.60f, body);
        if (civilian) box(side * ax, 0.95f, 0.10f, 0.28f, coat);
        if (!underwear) box(side * ax, 1.42f, 0.16f, 0.08f, trim);
        box(side * ax, 0.78f, 0.10f, 0.10f, look.helmet == AvatarHelmet::None || civilian || underwear ? coat : trim);
    }
    switch (look.outfit) {
        case AvatarOutfit::Underwear:  // top sin mangas y pantalon corto a medio muslo
            quad(P(-waist - 0.05f, 1.17f), P(waist + 0.05f, 1.17f), P(sh - 0.05f, 1.42f), P(-sh + 0.05f, 1.42f), trim);
            quad(P(-hip - 0.04f, 0.90f), P(hip + 0.04f, 0.90f), P(waist + 0.04f, 1.01f), P(-waist - 0.04f, 1.01f), trim);
            box(-hip + 0.05f, 0.80f, 0.16f, 0.22f, trim);
            box(hip - 0.05f, 0.80f, 0.16f, 0.22f, trim);
            break;
        case AvatarOutfit::Engineer:
            for (const float px : {-0.14f, -0.05f, 0.05f, 0.14f}) box(px, 0.80f, 0.06f, 0.07f, C3(120, 100, 70));
            box(-hip + 0.05f, 0.45f, 0.13f, 0.08f, trim);
            box(hip - 0.05f, 0.45f, 0.13f, 0.08f, trim);
            break;
        case AvatarOutfit::Command:
            box(0, 1.38f, 0.26f, 0.06f, trim);
            line(-sh + 0.03f, 1.40f, hip, 0.88f, trim, 3.5f);
            box(-ax, 1.45f, 0.14f, 0.03f, C3(255, 210, 90));
            box(ax, 1.45f, 0.14f, 0.03f, C3(255, 210, 90));
            break;
        case AvatarOutfit::Civilian:
            quad(P(-sh, 1.42f), P(-0.06f, 1.42f), P(-0.06f, 0.86f), P(-hip - 0.03f, 0.86f), trim);
            quad(P(0.06f, 1.42f), P(sh, 1.42f), P(hip + 0.03f, 0.86f), P(0.06f, 0.86f), trim);
            break;
        case AvatarOutfit::PilotJacket:
            quad(P(-sh, 1.42f), P(-0.04f, 1.42f), P(-0.06f, 0.88f), P(-hip - 0.04f, 0.88f), C3(110, 70, 40));
            quad(P(0.04f, 1.42f), P(sh, 1.42f), P(hip + 0.04f, 0.88f), P(0.06f, 0.88f), C3(110, 70, 40));
            box(0, 1.41f, sh * 2 - 0.04f, 0.06f, C3(225, 210, 185), 6.0f);
            break;
        case AvatarOutfit::Science:
            quad(P(-sh - 0.01f, 1.42f), P(-0.05f, 1.42f), P(-0.07f, 0.45f), P(-hip - 0.08f, 0.45f), C3(235, 238, 240));
            quad(P(0.05f, 1.42f), P(sh + 0.01f, 1.42f), P(hip + 0.08f, 0.45f), P(0.07f, 0.45f), C3(235, 238, 240));
            break;
        default:
            box(0, 1.25f, 0.30f, 0.14f, trim);
            box(0.09f, 1.25f, 0.06f, 0.04f, visor);
            break;
    }
    // --- Armadura por encima ---
    const ImU32 steel = C3(140, 146, 156), steelDark = C3(80, 86, 96);
    switch (look.armor) {
        case AvatarArmor::LightVest:
            box(0, 1.16f, sh * 1.7f, 0.46f, C3(70, 78, 70), 4.0f);
            box(-0.07f, 1.08f, 0.08f, 0.08f, C3(55, 62, 55));
            box(0.07f, 1.08f, 0.08f, 0.08f, C3(55, 62, 55));
            break;
        case AvatarArmor::Assault:
            box(0, 1.20f, sh * 1.8f, 0.40f, steel, 5.0f);
            ellipse(-ax, 1.40f, 0.10f, 0.06f, steelDark);
            ellipse(ax, 1.40f, 0.10f, 0.06f, steelDark);
            box(-hip + 0.05f, 0.45f, 0.16f, 0.10f, steel, 4.0f);
            box(hip - 0.05f, 0.45f, 0.16f, 0.10f, steel, 4.0f);
            break;
        case AvatarArmor::Exo:
            for (const float side : {-1.0f, 1.0f}) {
                line(side * (hip - 0.05f), 0.10f, side * (hip - 0.05f), 0.84f, C3(230, 190, 60), 2.5f);
                line(side * ax, 0.80f, side * ax, 1.42f, C3(230, 190, 60), 2.5f);
                ellipse(side * (hip - 0.05f), 0.45f, 0.03f, 0.03f, C3(60, 60, 64));
                ellipse(side * ax, 1.10f, 0.03f, 0.03f, C3(60, 60, 64));
            }
            line(0, 0.86f, 0, 1.42f, C3(230, 190, 60), 3.0f);
            break;
        case AvatarArmor::Void:
            box(0, 1.14f, sh * 2.2f, 0.62f, C3(225, 228, 232), 8.0f);
            for (const float side : {-1.0f, 1.0f}) {
                box(side * ax, 0.80f, 0.14f, 0.14f, C3(200, 204, 210), 4.0f);
                box(side * (hip - 0.05f), 0.09f, 0.21f, 0.18f, C3(200, 204, 210), 4.0f);
            }
            box(0, 1.20f, 0.12f, 0.10f, visor);
            break;
        case AvatarArmor::Alien:
            box(0, 1.16f, sh * 1.8f, 0.50f, C3(60, 30, 80), 10.0f);
            curve(-sh * 0.8f, 1.38f, 0, 0.95f, sh * 0.8f, 1.38f, C3(120, 255, 230), 2.0f);
            curve(-sh * 0.6f, 1.00f, 0, 1.25f, sh * 0.6f, 1.00f, C3(120, 255, 230), 1.6f);
            ellipse(-ax, 1.40f, 0.09f, 0.05f, C3(80, 40, 110));
            ellipse(ax, 1.40f, 0.09f, 0.05f, C3(80, 40, 110));
            break;
        default: break;
    }

    // --- Cabeza ---
    box(0, 1.47f, 0.12f, 0.08f, coat);  // cuello
    if (closed) {
        u.d->AddCircleFilled(P(0, 1.61f), 0.155f * wb * K, suit, 24);
        box(0, 1.61f, 0.20f, 0.09f, visor);
        box(0, 1.48f, 0.26f, 0.04f, trim);
        if (look.helmet == AvatarHelmet::Crest) box(0, 1.78f, 0.04f, 0.10f, trim);
        return;
    }
    // Orejas por detras de la cara.
    const ImU32 inner = C3(240, 170, 170);
    switch (race) {
        case AvatarRace::Human: ellipse(-0.115f, 1.61f, 0.02f, 0.03f, coat); ellipse(0.115f, 1.61f, 0.02f, 0.03f, coat); break;
        case AvatarRace::Feline:
            for (const float sd : {-1.0f, 1.0f}) {
                tri(sd * 0.03f, 1.72f, sd * 0.12f, 1.70f, sd * 0.10f, 1.85f, coat);
                tri(sd * 0.055f, 1.725f, sd * 0.105f, 1.715f, sd * 0.095f, 1.81f, inner);
            }
            break;
        case AvatarRace::Ursine:
        case AvatarRace::Rodent:
        case AvatarRace::Tiger:
        case AvatarRace::Lion:
            for (const float sd : {-1.0f, 1.0f}) ellipse(sd * 0.09f, 1.73f, 0.035f, 0.035f, coat);
            break;
        case AvatarRace::Lupine:
            for (const float sd : {-1.0f, 1.0f}) tri(sd * 0.03f, 1.72f, sd * 0.12f, 1.70f, sd * 0.09f, 1.90f, coat);
            break;
        case AvatarRace::Vulpine:
            for (const float sd : {-1.0f, 1.0f}) {
                tri(sd * 0.02f, 1.72f, sd * 0.14f, 1.68f, sd * 0.12f, 1.93f, coat);
                tri(sd * 0.105f, 1.86f, sd * 0.135f, 1.86f, sd * 0.12f, 1.93f, C3(40, 30, 28));
            }
            break;
        case AvatarRace::Leporid:
            for (const float sd : {-1.0f, 1.0f}) {
                ellipse(sd * 0.06f, 1.86f, 0.035f, 0.14f, coat);
                ellipse(sd * 0.06f, 1.86f, 0.018f, 0.11f, inner);
            }
            break;
        case AvatarRace::Saurian:
            for (const float sd : {-1.0f, 1.0f}) tri(sd * 0.10f, 1.68f, sd * 0.10f, 1.56f, sd * 0.19f, 1.66f, C(look.markRgb));
            break;
        case AvatarRace::Avian:
            for (int i = -1; i <= 1; ++i) tri(i * 0.04f - 0.02f, 1.72f, i * 0.04f + 0.02f, 1.72f, i * 0.06f, 1.88f, hair);
            break;
        case AvatarRace::Cervid:
            for (const float sd : {-1.0f, 1.0f}) {
                ellipse(sd * 0.14f, 1.66f, 0.05f, 0.02f, coat);
                const ImU32 antler = C3(150, 115, 80);
                line(sd * 0.05f, 1.72f, sd * 0.12f, 1.95f, antler, 2.2f);
                line(sd * 0.09f, 1.84f, sd * 0.17f, 1.88f, antler, 1.8f);
                line(sd * 0.11f, 1.91f, sd * 0.06f, 1.99f, antler, 1.6f);
            }
            break;
        default: break;
    }
    // La cara segun su forma.
    switch (look.face) {
        case AvatarFace::Round: ellipse(0, headY, 0.125f, 0.12f, coat); break;
        case AvatarFace::Long: ellipse(0, headY, 0.10f, 0.14f, coat); break;
        case AvatarFace::Square: box(0, headY, 0.23f, 0.24f, coat, 10.0f); break;
        case AvatarFace::Angular:
            ellipse(0, headY + 0.02f, 0.115f, 0.11f, coat);
            tri(-0.11f, headY, 0.11f, headY, 0, headY - 0.13f, coat);
            break;
        case AvatarFace::Heart:
            ellipse(0, headY + 0.02f, 0.12f, 0.11f, coat);
            tri(-0.11f, headY + 0.01f, 0.11f, headY + 0.01f, 0, headY - 0.12f, coat);
            break;
        default: ellipse(0, headY, 0.11f, 0.13f, coat); break;
    }
    // Hocico o pico.
    if (race == AvatarRace::Lupine || race == AvatarRace::Vulpine || race == AvatarRace::Saurian)
        ellipse(0, headY - 0.06f, 0.055f, 0.04f, race == AvatarRace::Saurian ? coat : C3(245, 238, 228));
    if (race == AvatarRace::Avian) tri(-0.03f, headY - 0.02f, 0.03f, headY - 0.02f, 0, headY - 0.09f, C3(240, 170, 50));
    if (race == AvatarRace::Feline || race == AvatarRace::Leporid || race == AvatarRace::Cervid) ellipse(0, headY - 0.045f, 0.018f, 0.012f, C3(200, 110, 110));
    // Marcas de piel, pelaje, escamas o plumas.
    switch (look.marks) {
        case AvatarMarks::Tiger:
            // Tres rayas gruesas en cada mejilla y lineas cortas en la frente.
            for (const float sd : {-1.0f, 1.0f})
                for (int i = 0; i < 3; ++i) line(sd * 0.115f, headY + 0.05f - i * 0.04f, sd * 0.065f, headY + 0.02f - i * 0.035f, mark, 2.6f);
            for (int i = 0; i < 3; ++i) line(-0.02f, headY + 0.12f - i * 0.018f, 0.02f, headY + 0.12f - i * 0.018f, mark, 1.6f);
            break;
        case AvatarMarks::Tabby:
        case AvatarMarks::Stripes:
            for (const float sd : {-1.0f, 1.0f})
                for (int i = 0; i < 3; ++i) line(sd * 0.11f, headY + 0.04f - i * 0.035f, sd * 0.06f, headY + 0.03f - i * 0.03f, mark, 1.6f);
            line(0, headY + 0.12f, 0, headY + 0.07f, mark, 1.8f);
            break;
        case AvatarMarks::Spots:
            for (int i = 0; i < 7; ++i) ellipse(std::sin(i * 2.4f) * 0.08f, headY + std::cos(i * 1.7f) * 0.07f, 0.012f, 0.012f, mark);
            break;
        case AvatarMarks::Mask: box(0, headY + 0.01f, 0.22f, 0.05f, mark, 8.0f); break;
        case AvatarMarks::Gradient: ellipse(0, headY - 0.07f, 0.09f, 0.05f, mark); break;
        case AvatarMarks::Tribal:
            for (const float sd : {-1.0f, 1.0f}) {
                line(sd * 0.03f, headY - 0.02f, sd * 0.06f, headY - 0.05f, mark, 1.5f);
                line(sd * 0.06f, headY - 0.05f, sd * 0.09f, headY - 0.02f, mark, 1.5f);
            }
            break;
        case AvatarMarks::Glow:
            for (const float sd : {-1.0f, 1.0f}) {
                line(sd * 0.04f, headY + 0.05f, sd * 0.09f, headY - 0.06f, C(look.markRgb, 0.25f), 5.0f);
                line(sd * 0.04f, headY + 0.05f, sd * 0.09f, headY - 0.06f, mark, 1.6f);
            }
            break;
        default: break;
    }
    // Ojos.
    const ImU32 iris = C(PaletteColor(AvatarPaint::Eyes, look.eyeColor));
    if (look.helmet == AvatarHelmet::Visor) box(0, 1.62f, 0.20f, 0.06f, visor);
    else {
        for (const float sd : {-1.0f, 1.0f}) {
            const float ex = sd * 0.045f, ey = headY + 0.01f;
            switch (look.eyes) {
                case AvatarEyes::Round: ellipse(ex, ey, 0.017f, 0.017f, iris); break;
                case AvatarEyes::Narrow: ellipse(ex, ey, 0.024f, 0.007f, iris); break;
                case AvatarEyes::Large: ellipse(ex, ey, 0.026f, 0.019f, iris); break;
                case AvatarEyes::Slit:
                    ellipse(ex, ey, 0.022f, 0.014f, iris);
                    ellipse(ex, ey, 0.004f, 0.012f, dark);
                    break;
                case AvatarEyes::Hooded:
                    ellipse(ex, ey, 0.022f, 0.011f, iris);
                    line(ex - 0.025f, ey + 0.012f, ex + 0.025f, ey + 0.004f, dark, 1.4f);
                    break;
                default: ellipse(ex, ey, 0.022f, 0.012f, iris); break;
            }
            if (look.eyes != AvatarEyes::Slit) ellipse(ex, ey, 0.006f, 0.006f, dark);
        }
    }
    line(-0.025f, headY - 0.075f, 0.025f, headY - 0.075f, C3(90, 50, 45), 1.2f);  // boca
    // Rasgos.
    switch (look.trait) {
        case AvatarTrait::Freckles:
            for (int i = 0; i < 6; ++i) ellipse((i < 3 ? -1.0f : 1.0f) * (0.05f + (i % 3) * 0.015f), headY - 0.025f + (i % 2) * 0.01f, 0.004f, 0.004f, C3(150, 90, 60));
            break;
        case AvatarTrait::Scar: line(0.02f, headY + 0.06f, 0.08f, headY - 0.04f, C3(200, 120, 120), 1.4f); break;
        case AvatarTrait::Fangs:
            tri(-0.02f, headY - 0.075f, -0.01f, headY - 0.075f, -0.015f, headY - 0.10f, C3(250, 250, 245));
            tri(0.01f, headY - 0.075f, 0.02f, headY - 0.075f, 0.015f, headY - 0.10f, C3(250, 250, 245));
            break;
        case AvatarTrait::SmallHorns:
            tri(-0.08f, headY + 0.10f, -0.04f, headY + 0.11f, -0.07f, headY + 0.19f, C3(225, 215, 195));
            tri(0.04f, headY + 0.11f, 0.08f, headY + 0.10f, 0.07f, headY + 0.19f, C3(225, 215, 195));
            break;
        case AvatarTrait::Whiskers:
            for (const float sd : {-1.0f, 1.0f})
                for (int i = 0; i < 3; ++i) line(sd * 0.04f, headY - 0.05f, sd * 0.17f, headY - 0.03f - i * 0.025f, C3(240, 240, 235, 0.8f), 0.8f);
            break;
        case AvatarTrait::Piercings:
            ellipse(-0.118f, 1.58f, 0.008f, 0.008f, C3(255, 210, 90));
            ellipse(0.118f, 1.58f, 0.008f, 0.008f, C3(255, 210, 90));
            break;
        default: break;
    }
    // Pelo por encima, si el sombrero lo deja.
    const bool hatCovers = look.hat == AvatarHat::Beanie || look.hat == AvatarHat::Hood;
    if (!hatCovers) {
        switch (look.hair) {
            case AvatarHair::Bald: break;
            case AvatarHair::Shaved: ellipse(0, 1.70f, 0.115f, 0.05f, C(PaletteColor(AvatarPaint::Hair, look.hairColor), 0.45f)); break;
            case AvatarHair::Mohawk: box(0, 1.77f, 0.04f, 0.12f, hair, 3.0f); break;
            case AvatarHair::Bun:
                ellipse(0, 1.71f, 0.125f, 0.06f, hair);
                ellipse(0, 1.80f, 0.05f, 0.045f, hair);
                break;
            case AvatarHair::Afro: ellipse(0, 1.73f, 0.15f, 0.09f, hair); break;
            default: ellipse(0, 1.71f, 0.125f, 0.065f, hair); break;
        }
    }
    // Sombrero.
    switch (look.hat) {
        case AvatarHat::Cap:
            ellipse(0, 1.73f, 0.125f, 0.06f, suit);
            box(0.10f, 1.70f, 0.14f, 0.02f, trim, 4.0f);
            break;
        case AvatarHat::Beret: ellipse(-0.03f, 1.75f, 0.15f, 0.04f, trim); break;
        case AvatarHat::WideBrim:
            ellipse(0, 1.72f, 0.26f, 0.03f, C3(120, 85, 55));
            box(0, 1.78f, 0.17f, 0.10f, C3(120, 85, 55), 6.0f);
            box(0, 1.745f, 0.17f, 0.02f, trim);
            break;
        case AvatarHat::Beanie:
            ellipse(0, 1.72f, 0.128f, 0.08f, suit);
            box(0, 1.685f, 0.25f, 0.035f, trim, 3.0f);
            break;
        case AvatarHat::Bandana:
            box(0, 1.70f, 0.24f, 0.035f, C3(190, 40, 40), 3.0f);
            tri(0.11f, 1.71f, 0.11f, 1.69f, 0.20f, 1.64f, C3(190, 40, 40));
            break;
        case AvatarHat::Hood: ellipse(0, 1.74f, 0.15f, 0.06f, suit); break;
        default: break;
    }
}

// Lo que hay detras de la figura en cada escenario: un holograma en el espacio, el puente de mando
// de la nave inicial o una tormenta en un planeta.
void AvatarBackdrop(const Ui& u, AvatarScene scene, float x, float y, float w, float h) {
    const float s = u.s, t = static_cast<float>(u.in.clock);
    ImDrawList* d = u.d;
    d->PushClipRect(ImVec2(x, y), ImVec2(x + w, y + h), true);
    const auto stars = [&](float top, float bottom, int count) {
        for (int i = 0; i < count; ++i) {
            const std::uint32_t hsh = static_cast<std::uint32_t>(i) * 2654435761u;
            const float sx = x + (hsh % 1000) / 1000.0f * w, sy = top + ((hsh >> 10) % 1000) / 1000.0f * (bottom - top);
            const float a = 0.35f + 0.65f * (((hsh >> 20) % 100) / 100.0f) * (0.7f + 0.3f * std::sin(t * 1.3f + i));
            d->AddCircleFilled(ImVec2(sx, sy), (i % 7 == 0 ? 1.4f : 0.8f) * s, Rgba(255, 240, 220, a));
        }
    };
    switch (scene) {
        case AvatarScene::Hologram: {
            d->AddRectFilledMultiColor(ImVec2(x, y), ImVec2(x + w, y + h), Rgba(4, 6, 16), Rgba(10, 6, 14), Rgba(30, 12, 6), Rgba(6, 8, 20));
            d->AddCircleFilled(ImVec2(x + w * 0.78f, y + h * 0.28f), w * 0.45f, Rgba(255, 120, 40, 0.07f), 48);  // la Nebulosa Naranja al fondo
            stars(y, y + h, 90);
            // El proyector: un disco y el cono de luz.
            const float cx = x + w * 0.5f, base = y + h - 34.0f * s;
            d->AddTriangleFilled(ImVec2(cx, base), ImVec2(cx - w * 0.36f, y + 30.0f * s), ImVec2(cx + w * 0.36f, y + 30.0f * s), Rgba(90, 225, 255, 0.05f));
            d->AddEllipseFilled(ImVec2(cx, base + 6.0f * s), ImVec2(w * 0.30f, 10.0f * s), Rgba(30, 60, 80, 0.9f));
            d->AddEllipse(ImVec2(cx, base + 6.0f * s), ImVec2(w * 0.30f, 10.0f * s), Rgba(90, 225, 255, 0.8f), 0.0f, 40, 1.5f * s);
            break;
        }
        case AvatarScene::Bridge: {
            d->AddRectFilledMultiColor(ImVec2(x, y), ImVec2(x + w, y + h), Rgba(22, 20, 22), Rgba(22, 20, 22), Rgba(10, 9, 10), Rgba(10, 9, 10));
            // El ventanal: estrellas y la nebulosa, con montantes.
            const float wy0 = y + 20.0f * s, wy1 = y + h * 0.55f;
            d->AddRectFilledMultiColor(ImVec2(x + 14.0f * s, wy0), ImVec2(x + w - 14.0f * s, wy1), Rgba(4, 4, 12), Rgba(30, 10, 6), Rgba(60, 22, 8), Rgba(8, 6, 16));
            d->PushClipRect(ImVec2(x + 14.0f * s, wy0), ImVec2(x + w - 14.0f * s, wy1), true);
            stars(wy0, wy1, 60);
            d->AddCircleFilled(ImVec2(x + w * 0.70f, wy1), w * 0.35f, Rgba(255, 130, 40, 0.10f), 48);
            d->PopClipRect();
            for (int i = 0; i <= 4; ++i) {
                const float mx = x + 14.0f * s + (w - 28.0f * s) * i / 4.0f;
                d->AddLine(ImVec2(mx, wy0), ImVec2(mx, wy1), Rgba(60, 58, 60), 4.0f * s);
            }
            d->AddRect(ImVec2(x + 14.0f * s, wy0), ImVec2(x + w - 14.0f * s, wy1), Rgba(70, 68, 70), 0.0f, 0, 5.0f * s);
            // Suelo en perspectiva y los puestos a los lados, con sus luces ambar.
            const float floorY = y + h - 30.0f * s;
            d->AddQuadFilled(ImVec2(x, floorY - 50.0f * s), ImVec2(x + w, floorY - 50.0f * s), ImVec2(x + w, y + h), ImVec2(x, y + h), Rgba(34, 32, 34));
            for (int i = 0; i < 6; ++i) d->AddLine(ImVec2(x + w * 0.5f, floorY - 50.0f * s), ImVec2(x + w * (i / 5.0f), y + h), Rgba(255, 150, 40, 0.06f), 1.0f * s);
            for (const float side : {0.0f, 1.0f}) {
                const float px = side == 0.0f ? x : x + w - 60.0f * s;
                d->AddRectFilled(ImVec2(px, floorY - 80.0f * s), ImVec2(px + 60.0f * s, floorY - 20.0f * s), Rgba(48, 46, 50), 4.0f * s);
                for (int k = 0; k < 4; ++k)
                    d->AddRectFilled(ImVec2(px + 8.0f * s + k * 12.0f * s, floorY - 70.0f * s), ImVec2(px + 16.0f * s + k * 12.0f * s, floorY - 64.0f * s), Rgba(255, 170, 40, 0.5f + 0.5f * std::sin(t * 2.0f + k + side * 3.0f)));
            }
            d->AddEllipseFilled(ImVec2(x + w * 0.5f, floorY + 4.0f * s), ImVec2(w * 0.22f, 7.0f * s), Rgba(0, 0, 0, 0.5f));
            break;
        }
        case AvatarScene::PlanetStorm: {
            d->AddRectFilledMultiColor(ImVec2(x, y), ImVec2(x + w, y + h), Rgba(30, 26, 40), Rgba(30, 26, 40), Rgba(70, 50, 40), Rgba(70, 50, 40));
            if (std::fmod(t, 4.0f) < 0.12f) d->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), Rgba(220, 220, 255, 0.25f));
            for (int i = 0; i < 80; ++i) {
                const float rx = x + std::fmod(i * 37.0f * s + t * 60.0f * s, w), ry = y + std::fmod(i * 53.0f * s + t * 420.0f * s, h);
                d->AddLine(ImVec2(rx, ry), ImVec2(rx - 4.0f * s, ry + 14.0f * s), Rgba(180, 190, 220, 0.35f), 1.0f * s);
            }
            d->AddRectFilled(ImVec2(x, y + h - 40.0f * s), ImVec2(x + w, y + h), Rgba(50, 40, 34));
            break;
        }
        default: break;
    }
    d->PopClipRect();
}

void AvatarPanel(const Ui& u, float x, float y, float w) {
    const float s = u.s;
    const AvatarLook& look = u.in.settings.look;
    const float h = 600.0f * s;
    u.Panel(x, y, w, h, "TRIPULANTE", "ASPECTO");
    // A la izquierda, la figura en su escenario; debajo, los escenarios. A la derecha, las pestañas.
    const float px = x + 18.0f * s, py = y + 42.0f * s, pw = std::min(w * 0.40f, 340.0f * s), ph = h - 42.0f * s - 120.0f * s;
    const AvatarScene scene = u.in.avatarScene == AvatarScene::PlanetStorm && !kPlanetSceneReady ? AvatarScene::Hologram : u.in.avatarScene;
    AvatarBackdrop(u, scene, px, py, pw, ph);
    const bool holo = scene == AvatarScene::Hologram;
    const float feet = py + ph - (holo ? 30.0f : 26.0f) * s;
    if (u.in.avatarImage) {
        // El tripulante de Blender en 3D (main.cpp lo pinta en una vista cuadrada): se recorta a lo ancho.
        const float side = ph, cut = std::max(0.0f, (1.0f - pw / side) * 0.5f);
        // En el holograma, translucido y con un leve parpadeo; en el puente, macizo.
        const float alpha = holo ? 0.72f + 0.08f * std::sin(static_cast<float>(u.in.clock) * 9.0f) : 1.0f;
        u.d->AddImage(ImTextureRef(static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(u.in.avatarImage))), ImVec2(px, py), ImVec2(px + pw, py + ph), ImVec2(cut, 0.0f), ImVec2(1.0f - cut, 1.0f),
                      Rgba(255, 255, 255, alpha));
        // El editor de tarjetas de pelo: un punto en cada tarjeta (el elegido, resaltado) y el clic sobre la figura.
        if (u.in.avatarTab == AvatarTab::Hair && u.in.avatarHairPage == AvatarHairPage::Cards) {
            const float span = 1.0f - 2.0f * cut;
            for (const AvatarMarker& m : u.in.avatarMarkers) {
                const float mx = px + (m.x - cut) / span * pw, my = py + m.y * ph;
                if (mx < px || mx > px + pw || my < py || my > py + ph) continue;
                u.d->AddCircleFilled(ImVec2(mx, my), (m.selected ? 5.5f : 3.5f) * s, m.selected ? kYellow : Rgba(120, 230, 255, 0.9f), 12);
                u.d->AddCircle(ImVec2(mx, my), (m.selected ? 7.5f : 4.5f) * s, Rgba(0, 0, 0, 0.7f), 12, 1.0f * s);
            }
            // Pulsado y arrastrando (el clic ya eligio la tarjeta): main.cpp la mueve mientras siga pulsado.
            const bool over = u.Hover(px, py, pw, ph);
            if (over && (u.in.clicked || u.in.mouseDown)) {
                const int cu = static_cast<int>(std::lround(std::clamp(cut + (u.Mouse().x - px) / pw * span, 0.0f, 1.0f) * 1000.0f));
                const int cv = static_cast<int>(std::lround(std::clamp((u.Mouse().y - py) / ph, 0.0f, 1.0f) * 1000.0f));
                u.actions.push_back({HudActionType::FurCard, static_cast<int>(u.in.clicked ? FurCardField::Click : FurCardField::Drag), 0, cu * 1001 + cv});
            }
        }
    } else {
        AvatarPreview(u, look, px + pw * 0.5f, feet, ph - 20.0f * s, holo);  // sin modelo: el dibujo en plano
    }
    if (holo)  // lineas de barrido del holograma
        for (float sy = py + std::fmod(static_cast<float>(u.in.clock) * 30.0f * s, 6.0f * s); sy < feet; sy += 6.0f * s)
            u.d->AddLine(ImVec2(px + pw * 0.2f, sy), ImVec2(px + pw * 0.8f, sy), Rgba(90, 225, 255, 0.06f), 1.0f * s);
    u.d->AddRect(ImVec2(px, py), ImVec2(px + pw, py + ph), kAmberDim, 6.0f * s);
    u.Label(px + 8.0f * s, py + ph - 18.0f * s, 11.5f, kMuted, Format("%d cm", look.heightCm));

    // Los tres escenarios. El del planeta espera a que se pueda pisar uno.
    static const char* kScenes[] = {"HOLOGRAMA", "PUENTE", "PLANETA"};
    const float sw = (pw - 12.0f * s) / 3.0f, sy = py + ph + 10.0f * s;
    bool planetHover = false;
    for (int i = 0; i < 3; ++i) {
        const float sx = px + i * (sw + 6.0f * s);
        const bool ready = i != static_cast<int>(AvatarScene::PlanetStorm) || kPlanetSceneReady;
        u.Pill(sx, sy, sw, 30.0f * s, ready ? kScenes[i] : "PLANETA ×", {HudActionType::Look, static_cast<int>(AvatarField::Scene), 0, i}, ready, static_cast<int>(scene) == i);
        if (!ready && u.Hover(sx, sy, sw, 30.0f * s)) planetHover = true;
    }
    const char* sceneNote = planetHover ? "Tormenta en un planeta: llegará cuando puedas pisar planetas."
                          : scene == AvatarScene::Bridge ? "En el puente de mando de tu nave."
                                                         : "Un holograma en medio del espacio.";
    u.Label(px, sy + 38.0f * s, 11.5f, planetHover ? kHot : kMuted, sceneNote);

    // Pestañas.
    const float ix = px + pw + 22.0f * s, iw = x + w - 18.0f * s - ix;
    static const char* kTabs[] = {"CUERPO", "CARA", "PELO Y MARCAS", "EQUIPO", "COLORES"};
    {
        float tx = ix;
        for (int i = 0; i < static_cast<int>(AvatarTab::Count); ++i) {
            const float tw = u.Width(12.0f, kTabs[i]) + 22.0f * s;
            u.Pill(tx, py, tw, 28.0f * s, kTabs[i], {HudActionType::Look, static_cast<int>(AvatarField::Tab), 0, i}, true, static_cast<int>(u.in.avatarTab) == i);
            tx += tw + 6.0f * s;
        }
    }
    float line = py + 42.0f * s;
    const float rowH = 30.0f * s, labelW = 150.0f * s;
    const auto cycle = [&](const std::string& name, AvatarField field, int value, int count, const std::string& shown) {
        u.Label(ix, line + 6.0f * s, 13.0f, kMuted, name);
        const float bx = ix + labelW, bw = iw - labelW;
        u.Pill(bx, line, 34.0f * s, rowH, "<", {HudActionType::Look, static_cast<int>(field), 0, (value + count - 1) % count});
        u.Center(bx + bw * 0.5f, line + 6.0f * s, 14.0f, kText, shown);
        u.Pill(bx + bw - 34.0f * s, line, 34.0f * s, rowH, ">", {HudActionType::Look, static_cast<int>(field), 0, (value + 1) % count});
        line += rowH + 6.0f * s;
    };
    const auto swatches = [&](const std::string& name, AvatarField field, int count, const std::function<Rgb(int)>& color, int chosen) {
        u.Label(ix, line + 6.0f * s, 13.0f, kMuted, name);
        const float bx = ix + labelW, gap = 6.0f * s;
        const float side = std::min(26.0f * s, (iw - labelW - gap * (count - 1)) / count);
        for (int i = 0; i < count; ++i) {
            const float sx = bx + i * (side + gap), sy2 = line + (rowH - side) * 0.5f;
            const bool hover = u.Hover(sx, sy2, side, side);
            u.d->AddRectFilled(ImVec2(sx, sy2), ImVec2(sx + side, sy2 + side), RgbColor(color(i)), 4.0f * s);
            if (i == chosen || hover) u.d->AddRect(ImVec2(sx - 3.0f * s, sy2 - 3.0f * s), ImVec2(sx + side + 3.0f * s, sy2 + side + 3.0f * s), i == chosen ? kYellow : kAmberDim, 5.0f * s, 0, 2.0f * s);
            if (hover && u.in.clicked) u.actions.push_back({HudActionType::Look, static_cast<int>(field), 0, i});
        }
        line += rowH + 8.0f * s;
    };
    // Una barra: se arrastra con el raton (o se pulsa donde se quiera) y los botones la mueven a pasos.
    const auto slider = [&](const std::string& name, AvatarField field, int value, int lo, int hi, int step, const std::string& shown) {
        u.Label(ix, line + 6.0f * s, 13.0f, kMuted, name);
        const float bx = ix + labelW, bw = iw - labelW;
        const int id = static_cast<int>(field);
        u.Pill(bx, line, 34.0f * s, rowH, "-", {HudActionType::Look, id, 0, std::max(value - step, lo)}, value > lo);
        u.Pill(bx + bw - 34.0f * s, line, 34.0f * s, rowH, "+", {HudActionType::Look, id, 0, std::min(value + step, hi)}, value < hi);
        const float tx = bx + 44.0f * s, tw = bw - 88.0f * s;
        const double fill = (value - lo) / double(hi - lo);
        const bool over = u.Hover(tx - 5.0f * s, line, tw + 10.0f * s, rowH), dragged = u.in.avatarDrag == id && u.in.mouseDown;
        u.Center(bx + bw * 0.5f, line - 1.0f * s, 11.5f, kText, shown);
        u.Segments(tx, line + rowH * 0.5f + 3.0f * s, tw, 7.0f * s, fill, kAmber);
        const float knob = tx + tw * static_cast<float>(fill);
        u.d->AddRectFilled(ImVec2(knob - 2.5f * s, line + rowH * 0.5f - 1.0f * s), ImVec2(knob + 2.5f * s, line + rowH * 0.5f + 14.0f * s), over || dragged ? kYellow : kText, 2.0f * s);
        if ((over && u.in.clicked) || dragged) {
            const float at = std::clamp((u.Mouse().x - tx) / tw, 0.0f, 1.0f);
            const int to = lo + static_cast<int>(std::lround(at * static_cast<float>(hi - lo)));
            if (to != value || u.in.clicked) u.actions.push_back({HudActionType::Look, id, 1, to});
        }
        line += rowH + 6.0f * s;
    };
    const auto n = [](auto e) { return static_cast<int>(e); };
    const std::string coat = CoatName(look.race);
    std::string coatLower = coat;
    if (!coatLower.empty()) coatLower[0] = static_cast<char>(coatLower[0] - 'A' + 'a');
    switch (u.in.avatarTab) {
        case AvatarTab::Body: {
            static const char* kParts[] = {"GENERAL", "TORSO", "PIERNAS", "COLUMNA"};
            const int part = n(u.in.avatarPart);
            const float tw = (iw - 18.0f * s) / 4.0f;
            for (int i = 0; i < n(AvatarPart::Count); ++i)
                u.Pill(ix + i * (tw + 6.0f * s), line, tw, 26.0f * s, kParts[i], {HudActionType::Look, n(AvatarField::Part), 0, i}, true, part == i);
            line += 36.0f * s;
            if (u.in.avatarPart == AvatarPart::General) {
                cycle("Raza", AvatarField::Race, n(look.race), n(AvatarRace::Count), Name(look.race));
                if (AvatarRaceHasGender(look.race))
                    slider("Género aparente", AvatarField::Gender, look.gender, 0, 100, 5, GenderName(look.gender));
                cycle("Complexión", AvatarField::Build, n(look.build), n(AvatarBuild::Count), IsBuildPreset(look) ? Name(look.build) : "A medida");
                slider("Altura", AvatarField::Height, look.heightCm, kAvatarMinCm, kAvatarMaxCm, 1, Format("%d cm", look.heightCm));
            }
            for (int i = n(kPartSliders[part][0]); i < n(kPartSliders[part][1]); ++i) {
                const auto which = static_cast<AvatarSlider>(i);
                const int value = look.Slider(which);
                slider(Name(which), static_cast<AvatarField>(n(AvatarField::BodyFirst) + i), value, 0, 100, 5, value == 50 ? std::string("0") : Format("%+d", value - 50));
            }
            if (u.in.avatarPart == AvatarPart::General) {
                swatches(coat, AvatarField::Skin, kSkinTones, [&](int i) { return SkinTone(i, look.race); }, look.skin);
                break;
            }
            if (u.in.avatarPart == AvatarPart::Spine) {
                u.Label(ix, line + 2.0f * s, 11.5f, kMuted, "Hacia la derecha, la curva se marca; hacia la izquierda, se endereza.");
                line += 20.0f * s;
            }
            u.Pill(ix, line + 4.0f * s, 200.0f * s, rowH, "RESTABLECER", {HudActionType::Look, n(AvatarField::ResetPart), 0, part});
            break;
        }
        case AvatarTab::Face: {
            static const char* kFaceParts[] = {"GENERAL", "FRENTE Y CEJAS", "NARIZ", "BOCA Y OREJAS"};
            const int part = n(u.in.avatarPart);
            const float tw = (iw - 18.0f * s) / 4.0f;
            for (int i = 0; i < n(AvatarPart::Count); ++i)
                u.Pill(ix + i * (tw + 6.0f * s), line, tw, 26.0f * s, kFaceParts[i], {HudActionType::Look, n(AvatarField::Part), 0, i}, true, part == i);
            line += 36.0f * s;
            if (part != 0) {
                for (int i = n(kFaceSliders[part][0]); i < n(kFaceSliders[part][1]); ++i) {
                    const auto which = static_cast<AvatarSlider>(i);
                    const int value = look.Slider(which);
                    slider(Name(which), static_cast<AvatarField>(n(AvatarField::BodyFirst) + i), value, 0, 100, 5, value == 50 ? std::string("0") : Format("%+d", value - 50));
                }
                u.Pill(ix, line + 4.0f * s, 200.0f * s, rowH, "RESTABLECER", {HudActionType::Look, n(AvatarField::ResetPart), 0, 10 + part});
                break;
            }
            cycle("Cara", AvatarField::Face, n(look.face), n(AvatarFace::Count), Name(look.face));
            cycle("Ojos", AvatarField::Eyes, n(look.eyes), n(AvatarEyes::Count), Name(look.eyes));
            swatches("Color de ojos", AvatarField::EyeColor, kPaletteSize, [](int i) { return PaletteColor(AvatarPaint::Eyes, i); }, look.eyeColor);
            cycle("Cejas", AvatarField::Brows, n(look.brows), n(AvatarBrows::Count), Name(look.brows));
            cycle("Pestañas", AvatarField::Lashes, n(look.lashes), n(AvatarLashes::Count), Name(look.lashes));
            cycle("Arrugas", AvatarField::Wrinkles, n(look.wrinkles), n(AvatarWrinkles::Count), Name(look.wrinkles));
            cycle("Rasgo", AvatarField::Trait, n(look.trait), n(AvatarTrait::Count), Name(look.trait));
            break;
        }
        case AvatarTab::Hair: {
            static const char* kHairPages[] = {"ESTILO Y COLOR", "MECHONES", "PELAJE", "TARJETAS"};
            const float hw = (iw - 6.0f * s * (n(AvatarHairPage::Count) - 1)) / static_cast<float>(n(AvatarHairPage::Count));
            for (int i = 0; i < n(AvatarHairPage::Count); ++i)
                u.Pill(ix + i * (hw + 6.0f * s), line, hw, 26.0f * s, kHairPages[i], {HudActionType::Look, n(AvatarField::HairPage), 0, i}, true, n(u.in.avatarHairPage) == i);
            line += 36.0f * s;
            if (u.in.avatarHairPage == AvatarHairPage::Coat) {
                // El pelaje de los hibridos: largo, mechones y los pelos que se distinguen del resto (los que dejan ver su forma).
                if (!AvatarRaceHasFur(look.race)) {
                    u.Label(ix, line, 11.5f, kHot, look.race == AvatarRace::Human ? "La raza humana no lleva pelaje: elige una híbrida." : "Esta raza no lleva pelaje (escamas o plumas, más adelante).");
                    line += 24.0f * s;
                } else if (look.race != AvatarRace::Feline) {
                    u.Label(ix, line, 11.5f, kMuted, "Por ahora el pelaje completo solo está en la raza felina.");
                    line += 24.0f * s;
                }
                const auto pct = [](int v) { return Format("%d %%", v); };
                slider("Largo del pelaje", AvatarField::FurLength, look.furLength, 0, 100, 5, Format("x%.2f", CoatLengthFactor(look)));
                slider("Masificación (mechones)", AvatarField::FurClump, look.furClump, 0, 100, 5, pct(look.furClump));
                slider("Pelos espesos", AvatarField::FurThick, look.furThick, 0, 100, 5, pct(look.furThick));
                slider("Pelos canosos", AvatarField::FurGrizzle, look.furGrizzle, 0, 100, 5, pct(look.furGrizzle));
                slider("Pelos oscuros", AvatarField::FurDark, look.furDark, 0, 100, 5, pct(look.furDark));
                slider("Paso entre colores", AvatarField::CoatBlend, look.coatBlend, 0, 100, 5, look.coatBlend == 0 ? std::string("Nítido") : look.coatBlend >= 100 ? std::string("Muy difuminado") : Format("%d %%", look.coatBlend));
                // Estilo del pelaje (ajuste de gusto, para todos los tripulantes): mechones sueltos, textura suave o con picos de dibujo.
                {
                    static const char* const kFurStyles[] = {"MECHONES", "TEXTURA", "PICOS DE DIBUJO"};
                    const float gap = 6.0f * s, pw = (iw - 2.0f * gap) / 3.0f;
                    const bool layered = u.in.settings.graphics.fur == 1;  // los de textura son capas: piden el pelaje semirrealista
                    for (int i = 0; i < 3; ++i)
                        u.Pill(ix + static_cast<float>(i) * (pw + gap), line, pw, 26.0f * s, kFurStyles[i], {HudActionType::Graphics, static_cast<int>(GraphicsOption::FurStyle), 0, i}, i == 0 || layered,
                               (layered ? u.in.settings.furStyle : 0) == i);
                    line += 30.0f * s;
                    if (!layered) {
                        u.Label(ix, line + 2.0f * s, 11.5f, kMuted, "Textura y picos piden el pelaje semirrealista (Ajustes, Gráficos).");
                        line += 20.0f * s;
                    }
                }
                // Pelaje cuidado: mechones cortos peinados y parejos, menos pelos sueltos.
                u.Pill(ix, line, iw, 26.0f * s, u.in.settings.furGroomed ? "PELAJE CUIDADO: SÍ" : "PELAJE CUIDADO: NO", {HudActionType::Graphics, static_cast<int>(GraphicsOption::FurGroomed)}, true,
                       u.in.settings.furGroomed);
                line += 30.0f * s;
                u.Label(ix, line + 2.0f * s, 11.5f, kMuted, "Los colores de las zonas y las marcas se eligen en «Estilo y color».");
                line += 20.0f * s;
                break;
            }
            if (u.in.avatarHairPage == AvatarHairPage::Cards) {
                // Editor de tarjetas de pelo (FurCards.h): se pinchan en la figura, y las barras cambian la elegida (o, sin
                // ninguna, la siguiente que se ponga). Con la simetria, cada cambio lleva su gemela reflejada.
                const FurCardEditor& ed = FurCardEdit();
                const FurCard* chosen = FindFurCard(ed.selected);
                const FurCard& shown = chosen ? *chosen : ed.brush;
                const auto act = [&](FurCardField f, int value, int drag = 0) { return HudAction{HudActionType::FurCard, static_cast<int>(f), drag, value}; };
                if (look.race != AvatarRace::Feline) {
                    u.Label(ix, line, 11.5f, kHot, "Por ahora las tarjetas solo valen para la raza felina.");
                    line += 24.0f * s;
                }
                const float bh = 26.0f * s, gap = 6.0f * s;
                // Fila 1: simetria, marcas, quitar, limpiar.
                {
                    const float bw = (iw - 3.0f * gap) / 4.0f;
                    u.Pill(ix, line, bw, bh, ed.symmetry ? "SIMETRÍA: SÍ" : "SIMETRÍA: NO", act(FurCardField::Symmetry, ed.symmetry ? 0 : 1), true, ed.symmetry);
                    u.Pill(ix + (bw + gap), line, bw, bh, ed.markers ? "PUNTOS: SÍ" : "PUNTOS: NO", act(FurCardField::Markers, ed.markers ? 0 : 1), true, ed.markers);
                    u.Pill(ix + 2.0f * (bw + gap), line, bw, bh, "QUITAR", act(FurCardField::Remove, 0), chosen != nullptr);
                    u.Pill(ix + 3.0f * (bw + gap), line, bw, bh, "LIMPIAR", act(FurCardField::Clear, 0), !FurCards().empty());
                    line += bh + gap;
                }
                // Copiar los valores de la elegida y pegarlos en otra (la plantilla es la misma que usan las tarjetas nuevas).
                // Al lado, que barras se ven: las medidas o las curvas (no caben todas).
                {
                    const float bw = (iw - 3.0f * gap) / 4.0f;
                    u.Pill(ix, line, bw, bh, "COPIAR", act(FurCardField::Copy, 0), chosen != nullptr);
                    u.Pill(ix + (bw + gap), line, bw, bh, "PEGAR", act(FurCardField::Paste, 0), chosen != nullptr);
                    u.Pill(ix + 2.0f * (bw + gap), line, bw, bh, "MEDIDAS", act(FurCardField::Panel, 0), true, ed.panel == 0);
                    u.Pill(ix + 3.0f * (bw + gap), line, bw, bh, "CURVAS", act(FurCardField::Panel, 1), true, ed.panel == 1);
                    line += bh + gap;
                }
                // Fila 2: la camara.
                {
                    static const char* kView[] = {"<", ">", "+", "-", "^", "v", "CENTRAR"};  // la fuente del menú no tiene flechas ni el signo menos
                    const float vw = (iw - 6.0f * gap) / 8.0f;
                    for (int i = 0; i < 6; ++i) u.Pill(ix + i * (vw + gap), line, vw, bh, kView[i], act(FurCardField::View, i));
                    u.Pill(ix + 6.0f * (vw + gap), line, 2.0f * vw + gap, bh, kView[6], act(FurCardField::View, 6));
                    line += bh + gap;
                }
                // Las barras, apretadas (la lista es larga).
                const float ch = 24.0f * s, bx = ix + 120.0f * s, bw = iw - 120.0f * s;
                const auto bar = [&](const char* name, FurCardField f, int value, int lo, int hi, int step, const std::string& text) {
                    const int id = 1000 + static_cast<int>(f);
                    u.Label(ix, line + 4.0f * s, 12.0f, kMuted, name);
                    const float tx = bx, tw = bw - 62.0f * s;
                    const double fill = std::clamp((value - lo) / double(hi - lo), 0.0, 1.0);
                    const bool over = u.Hover(tx - 5.0f * s, line, tw + 10.0f * s, ch), dragged = u.in.avatarDrag == id && u.in.mouseDown;
                    u.Segments(tx, line + ch * 0.5f, tw, 6.0f * s, fill, kAmber);
                    const float knob = tx + tw * static_cast<float>(fill);
                    u.d->AddRectFilled(ImVec2(knob - 2.5f * s, line + 2.0f * s), ImVec2(knob + 2.5f * s, line + ch - 2.0f * s), over || dragged ? kYellow : kText, 2.0f * s);
                    u.Label(tx + tw + 8.0f * s, line + 4.0f * s, 12.0f, kText, text);
                    if ((over && u.in.clicked) || dragged) {
                        const float at = std::clamp((u.Mouse().x - tx) / tw, 0.0f, 1.0f);
                        int to = lo + static_cast<int>(std::lround(at * static_cast<float>(hi - lo) / static_cast<float>(step))) * step;
                        to = std::clamp(to, lo, hi);
                        if (to != value || u.in.clicked) u.actions.push_back(act(f, to, 1));
                    }
                    line += ch + 3.0f * s;
                };
                const auto mm = [](float m) { return static_cast<int>(std::lround(m * 1000.0f)); };
                const auto pc = [](float v) { return static_cast<int>(std::lround(v * 100.0f)); };
                if (ed.panel == 0) {
                    bar("Largo", FurCardField::Length, mm(shown.length), 10, 200, 2, Format("%d mm", mm(shown.length)));
                    bar("Ancho", FurCardField::Width, mm(shown.width), 6, 100, 2, Format("%d mm", mm(shown.width)));
                    bar("Opacidad", FurCardField::Opacity, pc(shown.opacity), 10, 100, 5, Format("%d %%", pc(shown.opacity)));
                    bar("Dirección", FurCardField::Yaw, static_cast<int>(std::lround(shown.yaw)), -180, 180, 5, Format("%+d°", static_cast<int>(std::lround(shown.yaw))));
                    bar("Separación", FurCardField::Lift, pc(shown.lift), 0, 100, 5, Format("%d %%", pc(shown.lift)));
                    bar("Caída", FurCardField::Sag, pc(shown.sag), 0, 100, 5, Format("%d %%", pc(shown.sag)));
                    bar("Abombado", FurCardField::Bulge, pc(shown.bulge), 0, 100, 5, Format("%d %%", pc(shown.bulge)));
                    bar("Variante", FurCardField::Variant, shown.variant, 0, kFurCardVariants, 1, shown.variant == 0 ? std::string("azar") : Format("%d", shown.variant));
                } else {
                    // La forma de partida (cambia todas las de abajo) y la imagen, como botones; luego las curvas.
                    {
                        const float pw2 = 30.0f * s;
                        u.Label(ix, line + 4.0f * s, 12.0f, kMuted, "Forma");
                        u.Pill(bx, line, pw2, 24.0f * s, "<", act(FurCardField::Preset, ed.preset - 1));
                        u.Center(bx + (bw - 62.0f * s) * 0.5f, line + 4.0f * s, 12.5f, kText, FurCardPresetName(ed.preset));
                        u.Pill(bx + bw - 62.0f * s - pw2, line, pw2, 24.0f * s, ">", act(FurCardField::Preset, ed.preset + 1));
                        line += 27.0f * s;
                        u.Label(ix, line + 4.0f * s, 12.0f, kMuted, "Imagen");
                        const float iw2 = (bw - 62.0f * s - gap) / 2.0f;
                        u.Pill(bx, line, iw2, 24.0f * s, "MECHÓN", act(FurCardField::Style, 0), true, shown.style == 0);
                        u.Pill(bx + iw2 + gap, line, iw2, 24.0f * s, "DETALLADO", act(FurCardField::Style, 1), true, shown.style == 1);
                        line += 27.0f * s;
                    }
                    const auto sp = [](float v) { return static_cast<int>(std::lround(v * 100.0f)); };
                    const auto signedText = [](int v) { return v == 0 ? std::string("0") : Format("%+d", v); };
                    bar("Curva", FurCardField::Curl, sp(shown.curl), -100, 100, 5, signedText(sp(shown.curl)));
                    bar("Ondulación (S)", FurCardField::Wave, sp(shown.wave), -100, 100, 5, signedText(sp(shown.wave)));
                    bar("Torsión", FurCardField::Twist, sp(shown.twist), -100, 100, 5, signedText(sp(shown.twist)));
                    bar("Punta vuelta", FurCardField::Flick, pc(shown.flick), 0, 100, 5, Format("%d %%", pc(shown.flick)));
                    bar("Afinado", FurCardField::Taper, pc(shown.taper), 0, 100, 5, Format("%d %%", pc(shown.taper)));
                    bar("Variante", FurCardField::Variant, shown.variant, 0, shown.style == 1 ? kFurLockVariants : kFurCardVariants, 1, shown.variant == 0 ? std::string("azar") : Format("%d", shown.variant));
                }
                u.Label(ix, line + 2.0f * s,  11.0f, kMuted, chosen ? Format("Tarjeta %d elegida: arrástrala para moverla o pincha en la piel para poner otra.", chosen->id)
                                                                   : Format("%d tarjetas. Pincha en la figura para poner una; arrastra un punto para moverla.", static_cast<int>(FurCards().size())));
                break;
            }
            if (u.in.avatarHairPage == AvatarHairPage::Locks) {
                // Mechones: cada uno es un punto de la cabeza y hacia donde se empuja el pelo de alrededor.
                const int which = std::clamp(u.in.avatarLock, 0, kHairLocks - 1);
                const HairLock& lock = look.locks[static_cast<std::size_t>(which)];
                // Los cuatro mechones (con * los que ya estan movidos) y, al lado, el boton de devolver el elegido a su sitio.
                const float lw = (iw - 6.0f * kHairLocks * s) / (kHairLocks + 2);
                for (int i = 0; i < kHairLocks; ++i)
                    u.Pill(ix + i * (lw + 6.0f * s), line, lw, 26.0f * s, Format("%d%s", i + 1, look.locks[static_cast<std::size_t>(i)].Active() ? "*" : ""), {HudActionType::Look, n(AvatarField::HairLockPick), 0, i}, true, which == i);
                u.Pill(ix + kHairLocks * (lw + 6.0f * s), line, lw * 2.0f, 26.0f * s, "RESTABLECER", {HudActionType::Look, n(AvatarField::HairLockReset), 0, which}, lock.Active());
                line += 36.0f * s;
                if (!(look.hair != AvatarHair::Shaved && look.hair != AvatarHair::Mohawk && look.hair != AvatarHair::Locks && look.hair != AvatarHair::Bun && look.hair != AvatarHair::Bald)) {
                    u.Label(ix, line, 11.5f, kHot, "Este peinado no se puede mover: elige uno de malla (Corto, Largo, Afro...).");
                    line += 24.0f * s;
                }
                const auto bar = [&](const char* name, HairLockBar b, int value, const std::string& shown) {
                    slider(name, static_cast<AvatarField>(n(AvatarField::LockFirst) + which * n(HairLockBar::Count) + n(b)), value, 0, 100, 5, shown);
                };
                const auto signedShown = [](int v) { return v == 50 ? std::string("0") : Format("%+d", v - 50); };
                bar("Punto: izq.–der.", HairLockBar::AtSide, lock.at[0], signedShown(lock.at[0]));
                bar("Punto: altura", HairLockBar::AtHeight, lock.at[1], Format("%d", lock.at[1]));
                bar("Punto: delante", HairLockBar::AtFront, lock.at[2], signedShown(lock.at[2]));
                bar("Empuje: lados", HairLockBar::PushSide, lock.push[0], signedShown(lock.push[0]));
                bar("Empuje: arriba", HairLockBar::PushUp, lock.push[1], signedShown(lock.push[1]));
                bar("Empuje: delante", HairLockBar::PushFront, lock.push[2], signedShown(lock.push[2]));
                bar("Grosor", HairLockBar::Radius, lock.radius, Format("%d", lock.radius));
                cycle("Simétrico", static_cast<AvatarField>(n(AvatarField::LockFirst) + which * n(HairLockBar::Count) + n(HairLockBar::Mirror)), lock.mirror, 2, lock.mirror ? "Sí, en los dos lados" : "No");
                break;
            }
            cycle("Peinado", AvatarField::Hair, n(look.hair), n(AvatarHair::Count), Name(look.hair));
            swatches("Color de pelo", AvatarField::HairColor, kPaletteSize, [](int i) { return PaletteColor(AvatarPaint::Hair, i); }, look.hairColor);
            cycle("Marcas de " + coatLower, AvatarField::Marks, n(look.marks), n(AvatarMarks::Count), Name(look.marks));
            swatches("Color de marcas", AvatarField::MarkColor, kPaletteSize, [](int i) { return PaletteColor(AvatarPaint::Marks, i); }, PaletteIndex(AvatarPaint::Marks, look.markRgb));
            if (look.race != AvatarRace::Human) {
                // El color libre de las marcas (sobre la muestra elegida), su grosor y la zona clara. El difuminado («Paso entre
                // colores») esta en la pagina del pelaje: aqui no cabe.
                float hue = 0.0f, saturation = 0.0f, value = 0.0f;
                RgbToHsv(look.markRgb, hue, saturation, value);
                const int h = static_cast<int>(std::lround(hue)), sa = static_cast<int>(std::lround(saturation * 100.0f)), va = static_cast<int>(std::lround(value * 100.0f));
                slider("Tono de marcas", AvatarField::MarkHue, h, 0, 360, 5, Format("%d°", h));
                slider("Saturación de marcas", AvatarField::MarkSaturation, sa, 0, 100, 5, Format("%d %%", sa));
                slider("Brillo de marcas", AvatarField::MarkValue, va, 0, 100, 5, Format("%d %%", va));
                slider("Grosor de marcas", AvatarField::MarkWidth, look.markWidth, 0, 100, 5, look.markWidth == 50 ? std::string("El del dibujo") : Format("%+d", look.markWidth - 50));
                slider("Zona clara", AvatarField::LightTone, look.lightTone, 0, 100, 5, look.lightTone == 0 ? std::string("Sin ella") : look.lightTone == 50 ? std::string("Crema") : look.lightTone >= 100 ? std::string("Blanca") : Format("%d %%", look.lightTone));
            }
            break;
        }
        case AvatarTab::Gear: {
            cycle("Ropa", AvatarField::Outfit, n(look.outfit), n(AvatarOutfit::Count), Name(look.outfit));
            cycle("Sombrero", AvatarField::Hat, n(look.hat), n(AvatarHat::Count), Name(look.hat));
            cycle("Casco", AvatarField::Helmet, n(look.helmet), n(AvatarHelmet::Count), Name(look.helmet));
            cycle("Espalda", AvatarField::Pack, n(look.pack), n(AvatarPack::Count), Name(look.pack));
            // Las armaduras, todas a la vista: las que faltan, apagadas, para saber que existen.
            u.Label(ix, line + 4.0f * s, 13.0f, kMuted, "Armadura");
            line += 24.0f * s;
            const float cw = (iw - 6.0f * s) / 2.0f;
            int locked = 0;
            for (int i = 0; i < n(AvatarArmor::Count); ++i) {
                const auto armor = static_cast<AvatarArmor>(i);
                const bool open = ArmorUnlocked(u.in.settings.armorUnlocked, armor);
                locked += open ? 0 : 1;
                const float cx2 = ix + (i % 2) * (cw + 6.0f * s), cy2 = line + (i / 2) * (rowH + 6.0f * s);
                u.Pill(cx2, cy2, cw, rowH, open ? Upper(Name(armor)) : Upper(Name(armor)) + " ×", {HudActionType::Look, static_cast<int>(AvatarField::Armor), 0, i}, open, look.armor == armor);
            }
            line += 3 * (rowH + 6.0f * s);
            if (locked > 0) u.Label(ix, line, 11.5f, kMuted, Format("× bloqueada: %d por conseguir jugando.", locked));
            line += 20.0f * s;
            break;
        }
        default:
            swatches("Traje", AvatarField::Suit, kPaletteSize, [](int i) { return PaletteColor(AvatarPaint::Suit, i); }, PaletteIndex(AvatarPaint::Suit, look.suit));
            swatches("Detalles", AvatarField::Trim, kPaletteSize, [](int i) { return PaletteColor(AvatarPaint::Trim, i); }, PaletteIndex(AvatarPaint::Trim, look.trim));
            swatches("Visor", AvatarField::Visor, kPaletteSize, [](int i) { return PaletteColor(AvatarPaint::Visor, i); }, PaletteIndex(AvatarPaint::Visor, look.visor));
            break;
    }
    MenuButton(u, ix, y + h - 150.0f * s, iw, 44.0f * s, "AL AZAR", "Un aspecto nuevo cada vez", nullptr, {HudActionType::Look, static_cast<int>(AvatarField::Random), 0, static_cast<int>(u.t * 1000.0)}, 1);
    u.Label(ix, y + h - 92.0f * s, 11.5f, kMuted, "Así te ven los demás a pie, también en las partidas de otros.");
    MenuButton(u, x + w - 238.0f * s, y + h - 52.0f * s, 220.0f * s, 38.0f * s, "VOLVER", "", "ESC", {HudActionType::MenuPage, static_cast<int>(MenuPage::Main)}, 0);
}

// Una muestra de cada interfaz dentro de su tarjeta: la minimalista con dos ventanas redondas y
// barras gruesas; la experta con paneles, un reloj, un radar y columnas de cifras.
void InterfacePreview(const Ui& u, float x, float y, float w, float h, bool minimal, bool lit) {
    const float s = u.s;
    u.d->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), Rgba(6, 3, 2, 0.75f), 8.0f * s);
    u.d->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), lit ? kAmberDim : kAmberFaint, 8.0f * s);
    // La nave en el centro, como en la partida.
    const float cx = x + w * 0.5f, cy = y + h * 0.55f;
    u.d->AddCircle(ImVec2(cx, cy), 16.0f * s, Rgba(255, 220, 160, 0.35f), 24, 2.0f * s);
    u.d->AddCircleFilled(ImVec2(cx, cy), 6.0f * s, Rgba(150, 220, 255, 0.6f), 12);
    if (minimal) {
        const float pw = w * 0.30f, r = 6.0f * s;
        const auto card = [&](float px, float py, float ph, int bars) {
            u.d->AddRectFilled(ImVec2(px, py), ImVec2(px + pw, py + ph), Rgba(30, 16, 8, 0.95f), r);
            u.d->AddRect(ImVec2(px, py), ImVec2(px + pw, py + ph), Rgba(255, 170, 60, 0.45f), r);
            u.d->AddRectFilled(ImVec2(px + 8.0f * s, py + 8.0f * s), ImVec2(px + pw * 0.55f, py + 15.0f * s), kText, 3.0f * s);
            for (int b = 0; b < bars; ++b) {
                const float by = py + 26.0f * s + static_cast<float>(b) * 17.0f * s;
                const float fill = 0.35f + 0.6f * Hash(b * 3 + bars);
                u.d->AddRectFilled(ImVec2(px + 8.0f * s, by), ImVec2(px + pw - 8.0f * s, by + 7.0f * s), Rgba(255, 150, 40, 0.15f), 3.5f * s);
                u.d->AddRectFilled(ImVec2(px + 8.0f * s, by), ImVec2(px + 8.0f * s + (pw - 16.0f * s) * fill, by + 7.0f * s), b == 1 ? kVoid : b == 2 ? kNeutral : kYellow, 3.5f * s);
            }
        };
        card(x + 10.0f * s, y + 10.0f * s, 88.0f * s, 3);
        card(x + w - pw - 10.0f * s, y + 10.0f * s, 60.0f * s, 2);
        // Una ventana plegada: solo su cabecera.
        u.d->AddRectFilled(ImVec2(x + 10.0f * s, y + 106.0f * s), ImVec2(x + 10.0f * s + pw, y + 122.0f * s), Rgba(30, 16, 8, 0.95f), r);
        u.Chevron(x + pw, y + 114.0f * s, 3.5f * s, false, kAmber);
        return;
    }
    // Experta: paneles cortados con cifras, un reloj de velocidad, el radar y la estructura.
    const auto panel = [&](float px, float py, float pw, float ph, int rows) {
        const float cut = 5.0f * s;
        const ImVec2 p[6] = {{px + cut, py}, {px + pw, py}, {px + pw, py + ph - cut}, {px + pw - cut, py + ph}, {px, py + ph}, {px, py + cut}};
        u.d->AddConvexPolyFilled(p, 6, Rgba(30, 16, 8, 0.95f));
        u.d->AddPolyline(p, 6, kAmberDim, ImDrawFlags_Closed, 1.0f);
        for (int k = 0; k < rows; ++k) {
            const float ry = py + 10.0f * s + static_cast<float>(k) * 8.0f * s;
            u.d->AddLine(ImVec2(px + 6.0f * s, ry), ImVec2(px + pw * (0.35f + 0.25f * Hash(k + rows)), ry), kMuted, 1.0f);
            u.d->AddLine(ImVec2(px + pw * 0.72f, ry), ImVec2(px + pw - 6.0f * s, ry), kText, 1.0f);
        }
    };
    const float pw = w * 0.28f;
    panel(x + 8.0f * s, y + 8.0f * s, pw, 70.0f * s, 0);
    u.Arc(x + 8.0f * s + 24.0f * s, y + 40.0f * s, 16.0f * s, kTau * 0.375f, kTau * 1.125f, kAmberFaint, 3.0f * s);
    u.Arc(x + 8.0f * s + 24.0f * s, y + 40.0f * s, 16.0f * s, kTau * 0.375f, kTau * 0.7f, kAmber, 3.0f * s);
    for (int k = 0; k < 3; ++k) u.Segments(x + 52.0f * s, y + 22.0f * s + static_cast<float>(k) * 16.0f * s, pw - 52.0f * s, 4.0f * s, 0.3 + 0.3 * k, k == 1 ? kVoid : kYellow, 10);
    panel(x + 8.0f * s, y + 84.0f * s, pw, 44.0f * s, 4);
    panel(x + w - pw - 8.0f * s, y + 8.0f * s, pw, 54.0f * s, 5);
    panel(x + w - pw - 8.0f * s, y + 68.0f * s, pw, 60.0f * s, 6);
    const float rx = x + w * 0.5f, ry = y + h - 22.0f * s;
    panel(rx - 48.0f * s, ry - 20.0f * s, 96.0f * s, 34.0f * s, 0);
    u.d->AddEllipse(ImVec2(rx, ry), ImVec2(36.0f * s, 8.0f * s), kAmberDim, 0.0f, 32, 1.0f);
    u.d->AddEllipse(ImVec2(rx, ry - 6.0f * s), ImVec2(36.0f * s, 8.0f * s), kAmberFaint, 0.0f, 32, 1.0f);
}

// La primera vez: elegir entre la interfaz minimalista y la experta. Se puede cambiar despues en
// la configuracion, y cada ventana se pliega en las dos.
void InterfaceChoice(const Ui& u, float width, float height) {
    const float s = u.s;
    const float cardW = std::min(560.0f * s, (width - 140.0f * s) * 0.5f), gap = 40.0f * s;
    const float cardH = std::min(470.0f * s, height - 300.0f * s);
    const float top = std::max(200.0f * s, (height - cardH) * 0.5f + 40.0f * s);
    const std::string title = "ELIGE TU INTERFAZ";
    u.Title((width - u.TitleWidth(34.0f, title)) * 0.5f, top - 104.0f * s, 34.0f, kAmber, title);
    u.Center(width * 0.5f, top - 52.0f * s, 16.0f, kText, "Dos formas de llevar la nave. Puedes cambiarla cuando quieras en CONFIGURACIÓN.");

    struct Card { const char* name; const char* tagline; const char* points[4]; };
    static const Card cards[2] = {
        {"MINIMALISTA", "Para jugar tranquilo",
         {"Letra grande y poco detalle", "Porcentajes y unidades sencillas", "Las cifras reales, en DETALLES", "Ventanas que se pliegan"}},
        {"EXPERTA", "Para quien quiere cada dato",
         {"Unidades reales: EJ, kt, km, c", "Radar 3D, reloj y gráficas", "Estructura de la nave por zonas", "Ventanas que se pliegan"}},
    };
    const float left = (width - cardW * 2.0f - gap) * 0.5f;
    for (int i = 0; i < 2; ++i) {
        const Card& c = cards[i];
        const float arrive = std::clamp(static_cast<float>((u.in.pageClock - 0.08 * i) / 0.32), 0.0f, 1.0f);
        if (arrive <= 0.0f) continue;
        const float ease = 1.0f - (1.0f - arrive) * (1.0f - arrive);
        const float x = left + static_cast<float>(i) * (cardW + gap), y = top + (1.0f - ease) * 60.0f * s;
        const bool chosen = (i == 0 && u.in.settings.uiStyle == UiStyle::Minimal) || (i == 1 && u.in.settings.uiStyle == UiStyle::Expert);
        const bool hover = u.Hover(x, y, cardW, cardH);
        const float r = 14.0f * s;
        if (hover) u.d->AddRect(ImVec2(x - 5.0f * s, y - 5.0f * s), ImVec2(x + cardW + 5.0f * s, y + cardH + 5.0f * s), Rgba(255, 170, 40, 0.25f), r + 4.0f * s, 0, 6.0f * s);
        u.d->AddRectFilled(ImVec2(x, y), ImVec2(x + cardW, y + cardH), hover ? Rgba(40, 18, 6, 0.92f) : Rgba(18, 9, 4, 0.88f), r);
        u.d->AddRect(ImVec2(x, y), ImVec2(x + cardW, y + cardH), hover || chosen ? kYellow : kAmberDim, r, 0, (hover ? 2.2f : 1.4f) * s);

        const float ix = x + 28.0f * s, iw = cardW - 56.0f * s;
        u.Title(ix, y + 24.0f * s, 30.0f, hover ? kYellow : kAmber, c.name);
        u.Label(ix, y + 66.0f * s, 16.0f, kMuted, c.tagline);
        const float previewH = std::min(150.0f * s, cardH - 290.0f * s);
        if (previewH > 60.0f * s) InterfacePreview(u, ix, y + 96.0f * s, iw, previewH, i == 0, hover);
        float line = y + 96.0f * s + std::max(previewH, 0.0f) + 20.0f * s;
        for (const char* point : c.points) {
            u.d->AddCircleFilled(ImVec2(ix + 5.0f * s, line + 10.0f * s), 3.5f * s, i == 0 ? kNeutral : kSignal);
            u.Label(ix + 20.0f * s, line, 16.0f, kText, point);
            line += 28.0f * s;
        }
        const float bh = 46.0f * s;
        u.Pill(ix, y + cardH - bh - 22.0f * s, iw, bh, chosen ? "ELEGIDA" : "ELEGIR " + std::string(c.name), {HudActionType::SetUiStyle, i}, true, chosen || hover);
        if (hover && u.in.clicked && !(u.in.mouseY >= y + cardH - bh - 22.0f * s)) u.actions.push_back({HudActionType::SetUiStyle, i});
    }
    u.Center(width * 0.5f, std::min(top + cardH + 30.0f * s, height - 70.0f * s), 13.0f, kMuted, "La letra se puede agrandar en CONFIGURACIÓN  ·  ESC: la experta");
}

void Menu(const Ui& flat, float width, float height) {
    const float s = flat.s;
    if (flat.in.page == MenuPage::Interface) {
        MenuBackdrop(flat, width, height);
        Logo(flat, 70.0f * s, 44.0f * s, 48.0f, false);
        InterfaceChoice(flat, width, height);
        return;
    }
    // El resto del menu va en el cristal curvo del visor: se dibuja recto y al final se abomba.
    Ui u = flat;
    u.curve = 0.05f;
    u.curveW = width;
    u.curveH = height;
    const int hologramFirst = u.d->VtxBuffer.Size;

    // Visor de casco sobre la nebulosa en 3D, que se va escaneando.
    NebulaScan(u, width, height);
    HelmetVisor(u, width, height);

    // Cabecera minima: el logotipo pequeno y la pagina en la que se esta.
    const float left = 110.0f * s;
    const float headY = 64.0f * s;
    Logo(u, left, headY - 8.0f * s, 34.0f, false);
    const float headLine = headY + 38.0f * s;
    u.d->AddLine(ImVec2(left, headLine), ImVec2(width * 0.5f, headLine), kVisor);
    const char* pageName = u.in.page == MenuPage::Main ? "BIENVENIDO" : u.in.page == MenuPage::NewGame ? "NUEVA MISIÓN" : u.in.page == MenuPage::Settings ? "CONFIGURACIÓN"
                         : u.in.page == MenuPage::Graphics ? "GRÁFICOS" : u.in.page == MenuPage::Credits ? "CRÉDITOS" : u.in.page == MenuPage::Avatar ? "TRIPULANTE" : "PARTIDA EN RED";
    u.Spaced(left, headLine + 10.0f * s, 12.0f, Rgba(236, 222, 210, 0.75f), pageName);
    u.Right(width * 0.5f, headLine + 10.0f * s, 10.0f, kVisor, "NEBULOSA NARANJA  //  N-42");

    const float bx = left + 30.0f * s, bw = 430.0f * s;
    float by = height * 0.36f;
    std::string hint;
    const int pageFirst = u.d->VtxBuffer.Size;  // las paginas con panel se pasan al color del visor
    switch (u.in.page) {
        case MenuPage::Main: {
            int order = 0;
            const float step = 40.0f * s;
            if (!u.in.savedGame.empty()) {
                MenuItem(u, bx, by, "CONTINUAR MISIÓN", u.in.savedGame, {HudActionType::LoadGame}, order++, hint);
                by += step;
            }
            MenuItem(u, bx, by, "NUEVA MISIÓN", "Cinco modos, de Pacífico a Realista", {HudActionType::MenuPage, static_cast<int>(MenuPage::NewGame)}, order++, hint);
            by += step;
            MenuItem(u, bx, by, "CONFIGURACIÓN", std::string(u.in.settings.Minimal() ? "Interfaz minimalista" : "Interfaz experta") + "  ·  Gráficos: " + (u.in.settings.Custom() ? "Personalizada" : Profile(u.in.settings.quality).name), {HudActionType::MenuPage, static_cast<int>(MenuPage::Settings)}, order++, hint);
            by += step;
            MenuItem(u, bx, by, "PARTIDA EN RED", u.in.net.joined ? "En la partida de " + u.in.net.where : u.in.net.hosting ? std::string("Tu partida está abierta a la red") : std::string("Abrir la tuya o entrar en la de otro"),
                     {HudActionType::MenuPage, static_cast<int>(MenuPage::Network)}, order++, hint);
            by += step;
            MenuItem(u, bx, by, "TRIPULANTE", std::string("Tu aspecto a pie: ") + Name(u.in.settings.look.helmet) + ", " + std::to_string(u.in.settings.look.heightCm) + " cm",
                     {HudActionType::MenuPage, static_cast<int>(MenuPage::Avatar)}, order++, hint);
            by += step;
            MenuItem(u, bx, by, "CRÉDITOS", "Quién hizo Epsilon", {HudActionType::MenuPage, static_cast<int>(MenuPage::Credits)}, order++, hint);
            by += step;
            // Una partida que no se pudo cargar: se dice por que, y que la nueva la sustituira.
            if (u.in.savedGame.empty() && !u.in.saveProblem.empty()) {
                const ImVec4 clip(bx, by, bx + bw, by + 80.0f * s);
                const std::string text = "PARTIDA GUARDADA NO VÁLIDA: " + u.in.saveProblem;
                u.d->AddText(u.text, 12.0f * s, ImVec2(bx, by), kHot, text.c_str(), nullptr, bw, &clip);
            }
            // Abortar, abajo a la izquierda, en su placa.
            const float qx = left, qy = height - 96.0f * s, qw = 150.0f * s, qh = 30.0f * s;
            const bool qh_over = u.Hover(qx, qy, qw, qh);
            const float lean = qh * 0.4f;
            const ImVec2 q[6] = {{qx + lean, qy}, {qx + qw - lean, qy}, {qx + qw, qy + qh * 0.5f}, {qx + qw - lean, qy + qh}, {qx + lean, qy + qh}, {qx, qy + qh * 0.5f}};
            if (qh_over) u.d->AddConvexPolyFilled(q, 6, Rgba(255, 70, 56, 0.16f));
            u.d->AddPolyline(q, 6, qh_over ? kVisorLit : kVisor, ImDrawFlags_Closed, 1.2f * s);
            u.Center(qx + qw * 0.5f, qy + 7.0f * s, 13.0f, qh_over ? Rgba(255, 244, 236) : Rgba(236, 222, 210, 0.7f), "ABORTAR");
            if (qh_over) {
                hint = "Salir del juego";
                if (u.in.clicked) u.actions.push_back({HudActionType::Quit});
            }
            break;
        }
        case MenuPage::NewGame: {
            if (!u.in.savedGame.empty()) u.Label(bx, by - 30.0f * s, 11.0f, kVisorLit, "SUSTITUYE A LA GUARDADA");
            const float step = 40.0f * s;
            for (int i = 0; i < static_cast<int>(GameModeId::Count); ++i) {
                const GameMode& mode = ModeInfo(static_cast<GameModeId>(i));
                u.Label(bx - 48.0f * s, by + 4.0f * s, 11.0f, kVisor, Format("0%d", i + 1));
                MenuItem(u, bx, by, Upper(mode.name), mode.description, {HudActionType::StartMode, i}, i, hint);
                by += step;
            }
            by += 14.0f * s;
            MenuItem(u, bx, by, "VOLVER", "Al menú principal  ·  ESC", {HudActionType::MenuPage, static_cast<int>(MenuPage::Main)}, 6, hint);
            break;
        }
        case MenuPage::Settings:
            SettingsPanel(u, bx - 40.0f * s, std::max(std::min(headLine + 44.0f * s, height - (SettingsHeight() + 60.0f) * s), 20.0f * s), bw + 50.0f * s, false);
            break;
        case MenuPage::Interface:
            break;  // la dibuja InterfaceChoice, a pantalla completa
        case MenuPage::Graphics:
            GraphicsPanel(u, bx - 40.0f * s, std::min(headLine + 44.0f * s, height - 560.0f * s), bw + 50.0f * s);
            break;
        case MenuPage::Credits:
            CreditsPanel(u, bx - 40.0f * s, headLine + 44.0f * s, bw + 50.0f * s);
            break;
        case MenuPage::Network:
            NetworkPanel(u, bx - 40.0f * s, std::max(std::min(headLine + 44.0f * s, height - 600.0f * s), 20.0f * s), bw + 50.0f * s);
            break;
        case MenuPage::Avatar:
            AvatarPanel(u, bx - 40.0f * s, std::max(std::min(headLine + 44.0f * s, height - 640.0f * s), 20.0f * s), std::min(880.0f * s, width - bx + 20.0f * s));
            break;
    }
    // El editor de aspecto no se tiñe: sus muestras tienen que verse con su color de verdad.
    if (u.in.page != MenuPage::Main && u.in.page != MenuPage::NewGame && u.in.page != MenuPage::Avatar) TintHologram(u, pageFirst);

    // Barra de abajo: una linea fina con la descripcion de lo que esta bajo el raton en el centro.
    const float footY = height - 52.0f * s;
    u.d->AddLine(ImVec2(width * 0.22f, footY), ImVec2(width * 0.78f, footY), kVisorDim);
    u.d->AddLine(ImVec2(width * 0.5f - 60.0f * s, footY), ImVec2(width * 0.5f + 60.0f * s, footY), kVisor, 2.0f * s);
    if (!hint.empty()) u.Center(width * 0.5f, footY - 22.0f * s, 12.0f, Rgba(236, 222, 210, 0.8f), hint);
    u.Label(left, height - 40.0f * s, 9.5f, kVisor, "CONSTRUCCIÓN 0.Z  //  ENLACE ESTABLE");
    u.Right(width - 110.0f * s, height - 40.0f * s, 9.5f, kVisor, "ENTER continuar  ·  ESC atrás");
    CurveHologram(u, hologramFirst);
}

void Paused(const Ui& u, float width, float height) {
    const float s = u.s, cx = width * 0.5f, cy = height * 0.5f;
    u.d->AddRectFilled(ImVec2(0, 0), ImVec2(width, height), Rgba(8, 4, 2, 0.6f));
    if (u.in.page == MenuPage::Graphics) {
        const float w = 560.0f * s;
        GraphicsPanel(u, cx - w * 0.5f, cy - 273.0f * s, w);
        return;
    }
    if (u.in.page == MenuPage::Settings) {
        const float w = 560.0f * s;
        SettingsPanel(u, cx - w * 0.5f, std::max(cy - SettingsHeight() * 0.5f * s, 10.0f * s), w, true);
        return;
    }
    if (u.in.page == MenuPage::Network) {
        const float w = 560.0f * s;
        NetworkPanel(u, cx - w * 0.5f, std::max(cy - 270.0f * s, 10.0f * s), w);
        return;
    }
    if (u.in.page == MenuPage::Avatar) {
        const float w = std::min(880.0f * s, width - 20.0f * s);
        AvatarPanel(u, cx - w * 0.5f, std::max(cy - 300.0f * s, 10.0f * s), w);
        return;
    }
    u.Title(cx - u.TitleWidth(44.0f, "PAUSA") * 0.5f, cy - 130.0f * s, 44.0f, kAmber, "PAUSA");
    u.Button(cx - 130.0f * s, cy - 44.0f * s, 260.0f * s, 38.0f * s, "CONTINUAR", nullptr, {HudActionType::Resume});
    u.Button(cx - 130.0f * s, cy + 4.0f * s, 260.0f * s, 38.0f * s, "GUARDAR", nullptr, {HudActionType::SaveGame});
    u.Button(cx - 130.0f * s, cy + 52.0f * s, 260.0f * s, 38.0f * s, "CONFIGURACIÓN", nullptr, {HudActionType::MenuPage, static_cast<int>(MenuPage::Settings)});
    u.Button(cx - 130.0f * s, cy + 100.0f * s, 260.0f * s, 38.0f * s, "PARTIDA EN RED", nullptr, {HudActionType::MenuPage, static_cast<int>(MenuPage::Network)});
    u.Button(cx - 130.0f * s, cy + 148.0f * s, 260.0f * s, 38.0f * s, "TRIPULANTE", nullptr, {HudActionType::MenuPage, static_cast<int>(MenuPage::Avatar)});
    u.Button(cx - 130.0f * s, cy + 196.0f * s, 260.0f * s, 38.0f * s, "GUARDAR Y SALIR", nullptr, {HudActionType::Quit});
}

// --- Taller: modulos y motor, atracada en una estacion propia ---------------------------------

std::string CostText(double metal, double silicate) {
    if (metal <= 0.0 && silicate <= 0.0) return "gratis";
    std::string text = Format("%.0f metal", std::max(metal, 0.0));
    if (silicate > 0.0) text += Format(" + %.0f silicato", silicate);
    return text;
}

void Workshop(const Ui& u, const GameSession& g, float width, float height) {
    const float s = u.s, w = 1100.0f * s, h = 640.0f * s;
    const float x = (width - w) * 0.5f, y = (height - h) * 0.5f;
    const ShipState& ship = g.Ship();
    const ShipDesign& design = DesignOf(g.Ship());
    u.d->AddRectFilled(ImVec2(0, 0), ImVec2(width, height), Rgba(0, 0, 0, 0.45f));
    u.Panel(x, y, w, h, "TALLER", "MÓDULOS Y MOTOR");
    u.Label(x + 16.0f * s, y + 32.0f * s, 12.0f, kMuted, Format("Bodega: %.0f kt de metal, %.0f kt de silicato. Quitar un módulo devuelve la mitad de lo que costó.", ship.cargo.Get(Resource::Metal), ship.cargo.Get(Resource::Silicate)));

    // Motores de impulso: una tarjeta por modelo.
    u.Spaced(x + 16.0f * s, y + 56.0f * s, 12.0f, kYellow, "MOTOR DE IMPULSO");
    const float cardW = (w - 32.0f * s - 3.0f * 10.0f * s) / static_cast<float>(kImpulseEngineCount), cardH = 64.0f * s;
    const ImpulseEngineSpec& fitted = ImpulseEngine(ship.loadout.engine);
    for (int t = 1; t <= kImpulseEngineCount; ++t) {
        const ImpulseEngineSpec& e = ImpulseEngine(t);
        const float cx = x + 16.0f * s + static_cast<float>(t - 1) * (cardW + 10.0f * s), cy = y + 76.0f * s;
        const bool active = t == ship.loadout.engine;
        u.Button(cx, cy, cardW, cardH, "", nullptr, {HudActionType::ImpulseEngine, t}, !active, active);
        u.Label(cx + 10.0f * s, cy + 6.0f * s, 13.0f, active ? kYellow : kText, e.name);
        u.Label(cx + 10.0f * s, cy + 25.0f * s, 11.0f, kMuted, Format("x%.1f velocidad, x%.1f aceleración, x%.1f gasto", e.speed, e.accel, e.burn));
        u.Label(cx + 10.0f * s, cy + 42.0f * s, 11.0f, active ? kNeutral : kMuted, active ? std::string("Montado") : CostText(e.metal - fitted.metal * 0.5, e.silicate - fitted.silicate * 0.5));
    }

    // Ranuras: exteriores a la izquierda, interiores a la derecha de la lista.
    const float listY = y + 160.0f * s, rowH = 15.5f * s, colW = 330.0f * s;
    u.Spaced(x + 16.0f * s, listY - 18.0f * s, 12.0f, kYellow, "EXTERIORES");
    u.Spaced(x + 16.0f * s + colW + 12.0f * s, listY - 18.0f * s, 12.0f, kYellow, "INTERIORES");
    int rowExt = 0, rowInt = 0;
    for (std::size_t i = 0; i < design.slots.size(); ++i) {
        const ModuleSlot& slot = design.slots[i];
        const bool external = slot.kind == SlotKind::External;
        const float rx = x + 16.0f * s + (external ? 0.0f : colW + 12.0f * s);
        const float ry = listY + static_cast<float>(external ? rowExt++ : rowInt++) * rowH;
        const ShipModuleKind kind = i < ship.loadout.modules.size() ? ship.loadout.modules[i] : ShipModuleKind::None;
        const bool selected = static_cast<int>(i) == u.in.workshopSlot;
        const bool broken = !SlotWorking(ship, static_cast<int>(i));
        if (selected) u.d->AddRectFilled(ImVec2(rx - 4.0f * s, ry - 1.0f * s), ImVec2(rx + colW, ry + rowH - 1.0f * s), kAmberFaint);
        if (u.Hover(rx - 4.0f * s, ry - 1.0f * s, colW + 4.0f * s, rowH) && u.in.clicked) u.actions.push_back({HudActionType::WorkshopSlot, static_cast<int>(i)});
        u.Label(rx, ry, 11.0f, broken ? kHostile : selected ? kYellow : kText, PrettyName(slot.name));
        u.Right(rx + colW - 6.0f * s, ry, 11.0f, kind == ShipModuleKind::None ? kMuted : kNeutral, broken ? std::string("dañada") : ModuleSpec(kind).name);
    }

    // La ranura elegida: lo que se puede montar en ella.
    const int chosen = std::clamp(u.in.workshopSlot, 0, std::max(static_cast<int>(design.slots.size()) - 1, 0));
    if (design.slots.empty()) return;
    const ModuleSlot& slot = design.slots[static_cast<std::size_t>(chosen)];
    const float px = x + 16.0f * s + 2.0f * (colW + 12.0f * s), pw = x + w - 16.0f * s - px;
    float py = listY - 18.0f * s;
    u.Spaced(px, py, 12.0f, kYellow, "RANURA");
    py += 20.0f * s;
    u.Label(px, py, 14.0f, kText, PrettyName(slot.name));
    py += 20.0f * s;
    u.Label(px, py, 11.5f, kMuted, std::string(slot.kind == SlotKind::External ? "Exterior, " : "Interior, ") + "en " + (ZoneInfo(slot.zone).masculine ? "el " : "la ") + ZoneInfo(slot.zone).name + Format(" (%.0f %%)", Zone(ship.zones, static_cast<HullZone>(slot.zone)) * 100.0));
    py += 26.0f * s;
    const ShipModuleKind current = static_cast<std::size_t>(chosen) < ship.loadout.modules.size() ? ship.loadout.modules[static_cast<std::size_t>(chosen)] : ShipModuleKind::None;
    for (int k = 1; k < static_cast<int>(ShipModuleKind::Count); ++k) {
        const ShipModuleKind kind = static_cast<ShipModuleKind>(k);
        const ShipModuleSpec& spec = ModuleSpec(kind);
        if (spec.slot != slot.kind) continue;
        if (IsHumanWeapon(kind)) continue;  // las armas humanas se montan por consola («modulo»); su panel llega con la fase E
        const bool active = kind == current;
        u.Button(px, py, pw, 52.0f * s, "", nullptr, {HudActionType::InstallModule, k, 0, chosen}, !active, active);
        u.Label(px + 10.0f * s, py + 5.0f * s, 13.0f, active ? kYellow : kText, spec.name);
        u.Right(px + pw - 10.0f * s, py + 6.0f * s, 11.0f, active ? kNeutral : kMuted, active ? std::string("Montado") : CostText(spec.metal, spec.silicate));
        u.Label(px + 10.0f * s, py + 26.0f * s, 11.0f, kMuted, spec.description);
        py += 58.0f * s;
    }
    if (current != ShipModuleKind::None) u.Button(px, py, pw, 30.0f * s, "QUITAR", nullptr, {HudActionType::InstallModule, 0, 0, chosen});

    // Lo que dice la nave al montar, y lo que cambia.
    const std::string last = g.Log().empty() ? std::string() : g.Log().back();
    u.Label(x + 16.0f * s, y + h - 46.0f * s, 12.0f, kText, last);
    u.Label(x + 16.0f * s, y + h - 26.0f * s, 11.0f, kMuted, Format("Bodega %.2f Mt   Antimateria %.0f kt   Impulso %.0f km/s   Torretas %d   Escáner x%.1f", CargoCapacity(ship, g.ShipSpec()) / 1000.0, AntimatterCapacity(ship, g.ShipSpec()), g.Rules().drive.impulseSpeed * fitted.speed, WorkingModules(ship, ShipModuleKind::Turret), 1.0 + kSensorBoost * WorkingModules(ship, ShipModuleKind::SensorArray)));
    u.Right(x + w - 16.0f * s, y + h - 26.0f * s, 11.0f, kMuted, "Rueda > Taller para cerrar");
}

// --- Estructura: el casco por zonas, visto desde arriba --------------------------------------

constexpr float kStructureWidth = 250.0f, kStructureHeight = 214.0f;

ImU32 IntegrityColor(double integrity, float alpha = 1.0f) {
    if (integrity <= 0.0) return Rgba(90, 70, 60, alpha * 0.6f);
    if (integrity > 0.66) return Rgba(120, 230, 110, alpha);
    if (integrity > 0.33) return Rgba(255, 210, 70, alpha);
    return Rgba(255, 70, 40, alpha);
}

// Silueta de la nave con cada zona de su color: verde entera, amarilla tocada, roja a punto de caer,
// gris perdida. Las zonas rojas (apagan o hacen estallar la nave) llevan borde rojo.
void StructurePanel(const Ui& u, const GameSession& g, float x, float y) {
    const float s = u.s, w = kStructureWidth * s, h = kStructureHeight * s;
    const HullZones& z = g.Ship().zones;
    if (u.Folded(HudPanel::Structure)) {
        double worst = 1.0;
        for (int i = 0; i < kHullZoneCount; ++i) worst = std::min(worst, z[static_cast<std::size_t>(i)]);
        u.Panel(x, y + h - kFoldedHeight * s, w, kFoldedHeight * s, "ESTRUCTURA", Format("PEOR %.0f %%", std::max(worst, 0.0) * 100.0).c_str(), static_cast<int>(HudPanel::Structure));
        return;
    }
    u.Panel(x, y, w, h, "ESTRUCTURA", "ZONAS", static_cast<int>(HudPanel::Structure));
    const HullZones& heat = g.ZoneHeat();
    const float cx = x + w * 0.36f, cy = y + 30.0f * s + 76.0f * s;
    // px por metro: la maqueta cabe con 0,128; una nave cargada se ajusta al mismo alto.
    const ZoneLayout* layout = CustomZoneLayout();
    const float k = layout ? 70.0f * s / static_cast<float>(std::max({layout->extent.z, layout->extent.x * 2.2, 1.0})) : 0.128f * s;
    const auto at = [&](double mx, double mz) { return ImVec2(cx + static_cast<float>(mx) * k, cy - static_cast<float>(mz) * k); };
    const auto shape = [&](HullZone zone, double x0, double z0, double x1, double z1, bool round) {
        const int i = static_cast<int>(zone);
        const double integrity = z[static_cast<std::size_t>(i)];
        const bool lost = ZoneLost(z, i);
        const float flash = static_cast<float>(heat[static_cast<std::size_t>(i)]) * (0.5f + 0.5f * static_cast<float>(std::sin(u.t * 18.0)));
        const ImVec2 a = at(x0, z1), b = at(x1, z0);
        const float r = round ? std::min(b.x - a.x, b.y - a.y) * 0.5f : 1.5f * s;
        if (!lost) u.d->AddRectFilled(a, b, IntegrityColor(integrity, 0.55f + 0.45f * flash), r);
        const bool red = ZoneInfo(i).red != RedZone::None;
        u.d->AddRect(a, b, red ? Rgba(255, 40, 30, 0.95f) : lost ? Rgba(150, 120, 100, 0.5f) : Rgba(255, 220, 160, 0.35f), r, 0, (red ? 2.0f : 1.0f) * s);
    };
    if (layout) {
        // La planta de cada pieza, con el color de su zona; las grandes primero y el puente encima.
        for (const HullZone zone : {HullZone::WarpRing, HullZone::PortNacelle, HullZone::StarboardNacelle, HullZone::PortRadiator, HullZone::StarboardRadiator,
                                    HullZone::Hold1, HullZone::Hold2, HullZone::Hold3, HullZone::Hold4, HullZone::Hold5, HullZone::Hold6,
                                    HullZone::Spine, HullZone::Core, HullZone::Bridge, HullZone::Bow})
            for (const ZoneRect& r : layout->plan[static_cast<std::size_t>(zone)]) shape(zone, r.x0, r.z0, r.x1, r.z1, false);
    } else {
    shape(HullZone::WarpRing, -248, -140, 248, -100, true);
    shape(HullZone::PortNacelle, -205, -545, -95, -230, false);
    shape(HullZone::StarboardNacelle, 95, -545, 205, -230, false);
    shape(HullZone::PortRadiator, -84, -400, -56, -160, false);
    shape(HullZone::StarboardRadiator, 56, -400, 84, -160, false);
    for (int i = 0; i < 6; ++i) {
        const double side = i < 3 ? 1.0 : -1.0, row = static_cast<double>(i % 3);
        shape(static_cast<HullZone>(static_cast<int>(HullZone::Hold1) + i), side * 22.0, 175.0 - row * 70.0 - 60.0, side * 92.0, 175.0 - row * 70.0, false);
    }
    shape(HullZone::Spine, -14, -450, 14, 450, false);
    shape(HullZone::Core, -40, -340, 40, -260, true);
    shape(HullZone::Bridge, -45, 260, 45, 420, false);
    shape(HullZone::Bow, -60, 420, 60, 540, true);
    }

    // A la derecha, lo que queda de cada sistema.
    const float tx = x + w * 0.66f;
    float ty = y + 36.0f * s;
    const auto line = [&](const char* name, double value) {
        u.Label(tx, ty, 10.5f, kMuted, name);
        u.Label(tx, ty + 12.0f * s, 12.5f, IntegrityColor(value), Format("%.0f %%", std::clamp(value, 0.0, 1.0) * 100.0));
        ty += 30.0f * s;
    };
    line("EMPUJE", EngineOutput(z));
    line("CURVATURA", WarpIntegrity(z) < kWarpRingMinimum ? 0.0 : WarpIntegrity(z));
    line("RADIADORES", (RadiatorOutput(z) - 0.25) / 0.75);
    line("MANIOBRA", (SteeringOutput(z) - 0.4) / 0.6);
    line("PUNTERÍA", 1.0 / AimSpread(z));
    u.d->AddRect(ImVec2(x + 14.0f * s, y + h - 22.0f * s), ImVec2(x + 24.0f * s, y + h - 12.0f * s), Rgba(255, 40, 30), 0.0f, 0, 2.0f * s);
    u.Label(x + 30.0f * s, y + h - 25.0f * s, 10.5f, kMuted, "Zona roja: apaga o hace estallar");
}

// Cinematica de la nave apagada: franjas negras, la alarma, el parte de lo que se va apagando y
// la baliza que nadie contesta. Acaba en negro, justo antes de la pantalla final.
void ShutdownScene(const Ui& u, const GameSession& g, float width, float height) {
    const float s = u.s, age = static_cast<float>(g.WreckAge());
    const float bar = std::min(age / 1.6f, 1.0f) * height * 0.12f;
    u.d->AddRectFilled(ImVec2(0, 0), ImVec2(width, bar), Rgba(0, 0, 0));
    u.d->AddRectFilled(ImVec2(0, height - bar), ImVec2(width, height), Rgba(0, 0, 0));

    // Los primeros segundos la imagen tiembla: lineas de interferencia.
    if (age < 3.0f) {
        for (int i = 0; i < 9; ++i) {
            const float r = std::fmod(std::sin(static_cast<float>(i) * 12.9898f + std::floor(age * 20.0f) * 78.233f) * 43758.5453f, 1.0f);
            const float yy = std::fabs(r) * height;
            u.d->AddRectFilled(ImVec2(0, yy), ImVec2(width, yy + (1.0f + 3.0f * std::fabs(r)) * s), Rgba(255, 120, 60, 0.10f * (1.0f - age / 3.0f)));
        }
    }

    const bool bridge = g.FailedZone() == static_cast<int>(HullZone::Bridge);
    const std::string title = bridge ? "PUENTE DESTRUIDO" : "ESPINA PARTIDA";
    const float blink = age < 3.0f ? (std::fmod(age * 4.0f, 1.0f) < 0.6f ? 1.0f : 0.25f) : 1.0f;
    if (age > 0.3f) u.Title((width - u.TitleWidth(40.0f, title)) * 0.5f, bar + 30.0f * s, 40.0f, Rgba(255, 58, 40, blink), title);

    // El parte, letra a letra.
    struct Line {
        float start;
        const char* text;
        ImU32 color;
    };
    const Line lines[] = {
        {2.0f, bridge ? "Sin mando: el puente no responde." : "Los conductos de energía están cortados.", kOrange},
        {3.8f, "Pérdida de potencia principal. Motores sin respuesta.", kText},
        {5.6f, "Escudos caídos. Luces de emergencia.", kText},
        {7.4f, "Soporte vital: reserva para seis horas.", kText},
        {9.4f, "Baliza de socorro activada. Nadie responde.", Rgba(255, 90, 70)},
    };
    float ly = height - bar - 150.0f * s;
    for (const Line& l : lines) {
        if (age < l.start) break;
        const std::string full = l.text;
        std::size_t letters = static_cast<std::size_t>((age - l.start) * 38.0f), bytes = 0;
        while (bytes < full.size() && letters > 0) {
            ++bytes;
            while (bytes < full.size() && (static_cast<unsigned char>(full[bytes]) & 0xC0) == 0x80) ++bytes;
            --letters;
        }
        const std::string shown = full.substr(0, bytes) + (bytes < full.size() && std::fmod(age * 3.0f, 1.0f) < 0.5f ? "_" : "");
        u.Label(width * 0.5f - u.Width(15.0f, full) * 0.5f, ly, 15.0f, l.color, shown);
        ly += 24.0f * s;
    }
    // A negro.
    const float fade = std::clamp((age - 11.5f) / 2.5f, 0.0f, 1.0f);
    if (fade > 0.0f) u.d->AddRectFilled(ImVec2(0, 0), ImVec2(width, height), Rgba(0, 0, 0, fade));
}

void GameOver(const Ui& u, const GameSession& g, float width, float height) {
    const float s = u.s, cx = width * 0.5f, cy = height * 0.5f;
    const GameMode& mode = ModeInfo(g.Mode());
    u.d->AddRectFilled(ImVec2(0, 0), ImVec2(width, height), Rgba(8, 2, 1, g.ShutDown() ? 0.88f : 0.72f));
    const std::string title = g.ShutDown() ? "NAVE APAGADA" : "NAVE PERDIDA";
    u.Title(cx - u.TitleWidth(52.0f, title) * 0.5f, cy - 130.0f * s, 52.0f, kHostile, title);
    if (!g.LossReason().empty()) u.Center(cx, cy - 80.0f * s, 15.0f, kOrange, g.LossReason());
    u.Center(cx, cy - 56.0f * s, 16.0f, kText, mode.permadeath ? "No queda nada. Una nueva tripulación empezará de cero." : mode.cargoLoss > 0.0 ? Format("Reapareces en tu última estación y pierdes el %.0f %% de la bodega.", mode.cargoLoss * 100.0) : std::string("Reapareces en tu última estación sin perder la carga."));
    u.Button(cx - 150.0f * s, cy, 300.0f * s, 42.0f * s, mode.permadeath ? "EMPEZAR DE NUEVO" : "CONTINUAR", nullptr, {HudActionType::Continue});
    u.Center(cx, cy + 52.0f * s, 12.5f, kMuted, "Pulsa ENTER");
}

// Avisos en el centro de la pantalla: calor, ariete, atraque y fuego entrante. Los dos modos.
void Alerts(const Ui& u, const GameSession& g, float w) {
    const float s = u.s;
    if (g.InHeatZone()) u.Center(w * 0.5f, 190.0f * s, 15.0f, kHostile, "CALOR: EL BLINDAJE NO AGUANTA ESTA ÓRBITA");
    if (g.Overheated()) {
        const float blink = 0.55f + 0.45f * static_cast<float>(std::sin(u.t * 6.0));
        u.Center(w * 0.5f, 284.0f * s, 15.0f, Rgba(255, 90, 40, blink), "SOBRECALENTAMIENTO: ESCUDOS Y ARMAS FUERA DE SERVICIO");
    } else if (g.Ramming() && g.Ship().defense.charge[static_cast<std::size_t>(ShieldKind::Ablative)] <= 0.0) {
        u.Center(w * 0.5f, 284.0f * s, 14.0f, kOrange, "PRESIÓN DE ARIETE: SIN CONOS, EL CASCO SUFRE");
    }
    // Los del cuerpo, encima de la nave; si ahi van los del atraque, debajo.
    const bool docking = g.Docking() == DockPhase::Approaching || g.Docked() || g.Approach().has_value();
    NeedAlerts(u, g, w, (docking ? 312.0f : 236.0f) * s);
    if (g.Docking() == DockPhase::Approaching) u.Center(w * 0.5f, 236.0f * s, 14.0f, kNeutral, "HAZ DE ATRAQUE");
    else if (g.Docked()) {
        const Station* station = g.DockedStation();
        u.Center(w * 0.5f, 236.0f * s, 14.0f, kNeutral, "ATRACADA EN " + (station ? station->name : std::string()));
        u.Center(w * 0.5f, 258.0f * s, 13.5f, kText, "R o F sueltan las amarras.  En la rueda: A pie");
    } else if (const auto& near = g.Approach()) {
        // Cerca de una estacion la velocidad esta limitada: se dice cuanto, y como atracar.
        const std::string limit = near->top < 1.0 ? Format("%.0f m/s", near->top * 1000.0) : Format("%.1f km/s", near->top);
        if (near->zone) {
            u.Center(w * 0.5f, 236.0f * s, 14.0f, kNeutral, "ZONA DE ATRAQUE   máx " + limit);
            u.Center(w * 0.5f, 258.0f * s, 13.5f, kText, "Atracar, en la rueda (T).  Sin mando, la nave se queda a su lado");
        } else {
            u.Center(w * 0.5f, 236.0f * s, 12.5f, kMuted, Format("Aproximación a %s   %s   máx %s", near->station.c_str(), Distance(near->distance).c_str(), limit.c_str()));
        }
    }
    int incoming = 0;
    double nearest = 1.0e300;
    for (const Projectile& p : g.Projectiles()) {
        const double away = Length(p.position - g.Ship().position);
        if (p.team == 0 || away >= 1.0e6) continue;
        ++incoming;
        nearest = std::min(nearest, away);
    }
    if (incoming > 0) {
        const std::string fire = Format("FUEGO ENTRANTE: %d  A %s", incoming, Distance(nearest).c_str());
        u.LabelIn(u.alien, w * 0.5f - u.WidthIn(u.alien, 16.0f, fire) * 0.5f, 212.0f * s, 16.0f, kHostile, fire);
    }
}

// --- Modo minimalista ------------------------------------------------------------------------
// Pocas ventanas, redondas y quietas, con letra grande. Todo se mide en porcentajes y en unidades
// de andar por casa (km, km/s, veces la luz); las cifras reales estan en DETALLES.

constexpr float kMiniWidth = 380.0f;
constexpr float kMiniHeader = 40.0f;

std::string SimpleSpeed(double v) {
    if (v >= kLightSpeed * 1.0001) return Format("%.0f x luz", v / kLightSpeed);
    if (v >= kLightSpeed * 0.01) return Format("%.0f %% luz", v / kLightSpeed * 100.0);
    if (v >= 1.0) return Format("%.0f km/s", v);
    return Format("%.0f m/s", v * 1000.0);
}

const char* FieldName(const DefenseState& d) {
    return d.field == ShieldKind::Dust ? "Escudo de arena" : d.field == ShieldKind::Plasma ? "Escudo de plasma" : d.field == ShieldKind::EM ? "Escudo EM" : "Escudo de amor";
}

float MiniShip(const Ui& u, const GameSession& g, float x, float y) {
    const ShipState& ship = g.Ship();
    const Balance& rules = g.Rules();
    const float s = u.s, w = kMiniWidth * s;
    if (u.Folded(HudPanel::MiniShip)) {
        u.Soft(x, y, w, kMiniHeader * s, "NAVE", SimpleSpeed(ship.speed), HudPanel::MiniShip);
        for (const Highlight inside : {Highlight::ShipPanel, Highlight::ScanButton, Highlight::HybridButton}) u.Mark(inside, x, y, w, kMiniHeader * s, true);
        return kMiniHeader * s;
    }
    const float h = 446.0f * s;
    u.Soft(x, y, w, h, "NAVE", Name(ship.mode), HudPanel::MiniShip);
    u.Mark(Highlight::ShipPanel, x, y, w, h);
    const float ix = x + 20.0f * s, iw = w - 40.0f * s;
    float line = y + (kMiniHeader + 12.0f) * s;

    // La velocidad, en grande; el mando, al lado.
    u.Label(ix, line, 30.0f, ship.speed >= kLightSpeed ? kVoid : kYellow, SimpleSpeed(ship.speed));
    u.Right(ix + iw, line + 2.0f * s, 14.0f, kMuted, "MANDO");
    u.Right(ix + iw, line + 20.0f * s, 18.0f, kText, Format("%.0f %%", ship.throttle * 100.0));
    line += 50.0f * s;

    const DefenseState& d = ship.defense;
    const std::size_t f = static_cast<std::size_t>(d.field);
    const double fieldCap = ShieldCapacity(rules.defense, d.field, d.shieldTier[f]);
    const double heat = d.heat / rules.thermal.limit;
    const double cargo = ship.cargo.Total() / std::max(CargoCapacity(ship, g.ShipSpec()), 1e-9);
    u.Bar(ix, line, iw, "Energía", ship.energy / g.ShipSpec().energy, ship.energy < g.ShipSpec().energy * 0.2 ? kHostile : kYellow);
    line += 42.0f * s;
    u.Bar(ix, line, iw, "Antimateria", ship.antimatter / g.ShipSpec().antimatterTank, kVoid);
    line += 42.0f * s;
    u.Bar(ix, line, iw, "Casco", ship.hull / g.ShipSpec().hull, ship.hull < g.ShipSpec().hull * 0.3 ? kHostile : kNeutral);
    line += 42.0f * s;
    const bool active = g.FieldActive();
    u.Bar(ix, line, iw, d.fieldOn ? FieldName(d) : "Escudo", d.fieldOn && fieldCap > 0.0 ? d.charge[f] / fieldCap : 0.0, active ? kSignal : kHostile,
          !d.fieldOn ? std::string("Apagado") : !active ? std::string("Sin carga") : d.field == ShieldKind::Love ? std::string("Total") : std::string());
    line += 42.0f * s;
    u.Bar(ix, line, iw, "Calor", heat, heat > 1.0 ? kHostile : heat > rules.thermal.coolStart ? kOrange : kNeutral);
    line += 42.0f * s;
    u.Bar(ix, line, iw, "Bodega", cargo, cargo > 0.95 ? kOrange : kAmber);
    line += 48.0f * s;

    // Motores: solo los que ya se tienen.
    const bool curves = HybridUnlocked(ship), hyper = HyperUnlocked(ship, rules.drive);
    const int count = hyper ? 4 : curves ? 3 : 2;
    static const char* const kDrives[] = {"IMPULSO", "CRUCERO", "HÍBRIDA", "HIPER"};
    static const DriveMode kModes[] = {DriveMode::Impulse, DriveMode::Cruise, DriveMode::Warp, DriveMode::Hyper};
    const float gap = 6.0f * s, bw = (iw - gap * static_cast<float>(count - 1)) / static_cast<float>(count), bh = 36.0f * s;
    for (int i = 0; i < count; ++i) {
        const bool enabled = i < 2 || CanCurve(ship, kModes[i], rules.drive) || i == 3;
        if (i == 2) u.Mark(Highlight::HybridButton, ix + (bw + gap) * static_cast<float>(i), line, bw, bh);
        u.Pill(ix + (bw + gap) * static_cast<float>(i), line, bw, bh, count == 4 && i >= 2 ? (i == 2 ? "HÍBR." : "HIPER") : kDrives[i], {HudActionType::Drive, i}, enabled, ship.mode == kModes[i]);
    }
    line += bh + 10.0f * s;
    const std::string scan = g.Scanning() ? Format("ESCANEANDO  %.0f %%", g.ScanProgress() * 100.0) : std::string("ESCANEAR");
    u.Mark(Highlight::ScanButton, ix, line, iw, bh);
    u.Pill(ix, line, iw, bh, scan, {HudActionType::Scan}, g.CanScan() && !g.Scanning(), g.Scanning());
    return h;
}

float MiniSignals(const Ui& u, const GameSession& g, const TargetRef* target, float x, float y) {
    const float s = u.s, w = kMiniWidth * s;
    const std::size_t total = g.Contacts().size();
    const std::string note = total == 1 ? "1" : Format("%zu", total);
    if (u.Folded(HudPanel::MiniSignals)) {
        u.Soft(x, y, w, kMiniHeader * s, "SEÑALES", note, HudPanel::MiniSignals);
        u.Mark(Highlight::SensorsPanel, x, y, w, kMiniHeader * s, true);
        if (target) u.Mark(Highlight::PinnedContact, x, y, w, kMiniHeader * s, true);
        return kMiniHeader * s;
    }
    const std::size_t rows = std::min<std::size_t>(total, 6);
    const float rowH = 30.0f * s;
    const float h = (kMiniHeader + 12.0f) * s + rowH * static_cast<float>(std::max<std::size_t>(rows, 1)) + 8.0f * s;
    u.Soft(x, y, w, h, "SEÑALES", note, HudPanel::MiniSignals);
    u.Mark(Highlight::SensorsPanel, x, y, w, h);
    const float ix = x + 18.0f * s, iw = w - 36.0f * s;
    float line = y + (kMiniHeader + 10.0f) * s;
    if (rows == 0) u.Label(ix, line + 4.0f * s, 15.0f, kMuted, "Nada al alcance");
    for (std::size_t i = 0; i < rows; ++i) {
        const Contact& k = g.Contacts()[i];
        const bool selected = target && k.target == *target;
        const bool hover = u.Hover(x + 6.0f * s, line, w - 12.0f * s, rowH);
        if (selected || hover) u.d->AddRectFilled(ImVec2(x + 6.0f * s, line), ImVec2(x + w - 6.0f * s, line + rowH - 2.0f * s), Rgba(255, 170, 40, selected ? 0.22f : 0.12f), 6.0f * s);
        if (selected) u.Mark(Highlight::PinnedContact, x + 6.0f * s, line, w - 12.0f * s, rowH - 2.0f * s);
        if (hover && u.in.clicked) u.actions.push_back({HudActionType::SelectContact, static_cast<int>(i)});
        u.d->AddCircleFilled(ImVec2(ix + 5.0f * s, line + rowH * 0.5f - 1.0f * s), 5.0f * s, ContactColor(k), 16);
        const std::string name = k.name.size() > 22 ? FirstLetters(k.name, 20) + "..." : k.name;
        u.LabelIn(NameFont(u, k), ix + 18.0f * s, line + 5.0f * s, 16.0f, selected ? kYellow : kText, name);
        u.Right(ix + iw, line + 6.0f * s, 15.0f, kMuted, Distance(k.distance));
        line += rowH;
    }
    return h;
}

float MiniTarget(const Ui& u, const GameSession& g, const TargetRef& target, float x, float y) {
    const std::optional<TargetInfo> info = g.Resolve(target);
    if (!info) return 0.0f;
    const float s = u.s, w = kMiniWidth * s;
    const double distance = Length(info->position - g.Ship().position);
    if (u.Folded(HudPanel::MiniTarget)) {
        u.Soft(x, y, w, kMiniHeader * s, "OBJETIVO", Distance(distance), HudPanel::MiniTarget);
        u.Mark(Highlight::TargetPanel, x, y, w, kMiniHeader * s, true);
        return kMiniHeader * s;
    }
    const Anomaly* enemy = Attackable(g, &target);
    const Station* station = target.kind == Kind::Station ? g.Stations().Find(target.index) : nullptr;
    const bool astro = target.kind == Kind::Star || target.kind == Kind::Planet || target.kind == Kind::Belt;
    const bool known = g.Scanned(target) || target.kind == Kind::Star;
    const float bh = 38.0f * s;
    float h = (kMiniHeader + 100.0f) * s + bh + 16.0f * s;
    if (station) h += 42.0f * s;
    if (enemy) h += (enemy->shieldMax > 0.0 ? 84.0f : 42.0f) * s + bh + 8.0f * s;
    if (astro) h += bh + 8.0f * s;
    u.Soft(x, y, w, h, "OBJETIVO", "", HudPanel::MiniTarget);
    u.Mark(Highlight::TargetPanel, x, y, w, h);
    const float ix = x + 20.0f * s, iw = w - 40.0f * s;
    float line = y + (kMiniHeader + 10.0f) * s;
    const std::string name = known ? info->name : std::string("Señal desconocida");
    u.LabelIn(target.kind == Kind::Anomaly ? u.alien : u.text, ix, line, 21.0f, kYellow, name.size() > 26 ? FirstLetters(name, 24) + "..." : name);
    line += 30.0f * s;
    u.Label(ix, line, 14.0f, known ? kMuted : kOrange, known ? (info->detail.size() > 40 ? FirstLetters(info->detail, 38) + "..." : info->detail) : std::string("Sin datos: pulsa ESCANEAR"));
    line += 24.0f * s;
    u.Label(ix, line, 14.0f, kMuted, "A");
    u.Label(ix + 20.0f * s, line - 6.0f * s, 24.0f, kText, Distance(distance));
    line += 36.0f * s;
    if (station) {
        if (station->kind == StationKind::Shipyard) {
            u.Bar(ix, line, iw, "Origami: " + MassText(station->stored.Total()) + " de material", std::min(station->stored.Total() / g.Rules().stations.shipyardGoal, 1.0), kAmber);
        } else {
            u.Bar(ix, line, iw, "Principal: almacén", station->storedAntimatter / g.Stations().AntimatterCapacity(*station), kYellow);
        }
        line += 42.0f * s;
    }
    if (enemy) {
        if (enemy->shieldMax > 0.0) {
            u.Bar(ix, line, iw, "Su escudo", enemy->shieldCharge / enemy->shieldMax, kSignal);
            line += 42.0f * s;
        }
        u.Bar(ix, line, iw, "Su casco", enemy->hull / enemy->maxHull, enemy->stance == Stance::Hostile ? kHostile : kNeutral);
        line += 42.0f * s;
        const bool tracking = g.Tracking() && *g.Tracking() == target;
        const float half = (iw - 8.0f * s) * 0.5f;
        u.Pill(ix, line, half, bh, "DISPARAR", {HudActionType::Fire, -1});
        u.Pill(ix + half + 8.0f * s, line, half, bh, tracking ? "SOLTAR" : "APUNTAR", {HudActionType::Track}, true, tracking);
        line += bh + 8.0f * s;
    }
    if (astro) {
        u.Pill(ix, line, iw, bh, "ANÁLISIS", {HudActionType::Analyze});
        line += bh + 8.0f * s;
    }
    const float half = (iw - 8.0f * s) * 0.5f;
    u.Pill(ix, line, half, bh, g.Autopilot() ? "PARAR" : "IR", {g.Autopilot() ? HudActionType::Stop : HudActionType::Go}, true, g.Autopilot().has_value());
    const float bx = ix + half + 8.0f * s;
    if (target.kind == Kind::Planet || target.kind == Kind::Belt) {
        const bool here = g.DroneSite() && *g.DroneSite() == target;
        u.Pill(bx, line, half, bh, here ? "RECOGER" : "DRONES", {HudActionType::Mine}, true, here);
    } else if (target.kind == Kind::Star) u.Pill(bx, line, half, bh, "CENTRAL", {HudActionType::Power});
    else if (station && station->kind == StationKind::Shipyard) u.Pill(bx, line, half, bh, "ENTREGAR", {HudActionType::Use});
    else if (station) {
        u.Pill(bx, line, half * 0.5f - 3.0f * s, bh, "COGER", {HudActionType::Use});
        u.Pill(bx + half * 0.5f + 3.0f * s, line, half * 0.5f - 3.0f * s, bh, "MEJORA", {HudActionType::Upgrade});
    } else if (target.kind == Kind::Anomaly && !enemy) u.Pill(bx, line, half, bh, "EXPLORAR", {HudActionType::Use});
    return h;
}

// Las cifras reales, plegada de serie: lo mismo que ve el modo experto, en tres columnas.
float MiniDetails(const Ui& u, const GameSession& g, float x, float bottom, float w) {
    const float s = u.s;
    if (u.Folded(HudPanel::MiniDetails)) {
        u.Soft(x, bottom - kMiniHeader * s, w, kMiniHeader * s, "DETALLES", "unidades reales", HudPanel::MiniDetails);
        return kMiniHeader * s;
    }
    const ShipState& ship = g.Ship();
    const Balance& rules = g.Rules();
    const DefenseState& d = ship.defense;
    const std::size_t f = static_cast<std::size_t>(d.field);
    std::vector<std::pair<std::string, std::string>> items = {
        {"Velocidad", Speed(ship.speed)},
        {"Energía", EnergyText(ship.energy) + " / " + EnergyText(g.ShipSpec().energy)},
        {"Antimateria", MassText(ship.antimatter)},
        {"Casco", Format("%.0f / %.0f", ship.hull, g.ShipSpec().hull)},
        {"Escudo", d.fieldOn ? Format("%.0f / %.0f", d.charge[f], ShieldCapacity(rules.defense, d.field, d.shieldTier[f])) : std::string("apagado")},
        {"Conos de proa", Format("%.0f", d.charge[static_cast<std::size_t>(ShieldKind::Ablative)])},
        {"Calor", Format("%.0f %%  agua %.0f  N2 %.0f", d.heat / rules.thermal.limit * 100.0, d.water, d.nitrogen)},
        {"Bodega", MassText(ship.cargo.Total()) + " / " + MassText(CargoCapacity(ship, g.ShipSpec()))},
    };
    for (int r = 0; r < static_cast<int>(Resource::Count); ++r) items.push_back({Name(static_cast<Resource>(r)), MassText(ship.cargo.Get(static_cast<Resource>(r)))});
    items.push_back({"Emisores E<0", Format("%d", ship.emitters)});
    items.push_back({"Estaciones", Format("%d", static_cast<int>(g.Stations().All().size()))});
    items.push_back({"Vista", Distance(g.Visibility())});
    items.push_back({"Día", Format("%.2f   nave %.2f", g.SimTime() / 86400.0, ship.shipHours / 24.0)});
    const HullZones& z = ship.zones;
    items.push_back({"Empuje / Maniobra", Format("%.0f %% / %.0f %%", EngineOutput(z) * 100.0, std::clamp((SteeringOutput(z) - 0.4) / 0.6, 0.0, 1.0) * 100.0)});
    items.push_back({"Niveles", Format("Blindaje %d  Escáner %d", ship.heatShieldTier, ship.scannerTier)});

    const int columns = 3;
    const int rows = (static_cast<int>(items.size()) + columns - 1) / columns;
    const float rowH = 40.0f * s;
    const float h = (kMiniHeader + 12.0f) * s + rowH * static_cast<float>(rows) + 8.0f * s;
    const float y = bottom - h;
    u.Soft(x, y, w, h, "DETALLES", "unidades reales", HudPanel::MiniDetails);
    const float ix = x + 20.0f * s, cw = (w - 40.0f * s) / static_cast<float>(columns);
    for (std::size_t i = 0; i < items.size(); ++i) {
        const int c = static_cast<int>(i) / rows, r = static_cast<int>(i) % rows;
        const float cx = ix + cw * static_cast<float>(c), cy = y + (kMiniHeader + 10.0f) * s + rowH * static_cast<float>(r);
        u.Label(cx, cy, 12.5f, kMuted, items[i].first);
        u.Label(cx, cy + 16.0f * s, 15.0f, kText, items[i].second);
    }
    return h;
}

// Quien manda la nave: tu ficha y la de su sub capitan, lo que el mando le suma ahora y, para el dueño,
// a quien cederselo (docs/diseno-mantenimiento-avatar.md, apartado 3). La misma en los dos modos.
float CaptainPanel(const Ui& u, const GameSession& g, float x, float y, bool minimal) {
    const float s = u.s, w = (minimal ? kMiniWidth : kLeftWidth) * s;
    const HudPanel panel = minimal ? HudPanel::MiniCaptain : HudPanel::Captain;
    const int vessel = g.Focus(), me = g.FocusPlayer();
    const Vessel& v = g.VesselAt(vessel);
    const int commander = g.CommanderOf(vessel);
    const auto shortName = [](const std::string& name) { return name.size() > 16 ? FirstLetters(name, 14) + "..." : name; };
    const std::string who = commander == me ? std::string("Mandas tú") : commander >= 0 ? "Manda " + shortName(g.PlayerAt(commander).name) : "Sub capitán " + shortName(v.subcaptain.name);
    const bool owner = g.OwnsVessel(me, vessel);
    const bool offered = !owner && v.commandOffer == g.PlayerAt(me).id;
    const std::vector<int> mates = owner ? g.CrewAboard(vessel) : std::vector<int>{};
    const int listed = std::min(static_cast<int>(mates.size()), 3);

    const float text = (minimal ? 14.0f : 12.5f), row = (minimal ? 22.0f : 17.0f) * s;
    const float header = (minimal ? kMiniHeader + 10.0f : 34.0f) * s, bh = (minimal ? 32.0f : 26.0f) * s;
    // Los compañeros a quienes ceder: en experto, de dos en dos, que la columna va justa.
    const int perRow = minimal ? 1 : 2;
    const int mateRows = (listed + perRow - 1) / perRow;
    const float actions = owner ? (bh + 4.0f * s) * static_cast<float>(1 + mateRows) : offered ? row + bh : row;
    const float h = u.Folded(panel) ? (minimal ? kMiniHeader : kFoldedHeight) * s : header + row * 6.0f + 12.0f * s + actions + 10.0f * s;
    if (minimal) u.Soft(x, y, w, h, "CAPITÁN", std::string(), panel);
    else u.Panel(x, y, w, h, "CAPITÁN", "", static_cast<int>(panel));
    // En la cabecera, plegada o no, tu nutricion y tu descanso.
    const float from = x + (minimal ? 20.0f * s + u.Width(18.0f, "CAPITÁN") : 16.0f * s + u.SpacedWidth(14.0f, "CAPITÁN")) + 14.0f * s;
    const float to = x + w - (minimal ? 40.0f : 30.0f) * s;
    NeedStrip(u, g.PlayerAt(me).needs, g.Rules().needs, from, y + (minimal ? 13.0f : 8.0f) * s, to - from, minimal ? 11.5f : 10.0f);
    if (u.Folded(panel)) return h;

    const float ix = x + (minimal ? 20.0f : 16.0f) * s, iw = w - (minimal ? 40.0f : 32.0f) * s;
    float line = y + header;
    // Quien manda y, a la derecha, tu estado; del sub capitan, su categoria si cabe.
    const std::string state = ConditionText(g, me);
    std::string heading = who;
    if (commander < 0) {
        const std::string ranked = who + ", " + Name(RankOf(v.subcaptain.sheet));
        if (u.Width(text + 1.5f, ranked) + u.Width(text, state) + 12.0f * s <= iw) heading = ranked;
    }
    u.Label(ix, line, text + 1.5f, kYellow, heading);
    u.Right(ix + iw, line + 1.0f * s, text, ConditionColor(g.ConditionOfPlayer(me)), state);
    line += row + 4.0f * s;
    const SupplyRules& stores = g.Rules().supplies;
    const double months = SupplyMonths(stores, stores.shipCrew, v.supplies);
    u.Label(ix, line, text - 1.5f, months <= 0.0 ? kHostile : months < stores.warnMonths[0] ? kOrange : kMuted, Format("VÍVERES %.1f MESES", months));
    // Una fila por estadistica: lo tuyo, lo del sub capitan y lo que recibe la nave.
    const float mine = ix + iw * 0.47f, sub = ix + iw * 0.64f;
    u.Right(mine, line, text - 1.5f, kMuted, "TÚ");
    u.Right(sub, line, text - 1.5f, kMuted, "SUB");
    u.Right(ix + iw, line, text - 1.5f, kMuted, "LA NAVE");
    line += row;
    const CrewBonus bonus = g.VesselBonus(vessel);
    for (int i = 0; i < kCrewStatCount; ++i) {
        const CrewStat stat = static_cast<CrewStat>(i);
        const double applied = bonus[static_cast<std::size_t>(i)] * 100.0;
        u.Label(ix, line, text, kMuted, Name(stat));
        u.Right(mine, line, text, commander == me ? kText : kMuted, Format("%.0f", g.PlayerAt(me).sheet.Get(stat)));
        u.Right(sub, line, text, commander < 0 ? kText : kMuted, Format("%.0f", v.subcaptain.sheet.Get(stat)));
        u.Right(ix + iw, line, text, applied > 0.0 ? kNeutral : applied < 0.0 ? kOrange : kMuted, Format("%s %+.1f %%", Effect(stat), applied));
        line += row;
    }
    line += 8.0f * s;

    const auto button = [&](float bx, float bw, const std::string& caption, HudAction action, bool active) {
        if (minimal) u.Pill(bx, line, bw, bh, caption, action, true, active);
        else u.Button(bx, line, bw, bh, caption, nullptr, action, true, active);
    };
    const float half = (iw - 8.0f * s) * 0.5f;
    if (owner) {
        button(ix, half, "MI MANDO", {HudActionType::GiveCommand, static_cast<int>(CommandHolder::Owner)}, v.commander == CommandHolder::Owner);
        button(ix + half + 8.0f * s, half, "SUB CAPITÁN", {HudActionType::GiveCommand, static_cast<int>(CommandHolder::Subcaptain)}, v.commander == CommandHolder::Subcaptain);
        for (int i = 0; i < listed; ++i) {
            if (i % perRow == 0) line += bh + 4.0f * s;
            const PlayerState& mate = g.PlayerAt(mates[static_cast<std::size_t>(i)]);
            const bool holds = v.commander == CommandHolder::Player && v.delegate == mate.id;
            const bool waiting = v.commandOffer == mate.id;
            const std::string name = minimal ? shortName(mate.name) : mate.name.size() > 8 ? FirstLetters(mate.name, 7) + "." : mate.name;
            const std::string caption = (holds ? "MANDA " : waiting ? "OFERTA A " : "CEDER A ") + name;
            const float bx = ix + static_cast<float>(i % perRow) * (half + 8.0f * s);
            button(bx, minimal ? iw : half, caption, {HudActionType::GiveCommand, static_cast<int>(CommandHolder::Player), 0, i}, holds || waiting);
        }
    } else if (offered) {
        u.Label(ix, line, text, kYellow, "Te ofrecen el mando de la nave");
        line += row;
        button(ix, half, "ACEPTAR", {HudActionType::AnswerCommand, 1}, false);
        button(ix + half + 8.0f * s, half, "RECHAZAR", {HudActionType::AnswerCommand, 0}, false);
    } else {
        u.Label(ix, line, text, kMuted, "Solo el dueño de la nave cede el mando");
    }
    return h;
}

// Arriba, solo el sistema en el que esta la nave.
void MiniHeader(const Ui& u, const GameSession& g, float width) {
    const float s = u.s;
    const astro::StarSystemData& system = *g.GetWorld().systems[static_cast<std::size_t>(g.NearestSystem())];
    const std::string title = Format("SYS-%d", g.NearestSystem());
    u.Title(width * 0.5f - u.TitleWidth(28.0f, title) * 0.5f, 18.0f * s, 28.0f, kAmber, title);
    u.Center(width * 0.5f, 56.0f * s, 15.0f, kMuted, astro::LayoutName(system));
}

}  // namespace

AtlasLayout ComputeAtlas(int width, int height, double zoom) {
    AtlasLayout l;
    l.scale = std::clamp(static_cast<float>(height) / 900.0f, 0.7f, 2.0f);
    const float s = l.scale;
    l.w = std::min(1560.0f * s, static_cast<float>(width) - 28.0f * s);
    l.h = std::min(840.0f * s, static_cast<float>(height) - 28.0f * s);
    l.x = (static_cast<float>(width) - l.w) * 0.5f;
    l.y = (static_cast<float>(height) - l.h) * 0.5f;
    l.listX = l.x + 16.0f * s;
    l.listW = 330.0f * s;
    l.listY = l.y + 36.0f * s;
    l.listH = l.h - 66.0f * s;
    l.infoW = 410.0f * s;
    l.infoX = l.x + l.w - l.infoW - 16.0f * s;
    l.viewX = l.listX + l.listW + 14.0f * s;
    l.viewW = l.infoX - 14.0f * s - l.viewX;
    l.viewY = l.listY + 34.0f * s;
    l.viewH = l.y + l.h - 16.0f * s - l.viewY;
    const float room = std::min(l.viewW, l.viewH);
    l.miniSize = static_cast<int>(std::clamp(room * 0.86f * static_cast<float>(zoom), 12.0f, room));
    l.miniX = static_cast<int>(l.viewX + (l.viewW - static_cast<float>(l.miniSize)) * 0.5f);
    l.miniY = static_cast<int>(l.viewY + (l.viewH - static_cast<float>(l.miniSize)) * 0.5f);
    return l;
}

AnalysisLayout ComputeAnalysis(int width, int height) {
    AnalysisLayout l;
    l.scale = std::clamp(static_cast<float>(height) / 900.0f, 0.7f, 2.0f);
    l.w = std::min(1120.0f * l.scale, static_cast<float>(width) - 40.0f * l.scale);
    l.h = std::min(760.0f * l.scale, static_cast<float>(height) - 60.0f * l.scale);
    l.x = (static_cast<float>(width) - l.w) * 0.5f;
    l.y = (static_cast<float>(height) - l.h) * 0.5f;
    l.miniSize = static_cast<int>(230.0f * l.scale);
    l.miniX = static_cast<int>(l.x + l.w * 0.23f - static_cast<float>(l.miniSize) * 0.5f);
    l.miniY = static_cast<int>(l.y + 88.0f * l.scale);
    return l;
}

GameHud::~GameHud() { Shutdown(); }

bool GameHud::Initialize(SdlGpuBackend& backend, const std::string& fontFolder) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;

    // Tres fuentes propias con licencia OFL 1.1, hechas con FontForge: Epsilon Basics
    // (tools/fuente_epsilon.py) para leer y para los titulos, y Epsilon Holo y Epsilon Xeno
    // (tools/fuentes_holograma.py) para lo alienigena y para el logotipo. Sus licencias van en la
    // misma carpeta.
    const auto load = [&](const char* file, float size) -> ImFont* {
        const std::string path = fontFolder + "/" + file;
        SDL_PathInfo info;
        if (!SDL_GetPathInfo(path.c_str(), &info)) {
            std::printf("Aviso: no se encontro %s\n", path.c_str());
            return nullptr;
        }
        return io.Fonts->AddFontFromFileTTF(path.c_str(), size);
    };
    ImFont* text = load("EpsilonBasics-Regular.ttf", 24.0f);
    ImFont* title = load("EpsilonBasics-Regular.ttf", 64.0f);
    ImFont* alien = load("EpsilonHolo-Regular.ttf", 32.0f);
    ImFont* logo = load("EpsilonXeno-Regular.ttf", 96.0f);  // solo el EPSILON del menu
    if (!text) text = io.Fonts->AddFontDefault();
    if (!title) title = text;
    if (!alien) alien = text;
    if (!logo) logo = title;
    textFont_ = text;
    titleFont_ = title;
    alienFont_ = alien;
    logoFont_ = logo;

    ImGui_ImplSDLGPU3_InitInfo init{};
    init.Device = backend.Device();
    init.ColorTargetFormat = static_cast<SDL_GPUTextureFormat>(backend.TargetFormat());
    initialized_ = ImGui_ImplSDLGPU3_Init(&init);
    if (!initialized_) ImGui::DestroyContext();
    return initialized_;
}

void GameHud::Shutdown() {
    if (!initialized_) return;
    ImGui_ImplSDLGPU3_Shutdown();
    ImGui::DestroyContext();
    initialized_ = false;
}

std::vector<HudAction> GameHud::TakeActions() {
    std::vector<HudAction> out;
    out.swap(actions_);
    return out;
}

void GameHud::Prepare(SDL_GPUCommandBuffer* cmd) {
    hasDrawData_ = false;
    if (!initialized_ || !session_ || !camera_) return;
    const int width = camera_->Width(), height = camera_->Height();
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
    io.DeltaTime = 1.0f / 60.0f;
    ImGui_ImplSDLGPU3_NewFrame();
    ImGui::NewFrame();

    // base: la escala de la pantalla, que siguen el mapa y el analisis (main.cpp coloca sus esferas
    // con ella). s: la de los paneles, que ademas crece con el tamaño de letra elegido; sin pasarse
    // de lo que cabe a lo ancho (1600 px de diseño).
    const float base = std::clamp(static_cast<float>(height) / 900.0f, 0.7f, 2.0f);
    const float chosen = static_cast<float>(std::clamp(input_.settings.uiScale, kUiScales[0], kUiScales[kUiScaleCount - 1])) / 100.0f;
    // Tope: lo que ocupa cada modo en unidades de diseño. El experto necesita a lo ancho la columna
    // izquierda, el radar, los soles y la estructura; el minimalista, sus dos columnas y los detalles.
    const bool minimal = input_.settings.Minimal() && input_.screen != HudScreen::Menu;
    const float fit = minimal ? std::min(static_cast<float>(width) / 1250.0f, static_cast<float>(height) / 560.0f)
                              : std::min(static_cast<float>(width) / 1310.0f, static_cast<float>(height) / 700.0f);
    const float s = std::max(std::min({base * chosen, static_cast<float>(width) / 1600.0f * chosen, std::max(fit, base)}), 0.6f);
    const float w = static_cast<float>(width), h = static_cast<float>(height);
    // Con la rueda o el mapa abiertos, los paneles de debajo no responden al raton.
    HudInput panels = input_;
    if (input_.wheel || input_.atlas.open) {
        panels.clicked = false;
        panels.cursor = false;
    }
    ImFont* const textFont = static_cast<ImFont*>(textFont_);
    ImFont* const titleFont = static_cast<ImFont*>(titleFont_);
    ImFont* const alienFont = static_cast<ImFont*>(alienFont_);
    ImFont* const logoFont = static_cast<ImFont*>(logoFont_);
    std::uint64_t hovered = 0;
    Spots spots;
    const Ui u{ImGui::GetBackgroundDrawList(), s, input_.clock, textFont, titleFont, alienFont, logoFont, panels, actions_, hovered, &spots};
    const Ui top{ImGui::GetBackgroundDrawList(), s, input_.clock, textFont, titleFont, alienFont, logoFont, input_, actions_, hovered, &spots};
    const Ui fixed{ImGui::GetBackgroundDrawList(), base, input_.clock, textFont, titleFont, alienFont, logoFont, panels, actions_, hovered};
    const Ui fixedTop{ImGui::GetBackgroundDrawList(), base, input_.clock, textFont, titleFont, alienFont, logoFont, input_, actions_, hovered};
    // El taller es grande (1100 x 640): crece con la letra solo mientras quepa.
    const float shopScale = std::max(std::min({s, w / 1140.0f, h / 680.0f}), 0.6f);
    const Ui shop{ImGui::GetBackgroundDrawList(), shopScale, input_.clock, textFont, titleFont, alienFont, logoFont, input_, actions_, hovered};
    const GameSession& g = *session_;

    // Lo que senala el tutorial: solo en vuelo y sin una ventana grande encima.
    // Un punto de interes nuevo se anuncia en pantalla (InterestFlash). Al cargar o al cambiar de
    // partida la cuenta salta sin que nadie haya enfocado nada: entonces solo se toma nota.
    if (g.InterestCount() != interestSeen_) {
        if (interestSeen_ >= 0 && g.InterestCount() == interestSeen_ + 1) {
            interestShown_ = g.Interest();
            interestAt_ = input_.clock;
        }
        interestSeen_ = g.InterestCount();
    }

    const TargetRef noTarget;
    const bool guiding = input_.screen == HudScreen::Playing && g.Phase() == GamePhase::Flying && !g.OnFoot() && !input_.atlas.open && !input_.analysis && !input_.workshop;
    const Guidance guide = guiding ? g.Conversation().Guide(g, target_ ? *target_ : noTarget) : Guidance{};
    spots.want = guide.highlight;

    if (input_.screen == HudScreen::Menu) {
        Menu(u, w, h);
    } else if (g.Phase() == GamePhase::Adrift) {
        ShutdownScene(u, g, w, h);
    } else if (g.Phase() == GamePhase::Exploding) {
        const float alarm = 0.5f + 0.5f * static_cast<float>(std::sin(input_.clock * 8.0));
        const std::string text = g.FailedZone() == static_cast<int>(HullZone::Core) ? "FALLO DE CONTENCIÓN" : "RUPTURA DE CASCO";
        u.Title((w - u.TitleWidth(40.0f, text)) * 0.5f, 90.0f * s, 40.0f, Rgba(255, 58, 40, 0.5f + alarm * 0.5f), text);
    } else if (g.Phase() == GamePhase::GameOver) {
        GameOver(u, g, w, h);
    } else if (g.OnFoot()) {
        FootHud(u, g, *camera_, w, h);
        Log(u, g, 16.0f * s, h - 44.0f * s - 16.0f * s * static_cast<float>(g.Log().size()));
        if (input_.atlas.open) AtlasWindow(fixedTop, g, input_.atlas, ComputeAtlas(width, height, input_.atlas.zoom));
        if (input_.screen == HudScreen::Paused) Paused(u, w, h);
    } else if (input_.settings.Minimal()) {
        // Modo minimalista: lo del espacio (marcas y punto de mira) es igual; los paneles, no.
        FlightPath(u, g, *camera_);
        if (input_.trajectory) Trajectory(u, g, *camera_);
        Markers(u, g, *camera_, target_);
        TurnRing(u, g, *camera_, w, h);
        SunPointers(u, g, *camera_, w, h);
        EchoPointer(u, g, *camera_, w, h);
        Silhouettes(u, g, *camera_, w, h);
        InterestFlash(u, g, *camera_, interestShown_, input_.clock - interestAt_);
        holo::CameraGizmo(u, *camera_, w, h, (16.0f + kMiniWidth + 24.0f) * s, h * 0.5f + 60.0f * s);
        MiniHeader(u, g, w);

        const float margin = 16.0f * s;
        float left = MiniShip(u, g, margin, margin) + 10.0f * s;
        left += CaptainPanel(u, g, margin, margin + left, true);
        FlightStatus(u, g, w, margin + 4.0f * s, margin + left + 14.0f * s);
        const float rightX = w - margin - kMiniWidth * s;
        const float signals = MiniSignals(u, g, target_, rightX, margin);
        if (target_ && target_->kind != Kind::None) MiniTarget(u, g, *target_, rightX, margin + signals + 12.0f * s);

        // Abajo en el centro, encima de las teclas, los detalles; el dialogo, encima de ellos.
        const float bottom = h - (input_.showKeys ? 48.0f : 34.0f) * s;
        const float detailsW = std::min(680.0f * s, w - 2.0f * (kMiniWidth * s + margin * 2.0f));
        float detailsTop = bottom;
        if (detailsW > 300.0f * s) detailsTop = bottom - MiniDetails(u, g, (w - detailsW) * 0.5f, bottom, detailsW);
        const float objectiveBottom = DialogueBox(u, g, guide, w, detailsTop - 6.0f * s);
        Alerts(u, g, w);
        // El registro, abajo a la izquierda, con letra algo mayor.
        float line = h - (input_.showKeys ? 50.0f : 36.0f) * s - 19.0f * s * static_cast<float>(g.Log().size());
        for (const std::string& text : g.Log()) {
            u.Label(margin + 4.0f * s, line, 14.0f, kText, text);
            line += 19.0f * s;
        }
        if (input_.showKeys) KeyBar(u, g, target_, w, h);
        else u.Label(16.0f * s, h - 24.0f * s, 13.0f, kMuted, "H  mostrar teclas");
        if (panels.cursor) u.Center(w * 0.5f, 86.0f * s, 14.0f, kYellow, "CURSOR ACTIVO  ·  pulsa una cabecera para plegarla");
        else u.Center(w * 0.5f, 86.0f * s, 12.5f, kMuted, "C: cursor para usar las ventanas");
        if (input_.analysis && target_) AnalysisWindow(fixed, g, *target_, ComputeAnalysis(width, height));
        if (input_.atlas.open) AtlasWindow(fixedTop, g, input_.atlas, ComputeAtlas(width, height, input_.atlas.zoom));
        if (input_.workshop && g.CanRefit()) Workshop(shop, g, w, h);
        if (input_.wheel) OptionWheel(top, g, target_, w, h);
        GuideOverlay(top, spots, guide, input_.wheel, w, h, objectiveBottom);
        if (input_.screen == HudScreen::Paused) Paused(u, w, h);
    } else {
        FlightPath(u, g, *camera_);
        if (input_.trajectory) Trajectory(u, g, *camera_);
        Markers(u, g, *camera_, target_);
        TurnRing(u, g, *camera_, w, h);
        SunPointers(u, g, *camera_, w, h);
        EchoPointer(u, g, *camera_, w, h);
        Silhouettes(u, g, *camera_, w, h);
        InterestFlash(u, g, *camera_, interestShown_, input_.clock - interestAt_);
        holo::CameraGizmo(u, *camera_, w, h, (14.0f + kLeftWidth + 24.0f) * s, h * 0.5f + 60.0f * s);

        Compass(u, g, target_, w);
        // A la izquierda, una ventana bajo otra segun lo que ocupe cada una (plegada, solo la cabecera).
        float leftTop = 14.0f * s;
        leftTop += ShipPanel(u, g, 14.0f * s, leftTop) + 10.0f * s;
        leftTop += CargoPanel(u, g, 14.0f * s, leftTop) + 10.0f * s;
        leftTop += CaptainPanel(u, g, 14.0f * s, leftTop, false) + 10.0f * s;
        // Bajo la columna, la ventana del sondeo mientras dura; la ruta y la orbita, debajo. Con la
        // del capitan abierta la columna llega abajo: las dos pasan a su lado, y el registro solo
        // pinta las lineas que caben debajo.
        const bool captainOpen = !u.Folded(HudPanel::Captain);
        const float captainBottom = captainOpen ? leftTop - 10.0f * s : 0.0f;
        const float sideX = (captainOpen ? 14.0f + kLeftWidth + 20.0f : 14.0f) * s;
        float sideTop = captainOpen ? 72.0f * s : leftTop;
        const float scanHeight = ScanWindow(u, g, sideX, sideTop);
        if (scanHeight > 0.0f) sideTop += scanHeight + 8.0f * s;
        FlightStatus(u, g, w, sideX + (captainOpen ? 0.0f : 4.0f * s), sideTop + 4.0f * s);
        const float listH = ContactList(u, g, target_, w - (kRightWidth + 14.0f) * s, 14.0f * s);
        if (target_ && target_->kind != Kind::None) TargetPanel(u, g, *target_, w - (kRightWidth + 14.0f) * s, 24.0f * s + listH);
        Log(u, g, 16.0f * s, h - 44.0f * s - 16.0f * s * static_cast<float>(g.Log().size()), captainBottom);
        // El radar, siempre abajo en el centro, encima de las teclas; plegado, baja hasta el fondo.
        const float bottom = h - (input_.showKeys ? 44.0f : 30.0f) * s;
        const float radarY = bottom - (u.Folded(HudPanel::Radar) ? kFoldedHeight : kRadarHeight) * s;
        Radar3D(u, g, target_, (w - kRadarWidth * s) * 0.5f, radarY);
        StructurePanel(u, g, w - (kStructureWidth + 14.0f) * s, bottom - kStructureHeight * s);
        {
            // El holograma de los soles, en el hueco entre el radar y la estructura.
            const float from = (w + kRadarWidth * s) * 0.5f + 14.0f * s, to = w - (kStructureWidth + 28.0f) * s;
            const float holoW = std::min(to - from, 330.0f * s);
            if (holoW >= 150.0f * s) SunHologram(u, g, *camera_, from + (to - from - holoW) * 0.5f, bottom - kRadarHeight * s, holoW, kRadarHeight * s);
        }
        const float objectiveBottom = DialogueBox(u, g, guide, w, radarY);
        Alerts(u, g, w);
        if (input_.showKeys) KeyBar(u, g, target_, w, h);
        else u.Label(16.0f * s, h - 24.0f * s, 12.0f, kMuted, "H  mostrar teclas");
        if (panels.cursor) {
            u.Center(w * 0.5f, std::max(kCursorNotice * s, objectiveBottom + 8.0f * s), 12.5f, kYellow, "CURSOR ACTIVO  ·  una cabecera pliega su ventana");
        }
        if (input_.analysis && target_) AnalysisWindow(fixed, g, *target_, ComputeAnalysis(width, height));
        if (input_.atlas.open) AtlasWindow(fixedTop, g, input_.atlas, ComputeAtlas(width, height, input_.atlas.zoom));
        if (input_.workshop && g.CanRefit()) Workshop(shop, g, w, h);
        if (input_.wheel) OptionWheel(top, g, target_, w, h);
        GuideOverlay(top, spots, guide, input_.wheel, w, h, panels.cursor ? std::max(kCursorNotice * s, objectiveBottom + 8.0f * s) + 18.0f * s : objectiveBottom);
        if (input_.screen == HudScreen::Paused) Paused(u, w, h);
    }

    if (input_.consoleOpen && input_.console) {
        u.d->AddRectFilled(ImVec2(14.0f * s, h - 74.0f * s), ImVec2(600.0f * s, h - 46.0f * s), kPanel);
        u.d->AddRect(ImVec2(14.0f * s, h - 74.0f * s), ImVec2(600.0f * s, h - 46.0f * s), kAmber);
        u.Label(24.0f * s, h - 68.0f * s, 14.0f, kYellow, "> " + *input_.console + "_");
    }

    // Un elemento distinto bajo el cursor suena una vez: el sonido de pasar el raton.
    if (hovered != 0 && hovered != lastHover_) hoverPending_ = true;
    lastHover_ = hovered;

    ImGui::Render();
    ImGui_ImplSDLGPU3_PrepareDrawData(ImGui::GetDrawData(), cmd);
    hasDrawData_ = true;
}

void GameHud::Draw(SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass) {
    if (hasDrawData_ && !(session_ && (session_->photo || session_->cinema))) ImGui_ImplSDLGPU3_RenderDrawData(ImGui::GetDrawData(), cmd, pass);
}

}  // namespace game
