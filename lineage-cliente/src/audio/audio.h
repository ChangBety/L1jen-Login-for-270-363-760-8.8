// Audio on SDL3: one device and several SDL_AudioStreams bound to it (SDL mixes them).
//  - Music: sound/music<n>.mp3, decoded little by little with dr_mp3 on the SDL audio thread (the
//    stream callback asks for what is missing), with an optional pause between loops (INTERVAL in
//    music.def). Feeding it from the frame cut the sound when the loop stops, such as when
//    switching apps (more than 1 s on macOS).
//  - Effects: sound/<id>.wav, in a cache loaded on first use; played on a fixed group of
//    streams (if all are busy, the oldest is cut off).
//  - Ambience: a looping sound (MAIN_SOUND) on its own stream, also from its callback.
//  - Files (WAV and MP3) are opened on a loader thread: reading them from disk in the frame caused
//    stutter (the first hit of each sound, zone change). An effect not yet ready plays on
//    arrival if it takes less than MS_EFECTO_TARDIO; otherwise it is dropped (it no longer matches the action).
// With no audio device everything keeps running silently.
#pragma once
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "core/tipos.h"

struct SDL_AudioStream;

namespace lin
{

    class Audio
    {
    public:
        Audio();
        ~Audio();
        Audio(const Audio &) = delete;
        Audio &operator=(const Audio &) = delete;

        // `carpeta_juego` ends in "/"; files are in <carpeta>sound/.
        bool abrir(const std::string &carpeta_juego, const std::vector<std::string> &extras = {});
        void cerrar();
        bool abierto() const { return dispositivo_ != 0; }

        // Volumes from 0 to 100.
        void volumenes(int musica, int efectos);

        // Track to play (-1 = silence). If it is the one already playing, it does nothing. `intervalo_s`: pause
        // between loops.
        void musica(i32 n, u32 intervalo_s, u64 ahora_ms);
        i32 musica_actual() const { return musica_n_; }
        // Same, but a currently playing track first fades out (0x479ed0 + timer 0x479dd0 in the original: volume -8/127
        // every 50 ms, about 0.8 s), then the new one starts at full volume. Repeating the call does no harm.
        void musica_fundido(i32 n, u32 intervalo_s, u64 ahora_ms);
        // An effect, with `ganancia` from 0 to 1 (in addition to the effects volume).
        // `solapar`: may start while the same sound is still playing; `unico`: starts only if it is not playing at all.
        void efecto(u32 id, float ganancia, u64 ahora_ms, bool solapar = false, bool unico = false);
        // Sonido de ambiente en bucle (-1 = ninguno).
        void ambiente(i32 id);

        // Once per frame: restarts the music after the pause between loops.
        void actualizar(u64 ahora_ms);

        u32 efectos_tocados() const { return efectos_tocados_; } // requested (whether or not they sound): tests and perf
        u32 wavs_cargados() const { return wavs_cargados_; }     // those the loader already brought (perf)

    private:
        struct Wav;
        // The WAV if already loaded; otherwise it asks the loader and returns nullptr.
        const Wav *wav(u32 id);
        void abrir_mp3(u64 ahora_ms);
        void cerrar_mp3();
        void tocar(u32 id, const Wav *w, float ganancia, u64 ahora_ms, bool solapar = false, bool unico = false);
        void poner_ambiente(const Wav *w);
        void bucle_cargador();
        void recoger_cargados(u64 ahora_ms);
        // Stream callbacks (audio thread, with the stream locked).
        static void alimentar_musica(void *yo, SDL_AudioStream *s, int falta, int total);
        static void alimentar_ambiente(void *yo, SDL_AudioStream *s, int falta, int total);

        std::string carpeta_;
        std::vector<std::string> carpetas_; // <game>/sound/ then the game_extra= ones, in search order
        std::string ruta_sonido(const std::string &nombre) const;
        u32 dispositivo_ = 0;
        SDL_AudioStream *stream_musica_ = nullptr;
        SDL_AudioStream *stream_ambiente_ = nullptr;
        static constexpr int N_EFECTOS = 16;
        SDL_AudioStream *streams_[N_EFECTOS] = {};
        u64 inicio_stream_[N_EFECTOS] = {};
        u32 id_stream_[N_EFECTOS] = {};
        std::vector<Wav *> wavs_;    // by id; nullptr if not loaded, empty Wav if it does not exist (main thread only)
        std::vector<u8> wav_pedido_; // by id: already requested from the loader

        // Loader thread: requests and results, guarded by mu_. The requested MP3 is the track number (-1 none).
        std::thread cargador_;
        std::mutex mu_;
        std::condition_variable cv_;
        bool salir_ = false;
        std::vector<u32> pedidos_wav_;
        std::vector<std::pair<u32, Wav *>> wavs_listos_;
        i32 pedido_mp3_ = -1;
        i32 mp3_listo_n_ = -1;
        void *mp3_listo_ = nullptr; // open drmp3 (or nullptr if missing) for track mp3_listo_n_
        bool hay_mp3_listo_ = false;
        bool mp3_cargando_ = false; // main thread only

        // Effects requested whose WAV has not arrived yet.
        struct EfectoPendiente
        {
            u32 id;
            float ganancia;
            u64 pedido_ms;
        };
        static constexpr int N_PENDIENTES = 8;
        EfectoPendiente pendientes_[N_PENDIENTES] = {};
        int n_pendientes_ = 0;
        i32 ambiente_pendiente_ = -1; // ambience requested whose WAV has not arrived yet

        void *mp3_ = nullptr;                  // drmp3; changed with stream_musica_ locked
        std::atomic<bool> mp3_termino_{false}; // set by the callback: the main thread closes it
        i32 musica_n_ = -1;
        static constexpr i32 SIN_FUNDIDO = -2;
        i32 fundido_n_ = SIN_FUNDIDO; // track to switch to when the fade ends
        u32 fundido_intervalo_ = 0;
        u64 fundido_ini_ = 0;
        u32 intervalo_s_ = 0;
        u64 reanudar_ms_ = 0; // finished: restarts at this moment (0 = playing)
        float pcm_[4096 * 2];

        i32 ambiente_id_ = -1;
        const Wav *ambiente_wav_ = nullptr; // the loop one; changed with stream_ambiente_ locked
        float vol_musica_ = 0.6f, vol_efectos_ = 0.8f;
        u32 efectos_tocados_ = 0;
        u32 wavs_cargados_ = 0;
    };

} // namespace lin
