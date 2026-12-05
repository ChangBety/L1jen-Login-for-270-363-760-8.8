// Chat: message log, head balloons and what the player types.
//
// - The log is a fixed-size ring of lines: adding a message reserves no memory.
// - Server messages (S_ServerMessage) arrive as id + arguments; the text comes from
//   string-e.tbl (%0, %1 replaced by the arguments) and the "$N" of desc-e.tbl.
// - The "\fX" color codes in the text are removed; the first one decides the line's color.
// - Original prefixes when writing: ! shout, & global, $ trade, @ clan, # party,
//   % alliance, * chat group, and "name text" to whisper.
#pragma once
#include <span>
#include <string>
#include <string_view>
#include "proto/eventos.h"
#include "recursos/textos.h"

namespace lin {

constexpr size_t LARGO_LINEA_CHAT = 190;
constexpr u32 CAPACIDAD_CHAT = 256;
constexpr u32 CANTIDAD_GLOBOS = 16;
constexpr u64 MS_GLOBO = 5000;     // how long the text stays over the speaker's head
constexpr u8 CHAT_MENSAJE = 200;   // line type for server messages (not a wire type)

struct LineaChat {
    u32 color;
    u8 tipo;  // TipoChat or CHAT_MENSAJE
    u8 largo;
    i8 dir = -1;  // original interface shouts: direction icon 0..7 drawn before the text (S3EP1U "\\d<n>" code, image 605 + n), -1 none
    char texto[LARGO_LINEA_CHAT];
};

struct GloboChat {
    ObjId id;
    u64 inicio;
    u32 linea;  // absolute line number in the log
    // Original interface overlap rule (S3EP1U 0x41a8e3): when a new balloon appears, any earlier balloon whose rectangle
    // overlaps it turns gray (RGB555 0x4a52) for the rest of its life. `rect` = last rectangle drawn on screen.
    i32 x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool con_rect = false, revisado = false, gris = false;
};

struct Chat {
    LineaChat lineas[CAPACIDAD_CHAT];
    bool original_ui = false;     // original interface: 2009 client colors and balloon rules (docs/fork/RE_HUD.md)
    bool globo_comercio = false;  // showMargetMsg option: trade chat also shows over the speaker's head
    u32 total = 0;  // lines added since start (the ring keeps the last CAPACIDAD_CHAT)
    GloboChat globos[CANTIDAD_GLOBOS] = {};

    u32 cantidad() const { return total < CAPACIDAD_CHAT ? total : CAPACIDAD_CHAT; }
    // i = 0 is the most recent; i < cantidad().
    const LineaChat& reciente(u32 i) const { return lineas[(total - 1 - i) % CAPACIDAD_CHAT]; }
    std::string_view texto(const LineaChat& l) const { return {l.texto, l.largo}; }
    void agregar(std::string_view t, u32 color, u8 tipo, i8 dir = -1);
    // Object's current balloon (empty if it did not speak in the last MS_GLOBO).
    std::string_view globo(ObjId id, u64 ahora, u64 duracion = MS_GLOBO) const;
    GloboChat* globo_activo(ObjId id, u64 ahora, u64 duracion = MS_GLOBO);
    void limpiar() { total = 0; for (GloboChat& g : globos) g = {}; }
};

// `px`, `py`: own cell (-1 if unknown), for the shouts' direction icon (original interface).
void aplicar_chat(Chat& c, const TablaTexto& mensajes, const TablaTexto& desc, std::span<const Evento> eventos, u64 ahora,
                  int px = -1, int py = -1);
// Shout direction digit of S3EP1U 0x483500..0x483697: sector 0..7 of the speaker's offset (dx, dy) relative to the listener,
// -1 when both are zero.
int direccion_grito(int dx, int dy);

// Color of each chat type (0xAABBGGRR).
u32 color_chat(u8 tipo);
// Original client color of a chat line (S3EP1U 0x484800 / S_Say 0x483500). `normal_path`: S_Say packet (types 0 and
// 2) instead of the typed global packet; `texto` is the line as shown.
u32 color_chat_original(u8 tipo, bool normal_path, std::string_view texto);

// Replaces the text's "$N" with entry N of desc-e.tbl. Returns the bytes written.
size_t expandir_desc(const TablaTexto& desc, std::string_view t, char* destino, size_t capacidad);
// Color of the \fX code ('0' to 'd', original palette); `normal` if not a code.
inline bool es_codigo_color(char c) { return c >= 0x30 && c < 0x65; }
u32 color_codigo(char c, u32 normal);

// A player's name color by alignment (original 0x4cc140): white from 0 to 499, toward blue
// from 500 and toward red below 0. Also colors the alignment number in the status window.
u32 color_alineamiento(i32 legal);

// Number with a dot every three digits (10.000), into buf.
const char* con_miles(u64 v, char* buf, size_t n);

// Walks a text with codes, calling f(segment, color) for each visible segment, like the original
// (sub_432590): \fX changes the color; \bX, \iN, \k, \j, \c and \\ are not shown. `doble_byte`: outside
// UTF-8, a two-byte character may have a backslash as its second byte.
template <class F>
void recorrer_codigos(std::string_view t, u32 normal, bool doble_byte, F&& f) {
    u32 color = normal;
    size_t ini = 0;
    auto cortar = [&](size_t fin) {
        if (fin > ini) f(t.substr(ini, fin - ini), color);
    };
    for (size_t i = 0; i < t.size();) {
        if (doble_byte && static_cast<unsigned char>(t[i]) >= 0x80) {
            i += 2;
            continue;
        }
        const char c = t[i] == '\\' && i + 1 < t.size() ? t[i + 1] : 0;
        const char x = i + 2 < t.size() ? t[i + 2] : 0;
        size_t largo = 0;
        if ((c == 'f' || c == 'b') && es_codigo_color(x)) largo = 3;
        else if (c == 'i' && x >= '0' && x <= '5') largo = 3;
        else if (c == 'k' || c == 'j' || c == 'c' || c == '\\') largo = 2;
        if (!largo) {
            ++i;
            continue;
        }
        cortar(i);
        if (c == 'f') color = color_codigo(x, normal);
        i += largo;
        ini = i;
    }
    cortar(t.size());
}

// Builds an S_ServerMessage text. `color` comes from the first \fX code, if any.
size_t formatear_mensaje(const TablaTexto& mensajes, const TablaTexto& desc, const Evento& e, char* destino,
                         size_t capacidad, u32& color, bool original = false);

// What the player typed, already split by prefix.
struct EntradaChat {
    u8 tipo = CHAT_NORMAL;
    bool susurro = false;
    std::string_view destino;  // whisper only
    std::string_view texto;
};
// false if there is nothing to send (empty line, prefix without text, whisper without recipient).
bool interpretar_entrada(std::string_view linea, EntradaChat& salida);

}  // namespace lin
