// Original game .idx/.pak containers.
//
// Classic .idx: u32 count + count × {u32 offset, char name[20], u32 size}. In Text.idx the
// entries are DES-encrypted. The .pak is memory-mapped and a file is a slice of it.
//
// _EXT .idx (newer clients, 8.x): "_EXT" + u32 count + count × 128 bytes
// {u32 offset, u32 size, u32 stored size, u32 compression, char name[112]}, with compression
// 0 = none, 1 = zlib, 2 = brotli. Some installs (V880) also DES-encrypt the entries from byte 8
// (docs/analisis/FORMATOS_PAK.md). Compressed files are decompressed on first use and kept.
//
// Sprites: a file is looked up first in SpriteNN.pak, with NN = (sum of the name's bytes)
// & 15, and if absent in Sprite.pak (getHashIndex of l1j-client). The SpriteNN hold the
// newer versions (e.g. the login's 814.png is in Sprite00, not Sprite.pak).
#pragma once
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <string_view>
#include <vector>
#include "plataforma/archivo_mapeado.h"

namespace lin {

class Pak {
public:
    bool abrir(const std::string& ruta_sin_extension, bool indice_cifrado, bool avisar = true);  // notify: log on failure
    // Returns the content (view into the mapped file, or into the decompressed cache) or empty if it
    // does not exist. Name in lowercase.
    Bytes buscar(std::string_view nombre) const;
    size_t cantidad() const { return entradas_.size(); }
    // For the browser: name of entry i.
    std::string_view nombre(size_t i) const { return entradas_[i].nombre; }
    // True if the .idx is in the _EXT format (needs decompression for some entries).
    bool ext() const { return ext_; }
    // True if the files come out already decrypted (the _EXT Text of newer clients, where Pak
    // undoes the DES itself because it has to decompress first). The caller must not decrypt again.
    bool contenido_en_claro() const { return contenido_en_claro_; }

private:
    struct Entrada {
        u64 hash;
        u32 offset, tam;
        u32 guardado;  // bytes stored in the .pak (compressed or not)
        u32 compresion;  // 0 ninguna, 1 zlib, 2 brotli
        std::string nombre;
    };
    bool abrir_ext(std::vector<u8>& idx, const std::string& base, bool avisar);
    Bytes procesar(const Entrada& e) const;
    std::vector<Entrada> entradas_;  // sorted by hash for binary search
    ArchivoMapeado datos_;
    bool ext_ = false;
    bool cifrado_ = false;          // entries (and files) go with the game's DES
    mutable bool contenido_en_claro_ = false;  // procesar() already undoes the DES
    // Files decompressed so far, by offset in the .pak. They live as long as the Pak (and the
    // ArchivoSpr views into them do too); a sprite is decompressed once and then reused.
    mutable std::mutex mu_;
    mutable std::unordered_map<u32, std::shared_ptr<std::vector<u8>>> descomprimidos_;
};

u64 hash_nombre(std::string_view nombre);  // 64-bit FNV-1a over the lowercase name

// All game containers. The first source is the main install (game=); the following are
// the game_extra= folders, tried in order for what the earlier ones lack (sprites, tiles, loose files in
// sprite/ and map/, html pages). Text tables (.tbl, .def, spells) come only from the main one.
class Recursos {
public:
    bool abrir(const std::string& carpeta_juego, const std::vector<std::string>& extras = {});
    const std::string& carpeta() const { return carpeta_; }

    Bytes sprite(std::string_view nombre) const;  // SpriteNN.pak, Sprite.pak, loose sprite/ per source
    Bytes tile(std::string_view nombre) const;    // Tile.pak, loose Tile/ per source
    // Text.pak: files are also DES-encrypted; they are returned already decrypted.
    bool texto(std::string_view nombre, std::vector<u8>& salida) const;
    // First source that has `relativa` (e.g. "map/4/7fff8000.s32", "sound/12.wav"); the main source path if none.
    std::string ruta_archivo(const std::string& relativa) const;
    // It is not recorded which source (0 = main) served the last lookups; this says where a sprite name resolves.
    // The same lookup but only in Sprite.pak (the base file): the SpriteNN.pak hash patches are skipped. The captured 2009 client
    // still shows the base art of some interface images (bottom bar buttons) that the patches replaced.
    Bytes sprite_base(std::string_view nombre) const;
    int fuente_de_sprite(std::string_view nombre) const;
    size_t fuentes() const { return fuentes_.size(); }
    const std::string& carpeta_de(size_t i) const { return fuentes_[i]->carpeta; }

    const Pak& pak_sprites_base() const { return fuentes_[0]->sprite_base; }
    const Pak& pak_textos() const { return fuentes_[0]->texto; }

private:
    struct Fuente {
        std::string carpeta;
        Pak sprite_base, sprite_hash[16], tile, texto;
        mutable std::mutex mu;  // loose-file cache (sprite() is called from several threads)
        mutable std::unordered_map<std::string, ArchivoMapeado> sueltos;  // empty mapping = known to be missing
    };
    static Bytes suelto(const Fuente& f, std::string_view dir, std::string_view nombre);
    static Bytes en_fuente(const Fuente& f, std::string_view nombre);
    std::string carpeta_;
    std::vector<std::unique_ptr<Fuente>> fuentes_;
};

}  // namespace lin
