// Descompresión de las entradas de los .pak con índice _EXT (ver docs/analisis/FORMATOS_PAK.md).
// El índice guarda el tamaño sin comprimir y el guardado; acá se llena el búfer del primero.
#pragma once
#include <cstddef>
#include "core/tipos.h"

namespace lin {

// zlib (con cabecera 78 9C / 78 DA) y brotli (flujo crudo). `salida` ya tiene el tamaño sin
// comprimir. Devuelven false si el flujo está dañado o si no descomprime a exactamente `tam` bytes.
bool descomprimir_zlib(const u8* datos, size_t n, u8* salida, size_t tam);
bool descomprimir_brotli(const u8* datos, size_t n, u8* salida, size_t tam);

}  // namespace lin