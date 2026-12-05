// Map segments map/<id>/<XXXXYYYY>.s32: 64×64 cells starting at (X-0x7E00)*64, (Y-0x7E00)*64.
//
// Format (handle_s32 from l1j-client):
//   64×64 × {u32 left soil, u32 right soil}   (value: tile set << 8 | tile)
//   u16 n, n × {u8 x in half-cells, u8 y, u32 tile}   (second soil layer: see below)
//   64×64 × {u16 left attribute, u16 right attribute}
//   u32 nobjects, nobjects × {u16 index, u16 ntiles, ntiles × {u8 x, u8 y, u8 layer, u32 tile}}
//     (an x=0xCD,y=0xCD pair is 7 bytes of filler that does not count)
//   u32 n, n × 5 bytes ("HideSwitches" from l1j-client; unused)
//   u32 n, n × u32 (tile sets used by the segment; unused)
//   u16 n, n portals × {u8 length, name, u8 x in half-cells, u8 y, u16 target map, i16, i16}
//     (the two i16 are unknown; l1j-client read portals with a different, wrong format)
//   u16 n (high bit: 10-byte entries), n × {u16 gfx, u16 x, u16 y [, i32]}  (fixed effects: see EfectoMapa)
// Cell order in the file is row by row: y outer, x inner. This is
// verified against the server maps in tests/test_recursos.cpp.
#pragma once
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include "core/tipos.h"

namespace lin {

constexpr int CELDAS_SEGMENTO = 64;

// Second soil layer (the n x 6-byte table after the soil): transparent tiles (the grass-edge
// tiles of 89.til 134, 156, 178, 182, 187, 190...) laid over the soil at half-cell. The soil layer
// alone leaves a regular grid of half-cell brown dirt in forests (map 4, around
// 32639,32985) because these tiles are what cover it. decodificar_s32 adds them as a
// pseudo-object of layer-0 pieces (the lowest layer, flush to the soil), so they draw over the soil
// and under the shadows.

struct TileObjetoMapa {
    u8 x, y;     // x in half-cells, y in cells (relative to the segment)
    u8 capa;
    i8 base;     // piece's foot row (see below) minus its own row (y - x/2); >= 0
    u32 tile;    // tile set << 8 | tile
};

// A map object (tree, house, fence): its pieces follow one another in tiles_objetos. The rectangle
// (in cells relative to the segment; border pieces may fall outside 0..63) lets the whole object be
// discarded without looking at its pieces.
struct ObjetoMapa {
    u32 primera, cantidad;
    u8 x0, y0, x1, y1;
    u16 gid = 0xFFFF;  // group id from the file (roof records reference it); 0xFFFF = none
};

// .s32 roof record (block after the tile objects): the object group `gid` fades out while the local player is
// in the cell. tipo 0 fades to 50%, tipo 1 fades to hidden. x is the cell column (half-cells / 2), relative to the segment.
struct TechoMapa {
    u8 x, y;
    u16 gid;
    u8 tipo;
};

// Draw order for map objects. An object (tree, house, fence) is many half-cell pieces; a tree
// crown sits higher on screen than the trunk. So that a character passing behind stays occluded,
// each piece is ordered by the object's lowest row in its screen column and the neighboring ones
// (±COLUMNAS_BASE half-columns): the crown uses the trunk's row, and a long wall uses its own
// section's row. Pieces are no wider than 24 px (verified on map 2005), so different columns do
// not overlap each other.
constexpr int COLUMNAS_BASE = 6;

// Low-layer pieces lie flush to the soil: tree shadows, sand patches, flowers. On
// map 2005 there are ~36 000 in layers 1–9 and almost none in 10–15; raised objects
// (trunks, crowns, fences, houses) start at 16 and rise by 4. They draw with the soil,
// under every character, and do not count toward object feet.
constexpr u8 CAPA_MAX_SUELO = 15;
inline bool pieza_de_suelo(const TileObjetoMapa& t) { return t.capa <= CAPA_MAX_SUELO; }

// Map portal (dungeon entrance, staircase, crossing): the original sends C_EnterPortal with
// its cell when trying to enter. Matches the server DungeonTable in most cases (see DESCUBRIMIENTOS).
struct PortalMapa {
    u8 x, y;    // cell relative to the segment
    u16 mapa;   // target
};

// Fixed map effect (s32 layer 8): a looping sprite (steam, sparks, algae) or an invisible light source ("dot range"). The
// original creates one object per entry when loading the segment (0x460580 -> 0x45f840 -> FUN_004cc980) with the light from luz_efecto_mapa.
// Extended entries (high bit of n, newer Justice client) carry one extra unused i32.
struct EfectoMapa {
    u16 gfx;
    u16 x, y;  // absolute game cell
};

struct SegmentoMapa {
    u16 base_x = 0, base_y = 0;                    // coordinates of the segment's (0,0) cell
    std::vector<u32> suelo;                        // [y][x][2]
    std::vector<u16> atributos;                    // [y][x][2]
    std::vector<TileObjetoMapa> tiles_objetos;     // flattened, in file order
    std::vector<ObjetoMapa> objetos;
    std::vector<PortalMapa> portales;
    std::vector<TechoMapa> techos;                 // sorted by (y, x); see techos_en
    std::vector<EfectoMapa> efectos;
    // Cells with a shadow piece (translucent tile; see tiles.h), one u64 per row. Reading the
    // .til is required to know this: computed by the renderer the first time it is needed.
    mutable std::vector<u64> sombra;

    u32 suelo_en(int x, int y, int mitad) const { return suelo[(y * CELDAS_SEGMENTO + x) * 2 + mitad]; }
    u16 atributo_en(int x, int y, int mitad) const { return atributos[(y * CELDAS_SEGMENTO + x) * 2 + mitad]; }
};

// Zone type of a cell, from its LEFT-half attribute (verified against the server maps on
// map 4: server tile & 0x30 == 0x10 <-> attribute bit 2, == 0x20 <-> bit 3; with both bits the
// server always says safe).
enum class TipoZona : u8 { NORMAL, SEGURA, COMBATE };
constexpr TipoZona tipo_zona_de_atributo(u16 atributo_izq) {
    if (atributo_izq & 4) return TipoZona::SEGURA;
    if (atributo_izq & 8) return TipoZona::COMBATE;
    return TipoZona::NORMAL;
}
// Label the original shows at the bottom right of the screen ("Normal zone" / "Safety zone" / "Combat zone").
constexpr const char* rotulo_zona(TipoZona t) {
    return t == TipoZona::SEGURA ? "Safety zone" : t == TipoZona::COMBATE ? "Combat zone" : "Normal zone";
}

// Roof records registered at the absolute segment cell (x, y) (empty if outside).
std::span<const TechoMapa> techos_en(const SegmentoMapa& s, int x, int y);

// File name of the segment containing cell (x, y).
std::string nombre_segmento(MapId mapa, int x, int y);
bool decodificar_s32(Bytes datos, int base_x, int base_y, SegmentoMapa& salida);
// The legacy format: the same with smaller fields. Some segments exist only this way (43 on map 4).
bool decodificar_seg(Bytes datos, int base_x, int base_y, SegmentoMapa& salida);

// Lightweight own format for generated maps (see generador_mapas/): uniform floor + one wall piece
// per blocked cell + a 64×64 grid. Header "MG01", u16 base_x, u16 base_y,
// u32 left floor, u32 right floor, u8 wall layer, u32 wall tile, and 64×64 bytes (0=floor, 1=wall).
bool decodificar_mg(Bytes datos, int base_x, int base_y, SegmentoMapa& salida);
// Picks the decoder by path extension (.mg -> generated, .seg -> legacy; otherwise .s32).
bool decodificar_segmento(std::string_view ruta, Bytes datos, int base_x, int base_y, SegmentoMapa& salida);

}  // namespace lin
