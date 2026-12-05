// Interface TTF font (Departure Mono, Latin-1) rasterized with stb_truetype. Interface text is
// UTF-8 and drawn with it; server text (CP949) still uses the game's bitmap font
// (recursos/fuente.h). Glyphs are cells ALTO_GLIFO pixels high with the
// baseline on the same row, so common drawing (Graficos::texto) does not change.
#pragma once
#include "core/tipos.h"
#include "recursos/imagen.h"

namespace lin {

// Atlas glyph slots: base + Unicode code point. Bases step by 0x200000, more than the largest
// code point (0x10FFFF): with 0x100000 between them, planes 15 and 16 of one slot overwrote the next.
// Interface TTF glyphs.
constexpr u32 GLIFO_TTF_BASE = 0x200000;
// HTML page face glyphs (Arial in the original client).
constexpr u32 GLIFO_HTML_BASE = 0x400000;
// The same face bold (<b>; replacement for GDI Arial Bold, with its own advances).
constexpr u32 GLIFO_HTML_NEGRITA_BASE = 0x600000;
static_assert(GLIFO_HTML_BASE - GLIFO_TTF_BASE > 0x10FFFF && GLIFO_HTML_NEGRITA_BASE - GLIFO_HTML_BASE > 0x10FFFF);
// HTML page line height in the original interface (tmHeight of the size-13 font).
constexpr int ALTO_LINEA_HTML_ORIGINAL = 13;
int ancho_html(u32 codepunto, bool negrita = false);
bool rasterizar_html(u32 codepunto, ImagenRGBA& salida, bool negrita = false);
// True if the Arial face of the HTML pages has this code point; Chinese falls back to the UI
// letter (system CJK font) so translated pages draw real characters instead of '?'.
bool html_tiene(u32 codepunto);
// HD field (recursos/fuente_hd.h) from the real outlines; false for glyphs with no ink.
bool rasterizar_html_hd(u32 codepunto, ImagenRGBA& salida, bool negrita = false);

// Character advance in pixels (proportional). A character the interface font lacks (Chinese) is taken
// from a system font with CJK glyphs (see fuente_ttf.cpp); if none is found, it draws as '?'.
int ancho_ttf(u32 codepunto);
// Premultiplied RGBA cell (white with alpha), advance wide and ALTO_GLIFO high.
bool rasterizar_ttf(u32 codepunto, ImagenRGBA& salida);
// HD field of a Chinese character (real outlines of the system fallback), for the post-filter text pass.
// false for Latin characters (the pixel font keeps its mask path) and for glyphs with no ink.
bool rasterizar_ttf_hd(u32 codepunto, ImagenRGBA& salida);

}  // namespace lin
