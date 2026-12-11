// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric
#include "game/MusicPlayer.h"

#include <algorithm>
#include <cstdio>

namespace game {

namespace {

// Orden igual que en MusicTrack.
constexpr const char* kFiles[] = {"musica_menu.wav", "musica_exploracion.wav", "musica_combate.wav"};
static_assert(sizeof(kFiles) / sizeof(kFiles[0]) == static_cast<std::size_t>(MusicTrack::Count));

}  // namespace

MusicPlayer::~MusicPlayer() { Shutdown(); }

bool MusicPlayer::Initialize(const std::string& folder) {
    Shutdown();
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        std::printf("Audio: %s\n", SDL_GetError());
        return false;
    }
    bool any = false;
    for (std::size_t i = 0; i < clips_.size(); ++i) {
        const std::string path = folder + "/" + kFiles[i];
        SDL_AudioSpec spec{};
        Uint8* data = nullptr;
        Uint32 length = 0;
        if (!SDL_LoadWAV(path.c_str(), &spec, &data, &length)) {
            std::printf("Musica %s: %s\n", kFiles[i], SDL_GetError());
            continue;
        }
        // Se abre pausado: solo corre mientras esa pista se oye.
        SDL_AudioStream* stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
        if (!stream) {
            std::printf("Audio %s: %s\n", kFiles[i], SDL_GetError());
            SDL_free(data);
            continue;
        }
        Clip& clip = clips_[i];
        clip.stream = stream;
        clip.data = data;
        clip.length = length;
        clip.bytesPerSecond = std::max(1, static_cast<int>(SDL_AUDIO_FRAMESIZE(spec)) * spec.freq);
        SDL_SetAudioStreamGain(stream, 0.0f);
        any = true;
    }
    return any;
}

void MusicPlayer::Shutdown() {
    for (Clip& clip : clips_) {
        if (clip.stream) SDL_DestroyAudioStream(clip.stream);
        if (clip.data) SDL_free(clip.data);
        clip = Clip{};
    }
}

void MusicPlayer::SetVolume(float volume) {
    volume_ = std::clamp(volume, 0.0f, 1.0f);
    for (Clip& clip : clips_) ApplyGain(clip);
}

void MusicPlayer::ApplyGain(Clip& clip) const {
    if (!clip.stream) return;
    // El fundido es cuadratico para que el oido lo note parejo; el de la pausa baja a un tercio.
    SDL_SetAudioStreamGain(clip.stream, volume_ * duck_ * clip.level * clip.level);
}

void MusicPlayer::Update(double seconds) {
    const float step = static_cast<float>(std::clamp(seconds, 0.0, 0.25)) / kFadeSeconds;
    const float duckTarget = ducked_ ? 0.33f : 1.0f;
    duck_ += std::clamp(duckTarget - duck_, -step * 2.0f, step * 2.0f);

    for (std::size_t i = 0; i < clips_.size(); ++i) {
        Clip& clip = clips_[i];
        if (!clip.stream) continue;
        const bool wanted = static_cast<std::size_t>(target_) == i && volume_ > 0.0f;
        clip.level = std::clamp(clip.level + (wanted ? step : -step), 0.0f, 1.0f);
        ApplyGain(clip);

        if (clip.level > 0.0f || wanted) {
            if (!clip.running) {
                clip.running = true;
                SDL_ResumeAudioStreamDevice(clip.stream);
            }
            // Bucle sin corte: antes de que se acabe lo encolado, se encola otra vuelta entera.
            if (SDL_GetAudioStreamQueued(clip.stream) < clip.bytesPerSecond * 4)
                SDL_PutAudioStreamData(clip.stream, clip.data, static_cast<int>(clip.length));
        } else if (clip.running) {
            // Del todo en silencio: se vacia y se pausa, y la proxima vez empieza desde el principio.
            clip.running = false;
            SDL_PauseAudioStreamDevice(clip.stream);
            SDL_ClearAudioStream(clip.stream);
        }
    }
}

}  // namespace game
