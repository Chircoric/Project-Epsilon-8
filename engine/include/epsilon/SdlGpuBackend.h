// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// SdlGpuBackend.h - Backend de GPU sobre SDL_GPU (Direct3D 12).
//
// Reglas de hilos de SDL_GPU:
//   * La textura del swapchain se adquiere en el hilo que creo la ventana.
//   * Un command buffer se usa y se envia en el hilo que lo adquirio.
// Por eso todos los metodos de esta clase se llaman desde el hilo principal, y la
// simulacion vive en otro hilo y entrega FramePacket por un TripleBuffer.
#pragma once

#include <cstdint>
#include <chrono>
#include <future>
#include <string>
#include <vector>

#include "epsilon/Mesh.h"
#include "epsilon/Mesh.h"
#include "epsilon/GroundHeight.h"
#include "epsilon/RenderTypes.h"

struct SDL_Window;
struct SDL_GPUDevice;
struct SDL_GPUFence;
struct SDL_GPUGraphicsPipeline;
struct SDL_GPUSampler;
struct SDL_GPUTexture;
struct SDL_GPUBuffer;
struct SDL_GPUTransferBuffer;
struct SDL_GPUCommandBuffer;
struct SDL_GPURenderPass;

namespace eps {

// Capa dibujada encima de la escena, sin depth buffer: interfaz, menus o depuracion.
// El motor no sabe que libreria usa; solo le da el command buffer en dos momentos.
class IGpuOverlay {
public:
    virtual ~IGpuOverlay() = default;
    virtual void Prepare(SDL_GPUCommandBuffer* cmd) = 0;                       // antes de la pasada
    virtual void Draw(SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass) = 0;  // dentro de ella
};

class SdlGpuBackend final : public IRenderBackend {
public:
    static constexpr TextureId kWhiteTexture = 0;
    static constexpr TextureId kGlowTexture = 1;
    static constexpr TextureId kRingTexture = 2;

    SdlGpuBackend() = default;
    ~SdlGpuBackend() override;

    SdlGpuBackend(const SdlGpuBackend&) = delete;
    SdlGpuBackend& operator=(const SdlGpuBackend&) = delete;

    // Devuelve false y deja el motivo en LastError().
    bool Initialize(SDL_Window* window, bool debugLayer);
    void Shutdown();

    // PNG a textura con mipmaps. Devuelve kNoTexture si falla.
    // maxSize > 0 reduce la imagen antes de subirla: un sprite que solo se ve de lejos
    // no necesita ocupar memoria de video a resolucion completa.
    TextureId LoadTexture(const std::string& path, int maxSize = 0);

    // RGBA de 8 bits por canal, ya en memoria: texturas generadas por el juego.
    TextureId CreateTexture(const void* rgba, int width, int height);

    // Mapas PBR de una textura de color, para las mallas que la usen: relieve (normal de tipo OpenGL)
    // y oclusion-rugosidad-metal en R, G y B. kNoTexture deja el valor neutro.
    void SetTextureMaps(TextureId color, TextureId normal, TextureId orm);

    // Sube una malla a la GPU. La malla en memoria puede liberarse despues.
    MeshId CreateMesh(const MeshData& mesh);
    void ReleaseMesh(MeshId id);
    std::size_t MeshCount() const;

    // Efecto de pantalla propio, en DXIL; el contrato esta en shaders/effects/scanlines.hlsl.
    // Se aplica en orden, sobre la imagen ya a 8 bits y antes de la interfaz. Devuelve su indice o -1.
    // Con behindForeground, el efecto se aplica a la escena antes de dibujar lo que va en primer
    // plano: lo que ocurre fuera de la nave no le afecta a ella.
    int AddPostEffect(const std::string& name, const unsigned char* pixelShader, std::size_t size, bool behindForeground = false);
    void SetPostEffect(int index, bool enabled, float intensity = 1.0f);
    // Doce valores libres para el efecto: llegan en b0 de space3, tras uIntensity.
    void SetPostEffectParams(int index, const float (&params)[12]);
    int FindPostEffect(const std::string& name) const;

    // false desactiva la sincronizacion vertical; sirve para medir el rendimiento.
    bool SetVsync(bool enabled);

    // Parte de la resolucion a la que se dibuja la escena, de 0.25 a 1; al final se amplia. La
    // interfaz y los efectos del juego siguen a resolucion completa, asi que el texto no se emborrona.
    // Es lo que mas alivia a una tarjeta modesta: a 0.5 se pinta la cuarta parte de los pixeles.
    void SetRenderScale(float scale);
    float RenderScale() const { return renderScale_; }

    // Sombras de la nave sobre si misma. Apagadas se ahorra dibujarla una segunda vez desde su
    // estrella y las doce lecturas por pixel del mapa de sombras.
    void SetShadows(bool enabled) { shadows_ = enabled; }
    // Reflejos del entorno (IBL): en cada fotograma se pinta un cubemap pequeno con el cielo, la niebla y
    // los planetas alrededor de la camara, y las mallas lo reflejan segun su rugosidad. Apagado, el
    // ambiente es un solo color, como antes.
    void SetEnvironment(bool enabled) { environment_ = enabled; }
    // Suavizado temporal (TAA): la proyeccion tiembla una fraccion de pixel cada fotograma y taa.hlsl junta
    // los fotogramas. Quita los dientes de los bordes y el parpadeo de lo fino; apagado, la imagen es la
    // de cada fotograma tal cual.
    void SetTaa(bool enabled) { taa_ = enabled; }
    // Oclusion ambiental en pantalla (GTAO, ao.hlsl): la luz de ambiente de las mallas entra peor en rincones
    // y juntas. La luz directa no cambia. Mejor con el suavizado temporal, que junta su ruido.
    void SetAmbientOcclusion(bool enabled) { ambientOcclusion_ = enabled; }
    // Horneado de los planetas cercanos: al acercarse a menos de distanceRadii radios, la superficie de un
    // planeta solido se pinta una vez en una textura (width x width / 2) y se dibuja leyendola, sin recalcular
    // el ruido en cada fotograma. width = 0 lo apaga. Cambiar el tamano borra lo horneado.
    void SetPlanetBake(int width, float distanceRadii);
    int BakedPlanets() const;  // cuantos planetas hay horneados ahora (para pruebas y diagnostico)
    // Altura del suelo bajo la direccion dir (coordenadas del cuerpo del planeta de la baldosa local), en km sobre
    // el radio medio. false si no hay rejilla de ese planeta o cae fuera.
    bool GroundHeightKm(std::uint64_t planetKey, const float dir[3], float& km) const;
    std::string BakeStatus() const;  // el trabajo en curso y las filas pintadas en total, para la consola

    void Render(const FramePacket& frame) override;

    // nullptr la quita. La capa debe sobrevivir hasta que se quite o se apague el backend.
    void SetOverlay(IGpuOverlay* overlay) { overlay_ = overlay; }
    SDL_GPUDevice* Device() const { return device_; }
    int TargetFormat() const;  // SDL_GPUTextureFormat de la imagen final

    // Vistas extra, como camaras de vigilancia: una imagen HDR por ranura que las mallas pueden usar de
    // textura. ViewTexture la crea la primera vez (y devuelve siempre el mismo id); RenderView dibuja
    // en ella una version sencilla de la escena (cielo, estrellas, esferas y mallas, sin nubes ni
    // resplandor). Va antes que Render, con un FramePacket hecho para esa camara.
    static constexpr int kMaxViews = 5;  // 0-2 camaras de la nave, 3 el editor de aspecto, 4 el ventanal del apartamento
    TextureId ViewTexture(int slot, int width, int height);
    void RenderView(const FramePacket& frame, int slot);
    // La textura de esa vista tal cual (SDL_GPUTexture*), para Dear ImGui; nulo si no existe.
    void* ViewImage(int slot) const { return slot >= 0 && slot < kMaxViews ? views_[slot].color : nullptr; }

    // La interfaz en una textura del tamano de la ventana en lugar de en pantalla: la leen las
    // consolas holograficas. Guarda lo del fotograma anterior.
    TextureId HudTexture();
    void SetOverlayToTexture(bool toTexture) { overlayToTexture_ = toTexture; }
    // La interfaz se mezcla con la escena pixel a pixel y cambia de color segun el fondo.
    void SetAdaptiveOverlay(bool adaptive) { adaptiveOverlay_ = adaptive; }
    // Una imagen a pantalla completa como fondo, en lugar del cielo. kNoTexture lo quita.
    void SetFlatBackdrop(TextureId texture) { flatBackdrop_ = texture; }

    // Guarda como PNG el proximo fotograma, leido de la GPU.
    void RequestScreenshot(const std::string& path) { screenshotPath_ = path; }

    const std::string& LastError() const { return lastError_; }
    std::string DriverName() const;
    std::uint64_t PresentedFrames() const { return presentedFrames_; }
    std::uint64_t TextureBytes() const { return textureBytes_; }  // memoria de video en texturas
    // Descriptores de muestreador del command buffer mas cargado (cota superior) y cuantas veces se
    // ha partido un fotograma en varios command buffers para no desbordar el monton de SDL.
    std::uint32_t SamplerPeak() const { return samplerPeak_; }
    std::uint64_t CommandBufferSplits() const { return commandBufferSplits_; }

    // SDL 3.4 en Direct3D 12 copia los muestreadores de cada dibujo a un monton de 2048 descriptores
    // por command buffer y solo mira si esta lleno antes de copiar, no si la copia cabe: si quedan 3
    // libres y el dibujo enlaza 5, escribe fuera del monton y el controlador se cae
    // (D3D12_INTERNAL_WriteGPUDescriptors, "FIXME: need to error on overflow"). Cada dibujo de malla
    // con otra textura gasta 5. Contamos por lo alto y, antes de pasarnos, entregamos el command
    // buffer y seguimos en otro, que empieza con un monton nuevo.
    static constexpr std::uint32_t kSamplerHeap = 2048;
    // Lo que no se cuenta uno a uno: cielo, nubes, agujeros negros, bloom, composicion, efectos y el blit.
    static constexpr std::uint32_t kSamplerReserve = 256;
    // Lo que se deja libre para la capa de interfaz (ImGui), que enlaza 1 por cada cambio de textura.
    static constexpr std::uint32_t kOverlaySamplers = 1024;

private:
    enum class DepthMode { None, Ignore, Test, TestAndWrite };
    enum class Blend { Alpha, Additive, Opaque, One, Nebula, Cover };  // Cover: alfa que acumula cobertura

    struct PipelineDesc {
        const unsigned char* vs = nullptr;
        std::size_t vsSize = 0;
        int vsUniforms = 0, vsStorage = 0;
        const unsigned char* fs = nullptr;
        std::size_t fsSize = 0;
        int fsSamplers = 0, fsUniforms = 0, fsStorage = 0;
        Blend blend = Blend::Alpha;
        DepthMode depth = DepthMode::None;
        int format = 0;       // SDL_GPUTextureFormat
        bool meshInput = false;
        bool twoSided = false;  // mallas: sin descartar las caras de atras
        int vsSamplers = 0;     // texturas que lee el vertex shader
    };

    bool CreatePipelines();
    SDL_GPUGraphicsPipeline* CreatePipeline(const PipelineDesc& desc);
    SDL_GPUGraphicsPipeline* CreateShadowPipeline();
    SDL_GPUGraphicsPipeline* CreateBakePipeline();
    void ScheduleBakes(const FramePacket& frame);   // elige que planeta hornear y marca los ya horneados
    bool mainFrame_ = false;                        // Render (si) o RenderView (no): solo el principal hornea
    // Dibuja la nave (las mallas de primer plano) vista desde su estrella. Devuelve si hay sombras y
    // deja en shadowUniforms la matriz de vista al mapa.
    bool DrawShadowMap(SDL_GPUCommandBuffer* cmd, const FramePacket& frame, float* shadowUniforms);
    // El cubemap del entorno (environment.hlsl), en los ejes de la vista, con sus mips. Devuelve si esta listo.
    bool DrawEnvironment(SDL_GPUCommandBuffer* cmd, const FramePacket& frame);
    static constexpr int kEnvSize = 128;     // pixeles por cara
    static constexpr int kEnvLevels = 8;     // de 128 a 1
    SDL_GPUTexture* envCube_ = nullptr;
    SDL_GPUGraphicsPipeline* envPipeline_ = nullptr;
    bool envHistory_ = false;                // scene_ y depth_ guardan un fotograma ya pintado
    // Suavizado temporal: lo acumulado se alterna entre dos imagenes del tamano de la escena. DrawTaa
    // mezcla scene_ con la anterior, escribe en la otra y la copia de vuelta a scene_, asi el resto del
    // fotograma (destellos, bloom, composicion) no cambia.
    void DrawTaa(SDL_GPUCommandBuffer* cmd, const FramePacket& frame);
    // Copia scene_ en lensSource_ y la vuelve a pintar con la oclusion de ambiente.
    void DrawAmbientOcclusion(SDL_GPUCommandBuffer* cmd, const FramePacket& frame);
    bool ambientOcclusion_ = false;
    SDL_GPUGraphicsPipeline* aoPipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* unpremultiplyPipeline_ = nullptr;  // vistas con fondo transparente
    bool taa_ = false;
    SDL_GPUGraphicsPipeline* taaPipeline_ = nullptr;
    SDL_GPUTexture* taaHistory_[2] = {nullptr, nullptr};
    int taaIndex_ = 0;                       // la imagen que guarda lo acumulado
    bool taaValid_ = false;                  // hay historia de este tamano
    std::uint32_t taaFrame_ = 0;
    float taaJitter_[2] = {0.0f, 0.0f};      // el temblor de este fotograma, en NDC
    // El fotograma anterior: giro de la vista, camara, nave y escala de la proyeccion.
    Mat4d taaView_ = Mat4d::Identity();
    Vec3d taaCamera_, taaAnchor_;
    Quatd taaAnchorRotation_;
    bool taaHasAnchor_ = false;
    float taaScale_[2] = {1.0f, 1.0f};
    // Censura de la piel a la vista (MeshData::censorBlur): mascara de las mallas que la piden, comparada
    // con la profundidad, y encima de lo pintado una copia muy desenfocada. Se llama sin pasada abierta.
    struct CensorTargets {
        SDL_GPUTexture* mask = nullptr;    // R peso, G radio, B piel; del tamano de la imagen
        SDL_GPUTexture* source = nullptr;  // la piel a media resolucion, con sus reducciones
        int width = 0, height = 0;
    };
    SDL_GPUGraphicsPipeline* CreateCensorMaskPipeline();
    bool EnsureCensorTargets(CensorTargets& targets, int width, int height);
    void ReleaseCensorTargets(CensorTargets& targets);
    // Hay alguna malla que censurar entre las de primer plano (foreground) o entre las demas.
    bool HasCensored(const FramePacket& frame, bool foreground) const;
    // frame son los uniformes de las mallas; which: 0 las que no son de primer plano, 1 las que si, -1 todas.
    // Devuelve el command buffer en el que seguir.
    SDL_GPUCommandBuffer* DrawCensor(SDL_GPUCommandBuffer* cmd, const FramePacket& frame, const void* frameUniforms, int which, SDL_GPUTexture* color, SDL_GPUTexture* depth,
                                     CensorTargets& targets, int width, int height);
    TextureId UploadTexture(const void* rgba, int width, int height, int pitch, bool mipmaps);
    bool CreateNoiseVolume();
    bool EnsureTarget(int width, int height);
    bool EnsureBuffers(std::uint32_t spriteBytes, std::uint32_t lineBytes, std::uint32_t sphereBytes, std::uint32_t meshBytes);
    void ReleaseTargets();
    void BuildGpuData(const FramePacket& frame);
    bool EnsureBakeTargets();
    void DrawPlanetBake(SDL_GPUCommandBuffer* cmd);
    void BindBakeSamplers(SDL_GPURenderPass* pass, bool dummy);
    // El buffer de las esferas y el de la rejilla de raices, los dos que leen PSSphere y PSSphereBake.
    void BindSphereFragmentBuffers(SDL_GPURenderPass* pass);
    SDL_GPUGraphicsPipeline* CreateRootPipeline();
    // Pinta los tramos de las raices de esa semilla, los descarga y sube la rejilla (espera a la tarjeta una vez).
    bool BuildRootGrid(float seed);
    SDL_GPUGraphicsPipeline* CreateLocalBakePipeline();
    void ScheduleLocalTile(const FramePacket& frame);    // elige el planeta y decide cuando repintar la baldosa
    bool EnsureLocalTargets();
    void DrawLocalBake(SDL_GPUCommandBuffer* cmd);       // unas filas de la baldosa local por fotograma
    void PushLocalUniforms(SDL_GPUCommandBuffer* cmd);   // BakeCB vacio y LocalCB de la baldosa que se ve
    SDL_GPUGraphicsPipeline* CreateCloudBakePipeline();
    void DrawCloudBake(SDL_GPUCommandBuffer* cmd, float time);   // un cuarto de las nubes de la baldosa
    void UploadGpuData(SDL_GPUCommandBuffer* cmd);
    void DrawNebulae(SDL_GPUCommandBuffer* cmd, const FramePacket& frame);
    void DrawBlackHoles(SDL_GPUCommandBuffer* cmd, const FramePacket& frame);
    // Destellos de camara alrededor de las estrellas. Devuelve el command buffer en el que seguir.
    SDL_GPUCommandBuffer* DrawFlares(SDL_GPUCommandBuffer* cmd, const FramePacket& frame);
    void DrawBloom(SDL_GPUCommandBuffer* cmd, const FramePacket& frame);
    void DrawComposite(SDL_GPUCommandBuffer* cmd, const FramePacket& frame);
    void SaveScreenshot(SDL_GPUCommandBuffer* cmd);
    // Si n descriptores de muestreador mas no caben en el command buffer, devuelve false; si caben,
    // los apunta y devuelve true.
    bool SpendSamplers(std::uint32_t n, std::uint32_t limit = kSamplerHeap - kSamplerReserve);
    // Entrega cmd y devuelve uno nuevo, con la cuenta de muestreadores a cero.
    SDL_GPUCommandBuffer* NextCommandBuffer(SDL_GPUCommandBuffer* cmd);

    struct GpuSprite {
        float x, y, z, pixelRadius;
        float r, g, b, a;
    };
    struct GpuLine {
        float ax, ay, az, pad;
        float bx, by, bz, widthPx;
        float r, g, b, a;
    };
    struct GpuSphere {  // 240 bytes; misma disposicion que sphere.hlsl
        float x, y, z, radius;
        float qx, qy, qz, qw;
        float lightX, lightY, lightZ, pixelRadius;
        float detail, seed, kind, flattening;
        Color a, b, c, atmosphere;
        float oceanLevel, iceCap, cloudCover, relief;
        float light2X, light2Y, light2Z, light2Strength;
        float lightR, lightG, lightB, scarHeat;
        float light2R, light2G, light2B, pad;
        float scarX, scarY, scarZ, scarSize;
        Color composition;  // oxido, azufre, carbono, estilo de hielo
        Color variant;      // identificador de variante y sus dos parametros
        Color rings;        // radio interior, exterior, opacidad y estilo de los anillos
        Color bake;         // superficie horneada: capa + 1 (0 = ninguna), ancho y alto de la textura
    };
    struct GpuMeshInstance {  // 192 bytes; misma disposicion que mesh.hlsl
        float x, y, z, scale;
        float qx, qy, qz, qw;
        float lightX, lightY, lightZ, ambient;
        Color color;
        float emissive, stretchX, stretchY, damage;  // dano + 2 x semilla
        Color lightColor;
        float light2X, light2Y, light2Z, damageDetail;  // nivel + calor
        Color light2Color;
        Color ambientColor;
        Color surfaceA, surfaceB, surfaceC;  // superficie de un asteroide con variante (MeshInstance)
    };
    struct GpuMesh {
        SDL_GPUBuffer* vertices = nullptr;
        SDL_GPUBuffer* indices = nullptr;
        std::uint32_t indexCount = 0;
        float radius = 0;  // del vertice mas lejano al origen, en unidades de la malla
        float censorBlur = 0;  // MeshData::censorBlur; 0 = no se censura
    };
    struct PostEffect {
        std::string name;
        SDL_GPUGraphicsPipeline* pipeline = nullptr;
        bool enabled = false;
        float intensity = 1.0f;
        float params[12];
        bool behindForeground = false;
    };
    static constexpr int kBloomLevels = 5;

    SDL_Window* window_ = nullptr;
    SDL_GPUDevice* device_ = nullptr;

    SDL_GPUGraphicsPipeline* alphaPipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* additivePipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* softAlphaPipeline_ = nullptr;     // sprites del mundo que se funden con lo opaco
    SDL_GPUGraphicsPipeline* softAdditivePipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* linePipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* skyPipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* spherePipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* bakePipeline_ = nullptr;   // PSSphereBake: dos destinos (color y pendiente)
    SDL_GPUGraphicsPipeline* starHaloPipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* flarePipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* miniaturePipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* starCoronaPipeline_ = nullptr;  // corona de la miniatura del mapa
    SDL_GPUGraphicsPipeline* meshPipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* meshTwoSidedPipeline_ = nullptr;  // con crateres: por un agujero se ve el interior
    SDL_GPUGraphicsPipeline* hologramPipeline_ = nullptr;     // interfaz que se adapta al fondo
    SDL_GPUGraphicsPipeline* meshGlowPipeline_ = nullptr;      // hologramas: suman luz y no tapan
    SDL_GPUGraphicsPipeline* meshFurPipeline_ = nullptr;       // como la suave, pero escribe profundidad (FurWritesDepth)
    SDL_GPUGraphicsPipeline* meshSoftPipeline_ = nullptr;      // borde suave: se funden por su alfa
    SDL_GPUGraphicsPipeline* nebulaPipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* nebulaBlendPipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* blackHolePipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* bloomDownPipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* bloomUpPipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* compositePipeline_ = nullptr;

    SDL_GPUSampler* clampSampler_ = nullptr;
    SDL_GPUSampler* repeatSampler_ = nullptr;
    SDL_GPUSampler* postSampler_ = nullptr;    // sin mipmaps ni sesgo: lee imagenes completas
    SDL_GPUSampler* pointSampler_ = nullptr;
    SDL_GPUSampler* meshSampler_ = nullptr;    // repeticion con anisotropia: las texturas de las mallas
    TextureId flatNormal_ = kNoTexture, plainOrm_ = kNoTexture, plainBake_ = kNoTexture;
    std::vector<std::array<TextureId, 2>> textureMaps_;  // por textura de color: relieve y ORM

    SDL_GPUTexture* target_ = nullptr;       // imagen final de 8 bits
    SDL_GPUTexture* scene_ = nullptr;        // escena HDR
    SDL_GPUTexture* lensSource_ = nullptr;   // copia de la escena que deforma el agujero negro
    SDL_GPUTexture* nebula_ = nullptr;       // nubes a media resolucion
    SDL_GPUTexture* shadowMap_ = nullptr;    // la nave vista desde su estrella: sombras sobre si misma
    SDL_GPUGraphicsPipeline* shadowPipeline_ = nullptr;
    SDL_GPUTexture* effectTarget_ = nullptr; // efectos del juego, alternando con target_
    SDL_GPUTexture* bloom_[kBloomLevels] = {};
    SDL_GPUTexture* noiseVolume_ = nullptr;
    SDL_GPUTexture* depth_ = nullptr;
    int targetWidth_ = 0, targetHeight_ = 0;
    int sceneWidth_ = 0, sceneHeight_ = 0;  // la escena, a renderScale_ de lo anterior
    float renderScale_ = 1.0f, targetScale_ = 1.0f;  // la pedida y la de las imagenes creadas

    SDL_GPUBuffer* spriteBuffer_ = nullptr;
    SDL_GPUBuffer* lineBuffer_ = nullptr;
    SDL_GPUBuffer* sphereBuffer_ = nullptr;
    SDL_GPUBuffer* meshBuffer_ = nullptr;
    SDL_GPUTransferBuffer* uploadBuffer_ = nullptr;
    std::uint32_t spriteCapacity_ = 0, lineCapacity_ = 0, sphereCapacity_ = 0, meshCapacity_ = 0, uploadCapacity_ = 0;

    std::vector<SDL_GPUTexture*> textures_;
    std::uint64_t textureBytes_ = 0;
    std::vector<GpuSprite> gpuSprites_;
    std::vector<GpuLine> gpuLines_;
    std::vector<GpuSphere> gpuSpheres_;
    std::vector<GpuMeshInstance> gpuMeshes_;
    std::vector<GpuMesh> meshes_;
    std::vector<MeshId> freeMeshes_;
    std::vector<PostEffect> effects_;
    std::uint32_t worldSphereCount_ = 0;
    // Horneado de los planetas cercanos (SetPlanetBake). Cada hueco es una capa de las dos texturas.
    static constexpr int kBakeSlots = 3;
    struct BakeSlot {
        std::uint64_t key = 0;       // que planeta y con que aspecto; 0 = libre
        bool ready = false;
        int rows = 0;                // filas ya pintadas
        std::uint64_t lastUsed = 0;  // ultimo fotograma en que se dibujo
    };
    BakeSlot bakeSlots_[kBakeSlots];
    int bakeWidth_ = 0, bakeTextureWidth_ = 0;  // el pedido y el de las texturas creadas
    float bakeDistance_ = 8.0f;
    int bakeJob_ = -1;                // hueco que se esta pintando; -1 = ninguno
    int bakeJobInstance_ = -1;        // su esfera en gpuSpheres_ este fotograma
    float bakeJobDetail_ = 1.0f;
    std::uint64_t bakeFrame_ = 0;
    std::uint64_t bakeRowsDrawn_ = 0;   // filas pintadas desde el arranque (diagnostico)
    int bakeJobsStarted_ = 0;
    SDL_GPUTexture* bakeColor_ = nullptr;   // RGBA8, una capa por hueco, con mipmaps
    SDL_GPUTexture* bakeSlope_ = nullptr;   // RG16F
    SDL_GPUTexture* bakeDummy_ = nullptr;   // 1 x 1, para enlazar algo cuando no hay horneado
    SDL_GPUSampler* bakeSampler_ = nullptr; // repite en u (la longitud), recorta en v
    // Rejilla de las raices de Europa (RootGrid.h) del planeta helado mas grande en pantalla: se arma una vez
    // al acercarse y sphere.hlsl la lee de cerca en vez de recorrer los arboles en cada pixel.
    SDL_GPUGraphicsPipeline* rootPipeline_ = nullptr;  // PSRootSegments: un pixel por hueco de tramo
    SDL_GPUTexture* rootSlots_[2] = {nullptr, nullptr}; // RGBA32F: extremo a y ancho; extremo b y fuerza
    SDL_GPUTransferBuffer* rootDownload_ = nullptr;
    SDL_GPUTransferBuffer* rootUpload_ = nullptr;
    std::uint32_t rootUploadCapacity_ = 0;
    SDL_GPUBuffer* rootGrid_ = nullptr;                 // la rejilla; rootGridDummy_ cuando no hay
    std::uint32_t rootGridCapacity_ = 0;
    SDL_GPUBuffer* rootGridDummy_ = nullptr;
    float rootSeed_ = 0.0f;       // de que planeta es la rejilla
    bool rootReady_ = false;
    float rootWantedSeed_ = 0.0f; // el que la necesita este fotograma
    bool rootWanted_ = false;
    int rootGridsBuilt_ = 0;      // diagnostico
    // Baldosa local (horneado de cerca): el trozo de planeta bajo la camara hasta el horizonte, en una textura
    // de kLocalSize con dos capas (una se ve mientras se pinta la otra). Hace barato estar cerca del suelo, donde
    // el horneado entero se queda corto y la superficie se calculaba en vivo en cada pixel.
    struct LocalTile {
        std::uint64_t key = 0;        // planeta y aspecto (BakeKey); 0 = ninguna
        float center[3] = {0, 0, 1};  // en coordenadas del cuerpo
        float axisX[3] = {1, 0, 0}, axisY[3] = {0, 1, 0};
        float halfWidth = 1.0f;       // en el plano tangente (tangente del angulo)
        float detail = 1.0f;
        float radius = 1.0f;          // del planeta, en km
    };
    SDL_GPUGraphicsPipeline* localPipeline_ = nullptr;  // PSSphereLocalBake
    SDL_GPUTexture* localColor_ = nullptr;              // RGBA8, dos capas, con mipmaps
    SDL_GPUTexture* localSlope_ = nullptr;              // RG16F
    LocalTile localShown_;            // la que se ve (capa localLayer_)
    LocalTile localJob_;              // la que se pinta (la otra capa)
    int localLayer_ = 0;
    int localRows_ = -1;              // filas pintadas de localJob_; -1 = no se pinta nada
    int localJobInstance_ = -1;       // la esfera de localJob_ en gpuSpheres_ este fotograma
    int localShownInstance_ = -1;
    int localTilesBuilt_ = 0;         // diagnostico
    // Alturas del suelo (GroundHeight.h): al terminar una baldosa se descarga un mipmap de su pendiente
    // (kGroundSize de lado) en un command buffer aparte, con su valla; cuando la valla salta, se integra.
    SDL_GPUTransferBuffer* groundDownload_ = nullptr;
    SDL_GPUFence* groundFence_ = nullptr;
    bool groundWanted_ = false;       // la baldosa groundTile_ (capa groundLayer_) esta lista para descargar
    LocalTile groundTile_;
    LocalTile groundPending_;         // la que se esta descargando
    int groundLayer_ = 0;
    eps::GroundGrid ground_;
    std::future<eps::GroundGrid> groundJob_;   // la integracion, en otro hilo (unos cientos de ms)
    std::chrono::steady_clock::time_point groundStart_;
    float groundRadius_ = 1.0f;       // km, del planeta de ground_
    std::uint64_t groundKey_ = 0;
    float groundRefDir_[3] = {0, 0, 1};   // diagnostico: el centro de la primera rejilla del planeta
    float cameraDir_[3] = {0, 0, 1};  // la camara vista desde el planeta de la baldosa
    std::uint64_t cameraKey_ = 0;
    int groundGrids_ = 0;             // diagnostico
    double groundMs_ = 0.0;
    void UpdateGround();
    std::string GroundStatus() const;
    // Las nubes de la baldosa (planetas con aire): se repintan sin parar, un cuarto por fotograma, porque se
    // mueven. Dos capas, como el suelo: un ciclo se pinta entero en la de atras antes de verse.
    SDL_GPUGraphicsPipeline* cloudPipeline_ = nullptr;  // PSCloudBake
    SDL_GPUTexture* cloudTile_ = nullptr;               // RGBA16F, dos capas
    LocalTile cloudShown_, cloudJob_;
    int cloudLayer_ = 0;
    int cloudRows_ = -1;              // filas pintadas del ciclo en curso; -1 = ninguno
    bool cloudReady_ = false;
    bool localCloudy_ = false;        // el planeta de la baldosa tiene nubes
    int cloudCycles_ = 0;             // diagnostico
    IGpuOverlay* overlay_ = nullptr;
    std::uint32_t skyStarCount_ = 0;
    std::uint32_t worldSpriteFirst_ = 0;
    bool hasScreenTint_ = false;
    struct View {
        SDL_GPUTexture* color = nullptr;
        SDL_GPUTexture* depth = nullptr;
        SDL_GPUTexture* premultiplied = nullptr;  // con fondo transparente se pinta aqui y se divide en color
        int width = 0, height = 0;
        TextureId id = kNoTexture;
        CensorTargets censor;
    };
    View views_[kMaxViews];
    SDL_GPUGraphicsPipeline* censorMaskPipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* censorSourcePipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* censorBlurPipeline_ = nullptr;
    CensorTargets censor_;  // los de la imagen principal; se crean la primera vez que hacen falta
    TextureId hudId_ = kNoTexture;
    bool overlayToTexture_ = false;
    bool adaptiveOverlay_ = false;
    TextureId flatBackdrop_ = kNoTexture;
    void EnsureHudTexture(int width, int height);
    bool shadows_ = true;
    bool environment_ = true;

    std::string screenshotPath_;
    std::string lastError_;
    std::uint64_t presentedFrames_ = 0;
    std::uint32_t samplerWrites_ = 0;  // del command buffer en curso
    std::uint32_t samplerPeak_ = 0;
    std::uint64_t commandBufferSplits_ = 0;
};

}  // namespace eps
