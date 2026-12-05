// Preloading .pak files on a separate thread.
//
// The .pak files are memory-mapped (Tile.pak 450 MB, Sprite*.pak ~5 GB): the first time a
// .til or .spr is read, the system pulls it from disk and the reader waits. On the main thread
// that was ~50 µs per file, 20–40 ms on a zone's first frame and 6–9 ms frames while
// walking. Now the main thread requests the file (listo() returns false), keeps drawing
// without it, and decodes it once this thread has touched its pages, one or two frames later. Soil
// and map objects are requested with a margin off-screen, so it goes unnoticed.
//
// The queues are lock-free SPSC (AnilloBytes), and memory is reserved when created.
#pragma once
#include <atomic>
#include <thread>
#include <vector>
#include "core/anillo.h"
#include "core/mapa_hash.h"

namespace lin {

class Precarga {
public:
    Precarga();
    ~Precarga();
    Precarga(const Precarga&) = delete;
    Precarga& operator=(const Precarga&) = delete;

    // Is the file `clave` already in memory (its data is `datos`, inside a mapping)? The
    // first time it asks the thread and returns false; true once the thread finished.
    bool listo(u64 clave, Bytes datos);
    // At the start of each frame (main thread): marks finished requests.
    void actualizar();
    u32 en_curso() const { return en_curso_; }

private:
    void bucle();

    MapaHash estado_{4096};  // key -> EN_CURSO or LISTO
    AnilloBytes pedidos_{1u << 16}, hechos_{1u << 16};
    std::vector<u8> msg_;    // from the main thread
    u32 en_curso_ = 0;
    std::atomic<u32> senal_{0};
    std::atomic<bool> salir_{false};
    std::thread hilo_;
};

}  // namespace lin
