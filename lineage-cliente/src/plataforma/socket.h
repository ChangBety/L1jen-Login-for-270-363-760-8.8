// Minimal blocking TCP socket for the network thread, and non-blocking local connections for
// live control. Descriptors are opaque (intptr_t): int on POSIX, SOCKET on Windows.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include "core/tipos.h"

namespace lin {

// Initializes the system network once (WSAStartup on Windows; nothing on POSIX). May be called from
// any thread and as many times as needed.
bool iniciar_red();

class SocketTcp {
public:
    ~SocketTcp() { cerrar(); }
    // Waits for the connection until `timeout_ms`; if `cancelar` becomes true, gives up within ≤ 100 ms.
    // shortcut: name resolution (getaddrinfo) cannot be cancelled; with an IP it is immediate.
    bool conectar(const std::string& host, u16 puerto, int timeout_ms = 5000, const std::atomic<bool>* cancelar = nullptr);
    // Reads exactly n bytes (blocks). false if the connection closed or an error occurred.
    bool leer_exacto(u8* destino, size_t n);
    bool escribir(const u8* datos, size_t n);
    // Unblocks a pending leer_exacto from another thread (shutdown) and frees the socket.
    void cerrar();

private:
    // Atomic: cerrar() arrives from a different thread than the one connecting and reading.
    std::atomic<std::intptr_t> fd_{-1};
};

// Local live-control connections (development only). `direccion` is the path of a file
// socket (AF_UNIX, POSIX only) or "tcp:<puerto>" on 127.0.0.1 (port 0: a free one). Everything is non
// blocking and polled once per frame.
using DescLocal = std::intptr_t;
constexpr DescLocal SIN_DESC = -1;

// Opens the listener. `descripcion` is left with where it ended up (the path, or "tcp:127.0.0.1:<puerto>") or, if
// it failed, the reason.
DescLocal local_escuchar(const std::string& direccion, int max_conexiones, std::string& descripcion);
DescLocal local_aceptar(DescLocal escucha);  // SIN_DESC if none waiting
// Bytes read; 0 if nothing has arrived yet; -1 if the connection closed or failed.
i64 local_recibir(DescLocal d, char* destino, size_t n);
// Bytes sent; 0 if the system buffer is full; -1 if it failed.
i64 local_enviar(DescLocal d, const char* datos, size_t n);
void local_cerrar(DescLocal d);
// Closes the listener and, if it was a file socket, removes it.
void local_dejar_de_escuchar(DescLocal escucha, const std::string& direccion);

}  // namespace lin
