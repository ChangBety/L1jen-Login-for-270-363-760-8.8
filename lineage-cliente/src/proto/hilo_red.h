// Connection to the server on dedicated threads; the main thread never blocks.
//
// - Reader thread: reads [u16 length][body], decrypts and enqueues the body in `entrada`.
//   The first packet (INITPACKET, unencrypted) carries the seed and creates both ciphers.
// - Writer thread: takes bodies from `salida`, encrypts and sends them.
// Each cipher is used by one thread only, so there are no locks on cryptographic state.
#pragma once
#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include "core/anillo.h"
#include "plataforma/socket.h"
#include "proto/cifrado.h"
#include "proto/opcodes.h"

namespace lin {

enum class EstadoRed : int { INACTIVA, CONECTANDO, CONECTADA, CERRADA, ERROR };

class HiloRed {
public:
    ~HiloRed() { cerrar(); }
    void iniciar(const std::string& host, u16 puerto, const TablaOpcodes& tabla);
    void cerrar();
    // Main thread.
    bool sacar(std::vector<u8>& cuerpo) { return entrada_.sacar(cuerpo); }
    void enviar(Bytes cuerpo);
    // In game, the writer thread sends C_KeepAlive every 20 s on its own.
    void en_juego(bool si) { en_juego_ = si; }
    EstadoRed estado() const { return estado_.load(); }
    const std::string& error() const { return error_; }

private:
    void leer();
    void escribir();

    SocketTcp socket_;
    TablaOpcodes tabla_{};
    std::string host_, error_;
    u16 puerto_ = 0;
    std::unique_ptr<Cifrado> rx_, tx_;
    AnilloBytes entrada_{1u << 22};
    AnilloBytes salida_{1u << 18};
    std::thread lector_, escritor_;
    std::mutex mtx_;  // only to wake the writer
    std::condition_variable cv_;
    std::atomic<EstadoRed> estado_{EstadoRed::INACTIVA};
    std::atomic<bool> parar_{false};
    std::atomic<bool> en_juego_{false};
};

}  // namespace lin
