// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
// MusicPlayer.h - La musica del juego: una pista en bucle por situacion, con fundido entre ellas.
//
// Los WAV (audio/musica/) se cargan en memoria al empezar; no se sintetiza ni se decodifica nada en
// ejecucion, asi que el coste es casi cero. Cada pista tiene su flujo hacia el dispositivo de audio. Solo
// suena la elegida: las demas bajan a cero, se vacian y se pausan. El bucle no tiene corte porque cada
// WAV acaba donde empieza (tools/musica_chiptune.py) y se vuelve a encolar antes de que se acabe.
// Si no hay audio o faltan archivos, el juego sigue sin musica.
#pragma once

#include <array>
#include <cstddef>
#include <string>

#include <SDL3/SDL.h>

namespace game {

enum class MusicTrack : int { Menu, Explore, Combat, Count, None = Count };

class MusicPlayer {
public:
    MusicPlayer() = default;
    ~MusicPlayer();
    MusicPlayer(const MusicPlayer&) = delete;
    MusicPlayer& operator=(const MusicPlayer&) = delete;

    // Carga los WAV de la carpeta. Devuelve false si no hay ninguna pista disponible.
    bool Initialize(const std::string& folder);
    void Shutdown();

    // Pista que debe sonar (None = silencio). El cambio es un fundido, no un corte.
    void SetTrack(MusicTrack track) { target_ = track; }
    MusicTrack Track() const { return target_; }

    // Volumen general, de 0 a 1.
    void SetVolume(float volume);

    // Baja el volumen al tercio, para la pausa.
    void SetDucked(bool ducked) { ducked_ = ducked; }

    // Una vez por cuadro: avanza los fundidos y mantiene llenos los flujos de la pista que suena.
    void Update(double seconds);

    // Cuanto tardan en cruzarse dos pistas, en segundos.
    static constexpr float kFadeSeconds = 1.6f;

private:
    struct Clip {
        SDL_AudioStream* stream = nullptr;
        Uint8* data = nullptr;
        Uint32 length = 0;
        int bytesPerSecond = 0;
        float level = 0.0f;  // 0..1: el fundido de esta pista
        bool running = false;
    };

    void ApplyGain(Clip& clip) const;

    float volume_ = 0.5f;
    bool ducked_ = false;
    float duck_ = 1.0f;  // 1, o un tercio cuando ducked_
    MusicTrack target_ = MusicTrack::None;
    std::array<Clip, static_cast<std::size_t>(MusicTrack::Count)> clips_{};
};

}  // namespace game
