// Tile sets N.til (in Tile.pak).
//
// Format: u16 count, (count+1) × u32 offsets relative to the data, then data. Each tile starts
// with a type byte: if bit 1 is set it is a transparent tile (x,y,width,height header and
// RGB555 run rows); otherwise it is a solid 24×24 diamond half with row widths
// 2,4,…,24,22,…,2,0 (288 RGB555 pixels). The same data serves as the left half (right-aligned)
// or right half (left-aligned) of the cell.
//
// If bit 2 is also set (types 0x06/0x07) the tile is translucent: these are tree and house
// shadows (layers 1–9; all dark gray or black on map 2005, and almost no raised piece has
// it). They are decoded with alpha ALFA_TRANSLUCIDO: the original blended them with the
// soil instead of painting them black.
#pragma once
#include "recursos/imagen.h"
#include "recursos/modo_mezcla.h"

namespace lin {

struct JuegoTiles {
    Bytes datos;           // the full .til
    u32 cantidad = 0;

    bool abrir(Bytes til);
    Bytes tile(u32 i) const;
    // Decodes one half of a tile; for a transparent tile the half does not matter.
    bool decodificar(u32 i, bool derecha, ImagenRGBA& salida) const;
    bool translucido(u32 i) const;
    // Light tile (type bit 0x10: candle/brazier flames and their glow): drawn additively, so its dark
    // background adds nothing instead of showing as an opaque rectangle.
    bool aditivo(u32 i) const;
    // Tile blend mode (type byte 0x10 screen, 0x04 average, 0x20 multiply, in that priority).
    ModoMezcla modo(u32 i) const;
    // Filler tile for "no soil" (type bit 0x08; only 47.til #199/#202): never drawn, the void is black.
    bool vacio(u32 i) const;
};

// Inventory icons N.tbt (in SpriteNN.pak; N = inventory gfx of the item): same
// format as a transparent tile, without the type byte.
bool decodificar_tbt(Bytes tbt, ImagenRGBA& salida);

constexpr int ANCHO_MEDIO_TILE = 24;
constexpr int ALTO_TILE = 24;
constexpr u8 ALFA_TRANSLUCIDO = 128;
// Type byte bit that makes a transparent-format tile translucent (50% average): 0x04 (shadows). Bit 0x20 (blood
// stains, bones and dust on dungeon floors) is a multiply blend handled by the GPU, not baked into the alpha.
constexpr u8 TILE_TRANSLUCIDO = 0x04;
constexpr u8 TILE_VACIO = 0x08;
constexpr u8 TILE_ADITIVO = 0x10;

}  // namespace lin
