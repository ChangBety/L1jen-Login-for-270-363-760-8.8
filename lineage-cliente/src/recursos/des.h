// Standard DES (FIPS 46-3) in ECB mode, only what Text.pak / Text.idx needs.
// The game key is "~!@#%^$<" (see resources/pack.cpp of l1j-client).
#pragma once
#include "core/tipos.h"

namespace lin {

class Des {
public:
    explicit Des(const u8 clave[8]);
    void cifrar_bloque(u8 bloque[8]) const;
    void descifrar_bloque(u8 bloque[8]) const;
    // Decrypt the full 8-byte blocks in place; the final remainder stays unchanged (like the game).
    void descifrar(u8* datos, size_t n) const;

private:
    void procesar(u8 bloque[8], bool descifrando) const;
    u64 subclaves_[16];
};

extern const u8 CLAVE_DES_LINEAGE[8];

}  // namespace lin
