// Map segment (.s32) loading on a separate thread. Reading and decoding one takes 0.5–1 ms, and
// crossing into a new zone several entered in the same frame (up to ~5 ms). The render requests them
// with margin outside the screen (segmento_cargado) and receives them one or two frames later.
// Requests are few (one per new segment): a queue with a mutex is enough.
#pragma once
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "recursos/mapa.h"

namespace lin {

class CargadorSegmentos {
public:
    struct Hecho {
        u64 clave;
        bool ok;  // false: does not exist on disk
        SegmentoMapa s;
    };

    CargadorSegmentos();
    ~CargadorSegmentos();
    CargadorSegmentos(const CargadorSegmentos&) = delete;
    CargadorSegmentos& operator=(const CargadorSegmentos&) = delete;

    void pedir(std::string ruta, u64 clave, int base_x, int base_y);
    // Appends the segments finished since the last call to `salida`.
    void recoger(std::vector<Hecho>& salida);

private:
    struct Pedido {
        std::string ruta;
        u64 clave;
        int base_x, base_y;
    };
    void bucle();

    std::mutex mu_;
    std::condition_variable cv_;
    std::vector<Pedido> pedidos_;
    std::vector<Hecho> hechos_;
    bool salir_ = false;
    std::thread hilo_;
};

}  // namespace lin
