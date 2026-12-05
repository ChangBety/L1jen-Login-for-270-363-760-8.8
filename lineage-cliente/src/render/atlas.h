// Atlas packing: where each image goes inside the pages and which page is replaced
// when there is no more room. GPU-free (Gpu uses it to upload; tested only in the tests).
//
// - Each page fills by shelves (rows of similar height), top to bottom.
// - Per-page LRU replacement: the frame where something from each page was last drawn is remembered.
//   When all are full, the one unused longest is emptied, never one used in the current
//   frame (its instances are already in the draw list) nor page 0 (the white for
//   rectangles, glyphs and the startup interface stays there). Whoever stores regions (Graficos)
//   must forget those of the replaced page: see tomar_reemplazada().
// - If a frame had no room because all pages were drawn in that frame (happens when
//   teleporting with a large view: each page keeps something still on screen, even though
//   almost all is from the previous area), at frame end the least drawn in it is emptied. Without
//   this nothing new ever got in: the same thing was decoded and discarded every frame.
#pragma once
#include <vector>
#include "core/tipos.h"

namespace lin {

struct RegionAtlas {
    // x, y and aura_dx are in atlas texels; w, h, ox, oy are LOGICAL units (original pixels).
    u16 pagina = 0, x = 0, y = 0, w = 0, h = 0;
    i16 ox = 0, oy = 0;  // draw offset of the original image
    u16 aura_dx = 0;     // inventory icons: the bless-aura image ((w+4) x (h+4) logical) sits aura_dx texels right of x; 0 = none
    u8 hd = 0;           // HD pack image: texels per logical pixel (4); 0 = normal image (1 texel = 1 pixel)
    bool valida() const { return w != 0; }
    u32 escala_texel() const { return hd ? hd : 1u; }
    // Texel rectangle covered by the first `lw` x `lh` logical pixels of the region (cropped bars, etc.).
    u32 texel_w(u32 lw) const { return lw * escala_texel(); }
};

class EmpaquetadoAtlas {
public:
    EmpaquetadoAtlas(u16 tam_pagina, u16 paginas);

    // Room for a w×h image (with 1 px margin). false if it does not fit any page
    // (all full and used in this frame, or the image is larger than a page).
    bool reservar(u16 w, u16 h, u64 frame, RegionAtlas& r);
    // Does a w×h image (with its margin) ever fit an empty page?
    bool cabe(u32 w, u32 h) const { return w + 1 <= tam_ && h + 1 <= tam_; }
    // Something from `pagina` is drawn in `frame`.
    void usar(u16 pagina, u64 frame) {
        uso_[pagina] = frame;
        ++dibujos_[pagina];
    }
    // At the end of each frame (already presented): if room was lacking, empties the least drawn page (see above).
    void fin_de_frame();
    // Page emptied by the last reservar or fin_de_frame (-1 if none). Queried after each
    // reservar and at the start of each frame.
    int tomar_reemplazada() {
        int p = reemplazada_;
        reemplazada_ = -1;
        return p;
    }
    // Pages with something (the ones already started filling).
    u32 paginas_usadas() const { return abiertas_; }
    u32 reemplazos() const { return reemplazos_; }

private:
    struct Estante {
        u16 y, h, x;
    };
    bool en_pagina(u16 p, u16 w, u16 h, RegionAtlas& r);
    void vaciar(u16 pagina);  // leaves it empty for filling and notifies via tomar_reemplazada

    u16 tam_, paginas_;
    std::vector<std::vector<Estante>> estantes_;
    std::vector<u16> y_libre_;
    std::vector<u64> uso_;
    std::vector<u32> dibujos_;  // instances of each page in the current frame
    bool falta_lugar_ = false;  // a reservar failed in this frame: all pages in use
    u16 actual_ = 0;
    u32 abiertas_ = 1;
    int reemplazada_ = -1;
    u32 reemplazos_ = 0;
};

}  // namespace lin
