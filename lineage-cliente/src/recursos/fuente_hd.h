// HD text: glyph "fields" for the post-filter text pass (see docs/fork/hd_text.md).
//
// A field is an image of HD_ESCALA texels per logical pixel whose value crosses 0.5 right at the glyph outline
// (inside > 0.5). The GPU samples it bilinearly and thresholds it with a smoothstep in screen space, so the outline is
// a smooth curve independent of resolution: sharp at any screen scale. Bitmap fonts get their field by smoothing the
// binary mask (an implicit-curve vectorizer); HTML letters are rasterized from their real outlines.
#pragma once
#include "core/tipos.h"
#include "recursos/imagen.h"

namespace lin {

constexpr int HD_ESCALA = 8;  // field texels per logical pixel
constexpr int HD_BORDE = 1;   // logical pixels of empty margin around the glyph cell (the outline may bulge)

// Field of a 1-bit mask. `mascara` are w*h RGBA pixels (alpha != 0 = ink; bitmap font cells). `salida` ends up
// (w + 2 HD_BORDE) * HD_ESCALA wide, with ox = oy = -HD_BORDE (logical), field in R, G, B and A (white
// premultiplied, so atlas upload needs no special case). false if the glyph has no ink.
bool campo_de_mascara(const ImagenRGBA& mascara, ImagenRGBA& salida);

// Field from an 8-bit coverage image of `w` x `h` texels located at texel (x0, y0) of a cell of `cw` x `ch` logical
// pixels (HD_ESCALA texels each). Used for letters rasterized from outlines. false if empty.
bool campo_de_cobertura(const u8* cobertura, int w, int h, int x0, int y0, int cw, int ch, ImagenRGBA& salida);

}  // namespace lin
