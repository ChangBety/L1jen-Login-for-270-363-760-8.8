// Lock-free SPSC queue (single producer, single consumer) for variable-length messages.
// Each message is stored as [u16 length][bytes]. It connects the network thread to the main thread.
#pragma once
#include <atomic>
#include <vector>
#include "core/tipos.h"

namespace lin
{

    class AnilloBytes
    {
    public:
        explicit AnilloBytes(size_t capacidad_pot2 = 1u << 20) : buf_(capacidad_pot2), mascara_(capacidad_pot2 - 1) {}

        // Producer. Returns false if there is no room (the message is not enqueued).
        bool empujar(Bytes msg)
        {
            if (msg.size() > 0xFFFF)
                return false;
            size_t total = 2 + msg.size();
            size_t cab = cabeza_.load(std::memory_order_relaxed);
            size_t cola = cola_.load(std::memory_order_acquire);
            if (buf_.size() - (cab - cola) < total)
                return false;
            u8 len[2] = {static_cast<u8>(msg.size()), static_cast<u8>(msg.size() >> 8)};
            copiar_en(cab, len, 2);
            copiar_en(cab + 2, msg.data(), msg.size());
            cabeza_.store(cab + total, std::memory_order_release);
            return true;
        }

        // Consumer. Copies the next message into `salida` and returns true; false if empty.
        bool sacar(std::vector<u8> &salida)
        {
            size_t cola = cola_.load(std::memory_order_relaxed);
            size_t cab = cabeza_.load(std::memory_order_acquire);
            if (cab == cola)
                return false;
            u8 len[2];
            copiar_de(cola, len, 2);
            size_t n = len[0] | (len[1] << 8);
            salida.resize(n);
            copiar_de(cola + 2, salida.data(), n);
            cola_.store(cola + 2 + n, std::memory_order_release);
            return true;
        }

        bool vacio() const { return cabeza_.load(std::memory_order_acquire) == cola_.load(std::memory_order_acquire); }
        // Discards everything. Only safe with no producer or consumer running (before starting the threads).
        void vaciar()
        {
            cabeza_.store(0, std::memory_order_relaxed);
            cola_.store(0, std::memory_order_relaxed);
        }

    private:
        void copiar_en(size_t pos, const u8 *src, size_t n)
        {
            for (size_t i = 0; i < n; ++i)
                buf_[(pos + i) & mascara_] = src[i];
        }
        void copiar_de(size_t pos, u8 *dst, size_t n) const
        {
            for (size_t i = 0; i < n; ++i)
                dst[i] = buf_[(pos + i) & mascara_];
        }

        std::vector<u8> buf_;
        size_t mascara_;
        alignas(64) std::atomic<size_t> cabeza_{0};
        alignas(64) std::atomic<size_t> cola_{0};
    };

} // namespace lin
