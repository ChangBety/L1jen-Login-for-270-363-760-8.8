// Sprite action table (equivalent to the original client's list.spr).
//
// This install only ships list.enx (encrypted, unknown format), so we use
// l1j-client's datos/sprite_table.txt (GPLv3). Records separated by \0, one per gfx:
//   "<subsprites>[=<gfx de archivos>]" then entries "<n> ...":
//   - 100–114: attributes (101 shadow, 102 type, 104 attribute, ...). "110 N" sets the speed of
//     the following actions in the record: a tick lasts 40 × 24 / N ms (N = 24 by default,
//     40 ms), the same formula as the server's spr_actions (frame_count × 40 × 24 / frame_rate).
//   - another n: action n: "<n> <dir> <frames>" and frames × "<sub> <frame> <duration>[suffix]"
//     with suffixes ! (impact), [n / <n (sound), ] ^ > { n (others).
// A frame is drawn with the file "<gfx de archivos>-<sub + heading>.spr", frame <frame>.
//
// Data-oriented design: all frames of all actions go in one array and
// a hash table (gfx, action) -> range.
#pragma once
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include "core/mapa_hash.h"
#include "recursos/modo_mezcla.h"

namespace lin {

struct FrameAccion {
    u16 sub;       // base sub-sprite (heading added if the action is directional)
    u16 frame;     // frame inside the .spr
    u8 duracion;   // in ticks
    bool impacto;  // suffix "!": the hit reaches the target on this frame
    i16 sonido;    // first sound id, -1 if none (suffixes "<N", "[N", "^N"; up to 3 per frame, see agregar_sonido)
    i16 sonido_mas[2];  // second and third sound id (of the up-to-3, one is picked at random each time the frame shows)
    u8 modo_sonido[3];  // per id: ModoSonido
    u8 n_sonidos;
    u16 efecto;    // suffix "]N": showing this frame spawns graphic N (dust, sparks...); 0 = none
};

// Frame sound suffixes (S3EP1U): "<N" can overlap with itself, "[N" starts only if not playing, "^N" is
// scaled by distance to the listener.
enum ModoSonido : u8 { SONIDO_SOLAPA = 0, SONIDO_UNICO = 1, SONIDO_DISTANCIA = 2 };

inline void agregar_sonido(FrameAccion& f, ModoSonido modo, int id) {
    if (f.n_sonidos >= 3) return;
    if (f.n_sonidos == 0) f.sonido = static_cast<i16>(id);
    else f.sonido_mas[f.n_sonidos - 1] = static_cast<i16>(id);
    f.modo_sonido[f.n_sonidos++] = modo;
}

struct RangoAccion {
    u32 primer;
    u16 cantidad;
    u8 direccional;
    u8 velocidad;  // "110 N" in effect (24 default): a tick lasts 960 / velocidad ms
};

// gfx types (table attribute 102; verified against floor gfx of items from etc_items and
// weapons, monsters from npcs, and characters). Town NPCs are 6 or 12.
enum TipoGfx : u8 { TIPO_CARTEL = 4, TIPO_PERSONAJE = 5, TIPO_ITEM = 9, TIPO_MONSTRUO = 10 };

// Known actions (L1J ActionCodes). Walk, attack, take damage and idle have a
// per-weapon variant: action + weapon code (4 sword, 11 axe, 20 bow...); death does not.
enum Accion : u8 { ACC_CAMINAR = 0, ACC_ATACAR = 1, ACC_DANADO = 2, ACC_QUIETO = 3, ACC_MORIR = 8 };

// Move the initial entry of a death row to the end (the sprite file's last frame); see tabla_sprites.cpp.
void poner_cadaver_al_final(std::vector<FrameAccion>& frames, const RangoAccion& r);

// Result of merging list.spz into the table.
struct ResumenLista {
    u32 nuevos = 0;        // gfx with actions that had no row in sprite_table.txt
    u32 reemplazados = 0;  // gfx already in sprite_table.txt: kept, list.spz rows ignored
    u32 omitidos = 0;      // entries with no actions, or no file at all, left as-is
    u32 atributos = 0;     // new gfx with no actions (floor objects, objects): only type, shadow, alias...
    u32 sin_archivo = 0;   // new gfx whose sprite file (alias) is missing from our paks: redirected or dropped
    u32 recortados = 0;    // new gfx with frames (or whole actions) dropped because our paks lack those images
};

// Attribute 100 rectangle: x in half-cells (the exe advances by 2), y in cells, relative to the object's cell.
struct RectTransparencia {
    i16 x1, y1, x2, y2;
};

// Number of images in the sprite file "<gfx>-<sub>.spr" of the loaded paks; 0 if the file is absent.
using ContadorFrames = std::function<u32(GfxId gfx, u16 sub)>;

class TablaSprites {
public:
    bool cargar(const std::vector<u8>& texto);
    bool cargar_archivo(const std::string& ruta);
    // Merge a plain-text list.spz (see lista_sprites.cpp): its gfx replace or add to the loaded ones.
    // Call after cargar(). Returns false if the text has no usable entry.
    // With `contador`, rows are checked against our sprite paks (list.spz comes from a newer client): frames
    // pointing to images we do not have are dropped, an alias without files reverts to the gfx's own file, and
    // entries with no drawable file are left out (the gfx keeps the no-row behavior).
    bool fusionar_lista(std::string_view texto, ResumenLista& resumen, const ContadorFrames* contador = nullptr);
    bool fusionar_lista_archivo(const std::string& ruta, ResumenLista& resumen,
                                const ContadorFrames* contador = nullptr);
    // gfx with at least one action row in sprite_table.txt (before any merge).
    u32 gfx_de_tabla() const { return gfx_de_tabla_; }

    const RangoAccion* accion(GfxId gfx, u8 accion) const;
    const FrameAccion& frame(u32 i) const { return frames_[i]; }
    // Subsprite for a gfx with no table row: files come 8 directions per group, group 0
    // first; a direction outside 0-7 reverts to sub 0.
    static u16 sub_sin_fila(u8 dir) { return dir < 8 ? dir : 0; }
    GfxId gfx_archivos(GfxId gfx) const { return gfx < alias_.size() ? alias_[gfx] : gfx; }
    i16 sombra(GfxId gfx) const { return gfx < sombra_.size() ? sombra_[gfx] : -1; }
    // gfx type (attribute 102): TIPO_ITEM for floor items, TIPO_MONSTRUO... 0 if none.
    u8 tipo(GfxId gfx) const { return gfx < tipo_.size() ? tipo_[gfx] : 0; }
    // Attribute 104 -> blend mode (screen for spell effects and flames, multiply for torch discs...).
    ModoMezcla modo(GfxId gfx) const { return gfx < atributos_.size() ? modo_de_atributo(atributos_[gfx]) : ModoMezcla::NORMAL; }
    // Attribute 111 (stride): the walk is two half-strides, action 0 and action 4 (each starts in the
    // other's pose), played in alternating steps. Valakas, Antharas, sprinting bugbears, dogs...
    bool zancada(GfxId gfx) const { return gfx < zancada_.size() && zancada_[gfx]; }
    // Walk action for a step of a striding sprite (S3EP1U 0x4c6ff0: a per-object step counter picks between
    // {0, 4}, regardless of weapon state): 0 on even steps, 4 on odd if the sprite has it.
    u8 accion_caminar(GfxId gfx, u8 paso) const { return paso & 1 && accion(gfx, 4) ? 4 : 0; }
    // Attribute 105 (clothing): gfx drawn over the body, after it and in list order, with the body's
    // subsprite and frame and its own attribute 104 (S3EP1U 0x4cbc50 / 0x4cbdb0). Valakas -> 2003.
    std::span<const GfxId> ropa(GfxId gfx) const {
        return gfx < ropa_.size() ? std::span<const GfxId>(ropa_[gfx]) : std::span<const GfxId>{};
    }
    // Attribute 109 type 2 ("109.effect(2 x)"): an effect created by S_UseAttackSkill that keeps the light at max from its 3rd frame.
    bool flash_de_luz(GfxId gfx) const { return flash_.buscar(gfx) != nullptr; }
    // Attribute 113 (transformation effect, S3EP1U 0x488f60): gfx of the effect appearing on an object transforming into this gfx; 0 if none.
    GfxId morfo(GfxId gfx) const {
        const u32* i = morfo_.buscar(gfx);
        return i ? static_cast<GfxId>(*i) : 0;
    }
    // Attribute 100 (transparency trigger, S3EP1U): while the local player is inside any object rectangle
    // (dx, dy = player cell minus object cell) the object draws at 50%. True if the gfx has none registered.
    bool dentro_transparencia(GfxId gfx, int dx, int dy) const {
        const u32* i = transp_.buscar(gfx);
        if (!i) return false;
        for (const RectTransparencia& r : rects_transp_[*i])
            if (dx >= (r.x1 >> 1) && dx <= (r.x2 >> 1) && dy >= r.y1 && dy <= r.y2) return true;
        return false;
    }
    bool tiene_transparencia(GfxId gfx) const { return transp_.buscar(gfx) != nullptr; }
    // Attribute 109: graphic that follows this on finish (Energy Bolt explosion on arrival); 0 if none.
    GfxId siguiente(GfxId gfx) const { return gfx < siguiente_.size() ? siguiente_[gfx] : 0; }
    // Total action duration in ms (sum of frames × ms per tick); 0 if missing. For
    // walking it matches the movement speed the server uses (L1J spr_actions).
    u32 duracion_ms(GfxId gfx, u8 accion) const;
    u32 ticks(const RangoAccion& r) const;  // sum of frame durations (like the server's frame_count)
    // Frame `transcurrido_ms` after starting (`termino`: already past a cycle). Looping, or stopped on the
    // last frame if !bucle (death). With `ciclo_ms` > 0 the action is stretched or shortened to last that long (walk = one step).
    const FrameAccion& frame_en(const RangoAccion& r, u64 transcurrido_ms, bool& termino, u64 ciclo_ms = 0,
                                bool bucle = true) const;
    // ms from the action start to its first impact frame ("!"); if it has none, half the action.
    // ms from the action start to its "!" frame (frame length n * 1000 / rate, exe 0x440ba8); SIN_IMPACTO if the action
    // is missing or has no "!" (the exe then never flinches the target).
    static constexpr u32 SIN_IMPACTO = 0xFFFFFFFFu;
    u32 ms_hasta_impacto(GfxId gfx, u8 accion) const;
    size_t cantidad_gfx() const { return alias_.size(); }

private:
    u32 gfx_de_tabla_ = 0;
    std::vector<FrameAccion> frames_;
    std::vector<bool> zancada_;
    std::vector<std::vector<GfxId>> ropa_;
    std::vector<RangoAccion> rangos_;
    MapaHash indice_;              // (gfx << 8 | accion) -> index in rangos_
    std::vector<GfxId> alias_;     // per gfx: gfx whose .spr files are used
    std::vector<i16> sombra_;
    std::vector<u8> tipo_;
    std::vector<u16> atributos_;
    std::vector<GfxId> siguiente_;
    MapaHash transp_;  // gfx -> index in rects_transp_ (attribute 100), only gfx with rectangles
    std::vector<std::vector<RectTransparencia>> rects_transp_;
    void poner_transparencia(GfxId gfx, std::vector<RectTransparencia> r) {
        if (r.empty()) return;
        transp_.poner(gfx, static_cast<u32>(rects_transp_.size()));
        rects_transp_.push_back(std::move(r));
    }
    MapaHash flash_;  // gfx -> 1 for sprites whose attribute 109 is type 2 (flash effects, RE_ROUND4 section 4)
    MapaHash morfo_;  // gfx -> transformation effect gfx (attribute 113), only gfx that have one
};

}  // namespace lin
