// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#include "game/Settings.h"

#include <algorithm>
#include <fstream>
#include <sstream>

#include "game/SaveGame.h"

namespace game {

const QualityProfile& Profile(GraphicsQuality quality) {
    static const QualityProfile profiles[] = {
        {"Mínima", "La mitad de resolución, sin bloom, sin sombras ni cámaras en el puente y con el mínimo detalle. Para gráficas integradas.", 0.5f, false, false, 4.0f, -1.5f, 12.0f, 0, 0},
        {"Baja", "La mitad de resolución en la escena, sin bloom y con menos detalle. El casco no enseña el daño, pero las piezas rotas sí se pierden. Para equipos modestos.", 0.5f, false, false, 5.0f, -1.0f, 10.0f, 0, 0},
        {"Media", "Tres cuartos de resolución y bloom. El casco dañado se quema. Un buen punto para portátiles.", 0.75f, true, false, 7.0f, -0.5f, 8.0f, 1, 0},
        {"Alta", "Resolución completa con todos los efectos. El casco dañado se quema y se agrieta al rojo, y una nave destruida se parte por sus piezas.", 1.0f, true, true, 10.0f, 0.0f, 6.0f, 2, 1},
        {"Ultra", "Como Alta, con más detalle en las superficies de cerca, agujeros en el casco destrozado y la destrucción de naves al máximo.", 1.0f, true, true, 12.0f, 0.5f, 5.0f, 3, 2},
        {"Cinemática", "Para fotos y vídeo: la escena se pinta al doble de resolución y se reduce, sin dientes de sierra, con todo al máximo. No busca 60 fotogramas por segundo.", 2.0f, true, true, 14.0f, 1.0f, 4.0f, 3, 2},
    };
    const int i = static_cast<int>(quality);
    return profiles[i >= 0 && i < static_cast<int>(GraphicsQuality::Count) ? i : static_cast<int>(GraphicsQuality::High)];
}

// Los topes de cada nivel. Son cifras de dibujo, no de juego: los impulsos estan en Balance.h.
const DestructionProfile& Destruction(int level) {
    static const DestructionProfile profiles[] = {
        {"Simple", 0, 0, 0.0f, 0, 0, 0, 0, false},
        {"Detallada", 16, 24, 12.0f, 4, 6, 3, 4, false},
        {"Máxima", 64, 96, 25.0f, 8, 16, 5, 8, true},
    };
    return profiles[std::clamp(level, 0, kDestructionLevels - 1)];
}

GraphicsOptions OptionsOf(GraphicsQuality quality) {
    const QualityProfile& p = Profile(quality);
    const int level = std::clamp(static_cast<int>(quality), 0, static_cast<int>(GraphicsQuality::Count) - 1);
    // Los shaders entienden cuatro grados de luz y superficie (0 Baja .. 3 Ultra): Minima comparte el de
    // Baja y Cinematica el de Ultra hasta que haya shaders propios de esos niveles.
    const int shader = std::clamp(level - 1, 0, 3);
    GraphicsOptions o;
    o.renderScale = static_cast<int>(p.renderScale * 100.0f + 0.5f);
    o.bloom = p.bloom;
    o.film = p.film;
    o.surfaces = shader;
    o.lighting = shader;
    o.hullDamage = p.hullDamage;
    o.shadows = quality != GraphicsQuality::Minimal;
    o.destruction = p.destruction;
    o.shipCameras = quality >= GraphicsQuality::Medium;  // en Minima y Baja, apagadas
    o.taa = quality >= GraphicsQuality::Medium;
    o.ambientOcclusion = quality >= GraphicsQuality::High;
    o.planetBake = std::clamp(shader + 1, 1, 3);  // siempre encendido: alivia mucho de cerca
    o.bakeDistance = quality == GraphicsQuality::Cinematic ? 2 : 1;
    o.fur = quality >= GraphicsQuality::High ? 1 : 0;  // semirrealista de Alta arriba
    return o;
}

void TogglePanel(GameSettings& s, HudPanel panel) {
    s.folded ^= PanelBit(panel);
    if (s.Folded(panel)) return;
    // Las parejas que comparten columna y no caben abiertas a la vez.
    constexpr HudPanel kShared[][2] = {{HudPanel::Cargo, HudPanel::Captain}, {HudPanel::MiniShip, HudPanel::MiniCaptain}};
    for (const auto& pair : kShared) {
        if (panel == pair[0]) s.folded |= PanelBit(pair[1]);
        else if (panel == pair[1]) s.folded |= PanelBit(pair[0]);
    }
}

std::string WriteSettings(const GameSettings& s) {
    std::ostringstream out;
    // La calidad va primero: al leer, rellena todas las opciones y las lineas siguientes las afinan.
    out << "graficos " << static_cast<int>(s.quality) << '\n';
    out << "escena " << s.graphics.renderScale << '\n';
    out << "bloom " << (s.graphics.bloom ? 1 : 0) << '\n';
    out << "pelicula " << (s.graphics.film ? 1 : 0) << '\n';
    out << "superficies " << s.graphics.surfaces << '\n';
    out << "luz " << s.graphics.lighting << '\n';
    out << "casco " << s.graphics.hullDamage << '\n';
    out << "sombras " << (s.graphics.shadows ? 1 : 0) << '\n';
    out << "destruccion " << s.graphics.destruction << '\n';
    out << "camaras " << (s.graphics.shipCameras ? 1 : 0) << '\n';
    out << "suavizado " << (s.graphics.taa ? 1 : 0) << '\n';
    out << "oclusion " << (s.graphics.ambientOcclusion ? 1 : 0) << '\n';
    out << "horneado " << s.graphics.planetBake << '\n';
    out << "horneado-distancia " << s.graphics.bakeDistance << '\n';
    out << "pelaje " << s.graphics.fur << '\n';
    out << "pelaje-brillo " << s.graphics.furSheen << '\n';
    out << "pelaje-cuidado " << (s.furGroomed ? 1 : 0) << '\n';
    out << "pelaje-estilo " << s.furStyle << '\n';
    out << "pantalla-completa " << (s.fullscreen ? 1 : 0) << '\n';
    out << "sincronizacion " << (s.vsync ? 1 : 0) << '\n';
    out << "volumen-interfaz " << s.uiVolume << '\n';
    out << "volumen-musica " << s.musicVolume << '\n';
    out << "interfaz " << static_cast<int>(s.uiStyle) << '\n';
    out << "tamano-interfaz " << s.uiScale << '\n';
    out << "ventanas " << static_cast<int>(HudPanel::Count) << '\n';
    out << "plegados " << s.folded << '\n';
    if (!s.playerId.empty()) out << "jugador " << s.playerId << '\n';
    if (!s.playerName.empty()) out << "nombre | " << s.playerName << '\n';
    out << "aspecto " << EncodeLook(s.look) << '\n';
    out << "armaduras " << s.armorUnlocked << '\n';
    return out.str();
}

GameSettings ReadSettings(const std::string& text) {
    GameSettings s;
    std::istringstream lines(text);
    std::string line;
    int panels = kPanelsBeforeCount;  // cuantas ventanas conocia quien escribio el archivo
    while (std::getline(lines, line)) {
        std::istringstream in(line);
        std::string key;
        int value = 0;
        if (!(in >> key)) continue;
        if (key == "jugador") {  // el unico dato que no es un numero
            std::string id;
            if (in >> id) s.playerId = SafePlayerId(id);
            continue;
        }
        if (key == "armaduras") {
            std::uint32_t mask = 0;
            if (in >> mask) s.armorUnlocked = mask | kArmorFree;
            continue;
        }
        if (key == "aspecto") {
            std::string look;
            if (in >> look) DecodeLook(look, s.look);
            continue;
        }
        if (key == "nombre") {  // "nombre | Ana Ruiz": todo lo que va tras la barra, con espacios
            const std::size_t bar = line.find('|');
            if (bar != std::string::npos) {
                std::string name = line.substr(bar + 1);
                name.erase(0, std::min(name.find_first_not_of(' '), name.size()));
                if (name.size() > 24) name.resize(24);
                s.playerName = name;
            }
            continue;
        }
        if (!(in >> value)) continue;
        if (key == "calidad" || key == "graficos") {
            // "calidad" es la linea de antes de Minima: 0 Baja .. 3 Ultra, un nivel por debajo de los de ahora.
            if (key == "calidad") value = value >= 0 && value <= 3 ? value + 1 : -1;
            if (value < 0 || value >= static_cast<int>(GraphicsQuality::Count)) continue;
            s.quality = static_cast<GraphicsQuality>(value);
            const int sheen = s.graphics.furSheen;
            s.graphics = OptionsOf(s.quality);  // un archivo antiguo solo trae esta linea
            s.graphics.furSheen = sheen;
        }
        else if (key == "escena") s.graphics.renderScale = std::clamp(value, 25, kMaxRenderScale);
        else if (key == "bloom") s.graphics.bloom = value != 0;
        else if (key == "pelicula") s.graphics.film = value != 0;
        else if (key == "superficies") s.graphics.surfaces = std::clamp(value, 0, 3);
        else if (key == "luz") s.graphics.lighting = std::clamp(value, 0, 3);
        else if (key == "casco") s.graphics.hullDamage = std::clamp(value, 0, 3);
        else if (key == "sombras") s.graphics.shadows = value != 0;
        else if (key == "camaras") s.graphics.shipCameras = value != 0;
        else if (key == "suavizado") s.graphics.taa = value != 0;
        else if (key == "oclusion") s.graphics.ambientOcclusion = value != 0;
        else if (key == "horneado") s.graphics.planetBake = std::clamp(value, 0, 3);
        else if (key == "horneado-distancia") s.graphics.bakeDistance = std::clamp(value, 0, 3);
        else if (key == "destruccion") s.graphics.destruction = std::clamp(value, 0, kDestructionLevels - 1);
        else if (key == "pelaje") s.graphics.fur = std::clamp(value, 0, 1);
        else if (key == "pelaje-brillo") s.graphics.furSheen = std::clamp(value, 0, 2);
        else if (key == "pelaje-cuidado") s.furGroomed = value != 0;
        else if (key == "pelaje-estilo") s.furStyle = std::clamp(value, 0, 2);
        else if (key == "pantalla-completa") s.fullscreen = value != 0;
        else if (key == "sincronizacion") s.vsync = value != 0;
        else if (key == "volumen-interfaz") s.uiVolume = std::clamp(value, 0, 100);
        else if (key == "volumen-musica") s.musicVolume = std::clamp(value, 0, 100);
        else if (key == "interfaz") s.uiStyle = value == 0 ? UiStyle::Minimal : value == 1 ? UiStyle::Expert : UiStyle::Unset;
        else if (key == "tamano-interfaz") s.uiScale = std::clamp(value, kUiScales[0], kUiScales[kUiScaleCount - 1]);
        else if (key == "plegados") s.folded = static_cast<unsigned>(value) & ((1u << static_cast<int>(HudPanel::Count)) - 1u);
        else if (key == "ventanas") panels = std::clamp(value, 0, static_cast<int>(HudPanel::Count));
    }
    s.folded |= kDefaultFolded & ~((1u << panels) - 1u);
    return s;
}

bool SaveSettings(const std::string& path, const GameSettings& settings) {
    std::ofstream out(FilePath(path), std::ios::binary | std::ios::trunc);
    out << WriteSettings(settings);
    return static_cast<bool>(out.flush());
}

GameSettings LoadSettings(const std::string& path) {
    std::ifstream in(FilePath(path), std::ios::binary);
    if (!in) return {};
    std::ostringstream text;
    text << in.rdbuf();
    return ReadSettings(text.str());
}

}  // namespace game
