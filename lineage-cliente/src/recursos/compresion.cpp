#include <brotli/decode.h>
#include <zlib.h>
#include "recursos/compresion.h"

namespace lin {

bool descomprimir_zlib(const u8* datos, size_t n, u8* salida, size_t tam) {
    if (tam == 0) return n == 0;
    uLongf destino = static_cast<uLongf>(tam);
    // uncompress2 deja en `destino` lo que realmente se escribió: tiene que ser exactamente `tam`.
    if (uncompress2(salida, &destino, datos, reinterpret_cast<uLongf*>(&n)) != Z_OK) return false;
    return destino == static_cast<uLongf>(tam);
}

bool descomprimir_brotli(const u8* datos, size_t n, u8* salida, size_t tam) {
    if (tam == 0) return n == 0;
    size_t destino = tam;
    const BrotliDecoderResult r = BrotliDecoderDecompress(n, datos, &destino, salida);
    return r == BROTLI_DECODER_RESULT_SUCCESS && destino == tam;
}

}  // namespace lin