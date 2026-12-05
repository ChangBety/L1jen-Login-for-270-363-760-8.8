#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include "recursos/compresion.h"
#include "recursos/des.h"
#include "recursos/pak.h"

namespace lin {

static char minuscula(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c; }

u64 hash_nombre(std::string_view nombre) {
    u64 h = 0xcbf29ce484222325ull;
    for (char c : nombre) {
        h ^= static_cast<u8>(minuscula(c));
        h *= 0x100000001b3ull;
    }
    return h;
}

static u32 le_u32(const u8* p) {
    return static_cast<u32>(p[0]) | (static_cast<u32>(p[1]) << 8) | (static_cast<u32>(p[2]) << 16) |
           (static_cast<u32>(p[3]) << 24);
}

// An _EXT entry is 128 bytes; its name is ASCII and ends before byte 112. Encrypted entries give
// arbitrary bytes, which is how the DES variant of Text.idx is recognised.
static bool nombres_legibles(const u8* entradas, size_t n) {
    const size_t mirar = n < 8 ? n : 8;
    for (size_t i = 0; i < mirar; ++i) {
        const u8* e = entradas + i * 128 + 16;
        size_t largo = 0;
        while (largo < 112 && e[largo]) ++largo;
        if (largo == 0 || largo == 112) return false;
        for (size_t k = 0; k < largo; ++k)
            if (e[k] < 0x20 || e[k] > 0x7e) return false;
    }
    return true;
}

bool Pak::abrir(const std::string& base, bool indice_cifrado, bool avisar) {
    std::vector<u8> idx;
    if (!leer_archivo(base + ".idx", idx) || idx.size() < 4) {
        if (avisar) LIN_LOG("No se pudo leer %s.idx", base.c_str());
        return false;
    }
    if (!datos_.abrir(base + ".pak")) {
        if (avisar) LIN_LOG("No se pudo abrir %s.pak", base.c_str());
        return false;
    }
    if (idx.size() >= 8 && std::memcmp(idx.data(), "_EXT", 4) == 0) return abrir_ext(idx, base, avisar);
    ext_ = false;
    cifrado_ = false;
    contenido_en_claro_ = false;
    descomprimidos_.clear();
    LectorBinario l{idx};
    u32 n = l.u32_();
    if (static_cast<size_t>(n) * 28 + 4 > idx.size()) return false;
    if (indice_cifrado) Des(CLAVE_DES_LINEAGE).descifrar(idx.data() + 4, static_cast<size_t>(n) * 28);
    entradas_.clear();
    entradas_.reserve(n);
    for (u32 i = 0; i < n; ++i) {
        Entrada e{};
        e.offset = l.u32_();
        Bytes nom = l.tomar(20);
        e.tam = l.u32_();
        size_t len = 0;
        while (len < 20 && nom[len]) {
            e.nombre.push_back(minuscula(static_cast<char>(nom[len])));
            ++len;
        }
        e.guardado = e.tam;
        e.compresion = 0;
        // Discard entries that run past the end of the .pak (the original index has some broken ones).
        if (static_cast<u64>(e.offset) + e.tam > datos_.datos().size()) continue;
        e.hash = hash_nombre(e.nombre);
        entradas_.push_back(std::move(e));
    }
    // For repeated names the last index entry wins: stable_sort + searching from the end.
    std::stable_sort(entradas_.begin(), entradas_.end(), [](const Entrada& a, const Entrada& b) { return a.hash < b.hash; });
    return true;
}

bool Pak::abrir_ext(std::vector<u8>& idx, const std::string& base, bool avisar) {
    const size_t n = le_u32(idx.data() + 4);
    if (n == 0 || 8 + n * 128 > idx.size()) {
        if (avisar) LIN_LOG("%s.idx: el índice _EXT está incompleto", base.c_str());
        return false;
    }
    ext_ = true;
    cifrado_ = false;
    contenido_en_claro_ = false;
    descomprimidos_.clear();
    u8* entradas = idx.data() + 8;
    if (!nombres_legibles(entradas, n)) {
        // Algunas instalaciones (V880) cifran las entradas con el DES del juego a partir del byte 8
        // (la cabecera _EXT + cantidad queda en claro). Ver docs/analisis/FORMATOS_PAK.md §3.
        Des(CLAVE_DES_LINEAGE).descifrar(entradas, n * 128);
        if (!nombres_legibles(entradas, n)) {
            if (avisar) LIN_LOG("%s.idx: los nombres del índice _EXT no se pueden leer", base.c_str());
            return false;
        }
        cifrado_ = true;
    }
    entradas_.clear();
    entradas_.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        const u8* p = entradas + i * 128;
        Entrada e{};
        e.offset = le_u32(p);
        e.tam = le_u32(p + 4);
        e.guardado = le_u32(p + 8);
        e.compresion = le_u32(p + 12);
        size_t len = 0;
        while (len < 111 && p[16 + len]) {
            e.nombre.push_back(minuscula(static_cast<char>(p[16 + len])));
            ++len;
        }
        if (len == 0 || e.tam == 0) continue;
        if (e.guardado == 0) e.guardado = e.tam;
        if (static_cast<u64>(e.offset) + e.guardado > datos_.datos().size()) continue;
        e.hash = hash_nombre(e.nombre);
        entradas_.push_back(std::move(e));
    }
    std::stable_sort(entradas_.begin(), entradas_.end(), [](const Entrada& a, const Entrada& b) { return a.hash < b.hash; });
    return true;
}

// Content of an entry that needs work: DES (some Text.idx/_EXT installs), decompression, or both.
// The result is cached for the life of the Pak, because callers keep views into it (ArchivoSpr).
Bytes Pak::procesar(const Entrada& e) const {
    std::lock_guard l(mu_);
    if (auto it = descomprimidos_.find(e.offset); it != descomprimidos_.end())
        return Bytes(it->second->data(), it->second->size());

    const Bytes guardado = datos_.datos().subspan(e.offset, e.guardado);
    auto salida = std::make_shared<std::vector<u8>>();

    if (e.compresion == 0) {
        salida->assign(guardado.begin(), guardado.end());
        if (cifrado_) {
            Des(CLAVE_DES_LINEAGE).descifrar(salida->data(), salida->size());
            contenido_en_claro_ = true;
        }
    } else {
        auto inflar = [&](const u8* p, size_t n) {
            salida->assign(e.tam, 0);
            if (e.compresion == 2) return descomprimir_brotli(p, n, salida->data(), salida->size());
            if (e.compresion == 1) return descomprimir_zlib(p, n, salida->data(), salida->size());
            return false;
        };
        bool ok = inflar(guardado.data(), guardado.size());
        if (!ok && cifrado_) {
            // Orden A: el .pak guarda DES(brotli(archivo)) — se descifra y después se descomprime.
            std::vector<u8> copia(guardado.begin(), guardado.end());
            Des(CLAVE_DES_LINEAGE).descifrar(copia.data(), copia.size());
            ok = inflar(copia.data(), copia.size());
        }
        if (!ok && cifrado_) {
            // Orden B: brotli(DES(archivo)) — se descomprime y después se descifra.
            if (inflar(guardado.data(), guardado.size())) {
                Des(CLAVE_DES_LINEAGE).descifrar(salida->data(), salida->size());
                ok = true;
            }
        }
        if (!ok) {
            LIN_LOG("Pak: no se pudo descomprimir %s (compresión %u)", e.nombre.c_str(), e.compresion);
            return {};
        }
        if (cifrado_) contenido_en_claro_ = true;
    }
    const auto* datos = salida.get();
    descomprimidos_.emplace(e.offset, std::move(salida));
    return Bytes(datos->data(), datos->size());
}

Bytes Pak::buscar(std::string_view nombre) const {
    u64 h = hash_nombre(nombre);
    auto it = std::upper_bound(entradas_.begin(), entradas_.end(), h, [](u64 v, const Entrada& e) { return v < e.hash; });
    if (it == entradas_.begin() || (it - 1)->hash != h) return {};
    const Entrada& e = *(it - 1);
    if (e.compresion == 0 && !cifrado_) return datos_.datos().subspan(e.offset, e.tam);
    return procesar(e);
}

bool Recursos::abrir(const std::string& carpeta, const std::vector<std::string>& extras) {
    carpeta_ = carpeta;
    fuentes_.clear();
    bool ok = true;
    auto agregar = [&](const std::string& c, bool primaria) {
        auto f = std::make_unique<Fuente>();
        f->carpeta = c;
        bool bien = f->sprite_base.abrir(c + "Sprite", false, primaria);
        bien = f->tile.abrir(c + "Tile", false, primaria) && bien;
        bien = f->texto.abrir(c + "Text", true, primaria) && bien;
        char nombre[16];
        for (int i = 0; i < 16; ++i) {
            std::snprintf(nombre, sizeof nombre, "Sprite%02d", i);
            f->sprite_hash[i].abrir(c + nombre, false, false);  // optional: older installs do not have them
        }
        if (primaria) ok = bien;
        fuentes_.push_back(std::move(f));  // an extra folder without paks still serves its loose files
    };
    agregar(carpeta, true);
    for (const std::string& e : extras) {
        if (e.empty()) continue;
        agregar(e.back() == '/' ? e : e + '/', false);
    }
    return ok;
}

// Loose file <dir>/<nombre> of a font pack (case-insensitive on Linux), mapped once and cached.
Bytes Recursos::suelto(const Fuente& f, std::string_view dir, std::string_view nombre) {
    std::string clave(dir);
    clave += nombre;
    std::lock_guard l(f.mu);
    auto it = f.sueltos.find(clave);
    if (it == f.sueltos.end()) {
        ArchivoMapeado m;
        std::error_code ec;
        const std::string ruta = ruta_real(f.carpeta + clave);
        if (std::filesystem::is_regular_file(ruta, ec)) m.abrir(ruta);
        it = f.sueltos.emplace(std::move(clave), std::move(m)).first;
    }
    return it->second.datos();
}

Bytes Recursos::en_fuente(const Fuente& f, std::string_view nombre) {
    unsigned suma = 0;
    for (char c : nombre) suma += static_cast<u8>(minuscula(c));
    Bytes b = f.sprite_hash[suma & 15].buscar(nombre);
    if (b.empty()) b = f.sprite_base.buscar(nombre);
    return b.empty() ? suelto(f, "sprite/", nombre) : b;
}

Bytes Recursos::sprite(std::string_view nombre) const {
    for (const auto& f : fuentes_)
        if (Bytes b = en_fuente(*f, nombre); !b.empty()) return b;
    return {};
}

Bytes Recursos::sprite_base(std::string_view nombre) const {
    for (const auto& f : fuentes_)
        if (Bytes b = f->sprite_base.buscar(nombre); !b.empty()) return b;
    return {};
}

int Recursos::fuente_de_sprite(std::string_view nombre) const {
    for (size_t i = 0; i < fuentes_.size(); ++i)
        if (!en_fuente(*fuentes_[i], nombre).empty()) return static_cast<int>(i);
    return -1;
}

Bytes Recursos::tile(std::string_view nombre) const {
    for (const auto& f : fuentes_) {
        Bytes b = f->tile.buscar(nombre);
        if (b.empty()) b = suelto(*f, "Tile/", nombre);
        if (!b.empty()) return b;
    }
    return {};
}

static bool es_html(std::string_view n) {
    auto fin = [&](std::string_view e) { return n.size() >= e.size() && n.substr(n.size() - e.size()) == e; };
    return fin(".html") || fin(".htm");
}

bool Recursos::texto(std::string_view nombre, std::vector<u8>& salida) const {
    const size_t n = es_html(nombre) ? fuentes_.size() : 1;  // ids de texto solo de la principal
    for (size_t i = 0; i < n; ++i) {
        // 中文覆盖：<juego>/text/<nombre> 里的明文 UTF-8 文件优先于 Text.pak（不加密），
        // 用来放翻译好的页面和 desc-e.tbl，不用重新打包原生 Text.pak。
        if (Bytes suelto_txt = suelto(*fuentes_[i], "text/", nombre); !suelto_txt.empty()) {
            salida.assign(suelto_txt.begin(), suelto_txt.end());
            return true;
        }
        Bytes b = fuentes_[i]->texto.buscar(nombre);
        if (b.empty()) continue;
        salida.assign(b.begin(), b.end());
        // Con índice _EXT cifrado, Pak ya descifró (tenía que descomprimir antes); si no, el DES va acá.
        if (!fuentes_[i]->texto.contenido_en_claro())
            Des(CLAVE_DES_LINEAGE).descifrar(salida.data(), salida.size());
        return true;
    }
    return false;
}

std::string Recursos::ruta_archivo(const std::string& relativa) const {
    std::error_code ec;
    for (const auto& f : fuentes_)
        if (std::filesystem::exists(ruta_real(f->carpeta + relativa), ec)) return f->carpeta + relativa;
    return carpeta_ + relativa;
}

}  // namespace lin
