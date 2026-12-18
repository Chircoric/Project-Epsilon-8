// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// main.cpp - El juego en una ventana.
//
// Controles: raton = rumbo, W/S = mando, 1/2/3/4 = impulso, crucero, curvatura, hiper.
//            Tab = siguiente objetivo, F = ruta asistida, X = pararla, Espacio = frenar y mantenerse.
//            M = drones mineros, P = desplegar central, E = recoger o explorar, U = mejorar.
//            R = escaner. I = analisis del objetivo. O = orbita aqui. C = cursor. H = teclas. Enter = dialogo.
//            F1 = consola de comandos. Esc = pausa.
//
// Opciones:
//   --frames N         termina tras N fotogramas
//   --screenshot a.png guarda el ultimo fotograma; requiere --frames
//   --cmd "texto"      ejecuta un comando al empezar; se puede repetir
//   --no-vsync         dibuja sin esperar al monitor
//   --fixed-step       la partida avanza a pasos fijos de 1/60 s, como lo hara el servidor
//   --host [puerto]    abre la partida a la red: juegas tu y pueden entrar otros (puerto 27300 si no se dice)
//   --connect lan      busca partidas abiertas en la red local y entra en la primera
//   --connect ip[:puerto]  entra en la partida de otro. Con --join ship (por defecto) llevas una nave propia;
//                      con --join crew vas de tripulante en la del anfitrion. --name dice como te llamas
//   --direct           sin servidor: la interfaz lee la partida directamente, como antes de la fase 5. No se
//                      puede abrir la partida a la red ni entrar en otra
//   --loopback         (ya es lo normal) servidor y cliente en este mismo proceso: la partida la simula un servidor y lo que
//                      se ve es la replica de un cliente, unidos en memoria (docs/multijugador.md, fase 5)
//   --size W H         tamano de la ventana
//   --seed N           otra partida
//   --mode N           salta el menu: 0 pacifico, 1 facil, 2 normal, 3 dificil, 4 realista
//   --no-tutorial      sin dialogos
//   --musica           con --frames, deja sonar la musica (sin --frames siempre suena)
//   --cursor           empieza con el cursor activo
//   --click F X Y      clic simulado en el fotograma F, en esos pixeles; se puede repetir
//   --wheel, --atlas, --atlas-astro  empieza con la rueda, el mapa o la vista de un astro abiertos
//   --save a.sav       usa esta carpeta de partida (dentro van mundo.sav y jugadores/). Con --frames no se guarda salvo que se indique
//   --load             carga la partida al empezar, sin pasar por el menu
//   --quality N        calidad grafica: 0 minima, 1 baja, 2 media, 3 alta, 4 ultra, 5 cinematica. Sin ella, la guardada
//   --destruccion N    destruccion de naves: 0 simple, 1 detallada, 2 maxima. Sin ella, la de la calidad
//   --restos S         con --frames: termina (y captura) S segundos reales despues de que la nave muera o se
//                      apague, aunque no se hayan cumplido los fotogramas
//   --page N           pagina del menu: 0 principal, 1 nueva partida, 2 configuracion, 3 creditos, 4 graficos
//   --nave a.glb       usa este modelo glTF para la nave. Sin ella, modelos/nave.glb (o .gltf) junto
//                      al ejecutable si existe; si no, la maqueta hecha por codigo
//
// La configuracion se guarda en ajustes.txt, junto a la partida. Con --frames no se lee ni se escribe.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <future>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "epsilon/Engine.h"
#include "epsilon/GpuProbe.h"
#include "epsilon/PlanetColor.h"
#include "epsilon/SdlGpuBackend.h"
#include "game/Armament.h"
#include "game/Console.h"
#include "game/GameHud.h"
#include "game/Net.h"
#include "game/GameLayer.h"
#include "game/GameModels.h"
#include "game/ApartmentView.h"
#include "game/Recorrido.h"
#include "game/AvatarMesh.h"
#include "game/RigTest.h"
#include "game/FurCards.h"
#include "game/MusicPlayer.h"
#include "game/UiSounds.h"
#include "game/Session.h"
#include "ps_reticle.h"
#include "ps_warp.h"

using namespace eps;
using namespace game;
using Clock = std::chrono::steady_clock;
using Kind = TargetRef::Kind;

namespace {

struct Options {
    int frames = 0, width = 1600, height = 900;
    bool showWindow = false;  // --mostrar: la ventana se ve aunque la prueba solo saque una captura
    std::uint32_t seed = 20261105;
    bool seedGiven = false, load = false, analysis = false;
    bool wheel = false, atlas = false, atlasAstro = false, atlasTable = false;  // empezar con la rueda o el mapa abiertos
    std::string savePath;
    std::string screenshot;
    bool noHud = false;            // --sin-hud: sin interfaz (para hornear el fondo del menu)
    bool liveNebula = false;       // --nebulosa-viva: el menu calcula la nebulosa en vez de usar su imagen
    std::string shipModel;        // .glb o .gltf de la nave; vacio = buscarlo junto al ejecutable
    std::string variants;         // --variantes: archivo de ajustes de las variantes; vacio = el del proyecto o el de junto al ejecutable
    std::vector<std::string> commands;
    bool vsync = true, debug = false, noTutorial = false, cursor = false, fixedStep = false, loopback = false;
    bool music = false;  // --musica: con --frames, tambien suena la musica (sin eso, solo suena en el juego normal)
    bool diagnostic = false;     // --diagnostico: informe de la maquina y una prueba corta en calidad Baja
    bool direct = false;         // --direct: sin servidor ni cliente
    int hostPort = 0;            // > 0: la partida se abre a la red en ese puerto
    std::string connect;         // ip[:puerto] del servidor al que entrar
    std::string playerName;      // --name
    std::string look;            // --look: el aspecto, en las 26 cifras de ajustes.txt
    bool joinCrew = false;       // --join crew
    int mode = -1;                 // -1 = menu
    int quality = -1;              // -1 = la guardada; si no, GraphicsQuality
    int destruction = -1;          // --destruccion: 0 simple, 1 detallada, 2 maxima; -1 = la de la calidad
    double wreckStop = -1.0;       // --restos: termina a esos segundos reales de morir la nave; < 0 = no
    int page = 0;                  // pagina del menu con la que empezar: MenuPage
    int ui = -1;                   // --interfaz: 0 minimalista, 1 experta; -1 = la guardada
    int uiScale = 0;               // --tamano: % de la interfaz; 0 = el guardado
    struct Click {
        int frame = -1;
        float x = 0, y = 0;
    };
    std::vector<Click> clicks;     // clics simulados; puede haber varios
    struct TimedCommand {
        int frame = 0;
        std::string text;
    };
    std::vector<TimedCommand> timedCommands;  // --cmd-at F "orden": se ejecuta en el fotograma F
};

Options ParseOptions(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--frames" && i + 1 < argc) o.frames = std::atoi(argv[++i]);
        else if (a == "--screenshot" && i + 1 < argc) o.screenshot = argv[++i];
        else if (a == "--sin-hud") o.noHud = true;
        else if (a == "--mostrar") o.showWindow = true;
        else if (a == "--nebulosa-viva") o.liveNebula = true;
        else if (a == "--cmd" && i + 1 < argc) o.commands.push_back(argv[++i]);
        else if (a == "--cmd-at" && i + 2 < argc) {
            Options::TimedCommand c;
            c.frame = std::atoi(argv[++i]);
            c.text = argv[++i];
            o.timedCommands.push_back(c);
        }
        else if (a == "--seed" && i + 1 < argc) {
            o.seed = static_cast<std::uint32_t>(std::strtoul(argv[++i], nullptr, 10));
            o.seedGiven = true;
        }
        else if (a == "--save" && i + 1 < argc) o.savePath = argv[++i];
        else if (a == "--nave" && i + 1 < argc) o.shipModel = argv[++i];
        else if (a == "--variantes" && i + 1 < argc) o.variants = argv[++i];
        else if (a == "--load") o.load = true;
        else if (a == "--analysis") o.analysis = true;
        else if (a == "--wheel") o.wheel = true;
        else if (a == "--atlas") o.atlas = true;
        else if (a == "--atlas-astro") o.atlas = o.atlasAstro = true;
        else if (a == "--atlas-tabla") o.atlas = o.atlasTable = true;
        else if (a == "--no-vsync") o.vsync = false;
        else if (a == "--fixed-step") o.fixedStep = true;
        else if (a == "--loopback") o.loopback = true;
        else if (a == "--direct") o.direct = true;
        else if (a == "--diagnostico") o.diagnostic = true;
        else if (a == "--host") {
            o.hostPort = kDefaultPort;
            if (i + 1 < argc && argv[i + 1][0] >= '0' && argv[i + 1][0] <= '9') o.hostPort = std::atoi(argv[++i]);
            o.loopback = true;  // quien abre la partida juega por el mismo camino que los demas
        } else if (a == "--connect" && i + 1 < argc) o.connect = argv[++i];
        else if (a == "--name" && i + 1 < argc) o.playerName = argv[++i];
        else if (a == "--look" && i + 1 < argc) o.look = argv[++i];
        else if (a == "--join" && i + 1 < argc) o.joinCrew = std::string(argv[++i]) == "crew";
        else if (a == "--mode" && i + 1 < argc) o.mode = std::atoi(argv[++i]);
        else if (a == "--quality" && i + 1 < argc) o.quality = std::atoi(argv[++i]);
        else if (a == "--destruccion" && i + 1 < argc) o.destruction = std::atoi(argv[++i]);
        else if (a == "--restos" && i + 1 < argc) o.wreckStop = std::atof(argv[++i]);
        else if (a == "--page" && i + 1 < argc) o.page = std::atoi(argv[++i]);
        else if (a == "--interfaz" && i + 1 < argc) {
            const std::string v = argv[++i];
            o.ui = v == "minimalista" || v == "0" ? 0 : v == "experta" || v == "experto" || v == "1" ? 1 : -1;
        }
        else if (a == "--tamano" && i + 1 < argc) o.uiScale = std::atoi(argv[++i]);
        else if (a == "--no-tutorial") o.noTutorial = true;
        else if (a == "--musica") o.music = true;
        else if (a == "--cursor") o.cursor = true;
        else if (a == "--click" && i + 3 < argc) {
            Options::Click c;
            c.frame = std::atoi(argv[++i]);
            c.x = static_cast<float>(std::atof(argv[++i]));
            c.y = static_cast<float>(std::atof(argv[++i]));
            o.clicks.push_back(c);
        }
        else if (a == "--debug") o.debug = true;
        else if (a == "--size" && i + 2 < argc) {
            o.width = std::atoi(argv[++i]);
            o.height = std::atoi(argv[++i]);
        }
    }
    if (o.diagnostic) {
        // La prueba de un equipo modesto: calidad Baja a 1280x720, sin sincronizar, sin guardar nada.
        // Lo que el usuario haya pedido a mano (calidad, tamaño, fotogramas) se respeta.
        if (o.frames == 0) o.frames = 300;
        o.vsync = false;
        o.noTutorial = true;
        if (o.mode < 0) o.mode = 2;
        if (o.quality < 0) o.quality = static_cast<int>(GraphicsQuality::Low);
        if (o.width == 1600 && o.height == 900) o.width = 1280, o.height = 720;
    }
    return o;
}

// El juego no ha podido abrir la tarjeta gráfica. Quien lo abre con doble clic no ve la consola, así
// que se dice en una ventana y se guarda el informe para poder enviarlo.
void ReportGpuFailure(const std::string& sdlError, bool interactive) {
    std::string text = ExplainGpuFailure(ProbeGpu()) + "\nError de SDL: " + sdlError + "\n";
    std::printf("%s", text.c_str());
    if (!interactive) return;
    if (char* folder = SDL_GetPrefPath("Epsilon", "Nebulosa")) {
        const std::string where = std::string(folder) + "diagnostico.txt";
        SDL_free(folder);
        std::ofstream out(FilePath(where));
        if (out) {
            out << text;
            text += "\nEste informe se ha guardado en:\n" + where + "\nEnvíelo a quien le dio el juego.\n";
        }
    }
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Epsilon Infinite: no se puede iniciar", text.c_str(), nullptr);
}

// --diagnostico, antes de abrir nada: la máquina y su tarjeta, en un texto que se pueda enviar.
void PrintDiagnostic() {
    std::printf("== Diagnóstico de Nebulosa ==\n");
    std::printf("Procesador: %d hilos | memoria: %d MB\n", SDL_GetNumLogicalCPUCores(), SDL_GetSystemRAM());
    std::printf("%s", FormatGpuReport(ProbeGpu()).c_str());
    std::printf("Prueba: calidad Baja, 1280x720, sin sincronización vertical\n");
    std::fflush(stdout);
}

TextureId MakeHullTexture(SdlGpuBackend& backend) {
    constexpr int kSize = 256;
    std::vector<std::uint32_t> pixels(kSize * kSize);
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const bool seam = x % 64 < 2 || y % 32 < 2;
            const std::uint32_t grain = ((static_cast<std::uint32_t>(x / 8) * 73u ^ static_cast<std::uint32_t>(y / 4) * 151u) * 2654435761u) >> 27;
            const std::uint32_t level = seam ? 120 : 205 + grain;
            pixels[static_cast<std::size_t>(y) * kSize + x] = 0xFF000000u | level << 16 | level << 8 | level;
        }
    }
    return backend.CreateTexture(pixels.data(), kSize, kSize);
}


// Sonido de un clic segun lo que hace: abrir un panel suena a panel, confirmar un cambio en la
// nave o en la partida suena a confirmacion, y el resto, a clic.
UiSound SoundFor(HudActionType type) {
    switch (type) {
        case HudActionType::ToggleAtlas:
        case HudActionType::ToggleWorkshop:
        case HudActionType::ToggleKeys:
        case HudActionType::MenuPage:
        case HudActionType::Analyze:
            return UiSound::Panel;
        case HudActionType::Dock:
        case HudActionType::Undock:
        case HudActionType::Board:
        case HudActionType::Disembark:
        case HudActionType::WalkAboard:
        case HudActionType::Orbit:
        case HudActionType::StartMode:
        case HudActionType::SaveGame:
        case HudActionType::LoadGame:
        case HudActionType::Continue:
            return UiSound::Confirm;
        default:
            return UiSound::Click;
    }
}

// Resumen de una partida para el menu.
std::string SaveSummary(const SaveData& d) {
    char text[120];
    const ShipSave* ship = d.Ship();
    std::snprintf(text, sizeof(text), "%s   Dia %.1f   %zu estaciones   %d emisores", ModeInfo(d.world.mode).name, d.world.simTime / 86400.0, d.world.stations.size(), ship ? ship->ship.emitters : 0);
    return text;
}

// Un identificador nuevo para este jugador: 16 cifras hexadecimales al azar.
std::string NewPlayerId() {
    std::random_device device;
    char text[20];
    std::snprintf(text, sizeof(text), "%08x%08x", static_cast<unsigned>(device()), static_cast<unsigned>(device()));
    return text;
}

int Run(Options options) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::printf("SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    if (options.diagnostic) PrintDiagnostic();

    // Ajustes de las variantes de planetas (PlanetColor.h). Al desarrollar, el archivo del proyecto (asi lo que
    // se afina queda en el repositorio); si no, el que viaja junto al ejecutable.
    {
        std::string path = options.variants;
#ifdef EPSILON_SOURCE_DIR
        if (path.empty() && std::filesystem::exists(EPSILON_SOURCE_DIR "/game/assets/variantes.txt")) path = EPSILON_SOURCE_DIR "/game/assets/variantes.txt";
#endif
        if (path.empty()) path = std::string(SDL_GetBasePath() ? SDL_GetBasePath() : "") + "variantes.txt";
        astro::SetVariantTuningPath(path);
        std::string error;
        if (!astro::LoadVariantTuning(path, &error)) std::printf("Ajustes de variantes (%s):\n%s", path.c_str(), error.c_str());
    }

    // Las partidas viven en la carpeta de datos del usuario, no junto al ejecutable.
    // Una partida es una carpeta: mundo.sav y jugadores/<id>.sav (SaveGame.h).
    const bool joining = !options.connect.empty();  // se entra en la partida de otro: la guarda su servidor
    if (joining && options.mode < 0) options.mode = 2;  // sin menu: el modo es el del servidor
    // Lo normal: la partida la lleva un servidor en este mismo proceso y lo que se ve es su replica. Asi
    // se puede abrir a la red o entrar en la de otro desde el menu, con el juego en marcha.
    if (!options.direct && !joining) options.loopback = true;
    std::string savePath = joining ? std::string() : options.savePath;
    std::string settingsPath, legacySave;
    std::string playerId = "local";
    AvatarLook playerLook;         // de ajustes.txt; con --frames, el de serie (o --look)
    std::string storedName;
    std::string cardsFile;  // donde se guardan las tarjetas de pelo del editor (FurCards.h); vacio, no se guardan (pruebas con --frames)
    if (options.frames == 0) {
        if (char* folder = SDL_GetPrefPath("Epsilon", "Nebulosa")) {
            cardsFile = std::string(folder) + "tarjetas_pelaje.txt";
            LoadFurCards(cardsFile);
            if (savePath.empty() && !joining) {
                savePath = std::string(folder) + "partida";
                legacySave = std::string(folder) + "partida.sav";  // hasta la version 12, un solo archivo
            }
            settingsPath = std::string(folder) + "ajustes.txt";
            SDL_free(folder);
        }
    }
    // El identificador del jugador se crea una vez y se queda en ajustes.txt.
    if (!settingsPath.empty()) {
        GameSettings stored = LoadSettings(settingsPath);
        if (stored.playerId.empty()) {
            stored.playerId = NewPlayerId();
            SaveSettings(settingsPath, stored);
        }
        playerId = stored.playerId;
        playerLook = stored.look;
        storedName = stored.playerName;
    }
    if (!options.look.empty() && !DecodeLook(options.look, playerLook)) std::printf("Aviso: --look no es un aspecto (200 cifras hexadecimales)\n");
    // Con --frames no hay identificador guardado: el nombre hace de el, para poder probar con varios.
    if (playerId == "local" && !options.playerName.empty()) playerId = SafePlayerId(options.playerName);
    const std::string playerName = !options.playerName.empty() ? options.playerName : !storedName.empty() ? storedName : "Piloto";
    std::optional<SaveData> saved;
    std::string saveProblem;
    if (!savePath.empty()) {
        std::string problem;
        saved = LoadGame(savePath, playerId, &problem);
        if (!saved && problem != "sin partida guardada") {
            std::printf("Aviso: no se pudo leer la partida: %s\n", problem.c_str());
            saveProblem = problem;  // el menu lo ensena
        } else if (!saved && !legacySave.empty() && std::filesystem::exists(FilePath(legacySave))) {
            saveProblem = "es de una versión anterior, de un solo archivo. Ya no se puede cargar: empiece una misión nueva.";
        }
    }
    // La galaxia sale de la semilla: tiene que ser la de la partida guardada.
    if (saved && !options.seedGiven) options.seed = saved->world.seed;
    if (saved && saved->world.seed != options.seed) saved.reset();
    // Una prueba que solo saca una captura no ensena la ventana: la imagen sale de la textura interna, y a
    // 2560 x 1440 la ventana tapaba la pantalla entera. Para medir FPS (sin captura) si se ve: hay que presentar.
    const bool hidden = options.frames > 0 && !options.screenshot.empty() && !options.showWindow;
    SDL_Window* window = SDL_CreateWindow("Epsilon Infinite", options.width, options.height, SDL_WINDOW_RESIZABLE | (hidden ? SDL_WINDOW_HIDDEN : 0));
    if (!window) {
        std::printf("SDL_CreateWindow: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    int exitCode = 0;
    {
        SdlGpuBackend backend;
        if (!backend.Initialize(window, options.debug)) {
            std::printf("Backend: %s\n", backend.LastError().c_str());
            ReportGpuFailure(backend.LastError(), options.frames == 0);
            exitCode = 1;
        } else {
            Balance rules;  // la eslora cambia si la nave viene de un .glb
            const Color fog = NebulaColor(0.3f);

            EngineConfig config;
            config.galaxy.seed = options.seed;
            config.galaxy.systems = rules.world.systems;
            config.galaxy.starSpacing = rules.world.starSpacing;
            config.galaxy.streaming = true;
            config.galaxy.blackHoles = true;
            config.galaxy.nebulae = 0;
            config.clearColor = fog;
            config.post.starBoost = 0.95f;  // de cerca hay que poder ver el plasma, no un disco blanco
            config.asteroids.dot = SdlGpuBackend::kGlowTexture;
            for (std::uint32_t seed = 1; seed <= 6; ++seed) config.asteroids.meshes.push_back(backend.CreateMesh(MakeAsteroid(seed * 37u)));

            AstroArt art;
            art.halo = SdlGpuBackend::kGlowTexture;
            art.plainStar = art.plainPlanet = SdlGpuBackend::kGlowTexture;
            art.asteroidMeshes = config.asteroids.meshes;

            Engine engine(config, art);
            engine.Commands().Execute("desactivar cielo orbitas colisiones grano");

            // La nave se carga antes que la partida: su forma decide las zonas del casco y la eslora.
            const MeshUpload upload = [&](const MeshData& m) { return backend.CreateMesh(m); };
            GameAssets assets = BuildGameAssets(upload, MakeHullTexture(backend));
            RegisterAlienZones(assets);  // los alienigenas, con su casco por zonas
            // Texturas de material del interior: color, relieve y rugosidad-metal de cada superficie.
            for (int k = 0; k < kSurfaceCount; ++k) {
                const SurfaceImages images = MakeSurfaceImages(static_cast<Surface>(k));
                if (images.size == 0) continue;
                const TextureId color = backend.CreateTexture(images.color.data(), images.size, images.size);
                if (color == kNoTexture) continue;
                backend.SetTextureMaps(color, backend.CreateTexture(images.normal.data(), images.size, images.size), backend.CreateTexture(images.orm.data(), images.size, images.size));
                assets.surfaces[static_cast<std::size_t>(k)] = color;
                if (static_cast<Surface>(k) == Surface::Leather) SetAvatarLeatherTexture(color);
            }
            {
                // Las pieles del tripulante humano: modelos/piel/piel_color_<clara|oscura>_<0..2>.png
                // (las arrugas), con el relieve y la rugosidad comunes. Y los ojos, las pestanas y las cejas (modelos/ojos).
                const std::string dir = std::string(SDL_GetBasePath() ? SDL_GetBasePath() : "") + "modelos/";
                std::error_code ignored;
                const auto load = [&](const std::string& file) { return std::filesystem::exists(dir + file, ignored) ? backend.LoadTexture(dir + file) : kNoTexture; };
                const TextureId normal = load("piel/piel_normal.png"), orm = load("piel/piel_orm.png");
                static const char* kPhotos[kSkinPhotos] = {"clara", "oscura"};
                for (int photo = 0; photo < kSkinPhotos; ++photo)
                    for (int w = 0; w < static_cast<int>(AvatarWrinkles::Count); ++w) {
                        const TextureId color = load(std::string("piel/piel_color_") + kPhotos[photo] + "_" + std::to_string(w) + ".png");
                        if (color == kNoTexture) continue;
                        backend.SetTextureMaps(color, normal, orm);
                        SetAvatarSkinTexture(photo, w, color);
                    }
                const TextureId eye = load("ojos/ojo.png");
                if (eye != kNoTexture) backend.SetTextureMaps(eye, kNoTexture, load("ojos/ojo_orm.png"));  // el brillo: el ojo esta mojado
                // El ojo vivo: la esclerotica, el iris en el hueco del relieve y el ORM que marca el material (mesh.hlsl).
                if (const TextureId sclera = load("ojos/ojo_esclerotica.png"); sclera != kNoTexture) {
                    backend.SetTextureMaps(sclera, load("ojos/ojo_iris.png"), load("ojos/ojo_vivo_orm.png"));
                    SetAvatarLivingEyeTexture(sclera);
                }
                SetAvatarEyeTextures(eye, {load("ojos/pestanas_1.png"), load("ojos/pestanas_2.png"), load("ojos/pestanas_3.png"), load("ojos/pestanas_4.png")});
                std::array<TextureId, kAvatarBrowStyles> brows{};
                for (int i = 0; i < kAvatarBrowStyles; ++i) brows[static_cast<std::size_t>(i)] = load("ojos/cejas_" + std::to_string(i + 1) + ".png");
                SetAvatarBrowTextures(brows);
                {
                    // El pelaje de los hibridos: una textura de hebras para todas las capas, generada aqui (AvatarMesh.h,
                    // MakeFurStrandImage). Alfa 0,82 del ORM: lo que mesh.hlsl toma por pelaje (brillo de hebra, sin desgaste de chapa).
                    const std::vector<std::uint8_t> strandImage = MakeFurStrandImage();
                    const std::uint8_t furOrm[4] = {255, 205, 0, 209};
                    const TextureId furMaterial = backend.CreateTexture(furOrm, 1, 1);
                    const TextureId strands = backend.CreateTexture(strandImage.data(), kFurImageSize, kFurImageSize);
                    if (strands != kNoTexture && furMaterial != kNoTexture) backend.SetTextureMaps(strands, kNoTexture, furMaterial);
                    SetAvatarFur(AvatarFurQuality(), strands);
                    // Los mapas de cobertura de cada raza (modelos/cobertura, tools/cobertura): el de color a la GPU y el de forma a
                    // memoria, que se lee por vertice. metresPerUv sale de la densidad del atlas (uv_unico.py: ~301 px/m en 1024², con los
                    // cuerpos de macho y hembra en el mismo atlas).
                    struct CoatSource { AvatarRace race; const char* name; float metresPerUv; };
                    for (const CoatSource& c : {CoatSource{AvatarRace::Feline, "felino", 1024.0f / 301.0f}}) {
                        CoatMaps maps;
                        maps.metresPerUv = c.metresPerUv;
                        maps.color = load(std::string("cobertura/") + c.name + "_color_a.png");
                        const std::string shapePath = dir + "cobertura/" + c.name + "_forma.png";
                        if (SDL_Surface* loaded = std::filesystem::exists(shapePath, ignored) ? SDL_LoadPNG(shapePath.c_str()) : nullptr) {
                            if (SDL_Surface* rgba = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32)) {
                                maps.width = rgba->w;
                                maps.height = rgba->h;
                                maps.shape.resize(static_cast<std::size_t>(rgba->w) * static_cast<std::size_t>(rgba->h) * 4u);
                                for (int y = 0; y < rgba->h; ++y)
                                    std::memcpy(maps.shape.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(rgba->w) * 4u, static_cast<const std::uint8_t*>(rgba->pixels) + static_cast<std::size_t>(y) * static_cast<std::size_t>(rgba->pitch), static_cast<std::size_t>(rgba->w) * 4u);
                                SDL_DestroySurface(rgba);
                            }
                            SDL_DestroySurface(loaded);
                        }
                        // Las zonas de color de cada marca, pintadas sobre la UV unica con las piezas del rig (AvatarMesh.h,
                        // MakeCoatZoneImage). 1024² (unos 3,2 mm por texel): el borde nitido o difuminado lo hace el shader.
                        std::shared_ptr<const AvatarRig> zoneRig = CurrentAvatarRig();
                        if (!zoneRig) {
                            auto loadedRig = std::make_shared<AvatarRig>();
                            if (LoadAvatarRig(dir + "avatar.bin", *loadedRig)) zoneRig = loadedRig;
                        }
                        constexpr int kZoneSize = 1024;  // con dos cuerpos en el atlas, 512 dejaba el texel en unos 6,5 mm
                        for (int m = 0; zoneRig && m < static_cast<int>(AvatarMarks::Count); ++m) {
                            const std::vector<std::uint8_t> zone = MakeCoatZoneImage(*zoneRig, c.race, static_cast<AvatarMarks>(m), kZoneSize);
                            if (zone.empty()) continue;
                            const TextureId id = backend.CreateTexture(zone.data(), kZoneSize, kZoneSize);
                            if (id != kNoTexture) maps.zones[static_cast<std::size_t>(m)] = id;
                        }
                        if (maps.width > 0 || maps.color != kNoTexture) SetAvatarCoatMaps(c.race, std::move(maps));
                    }
                    // Las tiras de pelo largo (gola, mejillas, cola): su atlas lleva en el ORM la alfa 0,92 (tira, no capa).
                    const std::vector<std::uint8_t> cardImage = MakeFurCardImage();
                    const std::uint8_t cardOrm[4] = {255, 205, 0, 235};
                    const TextureId cards = backend.CreateTexture(cardImage.data(), kFurCardImageSize, kFurCardImageSize), cardMaterial = backend.CreateTexture(cardOrm, 1, 1);
                    if (cards != kNoTexture && cardMaterial != kNoTexture) {
                        backend.SetTextureMaps(cards, kNoTexture, cardMaterial);
                        SetAvatarFurCards(cards);
                    }
                    // Los mechones detallados (pelo largo, mejillas): mismo material que las tiras.
                    const std::vector<std::uint8_t> lockImage = MakeFurLockImage();
                    const TextureId locks = backend.CreateTexture(lockImage.data(), kFurLockImageSize, kFurLockImageSize), lockMaterial = backend.CreateTexture(cardOrm, 1, 1);
                    if (locks != kNoTexture && lockMaterial != kNoTexture) {
                        backend.SetTextureMaps(locks, kNoTexture, lockMaterial);
                        SetAvatarFurLocks(locks);
                    }
                    // Los mechones 3D macizos (prototipo): su textura de surcos, con el mismo material (brillo a lo largo de la V).
                    const std::vector<std::uint8_t> grooveImage = MakeFurGrooveImage();
                    const TextureId groove = backend.CreateTexture(grooveImage.data(), kFurGrooveImageSize, kFurGrooveImageSize), grooveMaterial = backend.CreateTexture(cardOrm, 1, 1);
                    if (groove != kNoTexture && grooveMaterial != kNoTexture) {
                        backend.SetTextureMaps(groove, kNoTexture, grooveMaterial);
                        SetAvatarFurGroove(groove);
                    }
                }
            }
            {
                // La nave de un .glb, si lo hay: --nave o modelos/nave.glb junto al ejecutable.
                const std::string folder = SDL_GetBasePath() ? std::string(SDL_GetBasePath()) + "modelos/" : "modelos/";
                std::string path = options.shipModel;
                if (path.empty()) {
                    std::error_code ignored;
                    for (const char* name : {"nave.glb", "nave.gltf"})
                        if (std::filesystem::exists(folder + name, ignored)) {
                            path = folder + name;
                            break;
                        }
                }
                std::vector<ImportedMarker> markers;
                // Cada imagen se sube una vez, aunque la usen veinte piezas y varios modelos. Si junto a
                // "x_color.png" hay "x_normal.png" y "x_orm.png", son su relieve y su rugosidad y metal.
                std::map<std::string, TextureId> loaded;
                const auto texture = [&](const std::string& file) {
                    const std::filesystem::path p(file);
                    const std::string full = p.is_absolute() || path.empty() ? file : (std::filesystem::path(path).parent_path() / p).string();
                    if (const auto found = loaded.find(full); found != loaded.end()) return found->second;
                    const TextureId id = backend.LoadTexture(full, 2048);
                    loaded[full] = id;
                    const std::string suffix = "_color.png";
                    if (id != kNoTexture && full.size() > suffix.size() && full.compare(full.size() - suffix.size(), suffix.size(), suffix) == 0) {
                        const std::string stem = full.substr(0, full.size() - suffix.size());
                        std::error_code ignored;
                        const auto map = [&](const char* name) { return std::filesystem::exists(stem + name, ignored) ? backend.LoadTexture(stem + name, 2048) : kNoTexture; };
                        backend.SetTextureMaps(id, map("_normal.png"), map("_orm.png"));
                    }
                    return id;
                };
                // La estacion origami (con su animacion), la bahia de drones y el dron.
                {
                    std::string log;
                    LoadStationAndDrones(assets, folder, upload, texture, &log);
                    LoadInteriorModules(assets, folder, &log, texture);
                    // Las texturas propias del puente (pantallas, suelo, boveda...), con sus mapas al lado.
                    if (assets.bridge)
                        for (const ImportedPart& part : assets.bridge->parts)
                            if (!part.texturePath.empty() && !assets.bridge->textures.count(part.texturePath))
                                assets.bridge->textures[part.texturePath] = texture(part.texturePath);
                    // Los fotogramas de las pantallas animadas (Ultra): pantallas_puente_anim_N.png junto a la imagen fija.
                    if (assets.bridge)
                        for (const auto& [file, id] : assets.bridge->textures) {
                            const std::string fixed = "pantallas_puente_color.png";
                            if (file.size() < fixed.size() || file.compare(file.size() - fixed.size(), fixed.size(), fixed) != 0) continue;
                            assets.bridge->screenFrames.push_back(id);
                            std::error_code missing;
                            for (int f = 1;; ++f) {
                                const std::string frame = file.substr(0, file.size() - fixed.size()) + "pantallas_puente_anim_" + std::to_string(f) + ".png";
                                if (!std::filesystem::exists(frame, missing)) break;
                                assets.bridge->screenFrames.push_back(backend.LoadTexture(frame, 2048));
                            }
                            break;
                        }
                    // Los mapas horneados de los modulos del interior: interior_horneado_<modulo>.png.
                    std::error_code ignored;
                    for (const auto& entry : std::filesystem::directory_iterator(folder, ignored)) {
                        const std::string file = entry.path().filename().string(), prefix = "interior_horneado_", suffix = ".png";
                        if (file.size() <= prefix.size() + suffix.size() || file.rfind(prefix, 0) != 0 || file.compare(file.size() - suffix.size(), suffix.size(), suffix) != 0) continue;
                        const TextureId id = backend.LoadTexture(entry.path().string());
                        if (id != kNoTexture) assets.interiorBakes[file.substr(prefix.size(), file.size() - prefix.size() - suffix.size())] = id;
                    }
                    if (!log.empty()) std::printf("%s", log.c_str());
                    if (assets.origami) std::printf("Estacion origami: %zu piezas%s\n", assets.origami->parts.size(), assets.origamiDeploy ? ", con su despliegue" : "");
                }
                // Naves alienigenas por clase y torretas humanas; sus zonas cambian con el modelo.
                {
                    std::string log;
                    LoadCombatModels(assets, folder, upload, texture, &log);
                    LoadHumanShipModels(assets, folder, upload, texture, &log);
                    if (!log.empty()) std::printf("%s", log.c_str());
                    RegisterAlienZones(assets);
                }
                if (!path.empty()) {
                    std::string error;
                    if (ModelRef custom = LoadShipModel(path, upload, texture, &error)) {
                        assets.ship = custom;
                        assets.customShip = true;
                        // Las zonas toman la forma de sus piezas, y la eslora y el ancho, sus medidas.
                        const std::shared_ptr<ZoneLayout> zones = BuildZoneLayout(*custom);
                        SetZoneLayout(zones);
                        rules.ship.bow = zones->extent.z * 0.001;
                        rules.ship.beam = std::max(zones->extent.x, zones->extent.y) * 0.001;
                        std::printf("Nave cargada de %s: %zu piezas, %.0f m de eslora\n", path.c_str(), custom->parts.size(), zones->extent.z * 2.0);
                        // Los nodos vacios "hp_..." son las ranuras exteriores de los modulos.
                        if (!LoadGltfMarkers(path, markers, &error)) std::printf("Aviso: sin anclajes de modulos (%s)\n", error.c_str());
                    } else {
                        std::printf("Aviso: no se pudo cargar la nave de %s (%s); se usa la maqueta.\n", path.c_str(), error.c_str());
                    }
                }
                // Ranuras y piezas de la nave que se va a usar, sea el .glb o la maqueta.
                const std::shared_ptr<ShipDesign> design = BuildShipDesign(*assets.ship, markers);
                SetShipDesign(design);
                std::size_t exterior = 0;
                for (const ModuleSlot& s : design->slots) exterior += s.kind == SlotKind::External ? 1 : 0;
                std::printf("Modulos: %zu ranuras exteriores, %zu bahias interiores, %zu piezas\n", exterior, design->slots.size() - exterior, design->pieces.size());
            }
            GameSession session(engine, rules, options.seed);
            session.SetPlayer(playerId, "Piloto");
            session.RefitToDesign();
            // Con --loopback la partida de verdad la lleva un servidor, con su propio motor, y `session`
            // pasa a ser la replica de un cliente: la interfaz y el dibujo la leen igual, y sus ordenes y su
            // mando viajan al servidor. `authority` es siempre la sesion que manda: la del servidor, o la
            // unica que hay. Lo que cambia la partida sin ser una orden (trucos, cargar, guardar) va a ella.
            std::unique_ptr<Engine> serverEngine;
            std::unique_ptr<GameSession> serverSession;
            if (options.loopback && !joining) {
                serverEngine = std::make_unique<Engine>(config, art);
                serverEngine->Commands().Execute("desactivar cielo orbitas colisiones grano");
                serverSession = std::make_unique<GameSession>(*serverEngine, rules, options.seed);
                serverSession->SetPlayer(playerId, playerName);
                serverSession->RefitToDesign();
            }
            GameSession& authority = serverSession ? *serverSession : session;
            GameLayer layer(session, assets, SdlGpuBackend::kGlowTexture, SdlGpuBackend::kRingTexture, fog);
            layer.SetMeshUpload(upload);
            // Las pantallas del puente: la interfaz para los hologramas y las tres camaras de la nave.
            constexpr int kCameraW = 480, kCameraH = 270;
            const std::array<TextureId, 3> cameraFeeds{backend.ViewTexture(0, kCameraW, kCameraH), backend.ViewTexture(1, kCameraW, kCameraH), backend.ViewTexture(2, kCameraW, kCameraH)};
            layer.SetLiveTextures(backend.HudTexture(), cameraFeeds);
            FramePacket cameraPacket;
            // El tripulante en 3D del editor de aspecto: su modelo (se rehace al cambiar el aspecto) y su
            // propia vista, la ranura 3 (las 0 a 2 son las camaras de la nave).
            constexpr int kAvatarView = 3, kAvatarViewPx = 720;
            FramePacket avatarPacket;
            ModelRef avatarPreview;
            std::uint64_t avatarPreviewKey = 0;
            // Pruebas («muestrapelo»): en vez del tripulante, un trozo de pelaje de largo creciente, girado e inclinado (rad).
            bool furSwatch = false;
            float swatchYaw = 0.0f, swatchPitch = 0.0f;
            ModelRef swatchModel;
            std::uint64_t swatchKey = 0;
            std::optional<float> avatarTurn;  // pruebas ("sinropa ... grados"): giro fijo de la figura del editor, rad
            std::string avatarPosture;  // pruebas ("postura"): el tripulante del editor, posado
            float avatarPostureDegrees = 0.0f;
            float avatarZoom = 1.0f, avatarFocus = 0.0f;  // pruebas ("enfoque"): acercar la vista del editor
            // El editor de tarjetas de pelo (FurCards.h): la camara de la vista del editor la ultima vez que se pinto, para apuntar.
            Vec3f pickFeet{0, 0, 1};
            Quatf pickTurn;
            float pickFocal = 1000.0f, pickScale = 1.0f;
            std::uint64_t cardsSavedRevision = 0;
            int cardDragging = 0;  // la tarjeta que se arrastra con el raton, o 0
            int cameraTurn = 0;
            double lastCamera = -1.0;  // s: ultima vez que se refresco una camara de la nave
            // El apartamento A por dentro (orden "apartamento_ver"): su ventanal muestra la vista 4, una camara justo por
            // fuera del cristal que se refresca solo 6 veces por segundo (cada vista entera cuesta unos 10 ms).
            constexpr int kWindowView = 4, kWindowW = 768, kWindowH = 356;
            constexpr double kWindowFps = 6.0;
            ApartmentView apartmentView(upload, [&](MeshId id) { backend.ReleaseMesh(id); }, SdlGpuBackend::kGlowTexture);
            bool apartmentOn = false, wasInRing = false;
            double lastWindow = -1.0;
            FramePacket windowPacket;
            engine.AddLayer(&layer);
            session.SetLook(session.FocusPlayer(), playerLook);
            authority.SetLook(authority.FocusPlayer(), playerLook);
            // Una nave que sale del sistema donde hay otras se lleva su propia burbuja, con su mundo
            // cargado: la sesion pide aqui un motor mas, igual que este (docs/multijugador.md, fase 4).
            authority.SetEngineFactory([&]() {
                auto another = std::make_unique<Engine>(config, art);
                another->Commands().Execute("desactivar cielo orbitas colisiones grano");
                another->AddLayer(&layer);
                return another;
            });
            std::unique_ptr<GameServer> host;
            std::unique_ptr<GameClient> client;
            std::shared_ptr<Transport> localServerEnd, clientLink;  // el lado del servidor de la conexion en memoria, y la conexion que usa ahora el cliente
            bool remote = false;                       // desde el menu, se ha entrado en la partida de otro
            std::string remoteName;
            std::future<std::vector<LanGame>> search;  // la busqueda en la red local, en marcha
            Hello hello;
            hello.id = playerId;
            hello.name = playerName;
            hello.look = playerLook;
            if (joining) {
                // Entrar en la partida de otro: esta sesion es solo la replica; no hay servidor aqui.
                std::string address = options.connect;
                int port = kDefaultPort;
                if (const std::size_t colon = address.rfind(':'); colon != std::string::npos) {
                    port = std::atoi(address.c_str() + colon + 1);
                    address = address.substr(0, colon);
                }
                // "lan": se pregunta en la red local y se entra en la primera partida que conteste.
                if (address == "lan") {
                    const std::vector<LanGame> games = FindLanGames(1.5);
                    for (const LanGame& g : games)
                        std::printf("Partida en la red local: \"%s\" en %s:%d, %d de %d jugadores, modo %s\n", g.name.c_str(), g.address.c_str(), g.port, g.players, g.maxPlayers,
                                    ModeInfo(static_cast<GameModeId>(std::clamp(g.mode, 0, 4))).name);
                    if (games.empty()) {
                        std::printf("No hay ninguna partida abierta en la red local.\n");
                        return 1;
                    }
                    address = games.front().address;
                    port = games.front().port;
                }
                std::string problem;
                std::shared_ptr<Transport> link = ConnectTo(address, port, 5.0, &problem);
                if (!link) {
                    std::printf("No se pudo entrar en %s:%d: %s\n", address.c_str(), port, problem.c_str());
                    return 1;
                }
                hello.join = options.joinCrew ? JoinAs::Crew : JoinAs::OwnShip;
                clientLink = link;
                client = std::make_unique<GameClient>(session, link, hello);
                // Hasta que llega el mundo no hay nada que dibujar: se espera un momento.
                for (int i = 0; i < 300 && !client->Ready() && !client->Refused(); ++i) {
                    client->Update();
                    SDL_Delay(10);
                }
                if (!client->Ready()) {
                    std::printf("El servidor no dejó entrar: %s\n", client->Refused() ? client->Refusal().c_str() : "no responde");
                    return 1;
                }
                std::printf("Conectado a %s:%d como %s, en la nave %d\n", address.c_str(), port, playerName.c_str(), session.VesselId());
            } else if (options.loopback) {
                host = std::make_unique<GameServer>(authority);
                auto link = MakeMemoryLink();
                host->Add(link.first);
                localServerEnd = link.first;
                clientLink = link.second;
                client = std::make_unique<GameClient>(session, link.second, hello);
                host->Update(0.0);
                client->Update();
                if (!client->Ready()) std::printf("Aviso: el servidor en memoria no responde\n");
                // Quien entre por la red recupera lo suyo de la carpeta de la partida, y se guarda con los demas.
                if (!savePath.empty()) host->SetSaveFolder(savePath);
                if (options.hostPort > 0) {
                    std::string problem;
                    if (host->OpenToNetwork(options.hostPort, "Partida de " + playerName, 8, &problem)) {
                        std::printf("Partida abierta a la red en el puerto %d, anunciada en la red local\n", options.hostPort);
                    } else {
                        std::printf("Aviso: no se pudo abrir la partida a la red: %s\n", problem.c_str());
                    }
                }
            }

            TargetRef target;
            Quatd viewOrbit;  // camara respecto a la nave, sin limites
            // Sentado en la silla del capitan (modo realista): la cabeza gira con el boton derecho,
            // hasta donde llega el cuello. Radianes; positivos, a la derecha y hacia arriba.
            bool seated = false;
            double headYaw = 0.0, headPitch = 0.0;
            Quatd smoothed;   // orientacion que sigue la camara
            bool cameraReady = false;
            // Radar manual: al enfocar una silueta la vista sale al frente de la nave, mira hacia ella y
            // se acerca como un telescopio; al acabar vuelve sola a la de siempre.
            double focusBlend = 0.0;  // 0 = camara de siempre, 1 = la del enfoque
            Quatd focusLook;          // hacia donde mira la del enfoque (la ultima, para volver)
            Vec3d focusDirection{0, 0, 1};
            int interestSeen = -1;    // GameSession::InterestCount() ya atendido
            Vec3d warpUp{0, 1, 0};  // eje de las lineas de la curvatura
            // La camara se aparta en proporcion a la nave: la maqueta mide 0,55 km de proa al centro.
            const double shipScale = std::max(rules.ship.bow / 0.55, 1.0);
            double viewDistance = 2.4 * shipScale;
            // Lo mas cerca que puede ponerse la camara sin entrar en el casco, por donde mira ahora (km).
            double hullFloor = 0.0;
            Vec3f hullLook{0, 0, 0};  // direccion en que se midio, en el modelo
            RegisterGameCommands(engine.Commands(), authority, target, &engine.GetWorld());  // la consola actua sobre la partida de verdad (game/Console.cpp)
            // Para medir: el horneado de los planetas cercanos sin pasar por el menu (no se guarda).
            engine.Commands().Add("horneado", "superficie de los planetas cercanos en textura: horneado <no|1024|2048|4096> [radios] (solo para esta partida)", [&](const CommandRegistry::Args& args) -> std::string {
                if (args.empty()) return backend.BakeStatus();
                const int width = args[0] == "no" ? 0 : std::atoi(args[0].c_str());
                const float radii = args.size() >= 2 ? static_cast<float>(std::atof(args[1].c_str())) : 8.0f;   // sin radios, los de serie
                backend.SetPlanetBake(width, radii);
                return width > 0 ? "Horneado a " + std::to_string(width) + " desde " + std::to_string(static_cast<int>(radii)) + " radios" : std::string("Horneado apagado");
            });
            engine.Commands().Add("vista", "camara: vista <grados> [km] [grados de elevacion; positivos, desde abajo]", [&](const CommandRegistry::Args& args) -> std::string {
                if (!args.empty()) viewOrbit = Quatd::FromAxisAngle({0, 1, 0}, -std::atof(args[0].c_str()) * kPi / 180.0);
                if (args.size() >= 3) viewOrbit = viewOrbit * Quatd::FromAxisAngle({1, 0, 0}, std::atof(args[2].c_str()) * kPi / 180.0);
                if (args.size() >= 2) viewDistance = std::atof(args[1].c_str());
                return "Hecho";
            });
            engine.Commands().Add("apartamento_ver", "el apartamento A por dentro, con el ventanal como camara: apartamento_ver <si|no> [x y z en m] [giro] [elevacion] (x a lo largo de la fachada, y profundidad desde el ventanal, z altura; giro 180 mira al ventanal)", [&](const CommandRegistry::Args& args) -> std::string {
                if (!assets.apartment) return engine.Commands().Fail("Sin apartamento.gltf");
                if (args.empty()) return apartmentOn ? (apartmentView.SunInside() ? "Dentro; entra el sol" : "Dentro; sin sol por el ventanal") : "Fuera";
                apartmentOn = args[0] == "si";
                if (args.size() >= 4) apartmentView.eye = {std::atof(args[1].c_str()), -std::atof(args[3].c_str()), std::atof(args[2].c_str())};
                if (args.size() >= 5) apartmentView.yawDegrees = std::atof(args[4].c_str());
                if (args.size() >= 6) apartmentView.pitchDegrees = std::atof(args[5].c_str());
                lastWindow = -1.0;
                return apartmentOn ? "Dentro del apartamento" : "Fuera del apartamento";
            });
            engine.Commands().Add("cabeza", "silla del capitan: cabeza <grados a la derecha> [grados hacia arriba]", [&](const CommandRegistry::Args& args) -> std::string {
                headYaw = args.empty() ? 0.0 : std::clamp(std::atof(args[0].c_str()) * kPi / 180.0, -2.6, 2.6);
                headPitch = args.size() >= 2 ? std::clamp(std::atof(args[1].c_str()) * kPi / 180.0, -1.2, 1.3) : 0.0;
                return "Hecho";
            });

            engine.Commands().Add("girar", "gira la nave de golpe, para probar: girar <derecha> <abajo> en grados", [&](const CommandRegistry::Args& args) -> std::string {
                if (args.size() < 2) return engine.Commands().Fail("Uso: girar <derecha> <abajo>");
                ShipState& ship = authority.Ship();
                ship.orientation = (ship.orientation * Quatd::FromAxisAngle({0, 1, 0}, std::atof(args[0].c_str()) * kPi / 180.0) * Quatd::FromAxisAngle({1, 0, 0}, -std::atof(args[1].c_str()) * kPi / 180.0)).Normalized();
                ship.aim = ship.orientation;
                ship.moveDirection = ship.warpHeading = Heading(ship);
                return "Hecho";
            });

            engine.Commands().Add("virar", "manda girar la nave, que gira sola con sus propulsores de maniobra: virar <derecha> <abajo> en grados", [&](const CommandRegistry::Args& args) -> std::string {
                if (args.size() < 2) return engine.Commands().Fail("Uso: virar <derecha> <abajo>");
                ShipState& ship = authority.Ship();
                ship.aim = (ship.orientation * Quatd::FromAxisAngle({0, 1, 0}, std::atof(args[0].c_str()) * kPi / 180.0) * Quatd::FromAxisAngle({1, 0, 0}, -std::atof(args[1].c_str()) * kPi / 180.0)).Normalized();
                return "Virando";
            });

            GameHud hud;
            std::string console;
            bool consoleOpen = false;
            Camera camera;
            const std::string base = SDL_GetBasePath() ? SDL_GetBasePath() : "";
            const bool hudReady = hud.Initialize(backend, base + "fonts");
            if (!hudReady) std::printf("Aviso: no se pudo iniciar la interfaz.\n");
            if (hudReady && !options.noHud) backend.SetOverlay(&hud);
            // El fondo del menu: la nebulosa horneada en una imagen (imagenes/menu_nebulosa.png), que
            // cuesta una lectura de textura por pixel en vez de 8 nubes volumetricas.
            TextureId menuBackdrop = kNoTexture;
            if (!options.liveNebula) {
                const std::string file = base + "imagenes/menu_nebulosa.png";
                std::error_code ignoredBackdrop;
                if (std::filesystem::exists(file, ignoredBackdrop)) menuBackdrop = backend.LoadTexture(file);
            }
            // Sonidos de la interfaz. Sin dispositivo de audio, el juego sigue en silencio.
            UiSounds sounds;
            if (!sounds.Initialize(base + "audio/ui")) std::printf("Aviso: sin sonidos de interfaz.\n");
            // La musica: una pista por situacion, en bucle. Las pruebas con --frames van sin ella (salvo --musica).
            MusicPlayer music;
            if ((options.frames == 0 || options.music) && !music.Initialize(base + "audio/musica")) std::printf("Aviso: sin musica.\n");

            const int warpEffect = backend.AddPostEffect("curvatura", gPsWarp, sizeof(gPsWarp), true);
            if (warpEffect < 0) std::printf("Aviso: %s\n", backend.LastError().c_str());
            const int reticleEffect = backend.AddPostEffect("reticula", gPsReticle, sizeof(gPsReticle));
            if (reticleEffect < 0) std::printf("Aviso: %s\n", backend.LastError().c_str());

            HudInput ui;
            engine.Commands().Add("modulo", "monta un modulo (atracada): modulo <ranura> <tipo>; sin nada, lista ranuras y tipos", [&](const CommandRegistry::Args& args) -> std::string {
                const ShipDesign& design = DesignOf(session.Ship());
                if (args.size() < 2) {
                    std::string list = "Tipos:";
                    for (int k = 0; k < static_cast<int>(ShipModuleKind::Count); ++k) list += " " + std::to_string(k) + "=" + ModuleSpec(static_cast<ShipModuleKind>(k)).name;
                    list += ". Ranuras:";
                    for (std::size_t i = 0; i < design.slots.size(); ++i)
                        list += " " + std::to_string(i) + "=" + PrettyName(design.slots[i].name) + (i < session.Ship().loadout.modules.size() && session.Ship().loadout.modules[i] != ShipModuleKind::None ? std::string(" [") + ModuleSpec(session.Ship().loadout.modules[i]).name + "]" : "");
                    return list;
                }
                const CommandResult done = session.Apply(Order(CommandType::InstallModule, std::atoi(args[1].c_str()), std::atoi(args[0].c_str())));
                return done ? "Hecho" : done.why;
            });
            engine.Commands().Add("mover", "mueve una bahia de drones de serie a otro hueco exterior (atracada): mover <de> <a>", [&](const CommandRegistry::Args& args) -> std::string {
                if (args.size() < 2) return "Uso: mover <ranura origen> <ranura destino>";
                const CommandResult done = session.Apply(Order(CommandType::MoveModule, std::atoi(args[0].c_str()), std::atoi(args[1].c_str())));
                return done ? "Hecho" : done.why;
            });
            engine.Commands().Add("plano", "fabrica el plano de un arma humana (atracada en la origami): plano <0.." + std::to_string(kBlueprintCount - 1) + ">; sin nada, lista los planos", [&](const CommandRegistry::Args& args) -> std::string {
                if (args.empty()) {
                    std::string list;
                    for (int id = 0; id < kBlueprintCount; ++id) list += std::to_string(id) + "=" + BlueprintName(id).substr(7) + (HasBlueprint(session.Ship().loadout, id) ? " [hecho]" : "") + (id + 1 < kBlueprintCount ? ", " : "");
                    return list;
                }
                const CommandResult done = session.Apply(Order(CommandType::Blueprint, std::atoi(args[0].c_str())));
                return done ? "Hecho" : done.why;
            });
            engine.Commands().Add("misiles", "fabrica misiles para una bahia (atracada): misiles <ranura> [cantidad]; sin cantidad, hasta llenarla", [&](const CommandRegistry::Args& args) -> std::string {
                if (args.empty()) return "Uso: misiles <ranura> [cantidad]";
                const CommandResult made = session.Apply(Order(CommandType::Missiles, std::atoi(args[0].c_str()), args.size() > 1 ? std::atoi(args[1].c_str()) : 0));
                return made ? std::to_string(made.count) + " fabricados" : made.why;
            });
            engine.Commands().Add("puntual", "monta puntos de defensa puntual (atracada): puntual <n>; sin nada, dice cuantos hay", [&](const CommandRegistry::Args& args) -> std::string {
                if (args.empty()) return std::to_string(session.Ship().loadout.pointDefense) + " de " + std::to_string(session.PointDefenseCapacity()) + " puntos";
                const CommandResult done = session.Apply(Order(CommandType::PointDefense, std::atoi(args[0].c_str())));
                return done ? "Hecho" : done.why;
            });
            engine.Commands().Add("impulsor","cambia el motor de impulso (atracada): impulsor <1.." + std::to_string(kImpulseEngineCount) + ">", [&](const CommandRegistry::Args& args) -> std::string {
                if (args.empty()) return std::string("Motor: ") + ImpulseEngine(session.Ship().loadout.engine).name;
                const CommandResult done = session.Apply(Order(CommandType::ImpulseEngine, std::atoi(args[0].c_str())));
                return done ? "Hecho" : done.why;
            });
            engine.Commands().Add("taller", "abre o cierra el taller de modulos (atracada)", [&](const CommandRegistry::Args&) -> std::string {
                ui.workshop = !ui.workshop && session.CanRefit();
                if (ui.workshop) ui.cursor = true;
                return ui.workshop ? "Taller abierto" : (session.CanRefit() ? "Taller cerrado" : "Hay que estar atracada en una estacion propia");
            });
            engine.Commands().Add("trayectoria", "muestra u oculta la linea de la ruta que lleva la nave, como en la rueda", [&](const CommandRegistry::Args&) -> std::string {
                ui.trajectory = !ui.trajectory;
                return ui.trajectory ? "Trayectoria visible" : "Trayectoria oculta";
            });
            engine.Commands().Add("radar", "alcance del radar: radar <0.." + std::to_string(kRadarRangeCount - 1) + ">", [&](const CommandRegistry::Args& args) -> std::string {
                if (!args.empty()) ui.radarRange = std::clamp(std::atoi(args[0].c_str()), 0, kRadarRangeCount - 1);
                return std::to_string(ui.radarRange);
            });
            engine.Commands().Add("dano", "golpea una zona del casco como un impacto sin escudos: dano <zona 0.." + std::to_string(kHullZoneCount - 1) + "> <casco> [x y z de donde llega]; sin nada, lista las zonas", [&](const CommandRegistry::Args& args) -> std::string {
                if (args.size() < 2) {
                    std::string list;
                    for (int z = 0; z < kHullZoneCount; ++z)
                        list += std::to_string(z) + " " + ZoneInfo(z).name + " " + std::to_string(static_cast<int>(session.Ship().zones[static_cast<std::size_t>(z)] * 100.0)) + "%" + (z + 1 < kHullZoneCount ? ", " : "");
                    return list;
                }
                const int zone = std::atoi(args[0].c_str());
                if (zone < 0 || zone >= kHullZoneCount) return "Zona desconocida";
                // Como un impacto sin escudos: llega desde fuera de la zona (o desde x y z, en el modelo).
                Vec3d from = ZoneInfo(zone).center;
                if (args.size() >= 5) from = {std::atof(args[2].c_str()), std::atof(args[3].c_str()), std::atof(args[4].c_str())};
                if (Length(from) < 1.0) from = {0, -1, 0};
                from = Normalize(from);
                authority.DamageZone(zone, std::atof(args[1].c_str()), &from);
                return std::string(ZoneInfo(zone).name) + ": " + std::to_string(static_cast<int>(session.Ship().zones[static_cast<std::size_t>(zone)] * 100.0)) + "%";
            });
            engine.Commands().Add("disparo", "proyectil sin escudos que sigue su trayectoria: disparo <dx dy dz> <px py pz> [casco]; llega desde d y pasa por p (m, en el modelo)", [&](const CommandRegistry::Args& args) -> std::string {
                if (args.size() < 6) return "Uso: disparo dx dy dz px py pz [casco]. Ej.: disparo 0 0 1 -150 0 -380 60 (de frente, a la gondola de babor)";
                const Vec3d d = Normalize(Vec3d{std::atof(args[0].c_str()), std::atof(args[1].c_str()), std::atof(args[2].c_str())} + Vec3d{0, 0, 1e-9});
                const Vec3d p{std::atof(args[3].c_str()), std::atof(args[4].c_str()), std::atof(args[5].c_str())};
                const double amount = args.size() >= 7 ? std::atof(args[6].c_str()) : 40.0;
                const int zone = authority.ShootHull(p + d * 2000.0, p - d * 2000.0, amount);
                return std::string("Da en: ") + ZoneInfo(zone).name;
            });
            // El alienigena mas cercano: el objetivo si es uno, y si no el que este mas cerca de la nave.
            const auto nearestAlien = [&]() -> Anomaly* {
                Anomaly* best = nullptr;
                double closest = 1e300;
                for (Anomaly& a : authority.Anomalies()) {
                    if (a.hull <= 0.0 || !ZonesOf(a)) continue;
                    if (target.kind == TargetRef::Kind::Anomaly && target.index == a.id) return &a;
                    const double d = Length(session.AnomalyPosition(a) - session.Ship().position);
                    if (d < closest) {
                        closest = d;
                        best = &a;
                    }
                }
                return best;
            };
            engine.Commands().Add("danar_enemigo", "golpe del jugador, sin escudos, en una zona del alienigena mas cercano: danar_enemigo <zona> <% de su casco>; sin nada, lista sus zonas", [&](const CommandRegistry::Args& args) -> std::string {
                Anomaly* a = nearestAlien();
                if (!a) return engine.Commands().Fail("No hay ningun alienigena con zonas cerca. Prueba: aparecer hostil 3");
                const ZoneLayout* layout = ZonesOf(*a);
                if (args.size() < 2) {
                    std::string list = a->name + ":";
                    for (int z = 0; z < kHullZoneCount; ++z)
                        if (ZonePresent(*layout, z)) list += " " + std::to_string(z) + " " + ZoneLabel(layout, z) + " " + std::to_string(static_cast<int>(a->zones[static_cast<std::size_t>(z)] * 100.0)) + "%";
                    return list;
                }
                const int zone = std::atoi(args[0].c_str());
                if (zone < 0 || zone >= kHullZoneCount) return engine.Commands().Fail("Zona desconocida");
                const int id = a->id;
                authority.DamageAnomalyZone(id, zone, a->maxHull * std::atof(args[1].c_str()) / 100.0);
                const Anomaly* after = nullptr;
                for (const Anomaly& b : authority.Anomalies())
                    if (b.id == id) after = &b;
                if (!after || after->hull <= 0.0) return "Destruida";
                return ZoneLabel(ZonesOf(*after), zone) + ": " + std::to_string(static_cast<int>(after->zones[static_cast<std::size_t>(zone)] * 100.0)) + "%, casco " + std::to_string(static_cast<int>(after->hull / after->maxHull * 100.0)) + "%" + (after->disabled ? ", apagada" : "");
            });
            engine.Commands().Add("interfaz", "cambia la interfaz: interfaz minimalista|experta [tamano 100..150]", [&](const CommandRegistry::Args& args) -> std::string {
                if (args.empty()) return ui.settings.Minimal() ? "Minimalista" : "Experta";
                if (args[0] == "minimalista") ui.settings.uiStyle = UiStyle::Minimal;
                else if (args[0] == "experta" || args[0] == "experto") ui.settings.uiStyle = UiStyle::Expert;
                else return "Uso: interfaz minimalista|experta [tamano]";
                if (args.size() >= 2) ui.settings.uiScale = std::clamp(std::atoi(args[1].c_str()), kUiScales[0], kUiScales[kUiScaleCount - 1]);
                if (!settingsPath.empty()) SaveSettings(settingsPath, ui.settings);
                return ui.settings.Minimal() ? "Interfaz minimalista" : "Interfaz experta";
            });
            engine.Commands().Add("plegar", "pliega o despliega una ventana: plegar <0.." + std::to_string(static_cast<int>(HudPanel::Count) - 1) + ">", [&](const CommandRegistry::Args& args) -> std::string {
                if (args.empty()) return "Uso: plegar <ventana>. 0 nave, 1 bodega, 2 sensores, 3 objetivo, 4 radar, 5 estructura, 6 soles, 7 nave (mín.), 8 señales (mín.), 9 objetivo (mín.), 10 detalles (mín.), 11 capitán, 12 capitán (mín.)";
                const int p = std::atoi(args[0].c_str());
                if (p < 0 || p >= static_cast<int>(HudPanel::Count)) return "Ventana desconocida";
                TogglePanel(ui.settings, static_cast<HudPanel>(p));
                return (ui.settings.folded >> p) & 1u ? "Plegada" : "Desplegada";
            });
            ui.screen = options.mode >= 0 ? HudScreen::Playing : HudScreen::Menu;
            if (options.mode >= 0) authority.SetMode(static_cast<GameModeId>(options.mode));
            ui.console = &console;
            if (saved) ui.savedGame = SaveSummary(*saved);
            ui.saveProblem = saveProblem;
            ui.analysis = options.analysis;
            bool playing = ui.screen == HudScreen::Playing;
            if (options.noTutorial) authority.Conversation().Stop();
            bool cursor = ui.screen == HudScreen::Menu || options.cursor;
            ui.wheel = options.wheel;
            ui.atlas.open = options.atlas;
            ui.atlas.astro = options.atlasAstro;
            ui.atlas.table = options.atlasTable;
            if (options.atlas) ui.atlas.selected = TargetRef{Kind::Star, 0, 0};

            session.Step(1.0 / 60.0, {});
            // En loopback ese paso lo da la replica, que no simula: el servidor da el suyo, para que los
            // comandos de arranque encuentren el sistema cargado igual que sin red.
            if (host) {
                authority.Step(1.0 / 60.0, {});
                host->SendSnapshots();
                client->Update();
            }
            // Con --load los comandos corren despues de cargar la partida: si no, la carga los pisaria.
            const auto runCommands = [&] {
                for (const std::string& line : options.commands) std::printf("> %s\n%s\n", line.c_str(), engine.Commands().Execute(line).c_str());
                if (options.atlas && target.kind != Kind::None) {
                    ui.atlas.selected = target;  // para ver un astro concreto desde la linea de ordenes
                    ui.atlas.system = target.system;
                }
            };

            // La configuracion: cada calidad cambia la resolucion de la escena, el bloom, el grano
            // y el detalle de las superficies. Se parte de lo que el motor trae de serie.
            if (!settingsPath.empty()) ui.settings = LoadSettings(settingsPath);
            if (options.quality >= 0 && options.quality < static_cast<int>(GraphicsQuality::Count)) {
                ui.settings.quality = static_cast<GraphicsQuality>(options.quality);
                const int sheen = ui.settings.graphics.furSheen;  // es de gusto: ninguna calidad lo cambia
                ui.settings.graphics = OptionsOf(ui.settings.quality);
                ui.settings.graphics.furSheen = sheen;
            }
            if (options.destruction >= 0) ui.settings.graphics.destruction = std::clamp(options.destruction, 0, kDestructionLevels - 1);
            if (options.ui == 0) ui.settings.uiStyle = UiStyle::Minimal;
            else if (options.ui == 1) ui.settings.uiStyle = UiStyle::Expert;
            if (options.uiScale > 0) ui.settings.uiScale = std::clamp(options.uiScale, kUiScales[0], kUiScales[kUiScaleCount - 1]);
            ui.settings.look = playerLook;  // con --look, el de la linea de ordenes
            ui.page = static_cast<MenuPage>(std::clamp(options.page, 0, static_cast<int>(MenuPage::Avatar)));
            // La primera vez se elige la interfaz antes que nada.
            if (ui.screen == HudScreen::Menu && ui.settings.uiStyle == UiStyle::Unset && ui.page == MenuPage::Main) ui.page = MenuPage::Interface;
            const PostSettings basePost = engine.Post();
            const LodSettings baseLod = engine.Lod();
            const auto applySettings = [&] {
                // Cada opcion por separado (la pestaña de graficos); una calidad solo las rellena.
                const GraphicsOptions& g = ui.settings.graphics;
                // Los astros ya no tienen configuracion propia ni calidad baja: se dibujan siempre con el perfil
                // de superficies mas alto (g.surfaces ya no cuenta). El resto de opciones graficas siguen igual.
                const QualityProfile& surfaces = Profile(GraphicsQuality::Ultra);
                backend.SetRenderScale(static_cast<float>(g.renderScale) / 100.0f);
                backend.SetShadows(g.shadows);
                // Reflejos del entorno: de Media para arriba. EPS_SIN_ENTORNO los apaga para comparar en pruebas.
                backend.SetEnvironment(g.lighting >= 1 && !std::getenv("EPS_SIN_ENTORNO"));
                backend.SetTaa(g.taa && !std::getenv("EPS_SIN_TAA"));
                backend.SetAmbientOcclusion(g.ambientOcclusion && !std::getenv("EPS_SIN_AO"));
                SetAvatarFurQuality(g.fur == 1 ? FurQuality::Detailed : FurQuality::Textured);
                SetAvatarFurSheen(kFurSheens[std::clamp(g.furSheen, 0, 2)]);
                SetAvatarFurGroomed(ui.settings.furGroomed);
                // El pelaje de textura son capas: solo con el pelaje semirrealista.
                SetAvatarFurTextured(g.fur == 1);  // los tres estilos llevan las capas de textura
                SetAvatarFurLocks(ui.settings.furStyle == 0);
                SetAvatarFurOutline(ui.settings.furStyle == 2 ? 1 : 0);
                backend.SetPlanetBake(kPlanetBakeWidths[std::clamp(g.planetBake, 0, 3)], static_cast<float>(kBakeDistances[std::clamp(g.bakeDistance, 0, 3)]));
                engine.Post().bloom = basePost.bloom && g.bloom;
                engine.Post().grain = g.film ? basePost.grain : 0.0f;
                engine.Post().aberration = g.film ? basePost.aberration : 0.0f;
                engine.Lod().maxOctaves = surfaces.maxOctaves;
                engine.Post().detail = std::clamp(g.lighting, 0, 3);  // la luz de los shaders: 3 = ultra
                engine.Lod().detailBias = baseLod.detailBias + surfaces.detailBias;
                engine.Lod().sphereMinPixels = surfaces.sphereMinPixels;
                layer.SetHullDetail(std::clamp(g.hullDamage, 0, 3));
                layer.SetSurfaceDetail(g.lighting >= 2);  // metal y pintura con textura: Alta y Ultra
                layer.SetLiveScreens(g.lighting >= 3);    // las pantallas del puente, animadas: Ultra
                layer.SetDestruction(std::clamp(g.destruction, 0, kDestructionLevels - 1));
                // Sin camaras, los monitores del puente se quedan apagados y no se dibuja ninguna vista.
                layer.SetLiveTextures(backend.HudTexture(), g.shipCameras ? cameraFeeds : std::array<TextureId, 3>{kNoTexture, kNoTexture, kNoTexture});
                backend.SetVsync(options.vsync && ui.settings.vsync);
                if (options.frames == 0) SDL_SetWindowFullscreen(window, ui.settings.fullscreen);
                sounds.SetVolume(static_cast<float>(ui.settings.uiVolume) / 100.0f);
                music.SetVolume(static_cast<float>(ui.settings.musicVolume) / 100.0f);
            };
            const auto storeSettings = [&] {
                applySettings();
                if (!settingsPath.empty() && !SaveSettings(settingsPath, ui.settings)) std::printf("Aviso: no se pudo guardar la configuracion\n");
            };
            applySettings();
            // Un aspecto nuevo: se guarda en ajustes.txt y se le dice al servidor, que lo reparte a todos.
            // Sin cliente (--direct) la sesion es la de verdad y se cambia en ella.
            const auto applyLook = [&](const AvatarLook& look) {
                ui.settings.look = Sanitized(look);
                storeSettings();
                session.SetLook(session.FocusPlayer(), ui.settings.look);  // se ve ya, sin esperar a la instantanea
                if (client) client->SendLook(ui.settings.look);
                else authority.SetLook(authority.FocusPlayer(), ui.settings.look);
            };
            // El editor de tarjetas de pelo (FurCards.h). El rayo de un pixel de la vista del editor, en el espacio del modelo.
            const auto cardRay = [&](float px, float py, Vec3f& origin, Vec3f& direction) {
                const auto back = pickTurn.Conjugate().ToMatrix();
                const float half = 0.5f * static_cast<float>(kAvatarViewPx);
                direction = back.TransformDirection(Normalize(Vec3f{(px - half) / pickFocal, (py - half) / pickFocal, 1.0f}));
                origin = back.TransformDirection(pickFeet * -1.0f);
            };
            // Un clic en la vista (u, v de 0 a 1): elige la tarjeta que haya cerca o, en la piel, pone una.
            const auto cardClick = [&](float u, float v) -> std::string {
                FurCardEditor& ed = FurCardEdit();
                int near = 0;
                float nearDistance = 0.03f * 0.03f;
                for (const AvatarMarker& m : ui.avatarMarkers) {
                    const float d2 = (m.x - u) * (m.x - u) + (m.y - v) * (m.y - v);
                    if (d2 < nearDistance) nearDistance = d2, near = m.id;
                }
                if (near) {
                    ed.selected = near;
                    cardDragging = near;  // si el boton sigue pulsado, la mueve (FurCardField::Drag)
                    return ed.selected ? "Tarjeta " + std::to_string(near) + " elegida" : "Ninguna tarjeta elegida";
                }
                Vec3f origin, direction, at, normal;
                cardRay(u * static_cast<float>(kAvatarViewPx), v * static_cast<float>(kAvatarViewPx), origin, direction);
                if (!PickFurSkin(origin, direction, at, normal)) return "Ahí no hay piel";
                FurCard card = ed.brush;
                card.position = at;
                ed.selected = AddFurCard(card, ed.symmetry);
                return "Tarjeta " + std::to_string(ed.selected) + " puesta";
            };
            // Lo que hace cada boton o barra de la pagina TARJETAS (GameHud.h, FurCardField).
            const auto cardAction = [&](FurCardField field, int value) -> std::string {
                FurCardEditor& ed = FurCardEdit();
                switch (field) {
                    case FurCardField::Symmetry: ed.symmetry = value != 0; return ed.symmetry ? "Simetría activada" : "Sin simetría";
                    case FurCardField::Markers: ed.markers = value != 0; return ed.markers ? "Puntos a la vista" : "Puntos ocultos";
                    case FurCardField::Remove: return RemoveFurCard(ed.selected, ed.symmetry) ? "Tarjeta quitada" : "No hay ninguna elegida";
                    case FurCardField::Clear: ClearFurCards(); return "Tarjetas quitadas";
                    case FurCardField::Click: return cardClick(static_cast<float>(value / 1001) / 1000.0f, static_cast<float>(value % 1001) / 1000.0f);
                    case FurCardField::Deselect: ed.selected = 0; return "Ninguna tarjeta elegida";
                    case FurCardField::Panel: ed.panel = value != 0 ? 1 : 0; return ed.panel ? "Barras de curvas" : "Barras de medidas";
                    case FurCardField::Copy:
                    case FurCardField::Paste: {
                        const FurCard* chosen = FindFurCard(ed.selected);
                        if (!chosen) return "No hay ninguna elegida";
                        if (field == FurCardField::Copy) {
                            ed.brush = *chosen;
                            ed.brush.id = ed.brush.twin = 0;
                            return "Valores copiados";
                        }
                        FurCard c = ed.brush;  // los valores de la plantilla, en el sitio de la elegida
                        c.position = chosen->position;
                        EditFurCard(ed.selected, c, ed.symmetry);
                        return "Valores pegados";
                    }
                    case FurCardField::Drag: {
                        // Mueve la tarjeta elegida a la piel que haya bajo el raton (su gemela, si hay simetria, la sigue).
                        const FurCard* moving = cardDragging ? FindFurCard(cardDragging) : nullptr;
                        if (!moving) return "";
                        const float u = static_cast<float>(value / 1001) / 1000.0f, v = static_cast<float>(value % 1001) / 1000.0f;
                        Vec3f origin, direction, at, normal;
                        cardRay(u * static_cast<float>(kAvatarViewPx), v * static_cast<float>(kAvatarViewPx), origin, direction);
                        if (!PickFurSkin(origin, direction, at, normal)) return "";
                        FurCard c = *moving;
                        c.position = at;
                        EditFurCard(cardDragging, c, ed.symmetry);
                        return "Tarjeta movida";
                    }
                    case FurCardField::View:
                        switch (value) {
                            case 0: ed.viewYaw += 15.0f; break;
                            case 1: ed.viewYaw -= 15.0f; break;
                            case 2: ed.viewZoom = std::min(ed.viewZoom * 1.25f, 12.0f); break;
                            case 3: ed.viewZoom = std::max(ed.viewZoom / 1.25f, 0.9f); break;
                            case 4: ed.viewFocus = std::min(ed.viewFocus + 0.03f, 1.0f); break;
                            case 5: ed.viewFocus = std::max(ed.viewFocus - 0.03f, 0.05f); break;
                            default: ed.viewYaw = 25.0f, ed.viewZoom = 3.2f, ed.viewFocus = 0.90f; break;
                        }
                        return "Vista: giro " + std::to_string(static_cast<int>(std::lround(ed.viewYaw))) + "°, zoom " + std::to_string(ed.viewZoom).substr(0, 4);
                    default: break;
                }
                // Las barras: cambian la elegida (y con ella, la plantilla de las siguientes).
                const FurCard* chosen = FindFurCard(ed.selected);
                FurCard c = chosen ? *chosen : ed.brush;
                const float v = static_cast<float>(value);
                switch (field) {
                    case FurCardField::Length: c.length = v / 1000.0f; break;
                    case FurCardField::Width: c.width = v / 1000.0f; break;
                    case FurCardField::Opacity: c.opacity = v / 100.0f; break;
                    case FurCardField::Yaw: c.yaw = v; break;
                    case FurCardField::Lift: c.lift = v / 100.0f; break;
                    case FurCardField::Sag: c.sag = v / 100.0f; break;
                    case FurCardField::Bulge: c.bulge = v / 100.0f; break;
                    case FurCardField::Variant: c.variant = value; break;
                    case FurCardField::Curl: c.curl = v / 100.0f; break;
                    case FurCardField::Wave: c.wave = v / 100.0f; break;
                    case FurCardField::Twist: c.twist = v / 100.0f; break;
                    case FurCardField::Flick: c.flick = v / 100.0f; break;
                    case FurCardField::Taper: c.taper = v / 100.0f; break;
                    case FurCardField::Style: c.style = value, c.variant = 0; break;
                    case FurCardField::Preset:
                        ed.preset = ((value % kFurCardPresets) + kFurCardPresets) % kFurCardPresets;
                        ApplyFurCardPreset(c, ed.preset);
                        c.style = 1;
                        break;
                    default: return "";
                }
                ed.brush = c;
                ed.brush.id = ed.brush.twin = 0;
                if (chosen) EditFurCard(ed.selected, c, ed.symmetry);
                return "Tarjeta cambiada";
            };
            engine.Commands().Add("tarjeta",
                                  "tarjetas de pelo (editor, pestaña PELO Y MARCAS > TARJETAS): tarjeta [poner x y z [giro largo_mm ancho_mm opac% sep% caida% abomb%] | tocar u v | elegir id | cambiar campo valor | quitar | limpiar | "
                                  "simetria si/no | puntos si/no | vista giro zoom altura | guardar [ruta] | cargar [ruta] | lista]; campos: largo ancho opacidad giro separacion caida abombado variante",
                                  [&](const CommandRegistry::Args& args) -> std::string {
                FurCardEditor& ed = FurCardEdit();
                const auto num = [&](std::size_t k, float fallback) { return args.size() > k ? static_cast<float>(std::atof(args[k].c_str())) : fallback; };
                if (args.empty() || args[0] == "lista") {
                    std::string text = std::to_string(FurCards().size()) + " tarjetas, simetría " + (ed.symmetry ? "sí" : "no") + ", elegida " + std::to_string(ed.selected);
                    for (const FurCard& c : FurCards()) {
                        char line[360];
                        std::snprintf(line, sizeof(line),
                                      "\n  %d (gemela %d) en %.3f %.3f %.3f: giro %.0f°, largo %.0f mm, ancho %.0f mm, opacidad %.0f %%, separación %.0f %%, caída %.0f %%, abombado %.0f %%, variante %d, "
                                      "curva %+.0f, S %+.0f, torsión %+.0f, punta %.0f %%, afinado %.0f %%, imagen %s",
                                      c.id, c.twin, c.position.x, c.position.y, c.position.z, c.yaw, c.length * 1000.0f, c.width * 1000.0f, c.opacity * 100.0f, c.lift * 100.0f, c.sag * 100.0f,
                                      c.bulge * 100.0f, c.variant, c.curl * 100.0f, c.wave * 100.0f, c.twist * 100.0f, c.flick * 100.0f, c.taper * 100.0f, c.style ? "detallada" : "mechones");
                        text += line;
                    }
                    for (const AvatarMarker& m : ui.avatarMarkers) text += "\n  punto " + std::to_string(m.id) + " en la vista: u " + std::to_string(m.x).substr(0, 5) + " v " + std::to_string(m.y).substr(0, 5);
                    return text;
                }
                if (args[0] == "poner" && args.size() >= 4) {
                    FurCard c = ed.brush;
                    c.position = {num(1, 0.0f), num(2, 0.0f), num(3, 0.0f)};
                    if (args.size() > 4) c.yaw = num(4, c.yaw);
                    if (args.size() > 5) c.length = num(5, 60.0f) / 1000.0f;
                    if (args.size() > 6) c.width = num(6, 30.0f) / 1000.0f;
                    if (args.size() > 7) c.opacity = num(7, 100.0f) / 100.0f;
                    if (args.size() > 8) c.lift = num(8, 45.0f) / 100.0f;
                    if (args.size() > 9) c.sag = num(9, 35.0f) / 100.0f;
                    if (args.size() > 10) c.bulge = num(10, 50.0f) / 100.0f;
                    ed.selected = AddFurCard(c, ed.symmetry);
                    return "Tarjeta " + std::to_string(ed.selected) + " puesta";
                }
                if (args[0] == "tocar" && args.size() >= 3) return cardClick(num(1, 0.5f), num(2, 0.5f));
                if (args[0] == "mover" && args.size() >= 3) {  // pruebas: mover u v: arrastra la elegida a ese punto de la vista
                    cardDragging = ed.selected;
                    const std::string done = cardAction(FurCardField::Drag, static_cast<int>(std::lround(num(1, 0.5f) * 1000.0f)) * 1001 + static_cast<int>(std::lround(num(2, 0.5f) * 1000.0f)));
                    cardDragging = 0;
                    return done.empty() ? "No se pudo mover" : done;
                }
                if (args[0] == "elegir") {
                    ed.selected = FindFurCard(static_cast<int>(num(1, 0.0f))) ? static_cast<int>(num(1, 0.0f)) : 0;
                    return "Elegida: " + std::to_string(ed.selected);
                }
                if (args[0] == "cambiar" && args.size() >= 3) {
                    static const std::pair<const char*, FurCardField> kFields[] = {{"largo", FurCardField::Length},   {"ancho", FurCardField::Width}, {"opacidad", FurCardField::Opacity},
                                                                                    {"giro", FurCardField::Yaw},       {"separacion", FurCardField::Lift}, {"caida", FurCardField::Sag},
                                                                                    {"abombado", FurCardField::Bulge}, {"variante", FurCardField::Variant},
                                                                                    {"curva", FurCardField::Curl},     {"ese", FurCardField::Wave},        {"torsion", FurCardField::Twist},
                                                                                    {"punta", FurCardField::Flick},    {"afinado", FurCardField::Taper},   {"imagen", FurCardField::Style}};
                    for (const auto& [name, field] : kFields)
                        if (args[1] == name) return cardAction(field, static_cast<int>(std::lround(num(2, 0.0f))));
                    return "Campo desconocido";
                }
                if (args[0] == "forma" && args.size() >= 2) {  // forma <0-5 | nombre>: mejilla, pluma, flequillo, rizo, erizada, recto
                    int preset = std::atoi(args[1].c_str());
                    for (int k = 0; k < kFurCardPresets; ++k) {
                        std::string name = FurCardPresetName(k);
                        for (char& ch : name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                        if (name.find(args[1]) != std::string::npos) preset = k;
                    }
                    cardAction(FurCardField::Preset, preset);
                    return std::string("Forma: ") + FurCardPresetName(ed.preset);
                }
                if (args[0] == "copiar") return cardAction(FurCardField::Copy, 0);
                if (args[0] == "pegar") return cardAction(FurCardField::Paste, 0);
                if (args[0] == "quitar") return cardAction(FurCardField::Remove, 0);
                if (args[0] == "limpiar") return cardAction(FurCardField::Clear, 0);
                if (args[0] == "simetria") return cardAction(FurCardField::Symmetry, args.size() > 1 && args[1] == "no" ? 0 : 1);
                if (args[0] == "puntos") return cardAction(FurCardField::Markers, args.size() > 1 && args[1] == "no" ? 0 : 1);
                if (args[0] == "vista") {
                    ed.viewYaw = num(1, ed.viewYaw), ed.viewZoom = std::clamp(num(2, ed.viewZoom), 0.9f, 12.0f), ed.viewFocus = std::clamp(num(3, ed.viewFocus), 0.05f, 1.0f);
                    return "Vista cambiada";
                }
                if (args[0] == "guardar" || args[0] == "cargar") {
                    const std::string where = args.size() > 1 ? args[1] : cardsFile;
                    if (where.empty()) return "Sin ruta: dímela (tarjeta guardar archivo.txt)";
                    const bool done = args[0] == "guardar" ? SaveFurCards(where) : LoadFurCards(where);
                    return done ? (args[0] == "guardar" ? "Guardadas en " : "Cargadas de ") + where : "No se pudo con " + where;
                }
                return "Uso: tarjeta [poner | tocar | elegir | cambiar | quitar | limpiar | simetria | puntos | vista | guardar | cargar | lista]";
            });
            engine.Commands().Add("imagenmechon", "pruebas: imagenmechon <archivo.png> [tiras]: guarda la imagen de los mechones detallados (o la de mechones y tiras) para verla", [&](const CommandRegistry::Args& args) -> std::string {
                if (args.empty()) return "Uso: imagenmechon archivo.png [tiras]";
                const bool cards = args.size() > 1 && args[1] == "tiras";
                std::vector<std::uint8_t> image = cards ? MakeFurCardImage() : MakeFurLockImage();
                const int side = cards ? kFurCardImageSize : kFurLockImageSize;
                // Sobre gris medio, con el color ya multiplicado: como se veria encima de un pelaje.
                for (std::size_t i = 0; i < image.size(); i += 4) {
                    const float a = image[i + 3] / 255.0f;
                    for (int c = 0; c < 3; ++c)
                        image[i + c] = static_cast<std::uint8_t>(std::clamp(image[i + c] * kFurCardImageScale * 0.75f * a + 40.0f * (1.0f - a), 0.0f, 255.0f));
                    image[i + 3] = 255;
                }
                SDL_Surface* surface = SDL_CreateSurfaceFrom(side, side, SDL_PIXELFORMAT_RGBA32, image.data(), side * 4);
                const bool done = surface && SDL_SavePNG(surface, args[0].c_str());
                if (surface) SDL_DestroySurface(surface);
                return done ? "Guardada en " + args[0] : std::string("No se pudo: ") + SDL_GetError();
            });
            engine.Commands().Add("aspecto", "tu aspecto a pie: aspecto [azar | <212 cifras hex>]", [&](const CommandRegistry::Args& args) -> std::string {
                if (args.empty()) return "Aspecto: " + EncodeLook(ui.settings.look);
                AvatarLook look;
                if (args[0] == "azar") look = RandomLook(static_cast<std::uint32_t>(Clock::now().time_since_epoch().count()));
                else if (!DecodeLook(args[0], look)) return "No es un aspecto: hacen falta 212 cifras hexadecimales (o las de antes).";
                applyLook(look);
                return "Aspecto: " + EncodeLook(ui.settings.look);
            });
            engine.Commands().Add("postura", "pruebas: postura <rodillas | sentado | agachado | zancada | cadera | brazos | codos | cintura | cabeza | no> [grados]: posa al tripulante del editor", [&](const CommandRegistry::Args& args) -> std::string {
                avatarPosture = args.empty() || args[0] == "no" ? "" : args[0];
                avatarPostureDegrees = args.size() > 1 ? static_cast<float>(std::atof(args[1].c_str())) : 0.0f;
                return avatarPosture.empty() ? "Postura: de pie" : "Postura: " + avatarPosture;
            });
            engine.Commands().Add("raza", "raza de tu aspecto: raza <0-12> [genero 0-100] [ropa 0-6] (0 humana; las demas, en el orden del editor)", [&](const CommandRegistry::Args& args) -> std::string {
                AvatarLook look = ui.settings.look;
                if (!args.empty()) look.race = static_cast<AvatarRace>(std::clamp(std::atoi(args[0].c_str()), 0, static_cast<int>(AvatarRace::Count) - 1));
                if (args.size() > 1) look.gender = static_cast<std::uint8_t>(std::clamp(std::atoi(args[1].c_str()), 0, 100));
                if (args.size() > 2) look.outfit = static_cast<AvatarOutfit>(std::clamp(std::atoi(args[2].c_str()), 0, static_cast<int>(AvatarOutfit::Count) - 1));
                applyLook(look);
                return std::string("Raza: ") + Name(look.race);
            });

            engine.Commands().Add("tripulante", "editor de aspecto: tripulante <pestaña 0-4> [0 holograma | 1 puente | 2 planeta] [apartado del cuerpo 0-3]", [&](const CommandRegistry::Args& args) -> std::string {
                if (!args.empty()) ui.avatarTab = static_cast<AvatarTab>(std::clamp(std::atoi(args[0].c_str()), 0, static_cast<int>(AvatarTab::Count) - 1));
                if (args.size() > 1) {
                    const auto scene = static_cast<AvatarScene>(std::clamp(std::atoi(args[1].c_str()), 0, static_cast<int>(AvatarScene::Count) - 1));
                    if (scene == AvatarScene::PlanetStorm && !kPlanetSceneReady) return "La tormenta en un planeta llegará cuando se puedan pisar planetas.";
                    ui.avatarScene = scene;
                }
                // El tercer dato es el apartado del cuerpo, o la pagina del pelo (0 estilo, 1 mechones); el cuarto, el mechon.
                if (args.size() > 2 && ui.avatarTab == AvatarTab::Hair) ui.avatarHairPage = static_cast<AvatarHairPage>(std::clamp(std::atoi(args[2].c_str()), 0, static_cast<int>(AvatarHairPage::Count) - 1));
                else if (args.size() > 2) ui.avatarPart = static_cast<AvatarPart>(std::clamp(std::atoi(args[2].c_str()), 0, static_cast<int>(AvatarPart::Count) - 1));
                if (args.size() > 3) ui.avatarLock = std::clamp(std::atoi(args[3].c_str()), 0, kHairLocks - 1);
                return "Editor: pestaña " + std::to_string(static_cast<int>(ui.avatarTab)) + ", escenario " + std::to_string(static_cast<int>(ui.avatarScene));
            });
            engine.Commands().Add("sinropa", "prueba de la censura: los tripulantes sin ropa, siempre censurados (desenfoque o, con pelaje, pelo tupido): sinropa [si|no] [giro fijo de la figura del editor en grados, 0 de frente]", [&](const CommandRegistry::Args& args) -> std::string {
                if (!args.empty() && args[0] != "si" && args[0] != "no") return engine.Commands().Fail("Uso: sinropa [si|no] [grados]");
                SetAvatarBareTest(args.empty() ? !AvatarBareTest() : args[0] == "si");
                if (args.size() > 1) avatarTurn = static_cast<float>(std::atof(args[1].c_str()) * kPi / 180.0);
                else avatarTurn.reset();
                return AvatarBareTest() ? "Tripulantes sin ropa" : "Tripulantes vestidos";
            });
            engine.Commands().Add("muestrapelo", "pruebas: muestrapelo [no | <giro> <inclinacion>]: en la vista del editor, un cuadrado plano de pelaje de tu aspecto con zonas largas y cortas (grados; 0 0, de frente)", [&](const CommandRegistry::Args& args) -> std::string {
                if (!args.empty() && args[0] == "no") {
                    furSwatch = false;
                    return "Muestra de pelaje quitada";
                }
                furSwatch = true;
                swatchYaw = args.size() > 0 ? static_cast<float>(std::atof(args[0].c_str()) * kPi / 180.0) : 0.0f;
                swatchPitch = args.size() > 1 ? static_cast<float>(std::atof(args[1].c_str()) * kPi / 180.0) : 0.0f;
                return "Muestra de pelaje: cuadrado plano con lomas de pelo largo (hasta 6 cm) sobre fondo corto";
            });
            engine.Commands().Add("enfoque","pruebas: enfoque <aumento> <altura en m>: acerca la vista del editor de aspecto (enfoque 1 0: como siempre)", [&](const CommandRegistry::Args& args) -> std::string {
                if (args.size() > 1) avatarZoom = std::max(0.1f, static_cast<float>(std::atof(args[0].c_str()))), avatarFocus = static_cast<float>(std::atof(args[1].c_str()));
                return "Enfoque";
            });
            engine.Commands().Add("parpadeo", "pruebas: parpadeo <0-1 | no>: deja los parpados de todos asi (0 abiertos, 1 cerrados); no, parpadean solos", [&](const CommandRegistry::Args& args) -> std::string {
                const bool fixed = !args.empty() && args[0] != "no";
                ForceBlink(fixed ? std::clamp(static_cast<float>(std::atof(args[0].c_str())), 0.0f, 1.0f) : -1.0f);
                return fixed ? "Parpados fijos" : "Parpadeo normal";
            });
            engine.Commands().Add("mirada", "pruebas: mirada <grados a los lados> <grados arriba> | camara | no: fija la mirada del ojo vivo de todos (+ hacia +X de la malla); camara, a quien mira; no, sola", [&](const CommandRegistry::Args& args) -> std::string {
                constexpr float kDeg = 0.0174533f;
                if (args.empty() || args[0] == "no") {
                    ForceGaze(true, false, 0.0f, 0.0f);
                    return "Mirada sola";
                }
                if (args[0] == "camara") {
                    ForceGaze(false, true, 0.0f, 0.0f);
                    return "Mirada a la camara";
                }
                const float yaw = static_cast<float>(std::atof(args[0].c_str())), pitch = args.size() > 1 ? static_cast<float>(std::atof(args[1].c_str())) : 0.0f;
                ForceGaze(false, false, std::clamp(yaw, -40.0f, 40.0f) * kDeg, std::clamp(pitch, -30.0f, 30.0f) * kDeg);
                return "Mirada fija";
            });
            engine.Commands().Add("pupila", "pruebas: pupila <0-1 | no>: fija la pupila del ojo vivo de todos (0 cerrada, 1 abierta); no, la pone la luz", [&](const CommandRegistry::Args& args) -> std::string {
                const bool fixed = !args.empty() && args[0] != "no";
                ForcePupil(fixed ? std::clamp(static_cast<float>(std::atof(args[0].c_str())), 0.0f, 1.0f) : -1.0f);
                return fixed ? "Pupila fija" : "Pupila con la luz";
            });
            engine.Commands().Add("humedad", "pelaje de los hibridos: humedad <0-1> [ya] (0 seco, 1 empapado; llega poco a poco, o de golpe con ya)", [&](const CommandRegistry::Args& args) -> std::string {
                if (!args.empty()) SetAvatarWetness(static_cast<float>(std::atof(args[0].c_str())), args.size() > 1 && args[1] == "ya");
                return "Humedad del pelaje: " + std::to_string(static_cast<int>(std::lround(AvatarWetnessTarget() * 100.0f))) + " %";
            });
            engine.Commands().Add("brillopelo", "brillo del pelaje de los hibridos (opcion de graficos): brillopelo <0 mate | 1 satinado | 2 brillante>", [&](const CommandRegistry::Args& args) -> std::string {
                if (!args.empty()) {
                    ui.settings.graphics.furSheen = std::clamp(std::atoi(args[0].c_str()), 0, 2);
                    storeSettings();
                }
                static const char* const kNames[3] = {"mate", "satinado", "brillante"};
                return std::string("Brillo del pelaje: ") + kNames[std::clamp(ui.settings.graphics.furSheen, 0, 2)];
            });
            engine.Commands().Add("pelotextura", "prototipo: pelotextura <si | no> [capas 6-24] [aletas si | no]: pelaje de textura: solo capas (mas, y largas en mejillas y gola), sin mechones ni tiras", [&](const CommandRegistry::Args& args) -> std::string {
                if (!args.empty()) {
                    ui.settings.furStyle = args[0] == "si" || args[0] == "1" ? std::max(ui.settings.furStyle, 1) : 0;
                    storeSettings();
                }
                if (args.size() > 1) SetAvatarFurTexturedLayers(std::atoi(args[1].c_str()));
                if (args.size() > 2) SetAvatarFurFins(args[2] == "si" || args[2] == "1");
                return std::string("Pelaje de textura: ") + (ui.settings.furStyle > 0 ? "sí" : "no") + ", " + std::to_string(AvatarFurTexturedLayers()) + " capas, aletas " +
                       (AvatarFurFins() ? "sí" : "no");
            });
            engine.Commands().Add("contornopelo", "pelaje de textura: contornopelo <suave | picos>: el contorno con hebras suaves o con picos de dibujo", [&](const CommandRegistry::Args& args) -> std::string {
                if (!args.empty()) {
                    ui.settings.furStyle = args[0] == "picos" || args[0] == "1" ? 2 : 1;
                    storeSettings();
                }
                return std::string("Contorno del pelaje: ") + (ui.settings.furStyle == 2 ? "picos" : "suave");
            });
            engine.Commands().Add("mechones3d", "prototipo: mechones3d <si | interp | no>: los mechones largos (mejillas, gola, melena) como tubos 3D macizos en vez de tarjetas; interp, con hijos interpolados entre guias", [&](const CommandRegistry::Args& args) -> std::string {
                if (!args.empty()) {
                    SetAvatarFurSolid(args[0] == "si" || args[0] == "1" || args[0] == "interp");
                    SetAvatarFurInterpolated(args[0] == "interp");
                }
                return std::string("Mechones 3D: ") + (!AvatarFurSolid() ? "no" : AvatarFurInterpolated() ? "sí, con hijos interpolados" : "sí");
            });
            engine.Commands().Add("pelocuidado", "pelaje cuidado de los hibridos: pelocuidado <si | no>: mechones cortos peinados y parejos y menos pelos sueltos", [&](const CommandRegistry::Args& args) -> std::string {
                if (!args.empty()) {
                    ui.settings.furGroomed = args[0] == "si" || args[0] == "1";
                    storeSettings();
                }
                return std::string("Pelaje cuidado: ") + (ui.settings.furGroomed ? "sí" : "no");
            });
            engine.Commands().Add("rig", "pruebas: rig <off | reposo | saludo | caminar | ciclo | mezcla <0-1> | ik | noik | giro <rad> | distancia <m> | parar [s] | seguir>: maniqui de prueba con piel por huesos delante de la camara", [&](const CommandRegistry::Args& args) -> std::string {
                RigTestState& rig = RigTest();
                if (args.empty()) return std::string("Rig de prueba: ") + (rig.active ? "activo" : "apagado") + ". Uso: rig <off | reposo | saludo | caminar | ciclo | mezcla <0-1> | ik | noik | giro <rad> | distancia <m> | parar [s] | seguir>";
                const std::string& a = args[0];
                const auto number = [&](float fallback) { return args.size() > 1 ? static_cast<float>(std::atof(args[1].c_str())) : fallback; };
                if (a == "off") { rig.active = false; return "Rig de prueba apagado"; }
                rig.active = true;
                if (a == "reposo" || a == "saludo" || a == "caminar") { rig.clip = a; rig.cycle = false; rig.mix = -1.0f; return "Rig: " + a; }
                if (a == "ciclo") { rig.cycle = true; rig.mix = -1.0f; return "Rig: ciclo reposo > saludo > caminar, con fundido de 0,2 s"; }
                if (a == "mezcla") { rig.mix = std::clamp(number(0.5f), 0.0f, 1.0f); rig.cycle = false; return "Rig: mezcla caminar " + std::to_string(static_cast<int>(std::lround((1.0f - rig.mix) * 100.0f))) + " % + saludo " + std::to_string(static_cast<int>(std::lround(rig.mix * 100.0f))) + " %"; }
                if (a == "ik") { rig.ik = true; return "Rig: IK de la mano izquierda y la pierna derecha"; }
                if (a == "noik") { rig.ik = false; return "Rig: sin IK"; }
                if (a == "giro") { rig.yaw = number(0.5f); return "Rig: giro " + std::to_string(rig.yaw) + " rad"; }
                if (a == "distancia") { rig.distance = std::clamp(number(3.2f), 0.5f, 30.0f); return "Rig: a " + std::to_string(rig.distance) + " m"; }
                if (a == "parar") { rig.frozen = true; rig.freezeAt = args.size() > 1 ? number(0.0f) : -1.0f; return "Rig: animacion parada"; }
                if (a == "seguir") { rig.frozen = false; rig.freezeAt = -1.0f; return "Rig: animacion en marcha"; }
                return "Rig: no conozco «" + a + "»";
            });
            engine.Commands().Add("capaspelo", "pruebas: capaspelo <0-12 | auto>: cuantas capas de pelaje se dibujan (auto, segun la distancia)", [&](const CommandRegistry::Args& args) -> std::string {
                if (!args.empty()) ForceFurLayers(args[0] == "auto" ? -1 : std::clamp(std::atoi(args[0].c_str()), 0, kFurLayers));
                return "Capas de pelaje: " + (args.empty() || args[0] == "auto" ? std::string("según la distancia") : args[0]);
            });
            engine.Commands().Add("pelaje", "pelaje de tu aspecto: pelaje <largo> <masificacion> <espesos> <canosos> <oscuros> [paso: nitido | difuminado | 0-100] (0-100; largo 50 es el de la raza)", [&](const CommandRegistry::Args& args) -> std::string {
                AvatarLook look = ui.settings.look;
                std::uint8_t* const values[5] = {&look.furLength, &look.furClump, &look.furThick, &look.furGrizzle, &look.furDark};
                for (std::size_t k = 0; k < args.size() && k < 5; ++k) *values[k] = static_cast<std::uint8_t>(std::clamp(std::atoi(args[k].c_str()), 0, 100));
                if (args.size() > 5) {
                    // De 0 (nitido) a 100 (muy difuminado); «nitido» y «difuminado» son 0 y 60.
                    look.coatBlend = static_cast<std::uint8_t>(args[5] == "nitido" ? 0 : args[5] == "difuminado" ? 60 : std::clamp(std::atoi(args[5].c_str()), 0, 100));
                }
                if (!args.empty()) applyLook(look);
                const AvatarLook& l = ui.settings.look;
                char text[200];
                std::snprintf(text, sizeof(text), "Pelaje: largo %d (x%.2f), masificación %d, espesos %d, canosos %d, oscuros %d, paso %s", l.furLength, CoatLengthFactor(l), l.furClump, l.furThick, l.furGrizzle,
                              l.furDark, l.coatBlend == 0 ? "nítido" : (std::to_string(l.coatBlend) + " de difuminado").c_str());
                return text;
            });
            engine.Commands().Add("marcas", "marcas de tu aspecto: marcas <0-8> [color: 0-7 de la paleta | rrggbb] [grosor 0-100] [zona clara 0-100] (0 ninguna, 1 rayas, 2 manchas, 3 antifaz, 4 degradado, 5 tribales, 6 luminiscentes, 7 tigre, 8 atigrado; grosor 50 el del dibujo; zona clara 0 sin ella, 50 crema, 100 blanca)", [&](const CommandRegistry::Args& args) -> std::string {
                AvatarLook look = ui.settings.look;
                if (!args.empty()) look.marks = static_cast<AvatarMarks>(std::clamp(std::atoi(args[0].c_str()), 0, static_cast<int>(AvatarMarks::Count) - 1));
                if (args.size() > 1) {
                    if (args[1].size() == 6) {  // rrggbb
                        const unsigned long rgb = std::strtoul(args[1].c_str(), nullptr, 16);
                        look.markRgb = {static_cast<std::uint8_t>(rgb >> 16), static_cast<std::uint8_t>(rgb >> 8), static_cast<std::uint8_t>(rgb)};
                    } else {
                        look.markColor = static_cast<std::uint8_t>(std::clamp(std::atoi(args[1].c_str()), 0, kPaletteSize - 1));
                        look.markRgb = PaletteColor(AvatarPaint::Marks, look.markColor);
                    }
                }
                if (args.size() > 2) look.markWidth = static_cast<std::uint8_t>(std::clamp(std::atoi(args[2].c_str()), 0, 100));
                if (args.size() > 3) look.lightTone = static_cast<std::uint8_t>(std::clamp(std::atoi(args[3].c_str()), 0, 100));
                if (!args.empty()) applyLook(look);
                const AvatarLook& l = ui.settings.look;
                char text[160];
                std::snprintf(text, sizeof(text), "Marcas: %s, color %02x%02x%02x, grosor %d, zona clara %d", Name(l.marks), l.markRgb[0], l.markRgb[1], l.markRgb[2], l.markWidth, l.lightTone);
                return text;
            });
            engine.Commands().Add("armadura", "desbloquea armaduras del tripulante: armadura [todas | <0-5>]", [&](const CommandRegistry::Args& args) -> std::string {
                if (!args.empty()) {
                    if (args[0] == "todas") ui.settings.armorUnlocked = ~0u;
                    else ui.settings.armorUnlocked |= 1u << std::clamp(std::atoi(args[0].c_str()), 0, static_cast<int>(AvatarArmor::Count) - 1);
                    storeSettings();
                }
                std::string list;
                for (int i = 0; i < static_cast<int>(AvatarArmor::Count); ++i)
                    if (ArmorUnlocked(ui.settings.armorUnlocked, static_cast<AvatarArmor>(i))) list += std::string(list.empty() ? "" : ", ") + Name(static_cast<AvatarArmor>(i));
                return "Armaduras: " + list;
            });

            // Despues de leer los ajustes y de registrar las ordenes del aspecto: si no, "aspecto" o
            // "tripulante" en --cmd no existirian aun, o la carga de ajustes los pisaria.
            if (!options.load) runCommands();

            FramePacket packet;
            auto last = Clock::now();
            const auto start = last;
            std::uint64_t rendered = 0;
            bool running = true, orbitingCamera = false, atlasDrag = false;
            int contactIndex = -1;
            std::size_t lastTutorialStep = session.Conversation().Step();
            std::string lastLogLine;
            double titleClock = 0, frameSeconds = 1.0 / 60.0;

            // El raton dirige la nave, o mira a pie, solo si nada de la interfaz lo necesita.
            const auto uiFree = [&] { return !ui.wheel && !ui.atlas.open && ui.screen == HudScreen::Playing; };
            const auto walking = [&] { return uiFree() && session.OnFoot(); };
            const auto flying = [&] { return uiFree() && !cursor && !session.OnFoot(); };
            const auto syncMouse = [&] { SDL_SetWindowRelativeMouseMode(window, (flying() || walking()) && options.frames == 0); };

            const auto setCursor = [&](bool on) {
                cursor = on;
                syncMouse();
                if (on) session.Apply(Order(CommandType::CursorUsed));
            };

            const auto openWheel = [&](bool on) {
                ui.wheel = on;
                syncMouse();
                if (!on) return;
                int w = 0, h = 0;
                SDL_GetWindowSize(window, &w, &h);
                SDL_WarpMouseInWindow(window, static_cast<float>(w) * 0.5f, static_cast<float>(h) * 0.5f);
            };

            // Una linea de consola. Lo que devuelve el comando se ve en el registro.
            const auto runConsole = [&] {
                if (console.empty()) return;
                // Es la consola de quien tiene la partida. En la de otro (--connect, o entrando desde el menu) eres un
                // jugador mas: sin categoria de personal no hay comandos, y los trucos no tocarian la partida de verdad.
                const Rank me = remote || !options.connect.empty() ? Rank::Player : Rank::Owner;
                const std::string answer = RunCommand(engine.Commands(), me, console);
                authority.Announce("> " + console + (answer.empty() ? std::string() : ": " + answer));
                console.clear();
            };

            // Pegar varias lineas las ejecuta una a una; la ultima, sin salto, queda para editarla.
            const auto paste = [&] {
                char* text = SDL_GetClipboardText();
                if (!text) return;
                for (const char* c = text; *c; ++c) {
                    if (*c == '\n') runConsole();
                    else if (*c != '\r') console.push_back(*c);
                }
                SDL_free(text);
            };
            setCursor(cursor);
            cursor = ui.screen == HudScreen::Menu || options.cursor;

            const auto beginGame = [&](GameModeId mode) {
                authority.SetMode(mode);
                ui.screen = HudScreen::Playing;
                ui.page = MenuPage::Main;
                SDL_SetWindowRelativeMouseMode(window, options.frames == 0);
                cursor = false;
                playing = true;
            };

            const auto writeGame = [&] {
                if (savePath.empty() || !playing) return;
                std::string problem;
                // Con la partida abierta a la red se guardan tambien los archivos de los demas jugadores.
                if (host && host->Hosting() ? host->Save(&problem) : SaveGame(savePath, authority.Snapshot(), &problem)) return;
                std::printf("Aviso: no se pudo guardar: %s\n", problem.c_str());
                authority.Announce("No se pudo guardar la partida.");
            };

            const auto loadGame = [&] {
                std::string problem;
                if (!saved || !authority.Restore(*saved, &problem)) {
                    std::printf("Aviso: %s\n", problem.c_str());
                    return;
                }
                beginGame(saved->world.mode);
                authority.TakeSaveRequest();
                authority.Announce("Partida cargada.");
            };
            if (options.load) {
                loadGame();
                if (options.cursor) session.Apply(Order(CommandType::CursorUsed));  // la carga borra lo que setCursor marco al empezar
                runCommands();
            }

            const auto selectNext = [&] {
                if (session.Contacts().empty()) return;
                contactIndex = (contactIndex + 1) % static_cast<int>(session.Contacts().size());
                target = session.Contacts()[static_cast<std::size_t>(contactIndex)].target;
            };

            // Volver de la partida de otro a la propia: el cliente se conecta otra vez al servidor de aqui.
            const auto leaveRemote = [&](const std::string& why) {
                if (!remote || !host) return;
                if (clientLink) clientLink->Close();
                auto link = MakeMemoryLink();
                host->Add(link.first);
                localServerEnd = link.first;
                clientLink = link.second;
                Hello back = hello;
                back.join = JoinAs::Host;
                client = std::make_unique<GameClient>(session, clientLink, back);
                remote = false;
                host->Update(0.0);
                client->Update();
                ui.net.status = why;
                target = {};
            };
            // Entrar en la partida de otro: el cliente deja el servidor de aqui (su nave sale de este mundo,
            // como al desconectarse) y se conecta al de alli, con nave propia.
            const auto joinRemote = [&](const NetGame& game) {
                if (!host || remote) return;
                std::string problem;
                std::shared_ptr<Transport> link = ConnectTo(game.address, game.port, 3.0, &problem);
                if (!link) {
                    ui.net.status = "No se pudo entrar en " + game.name + ": " + problem + ".";
                    return;
                }
                if (clientLink) clientLink->Close();
                clientLink = link;
                Hello guest = hello;
                guest.join = JoinAs::OwnShip;
                client = std::make_unique<GameClient>(session, clientLink, guest);
                remote = true;
                remoteName = game.name;
                ui.net.status.clear();
                target = {};
                ui.screen = HudScreen::Playing;
                ui.page = MenuPage::Main;
                SDL_SetWindowRelativeMouseMode(window, options.frames == 0);
            };

            const auto perform = [&](const HudAction& a) {
                using T = HudActionType;
                using C = CommandType;
                // Lo que cambia la partida va como orden (GameSession::Apply); lo demas es de la interfaz.
                switch (a.type) {
                    case T::Drive: session.Apply(Order(C::SetDrive, a.value)); break;
                    case T::GiveCommand: session.Apply(Order(C::GiveCommand, a.value, a.index)); break;
                    case T::AnswerCommand: session.Apply(Order(C::AnswerCommand, a.value)); break;
                    case T::FocusSilhouette: session.Apply(Order(C::FocusSilhouette, a.value)); break;
                    case T::Go: session.Apply(Order(C::Autopilot, target)); break;
                    case T::Stop: session.Apply(Order(C::CancelAutopilot)); break;
                    case T::Mine:  // drones: al objetivo, o de vuelta si ya trabajan
                        if (session.DronesOut() > 0 || session.DroneSite()) {
                            if (session.DroneSite() && *session.DroneSite() != target && (target.kind == Kind::Planet || target.kind == Kind::Belt)) session.Apply(Order(C::DeployDrones, target));
                            else session.Apply(Order(C::RecallDrones));
                        } else {
                            session.Apply(Order(C::DeployDrones, target));
                        }
                        break;
                    case T::Shipyard: session.Apply(Order(C::DeployShipyard)); break;
                    case T::ExtractElement: session.Apply(Order(C::ExtractElement, a.value)); break;
                    case T::Power: session.Apply(Order(C::DeployPower, target)); break;
                    case T::Use: session.Apply(Order(C::Interact, target)); break;
                    case T::Scan:
                        if (session.Apply(Order(C::StartScan))) sounds.Play(UiSound::RadarScan);
                        break;
                    case T::Upgrade:
                        if (target.kind == Kind::Station) session.Apply(Order(C::UpgradeStation, target.index, static_cast<int>(ModuleKind::Generator)));
                        break;
                    case T::SelectContact:
                        if (static_cast<std::size_t>(a.value) < session.Contacts().size()) target = session.Contacts()[static_cast<std::size_t>(a.value)].target;
                        break;
                    case T::NextDialogue: session.Apply(Order(C::NextDialogue)); break;
                    case T::ReplayTip: session.Apply(Order(C::ReplayTip)); break;
                    case T::ToggleCursor: setCursor(!cursor); break;
                    case T::ToggleKeys: ui.showKeys = !ui.showKeys; break;
                    case T::StartMode: beginGame(static_cast<GameModeId>(a.value)); break;
                    case T::Continue: session.Apply(Order(C::Continue)); break;
                    case T::Resume: ui.screen = HudScreen::Playing; syncMouse(); break;
                    case T::Orbit: session.Apply(Order(C::Orbit)); break;
                    case T::Shield:
                        if (a.value == -1) session.Apply(Order(C::CycleShield));
                        else if (a.value == -2) session.Apply(Order(C::ShieldOn, 0));
                        else session.Apply(Order(C::SetShield, a.value));
                        break;
                    case T::Coolant:
                        if (a.value >= 0 && a.value < static_cast<int>(CoolantKind::Count))
                            session.Apply(Order(C::Coolant, a.value, session.Ship().defense.coolantOn[static_cast<std::size_t>(a.value)] ? 0 : 1));
                        break;
                    case T::CloseWheel: openWheel(false); break;
                    case T::RadarRange: ui.radarRange = std::clamp(ui.radarRange + a.value, 0, kRadarRangeCount - 1); break;
                    case T::ToggleTrajectory: ui.trajectory = !ui.trajectory; break;
                    case T::ToggleWorkshop:
                        ui.workshop = !ui.workshop && session.CanRefit();
                        if (ui.workshop) ui.cursor = true;  // el taller se maneja con el raton
                        openWheel(false);
                        break;
                    case T::WorkshopSlot: ui.workshopSlot = a.value; break;
                    case T::InstallModule:
                    case T::ImpulseEngine: {
                        const CommandResult done = session.Apply(a.type == T::InstallModule ? Order(C::InstallModule, a.value, a.index) : Order(C::ImpulseEngine, a.value));
                        if (!done) {
                            authority.Notice(done.why);
                            sounds.Play(UiSound::Error);
                        }
                        break;
                    }
                    case T::ToggleAtlas:
                        ui.atlas.open = !ui.atlas.open;
                        if (ui.atlas.open) {
                            ui.atlas.system = session.NearestSystem();
                            ui.atlas.selected = target.kind != Kind::None && target.system == ui.atlas.system ? target : TargetRef{Kind::Star, ui.atlas.system, 0};
                            ui.atlas.scroll = 0;
                            ui.atlas.zoom = 1.0;
                        }
                        atlasDrag = false;
                        syncMouse();
                        break;
                    case T::AtlasSystem:
                        ui.atlas.system = a.value;
                        ui.atlas.selected = TargetRef{Kind::Star, a.value, 0};
                        ui.atlas.zoom = 1.0;
                        break;
                    case T::AtlasSelect:
                        ui.atlas.selected = TargetRef{static_cast<Kind>(a.value), a.system, a.index};
                        break;
                    case T::AtlasMode:
                        ui.atlas.table = a.value == 2;
                        if (!ui.atlas.table) ui.atlas.astro = a.value == 1;
                        ui.atlas.zoom = 1.0;
                        break;
                    case T::AtlasTarget: target = ui.atlas.selected; break;
                    case T::Dock: session.Apply(Order(C::Dock, target)); break;
                    case T::Undock: session.Apply(Order(C::Undock)); break;
                    case T::Disembark:
                        session.Apply(Order(C::Disembark));
                        syncMouse();
                        break;
                    case T::Board:
                        session.Apply(Order(C::Board));
                        syncMouse();
                        break;
                    case T::WalkAboard:
                        session.Apply(Order(C::WalkAboard));
                        syncMouse();
                        break;
                    case T::FurCard:
                        if (a.system == 1) ui.avatarDrag = 1000 + a.value;  // arrastrando una barra: se suelta como las del aspecto
                        cardAction(static_cast<FurCardField>(a.value), a.index);
                        break;
                    case T::Look: {
                        AvatarLook look = ui.settings.look;
                        const int v = a.index;
                        const auto below = [&](auto count) { return std::clamp(v, 0, static_cast<int>(count) - 1); };
                        if (static_cast<AvatarField>(a.value) == AvatarField::Tab) {
                            ui.avatarTab = static_cast<AvatarTab>(below(AvatarTab::Count));
                            break;
                        }
                        if (static_cast<AvatarField>(a.value) == AvatarField::Scene) {
                            const auto scene = static_cast<AvatarScene>(below(AvatarScene::Count));
                            if (scene != AvatarScene::PlanetStorm || kPlanetSceneReady) ui.avatarScene = scene;
                            break;
                        }
                        if (static_cast<AvatarField>(a.value) == AvatarField::Part) {
                            ui.avatarPart = static_cast<AvatarPart>(below(AvatarPart::Count));
                            break;
                        }
                        if (static_cast<AvatarField>(a.value) == AvatarField::HairPage) {
                            ui.avatarHairPage = static_cast<AvatarHairPage>(below(AvatarHairPage::Count));
                            break;
                        }
                        if (static_cast<AvatarField>(a.value) == AvatarField::HairLockPick) {
                            ui.avatarLock = below(kHairLocks);
                            break;
                        }
                        if (const int bar = a.value - static_cast<int>(AvatarField::BodyFirst); bar >= 0 && bar < kAvatarSliders) look.SetSlider(static_cast<AvatarSlider>(bar), v);
                        // Los mechones: LockFirst + mechon * barras por mechon + la barra.
                        const int lockBar = a.value - static_cast<int>(AvatarField::LockFirst);
                        const int perLock = static_cast<int>(HairLockBar::Count);
                        if (lockBar >= 0 && lockBar < kHairLocks * perLock) {
                            HairLock& lock = look.locks[static_cast<std::size_t>(lockBar / perLock)];
                            const auto value = static_cast<std::uint8_t>(std::clamp(v, 0, 100));
                            switch (static_cast<HairLockBar>(lockBar % perLock)) {
                                case HairLockBar::AtSide: lock.at[0] = value; break;
                                case HairLockBar::AtHeight: lock.at[1] = value; break;
                                case HairLockBar::AtFront: lock.at[2] = value; break;
                                case HairLockBar::PushSide: lock.push[0] = value; break;
                                case HairLockBar::PushUp: lock.push[1] = value; break;
                                case HairLockBar::PushFront: lock.push[2] = value; break;
                                case HairLockBar::Radius: lock.radius = value; break;
                                case HairLockBar::Mirror: lock.mirror = v ? 1 : 0; break;
                                case HairLockBar::Count: break;
                            }
                        }
                        switch (static_cast<AvatarField>(a.value)) {
                            case AvatarField::Build: ApplyBuild(look, static_cast<AvatarBuild>(below(AvatarBuild::Count))); break;
                            case AvatarField::ResetPart: {
                                if (v >= 10) {  // un apartado de la cara: sus rasgos, al medio
                                    const int face = std::clamp(v - 10, 0, static_cast<int>(AvatarPart::Count) - 1);
                                    for (int i = static_cast<int>(kFaceSliders[face][0]); i < static_cast<int>(kFaceSliders[face][1]); ++i) look.body[static_cast<std::size_t>(i)] = 50;
                                    break;
                                }
                                AvatarLook plain = look;
                                ApplyBuild(plain, look.build);
                                const int part = below(AvatarPart::Count);
                                for (int i = static_cast<int>(kPartSliders[part][0]); i < static_cast<int>(kPartSliders[part][1]); ++i)
                                    look.body[static_cast<std::size_t>(i)] = i < kBuildSliders ? plain.body[static_cast<std::size_t>(i)] : std::uint8_t{50};
                                break;
                            }
                            case AvatarField::Height: look.heightCm = static_cast<std::uint8_t>(std::clamp(v, kAvatarMinCm, kAvatarMaxCm)); break;
                            case AvatarField::Skin: look.skin = static_cast<std::uint8_t>(std::clamp(v, 0, kSkinTones - 1)); break;
                            case AvatarField::Helmet: look.helmet = static_cast<AvatarHelmet>(v); break;
                            case AvatarField::Pack: look.pack = static_cast<AvatarPack>(v); break;
                            case AvatarField::Suit: look.suit = PaletteColor(AvatarPaint::Suit, v); break;
                            case AvatarField::Trim: look.trim = PaletteColor(AvatarPaint::Trim, v); break;
                            case AvatarField::Visor: look.visor = PaletteColor(AvatarPaint::Visor, v); break;
                            case AvatarField::Random: look = RandomLook(static_cast<std::uint32_t>(v) * 2654435761u + 17u); break;
                            case AvatarField::Race: look.race = static_cast<AvatarRace>(below(AvatarRace::Count)); break;
                            case AvatarField::Gender: look.gender = static_cast<std::uint8_t>(std::clamp(v, 0, 100)); break;
                            case AvatarField::Face: look.face = static_cast<AvatarFace>(below(AvatarFace::Count)); break;
                            case AvatarField::Eyes: look.eyes = static_cast<AvatarEyes>(below(AvatarEyes::Count)); break;
                            case AvatarField::EyeColor: look.eyeColor = static_cast<std::uint8_t>(below(kPaletteSize)); break;
                            case AvatarField::Hair: look.hair = static_cast<AvatarHair>(below(AvatarHair::Count)); break;
                            case AvatarField::HairColor: look.hairColor = static_cast<std::uint8_t>(below(kPaletteSize)); break;
                            case AvatarField::Trait: look.trait = static_cast<AvatarTrait>(below(AvatarTrait::Count)); break;
                            case AvatarField::Lashes: look.lashes = static_cast<AvatarLashes>(below(AvatarLashes::Count)); break;
                            case AvatarField::Wrinkles: look.wrinkles = static_cast<AvatarWrinkles>(below(AvatarWrinkles::Count)); break;
                            case AvatarField::Brows: look.brows = static_cast<AvatarBrows>(below(AvatarBrows::Count)); break;
                            case AvatarField::Marks: look.marks = static_cast<AvatarMarks>(below(AvatarMarks::Count)); break;
                            case AvatarField::MarkColor:
                                look.markColor = static_cast<std::uint8_t>(below(kPaletteSize));
                                look.markRgb = PaletteColor(AvatarPaint::Marks, look.markColor);
                                break;
                            case AvatarField::MarkHue:
                            case AvatarField::MarkSaturation:
                            case AvatarField::MarkValue: {
                                // El color libre: se cambia una de las tres y las otras dos siguen como estaban.
                                float hue = 0.0f, saturation = 0.0f, value = 0.0f;
                                RgbToHsv(look.markRgb, hue, saturation, value);
                                if (static_cast<AvatarField>(a.value) == AvatarField::MarkHue) hue = static_cast<float>(std::clamp(v, 0, 360));
                                else if (static_cast<AvatarField>(a.value) == AvatarField::MarkSaturation) saturation = static_cast<float>(std::clamp(v, 0, 100)) / 100.0f;
                                else value = static_cast<float>(std::clamp(v, 0, 100)) / 100.0f;
                                look.markRgb = HsvToRgb(hue, saturation, value);
                                break;
                            }
                            case AvatarField::MarkWidth: look.markWidth = static_cast<std::uint8_t>(std::clamp(v, 0, 100)); break;
                            case AvatarField::LightTone: look.lightTone = static_cast<std::uint8_t>(std::clamp(v, 0, 100)); break;
                            case AvatarField::Hat: look.hat = static_cast<AvatarHat>(below(AvatarHat::Count)); break;
                            case AvatarField::Outfit: look.outfit = static_cast<AvatarOutfit>(below(AvatarOutfit::Count)); break;
                            case AvatarField::Armor: {
                                // Una armadura bloqueada no se puede poner, aunque llegue el boton.
                                const auto armor = static_cast<AvatarArmor>(below(AvatarArmor::Count));
                                if (ArmorUnlocked(ui.settings.armorUnlocked, armor)) look.armor = armor;
                                break;
                            }
                            case AvatarField::HairLockReset: look.locks[static_cast<std::size_t>(below(kHairLocks))] = HairLock{}; break;
                            case AvatarField::FurLength: look.furLength = static_cast<std::uint8_t>(std::clamp(v, 0, 100)); break;
                            case AvatarField::FurClump: look.furClump = static_cast<std::uint8_t>(std::clamp(v, 0, 100)); break;
                            case AvatarField::FurThick: look.furThick = static_cast<std::uint8_t>(std::clamp(v, 0, 100)); break;
                            case AvatarField::FurGrizzle: look.furGrizzle = static_cast<std::uint8_t>(std::clamp(v, 0, 100)); break;
                            case AvatarField::FurDark: look.furDark = static_cast<std::uint8_t>(std::clamp(v, 0, 100)); break;
                            case AvatarField::CoatBlend: look.coatBlend = static_cast<std::uint8_t>(std::clamp(v, 0, 100)); break;
                            case AvatarField::Tab:
                            case AvatarField::Scene:
                            case AvatarField::Part:
                            case AvatarField::HairPage:
                            case AvatarField::HairLockPick:
                            case AvatarField::LockFirst:
                            case AvatarField::BodyFirst: break;
                        }
                        // Arrastrando una barra solo se ve en el editor; se guarda y se envia al soltar.
                        if (a.system == 1) {
                            ui.settings.look = Sanitized(look);
                            ui.avatarDrag = a.value;
                        } else {
                            applyLook(look);
                        }
                        break;
                    }
                    case T::Quit: running = false; break;
                    case T::MenuPage:
                        ui.page = static_cast<MenuPage>(a.value);
                        ui.pageClock = 0.0;
                        break;
                    case T::Quality:
                        ui.settings.quality = static_cast<GraphicsQuality>(std::clamp(a.value, 0, static_cast<int>(GraphicsQuality::Count) - 1));
                        {
                            const int sheen = ui.settings.graphics.furSheen;  // es de gusto: ninguna calidad lo cambia
                            ui.settings.graphics = OptionsOf(ui.settings.quality);
                            ui.settings.graphics.furSheen = sheen;
                        }
                        storeSettings();
                        break;
                    case T::Graphics: {
                        // value: la opcion; index: su nuevo valor (en las de si o no se ignora).
                        GraphicsOptions& g = ui.settings.graphics;
                        switch (static_cast<GraphicsOption>(a.value)) {
                            case GraphicsOption::RenderScale: g.renderScale = std::clamp(a.index, 25, kMaxRenderScale); break;
                            case GraphicsOption::Bloom: g.bloom = !g.bloom; break;
                            case GraphicsOption::Film: g.film = !g.film; break;
                            case GraphicsOption::Surfaces: g.surfaces = std::clamp(a.index, 0, 3); break;
                            case GraphicsOption::Lighting: g.lighting = std::clamp(a.index, 0, 3); break;
                            case GraphicsOption::HullDamage: g.hullDamage = std::clamp(a.index, 0, 3); break;
                            case GraphicsOption::Shadows: g.shadows = !g.shadows; break;
                            case GraphicsOption::Destruction: g.destruction = std::clamp(a.index, 0, kDestructionLevels - 1); break;
                            case GraphicsOption::ShipCameras: g.shipCameras = !g.shipCameras; break;
                            case GraphicsOption::Taa: g.taa = !g.taa; break;
                            case GraphicsOption::AmbientOcclusion: g.ambientOcclusion = !g.ambientOcclusion; break;
                            case GraphicsOption::PlanetBake: g.planetBake = std::clamp(a.index, 0, 3); break;
                            case GraphicsOption::BakeDistance: g.bakeDistance = std::clamp(a.index, 0, 3); break;
                            case GraphicsOption::Fur: g.fur = std::clamp(a.index, 0, 1); break;
                            case GraphicsOption::FurSheen: g.furSheen = std::clamp(a.index, 0, 2); break;
                            case GraphicsOption::FurGroomed: ui.settings.furGroomed = !ui.settings.furGroomed; break;
                            case GraphicsOption::FurStyle: ui.settings.furStyle = std::clamp(a.index, 0, 2); break;
                        }
                        storeSettings();
                        break;
                    }
                    case T::ToggleFullscreen:
                        ui.settings.fullscreen = !ui.settings.fullscreen;
                        storeSettings();
                        break;
                    case T::ToggleVsync:
                        ui.settings.vsync = !ui.settings.vsync;
                        storeSettings();
                        break;
                    case T::UiVolume:
                        ui.settings.uiVolume = std::clamp(a.value * 25, 0, 100);
                        storeSettings();
                        break;
                    case T::MusicVolume:
                        ui.settings.musicVolume = std::clamp(a.value * 25, 0, 100);
                        storeSettings();
                        break;
                    case T::SetUiStyle: {
                        const bool firstTime = ui.settings.uiStyle == UiStyle::Unset;
                        ui.settings.uiStyle = a.value == 0 ? UiStyle::Minimal : UiStyle::Expert;
                        storeSettings();
                        // La primera eleccion sale antes del menu: elegida, se pasa a el.
                        if (firstTime && ui.page == MenuPage::Interface) {
                            ui.page = MenuPage::Main;
                            ui.pageClock = 0.0;
                        }
                        break;
                    }
                    case T::UiScale:
                        ui.settings.uiScale = kUiScales[std::clamp(a.value, 0, kUiScaleCount - 1)];
                        storeSettings();
                        break;
                    case T::TogglePanel:
                        if (a.value >= 0 && a.value < static_cast<int>(HudPanel::Count)) {
                            TogglePanel(ui.settings, static_cast<HudPanel>(a.value));
                            storeSettings();
                        }
                        break;
                    case T::Analyze:
                        ui.analysis = !ui.analysis;
                        session.Apply(Order(C::AnalysisUsed));
                        break;
                    case T::LoadGame: loadGame(); break;
                    case T::Fire:
                        if (a.value >= 0) session.Apply(Order(C::Fire, target, a.value));
                        else if (!session.Apply(Order(C::FireAll, target))) {
                            authority.Announce("Nada listo para disparar.");
                            sounds.Play(UiSound::Error);
                        }
                        break;
                    case T::Track:
                        if (session.Tracking()) session.Apply(Order(C::StopTracking));
                        else session.Apply(Order(C::Track, target));
                        break;
                    case T::SaveGame:
                        writeGame();
                        authority.Announce("Partida guardada.");
                        break;
                    case T::NetHost:
                        if (!host || remote) break;
                        ui.net.status.clear();
                        if (host->Hosting()) {
                            host->CloseNetwork();
                        } else {
                            std::string problem;
                            if (!host->OpenToNetwork(kDefaultPort, "Partida de " + playerName, 8, &problem)) ui.net.status = "No se pudo abrir la partida: " + problem + ".";
                        }
                        break;
                    case T::NetSearch:
                        if (search.valid()) break;  // ya hay una en marcha
                        ui.net.searching = true;
                        ui.net.status.clear();
                        search = std::async(std::launch::async, [] { return FindLanGames(1.5); });
                        break;
                    case T::NetJoin:
                        if (a.value >= 0 && static_cast<std::size_t>(a.value) < ui.net.games.size()) joinRemote(NetGame(ui.net.games[static_cast<std::size_t>(a.value)]));
                        break;
                    case T::NetLeave: leaveRemote(""); break;
                }
            };

            // Lo mismo que los botones de la pagina de red del menu, para probar sin manos.
            engine.Commands().Add("red", "partida en red, como en el menu: red (estado) | red abrir | red cerrar | red buscar | red entrar <n> | red volver", [&](const CommandRegistry::Args& args) -> std::string {
                const auto state = [&]() -> std::string {
                    if (!ui.net.available) return "Sin red (el juego va con --direct o entro con --connect)";
                    std::string text = remote ? "En la partida de " + remoteName : host->Hosting() ? "Abierta en el puerto " + std::to_string(host->Port()) + ", " + std::to_string(ui.net.guests) + " dentro" : std::string("Solo en este equipo");
                    for (std::size_t i = 0; i < ui.net.games.size(); ++i) text += "\n  " + std::to_string(i + 1) + ": " + ui.net.games[i].name + " en " + ui.net.games[i].address + ":" + std::to_string(ui.net.games[i].port);
                    if (!ui.net.status.empty()) text += "\n  " + ui.net.status;
                    return text;
                };
                if (args.empty()) return state();
                if (args[0] == "abrir" && host && !host->Hosting()) perform({HudActionType::NetHost});
                else if (args[0] == "cerrar" && host && host->Hosting()) perform({HudActionType::NetHost});
                else if (args[0] == "buscar") {
                    // Aqui se espera a la respuesta, para que el comando siguiente ya tenga la lista.
                    ui.net.games.clear();
                    for (const LanGame& g : FindLanGames(1.5))
                        if (!(host && host->Hosting() && g.port == host->Port())) ui.net.games.push_back({g.name, g.address, g.port, g.players, g.maxPlayers, g.mode});
                    ui.net.searched = true;
                } else if (args[0] == "entrar") perform({HudActionType::NetJoin, args.size() >= 2 ? std::atoi(args[1].c_str()) - 1 : 0});
                else if (args[0] == "volver") perform({HudActionType::NetLeave});
                else return engine.Commands().Fail("Uso: red [abrir|cerrar|buscar|entrar <n>|volver]");
                return state();
            });

            bool wasScanning = false;
            int tutorialDone = session.Conversation().Completions();
            // El archivo de ajustes de las variantes se vuelve a leer al guardarlo: se afina un planeta con el
            // juego abierto, sin compilar. Se mira dos veces por segundo.
            std::filesystem::file_time_type tuningTime{};
            {
                std::error_code ec;
                tuningTime = std::filesystem::last_write_time(astro::VariantTuningPath(), ec);
            }
            int tuningCheck = 0;
            while (running) {
                if (++tuningCheck >= 30) {
                    tuningCheck = 0;
                    std::error_code ec;
                    const auto now = std::filesystem::last_write_time(astro::VariantTuningPath(), ec);
                    if (!ec && now != tuningTime) {
                        tuningTime = now;
                        std::string error;
                        const bool ok = astro::LoadVariantTuning(astro::VariantTuningPath(), &error);
                        RefreshVariantLooks(authority.GetWorld());
                        if (&authority.GetWorld() != &engine.GetWorld()) RefreshVariantLooks(engine.GetWorld());
                        std::printf("Ajustes de variantes recargados%s%s\n", ok ? "" : " con errores:\n", error.c_str());
                    }
                }
                ShipControls controls;
                bool clicked = false;
                SDL_Event e;
                while (SDL_PollEvent(&e)) {
                    if (e.type == SDL_EVENT_QUIT) running = false;
                    else if (e.type == SDL_EVENT_TEXT_INPUT && consoleOpen) console += e.text.text;
                    else if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_F1 && !e.key.repeat) {
                        consoleOpen = !consoleOpen;
                        if (consoleOpen) SDL_StartTextInput(window);
                        else SDL_StopTextInput(window);
                    } else if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_F2 && !e.key.repeat && authority.VesselCount() > 1 && !remote) {
                        // Con varias naves, F2 pasa a llevar la siguiente.
                        authority.SetFocus((authority.Focus() + 1) % authority.VesselCount());
                        target = {};
                        contactIndex = -1;
                        authority.Announce("Llevas la nave " + std::to_string(authority.VesselId()) + ".");
                    } else if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_F3 && !e.key.repeat && authority.PlayerCount() > 1 && !remote) {
                        // Con varios jugadores, F3 pasa a ser el siguiente: su nave, su puesto, su registro.
                        authority.SetFocusPlayer((authority.FocusPlayer() + 1) % authority.PlayerCount());
                        target = {};
                        contactIndex = -1;
                        syncMouse();
                        authority.Announce("Eres " + authority.PlayerAt(authority.FocusPlayer()).name + ".");
                    } else if (e.type == SDL_EVENT_KEY_DOWN && consoleOpen) {
                        if (e.key.key == SDLK_ESCAPE) {
                            consoleOpen = false;
                            SDL_StopTextInput(window);
                        } else if (e.key.key == SDLK_BACKSPACE && !console.empty()) {
                            // Una letra con tilde son varios bytes en UTF-8.
                            while (console.size() > 1 && (static_cast<unsigned char>(console.back()) & 0xC0) == 0x80) console.pop_back();
                            console.pop_back();
                        } else if (e.key.key == SDLK_RETURN && !e.key.repeat) {
                            runConsole();
                        } else if ((e.key.mod & SDL_KMOD_CTRL) != 0 && e.key.key == SDLK_V) {
                            paste();
                        } else if ((e.key.mod & SDL_KMOD_CTRL) != 0 && e.key.key == SDLK_C) {
                            SDL_SetClipboardText(console.c_str());
                        } else if ((e.key.mod & SDL_KMOD_CTRL) != 0 && e.key.key == SDLK_X) {
                            SDL_SetClipboardText(console.c_str());
                            console.clear();
                        }
                    } else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && ui.screen == HudScreen::Menu) {
                        const bool choosing = ui.page == MenuPage::Main || ui.page == MenuPage::NewGame;
                        if (choosing && e.key.key >= SDLK_1 && e.key.key <= SDLK_5) beginGame(static_cast<GameModeId>(e.key.key - SDLK_1));
                        else if (ui.page == MenuPage::Main && e.key.key == SDLK_RETURN) loadGame();
                        else if (e.key.key == SDLK_ESCAPE) {
                            if (ui.page == MenuPage::Main) running = false;
                            else if (ui.page == MenuPage::Interface && ui.settings.uiStyle == UiStyle::Unset) perform({HudActionType::SetUiStyle, 1});  // sin elegir, la de siempre
                            else perform({HudActionType::MenuPage, static_cast<int>(ui.page == MenuPage::Graphics ? MenuPage::Settings : MenuPage::Main)});
                        }
                    } else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && ui.screen == HudScreen::Paused) {
                        if (e.key.key == SDLK_ESCAPE) {
                            if (ui.page == MenuPage::Graphics) perform({HudActionType::MenuPage, static_cast<int>(MenuPage::Settings)});
                            else if (ui.page == MenuPage::Settings || ui.page == MenuPage::Network) perform({HudActionType::MenuPage, static_cast<int>(MenuPage::Main)});
                            else perform({HudActionType::Resume});
                        }
                    } else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
                        switch (e.key.key) {
                            case SDLK_ESCAPE:
                                if (session.cinema) {   // la vista cine oculta los menus: Esc la quita primero
                                    session.cinema = false;
                                    break;
                                }
                                if (ui.wheel) {
                                    openWheel(false);
                                    break;
                                }
                                if (ui.atlas.open) {
                                    perform({HudActionType::ToggleAtlas});
                                    break;
                                }
                                if (ui.analysis) {
                                    ui.analysis = false;
                                    break;
                                }
                                ui.screen = HudScreen::Paused;
                                ui.page = MenuPage::Main;
                                syncMouse();
                                break;
                            case SDLK_1: perform({HudActionType::Drive, 0}); break;
                            case SDLK_2: perform({HudActionType::Drive, 1}); break;
                            case SDLK_3: perform({HudActionType::Drive, 2}); break;
                            case SDLK_4: perform({HudActionType::Drive, 3}); break;
                            case SDLK_SPACE: controls.manualBrake = true; break;
                            case SDLK_TAB: selectNext(); break;
                            case SDLK_T:
                                if (!session.OnFoot()) openWheel(!ui.wheel);
                                break;
                            case SDLK_E:
                                // A pie: volver o usar la consola que haya a mano. En vuelo, E alabea.
                                if (session.OnFoot()) perform({HudActionType::Board});
                                break;
                            case SDLK_I:
                                // Interior: levantarse de los mandos y andar por dentro de la nave.
                                if (!session.OnFoot() && session.Phase() == GamePhase::Flying) perform({HudActionType::WalkAboard});
                                break;
                            case SDLK_X:
                                // Cambia entre la vista del avatar (por dentro) y la de la nave, sin ir a una consola.
                                if (session.Aboard()) session.Apply(Order(CommandType::Board, 1));
                                else if (!session.OnFoot() && session.Phase() == GamePhase::Flying) perform({HudActionType::WalkAboard});
                                syncMouse();
                                break;
                            case SDLK_M: perform({HudActionType::ToggleAtlas}); break;
                            case SDLK_C: perform({HudActionType::ToggleCursor}); break;
                            case SDLK_H: perform({HudActionType::ToggleKeys}); break;
                            case SDLK_V:
                                if (session.OnFoot()) session.ToggleFootView();
                                else if (seated) headYaw = headPitch = 0.0;
                                else viewOrbit = Quatd{};
                                break;
                            case SDLK_G: perform({HudActionType::Fire, -1}); break;
                            case SDLK_B: perform({HudActionType::Track}); break;
                            case SDLK_K: perform({HudActionType::Shield, -1}); break;
                            case SDLK_P: session.cinema = !session.cinema; break;
                            case SDLK_N: session.Apply(Order(CommandType::Cinematic, session.Cinematic() ? 0 : 1)); break;
                            case SDLK_RETURN:
                                if (session.Phase() == GamePhase::GameOver) perform({HudActionType::Continue});
                                else perform({HudActionType::NextDialogue});
                                break;
                            case SDLK_BACKSPACE: perform({HudActionType::ReplayTip}); break;
                            default: break;
                        }
                    } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) {
                        clicked = true;
                        if (ui.atlas.open) {
                            int pixelW = 0, pixelH = 0;
                            SDL_GetWindowSizeInPixels(window, &pixelW, &pixelH);
                            const AtlasLayout l = ComputeAtlas(pixelW, pixelH, ui.atlas.zoom);
                            atlasDrag = e.button.x >= l.viewX && e.button.x <= l.viewX + l.viewW && e.button.y >= l.viewY && e.button.y <= l.viewY + l.viewH;
                        }
                    } else if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT) {
                        atlasDrag = false;
                    } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_MIDDLE) {
                        if (ui.screen == HudScreen::Playing && !ui.atlas.open && session.Phase() == GamePhase::Flying) openWheel(true);
                    } else if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_MIDDLE) {
                        clicked = ui.wheel;  // al soltar, elige lo que tenga debajo
                    } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_RIGHT) {
                        orbitingCamera = true;
                    } else if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_RIGHT) {
                        orbitingCamera = false;
                    } else if (e.type == SDL_EVENT_MOUSE_WHEEL && ui.atlas.open) {
                        int pixelW = 0, pixelH = 0;
                        SDL_GetWindowSizeInPixels(window, &pixelW, &pixelH);
                        const AtlasLayout l = ComputeAtlas(pixelW, pixelH, ui.atlas.zoom);
                        if (e.wheel.mouse_x < l.viewX) ui.atlas.scroll = std::max(ui.atlas.scroll + (e.wheel.y > 0.0f ? -2 : 2), 0);
                        else ui.atlas.zoom = std::clamp(ui.atlas.zoom * (e.wheel.y > 0.0f ? 1.2 : 1.0 / 1.2), ui.atlas.astro ? 0.05 : 0.5, 2.0e5);
                    } else if (e.type == SDL_EVENT_MOUSE_WHEEL) {
                        // Se puede acercar hasta rozar el casco (hullFloor), pero no meterse dentro.
                        viewDistance = std::clamp(viewDistance * (e.wheel.y > 0.0f ? 0.9 : 1.1), std::max(0.15 * shipScale, hullFloor), 60.0);
                    } else if (e.type == SDL_EVENT_MOUSE_MOTION && !consoleOpen) {
                        if (atlasDrag) {
                            // Lo que hay bajo el raton lo acompana, como con la camara de la nave.
                            ui.atlas.yaw -= static_cast<double>(e.motion.xrel) * 0.008;
                            ui.atlas.pitch = std::clamp(ui.atlas.pitch - static_cast<double>(e.motion.yrel) * 0.008, -1.5, 1.5);
                        } else if (orbitingCamera && seated) {
                            // En la silla, el arrastre gira la cabeza: el rumbo sigue siendo el de la proa.
                            headYaw = std::clamp(headYaw + static_cast<double>(e.motion.xrel) * 0.004, -2.6, 2.6);
                            headPitch = std::clamp(headPitch - static_cast<double>(e.motion.yrel) * 0.004, -1.2, 1.3);
                        } else if (orbitingCamera) {
                            // Arrastre: lo que hay bajo el raton lo acompana. Sobre los ejes de la
                            // propia camara, asi que puede dar la vuelta completa en cualquier sentido.
                            const double dx = static_cast<double>(e.motion.xrel) * 0.004, dy = static_cast<double>(e.motion.yrel) * 0.004;
                            viewOrbit = (viewOrbit * Quatd::FromAxisAngle({0, 1, 0}, dx) * Quatd::FromAxisAngle({1, 0, 0}, -dy)).Normalized();
                        } else if (walking() && options.frames == 0) {
                            controls.foot.yaw += e.motion.xrel * 0.0022;
                            controls.foot.pitch += e.motion.yrel * 0.0022;
                        } else if (flying() && options.frames == 0) {
                            controls.turnYaw += e.motion.xrel * 0.0016f;
                            controls.turnPitch += e.motion.yrel * 0.0016f;
                        }
                    }
                }
                const bool* keys = SDL_GetKeyboardState(nullptr);
                const auto axis = [&](SDL_Scancode minus, SDL_Scancode plus) { return (keys[plus] ? 1.0f : 0.0f) - (keys[minus] ? 1.0f : 0.0f); };
                if (!consoleOpen && walking()) {
                    controls.foot.move.forward = axis(SDL_SCANCODE_S, SDL_SCANCODE_W);
                    controls.foot.move.strafe = axis(SDL_SCANCODE_A, SDL_SCANCODE_D);
                    controls.foot.move.run = keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT];
                    controls.foot.move.jump = keys[SDL_SCANCODE_SPACE];
                } else if (!consoleOpen && uiFree() && !session.OnFoot()) {
                    // Tambien con el cursor activo. W y S cabecean, A y D guinan, Q y E alabean; R sube el mando y F lo baja.
                    const float step = static_cast<float>(frameSeconds) * 0.9f;
                    controls.turnYaw += axis(SDL_SCANCODE_A, SDL_SCANCODE_D) * step;
                    controls.turnPitch += axis(SDL_SCANCODE_W, SDL_SCANCODE_S) * step;
                    controls.turnRoll = axis(SDL_SCANCODE_E, SDL_SCANCODE_Q) * step * 1.5f;
                    controls.throttleChange = axis(SDL_SCANCODE_F, SDL_SCANCODE_R) * 0.35;
                }

                if (hud.TakeHoverSound()) sounds.Play(UiSound::Hover);
                for (const HudAction& a : hud.TakeActions()) {
                    sounds.Play(SoundFor(a.type));
                    perform(a);
                }
                // El sonido del barrido acaba con el barrido: al terminar, al cancelarse o al perder la nave.
                const bool scanningNow = session.Scanning();
                if (wasScanning && !scanningNow) sounds.Stop(UiSound::RadarScan);
                wasScanning = scanningNow;
                // La musica: el menu, la exploracion o el combate; en silencio si la nave se pierde. En la pausa baja.
                {
                    MusicTrack track = MusicTrack::Explore;
                    if (ui.screen == HudScreen::Menu) track = MusicTrack::Menu;
                    else if (session.Phase() == GamePhase::GameOver || session.Phase() == GamePhase::Exploding) track = MusicTrack::None;
                    else if (session.FocusInCombat()) track = MusicTrack::Combat;
                    music.SetTrack(track);
                    music.SetDucked(ui.screen == HudScreen::Paused);
                    music.Update(frameSeconds);
                }
                // En la silla se gobierna respecto a la proa, mire donde mire la cabeza; la camara de
                // persecucion no cuenta, porque no se ve.
                controls.view = seated ? Quatd{} : viewOrbit;

                for (const Options::TimedCommand& c : options.timedCommands)
                    if (c.frame == static_cast<int>(rendered)) std::printf("[f%llu] > %s\n%s\n", static_cast<unsigned long long>(rendered), c.text.c_str(), engine.Commands().Execute(c.text).c_str());
                const auto now = Clock::now();
                const double realSeconds = std::min(std::chrono::duration<double>(now - last).count(), 0.05);
                frameSeconds = realSeconds;
                last = now;
                const double stepSeconds = ui.screen == HudScreen::Playing ? realSeconds : 0.0;
                if (options.fixedStep) session.StepFixed(stepSeconds, controls, static_cast<float>(options.width) * 0.5f);
                else session.Step(stepSeconds, controls, static_cast<float>(options.width) * 0.5f);
                // En loopback, el paso de arriba solo ha mandado el mando: ahora avanza el servidor y la
                // replica aplica lo que le llega. En pausa el servidor no avanza, pero sigue contando lo que hay.
                if (host) {
                    // "nave ver", "jugador ver", F2 y F3 cambian el foco de la partida de verdad: la conexion de
                    // este proceso pasa a ver y mandar como ese jugador.
                    if (!remote) host->Follow(localServerEnd.get(), authority.FocusPlayer());
                    // Con la partida abierta a la red, el servidor no se para aunque el anfitrion este en pausa;
                    // sin abrir, y con el jugador en la partida de otro, este mundo espera.
                    const double serverSeconds = host->Hosting() ? realSeconds : remote ? 0.0 : stepSeconds;
                    host->Update(serverSeconds, static_cast<float>(options.width) * 0.5f);
                    if (serverSeconds <= 0.0 && !remote) host->SendSnapshots();
                }
                if (client) {
                    client->Update();
                    const bool dropped = client->Refused() || (clientLink && !clientLink->Open());
                    if (dropped && remote) {
                        leaveRemote(client->Refused() ? "No se pudo entrar: " + client->Refusal() : "Se perdió la conexión con " + remoteName + ".");
                        ui.screen = HudScreen::Paused;
                        ui.page = MenuPage::Network;
                        SDL_SetWindowRelativeMouseMode(window, false);
                    } else if (dropped && !host) {
                        std::printf("El servidor ha cerrado la conexión%s%s\n", client->Refused() ? ": " : ".", client->Refusal().c_str());
                        running = false;
                    }
                }
                // Con la instantanea de este fotograma ya aplicada: nave y planetas, del mismo paso.
                session.PresentReplica(static_cast<float>(options.width) * 0.5f);
                // Lo que ensena la pagina de red del menu.
                if (search.valid() && search.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
                    ui.net.games.clear();
                    for (const LanGame& g : search.get()) {
                        if (host && host->Hosting() && g.port == host->Port() && g.name == "Partida de " + playerName) continue;  // la mia no
                        ui.net.games.push_back({g.name, g.address, g.port, g.players, g.maxPlayers, g.mode});
                    }
                    ui.net.searching = false;
                    ui.net.searched = true;
                }
                ui.net.available = host != nullptr && NetworkAvailable();
                ui.net.hosting = host && host->Hosting();
                ui.net.port = host ? host->Port() : 0;
                ui.net.guests = host ? std::max(host->Clients() - (remote ? 0 : 1), 0) : 0;
                ui.net.joined = remote || (!host && client);
                ui.net.canLeave = remote;
                ui.net.where = remote ? remoteName : options.connect;
                // Con --frames, cada cambio de paso del tutorial se anota con el tiempo real que lleva la partida.
                if (options.frames > 0 && session.Conversation().Step() != lastTutorialStep) {
                    lastTutorialStep = session.Conversation().Step();
                    std::printf("[f%llu, %.1f s reales] Tutorial: paso %zu\n", static_cast<unsigned long long>(rendered), std::chrono::duration<double>(now - start).count(), lastTutorialStep);
                }
                if (options.frames > 0 && !session.Log().empty() && session.Log().back() != lastLogLine) {
                    lastLogLine = session.Log().back();
                    std::printf("[f%llu, %.1f s reales] Registro: %s\n", static_cast<unsigned long long>(rendered), std::chrono::duration<double>(now - start).count(), lastLogLine.c_str());
                }
                // Un objetivo del tutorial cumplido suena; el destello lo pinta la interfaz.
                if (session.Conversation().Completions() != tutorialDone) {
                    tutorialDone = session.Conversation().Completions();
                    sounds.Play(UiSound::Confirm);
                }
                if (authority.TakeSaveDeletion() && !savePath.empty()) {
                    DeleteGame(savePath);
                    saved.reset();
                    ui.savedGame.clear();
                    playing = false;  // no queda nada que guardar hasta empezar otra vez
                }
                if (session.Phase() == GamePhase::Flying && ModeInfo(session.Mode()).permadeath && !playing && ui.screen == HudScreen::Playing) playing = true;
                if (authority.TakeSaveRequest()) writeGame();

                // Camara de persecucion: detras y algo por encima de una nave de 1,2 km.
                int width = options.width, height = options.height;
                SDL_GetWindowSizeInPixels(window, &width, &height);
                const ShipState& ship = session.Ship();
                const bool alive = session.Phase() == GamePhase::Flying;
                const Vec3d center = alive ? ship.position : session.WreckPosition();
                camera.SetViewport(width, height, static_cast<float>(width) * 0.5f, kNearPlaneKm);
                if (!cameraReady) {
                    smoothed = ship.orientation;
                    cameraReady = true;
                }
                // Con el boton derecho, la camara da vueltas alrededor de la nave. Al perderla,
                // se aleja para ver como se deshace.
                // Apagada, la camara se aparta despacio y rodea la nave mientras se queda a oscuras.
                const bool adrift = !alive && session.ShutDown();
                const double age = session.WreckAge();
                double reach = alive ? viewDistance : adrift ? viewDistance * 0.6 + std::min(age, 14.0) * 0.12 : viewDistance + std::min(age, 6.0) * 0.9;
                const Quatd drift = alive ? Quatd{} : adrift ? Quatd::FromAxisAngle({0, 1, 0}, -(age * 0.035 + 0.9)) * Quatd::FromAxisAngle({1, 0, 0}, -0.25 + std::min(age, 14.0) * 0.012)
                                                             : Quatd::FromAxisAngle({0, 1, 0}, -(age * 0.08 + 0.5));
                // La camara no va clavada al casco: lo sigue con un poco de retraso, y asi los giros
                // y los cambios de orbita se ven suaves. El avance sigue siendo el mismo. A la deriva
                // no sigue el giro de la nave: la deja dar vueltas delante.
                Quatd follow = adrift ? smoothed : ship.orientation;
                if (follow.x * smoothed.x + follow.y * smoothed.y + follow.z * smoothed.z + follow.w * smoothed.w < 0.0) follow = Quatd{-follow.x, -follow.y, -follow.z, -follow.w};
                const double blend = 1.0 - std::exp(-realSeconds / 0.22);
                Quatd mixed;
                mixed.x = smoothed.x + (follow.x - smoothed.x) * blend;
                mixed.y = smoothed.y + (follow.y - smoothed.y) * blend;
                mixed.z = smoothed.z + (follow.z - smoothed.z) * blend;
                mixed.w = smoothed.w + (follow.w - smoothed.w) * blend;
                smoothed = mixed.Normalized();
                const Quatd chase = smoothed * viewOrbit * drift;
                // De cerca, la camara se para fuera del casco: se ven las piezas de cerca sin meterse
                // dentro. Un rayo desde lejos hacia el centro dice hasta donde sobresale la nave por
                // ese lado; solo se repite cuando la vista gira.
                if (alive) {
                    const Vec3d back = chase.ToMatrix().TransformDirection(Vec3d{0.0, -0.26, -1.0});
                    const double along = Length(back);  // la camara queda a reach * along del centro
                    if (viewDistance * along < rules.ship.bow * 1.6 + 0.1) {
                        const Vec3f look(Normalize(ship.orientation.Conjugate().ToMatrix().TransformDirection(back)));
                        if (Dot(look, hullLook) < 0.9995f) {
                            hullLook = look;
                            const double hull = layer.HullReach(look) * 0.001;
                            hullFloor = hull > 0.0 ? (hull * 1.08 + 0.06) / along : 0.0;  // a 60 m o mas del casco
                        }
                    } else {
                        hullLook = Vec3f{0, 0, 0};
                        hullFloor = 0.0;
                    }
                    reach = std::max(reach, hullFloor);
                }
                const Vec3d offset = chase.ToMatrix().TransformDirection(Vec3d{0.0, -reach * 0.26, -reach});
                camera.SetPosition(center + offset);
                camera.SetOrientation(Quatf::Cast(chase * Quatd::FromAxisAngle({1, 0, 0}, -(std::atan(0.26) + 0.08))));
                // Radar manual: enfocando una silueta, la camara pasa delante de la proa (para que el
                // casco no tape), mira hacia ella y cierra el campo hasta 5 aumentos segun avanza el
                // enfoque. Entra y sale en un tercio de segundo, mezclando posicion y giro.
                {
                    // Solo con la camara de persecucion: a pie, en la silla del modo realista o en el menu, no.
                    const bool chaseView = alive && ui.screen == HudScreen::Playing && !session.OnFoot() &&
                                           !(session.Mode() == GameModeId::Realistic && session.PlayerCount() <= 1);
                    const std::optional<Vec3d> focusAt = chaseView ? session.SilhouetteFocusPosition() : std::nullopt;
                    if (focusAt && Length(*focusAt - ship.position) > 1.0) {
                        focusDirection = Normalize(*focusAt - ship.position);
                        focusLook = CameraLooking(focusDirection);
                    }
                    const double goal = focusAt ? 1.0 : 0.0;
                    focusBlend += (goal - focusBlend) * (1.0 - std::exp(-realSeconds / 0.12));
                    if (std::abs(goal - focusBlend) < 1e-3) focusBlend = goal;
                    if (!chaseView) focusBlend = 0.0;
                    if (focusBlend > 0.0) {
                        const double b = focusBlend * focusBlend * (3.0 - 2.0 * focusBlend);  // suave al entrar y al salir
                        const Vec3d eye = ship.position + focusDirection * (rules.ship.bow * 2.0 + 0.3);
                        camera.SetPosition(camera.Position() + (eye - camera.Position()) * b);
                        Quatd from = Quatd::Cast(camera.Orientation()), to = focusLook;
                        if (from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w < 0.0) to = Quatd{-to.x, -to.y, -to.z, -to.w};
                        Quatd blend;
                        blend.x = from.x + (to.x - from.x) * b;
                        blend.y = from.y + (to.y - from.y) * b;
                        blend.z = from.z + (to.z - from.z) * b;
                        blend.w = from.w + (to.w - from.w) * b;
                        camera.SetOrientation(Quatf::Cast(blend.Normalized()));
                        const double zoom = 1.0 + 4.0 * b * std::clamp(session.SilhouetteFocusing() ? session.SilhouetteFocusProgress() * 1.4 : 1.0, 0.0, 1.0);
                        camera.SetViewport(width, height, static_cast<float>(width * 0.5 * zoom), kNearPlaneKm);
                    }
                }
                // Recien declarado un punto de interes, se fija como objetivo: Ir lleva a el. Al cargar
                // o al cambiar de partida la cuenta salta sin enfoque: solo se toma nota.
                if (session.InterestCount() != interestSeen) {
                    if (interestSeen >= 0 && session.InterestCount() == interestSeen + 1) {
                        for (const Anomaly& a : session.Anomalies())
                            if (a.id == session.Interest() && a.revealed) target = {Kind::Anomaly, a.system, a.id};
                        sounds.Play(UiSound::Confirm);
                    }
                    interestSeen = session.InterestCount();
                }
                // En el menu la nave no se ve: la camara se aparta y, como un telescopio en la
                // Tierra, sigue la nebulosa entera, lejos, con un vaiven lento de seguimiento.
                layer.SetTelescope(ui.screen == HudScreen::Menu, menuBackdrop != kNoTexture);
                backend.SetFlatBackdrop(ui.screen == HudScreen::Menu ? menuBackdrop : kNoTexture);
                if (ui.screen == HudScreen::Menu) {
                    const double clock = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
                    const Quatd pan = Quatd::FromAxisAngle({0, 1, 0}, 0.6 + 0.02 * std::sin(clock * 0.021)) * Quatd::FromAxisAngle({1, 0, 0}, -0.12 + 0.012 * std::sin(clock * 0.033));
                    const Vec3d ahead = pan.ToMatrix().TransformDirection(Vec3d{0.0, 0.0, 1.0});
                    camera.SetPosition(center - ahead * 2.0e5);
                    camera.SetOrientation(Quatf::Cast(pan));
                }
                // Modo cinematica: tras un impacto en el blanco, la camara lo rodea mirando al golpe.
                Vec3d shotEye;
                Quatd shotLook;
                if (session.CinematicShot(shotEye, shotLook)) {
                    camera.SetPosition(shotEye);
                    camera.SetOrientation(Quatf::Cast(shotLook));
                }
                if (session.OnFoot()) {
                    // A pie: la cabeza mira con el raton; en tercera persona, la camara va detras y no
                    // atraviesa las paredes.
                    const HumanoidState& me = session.Player();
                    // En el mundo arriba es -Y: inclinar hacia abajo es girar en negativo sobre X.
                    const Quatd look = Quatd::FromAxisAngle({0, 1, 0}, me.yaw) * Quatd::FromAxisAngle({1, 0, 0}, -me.pitch);
                    const Vec3d eye = me.position + Vec3d{0, session.PersonRules().eyeHeight, 0};
                    Vec3d at = eye;
                    if (!session.FirstPerson()) {
                        const Vec3d back{-std::sin(me.yaw) * std::cos(me.pitch) * 3.2, 0.5 + std::sin(me.pitch) * 3.2, -std::cos(me.yaw) * std::cos(me.pitch) * 3.2};
                        at = eye + back * ClearRay(eye, eye + back, session.Deck().area, 0.25);
                    }
                    camera.SetPosition(session.DeckPoint(at));
                    camera.SetOrientation(Quatf::Cast(session.DeckRotation() * look));
                }
                // Modo realista, a solas: a los mandos se esta sentado en la silla del capitan, mirando
                // por el ventanal. La interfaz sale en los hologramas y lo de los lados y detras, en las
                // pantallas de las camaras.
                const bool cockpit = session.Mode() == GameModeId::Realistic && session.PlayerCount() <= 1 && !session.OnFoot() && session.Phase() == GamePhase::Flying &&
                                     ui.screen == HudScreen::Playing;
                layer.SetCockpit(cockpit);
                if (seated && !cockpit) headYaw = headPitch = 0.0;  // al volver a sentarse, se mira a proa
                seated = cockpit;
                if (cockpit) {
                    // Primero media vuelta (la cubierta mira a popa), luego la cabeza: de lado y despues
                    // arriba o abajo. En los ejes de la camara, girar en positivo sobre X baja la vista;
                    // de serie se mira algo hacia abajo.
                    const Vec3d eye = session.ShipInterior().chair + Vec3d{0, 1.2, 0.12};
                    const Quatd look = Quatd::FromAxisAngle({0, 1, 0}, kPi + headYaw) * Quatd::FromAxisAngle({1, 0, 0}, 0.07 + headPitch);
                    camera.SetPosition(session.ShipDeckPoint(eye));
                    camera.SetOrientation(Quatf::Cast(session.ShipDeckRotation() * look));
                }

                // Modo foto: la camara va en el ojo de la nave, mirando a proa (la orden "foto" la gira hacia el astro).
                if (session.photo && alive && ui.screen == HudScreen::Playing) {
                    camera.SetPosition(ship.position);
                    camera.SetOrientation(Quatf::Cast(ship.orientation));
                }

                // Con clics simulados el raton esta donde el ultimo que ya ocurrio, o el primero.
                bool simulated = false, simulatedClick = false;
                float mouseX = 0, mouseY = 0;
                for (const Options::Click& c : options.clicks) {
                    if (c.frame > static_cast<int>(rendered) && simulated) break;
                    simulated = true;
                    mouseX = c.x;
                    mouseY = c.y;
                    simulatedClick = simulatedClick || c.frame == static_cast<int>(rendered);
                }
                ui.clicked = clicked || simulatedClick;
                ui.mouseDown = simulatedClick;
                if (!simulated) ui.mouseDown = (SDL_GetMouseState(&mouseX, &mouseY) & SDL_BUTTON_LMASK) != 0;
                // Soltada la barra (o fuera del editor), el aspecto que ha quedado se guarda y se envia.
                if (!ui.mouseDown) cardDragging = 0;
                if (ui.avatarDrag >= 0 && (!ui.mouseDown || ui.page != MenuPage::Avatar)) {
                    ui.avatarDrag = -1;
                    applyLook(ui.settings.look);
                }
                ui.mouseX = mouseX;
                ui.mouseY = mouseY;
                ui.cursor = cursor || ui.wheel || ui.atlas.open || ui.screen != HudScreen::Playing || session.Phase() == GamePhase::GameOver;
                ui.consoleOpen = consoleOpen;
                // El modo del raton sigue al estado real: la orden de entrar o salir a pie puede
                // aplicarse despues de pulsar la tecla, y el raton se quedaba con el modo de la nave.
                if (options.frames == 0) {
                    const bool wantRelative = flying() || walking();
                    if (SDL_GetWindowRelativeMouseMode(window) != wantRelative) SDL_SetWindowRelativeMouseMode(window, wantRelative);
                }
                const double clockBefore = ui.clock;
                ui.clock = std::chrono::duration<double>(now - start).count();
                ui.pageClock += ui.clock - clockBefore;
                if (!session.CanRefit()) ui.workshop = false;  // al soltarse, el taller se cierra
                hud.Set(&session, &camera, &target, ui);

                const World& world = session.GetWorld();
                const Vec3d absolute = ship.position + world.origin;
                const Vec3f fogDrift(Vec3d{std::fmod(absolute.x / 3.0e8, 16.0), std::fmod(absolute.y / 3.0e8, 16.0), std::fmod(absolute.z / 3.0e8, 16.0)});
                // Se dibuja el mundo de la burbuja donde esta la nave que se lleva, con los mismos ajustes.
                Engine& view = session.ViewEngine();
                if (&view != &engine) {
                    view.Post() = engine.Post();
                    view.Lod() = engine.Lod();
                }
                // En el menu (telescopio) no hay niebla: se esta fuera de la nebulosa, mirandola de lejos.
                const bool photoSky = session.photo && ui.screen == HudScreen::Playing;
                view.SetFog(ui.screen == HudScreen::Menu || photoSky ? 0.0f : static_cast<float>(session.Visibility()), fog, fogDrift);
                view.SetClearColor(ui.screen == HudScreen::Menu ? Color{0.022f, 0.008f, 0.020f, 1.0f} : photoSky ? Color{0.0f, 0.0f, 0.0f, 1.0f} : fog);
                {
                    // La nebulosa es una nube alrededor: la camara se mueve dentro de una baldosa de
                    // ruido de 12 veces la visibilidad tipica. Se cuenta en double para no temblar.
                    const double tile = rules.world.fogDistance * 12.0;
                    const Vec3d cameraAbsolute = camera.Position() + world.origin;
                    const auto wrap = [&](double v) { const double x = v / tile; return static_cast<float>(x - std::floor(x)); };
                    session.ViewEngine().SetFogCloud(Vec3f{wrap(cameraAbsolute.x), wrap(cameraAbsolute.y), wrap(cameraAbsolute.z)}, static_cast<float>(tile));
                }
                session.ViewEngine().SetFogRamp(NebulaRamp(), session.NebulaTone());

                // Curvatura: cuanto mas cerca de c, mas se concentra el cielo por delante.
                const double beta = std::min(ship.speed / kLightSpeed, 0.9999);
                const bool hyper = ship.speed > kLightSpeed;
                // Primero la lente se traga la vista; al cerrarse, las estrellas se vuelven lineas.
                const float forming = static_cast<float>(std::clamp((ship.warpCharge - 0.75) / 0.25, 0.0, 1.0));
                const float aberration = std::max(hyper ? 40.0f : static_cast<float>(std::sqrt((1.0 + beta) / (1.0 - beta))), 1.0f + forming * 6.0f);
                const float warp = alive ? std::max(hyper ? 1.0f : static_cast<float>(std::clamp((beta - 0.04) / 0.5, 0.0, 1.0)), forming) : 0.0f;
                const float blackout = forming * (1.0f - static_cast<float>(std::clamp(beta / 0.5, 0.0, 1.0)));
                // Se usa el rumbo de la burbuja, que siempre cambia suave, y un eje que la acompana
                // sin saltos. Con un eje fijo, las lineas se recolocaban de golpe en ciertos angulos.
                warpUp = TransportUp(warpUp, ship.warpHeading);
                const Vec3f forward = camera.ViewRotation().TransformDirection(Vec3f(ship.warpHeading));
                const Vec3f lineUp = camera.ViewRotation().TransformDirection(Vec3f(warpUp));
                const float params[12] = {forward.x, forward.y, forward.z, static_cast<float>(width) * 0.5f, aberration, hyper ? 2.4f : 1.2f, blackout, 0.0f, lineUp.x, lineUp.y, lineUp.z, 0.0f};
                backend.SetPostEffectParams(warpEffect, params);
                backend.SetPostEffect(warpEffect, warp > 0.005f, warp);

                // El punto de mira va en la imagen final: asi puede invertir lo que tiene debajo.
                // Fuera de la pantalla (o detras de la camara) la marca se queda en el borde, con una
                // flecha hacia donde esta, y la linea entre las dos sigue dibujada.
                const float reticleScale = std::clamp(static_cast<float>(height) / 900.0f, 0.7f, 2.0f);
                const auto place = [&](const Vec3d& direction, float& x, float& y) -> float {
                    const Vec3f v = camera.ViewRotation().TransformDirection(Vec3f(direction));
                    const float halfW = static_cast<float>(width) * 0.5f, halfH = static_cast<float>(height) * 0.5f;
                    const ScreenPoint p = camera.WorldToScreen(ship.position + direction * 1.0e6);
                    if (p.visible && p.x >= 0.0f && p.y >= 0.0f && p.x < static_cast<float>(width) && p.y < static_cast<float>(height)) {
                        x = p.x;
                        y = p.y;
                        return 1.0f;
                    }
                    float dx = v.x, dy = v.y;
                    if (v.z > 0.0f) {
                        dx = p.x - halfW;
                        dy = p.y - halfH;
                    }
                    const float length = std::sqrt(dx * dx + dy * dy);
                    if (length < 1e-6f) {
                        dx = 0.0f;
                        dy = 1.0f;
                    }
                    const float margin = 34.0f * reticleScale;
                    const float t = std::min((halfW - margin) / std::max(std::abs(dx), 1e-6f), (halfH - margin) / std::max(std::abs(dy), 1e-6f));
                    x = halfW + dx * t;
                    y = halfH + dy * t;
                    return 2.0f;
                };
                float noseX = 0, noseY = 0, aimX = 0, aimY = 0;
                const float noseShown = place(Heading(ship), noseX, noseY), aimShown = place(AimHeading(ship), aimX, aimY);
                const bool apart = std::abs(noseX - aimX) + std::abs(noseY - aimY) > 4.0f;
                const float reticle[12] = {noseX, noseY, aimX, aimY, reticleScale, noseShown, aimShown, apart ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
                backend.SetPostEffectParams(reticleEffect, reticle);
                backend.SetPostEffect(reticleEffect, alive && ui.screen == HudScreen::Playing && !session.OnFoot() && !cockpit && !session.photo && !session.cinema, cursor ? 0.55f : 1.0f);

                // Las camaras de la nave, por turnos: babor, popa y estribor. Cada una asoma por fuera del
                // casco y mira hacia su lado. Solo sirven para ubicarse: se refresca una cada 1/12 s (cada
                // monitor, 4 veces por segundo; cada vista cuesta unos 10 ms), y a pie solo dentro del puente, donde se ven. Armar
                // otra vista entera cada fotograma costaba dos tercios de los FPS (todo en el procesador).
                const char* pinned = std::getenv("EPS_CAM_DEBUG");  // pruebas: siempre esa camara, vista en grande
                const bool onBridge = session.OnFoot() && session.Aboard() && !session.ShipInterior().modules.empty() &&
                                      session.Player().position.z < session.ShipInterior().modules.front().z;  // el puente acaba en su z
                const double nowCamera = std::chrono::duration<double>(now - start).count();
                const bool cameraDue = pinned || nowCamera - lastCamera >= 1.0 / 12.0;
                if (cameraDue && ui.settings.graphics.shipCameras && session.Mode() == GameModeId::Realistic && (cockpit || onBridge)) {
                    lastCamera = nowCamera;
                    const int slot = pinned ? std::clamp(std::atoi(pinned), 0, 2) : cameraTurn++ % 3;
                    // En la cubierta babor es -X y popa +Z. Cada camara va en un mastil sobre el casco de
                    // su lado; las de los costados miran hacia fuera y algo hacia popa, con el casco en
                    // el borde de la imagen, y la de popa mira atras por encima de los motores.
                    static const double sides[3] = {-1.5707963, 0.0, 1.5707963};
                    const Vec3d out{std::sin(sides[slot]), 0.0, std::cos(sides[slot])};
                    const Vec3f local(Vec3d{-out.x, 0.0, -out.z});  // en los ejes de la nave, la cubierta va girada media vuelta
                    const bool rear = slot == 1;
                    // La de popa va sobre el lomo, a media distancia de la popa, por encima del casco: los
                    // motores quedan abajo en la imagen y detras se ve lo que viene.
                    const double reach = layer.HullReach(local);
                    const Vec3d spot = rear ? out * (reach * 0.55) + Vec3d{0.0, static_cast<double>(layer.HullReach(Vec3f{0, -1, 0})) + 40.0, 0.0} : out * (reach + 12.0) + Vec3d{0.0, 14.0, 0.0};
                    const double yaw = sides[slot] * (55.0 / 90.0);
                    const double down = rear ? 0.2 : 0.16;
                    Camera view = camera;
                    view.SetViewport(kCameraW, kCameraH, static_cast<float>(kCameraW) * 0.5f / std::tan(0.61f), kNearPlaneKm);
                    view.SetPosition(session.ShipDeckPoint(spot));
                    view.SetOrientation(Quatf::Cast(session.ShipDeckRotation() * Quatd::FromAxisAngle({0, 1, 0}, yaw) * Quatd::FromAxisAngle({1, 0, 0}, down)));
                    layer.SetCameraPass(true);
                    session.ViewEngine().Build(view, ui.clock, cameraPacket);
                    layer.SetCameraPass(false);
                    backend.RenderView(cameraPacket, slot);
                    if (std::getenv("EPS_CAM_DEBUG") && slot == std::atoi(std::getenv("EPS_CAM_DEBUG"))) {
                        camera.SetPosition(view.Position());
                        camera.SetOrientation(view.Orientation());
                        layer.SetCameraPass(true);
                    }
                }

                // En el anillo (Recorrido.h): se anda por el vestibulo y el apartamento; el ojo es el del avatar, que
                // va en los ejes del anillo (x = X del apartamento, y arriba, z = Y). Al volver al casco, se sale.
                const bool inRing = session.InRing() && assets.apartment;
                if (inRing) {
                    const eps::HumanoidState& me = session.Player();
                    apartmentOn = true;
                    apartmentView.eye = {me.position.x, -(me.position.y + session.PersonRules().eyeHeight), me.position.z};
                    apartmentView.yawDegrees = me.yaw * 180.0 / std::numbers::pi;
                    apartmentView.pitchDegrees = -me.pitch * 180.0 / std::numbers::pi;
                } else if (wasInRing) {
                    apartmentOn = false;
                }
                wasInRing = inRing;
                if (apartmentOn && assets.apartment && std::getenv("EPS_APTO_FEED")) {
                    // Pruebas: en pantalla, lo que ve la camara del ventanal (a la resolucion de la pantalla).
                    Camera outside = apartmentView.WindowCamera(layer, ui.clock, width, height);
                    layer.SetCameraPass(true);
                    session.ViewEngine().Build(outside, ui.clock, packet);
                    layer.SetCameraPass(false);
                    std::printf("Apartamento: %s\n", apartmentView.SunInside() ? "entra el sol" : "sin sol");
                } else if (apartmentOn && assets.apartment) {
                    // El ventanal: la camara de fuera, a pocos fotogramas por segundo. El anillo gira (las piezas de la
                    // nave en la vista) y la sala se arma aparte, sin la escena de fuera.
                    const TextureId windowFeed = backend.ViewTexture(kWindowView, kWindowW, kWindowH);
                    if (lastWindow < 0.0 || ui.clock - lastWindow >= 1.0 / kWindowFps || ui.clock < lastWindow) {
                        lastWindow = ui.clock;
                        Camera outside = apartmentView.WindowCamera(layer, ui.clock, kWindowW, kWindowH);
                        // La vista cine esconde la propia nave; por el ventanal se ve siempre.
                        const bool cinema = session.cinema;
                        session.cinema = false;
                        layer.SetCameraPass(true);
                        session.ViewEngine().Build(outside, ui.clock, windowPacket);
                        layer.SetCameraPass(false);
                        session.cinema = cinema;
                        backend.RenderView(windowPacket, kWindowView);
                    }
                    Camera inside = camera;
                    inside.SetViewport(width, height, static_cast<float>(width) * 0.5f / std::tan(0.75f), kNearPlaneKm);
                    apartmentView.Build(layer, *assets.apartment, ui.clock, windowFeed, session.WindowShuttersClosed(), inside, packet);
                    packet.frameNumber = rendered;
                    if (std::getenv("EPS_APTO_LOG")) {
                        const Vec3d beam = apartmentView.BeamDirection();
                        std::printf("Apartamento: %s, haz %.2f %.2f %.2f\n", apartmentView.SunInside() ? "entra el sol" : "sin sol", beam.x, beam.y, beam.z);
                    }
                } else {
                    session.ViewEngine().Build(camera, ui.clock, packet);
                }
                layer.SetCameraPass(false);
                // El suavizado temporal sigue lo cercano con la nave del jugador (en el apartamento no hay).
                packet.hasAnchor = !apartmentOn || !assets.apartment;
                packet.anchorPosition = session.Ship().position;
                packet.anchorOrientation = session.Ship().orientation;

                // La esfera de la ventana de analisis es la real, con su superficie y su giro.
                packet.hasMiniature = false;
                const bool atlasBody = ui.atlas.open && ui.atlas.astro && !ui.atlas.table;
                const TargetRef shown3d = atlasBody ? ui.atlas.selected : target;
                if ((ui.analysis || atlasBody) && ui.screen == HudScreen::Playing && session.Scanned(shown3d) && (shown3d.kind == Kind::Star || shown3d.kind == Kind::Planet)) {
                    const Body* body = nullptr;
                    if (shown3d.kind == Kind::Star) {
                        const SystemState& state = world.state[static_cast<std::size_t>(shown3d.system)];
                        if (static_cast<std::size_t>(shown3d.index) < state.starBodies.size() && state.starBodies[static_cast<std::size_t>(shown3d.index)] >= 0) body = &world.bodies[static_cast<std::size_t>(state.starBodies[static_cast<std::size_t>(shown3d.index)])];
                    } else {
                        for (const int index : world.state[static_cast<std::size_t>(shown3d.system)].bodies) {
                            const Body& candidate = world.bodies[static_cast<std::size_t>(index)];
                            if (candidate.data == shown3d.index) body = &candidate;
                        }
                    }
                    if (body && body->renderable >= 0 && world.renderables[static_cast<std::size_t>(body->renderable)].surface >= 0) {
                        Renderable shown = world.renderables[static_cast<std::size_t>(body->renderable)];
                        shown.spinPhase = ui.clock * 0.25;
                        shown.spinRate = 0.0;
                        AnalysisLayout layout = ComputeAnalysis(width, height);
                        if (atlasBody) {
                            const AtlasLayout atlas = ComputeAtlas(width, height, ui.atlas.zoom);
                            layout.miniX = atlas.miniX;
                            layout.miniY = atlas.miniY;
                            layout.miniSize = atlas.miniSize;
                        }
                        constexpr float kDistance = 3.2f;
                        const float focal = static_cast<float>(layout.miniSize) * 1.25f;
                        const Quatf viewer = atlasBody ? Quatf::FromAxisAngle({1, 0, 0}, static_cast<float>(-ui.atlas.pitch)) * Quatf::FromAxisAngle({0, 1, 0}, static_cast<float>(-ui.atlas.yaw)) : Quatf::FromAxisAngle({1, 0, 0}, -0.3f);
                        SphereInstance& m = packet.miniature;
                        m = SphereInstance{};
                        m.viewCenter = {0, 0, kDistance};
                        m.radius = 1.0f;
                        m.viewToBody = BodyOrientation(shown, 0.0).Conjugate() * viewer;
                        // Luz de lado: el relieve solo se ve con sombras largas.
                        m.lightDirection = body->isStar ? Vec3f{} : Normalize(Vec3f{-0.86f, -0.34f, -0.38f});
                        m.pixelRadius = SilhouettePixels(1.0f, kDistance, focal);
                        m.detail = SurfaceDetail(focal / (kDistance - 1.0f), config.lod);
                        m.seed = shown.seed;
                        m.distance = kDistance;
                        m.surface = static_cast<std::uint16_t>(shown.surface);
                        packet.hasMiniature = true;
                        packet.miniatureX = layout.miniX;
                        packet.miniatureY = layout.miniY;
                        packet.miniatureSize = layout.miniSize;
                        packet.miniatureFocalPx = focal;
                    }
                }

                ui.atlas.realSphere = atlasBody && packet.hasMiniature;

                // Una estrella del mapa lleva su corona: el mismo calculo que en el juego, atenuado
                // para que el disco se siga viendo. Va aunque su superficie no este en memoria.
                packet.miniatureCorona = false;
                if (atlasBody && ui.screen == HudScreen::Playing && shown3d.kind == Kind::Star && session.Scanned(shown3d) && shown3d.system >= 0 &&
                    static_cast<std::size_t>(shown3d.system) < world.systems.size() && shown3d.index < world.systems[static_cast<std::size_t>(shown3d.system)]->StarCount()) {
                    const astro::StarData& star = world.systems[static_cast<std::size_t>(shown3d.system)]->StarAt(shown3d.index);
                    if (star.kind != astro::StarClass::BlackHole) {
                        const AtlasLayout atlas = ComputeAtlas(width, height, ui.atlas.zoom);
                        constexpr float kDistance = 3.2f;  // la misma de la miniatura
                        packet.miniatureX = atlas.miniX;
                        packet.miniatureY = atlas.miniY;
                        packet.miniatureSize = atlas.miniSize;
                        packet.miniatureFocalPx = static_cast<float>(atlas.miniSize) * 1.25f;
                        packet.miniature.viewCenter = {0, 0, kDistance};
                        packet.miniature.radius = 1.0f;
                        packet.miniatureCorona = true;
                        packet.coronaX = static_cast<int>(atlas.viewX);
                        packet.coronaY = static_cast<int>(atlas.viewY);
                        packet.coronaW = static_cast<int>(atlas.viewW);
                        packet.coronaH = static_cast<int>(atlas.viewH);
                        packet.coronaColor = astro::BlackbodyColor(star.temperature);
                        packet.coronaIntensity = 0.7f;
                        packet.coronaSeed = static_cast<float>(shown3d.system * 7 + shown3d.index) * 3.7f;
                        packet.coronaView = (Quatf::FromAxisAngle({1, 0, 0}, static_cast<float>(-ui.atlas.pitch)) * Quatf::FromAxisAngle({0, 1, 0}, static_cast<float>(-ui.atlas.yaw))).Conjugate();
                    }
                }

                // --restos S: la captura cae S segundos reales despues de morir o apagarse la nave, vaya el
                // juego a los fotogramas por segundo que vaya.
                const bool wreckReached = options.wreckStop >= 0.0 && session.Phase() != GamePhase::Flying && session.Phase() != GamePhase::Away && session.WreckAge() >= options.wreckStop;
                const bool lastFrame = options.frames > 0 && (static_cast<int>(rendered) + 1 >= options.frames || wreckReached);
                if (lastFrame && !options.screenshot.empty()) backend.RequestScreenshot(options.screenshot);
                // Desde la silla, la interfaz de vuelo va a los hologramas; con un menu, el cursor o la
                // consola abiertos, a la pantalla como siempre.
                backend.SetOverlayToTexture(cockpit && !ui.cursor && !consoleOpen);
                // En el menu del visor el holograma cambia de color segun la nebulosa de detras; la
                // eleccion de interfaz es plana y el editor de aspecto ensena sus colores de verdad.
                backend.SetAdaptiveOverlay(ui.screen == HudScreen::Menu && ui.page != MenuPage::Interface && ui.page != MenuPage::Avatar && !consoleOpen);
                // El editor de aspecto: el tripulante de Blender, girando despacio, en la vista 3. En el
                // holograma brilla en cian y deja ver lo de detras; en el puente, con su luz y sus colores.
                ui.avatarImage = nullptr;
                ui.avatarMarkers.clear();
                // La pagina TARJETAS pide a la malla de la piel (para apuntar) y su propia camara.
                FurCardEdit().active = (ui.screen == HudScreen::Menu || ui.screen == HudScreen::Paused) && ui.page == MenuPage::Avatar && ui.avatarTab == AvatarTab::Hair &&
                                       ui.avatarHairPage == AvatarHairPage::Cards;
                if (!cardsFile.empty() && cardsSavedRevision != FurCardsRevision()) {
                    SaveFurCards(cardsFile);
                    cardsSavedRevision = FurCardsRevision();
                }
                if ((ui.screen == HudScreen::Menu || ui.screen == HudScreen::Paused) && ui.page == MenuPage::Avatar && CurrentAvatarRig()) {
                    backend.ViewTexture(kAvatarView, kAvatarViewPx, kAvatarViewPx);
                    const std::uint64_t key = AvatarModelKey(ui.settings.look);
                    if (!avatarPreview || key != avatarPreviewKey) {
                        if (avatarPreview)
                            for (const ModelPart& part : avatarPreview->parts) backend.ReleaseMesh(part.mesh);
                        avatarPreview = BuildAvatar(upload, ui.settings.look, "Vista del tripulante");
                        avatarPreviewKey = key;
                    }
                    if (furSwatch && (!swatchModel || key != swatchKey)) {
                        if (swatchModel)
                            for (const ModelPart& part : swatchModel->parts) backend.ReleaseMesh(part.mesh);
                        swatchModel = BuildFurSwatch(upload, ui.settings.look, "Muestra de pelaje");
                        swatchKey = key;                    }
                    const ModelRef& shown = furSwatch && swatchModel ? swatchModel : avatarPreview;
                    const bool holo = ui.avatarScene == AvatarScene::Hologram;
                    const bool cardEdit = FurCardEdit().active && !furSwatch;  // la camara del editor de tarjetas de pelo
                    Camera view;
                    view.SetViewport(kAvatarViewPx, kAvatarViewPx, (cardEdit ? FurCardEdit().viewZoom : avatarZoom == 1.0f && ui.avatarTab == AvatarTab::Face && ui.avatarPart != AvatarPart::General ? 3.2f : avatarZoom) * kAvatarViewPx * 0.5f / std::tan(0.30f), kNearPlaneKm);
                    FramePacket& a = avatarPacket;
                    a.frameNumber = rendered;
                    a.time = ui.clock;
                    a.width = view.Width();
                    a.height = view.Height();
                    a.focalPx = view.FocalPx();
                    a.nearZ = view.NearZ();
                    a.viewRotation = view.ViewRotation();
                    a.projection = view.Projection();
                    a.clearColor = {0, 0, 0, 0};  // transparente: debajo se ve el escenario de la interfaz
                    a.sky = nullptr;
                    a.skyTexture = kNoTexture;
                    a.meshes.clear();
                    a.meshBatches.clear();
                    a.pointLights.clear();
                    a.sprites.clear();
                    a.batches.clear();
                    a.spheres.clear();
                    a.lines.clear();
                    // Mira a +Z como la camara: se le da media vuelta para verle de frente.
                    // En el apartado de la columna se pone de perfil, que es como se ven las curvas.
                    const bool profile = ui.avatarTab == AvatarTab::Body && ui.avatarPart == AvatarPart::Spine;
                    const float yaw = cardEdit ? 3.14159265f + FurCardEdit().viewYaw * 0.0174532925f : avatarTurn ? 3.14159265f + *avatarTurn : 3.14159265f + (profile ? 1.5707963f : 0.0f) + (profile ? 0.15f : 0.45f) * std::sin(static_cast<float>(ui.clock) * 0.35f);
                    // La muestra: girada en Y e inclinada en X, centrada a 1 m (cabe entera en la vista; «enfoque» acerca).
                    const Quatf turn = furSwatch && swatchModel ? Quatf::FromAxisAngle({0, 1, 0}, 3.14159265f + swatchYaw) * Quatf::FromAxisAngle({1, 0, 0}, swatchPitch)
                                                                : Quatf::FromAxisAngle({0, 1, 0}, yaw);
                    const float tall = ui.settings.look.heightCm / 100.0f;
                    // La vista abarca 0,62 veces la distancia: cabe de pies a orejas, con margen.
                    // En los rasgos de la cara, la vista se acerca a la cabeza (si no hay un enfoque de prueba).
                    const bool faceClose = avatarZoom == 1.0f && ui.avatarTab == AvatarTab::Face && ui.avatarPart != AvatarPart::General;
                    // Las orejas de la liebre pasan de los 2,1 m: la vista se aleja para que quepan.
                    const float ears = ui.settings.look.race == AvatarRace::Leporid && !faceClose ? 0.17f : 0.0f;
                    const Vec3f feet = furSwatch && swatchModel ? Vec3f{0.0f, 0.0f, 1.0f} : Vec3f{0.0f, cardEdit ? tall * FurCardEdit().viewFocus : avatarFocus > 0.0f ? avatarFocus : faceClose ? tall * 0.925f : tall * (0.5f + 0.5f * ears) + 0.06f, (tall * (1.0f + ears) + 0.5f) / 0.62f};
                    const Vec3f light = Normalize(Vec3f{-0.45f, -0.75f, -0.5f});
                    // Para apuntar con el raton (editor de tarjetas) y para poner un punto en cada tarjeta.
                    pickFeet = feet;
                    pickTurn = turn;
                    pickFocal = view.FocalPx();
                    pickScale = tall / 1.8f;
                    if (cardEdit && FurCardEdit().markers) {
                        const auto spin = turn.ToMatrix();
                        for (const FurCard& card : FurCards()) {
                            const Vec3f at = feet + spin.TransformDirection(card.position * pickScale);
                            if (at.z < 0.05f) continue;
                            ui.avatarMarkers.push_back({(0.5f * kAvatarViewPx + pickFocal * at.x / at.z) / kAvatarViewPx, (0.5f * kAvatarViewPx + pickFocal * at.y / at.z) / kAvatarViewPx, card.id,
                                                        card.id == FurCardEdit().selected});
                        }
                    }
                    a.bones.clear();
                    if (!avatarPosture.empty()) {
                        if (const auto rig = CurrentAvatarRig(); rig && rig->hasMotion) a.bones = AvatarTestPalette(rig->motion.skeleton, avatarPosture, avatarPostureDegrees);
                    }
                    std::uint32_t id = 1;
                    // De cerca van todas las capas de pelaje (salvo que la orden «capaspelo» diga otra cosa); con mechones, la mitad.
                    const bool tufted = std::any_of(shown->parts.begin(), shown->parts.end(), [](const ModelPart& p) { return IsFurTuftCoat(p.coat) && p.coatMix.b < 63.5f; });  // el de textura, siempre con todas
                    const int shells = FurShellsShown(FurLayersFor(1.0e4f), tufted);
                    for (const ModelPart& part : shown->parts) {
                        if (part.coat.r > 0.5f && part.coat.r < 2.5f && part.coat.g > 0.0f && !FurLayerShown(static_cast<int>(std::lround(part.coat.g * kFurLayers)), shells)) continue;
                        MeshInstance mi;
                        mi.viewPosition = (feet + turn.ToMatrix().TransformDirection(part.position)) * 0.001f;
                        mi.scale = part.scale * 0.001f;
                        mi.rotation = turn * part.rotation;
                        mi.lightDirection = light;
                        mi.lightColor = holo ? Color{0.3f, 0.5f, 0.6f, 1.0f} : Color{1.25f, 1.1f, 0.95f, 1.0f};
                        mi.light2Direction = Normalize(Vec3f{0.7f, 0.2f, 0.6f});
                        mi.light2Color = holo ? Color{0, 0, 0, 0} : Color{0.35f, 0.4f, 0.55f, 1.0f};  // el ventanal, a la espalda
                        // Relleno calido y algo mas fuerte que a bordo, como en un retrato: aclara la cara sin
                        // borrar la oclusion de cuencas y pliegues, que es la que le da volumen.
                        mi.ambient = holo ? 0.4f : 0.30f;
                        mi.ambientColor = {0.66f, 0.57f, 0.49f, 1.0f};
                        mi.color = part.color;
                        mi.emissive = part.emissive;
                        if (holo) {
                            // Cian segun lo claro que sea cada pieza: se distinguen sin perder el tono del holograma.
                            const float lum = 0.3f * part.color.r + 0.59f * part.color.g + 0.11f * part.color.b;
                            mi.color = {0.15f + 0.25f * lum, 0.55f + 0.35f * lum, 0.9f + 0.1f * lum, 1.0f};
                            mi.emissive = 0.35f + 0.35f * lum;
                            // Opaco: el modo glow suma luz pero no deja alfa, y la vista se pega sobre la interfaz.
                            // La transparencia del holograma la pone el panel al pegar la imagen.
                        }
                        mi.boneCount = static_cast<std::uint32_t>(a.bones.size());  // todas las piezas comparten la paleta (boneFirst 0)
                        mi.id = id++;
                        mi.mesh = part.mesh;
                        mi.texture = part.texture;
                        mi.soft = part.soft;
                        mi.furCovered = part.furCover && FurLayersFor(1.0e4f) >= kFurLayers / 2;
                        mi.blinkSeed = part.blink ? 1.0f : 0.0f;
                        mi.eyeSeed = part.livingEye ? 1.0f : 0.0f;
                        if (part.livingEye) {
                            mi.surfaceA = {0.0f, part.eyeSclera.r, part.eyeSclera.g, part.eyeSclera.b};
                            mi.surfaceC = {0.0f, part.eyeShape.r, part.eyeShape.g, part.eyeShape.b};
                        }
                        if (part.coat.r > 0.0f) {
                            // Pelaje: su mapa de color va en el hueco del horneado, y la humedad de ahora.
                            mi.bake = part.bake;
                            mi.surfaceC = {part.coat.r, part.coat.g, part.coat.b, AvatarWetness()};
                            mi.surfaceB = {AvatarFurSheen(), part.coatMix.r, part.coatMix.g, part.coatMix.b};  // brillo de la hebra y el pelaje del aspecto
                            mi.surfaceA = {part.coatMark.a, part.coatMark.r, part.coatMark.g, part.coatMark.b};  // a: grosor de las marcas y zona clara
                        }
                        if (IsFurTuftCoat(part.coat) && mi.soft) {
                            MeshInstance solid = SplitFurTuft(mi);
                            solid.id = id++;
                            a.meshes.push_back(solid);
                        }
                        a.meshes.push_back(mi);
                    }
                    std::sort(a.meshes.begin(), a.meshes.end(), [](const MeshInstance& x, const MeshInstance& y) { return x.soft != y.soft ? y.soft : x.mesh != y.mesh ? x.mesh < y.mesh : x.id < y.id; });
                    for (std::uint32_t i = 0; i < a.meshes.size(); ++i) {
                        const MeshInstance& mi = a.meshes[i];
                        if (!a.meshBatches.empty() && a.meshBatches.back().mesh == mi.mesh && a.meshBatches.back().soft == mi.soft) ++a.meshBatches.back().count;
                        else a.meshBatches.push_back({i, 1, mi.mesh, mi.texture, mi.bake, false, false, mi.glow, mi.soft, FurWritesDepth(mi), mi.furCovered});
                    }
                    backend.RenderView(a, kAvatarView);
                    ui.avatarImage = backend.ViewImage(kAvatarView);
                }
                backend.Render(packet);
                ++rendered;
                if (lastFrame) running = false;
                UpdateAvatarWetness(static_cast<float>(realSeconds));

                titleClock += realSeconds;
                if (titleClock > 0.5) {
                    titleClock = 0;
                    SDL_SetWindowTitle(window, ("Epsilon Infinite | " + std::to_string(static_cast<int>(static_cast<double>(rendered) / std::max(std::chrono::duration<double>(now - start).count(), 0.01))) + " FPS").c_str());
                }
            }

            writeGame();
            const std::chrono::duration<double> total = Clock::now() - start;
            std::printf("Driver: %s\n", backend.DriverName().c_str());
            std::printf("Fotogramas: %llu  Presentados: %llu  Media: %.1f FPS\n", static_cast<unsigned long long>(rendered), static_cast<unsigned long long>(backend.PresentedFrames()), static_cast<double>(rendered) / total.count());
            std::printf("Mallas: %zu  Esferas: %zu  Sprites: %zu  Lineas: %zu  Nubes: %zu\n", packet.stats.meshesVisible, packet.stats.spheresVisible, packet.stats.spritesVisible, packet.stats.linesVisible, packet.nebulae.size());
            std::printf("Muestreadores: pico %u de %u por command buffer  Cortes: %llu\n", backend.SamplerPeak(), SdlGpuBackend::kSamplerHeap, static_cast<unsigned long long>(backend.CommandBufferSplits()));
            if (options.diagnostic) {
                const double fps = static_cast<double>(rendered) / total.count();
                std::printf("Resultado: %.0f FPS en calidad Baja. %s\n", fps,
                            fps >= 60.0 ? "Fluido: sobra para jugar." : fps >= 30.0 ? "Jugable." : fps >= 20.0 ? "Justo: se notará lento." : "Demasiado lento para jugar bien.");
            }
            for (const std::string& line : session.Log()) std::printf("Registro: %s\n", line.c_str());
            if (!backend.LastError().empty()) std::printf("Ultimo error: %s\n", backend.LastError().c_str());
            if (backend.PresentedFrames() == 0) exitCode = 1;
            backend.SetOverlay(nullptr);
            SDL_WaitForGPUIdle(backend.Device());
            hud.Shutdown();
            backend.Shutdown();
        }
    }
    SDL_DestroyWindow(window);
    SDL_Quit();
    return exitCode;
}

}  // namespace

int main(int argc, char** argv) { return Run(ParseOptions(argc, argv)); }
