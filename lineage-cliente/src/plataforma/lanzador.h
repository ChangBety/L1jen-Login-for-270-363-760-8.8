// Server launcher: a user command that opens a local proxy toward the server and prints its port
// (see Servidor::lanzador).
#pragma once
#include <atomic>
#include <memory>
#include <string>
#include <string_view>
#include "core/tipos.h"

namespace lin {

class Lanzador {
public:
    // Deadline for the command to provide the port; afterwards it is considered failed and may be retried.
    static constexpr u32 PLAZO_MS = 30000;
    // Deadline for "<comando> stop" on exit: the client shutdown waits no longer than this.
    static constexpr u32 PLAZO_STOP_MS = 2000;

    // Runs the command in the background. If there was a previous one, "<anterior> stop" runs first on the same thread (so a
    // proxy from a previous session is not left open, and the one for the same server is not stopped while it restarts).
    void iniciar(const std::string& comando);
    bool en_curso() const { return estado_ && !estado_->listo.load(); }
    // True once, when there is a response: puerto is the one it printed (0 = none given or deadline expired).
    bool terminado(u16& puerto);
    // Runs "<comando> stop" for the last started one, waiting at most PLAZO_STOP_MS, then forgets it.
    void parar();

private:
    struct Estado {
        std::atomic<bool> listo{false};
        std::atomic<u16> puerto{0};
        u64 inicio_ms = 0;
    };
    std::shared_ptr<Estado> estado_;
    std::string comando_;  // the last started one, for the "stop"
};

// Port in a launcher's output: the number following the word "port" ("port 25134", "port: 7001"), otherwise the one
// following an address ("127.0.0.1:7001 (pid 4242)", "localhost:7001"), otherwise the last number 1 to 65535; 0 if none.
u16 puerto_en_salida(std::string_view salida);
// Only the two marked forms ("port N" or "address:N"): with these there is no need to wait for the end of the output.
u16 puerto_marcado(std::string_view salida);

}  // namespace lin
