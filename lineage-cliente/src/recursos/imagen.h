// Decode game images to RGBA8. Decoded images are transient:
// they are uploaded to the GPU atlas and the buffer is reused for the next one.
#pragma once
#include <vector>
#include "core/tipos.h"

namespace lin {

struct ImagenRGBA {
    u16 ancho = 0, alto = 0;
    i16 ox = 0, oy = 0;      // draw offset relative to the anchor
    std::vector<u32> px;     // 0xAABBGGRR (R,G,B,A bytes in memory)

    void preparar(u16 w, u16 h) {
        ancho = w;
        alto = h;
        ox = oy = 0;
        px.assign(static_cast<size_t>(w) * h, 0);
    }
    bool vacia() const { return ancho == 0 || alto == 0; }
};

// Game RGB555 (0RRRRRGGGGGBBBBB) to opaque RGBA8.
inline u32 rgb555(u16 c) {
    u32 r = (c >> 10) & 31, g = (c >> 5) & 31, b = c & 31;
    r = (r << 3) | (r >> 2);
    g = (g << 3) | (g >> 2);
    b = (b << 3) | (b >> 2);
    return r | (g << 8) | (b << 16) | 0xFF000000u;
}

// .img: u16 width, u16 height, u16 ?, u16 transparent color, then width×height RGB555 pixels.
bool decodificar_img(Bytes datos, ImagenRGBA& salida);
// .png: some come mangled (signature \x89PNX and chained XOR with 0x52); repaired before
// decoding. With `fondo_negro`, black becomes transparent (quitar_fondo_negro); own
// images (logo) carry their own alpha.
bool decodificar_png(Bytes datos, ImagenRGBA& salida, bool fondo_negro = true);
// Pure black -> transparent, and dark pixels joined to it (glows) -> translucent (see imagen.cpp).
void quitar_fondo_negro(ImagenRGBA& img);

}  // namespace lin
