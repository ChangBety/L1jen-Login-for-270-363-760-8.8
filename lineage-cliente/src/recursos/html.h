// NPC HTML pages (Text.pak, "<id>-e.html"): an HTML subset that the original client
// lays out in its dialog window. The 6499 English pages contain:
//  - <font fg=rrggbb>, <p align=left|center>, <center>, <br>, &nbsp; (and other entities);
//  - <a action="..."> (sent to the server with C_NPCAction) and <a link="..."> (another client
//    page, without going through the server; also href on a page);
//  - <img src="#N" action|link=".." tooltip=".."> (N.img; buttons like buy/sell);
//  - <var src="#N">: data N the server sends with the page; <username>: the character.
// <b> only changes the face in the original UI (`original`). The rest (<body>, <html>, <pre>, <meta>...) is ignored. This module only lays out (lines,
// positions, colors and links); drawing and responding to clicks is the application's job.
#pragma once
#include <string>
#include <string_view>
#include <vector>
#include "core/tipos.h"

namespace lin {

struct ElementoHtml {
    enum class Tipo : u8 { TEXTO, IMAGEN };
    Tipo tipo = Tipo::TEXTO;
    bool es_enlace = false;
    bool negrita = false;     // inside <b> (original UI: bold face with its own advances)   // the link is a local page (link); otherwise an action (action)
    i16 x = 0, y = 0, w = 0, h = 0;
    u32 color = 0;            // text: RGBA
    u32 imagen = 0;           // image: N.img
    u32 texto_ofs = 0, texto_len = 0;    // in PaginaHtml::textos
    u32 vinculo_ofs = 0, vinculo_len = 0;  // action or page; empty if not a link
    u32 ayuda_ofs = 0, ayuda_len = 0;    // tooltip
};

struct PaginaHtml {
    std::vector<ElementoHtml> elementos;
    std::string textos;
    int alto = 0;

    std::string_view texto(const ElementoHtml& e) const { return {textos.data() + e.texto_ofs, e.texto_len}; }
    std::string_view vinculo(const ElementoHtml& e) const { return {textos.data() + e.vinculo_ofs, e.vinculo_len}; }
    std::string_view ayuda(const ElementoHtml& e) const { return {textos.data() + e.ayuda_ofs, e.ayuda_len}; }
    void limpiar() {
        elementos.clear();
        textos.clear();
        alto = 0;
    }
};

// Size of image N.img (false if it does not exist: it takes no space).
using MedirImagen = bool (*)(void* contexto, u32 imagen, int& w, int& h);

constexpr u32 COLOR_TEXTO_HTML = 0xFFBEDCE6u;   // rgba(230, 220, 190)
constexpr u32 COLOR_VINCULO_HTML = 0xFF78E6FFu; // rgba(255, 230, 120)
constexpr int ALTO_LINEA_HTML = 15;

// Original interface: the 2009 client (S3EP1U) stores the color as COLORREF and passes it as-is to SetTextColor
// (0x43d2b3), so default text is 0xEEEDEE (0x435cc6), link text 0xB0FFFF (0x437830, the <a> puts it
// on top of any <font>) and the fg="v" attribute is read as hexadecimal without changing byte order:
// red = low byte. The link under the pointer is painted (10, 240, 50) (0x43d2ac: 0x32F00A). No underline:
// no tag turns on the underline flag (+0x16 of the style, used at 0x43d555).
constexpr u32 COLOR_TEXTO_HTML_ORIGINAL = 0xFFEEEDEEu;    // rgba(238, 237, 238)
constexpr u32 COLOR_VINCULO_HTML_ORIGINAL = 0xFFB0FFFFu;  // rgba(255, 255, 176)
constexpr u32 COLOR_SOBRE_HTML_ORIGINAL = 0xFF32F00Au;    // rgba(10, 240, 50)

// Lay out the page at `ancho` pixels. `original`: text with the original client's face and line height
// (recursos/fuente_ttf.h) and its colors; otherwise the simple interface font. `datos`: those from S_NPCTalkReturn split by
// `separador`; `usuario`: the character name.
void maquetar_html(std::string_view html, std::string_view datos, char separador, std::string_view usuario, int ancho,
                   MedirImagen medir, void* contexto, PaginaHtml& salida, bool original = false);

}  // namespace lin
