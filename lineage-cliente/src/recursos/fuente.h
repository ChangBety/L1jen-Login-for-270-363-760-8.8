// Bitmap fonts of the original client (font/ folder).
//
// eng.fnt: 95 ASCII glyphs (0x20–0x7E) at 6×12, 1 byte per row (bit 7 = leftmost pixel).
// kor.fnt: 2401 glyphs at 12×12, 2 bytes per row (bit 15 = leftmost pixel): the 51 compatibility
// jamo (KS X 1001 0xA4A1–0xA4D3) and then the 2350 syllables (0xB0A1–0xC8FE).
// The order was inferred from the file size (57624 = 2401 × 24); see cp949.h.
#pragma once
#include <string>
#include <vector>
#include "recursos/imagen.h"

namespace lin {

constexpr int ANCHO_GLIFO_ASCII = 6;
constexpr int ANCHO_GLIFO_KOR = 12;
// Line height of interface text (TTF). Used by the whole layout.
constexpr int ALTO_GLIFO = 14;
// Height of the game's bitmap fonts (eng.fnt and kor.fnt): their glyphs are always 12 rows.
constexpr int ALTO_GLIFO_BITMAP = 12;

struct FuenteBitmap {
    std::vector<u8> ascii;   // eng.fnt
    std::vector<u8> coreana; // kor.fnt (optional)

    bool cargar(const std::string& carpeta_juego);
    // White glyph on transparent; color is applied when drawing. `glifo`: 0–94 ASCII,
    // 1000+ Korean index.
    bool rasterizar(u32 glifo, ImagenRGBA& salida) const;
    // The same glyph as an HD field (recursos/fuente_hd.h) for the post-filter text pass; false if it has no ink.
    bool rasterizar_hd(u32 glifo, ImagenRGBA& salida) const;
};

// Valid UTF-8 text: drawn with the TTF font (recursos/fuente_ttf.h), proportional. Any
// other (server CP949): bitmap font. Non-representable bytes are omitted.
struct GlifoTexto {
    u32 glifo;
    u8 ancho;
};
// UTF-8 character starting at t[i]: returns its bytes (0 if not valid UTF-8) and its code point in cp.
size_t largo_utf8(const char* t, size_t n, size_t i, u32& cp);
bool es_utf8(const char* t, size_t n);
void glifos_de_texto(const char* texto, size_t n, std::vector<GlifoTexto>& salida);
int ancho_texto(const char* texto, size_t n);
// Bytes at the start of the text that fit in `ancho_max` pixels, without splitting CP949 characters and
// preferring to break at a space (for chat line wrapping). At least 1 character.
size_t bytes_que_caben(const char* texto, size_t n, int ancho_max);
// With the original font, printable ASCII in UTF-8 text is drawn with eng.fnt (6×12),
// like the original client; the rest (accents, symbols) still use the TTF. Set at startup.
void usar_fuente_original(bool si);
// HTML page text of the original interface: proportional face (recursos/fuente_ttf.h). Valid UTF-8, or bytes
// Latin-1 if not. `glifos_de_texto_html` produces glyphs GLIFO_HTML_BASE + cp.
void glifos_de_texto_html(const char* texto, size_t n, std::vector<GlifoTexto>& salida, bool negrita = false);
int ancho_texto_html(const char* texto, size_t n, bool negrita = false);

}  // namespace lin
