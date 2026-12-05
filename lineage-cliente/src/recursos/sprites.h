// Sprite files "G-S.spr" (G = gfx, S = sub-sprite; for directional actions the
// sub-sprite is base + heading). Format (sprite_motion.cpp of l1j-client):
//
//   [optional "SPR_0"]  i8 n
//   if n < 0: u8 palette entries (0 = 256), RGB555 palette, i8 n
//   n × frame { i16 x1, y1, x2, y2; u32 ?; u16 ntiles; ntiles × {i8 x, i8 y, u8 h, u16 tile} }
//   u32 ntiles, ntiles × u32 offset, u32 size, tile data
//
// Each tile is an image with transparency: x, y, width, height (bytes) and rows in spans; with
// a palette pixels are 1-byte indices, otherwise RGB555. A tile's position in the frame uses
// half-cell coordinates: x in half-cells, y in cells (24×12 isometric projection).
#pragma once
#include <vector>
#include "recursos/imagen.h"

namespace lin {

struct TileDeFrame {
    i8 x, y;
    u8 h;
    u16 tile;
};

struct FrameSpr {
    i16 x1, y1, x2, y2;
    u32 primer_tile, ntiles;  // range in ArchivoSpr::tiles_frame
};

struct ArchivoSpr {
    std::vector<FrameSpr> frames;
    std::vector<TileDeFrame> tiles_frame;  // flattened: the tiles of all frames
    std::vector<Bytes> tiles;              // data of each tile (views into the .spr)
    std::vector<u16> paleta;               // empty if pixels are RGB555

    bool abrir(Bytes spr);
    // Compose the full frame into a single image; ox/oy stay relative to the cell anchor.
    bool componer_frame(u32 frame, ImagenRGBA& salida) const;
};

// On-screen offset of a part's cell corner from the frame anchor: x in half-cells, y in cells (24 x 12 isometric).
void posicion_tile(const TileDeFrame& t, int& px, int& py);

// Number of images in a .spr reading only the header; 0 if empty or broken.
u32 contar_frames_spr(Bytes spr);

}  // namespace lin
