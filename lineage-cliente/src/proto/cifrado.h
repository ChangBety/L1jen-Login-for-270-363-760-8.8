// Lineage stream cipher (PROTOCOLO_RED.md §4; identical to L1J-JP's Cipher.java).
// 8-byte key derived from the initial packet seed, with independent state in each
// direction. After each packet: k[0..3] ^= first 4 plaintext bytes; k[4..7] += 0x287EFFC3.
#pragma once
#include "core/tipos.h"

namespace lin {

class Cifrado {
public:
    explicit Cifrado(u32 semilla);
    // The body must have at least 4 bytes (the client pads to multiples of 4).
    void cifrar(u8* d, size_t n);
    void descifrar(u8* d, size_t n);

private:
    u8 k_[8];
    void actualizar(const u8 claro[4]);
};

}  // namespace lin
