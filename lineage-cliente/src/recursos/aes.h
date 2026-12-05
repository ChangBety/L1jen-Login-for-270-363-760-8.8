// Standard AES-128 (FIPS-197), decrypt only: what is needed for the encrypted files of Text.pak
// (list.spz) and the Remastered (.xml, .json, .ui). Format in docs/analisis/FORMATOS_PAK.md.
#pragma once
#include "core/tipos.h"

namespace lin {

class Aes128 {
public:
    explicit Aes128(const u8 clave[16]);
    void descifrar_bloque(u8 bloque[16]) const;

private:
    u8 subclaves_[176];
};

// Decrypt in place like the game: CBC without padding over the full 16-byte blocks; the n % 16
// final bytes do not go through AES, they use XOR against the first bytes of the last encrypted block.
// With fewer than 16 bytes there is no block and the data stays unchanged.
void descifrar_cbc(const Aes128& aes, const u8 iv[16], u8* datos, size_t n);
// descifrar_cbc with the client's key and vector.
void descifrar_aes_lineage(u8* datos, size_t n);

}  // namespace lin
