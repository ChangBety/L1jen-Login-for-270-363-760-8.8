#include "recursos/fuente_ttf.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>
#include "recursos/fuente.h"
#include "recursos/fuente_hd.h"
#include "recursos/fuente_html_datos.inc"
#include "recursos/fuente_html_hd_datos.inc"
#include "recursos/fuente_html_negrita_datos.inc"
#include "recursos/fuente_html_negrita_hd_datos.inc"
#include "recursos/fuente_ui_datos.inc"

namespace lin {
namespace {

// Departure Mono is drawn on a 50-unit-per-pixel grid and its em is 550 units:
// at an 11 px em, every font pixel lands exactly on a screen pixel, no smoothing.
// Advance 7 px, capitals 8, x-height 6, tilde up to 11, descender 2: fits ALTO_GLIFO (14).
// shortcut: if the font or cell height changes, recheck the em (it must yield an integer grid).
constexpr float PX_EM = 11.0f;
// Coverage above which a pixel turns on (0–255). With the aligned grid almost everything
// lands on 0 or 255 anyway; the threshold only trims the edges of pixels that do not land exactly.
constexpr unsigned char UMBRAL_TRAZO = 128;

// Precomputed advances for the most common code points (the font is Latin-1): measuring text asks for
// these several times per character and per frame, and looking up the glyph in the font is another binary search.
constexpr u32 CODEPUNTOS_TABLA = 0x800;

struct Ttf {
    stbtt_fontinfo info{};
    float escala = 0;  // the em in pixels
    int ascenso = 0;   // pixels from cell top to baseline
    bool ok = false;
    u8 ancho[CODEPUNTOS_TABLA] = {};
};

// Fuente de la interfaz (definida más abajo). Declarada aquí porque el respaldo y `glifo_de` la usan.
const Ttf& ttf_ui();

// Respaldo para los caracteres que la fuente de la interfaz no trae (中文: Departure Mono es latina).
// Se carga una sola vez, solo si hace falta, de un tipo del sistema con glifos CJK; si no hay ninguno,
// esos caracteres siguen saliendo como '?'.
const Ttf& ttf_respaldo() {
    static std::vector<unsigned char> datos;  // stbtt guarda punteros: tiene que vivir lo mismo que info
    static const Ttf t = [] {
        std::vector<std::string> rutas;
        if (const char* dir = std::getenv("WINDIR")) {  // Windows: Microsoft YaHei, SimHei, SimSun, DengXian
            const std::string base = std::string(dir) + "\\Fonts\\";
            for (const char* n : {"msyh.ttc", "msyhbd.ttc", "simhei.ttf", "simsun.ttc", "Deng.ttf"})
                rutas.push_back(base + n);
        }
        for (const char* n : {"/System/Library/Fonts/PingFang.ttc", "/System/Library/Fonts/STHeiti Light.ttc",
                              "/Library/Fonts/Arial Unicode.ttf",  // macOS
                              "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
                              "/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc",
                              "/usr/share/fonts/truetype/arphic/uming.ttc",  // Linux
                              "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc"})
            rutas.emplace_back(n);
        Ttf r;
        for (const std::string& ruta : rutas) {
            std::ifstream f(ruta, std::ios::binary);
            if (!f) continue;
            datos.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
            if (datos.empty()) continue;
            const int ofs = stbtt_GetFontOffsetForIndex(datos.data(), 0);  // .ttc: offset del primer tipo
            if (ofs < 0 || !stbtt_InitFont(&r.info, datos.data(), ofs)) continue;
            int asc = 0, desc = 0, gap = 0;
            stbtt_GetFontVMetrics(&r.info, &asc, &desc, &gap);
            // La célula mide ALTO_GLIFO: si la altura de línea del tipo no cabe, se achica la escala
            // (los tipos CJK suelen ser más altos que la latina a igual tamaño de em).
            const float escala_em = stbtt_ScaleForMappingEmToPixels(&r.info, PX_EM);
            const float escala_alto = ALTO_GLIFO / static_cast<float>(std::max(1, asc - desc));
            r.escala = std::min(escala_em, escala_alto);
            r.ascenso = static_cast<int>(std::lround(asc * r.escala));
            r.ok = true;
            break;
        }
        return r;
    }();
    return t;
}

// Fuente y glifo con que se dibuja `cp`: la de la interfaz y, si esta no tiene el carácter (中文),
// la de respaldo. Si ninguna lo tiene, el '?' de la principal.
struct GlifoFuente {
    const Ttf* t;
    int idx;
};

GlifoFuente glifo_de(u32 cp) {
    const Ttf& base = ttf_ui();
    if (!base.ok) return {&base, 0};
    const int idx = stbtt_FindGlyphIndex(&base.info, static_cast<int>(cp));
    if (idx != 0) return {&base, idx};
    const Ttf& resp = ttf_respaldo();
    if (resp.ok) {
        const int j = stbtt_FindGlyphIndex(&resp.info, static_cast<int>(cp));
        if (j != 0) return {&resp, j};
    }
    if (cp != '?') return glifo_de('?');  // no hay: se dibuja '?'
    return {&base, 0};
}

int calcular_ancho(u32 cp) {
    const GlifoFuente g = glifo_de(cp);
    if (!g.t->ok) return ANCHO_GLIFO_ASCII;
    int adv = 0, lsb = 0;
    stbtt_GetGlyphHMetrics(&g.t->info, g.idx, &adv, &lsb);
    return static_cast<int>(std::lround(adv * g.t->escala));
}

// Loaded once; the start of a local static variable is thread-safe.
const Ttf& ttf_ui() {
    static const Ttf t = [] {
        Ttf r;
        r.ok = stbtt_InitFont(&r.info, FUENTE_UI_DATOS, 0) != 0;
        if (r.ok) {
            // Em, not ascender+descender height (ScaleForPixelHeight would give another scale with this font).
            r.escala = stbtt_ScaleForMappingEmToPixels(&r.info, PX_EM);
            int asc = 0, desc = 0, gap = 0;
            stbtt_GetFontVMetrics(&r.info, &asc, &desc, &gap);
            r.ascenso = static_cast<int>(std::lround(asc * r.escala));
            for (u32 cp = 0; cp < CODEPUNTOS_TABLA; ++cp) {
                int idx = stbtt_FindGlyphIndex(&r.info, static_cast<int>(cp));
                if (idx == 0) idx = stbtt_FindGlyphIndex(&r.info, '?');  // como glifo_de, pero sin recursión
                int adv = 0, lsb = 0;
                stbtt_GetGlyphHMetrics(&r.info, idx, &adv, &lsb);
                r.ancho[cp] = static_cast<u8>(std::clamp(static_cast<int>(std::lround(adv * r.escala)), 0, 255));
            }
        }
        return r;
    }();
    return t;
}


// ---- HTML page letter (original interface) -------------------------------------------------
// The 2009 client draws NPC pages with a GDI font, not eng.fnt: 0x4359f0 builds a LOGFONT (height 13, weight 400/700,
// charset 0, family 0x22, quality 0 = default) and 0x435520 sets the letter "Arial" (text at 0x5037a2). lfHeight 13 is
// a cell height: equals 11 ppem (ascender 10 + descender 3 = 13, which is also the line height used by 0x43d90c).
// Windows XP draws Arial at that size with hinting and no smoothing, so glyphs are 1-bit bitmaps with hinting
// prerendered from Liberation Sans (Arial metrics, OFL) made by tools/generar_fuente_html.py, with integer hinted advances.
constexpr int ALTO_CELDA_HTML = ALTO_LINEA_HTML_ORIGINAL;

// Pixel hinted letter for HTML pages: normal, or bold (<b>: LOGFONT weight 700, 0x4359f0 / tag handler 0x437a2c).
// The two tables cover the same code points in the same order.
struct CaraHtml {
    const unsigned short* cp;
    const unsigned char* ancho;
    const unsigned short (*filas)[ALTO_CELDA_HTML];
    int n, pluma, ascenso;
};
constexpr CaraHtml CARA_REGULAR{FUENTE_HTML_CP, FUENTE_HTML_ANCHO, FUENTE_HTML_FILAS, FUENTE_HTML_N, FUENTE_HTML_PLUMA,
                                FUENTE_HTML_ASCENSO};
constexpr CaraHtml CARA_NEGRITA{FUENTE_HTML_B_CP, FUENTE_HTML_B_ANCHO, FUENTE_HTML_B_FILAS, FUENTE_HTML_B_N,
                                FUENTE_HTML_B_PLUMA, FUENTE_HTML_B_ASCENSO};
const CaraHtml& cara(bool negrita) { return negrita ? CARA_NEGRITA : CARA_REGULAR; }

int indice_html(const CaraHtml& c, u32 cp) {
    const unsigned short* fin = c.cp + c.n;
    const unsigned short* it = std::lower_bound(c.cp, fin, cp);
    if (it != fin && *it == cp) return static_cast<int>(it - c.cp);
    if (cp == '?') return 0;
    return indice_html(c, '?');
}

}  // namespace

int ancho_ttf(u32 cp) {
    const Ttf& t = ttf_ui();
    if (!t.ok) return ANCHO_GLIFO_ASCII;
    return cp < CODEPUNTOS_TABLA ? t.ancho[cp] : calcular_ancho(cp);
}

bool rasterizar_ttf(u32 cp, ImagenRGBA& salida) {
    const GlifoFuente g = glifo_de(cp);
    if (!g.t->ok) return false;
    const int idx = g.idx;
    const int ancho = std::max(1, ancho_ttf(cp));
    salida.preparar(static_cast<u16>(ancho), ALTO_GLIFO);
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    stbtt_GetGlyphBitmapBox(&g.t->info, idx, g.t->escala, g.t->escala, &x0, &y0, &x1, &y1);
    const int w = x1 - x0, h = y1 - y0;
    if (w <= 0 || h <= 0) return true;  // space: advance only
    static thread_local std::vector<unsigned char> alfa;  // not allocated per glyph
    alfa.assign(static_cast<size_t>(w) * h, 0);
    stbtt_MakeGlyphBitmap(&g.t->info, alfa.data(), w, h, w, g.t->escala, g.t->escala, idx);
    for (int y = 0; y < h; ++y) {
        const int cy = g.t->ascenso + y0 + y;
        for (int x = 0; x < w; ++x) {
            const int cx = x0 + x;
            if (cx < 0 || cy < 0 || cx >= ancho || cy >= ALTO_GLIFO) continue;
            // No smoothing: like the original font, each pixel is on or off.
            const u32 a = alfa[static_cast<size_t>(y) * w + x] >= UMBRAL_TRAZO ? 255u : 0u;
            // Premultiplied (the GPU blend is): with a = 0 or 255 it is opaque white or transparent.
            salida.px[static_cast<size_t>(cy) * ancho + cx] = a * 0x01010101u;
        }
    }
    return true;
}

int ancho_html(u32 cp, bool negrita) {
    const CaraHtml& c = cara(negrita);
    return c.ancho[indice_html(c, cp)];
}

bool html_tiene(u32 cp) {
    if (cp > 0xFFFF) return false;
    const CaraHtml& c = CARA_REGULAR;
    const unsigned short* fin = c.cp + c.n;
    const unsigned short* it = std::lower_bound(c.cp, fin, static_cast<unsigned short>(cp));
    return it != fin && *it == static_cast<unsigned short>(cp);
}

bool rasterizar_html(u32 cp, ImagenRGBA& salida, bool negrita) {
    const CaraHtml& c = cara(negrita);
    const int idx = indice_html(c, cp);
    const int avance = std::max(1, static_cast<int>(c.ancho[idx]));
    salida.preparar(static_cast<u16>(avance), ALTO_CELDA_HTML);
    for (int y = 0; y < ALTO_CELDA_HTML; ++y) {
        const unsigned bits = c.filas[idx][y];
        for (int col = 0; col < 16; ++col) {
            const int x = col - c.pluma;
            if (!(bits & (0x8000u >> col)) || x < 0 || x >= avance) continue;
            salida.px[static_cast<size_t>(y) * avance + x] = 0xFFFFFFFFu;  // opaque white (premultiplied)
        }
    }
    return true;
}

// HD variant of the HTML letter: the real outlines (no hinting) of Liberation Sans rasterized to HD_ESCALA times the 11 ppem size,
// placed at the same pen position and baseline as the pixel glyph, so only the edges change.
bool rasterizar_html_hd(u32 cp, ImagenRGBA& salida, bool negrita) {
    static const stbtt_fontinfo* infos[2] = {
        [] {
            static stbtt_fontinfo f;
            return stbtt_InitFont(&f, FUENTE_HTML_HD_DATOS, 0) ? &f : nullptr;
        }(),
        [] {
            static stbtt_fontinfo f;
            return stbtt_InitFont(&f, FUENTE_HTML_B_HD_DATOS, 0) ? &f : nullptr;
        }()};
    const stbtt_fontinfo* info = infos[negrita ? 1 : 0];
    if (!info) return false;
    const CaraHtml& c = cara(negrita);
    const int fila = indice_html(c, cp);
    const int avance = std::max(1, static_cast<int>(c.ancho[fila]));
    u32 real = c.cp[fila];  // the code point actually drawn ('?' for unknowns)
    const int idx = stbtt_FindGlyphIndex(info, static_cast<int>(real));
    const float escala = stbtt_ScaleForMappingEmToPixels(info, 11.0f * HD_ESCALA);
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    stbtt_GetGlyphBitmapBox(info, idx, escala, escala, &x0, &y0, &x1, &y1);
    const int w = x1 - x0, h = y1 - y0;
    if (w <= 0 || h <= 0) return false;
    static thread_local std::vector<unsigned char> cob;
    cob.assign(static_cast<size_t>(w) * h, 0);
    stbtt_MakeGlyphBitmap(info, cob.data(), w, h, w, escala, escala, idx);
    return campo_de_cobertura(cob.data(), w, h, x0, c.ascenso * HD_ESCALA + y0, avance, ALTO_CELDA_HTML, salida);
}

// HD variant of a Chinese character: the outlines of the system fallback rasterized at HD_ESCALA times the
// size it has in the bitmap path, placed at the same pen position and baseline. Returns false when the
// character is not taken from the fallback (Latin keeps its pixel-font mask) or has no ink.
bool rasterizar_ttf_hd(u32 cp, ImagenRGBA& salida) {
    const GlifoFuente g = glifo_de(cp);
    if (!g.t->ok || g.t != &ttf_respaldo()) return false;
    const float escala = g.t->escala * HD_ESCALA;
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    stbtt_GetGlyphBitmapBox(&g.t->info, g.idx, escala, escala, &x0, &y0, &x1, &y1);
    const int w = x1 - x0, h = y1 - y0;
    if (w <= 0 || h <= 0) return false;  // space: advance only
    static thread_local std::vector<unsigned char> cob;
    cob.assign(static_cast<size_t>(w) * h, 0);
    stbtt_MakeGlyphBitmap(&g.t->info, cob.data(), w, h, w, escala, escala, g.idx);
    const int avance = std::max(1, ancho_ttf(cp));
    return campo_de_cobertura(cob.data(), w, h, x0, g.t->ascenso * HD_ESCALA + y0, avance, ALTO_GLIFO, salida);
}

}  // namespace lin
