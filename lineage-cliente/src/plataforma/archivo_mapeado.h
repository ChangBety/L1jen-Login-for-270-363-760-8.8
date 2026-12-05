// Read-only memory-mapped file. The game's .pak (up to ~1.9 GB) are read without
// copying: the OS loads the pages that are touched.
#pragma once
#include <string>
#include <vector>
#include "core/tipos.h"

namespace lin {

class ArchivoMapeado {
public:
    ArchivoMapeado() = default;
    ~ArchivoMapeado() { cerrar(); }
    ArchivoMapeado(const ArchivoMapeado&) = delete;
    ArchivoMapeado& operator=(const ArchivoMapeado&) = delete;
    ArchivoMapeado(ArchivoMapeado&& o) noexcept { *this = static_cast<ArchivoMapeado&&>(o); }
    ArchivoMapeado& operator=(ArchivoMapeado&& o) noexcept;

    bool abrir(const std::string& ruta);
    void cerrar();
    Bytes datos() const { return {datos_, tam_}; }

private:
    const u8* datos_ = nullptr;
    size_t tam_ = 0;
};

// Brings the pages of a mapping segment from disk (so reading is not waited on later, when used).
// Blocks until they are in memory: called from the preload thread.
void traer_a_memoria(Bytes tramo);

// Reads a whole small file (fonts, maps). Returns empty if it does not exist.
bool leer_archivo(const std::string& ruta, std::vector<u8>& salida);

// On Linux, if `ruta` does not exist as-is, looks it up case-insensitively component by component
// (the original install mixes "Sprite.pak", "map/", "Music1012.mp3"). If not found, or on macOS
// and Windows (which do not distinguish case), returns `ruta`. Thread-safe. abrir and leer_archivo already use it.
std::string ruta_real(const std::string& ruta);

}  // namespace lin
